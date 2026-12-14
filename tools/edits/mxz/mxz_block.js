/* ===== task MXZ (Ilja, 14-15 Dec 2026): Mixer channel and master layout fixes =====
   Ilja (00:20): the output menu ("Master") was squished, Mute/Solo/Record ran off the bottom of the channels, the small value box
   under the fader (-1.9) goes (the level shows on top while you change it), sends start off when the Mixer first opens, and with the
   cables off there is no cable tab at the bottom (it stayed behind before, whatever the screen size).
   Ilja (00:29): only the master channel less tall: its top sits just under the channel names, so with the master pinned you can
   still read the names of the channels behind it, and it stays clear of the window tab at the top right.
   Cost: CSS plus one measure after each mixer fit (layout is already fresh there); no loop, no timer. UI.mxzX=false = the old layout. */
const MXZ_CSS=`
html body #mixWin.mxzOn .mx:not(.master)>*:not(.mxv){flex-shrink:0}
html body #mixWin.mxzOn .mx:not(.master)>.mxv{min-height:24px!important}
html body #mixWin.mxzOn .mx .mxout{flex-shrink:0;height:20px;min-height:20px!important;margin-top:3px;padding:0 6px;line-height:14px;box-sizing:border-box}
html body #mixWin.mxzOn .mx .mxf>output{display:none!important}
html body #mixWin.mxzOn .mx.master,html body #mixWin.mxzOn.wceOn .mx.master{margin-top:var(--mxzTop,24px)!important;padding-top:6px!important}
html body #mixWin.mxzOn>.abxtab{display:none}
html body #mixWin.mxzOn.mxcab>.abxtab{display:block}
`;
function mxzCss(){if(document.getElementById('mxzCss'))return;const st=document.createElement('style');st.id='mxzCss';st.textContent=MXZ_CSS;document.head.appendChild(st)}
/* where the master starts: under the channel names and under the window tab, measured once per fit */
function mxzTop(){if(UI.mxzX===false)return;const w=document.getElementById('mixWin');if(!w||w.hidden)return;mxzCss();w.classList.add('mxzOn');
  const ms=w.querySelector('.mxs'),ch=ms&&ms.querySelector('.mx[data-id]:not(.master)'),n=ch&&ch.querySelector('.mxn'),fb=ms&&ms.parentElement,tab=w.querySelector(':scope>.fwh');if(!ms||!n||!ms.offsetHeight)return;
  /* offsets only (no rect or style reads): the names' bottom inside the channel, and the tab's bottom measured from the channel's top */
  const rel=e=>{let y=0;while(e&&e!==ms){const p=e.offsetParent;y+=e.offsetTop+(p&&p!==ms?p.clientTop:0);e=p}return y};let top=rel(n)-rel(ch)+n.offsetHeight+4;if(tab&&tab.offsetHeight&&fb){const st=fb.offsetTop+ms.offsetTop+rel(ch);top=Math.max(top,tab.offsetTop+tab.offsetHeight-st+3)}
  top=Math.round(Math.min(60,Math.max(0,top)));if(ms.style.getPropertyValue('--mxzTop')!==top+'px')ms.style.setProperty('--mxzTop',top+'px')}
/* the cable tab at the bottom edge belongs to the cables: gone as soon as they are off */
function mxzCab(){const w=document.getElementById('mixWin');if(!w)return;if(!(mxsO().cab)){const tb=w.querySelector(':scope>.abxtab');if(tb)tb.remove()}}
{const _f=mxFit;mxFit=function(){const r=_f.apply(this,arguments);try{mxzTop()}catch(e){}return r}}
{const _a=mxsApply;mxsApply=function(){const r=_a.apply(this,arguments);try{mxzCab()}catch(e){}return r}}
{const _d=cabDraw;cabDraw=function(){const r=_d.apply(this,arguments);try{mxzCab()}catch(e){}return r}}
/* sends start off the first time the Mixer opens after a start; switching them on afterwards stays for the session */
{let once=0;const _o=openMixer;openMixer=function(){if(!once&&UI.mxzX!==false){once=1;if(UI.mxs&&UI.mxs.snd){UI.mxs=Object.assign({},UI.mxs,{snd:0});try{saveUI()}catch(e){}}}
  const r=_o.apply(this,arguments);try{mxzCss();const w=document.getElementById('mixWin');if(w&&UI.mxzX!==false)w.classList.add('mxzOn');mxzTop()}catch(e){}return r}}
/* ===== end of task MXZ ===== */
