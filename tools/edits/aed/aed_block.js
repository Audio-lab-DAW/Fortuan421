/* ===== task AED (Ilja 16 Dec 2026, 03:51 Brussels): double-click an audio clip = edit it right in the clip.
   The clip zooms in the same way as the clip piano roll (task PIC): it fills the width, its track grows to most of the visible
   height, the clip loops; then move, zoom and scroll freely. A bar floats under the clip in the warp bar's look: Split into stems,
   Convert to MIDI, Slice, Find similar samples, Edit audio ▾ (the same items as the clip menu's Edit audio), Bounce in place,
   Normalize, Reverse, Warp (closes this and opens the normal warp view) and ✕. Only ✕ or Escape leaves; a click on another audio
   clip edits that one (fits again). Never open together with warp or the clip piano roll. Zoom is the normal linked zoom (time and
   height together, the clip's track keeps its proportion), held softly around the fit, never the Overview.
   Every button runs the existing command (stemsFor, openA2M, ftSlOpen, SBF_HOOKS.clip, cdmItems, cdmBounce, normalize, reverseClip,
   wzEnter): nothing new is computed here.
   Cost: no new canvas, loop, timer or observer. The bar is placed from a drawArr wrapper only when its spot changes (a key compare).
   Off: UI.aedX=false. Hooks: AED_HOOKS.state/enter/leave. Source tools/edits/aed/. ===== */
const AED={on:false,c:null,t:null,sv:null,lp:null,hr:0,bar:null,bk:'',pk:'',bw:0,dn:null,G:null};
const AEDBAR=40;/* room for the floating bar under the clip */
function aedOk(){return UI.aedX!==false}
function aedTi(){return AED.t?S.tracks.indexOf(AED.t):-1}
function aedK(){return typeof picK==='function'?picK():.8}
function aedCvOk(){return !!(arr&&arr.clientWidth>40&&!(typeof clvOpen==='function'&&clvOpen()))}
function aedTallH(){if(AED.hr)return Math.max(24,Math.round(AED.hr*V.th));const L=laneH>0?laneH:600;return Math.max(140,Math.round((L-2*V.th-AEDBAR)*aedK()))}
/* the loop follows the clip while it is open, back to how it was on leave (same as warp and the clip piano roll) */
function aedLoop(c){if(UI.aedLoop===false)return;if(c){if(!AED.lp)AED.lp={on:!!S.loop,r:S.loopRange?Object.assign({},S.loopRange):null};S.loopRange={a:c.start,b:c.start+c.len};S.loop=true}
  else{if(!AED.lp)return;S.loop=AED.lp.on;S.loopRange=AED.lp.r;AED.lp=null}if(play.on){play.la=loopA();play.lb=loopB();play.lo=!!S.loop;play.past=false}try{syncTransportUI()}catch(e){}}
/* fit: the clip fills the width, its track most of the height, one track above stays in view */
function aedFit(){const i=aedTi(),c=AED.c;if(i<0||!c)return;if(AED.sv&&AED.sv.th)V.th=AED.sv.th;/* every fit starts from the track height he had before (zoom inside changes it) */try{layoutRows();renderHeaders()}catch(e){}
  const w=Math.max(80,(arrW-28)*aedK());V.ppb=Math.min(600,Math.max(.5,w/Math.max(.25,c.len)));V.x=c.start-Math.max(10,(arrW-w)/2)/V.ppb;
  AED.hr=0;AED.hr=aedTallH()/Math.max(1,V.th);try{layoutRows();renderHeaders()}catch(e){}
  const up=i>0?Math.min(TRY[i]-TRY[i-1],V.th*1.5):0;V.y=Math.max(0,TRY[i]-up);try{clampV()}catch(e){}if(typeof UVT==='object')UVT.force=1;dirty=true}
function aedEnter(t,c){if(!aedOk()||!t||!c||c.notes||!c.buf||!aedCvOk())return false;if(S.tracks.indexOf(t)<0||!t.clips.includes(c))return false;
  if(AED.on&&AED.c===c)return true;
  try{if(typeof PIC==='object'&&PIC.on)closePR()}catch(e){}try{if(typeof WZ==='object'&&WZ.on)wzLeave()}catch(e){}
  try{if(typeof OVW==='object'&&OVW.on)ovwLeave(null)}catch(e){}try{if(typeof CPT==='object'&&CPT.on)cptLeave()}catch(e){}
  if(!AED.on)AED.sv={x:V.x,ppb:V.ppb,y:V.y,th:V.th};AED.on=true;AED.c=c;AED.t=t;AED.hr=0;AED.pk='';AED.bk='';selC=c.id;
  aedLoop(c);aedFit();aedBarMake();document.body.classList.add('aedOn');try{aedHdr()}catch(e){}dirty=true;return true}
function aedLeave(){if(!AED.on)return;AED.on=false;AED.c=null;AED.t=null;AED.hr=0;AED.pk='';AED.G=null;aedLoop(null);const sv=AED.sv;AED.sv=null;
  if(sv){V.x=sv.x;V.ppb=sv.ppb;V.y=sv.y;if(sv.th)V.th=sv.th}try{layoutRows();renderHeaders();aedHdr()}catch(e){}if(AED.bar)AED.bar.hidden=true;document.body.classList.remove('aedOn');
  if(typeof UVT==='object')UVT.force=1;try{clampV()}catch(e){}dirty=true}
/* the bar: same look as the warp bar (#wzBar), made once */
const AED_BTN=[['stems','Split into stems','drums, bass, vocals, other'],['midi','Convert to MIDI','melody, chords or drums'],['slice','Slice','to drum pads or the Sampler'],['sim','Find similar samples','sounds in your library that sound like this'],
  ['edit','Edit audio ▾','strip silence, split at hits, crop'],['bounce','Bounce in place','through the track’s devices, to a new track'],['norm','Normalize','peak to −1 dBFS (clip gain); right-click for other levels'],['rev','Reverse','play the clip backwards'],['warp','Warp','open the warp view on this clip']];
function aedBarMake(){if(AED.bar&&AED.bar.isConnected){AED.bar.hidden=false;aedBarPaint();return}const b=document.createElement('div');b.id='aedBar';b.setAttribute('role','toolbar');b.setAttribute('aria-label','Edit audio clip');
  b.addEventListener('pointerdown',e=>e.stopPropagation());b.addEventListener('dblclick',e=>e.stopPropagation());b.addEventListener('wheel',e=>e.stopPropagation(),{passive:true});
  b.addEventListener('click',e=>{const k=e.target.closest('[data-aed]');if(!k||k.disabled)return;e.stopPropagation();aedAct(k.dataset.aed,e)});
  b.addEventListener('contextmenu',e=>{const k=e.target.closest('[data-aed=norm]');e.preventDefault();e.stopPropagation();if(k&&!k.disabled)aedAct('normM',e)});
  arr.after(b);AED.bar=b;aedBarPaint()}
function aedBarPaint(){const b=AED.bar,c=AED.c;if(!b||!c)return;const has=BUFS.has(c.buf),sim=typeof sbfOn==='function'&&sbfOn(),k=[c.id,c.name,has,sim].join('|');if(k===AED.bk)return;AED.bk=k;
  const dis=id=>!has||id==='sim'&&!sim;
  b.innerHTML='<span class="aedNm" title="'+esc(c.name)+'">'+esc(c.name)+'</span><i></i>'+AED_BTN.map(([id,l,tip],n)=>(n===4||n===8?'<i></i>':'')+'<button type="button" data-aed="'+id+'" title="'+esc(tip)+'"'+(dis(id)?' disabled':'')+'>'+l+'</button>').join('')+'<i></i><button type="button" data-aed="x" title="Close (Esc)" aria-label="Close">✕</button>';
  AED.bw=0}
function aedEditKids(t,c){try{const L=typeof cdmItems==='function'?cdmItems(t,c):[],e=L.find(o=>o&&o.label==='Edit audio');return e&&e.kids||null}catch(er){console.error('task AED edit',er);return null}}
function aedAct(id,e){const c=AED.c,t=AED.t;if(!c||!t)return;const mx=e?e.clientX:200,my=e?e.clientY+14:200;
  if(id==='x'){aedLeave();return}
  if(id==='warp'){aedLeave();try{if(typeof wzOk==='function'&&wzOk()&&wzEnter(c))return}catch(er){console.error('task AED warp',er)}smhWarp(c);return}
  if(!BUFS.has(c.buf)){toast('The audio for this clip is not loaded.');return}
  if(id==='stems'){stemsFor(t,c);return}
  if(id==='midi'){openA2M(t,c);return}
  if(id==='slice'){ftSlOpen(t,c);return}
  if(id==='sim'){if(window.SBF_HOOKS)SBF_HOOKS.clip(t,c);return}
  if(id==='edit'){const K=aedEditKids(t,c);if(K)openMenu(mx,my,K);else toast('Edit audio is switched off.');return}
  if(id==='bounce'){/* the view follows the new bounced clip (the original is muted now), so the next press bounces what he sees selected */const n=S.tracks.length;Promise.resolve(cdmBounce(t,c)).then(()=>{if(!AED.on||AED.c!==c||S.tracks.length<=n)return;const nt=S.tracks[S.tracks.indexOf(t)+1],nc=nt&&nt.clips[0];if(nc&&nc.buf)aedEnter(nt,nc)}).catch(er=>console.error('task AED bounce',er));return}
  if(id==='norm'){normalize(c,-1,t);return}
  if(id==='normM'){openMenu(mx,my,[{head:'Normalize: loudest peak to'},...[-1,0,-3,-6].map(d=>({label:(d<0?'−'+(-d):d)+' dBFS',act:()=>normalize(c,d,t)}))]);return}
  if(id==='rev'){reverseClip(c);return}}
/* place the bar under the clip (above it when there is no room); only touches the DOM when the spot changes */
function aedSync(){if(!AED.on)return;const i=aedTi(),c=AED.c;if(i<0||!c||!AED.t.clips.includes(c)||!aedCvOk()){aedLeave();return}
  const b=AED.bar;if(!b)return;aedBarPaint();const G=clipGeom(i,c);AED.G=G;if(!AED.bw)AED.bw=b.offsetWidth||640;
  const xa=Math.max(G.x,X0),xb=Math.min(G.x+G.w,X0+arrW),mid=(xa+xb)/2;let top=G.y+G.h+6;const hh=AY+laneH;if(top>hh-AEDBAR+4)top=Math.max(AY+4,G.y-AEDBAR+2);
  const vis=xb>xa+8&&G.y+G.h>AY&&G.y<hh,left=Math.max(X0+4,Math.min(mid-AED.bw/2,X0+arrW-AED.bw-4)),k=vis?Math.round(left)+'|'+Math.round(top):'h';if(k===AED.pk)return;AED.pk=k;
  if(!vis){b.hidden=true;return}b.hidden=false;b.style.left=(arr.offsetLeft+left)+'px';b.style.top=(arr.offsetTop+top)+'px'}
/* the grown track's header grows with it (same as the clip piano roll's picHdr) */
function aedHdr(){const t=AED.on&&AED.t,L=aedHdr,h=t?lgzTh(t):0,k=t&&h>V.th?t.id+'@'+h:'';
  if(L.k===k&&(!L.el||L.el.isConnected&&L.el.style.getPropertyValue('--th')===h+'px'))return;
  if(L.el&&L.el!==lgzHdr.el){L.el.style.removeProperty('--th');L.el.style.removeProperty('--mh');L.el.classList.remove('lgzbig')}L.el=null;L.k=k;
  if(k&&typeof hdrin!=='undefined'&&hdrin){const el=[...hdrin.children].find(e=>e.classList.contains('hdr')&&e.dataset&&e.dataset.id===String(t.id));
    if(el){el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');L.el=el}else L.k=null}}
{const _h=lgzHdr;lgzHdr=function(){const r=_h.apply(this,arguments);if(AED.on||aedHdr.el)try{aedHdr()}catch(e){console.error('task AED header',e)}return r}}
{const _lz=lgzTh;lgzTh=function(x){if(AED.on&&AED.t){const t=typeof x==='number'?S.tracks[x]:x;if(t===AED.t)return aedTallH()}return _lz.apply(this,arguments)}}
{const _d=drawArr;drawArr=function(){const r=_d.apply(this,arguments);if(AED.on)try{aedSync()}catch(e){console.error('task AED',e)}return r}}
/* zoom: the normal linked zoom (the clip's track is a ratio of V.th, so it keeps its proportion); zooming out is free to OVZ.wSoft of the
   fit scale, then damped to a stop at OVZ.wLo; never the Overview */
function aedZoomF(f){const c=AED.c;if(!(f<1)||!c||!(c.len>0)||!(arrW>0))return f;const O=typeof OVZ==='object'?OVZ:{},fit=arrW*.92/c.len,lo=Math.log(fit*(O.wLo||.22)),so=Math.log(fit*(O.wSoft||.55)),p=Math.log(V.ppb);
  if(p<=lo+1e-6)return 1;let q=p;const n=4,d=Math.log(f)/n;for(let i=0;i<n;i++){const k=q>=so?1:clamp((q-lo)/(so-lo),0,1);q=Math.max(lo,q+d*k)}return Math.exp(q-p)}
if(typeof ovzZoom==='function'){const _oz=ovzZoom;ovzZoom=function(z,th,fx,fy,beat,row){if(!AED.on||fx===1)return _oz.apply(this,arguments);
  const lk=Math.abs(fx-fy)<1e-9,f=aedZoomF(fx);if(f===1&&(lk||fy===1))return;try{OVW.limT=0;OVW.acc=0}catch(e){}return z.call(th,f,lk?f:fy,beat,row)}}
{const _oe=ovwEnter;ovwEnter=function(){if(AED.on)return;return _oe.apply(this,arguments)}}
/* never together with warp, the clip piano roll or pitch-on-the-clip: opening one of them closes this first */
{const _w=wzEnter;wzEnter=function(){if(AED.on)aedLeave();return _w.apply(this,arguments)}}
{const _o=openPR;openPR=function(){if(AED.on)aedLeave();return _o.apply(this,arguments)}}
if(typeof cptEnter==='function'){const _c=cptEnter;cptEnter=function(){if(AED.on)aedLeave();return _c.apply(this,arguments)}}
/* double-click on the body of an audio clip opens it (warp-strip, envelope point, automation lane and ruler double-clicks keep their own jobs) */
arr.addEventListener('dblclick',e=>{if(!aedOk()||e.defaultPrevented)return;if(typeof WZ==='object'&&WZ.on)return;if(typeof CPT==='object'&&CPT.on)return;const{x,y}=arrPt(e);if(x<X0||y<TY+RUL+SECH)return;
  const LA=laneAt(x,y);if(LA)return;const H=arrHit(x,y);if(!H||!H.c||!H.t||H.c.notes||!H.c.buf)return;if(H.zone==='wstrip'||H.zone==='envpt'||H.zone==='envline')return;aedEnter(H.t,H.c)});
/* a click (no drag) on another audio clip while open edits that one */
arr.addEventListener('pointerdown',e=>{AED.dn=null;if(!AED.on||e.button!==0||e.shiftKey||e.metaKey||e.ctrlKey||e.altKey)return;const{x,y}=arrPt(e),H=arrHit(x,y);if(H&&H.c&&H.t&&H.c!==AED.c&&!H.c.notes&&H.c.buf)AED.dn={x,y,c:H.c,t:H.t}},true);
addEventListener('pointerup',e=>{const d=AED.dn;AED.dn=null;if(!d||!AED.on)return;const{x,y}=arrPt(e);if(Math.hypot(x-d.x,y-d.y)>4)return;aedEnter(d.t,d.c)},true);/* the view saved on the first open stays, so ✕ still goes back to where he was */
addEventListener('keydown',e=>{if(!AED.on||e.key!=='Escape'||e.metaKey||e.ctrlKey||e.altKey)return;if(typing(e)||!ctxm.hidden)return;
  for(const id of['set','ib','dlg','np','cdlg','a2m','cdmWin'])if(aedShown(document.getElementById(id)))return;e.preventDefault();e.stopImmediatePropagation();aedLeave()},true);
function aedShown(el){return !!(el&&el.isConnected&&!el.hidden&&el.style.display!=='none'&&el.offsetParent!==null)}
{const st=document.createElement('style');st.textContent='#aedBar{position:absolute;z-index:30;display:flex;align-items:center;gap:4px;padding:4px 6px;border-radius:16px;background:rgba(26,31,48,.94);border:1px solid rgba(255,255,255,.12);font:500 11.5px Inter,Arial,sans-serif;white-space:nowrap;color:#cfd6e6}#aedBar[hidden]{display:none}#aedBar button{all:unset;cursor:pointer;padding:3px 10px;border-radius:11px;color:#cfd6e6;background:rgba(255,255,255,.05);border:1px solid rgba(255,255,255,.08)}#aedBar button:hover{background:rgba(255,255,255,.11)}#aedBar button[disabled]{opacity:.4;cursor:default}#aedBar button[data-aed=warp]{color:#ffe39a;border-color:rgba(255,211,90,.45)}#aedBar i{width:8px}#aedBar .aedNm{max-width:160px;overflow:hidden;text-overflow:ellipsis;padding:0 4px 0 6px;font-weight:700;color:#ececf1}';document.head.appendChild(st)}
/* AED 3 (Ilja 16 Dec 04:09): while the clip gain square is dragged the clip shows the detailed wave (peaks in band colours, the same
   look as during a warp-marker drag), back to the normal loudness wave on release. Same bands, no extra work. Off: UI.aedGw=false. */
const AEDW=new WeakMap();
function aedGwOn(c){return UI.aedGw!==false&&typeof ad!=='undefined'&&!!ad&&ad.k==='gain'&&ad.c===c}
{const _w=dsWaveDraw;dsWaveDraw=function(g,c){if(!aedGwOn(c))return _w.apply(this,arguments);AED.gw=1;try{return _w.apply(this,arguments)}finally{AED.gw=0}}}
{const _db=dsBands;dsBands=function(V0){const D=_db.apply(this,arguments);if(!AED.gw||!D||!(D.rch||D.rmono))return D;let o=AEDW.get(D);if(!o){o=Object.assign({},D,{rch:null,rmono:null});AEDW.set(D,o)}return o}}
window.AED_HOOKS={state:()=>({on:AED.on,cid:AED.c&&AED.c.id,tid:AED.t&&AED.t.id,pk:AED.pk}),enter:aedEnter,leave:aedLeave,act:aedAct,editKids:aedEditKids};
/* ===== end task AED ===== */
