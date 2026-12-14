#define main planner_native_main
#include "app.cpp"
#undef main
#include <cassert>

void check(const Result& r,const UserConfig& c){
    set<int> usedIds; int day=0, x=0,y=0,t=0;double cost=0;
    for(const auto& p:r.steps){
        const auto& s=spots[p.spotIdx];
        assert(p.day>=1&&p.day<=c.days&&p.day>=day);
        if(p.day!=day){day=p.day;x=c.startX;y=c.startY;t=DAY_START;}
        assert(find(c.wantIds.begin(),c.wantIds.end(),s.id)!=c.wantIds.end());
        assert(usedIds.insert(s.id).second);
        int a,b,e,crowd;double dist,stepCost;
        assert(tryVisit(x,y,t,p.spotIdx,a,b,e,dist,crowd,stepCost));
        assert(a==p.arrMin&&b==p.startMin&&e==p.depMin&&crowd==p.crowd);
        assert(abs(dist-p.distKm)<1e-8&&abs(stepCost-p.cost)<1e-8);
        cost+=stepCost;x=s.x;y=s.y;t=e;
    }
    assert(abs(cost-r.cost)<1e-7);
    assert(c.maxBudget<=0||cost<=c.maxBudget+1e-7);
}
int main(){
    init();assert(spotCnt==29);
    auto train=startFrom({"name","s88","24.137","120.687","9","11"});assert(train.x==10&&train.y==11);
    auto nchu=startFrom({"name","s130","24.137","120.687","9","11"});assert(nchu.x==9&&nchu.y==12);
    auto nearest=startFrom({"geo","s0","24.12408","120.67506","9","11"});assert(nearest.id==130);
    UserConfig c;c.wantIds={0,3,6,7,48};
    auto d=runDfs(c),g=runGreedy(c),b=runBfs(c);check(d,c);check(g,c);check(b,c);
    assert(d.optimal&&b.optimal&&d.steps.size()==5&&b.steps.size()==5&&abs(d.cost-182.2)<1e-7&&abs(b.cost-d.cost)<1e-7);
    c.days=4;c.wantIds=preset10;d=runDfs(c);b=runBfs(c);check(d,c);check(b,c);
    assert(d.optimal&&b.optimal&&d.steps.size()==10&&b.steps.size()==10&&abs(d.cost-659.4)<1e-7&&abs(b.cost-d.cost)<1e-7);
    assert(b.steps.front().day==1&&b.steps.back().day==4);
    // This exact run exceeds the old 500k generated-state cap.
    c.wantIds.push_back(3);b=runBfs(c);d=runDfs(c);check(b,c);check(d,c);
    assert(b.optimal&&d.optimal&&b.steps.size()==11&&b.generated>500000&&abs(b.cost-d.cost)<1e-7);
    cout<<"11 spots/4 days: BFS="<<b.cost<<", DFS="<<d.cost<<", generated="<<b.generated<<"\n";
    c.days=2;c.wantIds.clear();for(int i=0;i<spotCnt;i++)if(spots[i].id!=130)c.wantIds.push_back(spots[i].id);
    g=runGreedy(c);check(g,c);assert(g.steps.size()==7&&abs(g.cost-323.1)<1e-7);
    c.days=1;c.maxBudget=1;c.wantIds={0,130};for(auto r:{runDfs(c),runGreedy(c),runBfs(c)}){check(r,c);assert(r.steps.empty());}
    c.maxBudget=0;c.wantIds={130};for(auto r:{runDfs(c),runGreedy(c),runBfs(c)}){check(r,c);assert(r.steps.size()==1);}
    // Exact multi-day case: 3 visits cannot be achieved on one day in this model.
    c.days=2;c.maxBudget=0;c.wantIds={16,83,125};
    d=runDfs(c);b=runBfs(c);g=runGreedy(c);
    check(d,c);check(b,c);check(g,c);
    assert(d.optimal&&b.optimal&&b.steps.size()==3&&abs(b.cost-350.0)<1e-7);
    assert(b.steps.front().day==1&&b.steps.back().day==2&&b.solutionSource=="BFS search");
    // State-limit and time-limit semantics are identical for all three solvers.
    for(int algo=0;algo<3;algo++) {
        SearchBudget limit;limit.stateLimit=2;
        auto r=algo==0?runDfs(c,limit):algo==1?runGreedy(c,limit):runBfs(c,limit);
        check(r,c);assert(r.status=="STATE LIMIT"&&r.generated==2&&!r.optimal);
        SearchBudget expired;expired.timeLimitMs=5000;expired.start-=chrono::seconds(6);
        r=algo==0?runDfs(c,expired):algo==1?runGreedy(c,expired):runBfs(c,expired);
        check(r,c);assert(r.status=="TIME LIMIT"&&r.generated==0&&!r.optimal);
    }
    // Larger cases: BFS must retain at least the common feasible seed.
    c.wantIds.clear();for(int i=0;i<spotCnt;i++)if(spots[i].id!=130)c.wantIds.push_back(spots[i].id);
    for(int days:{2,3,4}) {
        c.days=days;g=runGreedy(c);SearchBudget bb,dd;bb.stateLimit=500000;dd.stateLimit=500000;b=runBfs(c,bb);d=runDfs(c,dd);
        check(b,c);check(d,c);check(g,c);
        for(const auto& r:{b,d}) {
            assert(r.generated<=500000);
            assert(r.steps.size()>g.steps.size()||(r.steps.size()==g.steps.size()&&r.cost<=g.cost+1e-7));
        }
        assert(b.steps.front().day==1&&b.steps.back().day>1);
    }
    assert(SEARCH_LIMIT_MS==0&&SEARCH_STATE_LIMIT==0);
    // Full search: independent BFS improves the seed and supports multiple days.
    c.days=3;c.wantIds={0,3,6,7,48,16,83};
    d=runDfs(c);b=runBfs(c);check(d,c);check(b,c);
    assert(b.optimal&&d.optimal&&b.steps.size()==7&&abs(b.cost-d.cost)<1e-7);
    assert(b.nodes>0&&b.pruned>0&&b.solutionSource=="BFS search");
    cout<<"7 spots/3 days exact: DFS="<<d.cost<<", BFS="<<b.cost<<", BFS states="<<b.generated<<", duplicates="<<b.pruned<<"\n";
    for(auto& p:b.steps)cout<<p.day<<":"<<spots[p.spotIdx].id<<" ";cout<<"\n";
    auto single=string(planner_solve("2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|bfs|0"));
    assert(single.find("BFS + Memo + Greedy seed")!=string::npos&&single.find("DFS + Branch &amp; Bound")==string::npos);
    assert(string(planner_preview("xy|s0|24.137|120.687|31|11")).find("error")!=string::npos);
    assert(string(planner_solve("2|0|custom||name|s0|24.137|120.687|9|11")).find("error")!=string::npos);
    cout<<"PASS: location matching, original 5/10/28 cases, optional NCHU, budget, validation, itinerary consistency, shared limits and multi-day BFS\n";
}
