#pragma once
#include "dfs.hpp"
#include <functional>

// Exact two-stage breadth-first search for the existing model: each day starts
// at the same position/time and there is no overnight/return-trip cost.
// Stage 1: BFS over feasible single-day visits. For a set of attractions keep
// its cheapest daily itinerary. Stage 2: BFS over disjoint daily sets.
// A bounded or interrupted search is NOT an optimality certificate.
using BfsMask = bitset<MAXN>;
struct DayKey {
    BfsMask used;
    int last, time;
    bool operator==(const DayKey& b) const {return used==b.used && last==b.last && time==b.time;}
};
struct DayKeyHash {
    size_t operator()(const DayKey& k) const {
        size_t h=hash<BfsMask>{}(k.used);
        for(int v:{k.last,k.time}) h ^= hash<int>{}(v)+size_t(0x9e3779b9)+(h<<6)+(h>>2);
        return h;
    }
};
struct DailyRoute {
    double cost=0;
    int count=0;
    array<uint8_t,MAXN> order{}; // indices into candIdx, not public attraction IDs
};
struct BFSSolver {
    UserConfig cfg;
    vector<int> candIdx;
    vector<PlanStep> bestPlan;
    double bestCost=0;
    size_t peakQueue=0, storedStates=0;
    long long nodesExplored=0,nodesPruned=0,candidatesChecked=0,candidatesRejected=0;
    SearchBudget& budget;
    string solutionSource="No feasible visits yet";
    bool exactComplete=false;
    bool useBounds=true;
    function<void(const BFSSolver&)> onProgress;
    chrono::steady_clock::time_point lastPublish{};
    // All complete daily routes are represented by the cheapest route per mask.
    unordered_map<BfsMask,DailyRoute> daily;
    struct RouteRef { BfsMask mask; const DailyRoute* route; };
    vector<RouteRef> routes;
    vector<int> minMinutes, timeOrder, costOrder;
    vector<double> minCosts;
    vector<array<double,MAXN>> travel = vector<array<double,MAXN>>(MAXN+1);
    vector<array<int,MAXN>> travelMin = vector<array<int,MAXN>>(MAXN+1);
    static constexpr int START=MAXN;

    BFSSolver(const UserConfig& c,SearchBudget& b,bool bounds=true):cfg(c),budget(b),useBounds(bounds){
        BfsMask seen;
        for(int id:c.wantIds){int i=findSpotIdxById(id);if(i>=0&&!seen.test(i)){seen.set(i);candIdx.push_back(i);}}
        const int n=(int)candIdx.size();
        minMinutes.resize(n);minCosts.resize(n);timeOrder.resize(n);costOrder.resize(n);
        iota(timeOrder.begin(),timeOrder.end(),0);iota(costOrder.begin(),costOrder.end(),0);
        for(int k=0;k<n;k++){
            const auto& s=spots[candIdx[k]];
            double lo=calcDist(c.startX,c.startY,s.x,s.y);
            for(int j=0;j<=n;j++){
                int from=j==n?START:j;
                int x=j==n?c.startX:spots[candIdx[j]].x;
                int y=j==n?c.startY:spots[candIdx[j]].y;
                double km=calcDist(x,y,s.x,s.y);
                travel[from][k]=km;travelMin[from][k]=(int)round(km*MIN_PER_KM);
                if(j!=k)lo=min(lo,km);
            }
            minMinutes[k]=s.dur+(int)round(lo*MIN_PER_KM);
            minCosts[k]=min({s.mCrowd,s.aCrowd,s.eCrowd})+DIST_WEIGHT*lo;
        }
        sort(timeOrder.begin(),timeOrder.end(),[&](int a,int b){return minMinutes[a]<minMinutes[b];});
        sort(costOrder.begin(),costOrder.end(),[&](int a,int b){return minCosts[a]<minCosts[b];});
        bestPlan.reserve(n);
    }
    void publish(bool force=false){
        if(!onProgress)return;
        auto now=chrono::steady_clock::now();
        if(force||now-lastPublish>=chrono::milliseconds(500)){lastPublish=now;onProgress(*this);}
    }
    bool visit(int from,int time,int k,int day,PlanStep& step)const{
        int idx=candIdx[k];const auto&s=spots[idx];
        int arr=time+travelMin[from][k],st=max(arr,s.openH*60),dep=st+s.dur;
        if(dep>s.closeH*60||dep>DAY_END||arr>=s.closeH*60)return false;
        int crowd=getCrowd(s,st);double km=travel[from][k];
        step={day,idx,arr,st,dep,km,crowd,crowd+DIST_WEIGHT*km};return true;
    }
    bool better(size_t count,double cost)const{
        return count>bestPlan.size()||(count==bestPlan.size()&&cost<bestCost-1e-9);
    }
    // All route schedules start at the same origin. Rebuild and validate the
    // actual visit steps, not merely the cost stored in a hash table.
    template<class It> void consider(It begin,It end,const string& source){
        size_t count=0;double cost=0;for(auto i=begin;i!=end;++i){count+=(*i)->count;cost+=(*i)->cost;}
        if(!better(count,cost))return;
        vector<PlanStep> p;p.reserve(count);int day=0;
        BfsMask used;
        for(auto i=begin;i!=end;++i){++day;int from=START,t=DAY_START;const auto&r=**i;
            for(int j=0;j<r.count;j++){int k=r.order[j];PlanStep step;
                if(used.test(k)||!visit(from,t,k,day,step))throw logic_error("BFS route reconstruction failed");
                used.set(k);p.push_back(step);from=k;t=step.depMin;
            }
        }
        double actual=0;for(auto&s:p)actual+=s.cost;
        if(abs(actual-cost)>1e-7||(cfg.maxBudget>0&&actual>cfg.maxBudget+1e-9)||day>cfg.days)throw logic_error("BFS totals invalid");
        bestPlan=move(p);bestCost=actual;solutionSource=source;
    }
    void remember(const BfsMask& mask,const DailyRoute& r){
        auto it=daily.find(mask);
        if(it==daily.end())daily.emplace(mask,r);
        else if(r.cost<it->second.cost-1e-9)it->second=r;
        if(better(r.count,r.cost)){
            const DailyRoute* one[]={&r};consider(begin(one),end(one),"BFS single-day search");
        }
    }
    void enumerateDays(){
        // Each layer adds exactly one visit. Previous layers are discarded.
        using Layer=unordered_map<DayKey,DailyRoute,DayKeyHash>;
        Layer current,next;
        if(!budget.admit())return;
        current.emplace(DayKey{BfsMask{},START,DAY_START},DailyRoute{});
        while(!current.empty()&&!budget.stopped()){
            peakQueue=max(peakQueue,current.size());
            for(const auto& kv:current){
                if(!budget.checkTime())return;
                const auto& key=kv.first;const auto& path=kv.second;++nodesExplored;
                for(int k=0;k<(int)candIdx.size();k++){
                    if(key.used.test(k))continue;
                    ++candidatesChecked;PlanStep s;
                    if(!visit(key.last,key.time,k,1,s)||(cfg.maxBudget>0&&path.cost+s.cost>cfg.maxBudget+1e-9)){++candidatesRejected;continue;}
                    if(!budget.admit())return;
                    DayKey nk{key.used,k,s.depMin};nk.used.set(k);
                    DailyRoute child=path;child.order[child.count++]=(uint8_t)k;child.cost+=s.cost;
                    remember(nk.used,child);
                    auto it=next.find(nk);
                    if(it==next.end())next.emplace(nk,child);
                    else{++nodesPruned;if(child.cost<it->second.cost-1e-9)it->second=child;}
                    peakQueue=max(peakQueue,current.size()+next.size());
                    storedStates=max(storedStates,current.size()+next.size()+daily.size());
                }
            }
            storedStates=max(storedStates,current.size()+next.size()+daily.size());
            current.swap(next);next.clear();
        }
    }
    // A real multi-day feasible incumbent assembled from the discovered BFS
    // daily routes, not the original one-attraction-at-a-time Greedy solver.
    // This completion is heuristic; it does not certify optimality.
    void prepareRoutes(){
        routes.reserve(daily.size());for(const auto& kv:daily)routes.push_back({kv.first,&kv.second});
        sort(routes.begin(),routes.end(),[](const RouteRef&a,const RouteRef&b){
            if(a.route->count!=b.route->count)return a.route->count>b.route->count;
            if(a.route->cost!=b.route->cost)return a.route->cost<b.route->cost;
            return lexicographical_compare(a.route->order.begin(),a.route->order.begin()+a.route->count,b.route->order.begin(),b.route->order.begin()+b.route->count);
        });
        BfsMask used;double cost=0;vector<const DailyRoute*> p;p.reserve(cfg.days);
        for(int day=0;day<cfg.days;day++){
            auto it=find_if(routes.begin(),routes.end(),[&](const RouteRef&r){return (r.mask&used).none()&&(cfg.maxBudget<=0||cost+r.route->cost<=cfg.maxBudget+1e-9);});
            if(it==routes.end())break;
            used|=it->mask;cost+=it->route->cost;p.push_back(it->route);
        }
        consider(p.begin(),p.end(),"BFS daily routes + heuristic combination");
    }
    // Safe upper bound: relax daily boundaries and sum minimum travel+visit
    // durations; optionally relax budget independently. No fixed search cap.
    int upper(const BfsMask& used,int days,double cost)const{
        long long mins=1LL*days*(DAY_END-DAY_START);int n=0;
        for(int k:timeOrder)if(!used.test(k)){if(minMinutes[k]>mins)break;mins-=minMinutes[k];++n;}
        if(cfg.maxBudget<=0)return n;
        double rem=cfg.maxBudget-cost;int m=0;
        for(int k:costOrder)if(!used.test(k)){if(minCosts[k]>rem+1e-9)break;rem-=minCosts[k];++m;}
        return min(n,m);
    }
    double lower(const BfsMask& used,int needed)const{
        double x=0;for(int k:costOrder)if(needed>0&&!used.test(k)){x+=minCosts[k];--needed;}
        return needed>0?1e100:x;
    }
    struct Multi {
        double cost=0;
        vector<const DailyRoute*> path;
    };
    void combineDays(){
        // All future days reset to the same start. Equal union masks at the
        // same day layer have identical continuations: retain minimum cost.
        unordered_map<BfsMask,Multi> current,next;
        if(!budget.admit())return;
        current.emplace(BfsMask{},Multi{});
        for(int day=0;day<cfg.days&&!current.empty()&&!budget.stopped();day++){
            for(const auto& kv:current){
                if(!budget.checkTime())return;
                ++nodesExplored;const auto& used=kv.first;const auto& parent=kv.second;
                int cnt=(int)used.count(),maxCnt=useBounds?cnt+upper(used,cfg.days-day,parent.cost):cnt;
                if(useBounds&&(maxCnt<(int)bestPlan.size()||(maxCnt==(int)bestPlan.size()&&parent.cost+lower(used,maxCnt-cnt)>=bestCost-1e-9))){++nodesPruned;continue;}
                for(const auto& r:routes){
                    if(!budget.checkTime())return;
                    // The remaining days cannot each exceed the largest daily route.
                    if(useBounds&&cnt+r.route->count+(cfg.days-day-1)*routes.front().route->count<(int)bestPlan.size())break;
                    ++candidatesChecked;
                    if((used&r.mask).any()||(cfg.maxBudget>0&&parent.cost+r.route->cost>cfg.maxBudget+1e-9)){++candidatesRejected;continue;}
                    if(!budget.admit())return;
                    BfsMask mask=used|r.mask;double cost=parent.cost+r.route->cost;
                    int count=(int)mask.count();
                    int maxChild=useBounds?count+upper(mask,cfg.days-day-1,cost):count;
                    bool improves=better(count,cost);
                    if(useBounds&&!improves&&(maxChild<(int)bestPlan.size()||(maxChild==(int)bestPlan.size()&&cost+lower(mask,maxChild-count)>=bestCost-1e-9))){++nodesPruned;continue;}
                    Multi child=parent;child.cost=cost;child.path.push_back(r.route);
                    if(improves){consider(child.path.begin(),child.path.end(),"BFS multi-day search");publish();}
                    if(day+1==cfg.days||count==(int)candIdx.size())continue;
                    auto it=next.find(mask);
                    if(it==next.end())next.emplace(mask,move(child));
                    else{++nodesPruned;if(cost<it->second.cost-1e-9)it->second=move(child);}
                    peakQueue=max(peakQueue,current.size()+next.size());
                    storedStates=max(storedStates,current.size()+next.size()+daily.size());
                }
            }
            storedStates=max(storedStates,current.size()+next.size()+daily.size());current.swap(next);next.clear();
        }
    }
    void solve(){
        try{enumerateDays();}catch(const bad_alloc&){budget.memoryExhausted=true;}
        // Temporary frontier maps have been released, even on allocation failure.
        try{
            prepareRoutes();
            if(!budget.stopped()&&cfg.days>1&&!routes.empty())publish(true);
            if(!budget.stopped()&&cfg.days>1&&!routes.empty())combineDays();
        }catch(const bad_alloc&){budget.memoryExhausted=true;}
        storedStates=max(storedStates,daily.size());
        exactComplete=!budget.stopped();
        // A fully completed exact search proves the incumbent even if it was
        // originally assembled heuristically from BFS routes.
        if(exactComplete)solutionSource="BFS exact search (daily decomposition)";
    }
};
