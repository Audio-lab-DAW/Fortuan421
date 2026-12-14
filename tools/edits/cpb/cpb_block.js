/* ===== task CPB (Ilja, 14 Dec 2026): the performance box is always small: a sunk-in screen with the percentage, like the volume and pan screens
   of a track (Ilja, 04:41: "a virtual screen like the panels on the tracks ... an indented screen, part of the light engine"). It is one of the
   bar's screens (class lcd: the themes and the light engine's height map already know it) with the shared walls of the track screens. The
   number and the small light in its top left corner are green; when the computer is close to its limit or the sound dropped out, those two
   turn red, never the screen or its frame (Ilja, 04:40). The screen is also a soft lamp of the light engine (the bar's room lists '#cpu.cpb',
   colour --lspLamp), so it shines on the Mixer button next to it. Nothing of its own: no loop, timer, canvas, shadow or light layer. The
   little graph and the latency are no longer drawn or shown here (both are in the Performance window, which a click still opens). The engine
   relights the bar only when the colour changes, and red is held for 1.5 s so it cannot flicker. UI.cpbX=false brings the old box back (after a reload). ===== */
const CPB={on:null,red:false,t:-1e9};
function cpbInit(){if(CPB.on!==null)return CPB.on;let on=true;try{on=UI.cpbX!==false}catch(e){return true}const b=document.getElementById('cpu');if(!b)return true;CPB.on=on;window.CPB_ON=on;if(!on)return on;
 const st=document.createElement('style');st.id='cpbCss';st.textContent=
  '#cpu.cpb{--cpbT:62,207,142;--lspLamp:rgb(62,207,142)}#cpu.cpb.bad{--cpbT:255,84,84;--lspLamp:rgb(255,84,84)}'+
  'html body #tr #cpu.cpb.cpb{position:relative;width:auto!important;min-width:0!important;height:28px!important;min-height:28px!important;padding:0 8px 0 11px!important;gap:0!important;justify-content:center;border-radius:6px!important;cursor:pointer}'+
  'html body #tr #cpu.cpb.cpb>canvas,html body #tr #cpu.cpb.cpb>#latV,html body #tr #cpu.cpb.cpb>#engDot{display:none!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV#cpuV{display:inline-block!important;width:4ch;text-align:center;margin:0!important;padding:0!important;font:var(--fw6) var(--fs2,12px)/14px var(--fft,var(--ffu));font-variant-numeric:tabular-nums;letter-spacing:0;color:color-mix(in srgb,rgb(var(--cpbT)) 78%,currentColor)!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV .lku{margin-left:1px;opacity:.75;color:inherit!important}'+
  /* the small light in the top left corner: one painted dot with its own soft halo */
  'html body #tr #cpu.cpb.cpb::before{content:"";position:absolute;left:1px;top:1px;width:11px;height:11px;border-radius:50%;pointer-events:none;background:radial-gradient(circle,color-mix(in srgb,rgb(var(--cpbT)) 55%,#fff) 0 1.5px,rgb(var(--cpbT)) 2.3px,rgba(var(--cpbT),.38) 3.2px,rgba(var(--cpbT),0) 5.5px)}'+
  /* the box is the last thing in the bar: its light would reach past the bar's end and make the bar scroll (and trFit fold everything). The bar's light layer is cut at the bar */
  '#tr>.lspL{width:100%;height:100%;overflow:clip;border-radius:inherit}';
 document.head.appendChild(st);b.dataset.lspPow='.5';b.classList.add('cpb','lcd');return on}
/* called from cpuFrame at most 10 times a second: the class is written only when the colour changes */
function cpbSet(bad,now){const b=document.getElementById('cpu');if(!b)return;if(!cpbInit()){b.classList.toggle('bad',bad);return}
 if(bad)CPB.t=now;const red=now-CPB.t<1500;if(red===CPB.red)return;CPB.red=red;b.classList.toggle('bad',red)}
setTimeout(cpbInit,0);
/* ===== end task CPB ===== */
