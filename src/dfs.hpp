#pragma once
#include "model.hpp"
struct CandidateMove {
    int k;
    int arr, st, dep, crowd;
    double distKm, cost;
};

struct BnBSolver {
    UserConfig cfg;
    vector<int> candIdx;
    vector<double> minSpotCost;
    vector<int> minSpotMinutes, timeOrder, costOrder;
    chrono::steady_clock::time_point searchStart;
    bool timedOut = false;
    vector<bool> used;

    // Memoization: best cost seen for each identical DFS state.
    unordered_map<string, double> memo;

    vector<PlanStep> curPlan;
    vector<PlanStep> bestPlan;
    double bestCost = 1e18;
    long long nodesExplored = 0;
    long long nodesPruned = 0;

    BnBSolver( const UserConfig& c ) : cfg( c ) {
        for( int id : cfg.wantIds ){
            int idx = findSpotIdxById( id );
            if( idx != -1 ) candIdx.push_back( idx );
        }
        int n = (int)candIdx.size();
        used.assign( n, false );
        minSpotCost.assign( n, 0.0 );
        minSpotMinutes.resize(n);
        timeOrder.resize(n);
        costOrder.resize(n);
        iota(timeOrder.begin(), timeOrder.end(), 0);
        iota(costOrder.begin(), costOrder.end(), 0);

        for( int k = 0; k < n; k++ ){
            int toIdx = candIdx[k];
            const Spot& s = spots[toIdx];
            int minCrowd = min( { s.mCrowd, s.aCrowd, s.eCrowd } );

            double minIncomingKm = calcDist( cfg.startX, cfg.startY, s.x, s.y );
            for( int j = 0; j < n; j++ ){
                if( k == j ) continue;
                int fromIdx = candIdx[j];
                minIncomingKm = min( minIncomingKm, calcDist( spots[fromIdx].x, spots[fromIdx].y, s.x, s.y ) );
            }
            minSpotCost[k] = minCrowd + minIncomingKm * DIST_WEIGHT;
            minSpotMinutes[k] = s.dur + (int)round(minIncomingKm * MIN_PER_KM);
        }
        sort(timeOrder.begin(), timeOrder.end(), [&](int a, int b) {
            return minSpotMinutes[a] < minSpotMinutes[b];
        });
        sort(costOrder.begin(), costOrder.end(), [&](int a, int b) {
            return minSpotCost[a] < minSpotCost[b];
        });
    }

    // Build a key containing every variable that affects future choices.
    string getStateKey(int day, int cx, int cy, int cMin) const {
        string key = to_string(day) + "_" +
                     to_string(cx) + "_" +
                     to_string(cy) + "_" +
                     to_string(cMin) + "_";

        for (bool isUsed : used) {
            key += (isUsed ? '1' : '0');
        }

        return key;
    }

    // Seed bestPlan with Greedy solution (with loop guard against infinite loops)
    void seedWithGreedy(){
        vector<bool> gUsed( candIdx.size(), false );
        vector<PlanStep> gPlan;
        double gCost = 0.0;
        bool hasBudget = ( cfg.maxBudget > 0.0 );
        int maxSteps = (int)candIdx.size();

        for( int d = 1; d <= cfg.days; d++ ){
            int cx = cfg.startX, cy = cfg.startY, cMin = DAY_START;
            int prevMin = cMin;
            int stepsInDay = 0;

            while( stepsInDay < maxSteps ){
                int bestK = -1;
                double bCost = 1e18;
                int bArr = 0, bSt = 0, bDep = 0, bCrowd = 0;
                double bDistKm = 0.0;

                for( int k = 0; k < (int)candIdx.size(); k++ ){
                    if( gUsed[k] ) continue;
                    int arr, st, dep, crowd;
                    double distKm, cost;
                    if( tryVisit( cx, cy, cMin, candIdx[k], arr, st, dep, distKm, crowd, cost ) ){
                        if( hasBudget && ( gCost + cost > cfg.maxBudget + 1e-9 ) ) continue;
                        if( cost < bCost ){
                            bCost = cost;
                            bestK = k;
                            bArr = arr; bSt = st; bDep = dep;
                            bDistKm = distKm; bCrowd = crowd;
                        }
                    }
                }
                if( bestK == -1 ) break;
                if( bDep <= prevMin ) break;

                gUsed[bestK] = true;
                int sIdx = candIdx[bestK];
                gPlan.push_back( { d, sIdx, bArr, bSt, bDep, bDistKm, bCrowd, bCost } );
                gCost += bCost;
                cx = spots[sIdx].x;
                cy = spots[sIdx].y;
                cMin = bDep;
                prevMin = cMin;
                stepsInDay++;
            }
        }
        bestPlan = gPlan;
        bestCost = gCost;
    }

    // Relax the day boundaries, waiting and opening-hour constraints.
    // Each visit must consume at least its duration + minimum incoming travel.
    // Pooling the available minutes cannot underestimate achievable visits.
    int calcMaxAdditionalSpots(int day, int cMin, double curCost) {
        long long remainingTime = max(0, DAY_END - cMin) +
            1LL * max(0, cfg.days - day) * (DAY_END - DAY_START);
        int countByTime = 0;
        for (int k : timeOrder) {
            if (used[k]) continue;
            if (minSpotMinutes[k] > remainingTime) break;
            remainingTime -= minSpotMinutes[k];
            ++countByTime;
        }
        if (cfg.maxBudget <= 0.0) return countByTime;

        double remainingBudget = cfg.maxBudget - curCost;
        int countByBudget = 0;
        for (int k : costOrder) {
            if (used[k]) continue;
            if (minSpotCost[k] > remainingBudget + 1e-9) break;
            remainingBudget -= minSpotCost[k];
            ++countByBudget;
        }
        return min(countByTime, countByBudget);
    }

    double calcMinAdditionalCost(int needed) {
        if (needed <= 0) return 0.0;
        double sum = 0.0;
        for (int k : costOrder) {
            if (used[k]) continue;
            sum += minSpotCost[k];
            if (--needed == 0) return sum;
        }
        return 1e18;
    }

    void dfs(int day, int cx, int cy, int cMin, double curCost) {
        if (timedOut) return;
        // Check periodically to avoid timing overhead at every node.
        if (SEARCH_LIMIT_MS > 0 && (nodesExplored % 1024 == 0) &&
            chrono::duration<double, milli>(chrono::steady_clock::now() - searchStart).count()
                >= SEARCH_LIMIT_MS) {
            timedOut = true;
            return;
        }
        nodesExplored++;

        int curCnt = (int)curPlan.size();
        int bestCnt = (int)bestPlan.size();

        // Update the best solution found so far.
        if (curCnt > bestCnt ||
            (curCnt == bestCnt && curCost < bestCost - 1e-9)) {
            bestPlan = curPlan;
            bestCost = curCost;
            bestCnt = curCnt;
        }

        if (day > cfg.days) return;

        // Memoization: if this exact state was reached before at an equal
        // or lower cost, exploring it again cannot improve the result.
        string stateKey = getStateKey(day, cx, cy, cMin);
        auto memoIt = memo.find(stateKey);

        if (memoIt != memo.end() &&
            memoIt->second <= curCost + 1e-9) {
            nodesPruned++;
            return;
        }

        // Branch and Bound: optimistic upper bound on additional visits.
        int maxAdd = calcMaxAdditionalSpots(day, cMin, curCost);

        if (curCnt + maxAdd < bestCnt) {
            nodesPruned++;
            return;
        }

        // If we can only tie the best visit count, check the cost lower bound.
        if (curCnt + maxAdd == bestCnt) {
            int needed = bestCnt - curCnt;
            double lbAdditionalCost = calcMinAdditionalCost(needed);

            if (curCost + lbAdditionalCost >= bestCost - 1e-9) {
                nodesPruned++;
                return;
            }
        }

        // Store only states that survive the bounds. Stop adding new states
        // at the memory cap. Skipping a cache insertion does not prune a branch.
        if (memoIt != memo.end()) {
            memoIt->second = curCost;
        } else if (memo.size() < MAX_MEMO_STATES) {
            memo.emplace(std::move(stateKey), curCost);
        }

        // Generate all feasible next visits.
        bool hasBudget = (cfg.maxBudget > 0.0);
        vector<CandidateMove> moves;

        for (int k = 0; k < (int)candIdx.size(); k++) {
            if (used[k]) continue;

            int arr, st, dep, crowd;
            double distKm, cost;

            if (tryVisit(cx, cy, cMin, candIdx[k],
                         arr, st, dep, distKm, crowd, cost)) {

                if (hasBudget &&
                    curCost + cost > cfg.maxBudget + 1e-9) {
                    continue;
                }

                moves.push_back({
                    k, arr, st, dep, crowd, distKm, cost
                });
            }
        }

        // Explore lower-cost moves first to find good solutions earlier.
        sort(moves.begin(), moves.end(),
             [](const CandidateMove& a, const CandidateMove& b) {
                 return a.cost < b.cost;
             });

        // DFS: visit one candidate, recurse, then backtrack.
        for (const auto& m : moves) {
            used[m.k] = true;

            int sIdx = candIdx[m.k];

            curPlan.push_back({
                day, sIdx,
                m.arr, m.st, m.dep,
                m.distKm, m.crowd, m.cost
            });

            dfs(day, spots[sIdx].x, spots[sIdx].y,
                m.dep, curCost + m.cost);

            curPlan.pop_back();
            used[m.k] = false;
            if (timedOut) return;
        }

        // Moving to the next day always increases 'day', so this transition
        // cannot create an infinite recursion. Allow it even if this day had
        // no visits, so the search does not get stuck on an empty day.
        if (day < cfg.days && curCnt < (int)candIdx.size()) {
            dfs(day + 1, cfg.startX, cfg.startY, DAY_START, curCost);
        }
    }
};

