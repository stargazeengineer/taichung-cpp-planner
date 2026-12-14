/* Browser-only glue: read form controls, exchange strings with C++ Worker,
   switch panels, render C++ marker data with Leaflet, and download C++ exports. */
'use strict';
const $ = id => document.getElementById(id);
let worker, loaded=false, busy=false, sequence=0, lastPreview=0, currentRun=0;
const status = (message) => { $('engine-status').textContent=message; };
const startRequest = () => ['mode','place','lat','lon','x','y'].map(k=>$(k).value).join('|');
const requestPreview = () => { if(loaded&&!busy){ lastPreview=++sequence; worker.postMessage({type:'preview',id:lastPreview,request:startRequest()}); } };
const optionList = [...$('place').options].map(o=>o.cloneNode(true));
$('place-search').addEventListener('input',()=>{
  const term=$('place-search').value.toLocaleLowerCase().trim(), old=$('place').value;
  $('place').replaceChildren(...optionList.filter(o=>o.dataset.filter.toLocaleLowerCase().includes(term)).map(o=>o.cloneNode(true)));
  if([...$('place').options].some(o=>o.value===old))$('place').value=old;
  requestPreview();
});
$('pick-search').addEventListener('input',()=>document.querySelectorAll('.choice').forEach(o=>o.hidden=!o.dataset.filter.toLocaleLowerCase().includes($('pick-search').value.toLocaleLowerCase().trim())));
$('preset').addEventListener('change',()=>{ $('custom').hidden=$('preset').value!=='custom'; $('days').value=$('preset').value==='ten'?4:2; });
function updateMode(){for(const key of ['name','geo','xy']){const group=$(key+'-fields'), inactive=$('mode').value!==key;group.hidden=inactive;group.querySelectorAll('input,select').forEach(el=>el.disabled=inactive);}}
$('mode').addEventListener('change',()=>{updateMode();requestPreview();});
updateMode();
for(const key of ['place','lat','lon','x','y']) $(key).addEventListener('change',requestPreview);
const maps = new Map();
function clearMaps(){for(const m of maps.values())m.remove();maps.clear();}
function showMap(panel){
 const el=panel.querySelector('.map');if(!el)return;
 if(maps.has(el)){maps.get(el).invalidateSize();return;}
 if(!window.L){el.textContent='地圖元件未載入，請檢查網路；行程及演算法仍可正常使用。';return;}
 const map=L.map(el,{scrollWheelZoom:false}).setView([24.16,120.68],11); maps.set(el,map);
 L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png',{maxZoom:19,attribution:'&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap contributors</a>'}).addTo(map);
 const bounds=[];panel.querySelectorAll('.map-data i').forEach(p=>{
   const lat=Number(p.dataset.lat),lon=Number(p.dataset.lon),color=p.dataset.color, tag=p.dataset.tag;
   const badge=document.createElement('div');badge.className='map-label';badge.style.backgroundColor=color;badge.style.width='26px';badge.style.height='26px';badge.textContent=tag||'·';
   const tip=document.createElement('span');tip.textContent=p.dataset.label;
   L.marker([lat,lon],{icon:L.divIcon({className:'',html:badge,iconSize:[26,26],iconAnchor:[13,13]}),title:p.dataset.label}).bindTooltip(tip).addTo(map);bounds.push([lat,lon]);
 });if(bounds.length)map.fitBounds(bounds,{padding:[24,24],maxZoom:15});
 setTimeout(()=>map.invalidateSize(),50);
}
function selectPanel(id){document.querySelectorAll('.panel').forEach(p=>p.hidden=p.id!==id);document.querySelectorAll('.tabs button').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.panel===id)));const panel=$(id);if(panel)showMap(panel);}
$('result').addEventListener('click',e=>{ const b=e.target.closest('button');if(!b)return;if(b.dataset.panel)selectPanel(b.dataset.panel);if(b.dataset.download){const source=$(b.dataset.download);if(!source)return;const isCsv=b.dataset.filename.endsWith('.csv');const blob=new Blob([isCsv?'\uFEFF':'',source.value],{type:isCsv?'text/csv;charset=utf-8':'application/json;charset=utf-8'});const url=URL.createObjectURL(blob), a=document.createElement('a');a.href=url;a.download=b.dataset.filename;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}});
function finish(){busy=false;$('run').disabled=!loaded;$('stop').disabled=true;requestPreview();}
function launchWorker(message='正在載入 C++ 引擎…') {
 loaded=false;busy=false;$('run').disabled=true;$('stop').disabled=true;status(message);
 try {
   const w=new Worker('./worker.js');worker=w;
   w.onmessage=({data:m})=>{
     if(w!==worker)return;
     if(m.type==='ready'){loaded=true;$('run').disabled=false;status('C++ 引擎已就緒。');requestPreview();}
     else if(m.type==='preview'&&m.id===lastPreview){$('start-preview').innerHTML=m.html;}
     else if(m.type==='solve'&&m.id===currentRun){clearMaps();$('result').innerHTML=m.html;selectPanel('plan0');status('運算完成。');$('run-message').textContent='';finish();}
     else if(m.type==='fatal'||m.type==='error'){
       if(m.type==='fatal'){loaded=false;status('C++ 引擎載入失敗：'+m.error);finish();}
       else {w.terminate();launchWorker('搜尋失敗，正在重新啟動引擎…');$('run-message').textContent='運算失敗（可能是記憶體不足）：'+m.error+'。建議減少景點或設定時間上限。';}
     }
   };
   w.onerror=e=>{if(w!==worker)return;w.terminate();loaded=false;finish();status('引擎錯誤：'+e.message);$('run-message').textContent='搜尋未完成，可能是記憶體不足。請重新整理網頁，縮小案例後再試。';};
 }catch(e){status('無法啟動 C++ 引擎：'+e.message);}
}
launchWorker();
$('stop').addEventListener('click',()=>{
 if(!busy)return;
 worker.terminate();currentRun=++sequence;
 $('run-message').textContent='已手動停止本次搜尋。未完成的運算沒有結果；先前已完成的畫面保留。';
 launchWorker('已停止，正在重啟 C++ 引擎…');
});
$('settings').addEventListener('submit',e=>{
 e.preventDefault();if(!loaded||busy)return;
 const ids=[...document.querySelectorAll('input[name=spot]:checked')].map(e=>e.value).join(',');
 const algo=$('algorithm').value,seconds=$('time-limit').value;
 const request=[$('days').value,$('budget').value,$('preset').value,ids,startRequest(),algo,seconds].join('|');
 busy=true;$('run').disabled=true;$('stop').disabled=false;status('C++ 正在搜尋…');
 $('run-message').textContent=(seconds==='0'?'無自動時間上限。':'每種演算法最多 '+seconds+' 秒。')+' 可手動停止；全部比較須等待所有演算法完成。';
 currentRun=++sequence;worker.postMessage({type:'solve',id:currentRun,request});
});
