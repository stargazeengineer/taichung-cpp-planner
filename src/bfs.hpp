#pragma once
#include "dfs.hpp"
struct BFSNode {
    int day = 1, cx = 0, cy = 0, cMin = DAY_START;
    int visitedCount = 0;
    bitset<MAXN> used;
    double cost = 0.0;
    size_t parent = numeric_limits<size_t>::max();
    PlanStep step{}; // spotIdx == -1 denotes root or a next-day transition.
};

// Identical states have the same possible future visits and future costs.
// The lower-cost arrival dominates; no approximate filtering is used.
struct BFSKey {
    bitset<MAXN> used;
    int day, cx, cy, time;
    bool operator==(const BFSKey& a) const {
        return used==a.used && day==a.day && cx==a.cx && cy==a.cy && time==a.time;
    }
};
struct BFSKeyHash {
    size_t operator()(const BFSKey& k) const {
        size_t h=hash<bitset<MAXN>>{}(k.used);
        for (int v : {k.day,k.cx,k.cy,k.time})
            h ^= hash<int>{}(v) + size_t(0x9e3779b9) + (h<<6) + (h>>2);
        return h;
    }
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
    SearchBudget& budget;
    bool bestFromBfs = false;
    // Every edge advances depth = visits + day - 1. Identical states therefore
    // occur at the same BFS level. Only the next-level hash map is necessary.
    unordered_map<BFSKey,size_t,BFSKeyHash> nextSeen;
    int expandingDepth = -1;

    BFSSolver(const UserConfig& c, SearchBudget& b) : cfg(c), budget(b) {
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

    bool enqueue(const BFSNode& child) {
        if (!budget.admit()) return false;
        BFSKey key{child.used,child.day,child.cx,child.cy,child.cMin};
        size_t id;
        auto it = nextSeen.find(key);
        if (it != nextSeen.end()) {
            ++nodesPruned; // exact duplicate/dominated arrivals, not B&B
            id = it->second;
            if (child.cost >= states[id].cost - 1e-9) return true;
            // The FIFO has not expanded this next-layer node yet.
            states[id] = child;
        } else {
            id = states.size();
            states.push_back(child);
            nextSeen.emplace(move(key),id);
            pending.push(id);
            peakQueue = max(peakQueue, pending.size());
        }
        size_t bestCount = bestFromBfs ? states[bestId].visitedCount : bestPlan.size();
        double incumbentCost = bestFromBfs ? states[bestId].cost : bestCost;
        if (child.visitedCount > (int)bestCount ||
            (child.visitedCount == (int)bestCount && child.cost < incumbentCost - 1e-9)) {
            bestId = id;
            bestFromBfs = true;
        }
        return true;
    }

    void solve() {
        // Same feasible initial solution as DFS; not added to the FIFO queue.
        auto g = buildGreedyPlan(cfg, budget);
        bestPlan = move(g.ans);
        bestCost = g.totCost;
        BFSNode root;
        root.cx = cfg.startX;
        root.cy = cfg.startY;
        root.step.spotIdx = -1;
        if (!enqueue(root)) return;

        bool hasBudget = cfg.maxBudget > 0.0;
        while (!pending.empty() && !budget.stopped()) {
            if (!budget.checkTime()) break;
            size_t id = pending.front();
            pending.pop();
            // Copy: appending a child can reallocate the state pool.
            BFSNode cur = states[id];
            int depth = cur.visitedCount + cur.day - 1;
            if (depth != expandingDepth) {
                nextSeen.clear();
                expandingDepth = depth;
            }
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
            if (budget.stopped()) break;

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
        if (!bestFromBfs) return; // keep the feasible seed if BFS did not improve it
        bestPlan.clear();
        bestCost = states[bestId].cost;
        for (size_t id = bestId; id != numeric_limits<size_t>::max(); id = states[id].parent) {
            if (states[id].step.spotIdx >= 0) bestPlan.push_back(states[id].step);
        }
        reverse(bestPlan.begin(), bestPlan.end());
    }
};

