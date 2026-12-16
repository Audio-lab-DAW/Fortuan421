/* ===== task MBR (Ilja, 16 Dec 2026 20:23): Master picture shows only when it can be big; sunk frames without grain; pan lines that always show =====
   - The Master picture (stereoscope / scrolling wave) needs MBR_MIN css px. If the Master is too short for that (or its rows would run past
     the bottom edge) the picture leaves completely (class mbrNo on .mxvw; the LUFS / Peak read-out stays) and comes back when there is room.
     Measured once per Mixer fit (mxsFit), no loop.
   - The picture of every channel and of the Master, and every pan screen, are sunk-in screens in the light engine's height map
     (LSP_HOOKS.relief): no grain inside, a sunk frame around, re-lit when the picture changes size (LSP_HOOKS.refresh, only on a change).
   - Pan screen lines: 1 / 2 css px wide boxes with a background instead of a fractional border (a 0.5 px border could vanish on the app);
   - The cable-area tab at the window's bottom edge hangs 12 px below it (was 7), clear of the legend row and the corner grip.
   - Resize: the picture no longer has a fixed 40 px when hidden (it takes the spare height, so no dead gap above the A/B block), and a ResizeObserver on the Master fits again after a size change.
   - Pin button of the Master: raised 22 px button, tilted pin = scrolls, upright filled + blue = kept in view.
   - Master bottom: the A/B block ends 5 px above the frame, the same gap as left and right.
   UI.mbrX=false = old. ===== */
if(UI.mbrX!==false){
 const MBR_MIN=100;
 const st=document.createElement('style');st.id='mbrCss';
 st.textContent='#mixWin#mixWin .mx.master .mxvw.mbrNo{flex:1 1 40px!important;min-height:40px!important}'+
  '#mixWin#mixWin .mx.master .mxvw.mbrNo canvas.mxv{display:none!important}'+
  '#mixWin#mixWin .mx.master{padding-bottom:5px!important}#mixWin#mixWin .mx.master>.mxb{margin-bottom:0!important}'+
  'html body #mixWin#mixWin>.abxtab{bottom:-12px!important}'+
  /* the Master's pin: a raised button like Mute / Solo (22 px), tilted pin when the Master scrolls with the channels, upright, filled and lit blue when it is kept in view */
  '#mixWin#mixWin .mx.master .mxpin{width:22px!important;height:22px!important;border-radius:6px!important;border:1px solid rgba(255,255,255,.14)!important;background:linear-gradient(rgba(255,255,255,.11),rgba(255,255,255,.04))!important;color:#a7adbb!important;box-shadow:inset 0 1px 0 rgba(255,255,255,.1),0 1px 2px rgba(0,0,0,.45)!important}'+
  '#mixWin#mixWin .mx.master .mxpin svg{width:13px;height:13px;transform:rotate(40deg);transition:transform .16s cubic-bezier(.2,.8,.3,1)}'+
  '#mixWin#mixWin .mx.master .mxpin:hover{color:#fff!important;background:linear-gradient(rgba(255,255,255,.17),rgba(255,255,255,.07))!important}'+
  '#mixWin#mixWin .mx.master .mxpin.on{background:var(--blf)!important;color:#fff!important;border-color:rgba(255,255,255,.22)!important}'+
  '#mixWin#mixWin .mx.master .mxpin.on svg{transform:none}#mixWin#mixWin .mx.master .mxpin.on svg path:first-child{fill:currentColor}'+
  '#mixWin#mixWin .mxp[data-k="hp"]>.pnsC{border-left:0!important;width:1px!important;margin-left:-.5px;background:rgba(205,214,235,.42);z-index:4}'+
  '#mixWin#mixWin .mxp[data-k="hp"]>.pnsP{border-left:0!important;width:2px!important;margin-left:-1px;background:#eef1f7;z-index:5}';
 document.head.appendChild(st);
 {const _f=mxsFit;mxsFit=function(){let ch=0,vw=null,M=null;
   try{const w=document.getElementById('mixWin');M=w&&!w.hidden&&w.querySelector('.mxs>.mx.master');vw=M&&M.querySelector('.mxvw');
    if(vw&&!w.classList.contains('mxnov')){const was=vw.classList.contains('mbrNo');vw.classList.remove('mbrNo');
     const mr=M.getBoundingClientRect(),s=M.offsetHeight?mr.height/M.offsetHeight:1,mb=M.querySelector(':scope>.mxb'),
      h=vw.getBoundingClientRect().height/s,over=mb?(mb.getBoundingClientRect().bottom-(mr.bottom-6*s))/s:0;
     const hide=h-Math.max(0,over)<MBR_MIN;if(hide)vw.classList.add('mbrNo');if(hide!==was)ch=1}}catch(e){}
   const r=_f.apply(this,arguments);
   /* a size change of the Master (window drag) fits again, so the picture never stays hidden (and no gap stays) after a resize */
   try{if(M&&!M._mbrRO&&window.ResizeObserver){M._mbrRO=1;M._mbrH=M.offsetHeight;new ResizeObserver(()=>{const h=M.offsetHeight;if(Math.abs(h-M._mbrH)<2)return;M._mbrH=h;if(!M._mbrQ){M._mbrQ=1;requestAnimationFrame(()=>{M._mbrQ=0;try{mxFit()}catch(e){}})}}).observe(M)}}catch(e){}
   try{if(vw){const k=vw.offsetHeight+'|'+vw.classList.contains('mbrNo');if(M._mbrK!==k){M._mbrK=k;ch=1}
     if(ch&&window.LSP_HOOKS&&LSP_HOOKS.refresh)LSP_HOOKS.refresh()}}catch(e){}
   return r}}
 {let reg=0;const _o=openMixer;openMixer=function(){const r=_o.apply(this,arguments);
   try{if(!reg&&window.LSP_HOOKS&&LSP_HOOKS.relief){reg=1;LSP_HOOKS.relief('#mixWin .mxp[data-k="hp"]',-2);LSP_HOOKS.relief('#mixWin .mx:not(.master)>canvas.mxv,#mixWin .mx.master .mxvw:not(.mbrNo)',-2)}}catch(e){}
   return r}}
}
/* ===== end of task MBR ===== */
