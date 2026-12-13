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
/* sliders: data-d is the default; the Voice windows' sliders are authored with it as their value attribute */
document.addEventListener('dblclick',e=>{const i=e.target;if(!i||i.type!=='range'||i.closest('[data-c]'))return;let d=i.dataset.d;if(d==null&&i.closest('#vxWin,#vaiWin'))d=i.defaultValue;if(d==null||d==='')return;if(i.value===String(d))return;
  i.value=d;i.dispatchEvent(new Event('input',{bubbles:true}));i.dispatchEvent(new Event('change',{bubbles:true}));DCR.n++},true);
window.DCR_HOOKS={reset:DCR.reset,count:()=>DCR.n};
/* ===== end task DCR ===== */
