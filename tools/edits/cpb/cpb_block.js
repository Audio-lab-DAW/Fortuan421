/* ===== task CPB (Ilja, 14 Dec 2026): the performance box is always small: a sunk-in screen with the percentage, like the volume and pan screens
   of a track (Ilja, 04:41: "a virtual screen like the panels on the tracks ... an indented screen, part of the light engine"). It is one of the
   bar's screens (class lcd: the themes and the light engine's height map already know it) with the shared walls of the track screens. The
   number is in the screen's own ink with a thin load line under it; when the computer is close to its limit or the sound dropped out, the number
   and the line turn red, never the screen or its frame (Ilja, 04:40). The screen is also a soft lamp of the light engine (the bar's room lists '#cpu.cpb',
   colour --lspLamp), so it shines on the Mixer button next to it. Nothing of its own: no loop, timer, canvas, shadow or light layer. The
   little graph and the latency are no longer drawn or shown here (both are in the Performance window, which a click still opens). The engine
   relights the bar only when the colour changes, and red is held for 1.5 s so it cannot flicker. UI.cpbX=false brings the old box back (after a reload). ===== */
const CPB={on:null,red:false,t:-1e9,v:3,l:-1};
function cpbInit(){if(CPB.on!==null)return CPB.on;let on=true;try{on=UI.cpbX!==false}catch(e){return true}const b=document.getElementById('cpu');if(!b)return true;CPB.on=on;window.CPB_ON=on;if(!on)return on;
 const st=document.createElement('style');st.id='cpbCss';st.textContent=
  '#cpu.cpb{--cpbT:62,207,142;--lspLamp:rgb(62,207,142)}#cpu.cpb.bad{--cpbT:255,84,84;--lspLamp:rgb(255,84,84)}'+
  /* CPB 3 (Ilja, 14 Dec 04:52: not all green, another font, the number exactly in the middle): a fixed box with the number centred in it, in the bar's own
     interface font and screen ink. Four looks (data-v, UI.cpbStyle): 1 corner light, 2 coloured number, 3 load line under the number (default), 4 CPU label */
  'html body #tr #cpu.cpb.cpb{position:relative;display:flex!important;align-items:center!important;justify-content:center!important;width:50px!important;min-width:0!important;height:28px!important;min-height:28px!important;padding:0!important;gap:0!important;border-radius:6px!important;cursor:pointer}'+
  'html body #tr #cpu.cpb.cpb>canvas,html body #tr #cpu.cpb.cpb>#latV,html body #tr #cpu.cpb.cpb>#engDot{display:none!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV#cpuV{display:block!important;width:auto!important;text-align:center;margin:0!important;padding:0!important;font:var(--fw6) var(--fs2,12px)/14px var(--ffu)!important;font-variant-numeric:tabular-nums!important;letter-spacing:0;color:inherit!important}'+
  'html body #tr #cpu.cpb.cpb>#cpuV .lku{font-size:9.5px;margin-left:1px;opacity:.7;color:inherit!important}'+
  'html body #tr #cpu.cpb.cpb.bad>#cpuV#cpuV,html body #tr #cpu.cpb.cpb[data-v="2"]>#cpuV#cpuV{color:color-mix(in srgb,rgb(var(--cpbT)) 86%,currentColor)!important}'+
  /* 1: the small light in the top left corner, one painted dot with its own soft halo */
  'html body #tr #cpu.cpb.cpb[data-v="1"]::before{content:"";position:absolute;left:0;top:0;width:11px;height:11px;border-radius:50%;pointer-events:none;background:radial-gradient(circle,color-mix(in srgb,rgb(var(--cpbT)) 55%,#fff) 0 1.5px,rgb(var(--cpbT)) 2.3px,rgba(var(--cpbT),.38) 3.2px,rgba(var(--cpbT),0) 5.5px)}'+
  /* 3: a thin line under the number shows the load; a box-sized gradient whose stop moves (no size or position changes) */
  'html body #tr #cpu.cpb.cpb[data-v="3"]>#cpuV#cpuV{align-self:stretch;display:flex!important;align-items:center;justify-content:center;width:100%!important;padding-bottom:3px!important;box-sizing:border-box;'+
   'background:linear-gradient(90deg,rgb(var(--cpbT)) 0 var(--cpbL,0%),rgba(128,136,150,.28) var(--cpbL,0%) 100%) 8px calc(100% - 5px)/calc(100% - 16px) 2px no-repeat}'+
  /* 4: a small CPU label in front of the number */
  'html body #tr #cpu.cpb.cpb[data-v="4"]{width:66px!important;gap:6px!important}'+
  'html body #tr #cpu.cpb.cpb[data-v="4"]::before{content:"CPU";font:var(--fw6) 8.5px/1 var(--ffu);letter-spacing:.16em;color:var(--tm-mut,#9F9FAB);opacity:.9}'+
  /* the box is the last thing in the bar: its light would reach past the bar's end and make the bar scroll (and trFit fold everything). The bar's light layer is cut at the bar */
  '#tr>.lspL{width:100%;height:100%;overflow:clip;border-radius:inherit}';
 document.head.appendChild(st);b.dataset.lspPow='.5';let v=3;try{v=+UI.cpbStyle||3}catch(e){}CPB.v=v;b.dataset.v=String(v);b.classList.add('cpb','lcd');return on}
/* called from cpuFrame at most 10 times a second: the class is written only when the colour changes */
function cpbSet(bad,now,load){const b=document.getElementById('cpu');if(!b)return;if(!cpbInit()){b.classList.toggle('bad',bad);return}
 if(CPB.v===3){const l=Math.round((load||0)*100);if(l!==CPB.l){CPB.l=l;b.style.setProperty('--cpbL',l+'%')}}/* written when the shown number changes; a style write on the box starts no light pass */
 if(bad)CPB.t=now;const red=now-CPB.t<1500;if(red===CPB.red)return;CPB.red=red;b.classList.toggle('bad',red)}
setTimeout(cpbInit,0);
/* ===== end task CPB ===== */
