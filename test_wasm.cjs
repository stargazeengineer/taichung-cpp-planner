// Integration check run by GitHub Actions after compiling WebAssembly.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const createPlanner = require('./dist/planner.js');
(async () => {
  const core = await createPlanner({wasmBinary:fs.readFileSync('./dist/planner.wasm')});
  const call=(fn,s)=>core.ccall(fn,'string',['string'],[s]);
  assert.match(call('planner_preview','name|s88|24.137|120.687|9|11'), /X = 10/);
  const html=call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11');
  const encoded=html.match(/<textarea hidden id='experiment'>(.*?)<\/textarea>/s)[1];
  const data=JSON.parse(encoded.replaceAll('&quot;','"').replaceAll('&#39;',"'").replaceAll('&lt;','<').replaceAll('&gt;','>').replaceAll('&amp;','&'));
  assert.equal(data.results.length,3);
  for(const r of [data.results[0],data.results[2]]) {assert.equal(r.visited,5);assert.equal(r.optimal,true);assert.ok(Math.abs(r.cost-182.2)<1e-6);}
  assert.equal(data.config.time_limit_ms,0);
  assert.equal(data.config.state_limit,0);
  for(const r of data.results) assert.ok(r.states_generated>0);
  assert.ok(data.results[2].steps.some(s=>s.day===2));
  assert.equal(data.results[2].solution_source,'BFS search');
  assert.match(call('planner_solve','2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11|bfs|0'), /BFS \+ Memo \+ Greedy seed/);
  console.log('PASS: compiled WebAssembly C++ engine (Node.js)');
})().catch(e=>{console.error(e);process.exitCode=1;});
