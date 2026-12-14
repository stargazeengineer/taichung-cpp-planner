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
function finish(){busy=false;$('run').disabled=!loaded;requestPreview();}
try{worker=new Worker('./worker.js');worker.onmessage=({data:m})=>{
 if(m.type==='ready'){loaded=true;$('run').disabled=false;status('C++ 引擎已就緒。');requestPreview();}
 else if(m.type==='preview'&&m.id===lastPreview){$('start-preview').innerHTML=m.html;}
 else if(m.type==='solve'&&m.id===currentRun){clearMaps();$('result').innerHTML=m.html;selectPanel('plan0');status('運算完成。');finish();}
 else if(m.type==='fatal'||m.type==='error'){status('C++ 引擎錯誤：'+m.error);if(m.type==='fatal')loaded=false;finish();}
};worker.onerror=e=>{loaded=false;status('引擎載入失敗：'+e.message);finish();};}catch(e){status('無法啟動 C++ 引擎：'+e.message);}
$('settings').addEventListener('submit',e=>{e.preventDefault();if(!loaded||busy)return;const ids=[...document.querySelectorAll('input[name=spot]:checked')].map(e=>e.value).join(',');const request=[$('days').value,$('budget').value,$('preset').value,ids,startRequest()].join('|');busy=true;$('run').disabled=true;status('C++ 正在運算三種演算法…');clearMaps();$('result').innerHTML='<div class="notice busy" role="status">正在搜尋行程…<progress></progress>三種演算法各有約五秒與 50 萬生成狀態上限。介面仍可操作。</div>';currentRun=++sequence;worker.postMessage({type:'solve',id:currentRun,request});});
