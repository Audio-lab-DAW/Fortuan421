/* ===== task MBH (Ilja, 14 Dec 2026, 07:06): hover the Mixer button and the level screen slides up out of the screen while the icon and
   MIXER slide in from below, with a snappy bounce (the preset wheel's snap, cubic-bezier(.2,.8,.3,1), given a small overshoot); leave and it
   bounces back to the levels. Hover only shows the word: it lights up white only when pressed (the Mixer is open, class on, task MBS).
   Cost: one CSS transform transition per hover on three small elements, run by the compositor; no loop, no timer, no style writes from script,
   no held layer (the layer exists only while it moves), no class change (the light engine sees nothing). The screen's lit walls stay as they
   are (they follow the level, not the hover). Instant (no slide) in Lightest, Live mode and reduced motion. UI.mbhX=false = no hover (reload). ===== */
function mbhInit(){if(!MBS.on||document.getElementById('mbhCss'))return;try{if(UI.mbhX===false)return}catch(e){return}const b=document.getElementById('mBtn');if(!b)return;
 const H='html body #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs.mbh',D=26,E='transform .22s cubic-bezier(.2,1.5,.32,1)',st=document.createElement('style');st.id='mbhCss';st.textContent=
  /* the word is always there, below the screen (the button clips it); the bars sit on top of it, centred */
  H+'>.mbi{display:block!important;width:14px!important;height:14px!important;margin:0!important;opacity:1!important;filter:none!important;color:rgba(206,212,226,.78)!important}'+
  H+'>.mbl{display:block!important;font:var(--fw6) 8.5px/1 var(--ffu)!important;letter-spacing:.16em!important;margin-right:-.16em;text-transform:uppercase;color:rgba(206,212,226,.78)!important}'+
  H+'>.mbi,'+H+'>.mbl{transform:translateY('+D+'px);transition:'+E+'}'+
  H+'>#mtr#mtr{position:absolute!important;inset:0!important;margin:auto!important;transform:none;transition:'+E+'}'+
  /* hover: the bars go up and out, the word comes up into the middle */
  H+':hover>#mtr#mtr,'+H+'.on>#mtr#mtr{transform:translateY(-'+D+'px)}'+
  /* open: the bars stay in place above the screen (not display:none), so the canvas keeps its picture and closing shows the levels at once */
  H+'.on>#mtr#mtr{display:block!important}'+H+':hover>.mbi,'+H+':hover>.mbl,'+H+'.on>.mbi,'+H+'.on>.mbl{transform:none}'+
  /* pressed (Mixer open): lit white, as before */
  H+'.on>.mbi,'+H+'.on>.mbl{color:#f4f7ff!important}'+
  /* the small forms: the same sizes as the open screen there; the tightest step shows the icon only */
  'html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs.mbh>.mbi{width:12px!important;height:12px!important}html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs.mbh>.mbl{font-size:8px!important;letter-spacing:.1em!important;margin-right:-.1em}'+
  'html body #tr#tr#tr.trs4 .mgrp.mbsG #mBtn#mBtn.mbs.mbh>.mbl{display:none!important}'+
  /* no slide where motion is cut: it just switches */
  'html body.fxmin #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs.mbh>*,html body.lvmL #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs.mbh>*{transition:none!important}'+
  '@media (prefers-reduced-motion:reduce){'+H+'>*{transition:none!important}}';
 document.head.appendChild(st);b.classList.add('mbh')}
setTimeout(mbhInit,0);
/* ===== end task MBH ===== */
