// Integration check run by GitHub Actions after compiling WebAssembly.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const createPlanner = require('./dist/planner.js');
(async () => {
  const progress=[];
  const core = await createPlanner({wasmBinary:fs.readFileSync('./dist/planner.wasm'),onPartialResult:(html,count)=>progress.push({html,count})});
  const call=(fn,s)=>core.ccall(fn,'string',['string'],[s]);
  assert.match(call('planner_preview','name|s88|24.137|120.687|9|11'), /X = 10/);
  const html=call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11');
  const encoded=html.match(/<textarea hidden id='experiment'>(.*?)<\/textarea>/s)[1];
  const data=JSON.parse(encoded.replaceAll('&quot;','"').replaceAll('&#39;',"'").replaceAll('&lt;','<').replaceAll('&gt;','>').replaceAll('&amp;','&'));
  assert.equal(data.results.length,3);
  assert.deepEqual(progress.slice(0,2).map(x=>x.count),[1,2]);
  assert.equal(progress.at(-1).count,3);
  assert.ok(progress.some(x=>x.html.includes("RUNNING (not proven optimal)")));
  assert.match(progress[0].html,/Greedy/);
  for(const r of [data.results[0],data.results[2]]) {assert.equal(r.visited,5);assert.equal(r.optimal,true);assert.ok(Math.abs(r.cost-182.2)<1e-6);}
  assert.equal(data.config.time_limit_ms,0);
  assert.equal(data.config.state_limit,0);
  for(const r of data.results) assert.ok(r.states_generated>0);
  assert.ok(data.results[2].steps.some(s=>s.day===2));
  assert.equal(data.results[2].solution_source,'BFS exact search (daily decomposition)');
  assert.match(call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|bfs|0'), /BFS \+ Memo \+ B&amp;B \(daily\)/);
  const decode = html => JSON.parse(html.match(/<textarea hidden id='experiment'>(.*?)<\/textarea>/s)[1].replaceAll('&quot;','"').replaceAll('&#39;',"'").replaceAll('&lt;','<').replaceAll('&gt;','>').replaceAll('&amp;','&'));
  const all5=decode(call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|all5|0'));
  assert.equal(all5.results.length,5);
  for(const r of all5.results.filter(r=>r.algorithm!=='Greedy')){assert.equal(r.optimal,true);assert.equal(r.visited,5);assert.ok(Math.abs(r.cost-182.2)<1e-6);}
  const off=all5.results.find(r=>r.algorithm==='DFS + Memo (no B&B)');
  assert.equal(off.branch_and_bound,false);assert.equal(off.bound_pruned,0);assert.equal(off.pruned,off.memo_pruned);
  const on=all5.results.find(r=>r.algorithm==='DFS + Branch & Bound');
  assert.equal(on.branch_and_bound,true);assert.ok(on.bound_pruned>0);assert.equal(on.pruned,on.memo_pruned+on.bound_pruned);
  assert.equal(decode(call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|dfsplain|0')).results.length,1);
  console.log('PASS: compiled WebAssembly C++ engine (Node.js)');
})().catch(e=>{console.error(e);process.exitCode=1;});
