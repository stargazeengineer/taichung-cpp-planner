#pragma once
#include "model.hpp"
struct PlanResult {
    vector<PlanStep> ans;
    size_t requestedCount = 0;
    double totCost = 0.0;
    double totDistKm = 0.0;
    int totCrowd = 0;
    long long nodesExplored = 0;
    long long nodesPruned = 0; // Greedy does not perform branch pruning.
    long long candidatesChecked = 0;
    long long candidatesRejected = 0;
};

PlanResult buildGreedyPlan(const UserConfig& cfg, SearchBudget& budget) {
    PlanResult result;

    vector<int> candIdx;

    for (int id : cfg.wantIds) {
        int idx = findSpotIdxById(id);

        if (idx != -1)
            candIdx.push_back(idx);
    }

    result.requestedCount = candIdx.size();
    vector<bool> used(candIdx.size(), false);

    bool hasBudget = (cfg.maxBudget > 0.0);

    for (int d = 1; d <= cfg.days; d++) {
        if (!budget.admit()) return result; // daily initial state
        int cx = cfg.startX;
        int cy = cfg.startY;
        int cMin = DAY_START;

        while (true) {
            if (!budget.checkTime()) return result;
            // One itinerary state: the initial position or a state after a visit.
            ++result.nodesExplored;
            int bestK = -1;
            double bestCost = 1e18;

            int bArr = 0;
            int bSt = 0;
            int bDep = 0;
            int bCrowd = 0;

            double bDistKm = 0.0;

            for (int k = 0; k < (int)candIdx.size(); k++) {
                if (used[k])
                    continue;
                if (!budget.checkTime()) return result;

                result.candidatesChecked++;

                int arr, st, dep, crowd;
                double distKm, cost;

                if (!tryVisit(
                    cx, cy, cMin,
                    candIdx[k],
                    arr, st, dep,
                    distKm, crowd, cost
                )) {
                    result.candidatesRejected++;
                    continue;
                }

                if (hasBudget &&
                    result.totCost + cost > cfg.maxBudget + 1e-9) {
                    result.candidatesRejected++;
                    continue;
                }

                if (cost < bestCost) {
                    bestCost = cost;
                    bestK = k;

                    bArr = arr;
                    bSt = st;
                    bDep = dep;
                    bDistKm = distKm;
                    bCrowd = crowd;
                }
            }

            if (bestK == -1)
                break;

            if (!budget.admit()) return result; // selected visit state
            used[bestK] = true;

            int sIdx = candIdx[bestK];

            result.ans.push_back({
                d,
                sIdx,
                bArr,
                bSt,
                bDep,
                bDistKm,
                bCrowd,
                bestCost
            });

            result.totCost += bestCost;
            result.totDistKm += bDistKm;
            result.totCrowd += bCrowd;

            cx = spots[sIdx].x;
            cy = spots[sIdx].y;
            cMin = bDep;
        }
    }

    return result;
}


