/* task DCR (13 Dec 2026, Ilja): double-click puts a value back to its default, everywhere. One shared helper, so every new value
   readout only needs to call DCR.reset. Already covered before this task: every [data-c] knob/fader/slider (CT, line "dblclick ... C.spec.d"),
   Mixer settings sliders (data-mxs), balance, EQ gain/band, Orbit dials, Proxima, LFO handles, Capture, Map height, panel dividers.
   Added here: clip gain handle AND its dB readout (to 0 dB), fade lengths (to 0), fade curves (to straight), static sliders with a
   data-d (or the Voice windows' authored value). A reset is one undo step and a double-click never nudges first: the click's own
   drag change and undo steps are rolled back, then the reset is pushed once. */
const DCR={u:null,n:0};
DCR.reset=function(fn){pushUndo();fn();changed(false);DCR.n++};
DCR.fadeKeys=['gain','fi','fo','fic','foc'];
arr.addEventListener('pointerdown',e=>{try{const{x,y}=arrPt(e);if(y<AY||x<X0)return;const H=arrHit(x,y);if(!H.c||H.c.notes||DCR.fadeKeys.indexOf(H.zone)<0)return;const now=performance.now(),u=DCR.u;
  if(u&&u.id===H.c.id&&now-u.t<700)return;/* the second click of a double-click keeps the first click's snapshot */
  const s={};for(const k of DCR.fadeKeys)s[k]=H.c[k];DCR.u={id:H.c.id,t:now,len:UNDO.length,s}}catch(er){}},true);
arr.addEventListener('dblclick',e=>{try{const{x,y}=arrPt(e);if(y<AY||x<X0)return;const H=arrHit(x,y);if(!H.c||H.c.notes)return;const z=H.zone,c=H.c;
  const key=z==='gain'?'gain':z==='fi'?'fi':z==='fo'?'fo':z==='fic'?'fic':z==='foc'?'foc':null;if(!key)return;
  e.stopImmediatePropagation();e.preventDefault();
  const u=DCR.u;if(u&&u.id===c.id&&performance.now()-u.t<900){for(const k of DCR.fadeKeys)c[k]=u.s[k];while(UNDO.length>u.len)UNDO.pop()}DCR.u=null;
  if(!(c[key]))return;/* already at the default: nothing to push */
  DCR.reset(()=>{c[key]=0})}catch(er){console.error('DCR clip',er)}},true);
/* sliders: data-d is the default where the render site knows it (stem split, voices); the families below look it up by their data- key */
DCR.T={pq:{str:100,sw:50,rg:0,ob:0,kf:0},fs:{gt:100,gv:60,gr:0,ht:12,hv:15,hl:8,hb:0,cs:0},cd:{thr:-45,min:200,pre:10,post:30},
  eg:{depth:60,center:.5,rate:1,phase:0,curve:0},r:{gate:60,swing:0,strum:0},mp:{hz:1,a:10,d:200,s:.6,r:300,gl:.2,ph:0,at:5,rl:120,th:-40},
  a:{gate:-48,minMs:60,relMs:80,ch:100},ag:{t_off:0,t_phase:0,t_warp:0,t_tilt:0,t_bendw:100,warp:0,curve:0}};
DCR.sel=[['#prQl input',0],['.lfgs input',50],['#wzHits input',50]];/* Live quantize amount, ghost notes visibility, hit sensitivity */
DCR.of=function(i){if(i.dataset.d!=null&&i.dataset.d!=='')return i.dataset.d;if(i.closest('#vxWin,#vaiWin')&&i.hasAttribute('value')&&!i.dataset.va)return i.defaultValue;
  for(const[q,v]of DCR.sel)if(i.matches(q))return v;
  for(const k in DCR.T){const a=i.dataset[k];if(a!=null&&DCR.T[k][a]!==undefined&&!(k==='mp'&&i.closest('[data-c]')))return DCR.T[k][a]}
  if(i.dataset.k!=null&&i.closest('.a2r')&&typeof A2MD==='object'&&A2MD[i.dataset.k]!==undefined&&typeof A2MD[i.dataset.k]==='number')return A2MD[i.dataset.k];
  if(i.dataset.a==='db'&&i.closest('.ftsl,.ft27,.ftvc,.v'))return 0;return null};
document.addEventListener('dblclick',e=>{const i=e.target;if(!i||i.type!=='range'||i.closest('[data-c]'))return;const d=DCR.of(i);if(d==null||i.value===String(d))return;
  i.value=d;i.dispatchEvent(new Event('input',{bubbles:true}));i.dispatchEvent(new Event('change',{bubbles:true}));DCR.n++},true);
window.DCR_HOOKS={reset:DCR.reset,count:()=>DCR.n};
/* ===== end task DCR ===== */
