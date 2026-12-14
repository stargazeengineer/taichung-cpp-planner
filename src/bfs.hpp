#pragma once
#include "dfs.hpp"
const size_t MAX_STORED_STATES = 500000;
struct BFSNode {
    int day = 1, cx = 0, cy = 0, cMin = DAY_START;
    int visitedCount = 0;
    bitset<MAXN> used;
    double cost = 0.0;
    size_t parent = numeric_limits<size_t>::max();
    PlanStep step{}; // spotIdx == -1 denotes root or a next-day transition.
};

struct BFSSolver {
    UserConfig cfg;
    vector<int> candIdx;
    vector<BFSNode> states; // parent indices remain valid across reallocations
    queue<size_t> pending; // FIFO: breadth-first exploration
    vector<PlanStep> bestPlan;
    double bestCost = 0.0;
    size_t bestId = 0, peakQueue = 0;
    long long nodesExplored = 0, nodesPruned = 0;
    long long candidatesChecked = 0, candidatesRejected = 0;
    bool timedOut = false, stateLimitReached = false;
    chrono::steady_clock::time_point searchStart;

    explicit BFSSolver(const UserConfig& c) : cfg(c) {
        // One physical attraction may be visited at most once. Ignore duplicate IDs.
        bitset<MAXN> seen;
        for (int id : cfg.wantIds) {
            int idx = findSpotIdxById(id);
            if (idx >= 0 && !seen.test(idx)) {
                seen.set(idx);
                candIdx.push_back(idx);
            }
        }
    }

    bool timeLimitReached() {
        if (SEARCH_LIMIT_MS > 0 &&
            chrono::duration<double, milli>(chrono::steady_clock::now() - searchStart).count() >= SEARCH_LIMIT_MS) {
            timedOut = true;
            return true;
        }
        return false;
    }

    bool enqueue(const BFSNode& child) {
        if (timeLimitReached()) return false;
        if (MAX_STORED_STATES > 0 && states.size() >= MAX_STORED_STATES) {
            stateLimitReached = true;
            return false;
        }
        size_t id = states.size();
        states.push_back(child);
        pending.push(id);
        peakQueue = max(peakQueue, pending.size());
        const BFSNode& best = states[bestId];
        if (child.visitedCount > best.visitedCount ||
            (child.visitedCount == best.visitedCount && child.cost < best.cost - 1e-9)) {
            bestId = id;
        }
        return true;
    }

    void solve() {
        BFSNode root;
        root.cx = cfg.startX;
        root.cy = cfg.startY;
        root.step.spotIdx = -1;
        states.push_back(root);
        pending.push(0);
        peakQueue = 1;

        bool hasBudget = cfg.maxBudget > 0.0;
        while (!pending.empty() && !timedOut && !stateLimitReached) {
            if (timeLimitReached()) break;
            size_t id = pending.front();
            pending.pop();
            // Copy: appending a child can reallocate the state pool.
            BFSNode cur = states[id];
            ++nodesExplored;
            if (cur.visitedCount == (int)candIdx.size()) continue;

            vector<CandidateMove> moves;
            for (int k = 0; k < (int)candIdx.size(); ++k) {
                if (cur.used.test(k)) continue;
                ++candidatesChecked;
                int arr, st, dep, crowd;
                double distKm, cost;
                if (!tryVisit(cur.cx, cur.cy, cur.cMin, candIdx[k],
                              arr, st, dep, distKm, crowd, cost) ||
                    (hasBudget && cur.cost + cost > cfg.maxBudget + 1e-9)) {
                    ++candidatesRejected;
                    continue;
                }
                moves.push_back({k, arr, st, dep, crowd, distKm, cost});
            }

            // Same sibling ordering as the existing DFS solver; all feasible
            // children are enqueued, not just the cheapest one (not Greedy).
            sort(moves.begin(), moves.end(), [](const CandidateMove& a, const CandidateMove& b) {
                return a.cost < b.cost;
            });
            for (const auto& m : moves) {
                int sIdx = candIdx[m.k];
                BFSNode child = cur;
                child.used.set(m.k);
                ++child.visitedCount;
                child.cx = spots[sIdx].x;
                child.cy = spots[sIdx].y;
                child.cMin = m.dep;
                child.cost += m.cost;
                child.parent = id;
                child.step = {cur.day, sIdx, m.arr, m.st, m.dep,
                              m.distKm, m.crowd, m.cost};
                if (!enqueue(child)) break;
            }
            if (timedOut || stateLimitReached) break;

            // Identical day-reset policy to DFS, even when the day is empty.
            if (cur.day < cfg.days) {
                BFSNode child = cur;
                ++child.day;
                child.cx = cfg.startX;
                child.cy = cfg.startY;
                child.cMin = DAY_START;
                child.parent = id;
                child.step = {};
                child.step.spotIdx = -1;
                if (!enqueue(child)) break;
            }
        }

        // Recover the best path by following parent indices back to the root.
        bestCost = states[bestId].cost;
        for (size_t id = bestId; id != numeric_limits<size_t>::max(); id = states[id].parent) {
            if (states[id].step.spotIdx >= 0) bestPlan.push_back(states[id].step);
        }
        reverse(bestPlan.begin(), bestPlan.end());
    }
};

