/* ===== task CPB (Ilja, 14 Dec 2026): the performance box is always small: a lit glass key with the percentage, green, red when the computer is
   close to its limit or the sound dropped out. It is a lamp of the light engine (the transport bar's room lists '#cpu.cpb'; its colour is
   --lspLamp), so it shines on the Mixer button next to it and on the bar, like every other lit button. Nothing of its own: no loop, timer,
   canvas, shadow or light layer. The little graph and the latency are no longer drawn or shown here (both are in the Performance window, which
   a click still opens). The engine relights the bar only when the box changes colour, and the colour is held for 1.5 s so it cannot flicker.
   UI.cpbX=false brings the old box back (after a reload). ===== */
const CPB={on:null,red:false,t:-1e9};
function cpbInit(){if(CPB.on!==null)return CPB.on;let on=true;try{on=UI.cpbX!==false}catch(e){return true}const b=document.getElementById('cpu');if(!b)return true;CPB.on=on;window.CPB_ON=on;if(!on)return on;
 const st=document.createElement('style');st.id='cpbCss';st.textContent=
  '#cpu.cpb{--cpbC:62,207,142;--lspLamp:rgb(62,207,142)}#cpu.cpb.bad{--cpbC:255,84,84;--lspLamp:rgb(255,84,84)}'+
  'html body #tr #cpu.cpb.cpb{width:auto!important;min-width:0!important;height:28px!important;min-height:28px!important;padding:0 8px!important;gap:0!important;justify-content:center;border:1px solid rgba(var(--cpbC),.72)!important;border-radius:7px!important;'+
   'background:radial-gradient(120% 90% at 50% 115%,rgba(var(--cpbC),.3),rgba(var(--cpbC),0) 70%),linear-gradient(rgba(255,255,255,.13),rgba(255,255,255,0) 46%),linear-gradient(rgba(var(--cpbC),.36),rgba(var(--cpbC),.13))!important}'+
  'html body #tr #cpu.cpb.cpb:hover{background:radial-gradient(120% 90% at 50% 115%,rgba(var(--cpbC),.38),rgba(var(--cpbC),0) 70%),linear-gradient(rgba(var(--cpbC),.46),rgba(var(--cpbC),.2))!important}'+
  'html body #tr #cpu.cpb.cpb>canvas,html body #tr #cpu.cpb.cpb>#latV,html body #tr #cpu.cpb.cpb>#engDot{display:none!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV{display:inline-block!important;width:4ch;text-align:center;margin:0!important;padding:0!important;font:var(--fw6) var(--fs2,12px)/14px var(--fft,var(--ffu));font-variant-numeric:tabular-nums;letter-spacing:0;color:color-mix(in srgb,rgb(var(--cpbC)) 30%,#fff)!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV .lku{margin-left:1px;opacity:.75;color:inherit!important}'+
  /* the box is the last thing in the bar: its light would reach past the bar's end and make the bar scroll (and trFit fold everything). The bar's light layer is cut at the bar */
  '#tr>.lspL{width:100%;height:100%;overflow:clip;border-radius:inherit}';
 document.head.appendChild(st);b.dataset.lspPow='.75';b.classList.add('cpb');return on}
/* called from cpuFrame at most 10 times a second: the class is written only when the colour changes */
function cpbSet(bad,now){const b=document.getElementById('cpu');if(!b)return;if(!cpbInit()){b.classList.toggle('bad',bad);return}
 if(bad)CPB.t=now;const red=now-CPB.t<1500;if(red===CPB.red)return;CPB.red=red;b.dataset.lspPow=red?'1':'.75';b.classList.toggle('bad',red)}
setTimeout(cpbInit,0);
/* ===== end task CPB ===== */
