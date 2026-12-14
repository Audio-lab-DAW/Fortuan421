/* ===== task MTC (Ilja, 14 Dec 2026, benchmark B1 v1.371, fixes 5 to 11: main-thread cost at Heavy) =====
   Same look and behaviour, less work on the page's main thread. UI.mtc=false switches all of it off, UI.mtc<Part>=false one part. */
window.MTC={on:k=>{try{return UI.mtc!==false&&UI['mtc'+k]!==false}catch(e){return true}},
 /* mutation records whose attributes end where they started (written again with the same value, or set and put back in one go) */
 same(ms){const first=new Map();for(const m of ms){const k=m.target;let o=first.get(k);if(!o)first.set(k,o=new Map());if(!o.has(m.attributeName))o.set(m.attributeName,m.oldValue)}
  for(const[el,o]of first)for(const[a,v]of o)if(v!==el.getAttribute(a))return false;return true},
 /* fix 8: one string of everything a light room's lights are made from (lamps, controls in relief, rows: element, class, colour, place to 0.01 px) */
 lsig(ep,k,dpr,sx,sy,Ls,ALL,RW){const f=v=>Math.round(v*100),c=e=>typeof e.className==='string'?e.className:'';let s=ep+'|'+k+'|'+dpr+'|'+sx+'|'+sy+'|';
  for(const b of Ls)s+=MTC.id(b.el)+' '+c(b.el)+' '+b.col+b.pow+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+';';s+='#';
  for(const b of ALL)s+=MTC.id(b.el)+' '+c(b.el)+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+','+(b.H==null?'':b.H)+';';s+='#';
  for(const b of RW)s+=MTC.id(b.el)+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+';';return s},
 id(el){let v=MTC.ids.get(el);if(!v)MTC.ids.set(el,v=++MTC.idn);return v},ids:new WeakMap(),idn:0};
/* fix 6 (Mixer open): the Mixer's shared picture canvas measured every picture after each of the 6 fits of an opening (about 90 ms each at Heavy);
   now it is measured once, in the next frame's read phase, or right before the first picture is drawn, whichever comes first */
{const _g=mxcGeo,M={p:0};const flush=()=>{if(M.p){M.p=0;_g()}};
 mxcGeo=function(){if(!MTC.on('Mxc'))return _g.apply(this,arguments);if(!M.p){M.p=1;(window.pcuPre||requestAnimationFrame)(flush)}};
 const _G=mxcG;mxcG=function(){flush();return _G.apply(this,arguments)};const _S=mxcSse;mxcSse=function(){flush();return _S.apply(this,arguments)};
 const _p=pm3Rest;pm3Rest=function(){if(M.p)return false;return _p.apply(this,arguments)};const _q=ltMxQuiet;ltMxQuiet=function(){if(M.p)return false;return _q.apply(this,arguments)};
 MTC.mxcFlush=flush}
function mtcTitle(el,t){if(el.title!==t)el.title=t}
/* Ilja (14 Dec 02:33, "smooth, or remove it completely ... one or the other"): the slow glow drift inside lit device buttons is removed; the
   buttons keep their lit glass look, standing still (the look they already had under reduced motion). Smooth would mean the compositor
   redrawing the screen at every refresh (240 a second) in the graphics process, which is already the limit at Light and Normal; held and
   stepped by hand (as since 8 Dec) every step was a full layer list rebuild on the page, 30 a second while playing. UI.mtcGlow=false = back. */
{const st=document.createElement('style');st.id='mtcGlowCss';st.textContent=['.seg','.abt','.etm','.ndtb','.eqty'].map(g=>'html:not(.mtcGlow) .dev '+g+'>button::after').join(',')+'{animation:none!important;will-change:auto!important}';document.head.appendChild(st);
 const sync=()=>{try{document.documentElement.classList.toggle('mtcGlow',UI.mtcGlow===false)}catch(e){}};sync();MTC.glow=sync}
/* ===== end task MTC ===== */
