/* ===== task LSP (Ilja, 6 Dec 2026): the chosen glass buttons of a device (lfDevGlow above, wrapped here, not rewritten) shine like real light.
   1) The glow is fainter and about 1 px wider.
   2) Five moving patterns instead of one (drift, swirl, sweep, tide, figure of eight) over three layouts of the coloured light, picked from the
      kind of group and the button's place in it; the device's place in the strip sets the phase, speed and direction. Fixed, so a button looks
      the same every time. Transform only, so the compositor moves it: no repaint, no script.
   3) Light spill: a second, wide and very faint shadow in the accent colour lies over what is next to the button (its neighbours, the panel,
      labels and knobs within about 26 px), strongest sideways along its row. Lit buttons tint each other the same way. Painted once with the
      button, nothing per frame; still under reduced motion; on a pale theme it reads as a faint wash of the accent. */
(function lspGlow(){const st=document.createElement('style'),G='var(--lfGlow,var(--tm-accent,#4c8dff))',N=':not(#_a)',
 grp=['.seg','.abt','.etm','.ndtb','.eqty'],on=g=>['.dev '+g+'>button.on'+N,'.dev '+g+'>button[aria-pressed="true"]'+N],
 S=grp.flatMap(on).join(','),A=grp.flatMap(g=>on(g).map(x=>x+'::after')).join(','),mix=p=>'color-mix(in srgb,'+G+' '+p+'%,transparent)',
 pat=['lfGlassSmoke','lspSwirl','lspSweep','lspTide','lspEight'],dur=[19,31,23,27,35],
 lay=['',
  'radial-gradient(34% 20% at 26% 50%,rgba(255,255,255,.22),transparent 70%),radial-gradient(22% 26% at 58% 36%,rgba(90,225,255,.26),transparent 70%),'+
  'radial-gradient(26% 22% at 72% 62%,rgba(175,130,255,.25),transparent 70%),radial-gradient(22% 18% at 42% 68%,rgba(255,220,110,.22),transparent 70%),'+
  'radial-gradient(40% 30% at 50% 90%,rgba(0,0,0,.16),transparent 70%)',
  'radial-gradient(20% 30% at 40% 44%,rgba(255,255,255,.2),transparent 70%),radial-gradient(30% 18% at 64% 40%,rgba(255,110,200,.25),transparent 70%),'+
  'radial-gradient(24% 24% at 30% 62%,rgba(110,255,215,.24),transparent 70%),radial-gradient(28% 20% at 62% 66%,rgba(110,170,255,.26),transparent 70%),'+
  'radial-gradient(40% 30% at 50% 10%,rgba(0,0,0,.14),transparent 70%)'];
 let c=S+'{box-shadow:0 0 8px 0 '+mix(36)+',0 0 2px 0 '+mix(46)+',0 0 26px 5px '+mix(10)+',-12px 0 16px -3px '+mix(19)+',12px 0 16px -3px '+mix(19)+','+
  'inset 0 1px 0 rgba(255,255,255,.6),inset 0 9px 9px -7px rgba(255,255,255,.38),inset 0 -8px 9px -6px rgba(0,0,0,.32)!important}'+
  A+'{animation-delay:calc(var(--lspP,0s) + var(--lspK,0s));animation-direction:var(--lspR,alternate)}'+
  '@keyframes lspSwirl{0%{transform:translate(-3%,2%) rotate(0deg) scale(1.02)}50%{transform:translate(3%,-2%) rotate(180deg) scale(.95)}100%{transform:translate(-2%,-3%) rotate(360deg) scale(1.04)}}'+
  '@keyframes lspSweep{0%{transform:translate(-13%,1%) rotate(-8deg)}40%{transform:translate(2%,-3%) rotate(6deg) scale(1.06)}100%{transform:translate(13%,2%) rotate(18deg)}}'+
  '@keyframes lspTide{0%{transform:translate(2%,-9%) scale(1.1) rotate(4deg)}45%{transform:translate(-4%,3%) scale(.94) rotate(-10deg)}100%{transform:translate(3%,9%) scale(1.08) rotate(-22deg)}}'+
  '@keyframes lspEight{0%{transform:translate(-9%,0) rotate(0deg)}25%{transform:translate(0,-6%) rotate(25deg)}50%{transform:translate(9%,0) rotate(50deg) scale(1.05)}75%{transform:translate(0,6%) rotate(75deg)}100%{transform:translate(-9%,0) rotate(100deg)}}';
 /* which pattern and layout: the group's kind plus the button's place in it */
 grp.forEach((g,gi)=>{for(let k=0;k<5;k++){const n=(gi*2+k)%5,l=(gi+k)%3,sel=on(g).map(x=>x+':nth-child(5n+'+(k+1)+')');
  c+=sel.map(x=>x+'::after').join(',')+'{animation-name:'+pat[n]+';animation-duration:'+dur[n]+'s'+(lay[l]?';background:'+lay[l]:'')+'}'+
   sel.join(',')+'{--lspK:-'+((gi*7+k*11)%29)+'s}'}});
 /* phase and direction: the device's place in the strip */
 for(let k=0;k<4;k++)c+=grp.map(g=>'.dev:nth-child(4n+'+(k+1)+') '+g+'>button').join(',')+'{--lspP:-'+[0,13,5,21][k]+'s'+(k%2?';--lspR:alternate-reverse':'')+'}';
 c+='@media (prefers-reduced-motion:reduce){'+A+'{animation:none}}';
 st.textContent=c;document.head.appendChild(st)})();
