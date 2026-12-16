/* ===== task SSV (Ilja, 16 Dec 2026 04:32): the Mixer's stereoscopes move again, a clean first open, a smaller Mixer tab =====
   1. Task MXO (15 Dec) kept the Mixer pan stereoscope only on the selected strip, in every look. Ilja: on Optimised (and Full effects)
      every strip's stereoscope moves. Selected-only stays for Lighter and Lightest, Live mode and Extra light (task XLT has its own piece).
      Cost: the engine already reads every shown track for the header screens; this only adds one copy per strip into the Mixer's shared
      canvas (task MXC), 30 a second. UI.ssvAll=false = the MXO behaviour.
   2. The pan line (white) and the centre hairline of a Mixer screen were added by the stereoscope tick, which only runs while sound plays:
      the first open of the Mixer showed empty screens. Now each screen gets them when the Mixer is fitted (once per screen, no loop).
   3. The channel pictures drew late (missed) rows as a faint dotted pattern (task MSQ 7). Ilja: no texture inside the Mixer screens.
      Missed time stays empty (MSQ 6), without dots. UI.ssvDots=true = the dots back.
   4. The Mixer's window tab (drag dots, MIXER, gear, X) is drawn 20 % smaller, anchored at its top right, and the master strip starts
      higher by the room the tab gave up (mxzTop), so the master is taller by the same amount. UI.ssvTab=false = old size.
   Counters: SSV_HOOKS.n(). ===== */
const SSV={K:.8,n:{decor:0,fit:0}};
function ssvAll(){try{if(UI.ssvAll===false)return false;if(typeof lvmLive==='function'&&lvmLive())return false;return pmEff()>=2}catch(e){return false}}
function ssvTabK(){try{return UI.ssvTab===false?1:SSV.K}catch(e){return SSV.K}}
/* 1: MXO's selected-only stereoscope piece is off on Optimised and Full effects */
{const _o=mxoOn;mxoOn=function(k){if(k==='Sse'&&ssvAll())return false;return _o.apply(this,arguments)}}
{const _s=sseMxCv;sseMxCv=function(p){if(p&&p._mxoCl===1&&ssvAll())p._mxoCl=0;/* cleared again if the look goes back below Optimised */return _s.apply(this,arguments)};if(window.sseMxCv===_s)window.sseMxCv=sseMxCv}
/* 2: pan line and centre hairline on every Mixer screen at each fit (sseMxDecor adds them once per screen) */
function ssvDecor(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;
  for(const p of w.querySelectorAll('.mx[data-id]:not(.master) .mxp[data-k="hp"]')){if(p._ssed)continue;try{sseMxDecor(p);if(p._ssed)SSV.n.decor++}catch(e){}}}
/* 3: no dotted rows */
try{if(UI.ssvDots!==true)UI.msqLag=false;else if(UI.msqLag===false)delete UI.msqLag}catch(e){}
/* 4: the tab, 20 % smaller from its top right corner */
function ssvCss(){let st=document.getElementById('ssvCss');if(!st){st=document.createElement('style');st.id='ssvCss';document.head.appendChild(st)}
  const k=ssvTabK(),t=k===1?'':'html body #mixWin#mixWin.wceOn>.fwh,html body #mixWin#mixWin>.fwh{transform:scale('+k+')!important;transform-origin:100% 0!important}';if(st.textContent!==t)st.textContent=t}
/* mxzTop again, with the tab's drawn height (offsetHeight is the unscaled box) */
{const _m=mxzTop;mxzTop=function(){const k=ssvTabK();ssvCss();if(k===1)return _m.apply(this,arguments);if(UI.mxzX===false)return;const w=document.getElementById('mixWin');if(!w||w.hidden)return;mxzCss();w.classList.add('mxzOn');
  const ms=w.querySelector('.mxs'),ch=ms&&ms.querySelector('.mx[data-id]:not(.master)'),n=ch&&ch.querySelector('.mxn'),fb=ms&&ms.parentElement,tab=w.querySelector(':scope>.fwh');if(!ms||!n||!ms.offsetHeight)return;
  const rel=e=>{let y=0;while(e&&e!==ms){const p=e.offsetParent;y+=e.offsetTop+(p&&p!==ms?p.clientTop:0);e=p}return y};let top=rel(n)-rel(ch)+n.offsetHeight+4;
  if(tab&&tab.offsetHeight&&fb){const st=fb.offsetTop+ms.offsetTop+rel(ch);top=Math.max(top,tab.offsetTop+tab.offsetHeight-st+3)-tab.offsetHeight*(1-k)}/* the room the tab gave up goes to the master */
  top=Math.round(Math.min(60,Math.max(0,top)));if(ms.style.getPropertyValue('--mxzTop')!==top+'px')ms.style.setProperty('--mxzTop',top+'px')};try{Object.defineProperty(mxzTop,'name',{value:'mxzTop'})}catch(e){}}
{const _f=mxFit;mxFit=function(){const r=_f.apply(this,arguments);SSV.n.fit++;try{ssvDecor()}catch(e){}return r}}
ssvCss();
window.SSV_HOOKS={all:ssvAll,tabK:ssvTabK,n:()=>Object.assign({},SSV.n)};
/* ===== end of task SSV ===== */
