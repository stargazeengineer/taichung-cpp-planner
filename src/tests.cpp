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

// Independent exhaustive oracle: no memo, no bounds, no daily decomposition.
pair<int,double> brute(const UserConfig& c){
    vector<int> ids;for(int id:c.wantIds)ids.push_back(findSpotIdxById(id));
    pair<int,double> best{0,0};
    auto rec=[&](auto&& self,int day,int x,int y,int t,unsigned mask,int count,double cost)->void{
        if(count>best.first||(count==best.first&&cost<best.second-1e-9))best={count,cost};
        if(count==(int)ids.size())return;
        for(int k=0;k<(int)ids.size();k++)if(!(mask&(1u<<k))){
            int a,b,e,p;double dist,cc;
            if(tryVisit(x,y,t,ids[k],a,b,e,dist,p,cc)&&(c.maxBudget<=0||cost+cc<=c.maxBudget+1e-9)){
                const auto&s=spots[ids[k]];self(self,day,s.x,s.y,e,mask|(1u<<k),count+1,cost+cc);
            }
        }
        if(day<c.days)self(self,day+1,c.startX,c.startY,DAY_START,mask,count,cost);
    };rec(rec,1,c.startX,c.startY,DAY_START,0,0,0);return best;
}
int main(){
    init();assert(spotCnt==29);
    auto train=startFrom({"name","s88","24.137","120.687","9","11"});assert(train.x==10&&train.y==11);
    auto nchu=startFrom({"name","s130","24.137","120.686","9","11"});assert(nchu.x==9&&nchu.y==12);
    auto nearest=startFrom({"geo","s0","24.12408","120.67506","9","11"});assert(nearest.id==130);
    UserConfig c;c.wantIds={0,3,6,7,48};
    auto exact=[&](int count,double cost){auto d=runDfs(c),b=runBfs(c);check(d,c);check(b,c);
        assert(d.optimal&&b.optimal&&b.steps.size()==(size_t)count&&d.steps.size()==(size_t)count&&abs(b.cost-cost)<1e-7&&abs(d.cost-cost)<1e-7);
        cout<<c.wantIds.size()<<" spots/"<<c.days<<" days: BFS="<<b.cost<<", DFS="<<d.cost<<", BFS states="<<b.generated<<", ms="<<b.ms<<"\n";return b;};
    exact(5,182.2);
    SearchBudget previewBudget;int previews=0;
    auto previewFinal=runBfs(c,previewBudget,true,[&](const BFSSolver& partial){auto snapshot=bfsSnapshot(partial,true);check(snapshot,c);assert(!snapshot.optimal&&snapshot.status=="RUNNING (not proven optimal)");++previews;});
    assert(previews>0&&previewFinal.optimal);
    c.days=2;c.wantIds={16,83,125};auto b=exact(3,350.0);assert(b.steps.front().day==1&&b.steps.back().day==2);
    c.days=3;c.wantIds={0,3,6,7,48,16,83};exact(7,277.0);
    c.days=4;c.wantIds=preset10;b=exact(10,659.4);assert(b.steps.back().day==4);
    c.wantIds.push_back(3);exact(11,690.9);
    // Compare both BFS variants to the independent brute-force oracle over
    // small cases with distinct origins, budgets, night-market constraints.
    vector<vector<int>> sets={{0,3,6,7,48},{16,83,125},{0,55,88,95,52},{130,17,22,108,91},{35,41,72,77,125},{0,6,16,17,48,83}};
    int cases=0;
    for(auto ids:sets)for(int days:{1,2,3})for(double cap:{0.,100.,250.}){
        c.wantIds=ids;c.days=days;c.maxBudget=cap;c.startX=days==3?6:9;c.startY=days==3?8:11;
        auto oracle=brute(c);SearchBudget plainBudget;auto plain=runBfs(c,plainBudget,false);b=runBfs(c);auto d=runDfs(c);SearchBudget noBoundsBudget;auto dPlain=runDfs(c,noBoundsBudget,false);
        assert(dPlain.boundPruned==0&&dPlain.boundsEnabled==0&&d.boundsEnabled==1);
        assert(d.pruned==d.memoPruned+d.boundPruned&&dPlain.pruned==dPlain.memoPruned);
        for(auto r:{b,plain,d,dPlain}){check(r,c);assert(r.optimal&&r.steps.size()==(size_t)oracle.first&&abs(r.cost-oracle.second)<1e-7);}
        ++cases;
    }
    cout<<"Independent oracle: "<<cases<<" cases passed\n";
    c.days=4;c.maxBudget=0;c.startX=9;c.startY=11;c.wantIds.clear();for(int i=0;i<spotCnt;i++)if(spots[i].id!=130)c.wantIds.push_back(spots[i].id);
    auto g=runGreedy(c);check(g,c);assert(g.steps.size()==18);
    SearchBudget shortRun;shortRun.timeLimitMs=1500;b=runBfs(c,shortRun);check(b,c);
    cout<<"28 spots/4 days diagnostic: BFS "<<b.steps.size()<<", cost "<<b.cost<<", "<<b.status<<", "<<b.solutionSource<<"; Greedy "<<g.steps.size()<<"\n";
    // A limited run is valid, but never claims exactness if interrupted.
    for(int algo=0;algo<3;algo++){
        SearchBudget limit;limit.stateLimit=2;auto r=algo==0?runDfs(c,limit):algo==1?runGreedy(c,limit):runBfs(c,limit);check(r,c);assert(r.status=="STATE LIMIT"&&r.generated==2&&!r.optimal);
        SearchBudget expired;expired.timeLimitMs=1;expired.start-=chrono::seconds(1);r=algo==0?runDfs(c,expired):algo==1?runGreedy(c,expired):runBfs(c,expired);check(r,c);assert(r.status=="TIME LIMIT"&&r.generated==0&&!r.optimal);
    }
    SearchBudget limitPlain;limitPlain.stateLimit=2;auto stoppedPlain=runDfs(c,limitPlain,false);check(stoppedPlain,c);assert(!stoppedPlain.optimal&&stoppedPlain.status=="STATE LIMIT"&&stoppedPlain.boundPruned==0);
    assert(SEARCH_LIMIT_MS==0&&SEARCH_STATE_LIMIT==0);
    c=UserConfig{};c.wantIds={0,3,6,7,48};SearchBudget noBoundsBudget;auto without=runDfs(c,noBoundsBudget,false);auto with=runDfs(c);check(without,c);check(with,c);
    assert(with.boundPruned>0&&without.boundPruned==0&&without.optimal&&with.optimal&&abs(without.cost-182.2)<1e-7&&abs(with.cost-without.cost)<1e-7);
    cout<<"DFS toggle: bounds ON nodes="<<with.nodes<<", bounds pruned="<<with.boundPruned<<", memo pruned="<<with.memoPruned<<"; OFF nodes="<<without.nodes<<", bounds pruned="<<without.boundPruned<<", memo pruned="<<without.memoPruned<<"\n";
    auto dfsOnly=string(planner_solve("2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|dfsplain|0"));
    assert(dfsOnly.find("DFS + Memo (no B&amp;B)")!=string::npos&&dfsOnly.find("DFS + Branch &amp; Bound")==string::npos);
    auto all5=string(planner_solve("2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|all5|0"));
    assert(all5.find("DFS + Memo (no B&amp;B)")!=string::npos&&all5.find("BFS + Memo (daily, no B&amp;B)")!=string::npos&&all5.find("DFS + Branch &amp; Bound")!=string::npos);
    assert(page().find("V6")!=string::npos);

    auto single=string(planner_solve("2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|bfs|0"));
    assert(single.find("BFS + Memo + B&amp;B (daily)")!=string::npos&&single.find("DFS + Branch &amp; Bound")==string::npos);
    assert(string(planner_solve("2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|bfsplain|0")).find("BFS + Memo (daily, no B&amp;B)")!=string::npos);
    assert(string(planner_preview("xy|s0|24.137|120.687|31|11")).find("error")!=string::npos);
    assert(string(planner_solve("2|0|custom||name|s0|24.137|120.687|9|11")).find("error")!=string::npos);
    cout<<"PASS: exact daily BFS, independent oracle, multi-day plans, valid totals, UI, shared limits\n";
}
