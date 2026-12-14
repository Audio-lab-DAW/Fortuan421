/* ===== task MBS (Ilja, 14 Dec 2026, 05:02 to 05:21): the Mixer button is a sunk-in live screen, like the CPU screen next to it.
   Mixer closed: the master level as two stereo bars, in the colours of the level meters; when the fader design chosen for the Mixer has a segmented
   ladder, the bars are segmented too. Mixer open: the icon on the left, then MIXER, lit white.
   Its light is baked: the light engine lays the lamp's light out once (the bar's room lists '#mBtn.mbs'), and the level only turns two numbers
   on the bar's light layer, how bright (--lv-mixA) and which colour (--lv-mixC: the meter's own colour at that level, so it turns orange near the
   top). 13 steps, written only when the step changes; no light pass, no loop, no timer, no new canvas (the bars are drawn into the master meter
   canvas that was already inside the button, by the meter's own drawing). Off in Lightest (no lights there). UI.mbsX=false = the old button (reload). ===== */
const MBS={on:null,k:'',tab:null,tk:'',seg:false,lay:null};
function mbsInit(){if(MBS.on!==null)return MBS.on;let on=true;try{on=UI.mbsX!==false}catch(e){return false}const b=document.getElementById('mBtn'),g=b&&b.closest('.mgrp');if(!b||!g)return false;MBS.on=on;window.MBS_ON=on;if(!on)return on;
 const W=k=>'color-mix(in srgb,var(--mbsC,rgb(62,207,142)) calc(var(--mbsA,.3)*'+Math.round(k*100)+'%),transparent)';
 const S='html body #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs',st=document.createElement('style');st.id='mbsCss';st.textContent=
  '#mBtn.mbs{--lspLamp:rgb(62,207,142)}#mBtn.mbs.on{--lspLamp:rgb(240,244,255)}'+
  'html body #tr#tr#tr .mgrp.mbsG{border-color:transparent!important;background:none!important;box-shadow:none!important;padding:0!important;overflow:visible!important}'+
  S+'{position:relative!important;display:flex!important;align-items:center!important;justify-content:center!important;gap:7px!important;width:92px!important;min-width:0!important;height:28px!important;min-height:28px!important;padding:0!important;border-radius:6px!important;overflow:hidden;line-height:1;background:linear-gradient(#0c0d12,#08090c)!important}'+
  S+'::before{display:none!important}'+
  /* the walls are the shared ones of the track screens (the light engine's rule); the old tick scale that used ::after is gone */
  S+'::after{display:block!important;left:0!important;top:0!important;right:0!important;bottom:0!important;width:auto!important;height:auto!important;opacity:1!important;'+
   /* the screen's own light on its inner walls (Ilja 05:36: baked, the sides of the indented screen light up, not a glow): strongest on the bottom wall, then the sides, a little on the top */
   'background:linear-gradient(to top,'+W(.75)+' 0,transparent 4px),linear-gradient(to right,'+W(.5)+' 0,transparent 3px,transparent calc(100% - 3px),'+W(.5)+' 100%),linear-gradient(to bottom,'+W(.3)+' 0,transparent 3px)!important}'+
  /* the CPU screen next to it: the same walls, lit by its number's colour (green, red at the limit) */
  'html body #tr #cpu.cpb.cpb::after{background:linear-gradient(to top,rgba(var(--cpbT),.2) 0,transparent 4px),linear-gradient(to right,rgba(var(--cpbT),.13) 0,transparent 3px,transparent calc(100% - 3px),rgba(var(--cpbT),.13) 100%),linear-gradient(to bottom,rgba(var(--cpbT),.07) 0,transparent 3px)}'+
  /* the clip flash: short (150 ms), a thin rim, little glow */
  '#mBtn.mbs.clfA>#clfHalo,#mBtn.mbs.clfB>#clfHalo{animation:mbsClf .15s ease-out!important;border-width:1px!important;border-color:rgba(255,70,80,.75)!important;border-radius:6px!important;background:radial-gradient(closest-side,rgba(255,40,50,0) 62%,rgba(255,40,50,.16) 100%)!important}@keyframes mbsClf{0%{opacity:1}100%{opacity:0}}'+
  S+'>.mbi,'+S+'>.mbl,'+S+'>#mBtnV{display:none!important}'+
  S+'>#mtr#mtr{display:block!important;position:static!important;width:70px!important;height:13px!important;margin:0!important;border:0!important;border-radius:0!important;background:none!important;pointer-events:none}'+
  /* open: the icon, then MIXER, white */
  S+'.on{background:radial-gradient(90% 130% at 50% 50%,rgba(240,244,255,.16),rgba(240,244,255,.03) 78%),linear-gradient(rgb(14,15,20),rgb(9,10,13))!important;border-color:rgba(240,244,255,.38)!important;color:#f4f7ff!important}'+
  S+'.on>#mtr#mtr{display:none!important}'+
  S+'.on>.mbi{display:block!important;width:14px!important;height:14px!important;margin:0!important;opacity:1!important;color:#f4f7ff!important;filter:none!important}'+
  S+'.on>.mbl{display:block!important;font:var(--fw6) 8.5px/1 var(--ffu)!important;letter-spacing:.16em!important;margin-right:-.16em;text-transform:uppercase;color:#f4f7ff!important}'+
  'html body #tr#tr#tr .mgrp.mbsG.mxon{border-color:transparent!important;box-shadow:none!important}'+
  /* small screens (the module folded by trFit, or the tight step): a short screen, bars only / icon only */
  'html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs{width:68px!important;gap:5px!important}html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs>#mtr#mtr{width:50px!important}'+
  'html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs.on>.mbi{width:12px!important;height:12px!important}html body #tr#tr#tr .tmc.mgrp.mbsG #mBtn#mBtn.mbs.on>.mbl{font-size:8px!important;letter-spacing:.1em!important;margin-right:-.1em}'+
  'html body #tr#tr#tr.trs4 .mgrp.mbsG #mBtn#mBtn.mbs{width:40px!important}html body #tr#tr#tr.trs4 .mgrp.mbsG #mBtn#mBtn.mbs>#mtr#mtr{width:26px!important}html body #tr#tr#tr.trs4 .mgrp.mbsG #mBtn#mBtn.mbs.on>.mbl{display:none!important}';
 document.head.appendChild(st);g.classList.add('mbsG');b.dataset.lspLive='mix';b.dataset.lspPow='.5';b.classList.add('mbs','lcd');try{trFitSoon()}catch(e){}try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}return on}
/* the light table: per step, how bright and which colour (the level meters' own colours) */
function mbsTab(){const k=String(mtrO().col);if(MBS.tab&&MBS.tk===k)return MBS.tab;MBS.tk=k;const L=lvStops(),T=[];
 for(let i=0;i<=12;i++){const d=Math.min(-3,-48+i*4);/* red is kept for the clip flash */let c=L[0][1];for(const s of L)if(s[0]<=d)c=s[1];T.push([(.1+.9*Math.pow(i/12,1.4)).toFixed(2),c])}return MBS.tab=T}
/* called by the master meter with the two levels in dB, once per meter frame: one string compare, a style write only when the step or the state changes */
function mbsLv(dl,dr){if(!MBS.on)return;const b=document.getElementById('mBtn');if(!b)return;const c=b.classList;let k,a,col;
 if(c.contains('clfA')||c.contains('clfB')){k='clip';a='.45';col='rgb(255,40,50)'}else if(c.contains('on')){k='open';a='.75';col='rgb(240,244,255)'}
 else{const i=Math.max(0,Math.min(12,Math.round((Math.max(dl,dr)+48)/4))),t=mbsTab()[i];k=i+MBS.tk;a=t[0];col=t[1]}
 let lay=MBS.lay;if(!lay||!lay.isConnected){lay=MBS.lay=document.querySelector('#tr>.lspL');MBS.k=''}if(!lay||k===MBS.k)return;MBS.k=k;lay.style.setProperty('--lv-mixA',a);lay.style.setProperty('--lv-mixC',col);b.style.setProperty('--mbsA',a);b.style.setProperty('--mbsC',col)}
/* the bars, drawn by meters() into the canvas that is already in the button: a faint track, the level (peak and RMS core, the meter's own bar), the held peak; segment gaps when the fader design has them */
function mbsDraw(g,w,h,sx,bar,bh){let seg=false;try{const n=mxsO().fd|0;seg=/repeating-linear-gradient\(to top/.test(HFD[n-1]||'')}catch(e){}MBS.seg=seg;window.MBS_K=seg?'s':'b';
 const y2=h-1-bh;g.fillStyle='rgba(128,136,150,.22)';g.fillRect(0,1,w,bh);g.fillRect(0,y2,w,bh);bar(MT2.l,1,anL);bar(MT2.r,y2,anR);
 g.fillStyle='rgba(255,255,255,.85)';if(MT2.hl>-59)g.fillRect(Math.max(0,sx(MT2.hl)-1),1,1.5,bh);if(MT2.hr>-59)g.fillRect(Math.max(0,sx(MT2.hr)-1),y2,1.5,bh);
 if(seg)for(let x=4;x<w;x+=6)g.clearRect(x,0,2,h)}
setTimeout(mbsInit,0);
/* ===== end task MBS ===== */
