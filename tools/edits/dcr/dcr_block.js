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
DCR.id={setTrans:100,setGDark:0,setEdge:0,setBg:35,setHue:215,setTint:25,setClipA:60,setGrid:30,phW:1,msHi:90,msLo:70,msLvl:80,zsSpeed:100,ttV:-24,balR:0};/* the Settings table's own defaults ("d") */
DCR.sel=[['#prQl input',0],['.lfgs input',50],['#wzHits input',50]];/* Live quantize amount, ghost notes visibility, hit sensitivity */
DCR.of=function(i){if(i.id==='setScale'&&typeof lfAutoScale==='function')return lfAutoScale();if(i.id&&DCR.id[i.id]!==undefined)return DCR.id[i.id];if(i.dataset.d!=null&&i.dataset.d!=='')return i.dataset.d;if(i.closest('#vxWin,#vaiWin')&&i.hasAttribute('value')&&!i.dataset.va)return i.defaultValue;
  for(const[q,v]of DCR.sel)if(i.matches(q))return v;
  for(const k in DCR.T){const a=i.dataset[k];if(a!=null&&DCR.T[k][a]!==undefined&&!(k==='mp'&&i.closest('[data-c]')))return DCR.T[k][a]}
  if(i.dataset.k!=null&&i.closest('.a2r')&&typeof A2MD==='object'&&A2MD[i.dataset.k]!==undefined&&typeof A2MD[i.dataset.k]==='number')return A2MD[i.dataset.k];
  if(i.dataset.a==='db'&&i.closest('.ftsl,.ft27,.ftvc,.v'))return 0;return null};
document.addEventListener('dblclick',e=>{const i=e.target;if(!i||i.type!=='range'||i.closest('[data-c]'))return;const d=DCR.of(i);if(d==null||i.value===String(d))return;
  i.value=d;i.dispatchEvent(new Event('input',{bubbles:true}));i.dispatchEvent(new Event('change',{bubbles:true}));DCR.n++},true);
/* piano roll: a double-click in the velocity lane puts the notes at that spot back to the default velocity (PR.vel starts at .8) */
prc.addEventListener('pointerdown',e=>{try{const o=prClip();if(!o)return;const{y,h}=prPt(e);if(UI.prvHide||y<h-VELH||(PR.lane||'vel')!=='vel')return;const now=performance.now(),u=DCR.pv;
  if(u&&now-u.t<700)return;const m=new Map();for(const n of o.c.notes)m.set(n,n.v);DCR.pv={t:now,len:UNDO.length,m,vel:PR.vel}}catch(er){}},true);
prc.addEventListener('dblclick',e=>{try{const o=prClip();if(!o)return;const{x,y,h}=prPt(e);if(UI.prvHide||y<h-VELH||(PR.lane||'vel')!=='vel')return;e.stopImmediatePropagation();e.preventDefault();
  const u=DCR.pv;if(u&&performance.now()-u.t<900){for(const[n,v]of u.m)n.v=v;PR.vel=u.vel;while(UNDO.length>u.len)UNDO.pop()}DCR.pv=null;
  let hits=o.c.notes.filter(n=>Math.abs(KEYW+(n.s-PR.x)*PR.ppb-x)<5);if(hits.some(n=>n.sel))hits=hits.filter(n=>n.sel);hits=hits.filter(n=>Math.abs(n.v-.8)>1e-6);if(!hits.length)return;
  DCR.reset(()=>{for(const n of hits)n.v=.8;dirty=true})}catch(er){console.error('DCR piano roll',er)}},true);
/* Audio Clip device picture: the two fade dots at the top corners go back to 0 */
fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown)return;const now=performance.now(),u=DCR.cu;if(u&&now-u.t<700)return;const f=findClip(CDV.shown);if(!f)return;DCR.cu={t:now,id:f.c.id,len:UNDO.length,fi:f.c.fi,fo:f.c.fo}},true);
fxin.addEventListener('dblclick',e=>{try{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown||UI.cdvTab==='spread')return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,x=e.offsetX,y=e.offsetY,P=CDVP,ww=cv.clientWidth-P.l-P.r,fx=P.l+(c.fi||0)/c.len*ww,fox=P.l+ww-(c.fo||0)/c.len*ww;let k=null;
  if(Math.abs(y-P.t)<13){if(Math.abs(x-fx)<10&&(x<=fox||Math.abs(x-fx)<=Math.abs(x-fox)))k='fi';else if(Math.abs(x-fox)<10)k='fo'}if(!k)return;
  const u=DCR.cu;if(u&&u.id===c.id&&performance.now()-u.t<900){c.fi=u.fi;c.fo=u.fo;while(UNDO.length>u.len)UNDO.pop()}DCR.cu=null;if(!c[k])return;
  DCR.reset(()=>{c[k]=0});renderFx();cdvPaint()}catch(er){console.error('DCR clip device',er)}},true);
window.DCR_HOOKS={reset:DCR.reset,count:()=>DCR.n};
/* ===== end task DCR ===== */
