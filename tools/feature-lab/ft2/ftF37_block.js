/* v0.6xx (task FT-F37, lane I2): CPU per track and per device. Command "CPU per track and device" (view.cpuPer) and a button in the
   Performance screen turn on small read-outs: each track header and mixer strip shows its share of real time (instrument, devices and the
   track's own nodes), each device in the device row shows its own. Measured from the audio thread's per-processor times (task LT H14: every
   worklet processor is timed), averaged over the last 3 s, refreshed once a second only while on and the window is visible; nothing is
   drawn per frame and playback is untouched. Built-in browser nodes (plain filters, delays) are not timed, so a device made only of them
   shows "–". With 421Brain on, the numbers come from 421Brain when it reports per-node costs in its status (costs:[{track,device,us}]);
   until then the web engine's numbers are shown when it measures anything, else "–" (NB needs). UF_HOOKS.costs is filled from the same
   numbers, so the Performance screen and its report name tracks and devices the same way. FT_HOOKS.cpu for the tests. */
const FT37={iv:0,map:null,mapAt:0,last:null,css:false};
function ftF37On(){return !!UI.ftCpu}
/* node number -> {t: track id, f: device id | 'i' (instrument) | 'u' (the track's own nodes)} */
function ftF37Map(){const M=new Map();const find=(x,d,seen)=>{const out=[];if(!x||typeof x!=='object'||d>3||seen.has(x))return out;seen.add(x);
  if(x instanceof AudioNode){const id=LTP.ids.get(x);if(id)out.push(id);return out}
  for(const k in x){let v;try{v=x[k]}catch(e){continue}if(v&&typeof v==='object'&&!(v instanceof AudioParam)&&!ArrayBuffer.isView(v))out.push(...find(v,d+1,seen))}return out};
 const byIn=new Map();
 try{for(const t of S.tracks){const N=NODES.get(t.id);if(!N)continue;byIn.set(N.in,t);
   for(const f of t.fx||[]){const x=N.fxm&&N.fxm.get(f.id);if(!x)continue;for(const id of find(x,0,new Set()))if(!M.has(id))M.set(id,{t:t.id,f:f.id})}
   for(const k of['ut','in','vol','pan'])for(const id of find(N[k],0,new Set()))if(!M.has(id))M.set(id,{t:t.id,f:'u'})}}catch(e){}
 const WS=[typeof PVS!=='undefined'?PVS:null,typeof GVS!=='undefined'?GVS:null,typeof BBIM!=='undefined'?BBIM:null,typeof CRKM!=='undefined'?CRKM:null,typeof EMS!=='undefined'?EMS:null,typeof ORBS!=='undefined'?ORBS:null,
  typeof PSBM!=='undefined'?PSBM:null,typeof SBSM!=='undefined'?SBSM:null,typeof VFMS!=='undefined'?VFMS:null,typeof FM6S!=='undefined'?FM6S:null,typeof GRWS!=='undefined'?GRWS:null].filter(W=>W&&W.get);
 try{for(const W of WS){const m=W.get(ctx);if(!m)continue;for(const[key,st]of m){if(!st||!st.node)continue;const I=LTP.stT.get(st),t=(I&&ITRK.get(I))||byIn.get(key),id=LTP.ids.get(st.node);if(id&&t&&!M.has(id))M.set(id,{t:t.id,f:'i'})}}}catch(e){}
 return M}
/* the numbers: {src, tr:{trackId:percent}, fx:{deviceId:percent}, inst:{trackId:percent}, timed:Set of track ids with any timed node} */
function ftF37Nat(){try{if(!(typeof NBE==='object'&&NBE.on&&NBE.st&&Array.isArray(NBE.st.costs)))return null;const s=NBE.st,r=+s.rate||0,b=+s.buffer||0,blk=r&&b?b/r*1e6:0;if(!blk)return null;
  const o={src:'421Thalamus',tr:{},fx:{},inst:{},timed:new Set()};
  for(const c of s.costs){const t=S.tracks.find(x=>x.id===c.track||String(x.id)===String(c.track)||x.name===c.track);if(!t)continue;const p=(+c.us||0)/blk*100;o.tr[t.id]=(o.tr[t.id]||0)+p;o.timed.add(t.id);
   const f=(t.fx||[]).find(x=>x.id===c.device||String(x.id)===String(c.device));if(f)o.fx[f.id]=(o.fx[f.id]||0)+p;else if(c.device==='instrument'||c.device==='i')o.inst[t.id]=(o.inst[t.id]||0)+p}
  return o}catch(e){return null}}
function ftF37Calc(win){const nat=ftF37Nat();if(nat)return nat;const o={src:'web engine',tr:{},fx:{},inst:{},timed:new Set()};
 try{if(typeof LTP==='undefined'||!LTP.snd)return o;const t1=performance.now(),P=LTP.snd.filter(s=>s.at>=t1-(win||3000));if(!P.length)return o;
  const span=Math.max(.5,(P[P.length-1].at-(P[0].at-500))/1000),ms={};for(const s of P)for(const id in s.t)ms[id]=(ms[id]||0)+s.t[id];
  if(!FT37.map||performance.now()-FT37.mapAt>3000){FT37.map=ftF37Map();FT37.mapAt=performance.now()}
  for(const k in ms){const w=FT37.map.get(+k);if(!w)continue;const p=ms[k]/span/10;o.tr[w.t]=(o.tr[w.t]||0)+p;o.timed.add(w.t);if(w.f==='i')o.inst[w.t]=(o.inst[w.t]||0)+p;else if(w.f!=='u')o.fx[w.f]=(o.fx[w.f]||0)+p}}catch(e){}
 return o}
function ftF37Txt(p){return p==null?'–':p<.05?'<0.1%':p<10?p.toFixed(1)+'%':Math.round(p)+'%'}
function ftF37Lvl(p){return p==null?'':p>=15?'hot':p>=5?'warm':''}
function ftF37Css(){if(FT37.css)return;FT37.css=true;const st=document.createElement('style');st.id='ftF37Css';st.textContent=
 '.ftcpu{font:500 10px/14px var(--fm,ui-monospace,monospace);font-variant-numeric:tabular-nums;padding:0 5px;border-radius:7px;white-space:nowrap;pointer-events:auto;cursor:default;'
 +'color:var(--tm-mut,#9f9fab);background:var(--tm-panel2,rgba(24,24,29,.85));border:var(--lk-hair,1px) solid var(--tm-line,#25252c)}'
 +'.ftcpu.warm{color:var(--lim-warn,#f5c84c);border-color:var(--lim-warn,#f5c84c)}.ftcpu.hot{color:var(--lim-over,#ff6b6b);border-color:var(--lim-over,#ff6b6b)}'
 +'.ftcpuA{position:absolute;z-index:3;right:12px;top:3px}.mx>.ftcpuA{right:4px;top:4px}.ftcpuR{position:relative}.devh>.ftcpu,.ftcpuN{flex:none}.ftcpuN{margin:0 4px;align-self:center;font-size:9.5px;line-height:13px}';
 document.head.appendChild(st)}
function ftF37Badge(host,cls,p,tip){const nm=cls==='nm'&&host.querySelector('.nm');let b=nm?host.querySelector('.ftcpu'):host.querySelector(':scope>.ftcpu');if(!b){b=document.createElement('b');b.className='ftcpu';b.setAttribute('data-al','ftcpu');
  if(nm){b.classList.add('ftcpuN');nm.after(b)}else if(cls==='abs'||cls==='nm'){if(getComputedStyle(host).position==='static')host.classList.add('ftcpuR');b.classList.add('ftcpuA');host.appendChild(b)}
  else{const x=host.querySelector(':scope>.x');host.insertBefore(b,x||null)}}
 const t=ftF37Txt(p);if(b.textContent!==t)b.textContent=t;const l=ftF37Lvl(p);b.classList.toggle('warm',l==='warm');b.classList.toggle('hot',l==='hot');if(b.title!==tip)b.title=tip;return b}
function ftF37Clear(){for(const b of document.querySelectorAll('.ftcpu'))b.remove();for(const h of document.querySelectorAll('.ftcpuR'))h.classList.remove('ftcpuR')}
function ftF37Paint(){if(!ftF37On()||document.hidden)return;ftF37Css();const o=ftF37Calc(3000);FT37.last=o;const src=o.src==='421Thalamus'?'421Thalamus':'the web engine';
 const nat=typeof NBE==='object'&&NBE.on&&o.src!=='421Thalamus'&&!o.timed.size;
 const why=nat?'421Thalamus does not report per-track costs yet':'nothing timed on this track (built-in browser nodes are not timed)';
 for(const t of S.tracks){const p=o.timed.has(t.id)?(o.tr[t.id]||0):null,tip=p==null?'CPU: '+why:'CPU: '+ftF37Txt(p)+' of real time, measured by '+src+' over the last 3 s (instrument, devices and the track)';
  for(const h of document.querySelectorAll('#hdrin .hdr[data-id="'+t.id+'"]'))ftF37Badge(h,'nm',p,tip);
  for(const h of document.querySelectorAll('#mixWin .mx[data-id="'+t.id+'"]'))ftF37Badge(h,'abs',p,tip)}
 for(const d of document.querySelectorAll('#fxin .dev[data-d="fx"][data-id]')){const id=d.dataset.id,h=d.querySelector(':scope>.devh');if(!h)continue;
  const p=o.fx[id]!=null?o.fx[id]:null;ftF37Badge(h,'in',p,p==null?'CPU: not measured (this device is made of built-in browser nodes, or '+(nat?'421Thalamus does not report per device yet':'it was not running')+')':'CPU of this device: '+ftF37Txt(p)+' of real time ('+src+', last 3 s)')}
 try{const t=S.tracks.find(x=>x.id===selT);const d=t&&document.querySelector('#fxin .dev[data-d="inst"]');const h=d&&d.querySelector(':scope>.devh');
  if(h){const p=o.inst[t.id]!=null?o.inst[t.id]:null;ftF37Badge(h,'in',p,p==null?'CPU: the instrument is not timed':'CPU of the instrument: '+ftF37Txt(p)+' of real time ('+src+', last 3 s)')}}catch(e){}}
function ftF37Set(on,quiet){UI.ftCpu=!!on;try{saveUI()}catch(e){}clearInterval(FT37.iv);FT37.iv=0;
 if(on){FT37.map=null;ftF37Paint();FT37.iv=setInterval(()=>{try{ftF37Paint()}catch(e){}},1000)}else ftF37Clear();
 try{const b=document.querySelector('#ufPerf [data-a="ftcpu"]');if(b)b.setAttribute('aria-pressed',on?'true':'false')}catch(e){}
 if(!quiet)try{toast(on?'CPU per track and device: shown':'CPU per track and device: hidden')}catch(e){}return !!on}
function ftF37Toggle(){return ftF37Set(!ftF37On())}
/* the Performance screen and its report: tracks and devices named from the same numbers (and from 421Brain when it reports them) */
function ftF37Costs(){const o=ftF37Calc(10000);if(!o.timed.size)return null;const nm=id=>{const t=S.tracks.find(x=>x.id===id);return t?t.name:'?'};
 const tr=Object.keys(o.tr).map(k=>{const t=S.tracks.find(x=>String(x.id)===k);return[t?t.name:k,o.tr[k]]}).sort((a,b)=>b[1]-a[1]).slice(0,5);
 const dv=[];for(const t of S.tracks){if(o.inst[t.id]!=null)dv.push([t.name+' > instrument',o.inst[t.id]]);for(const f of t.fx||[])if(o.fx[f.id]!=null)dv.push([nm(t.id)+' > '+((FXDEF[f.type]&&FXDEF[f.type].name)||f.type),o.fx[f.id]])}
 dv.sort((a,b)=>b[1]-a[1]);return{tracks:tr,devices:dv.slice(0,5),src:o.src==='421Thalamus'?'421Thalamus, per track':'web engine, per track (task FT-F37)'}}
try{const prev=window.UF_HOOKS.costs;window.UF_HOOKS.costs=function(){const r=ftF37Costs();if(r)return r;return typeof prev==='function'?prev.apply(this,arguments):null}}catch(e){}
/* a button in the Performance screen's title strip */
{const _b=ufpBuild;ufpBuild=function(){const had=!!document.getElementById('ufPerf'),d=_b.apply(this,arguments);try{if(!had&&d&&!d.querySelector('[data-a="ftcpu"]')){const s=d.querySelector('#ufpSet');const b=document.createElement('button');b.type='button';b.dataset.a='ftcpu';
  b.textContent='Show on tracks';b.title='CPU per track and device: a small read-out on every track header, mixer strip and device';b.setAttribute('aria-pressed',ftF37On()?'true':'false');b.onclick=()=>ftF37Toggle();if(s)s.before(b);else d.querySelector('.ufph').appendChild(b)}}catch(e){}return d}}
FT_HOOKS.cpu={on:ftF37On,set:ftF37Set,toggle:ftF37Toggle,calc:ftF37Calc,map:()=>{const M=ftF37Map();return[...M.entries()]},costs:ftF37Costs,paint:ftF37Paint,last:()=>FT37.last,txt:ftF37Txt};
setTimeout(()=>{try{if(ftF37On())ftF37Set(true,true)}catch(e){}},3000);
