/* ===== task MFB (Ilja 16 Dec 2026, picked design J = B folder tab + E group bridge on the Mixer top designs page; redone 16 Dec 21:00 to match
   the mock): each Mixer channel shows its track icon in its header (the same icon as on the track list). A group and its channels sit in ONE
   continuous box (.mfbBox, a sibling behind the strips inside .mxs, so it scrolls with them and is never cut between channels): tinted in the group
   colour, a thin group-coloured edge, and a bridge across its top with short tails at both ends and the group's icon + name inside the bridge line.
   The grouped channels sit lower inside the box (room for the bridge, nothing sticks out of the Mixer), the group channel is thinner and has a
   folder tab that is part of its own top (the tab and the channel's top line are one shape). Replaces the MXG coloured frame.
   Cost: no loop, timer, canvas or observer. The boxes are placed when the Mixer is rebuilt, after mxFit and after an MCW width drag frame
   (offsetLeft/offsetWidth reads at those moments only). Switch: UI.mfbOff=true brings back the MXG frame. */
{const st=document.createElement('style');st.id='mfbCss';st.textContent=
 '#mixWin .mxn .mfbi{display:inline-grid;place-items:center;width:13px;height:13px;flex:none;margin-right:3px;color:var(--c);vertical-align:-2px}'+
 '#mixWin .mxn .mfbi svg{width:13px!important;height:13px!important;display:block}#mixWin .mx.kgrp .mxn .mfbi{display:none}'+
 'body:not(.mfbOff) #mixWin .mxs .mx.mxg{box-shadow:none!important;margin-top:27px;z-index:1;padding-bottom:7px}'+
 /* no group tint inside a channel (Ilja 16 Dec 21:05): the channels look like loose ones, only the box around them is tinted */
 'body:not(.mfbOff) #mixWin .mxs .mx.mxg:not(.sel){background-image:linear-gradient(rgba(255,255,255,.04),rgba(255,255,255,.016))!important;background-color:var(--mfbS,rgb(23,25,29))!important}'+
 'body:not(.mfbOff) #mixWin .mxs .mx.mxg.mxgl{margin-left:7px}body:not(.mfbOff) #mixWin .mxs .mx.mxg.mxgr{margin-right:7px}'+
 '#mixWin .mxs .mx.mfbF .mxf{min-height:0!important;height:auto!important}#mixWin .mxs .mx.mfbF .mxf .fwrap{min-height:0!important;flex:none!important;height:var(--mfbFh)!important}'+
 '#mixWin .mx>.mcwG.mfbNoG{display:none!important}'+
 '#mixWin:not(.mxcmp) .mxs .mx.mfbN{width:80px!important;flex-basis:80px!important}'+
 /* the group channel: its top line is the group colour and the folder tab grows out of it (one shape, top-left corner square) */
 'body:not(.mfbOff) #mixWin .mxs .mx.mxg.kgrp{border-top-color:var(--gc)!important;border-top-left-radius:0!important;overflow:visible}'+
 '#mixWin .mx>.mfbt{position:absolute;left:-1px;top:-10px;width:44px;height:9px;background:var(--gc);border-radius:5px 0 0 0;pointer-events:none;z-index:3;'+
   'clip-path:polygon(0 0,calc(100% - 9px) 0,100% 100%,0 100%);display:flex;align-items:center;padding-left:5px;color:rgba(0,0,0,.72)}'+
 '#mixWin .mx>.mfbt svg{width:9px!important;height:9px!important;display:block}'+
 /* one box per run of a group's channels */
 '#mixWin .mxs>.mfbBox{position:absolute;z-index:0;pointer-events:none;border-radius:12px 12px 9px 9px;border:1px solid color-mix(in srgb,var(--gc) 42%,transparent);border-bottom-color:color-mix(in srgb,var(--gc) 22%,transparent);'+
   'background:linear-gradient(color-mix(in srgb,var(--gc) 17%,transparent),color-mix(in srgb,var(--gc) 6%,transparent) 140px,color-mix(in srgb,var(--gc) 3%,transparent))}'+
 '#mixWin .mxs>.mfbBox>b{position:absolute;left:7px;right:7px;top:8px;height:7px;border:2px solid var(--gc);border-bottom:0;border-radius:7px 7px 0 0}'+
 '#mixWin .mxs>.mfbBox.mfbC>b{border-left:0;border-top-left-radius:0;left:0}#mixWin .mxs>.mfbBox.mfbD>b{border-right:0;border-top-right-radius:0;right:0}'+
 '#mixWin .mxs>.mfbBox>b>span{position:absolute;left:10px;top:-8px;max-width:calc(100% - 16px);display:flex;align-items:center;gap:4px;padding:0 6px;height:14px;'+
   'font:700 10.5px/14px system-ui,-apple-system,sans-serif;color:var(--gc);white-space:nowrap;overflow:hidden;background:color-mix(in srgb,var(--gc) 17%,#111113);border-radius:7px}'+
 '#mixWin .mxs>.mfbBox>b>span>i{display:inline-grid;width:11px;height:11px;flex:none}#mixWin .mxs>.mfbBox>b>span svg{width:11px!important;height:11px!important;display:block}'+
 '#mixWin .mxs>.mfbBox>b>span>em{font-style:normal;overflow:hidden;text-overflow:ellipsis}';document.head.appendChild(st)}
function mfbIcon(t){if(t.icon)return ticHtml(t.icon);if(t.kind==='group')return TGI.m;return t.kind==='audio'?ICW:ICK}
/* where the boxes go: read only here (Mixer rebuilt, fitted, or an MCW drag frame) */
function mfbPlace(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;const ms=w.querySelector('.mxs');if(!ms)return;
  const B=[...ms.querySelectorAll(':scope>.mfbBox')];for(const b of B){const a=b._a,z=b._z;if(!a||!z||!a.isConnected||!z.isConnected){b.style.display='none';continue}
    const L=a.offsetLeft-5,R=z.offsetLeft+z.offsetWidth+5,T=a.offsetTop-26;b.style.display='';b.style.left=L+'px';b.style.width=(R-L)+'px';b.style.top=T+'px';b.style.height=(a.offsetHeight+31)+'px'}}
function mfbSync(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;const ms=w.querySelector('.mxs');if(!ms)return;const off=!!UI.mfbOff;document.body.classList.toggle('mfbOff',off);
  ms.querySelectorAll(':scope>.mfbBox').forEach(b=>b.remove());{const n=ms.querySelector(':scope>.mx[data-id]:not(.mxg):not(.sel):not(.kgrp)');const c=n&&getComputedStyle(n).backgroundColor;if(c&&c!=='rgba(0, 0, 0, 0)')ms.style.setProperty('--mfbS',c)}let run=null;const runs=[];
  for(const mx of ms.querySelectorAll(':scope>.mx[data-id]')){const t=trkById(mx.dataset.id);if(!t)continue;
    const nm=mx.querySelector('.mxn');if(nm&&!nm.querySelector(':scope>.mfbi')){const i=document.createElement('i');i.className='mfbi';i.setAttribute('aria-hidden','true');i.innerHTML=mfbIcon(t);const b=nm.querySelector(':scope>b');if(b)b.before(i);else nm.prepend(i)}
    mx.querySelector(':scope>.mfbt')?.remove();const G=t.kind==='group'?t:grpOf(t),on=!off&&mx.classList.contains('mxg')&&!mx.classList.contains('mxgh');
    mx.classList.toggle('mfbN',on&&t.kind==='group'&&!(typeof mcwW==='function'&&mcwW(t)));
    if(!on||!G){run=null;continue}
    if(t.kind==='group'){const b=document.createElement('i');b.className='mfbt';b.setAttribute('aria-hidden','true');b.innerHTML=mfbIcon(t);mx.prepend(b)}
    if(mx.classList.contains('mxgl')||!run||run.g!==G){run={g:G,a:mx,z:mx,cont:t.kind!=='group'&&runs.some(r=>r.g===G)};runs.push(run)}else run.z=mx}
  /* the box goes first in .mxs so it paints behind the channels; a group split by a loose channel continues in a second box (open on its left side) */
  for(let k=runs.length-1;k>=0;k--){const r=runs[k],b=document.createElement('div');b.className='mfbBox'+(r.cont?' mfbC':'')+(runs.slice(k+1).some(x=>x.g===r.g)?' mfbD':'');
    b.style.setProperty('--gc',r.g.color);b._a=r.a;b._z=r.z;
    b.innerHTML='<b>'+(r.cont?'':'<span title="Group: '+esc(r.g.name)+'"><i>'+mfbIcon(r.g)+'</i><em>'+esc(r.g.name)+'</em></span>')+'</b>';ms.prepend(b)}
  if(typeof mcwOn==='function'&&mcwOn())mfbGrips(ms);
  mfbPlace()}
{const _rmF=renderMixer;renderMixer=function(){const r=_rmF.apply(this,arguments);try{mfbSync()}catch(e){console.error('Fortuan mixer group tops',e)}return r}}
/* grouped channels sit 27 px lower and keep 7 px under M / S / record: their own faders get shorter by exactly the room that is missing
   (Ilja 16 Dec 21:10: buttons were cut off under the box on channels with a Balance screen). Measured once per fit; loose channels keep --fh (MXO writes --fh on .fwrap itself, so grouped ones use --mfbFh). */
function mfbFh(ms){const G=[...ms.querySelectorAll(':scope>.mx.mxg')];for(const m of G){m.style.removeProperty('--mfbFh');m.classList.remove('mfbF')}if(UI.mfbOff||!G.length)return;
  const fh=parseFloat(ms.style.getPropertyValue('--fh'))||128;let over=0;
  for(const m of G){if(m.classList.contains('mxgh'))continue;const r=m.getBoundingClientRect();if(!r.height)continue;let mb=0;
    for(const c of m.children){if(c.classList.contains('mfbt')||c.classList.contains('mcwG'))continue;const q=c.getBoundingClientRect();if(q.height&&q.bottom>mb)mb=q.bottom}
    over=Math.max(over,mb-(r.bottom-8))}
  if(over>0.5){const v=Math.max(56,Math.floor(fh-over));for(const m of G){m.style.setProperty('--mfbFh',v+'px');m.classList.add('mfbF')}}}
{const _mfF=mxFit;mxFit=function(){const r=_mfF.apply(this,arguments);try{const ms=document.querySelector('#mixWin .mxs');if(ms)mfbFh(ms);mfbPlace()}catch(e){}return r}}
if(typeof mcwRelayout==='function'){const _mr=mcwRelayout;mcwRelayout=function(){const r=_mr.apply(this,arguments);try{mfbPlace()}catch(e){}return r}}
/* task MFB5 (Ilja 16 Dec 21:21): channels inside a group cannot be resized one by one (no MCW grip on them); the grip on the group's outer right
   edge resizes all of the group's channels together, each keeping its share (scaled by the same factor), and the box follows. Double-click on it:
   every channel of the group back to its normal width. Saved as each track's t.mxw like MCW; one undo step per drag; one frame per pointer move. */
const MFBG={d:null,raf:0};
function mfbGrips(ms){for(const mx of ms.querySelectorAll(':scope>.mx[data-id]')){const g=mx.querySelector(':scope>.mcwG');if(!g)continue;
    const on=!UI.mfbOff&&mx.classList.contains('mxg'),t=on&&trkById(mx.dataset.id),G=t&&(t.kind==='group'?t:grpOf(t));
    const edge=!!G&&mx.classList.contains('mxgr');g.classList.toggle('mfbNoG',!!G&&!edge);
    if(edge){g.dataset.mfbg=G.id;g.title='Drag to make the whole group wider or thinner. Double-click: all its channels back to the normal width.'}
    else if(g.dataset.mfbg){delete g.dataset.mfbg;g.title='Drag to make this channel wider or thinner. Double-click: back to the normal width.'}}}
function mfbGroupStrips(ms,gid){const G=trkById(gid);if(!G)return[];return[...ms.querySelectorAll(':scope>.mx.mxg[data-id]')].filter(m=>{const t=trkById(m.dataset.id);return t&&(t===G||grpOf(t)===G)})}
function mfbGFrame(){MFBG.raf=0;const d=MFBG.d;if(!d)return;const f=Math.max(.2,(d.T0+(d.x-d.x0)/d.ks)/d.T0);if(Math.abs(f-d.f)<.002)return;d.f=f;
  for(const s of d.S){const w=Math.round(Math.max(MCW.min,Math.min(MCW.max,s.w0*f)));if(w!==s.cur){s.cur=w;s.mx.style.setProperty('width',w+'px','important');s.mx.style.setProperty('flex-basis',w+'px','important')}}
  try{mcwRelayout()}catch(e){}}
function mfbGEnd(){const d=MFBG.d;if(!d)return;MFBG.d=null;if(MFBG.raf){cancelAnimationFrame(MFBG.raf);MFBG.raf=0}d.g.classList.remove('on');document.body.classList.remove('mcwDrag');
  const ch=d.S.some(s=>s.cur!==s.w0);if(ch){try{if(d.snap){UNDO.push(d.snap);while(UNDO.length>xtV('edit.undoSteps',80))UNDO.shift();REDO=[]}}catch(x){}
    const def=mcwDef();for(const s of d.S){if(s.cur===s.w0&&!s.t.mxw)continue;if(s.t.kind!=='group'&&Math.abs(s.cur-def)<1)delete s.t.mxw;else s.t.mxw=s.cur}}
  try{mcwSheet()}catch(x){}for(const s of d.S){s.mx.style.removeProperty('width');s.mx.style.removeProperty('flex-basis');if(s.t&&s.t.mxw)s.mx.classList.remove('mfbN')}try{mxFit()}catch(x){}try{mxAutoW()}catch(x){}try{mcwRelayout()}catch(x){}
  if(ch)try{changed(false)}catch(x){}}
document.addEventListener('pointerdown',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .mx>.mcwG[data-mfbg]');if(!g||e.button!==0||!mcwOn())return;
  e.preventDefault();e.stopImmediatePropagation();const ms=g.closest('.mxs'),S=mfbGroupStrips(ms,g.dataset.mfbg);if(!S.length)return;
  const R=S[0].getBoundingClientRect(),ks=R.width/(S[0].offsetWidth||1)||1;let snap=null;try{snap=undoSnap()}catch(x){}
  const L=S.map(mx=>({mx,t:trkById(mx.dataset.id),w0:mx.offsetWidth,cur:mx.offsetWidth}));
  MFBG.d={g,S:L,T0:L.reduce((a,s)=>a+s.w0,0),x0:e.clientX,x:e.clientX,ks,f:1,pid:e.pointerId,snap};g.classList.add('on');document.body.classList.add('mcwDrag');try{g.setPointerCapture(e.pointerId)}catch(x){}},true);
document.addEventListener('pointermove',e=>{const d=MFBG.d;if(!d||e.pointerId!==d.pid)return;d.x=e.clientX;if(!MFBG.raf)MFBG.raf=requestAnimationFrame(mfbGFrame)},true);
document.addEventListener('pointerup',e=>{const d=MFBG.d;if(d&&e.pointerId===d.pid){if(MFBG.raf){cancelAnimationFrame(MFBG.raf);mfbGFrame()}mfbGEnd()}},true);
document.addEventListener('pointercancel',e=>{const d=MFBG.d;if(d&&e.pointerId===d.pid)mfbGEnd()},true);
document.addEventListener('dblclick',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .mx>.mcwG[data-mfbg]');if(!g)return;e.preventDefault();e.stopImmediatePropagation();
  const S=mfbGroupStrips(g.closest('.mxs'),g.dataset.mfbg).map(m=>trkById(m.dataset.id)).filter(t=>t&&t.mxw);if(!S.length)return;try{pushUndo()}catch(x){}
  for(const t of S)delete t.mxw;try{mcwSheet();mxFit();mxAutoW();mcwRelayout();changed(false)}catch(x){}},true);
/* ===== end of task MFB */
