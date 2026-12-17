/* ===== task MRN (Ilja, 16 Dec 2026: "You should still be able to slide attack up and down. The main slider shouldn't be moving, but there
   should be an indication that the LFO is going up and down ... and you can change where the LFO goes up and down. So you can pick the range.")
   A modulated knob or slider shows and drags its BASE (the value you set); the modulation is drawn around it, as in Bitwig:
   knobs get an outer ring arc (the range the modulators can reach) with a dot at the value that sounds now; sliders (vb, cs, fd, tv, hb) get a
   faint band over the range and a line at the value that sounds now. The bright notch at the end of the range (the depth handle) drags
   the route's depth (r.d: the "Saw · Attack 35%" number), so the range is set on the control itself; double-click it to flip the direction.
   Cmd/Ctrl-drag anywhere on a modulated control also drags the depth (needed when the depth is 0 and the notch sits on the main handle).
   How: modTick still writes the sounding value (web engine) and keeps r.b as the base, unchanged. A modTick wrapper builds MRN.by
   (pid -> base, low, high, colour, routes) from the same routes, nothing else; a paintCtl wrapper paints a modulated control with its base
   (C.get swapped for the call) and sets the overlay; the knob/slider drag starts from the base (cd.n0) and keeps r.b on the dragged value.
   With 421Thalamus playing, the dot/line follows the engine's report (VE_HOOKS.rep) when it has the parameter.
   Cost: no loop, timer, canvas, observer or layout read of its own; the overlay is painted only when modTick repaints the control (value
   changed), as before. Switch: UI.mrnOff=true = old behaviour (the control itself moves).
   Ilja 17 Dec 01:18: slider strip moved OUTSIDE the bar and drawn like the dial ring (see mrnDraw). Ilja 17 Dec 01:04: the moving part was hard to see: line now 4 px bright colour between dark edges, dot bigger with a dark rim, band and ring brighter (still see-through). ===== */
const MRN={by:new Map(),t:0,dr:null,pid:new Map()};
const MRN_ANC=(()=>{try{return CSS.supports('anchor-name','--x')&&CSS.supports('anchor-scope','--x')}catch(e){return false}})();
const MRN_TR={vb:['.vt',3,1],cs:['.cr',7,0],fd:['.ft',4.5,0],tv:['.tvt',0,1],hb:[null,0,0]};/* track element, inset px, vertical */
function mrnOff(){try{return UI.mrnOff===true}catch(e){return true}}
/* the reach of one modulator, before the route's depth: [low, high] of what modVal returns */
function mrnExt(m){const P=m.p||{},a=P.amt==null?1:+P.amt;let lo=0,hi=1;
  if(m.type==='lfo'||m.type==='rnd'){if(!P.uni)lo=-1}else if(m.type==='steps'){if(P.bi)lo=-1}else if(m.type==='side'){if(P.inv){lo=-1;hi=0}}
  return[lo*a,hi*a]}
function mrnBuild(){const by=new Map();
  for(const t of S.tracks||[])for(const m of t.mods||[]){if(m.off||!m.routes)continue;const[x0,x1]=mrnExt(m),T=MODT[m.type]||{};
    for(const r of m.routes){if(!r||!r.pid||r.pid.startsWith('x:'))continue;let E=by.get(r.pid);if(!E){E={lo:0,hi:0,rs:[],c:T.c||'#4cc9f0',b:null};by.set(r.pid,E)}
      const p=x0*r.d,q=x1*r.d;E.lo+=Math.min(p,q);E.hi+=Math.max(p,q);E.rs.push({m,r,x0,x1});if(E.b==null&&r.b!=null)E.b=r.b}}
  /* r.last = what the parameter really holds after modTick's write: a stepped parameter (notes, choices) rounds the written value, and
     modTick read that rounding as "you moved the knob" and took it as the new base, so the base crept along with the modulation */
  for(const[pid,E]of by){const e=PAREG.get(pid);if(!e)continue;let n;try{n=e.spec.n(e.get())}catch(er){continue}for(const o of E.rs)if(o.r.last!=null)o.r.last=n}
  MRN.by=by;MRN.t=performance.now()}
function mrnPidOf(el){const c=el.dataset.c;let t=null;try{t=curT()}catch(e){}const k=c+'|'+(t?t.id:'');let p=MRN.pid.get(k);
  if(p===undefined){try{p=t?ct2pa(c,t):null}catch(e){p=null}if(MRN.pid.size>4000)MRN.pid.clear();MRN.pid.set(k,p||null)}return p||null}
function mrnGet(el){if(mrnOff()||!MRN.by.size)return null;if(performance.now()-MRN.t>600){MRN.by=new Map();return null}
  const C=CT.get(el.dataset.c);if(!C||(C.kind!=='kn'&&!MRN_TR[C.kind]))return null;const pid=mrnPidOf(el);if(!pid)return null;const E=MRN.by.get(pid);return E?{E,pid,C}:null}
/* the route the depth handle moves: the one whose modulator is open in the editor, else the first */
function mrnRoute(E){let open=null;try{open=new Set(Object.values(UI.mdEd||{}))}catch(e){}for(const o of E.rs)if(open&&open.has(o.m.id))return o;return E.rs[0]}
function mrnEnd(E,b){const o=mrnRoute(E);if(!o)return null;const x=Math.abs(o.x1)>=Math.abs(o.x0)?o.x1:o.x0;return{o,x,raw:b+x*o.r.d,end:clamp(b+x*o.r.d,0,1)}}
function mrnArc(a0,a1,r){if(a1-a0<.4)return'';const t0=a0*Math.PI/180,t1=a1*Math.PI/180;return`M${(18+r*Math.sin(t0)).toFixed(2)} ${(18-r*Math.cos(t0)).toFixed(2)}A${r} ${r} 0 ${a1-a0>180?1:0} 1 ${(18+r*Math.sin(t1)).toFixed(2)} ${(18-r*Math.cos(t1)).toFixed(2)}`}
function mrnDraw(el,C,E,b,v){const lo=clamp(b+E.lo,0,1),hi=clamp(b+E.hi,0,1),H=mrnEnd(E,b),h=H?H.end:hi;
  const key=lo.toFixed(4)+hi.toFixed(4)+v.toFixed(4)+h.toFixed(4)+E.c;if(el._mrnK===key)return;el._mrnK=key;
  if(!el._mrnO){el._mrnO=true;el.classList.add('mrnOn')}el.style.setProperty('--mrnC',E.c);
  if(C.kind==='kn'){const sv=el.querySelector('svg');if(!sv)return;let R=sv.querySelector('.mrnR');if(!R){sv.insertAdjacentHTML('beforeend','<path class="mrnR"/><circle class="mrnV" r="2.5"/><circle class="mrnH" r="2.7"><title>Drag: how far the modulation reaches · double-click: flip</title></circle>');R=sv.querySelector('.mrnR')}
    const A=n=>-135+270*n,RR=16.6;R.setAttribute('d',mrnArc(A(lo),A(hi),RR));const[vx,vy]=kp(A(v),RR),[hx,hy]=kp(A(h),RR),V=sv.querySelector('.mrnV'),HH=sv.querySelector('.mrnH');
    V.setAttribute('cx',vx.toFixed(2));V.setAttribute('cy',vy.toFixed(2));HH.setAttribute('cx',hx.toFixed(2));HH.setAttribute('cy',hy.toFixed(2));return}
  /* Ilja 17 Dec 01:18: outside the bar, drawn like the dial's ring: a strip beside the track (CSS anchor positioning on the track,
     so no layout read), range in the ring's colour, the moving value as the same light dot, the depth notch as the same ring dot */
  const T=MRN_TR[C.kind],tr=T[0]?el.querySelector(T[0]):el;if(!tr)return;const out=MRN_ANC&&tr!==el,host=out?el:tr;let O=host.querySelector(':scope>.mrnO');
  if(!O){if(out)tr.classList.add('mrnAn');host.insertAdjacentHTML('beforeend',`<i class="mrnO ${T[2]?'v':'h'} ${out?'out':'in'}" style="--mi:${T[1]}px"><s></s><b></b><a title="Drag: how far the modulation reaches · double-click: flip"></a></i>`);O=host.querySelector(':scope>.mrnO')}
  O.style.setProperty('--ma',lo.toFixed(4));O.style.setProperty('--mb',hi.toFixed(4));O.style.setProperty('--mv',v.toFixed(4));O.style.setProperty('--mh',h.toFixed(4));O.classList.toggle('near',!O.classList.contains('out')&&Math.abs(h-b)<.07)/* on top of the main handle: the main handle wins (Cmd/Ctrl-drag sets the depth) */}
function mrnClear(el){el._mrnO=false;el._mrnK='';el.classList.remove('mrnOn');for(const x of el.querySelectorAll('.mrnO,.mrnR,.mrnV,.mrnH'))x.remove();for(const x of el.querySelectorAll('.mrnAn'))x.classList.remove('mrnAn')}
/* modTick: unchanged, then the index for the paint */
{const _mt=modTick;modTick=function(now){const r=_mt.apply(this,arguments);try{if(!mrnOff())mrnBuild()}catch(e){if(!mrnBuild._e){mrnBuild._e=1;console.warn('task MRN',e)}}return r}}
/* paint: a modulated control shows its base, the overlay shows the modulation */
{const _p=paintCtl;paintCtl=function(el){let G=null;try{G=el&&el.dataset&&mrnGet(el)}catch(e){G=null}
  if(!G){const r=_p.apply(this,arguments);if(el&&el._mrnO)try{mrnClear(el)}catch(e){}return r}
  const{E,pid,C}=G,g=C.get;let real;try{real=C.spec.n(g())}catch(e){return _p.apply(this,arguments)}
  let b=E.b!=null?E.b:real;
  if(cd&&cd.el===el){b=cd.cn!=null?cd.cn:cd.ln!=null?cd.ln:cd.n0;for(const o of E.rs){o.r.b=b;o.r.last=real}E.b=b}/* your drag is the new base at once */
  let v=real;try{if(play.on&&window.VE_HOOKS&&VE_HOOKS.rep&&typeof VE_HOOKS.rep.get==='function'){const x=VE_HOOKS.rep.get(pid);if(typeof x==='number'&&isFinite(x))v=x}}catch(e){}
  const bv=C.spec.v(clamp(b,0,1));let r;C.get=()=>bv;try{r=_p.apply(this,arguments)}finally{C.get=g}
  try{mrnDraw(el,C,E,clamp(b,0,1),clamp(v,0,1))}catch(e){}return r}}
/* the knob/slider drag starts from the base, not from where the modulation happens to be */
document.addEventListener('pointerdown',e=>{if(!cd||!cd.el||MRN.dr)return;const G=mrnGet(cd.el);if(!G||G.E.b==null)return;cd.n0=G.E.b;cd.cn=null;cd.ln=null},true);
/* the depth handle */
window.addEventListener('pointerdown',e=>{if(e.button!==0||mrnOff())return;try{if(MOD.map)return}catch(er){}let h=e.target.closest&&e.target.closest('.mrnH,.mrnO>a');if(!h&&(e.metaKey||e.ctrlKey))h=e.target.closest&&e.target.closest('.mrnOn');if(!h)return;const el=h.closest('[data-c]');if(!el)return;
  const G=mrnGet(el);if(!G)return;const b=G.E.b!=null?G.E.b:G.C.spec.n(G.C.get()),H=mrnEnd(G.E,b);if(!H||Math.abs(H.x)<1e-6)return;
  e.preventDefault();e.stopPropagation();const T=MRN_TR[G.C.kind],tr=T&&(T[0]?el.querySelector(T[0]):el),span=G.C.kind==='kn'?160:Math.max(20,(T[2]?tr.clientHeight:tr.clientWidth)-2*T[1]);
  MRN.dr={el,pid:G.pid,o:H.o,x:H.x,b,e0:H.raw,vx:e.clientX,vy:e.clientY,kn:G.C.kind==='kn',vert:G.C.kind==='kn'||!!(T&&T[2]),span,pushed:false};try{h.setPointerCapture(e.pointerId)}catch(er){}el.classList.add('mrnDr')},true);
window.addEventListener('pointermove',e=>{const D=MRN.dr;if(!D)return;e.stopPropagation();const fine=e.shiftKey?.25:1,dp=(D.vert?(D.vy-e.clientY):(e.clientX-D.vx))/D.span*fine,p=D.e0+dp;
  if(!D.pushed){pushUndo();D.pushed=true}D.o.r.d=Math.round(clamp((p-D.b)/D.x,-1,1)*1000)/1000;mrnBuild();D.el._mrnK='';paintCtl(D.el);
  try{D.el.dataset.mrnD=Math.round(D.o.r.d*100)+'%'}catch(er){}},true);
const mrnUp=e=>{const D=MRN.dr;if(!D)return;MRN.dr=null;D.el.classList.remove('mrnDr');delete D.el.dataset.mrnD;if(D.pushed){changed(false);renderFx()}};
window.addEventListener('pointerup',mrnUp,true);window.addEventListener('pointercancel',mrnUp,true);
window.addEventListener('dblclick',e=>{if(mrnOff())return;const h=e.target.closest&&e.target.closest('.mrnH,.mrnO>a');if(!h)return;const el=h.closest('[data-c]'),G=el&&mrnGet(el);if(!G)return;
  e.preventDefault();e.stopPropagation();const o=mrnRoute(G.E);if(!o)return;pushUndo();o.r.d=-o.r.d;changed(false);renderFx()},true);
(function(){const st=document.createElement('style');st.id='mrnCss';st.textContent=`
.kn.mrnOn svg{overflow:visible}
.kn svg .mrnR{fill:none;stroke:color-mix(in srgb,var(--mrnC) 80%,#fff);stroke-width:2.6;stroke-linecap:round;opacity:.62;pointer-events:none}
.kn svg .mrnV{fill:color-mix(in srgb,var(--mrnC) 45%,#fff);stroke:rgba(0,0,0,.75);stroke-width:1.1;pointer-events:none}
.kn svg .mrnH{fill:#0d0f14;stroke:var(--mrnC);stroke-width:1.3;cursor:ns-resize;pointer-events:all;opacity:.75}
.kn:hover svg .mrnH,.kn.mrnDr svg .mrnH{opacity:1;fill:var(--mrnC)}
.mrnO{position:absolute;pointer-events:none;z-index:3;--ma:0;--mb:0;--mv:0;--mh:0;--mL:color-mix(in srgb,var(--mrnC) 80%,#fff)}
[data-c].mrnOn{anchor-scope:--mrnT}[data-c].mrnOn:not(.kn){position:relative}.mrnAn{anchor-name:--mrnT}
.mrnO.v.out{position-anchor:--mrnT;top:anchor(top);bottom:anchor(bottom);left:calc(anchor(right) + 2px);width:8px}
.mrnO.h.out{position-anchor:--mrnT;left:anchor(left);right:anchor(right);top:calc(anchor(bottom) + 2px);height:8px}
.mrnO.v.in{top:0;bottom:0;right:0;width:8px}.mrnO.h.in{left:0;right:0;bottom:0;height:8px}
.mrnO>s,.mrnO>b,.mrnO>a{position:absolute;display:block;text-decoration:none}
.mrnO>s{background:var(--mL);opacity:.62;border-radius:2px}
.mrnO>b{width:5px;height:5px;border-radius:50%;background:color-mix(in srgb,var(--mrnC) 45%,#fff);border:1.2px solid rgba(0,0,0,.75)}
.mrnO>a{pointer-events:auto;width:12px;height:12px}
.mrnO>a::after{content:'';position:absolute;left:2px;top:2px;width:5px;height:5px;border-radius:50%;background:#0d0f14;border:1.4px solid var(--mrnC);opacity:.8}
[data-c]:hover .mrnO>a::after,.mrnDr .mrnO>a::after{opacity:1;background:var(--mrnC)}
.mrnO.near>a{pointer-events:none;opacity:.4}
.mrnO.v>s{left:2.5px;width:3px;bottom:calc(var(--mi) + (100% - 2*var(--mi)) * var(--ma));height:calc((100% - 2*var(--mi)) * (var(--mb) - var(--ma)))}
.mrnO.v>b{left:-0.2px;bottom:calc(var(--mi) + (100% - 2*var(--mi)) * var(--mv));margin-bottom:-3.7px}
.mrnO.v>a{left:-2px;bottom:calc(var(--mi) + (100% - 2*var(--mi)) * var(--mh));margin-bottom:-6px;cursor:ns-resize}
.mrnO.h>s{top:2.5px;height:3px;left:calc(var(--mi) + (100% - 2*var(--mi)) * var(--ma));width:calc((100% - 2*var(--mi)) * (var(--mb) - var(--ma)))}
.mrnO.h>b{top:-0.2px;left:calc(var(--mi) + (100% - 2*var(--mi)) * var(--mv));margin-left:-3.7px}
.mrnO.h>a{top:-2px;left:calc(var(--mi) + (100% - 2*var(--mi)) * var(--mh));margin-left:-6px;cursor:ew-resize}
[data-mrn-d]::after{content:attr(data-mrn-d);position:absolute;left:50%;top:-14px;transform:translateX(-50%);font:600 10px/12px var(--ffu);color:var(--mrnC);pointer-events:none;white-space:nowrap}`;document.head.appendChild(st)})();
try{window.MRN_HOOKS={stat:()=>({targets:MRN.by.size,age:Math.round(performance.now()-MRN.t)}),build:mrnBuild}}catch(e){}
/* ===== end task MRN ===== */
