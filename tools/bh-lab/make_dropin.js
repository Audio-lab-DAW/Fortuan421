// task BH3 run 3: writes bh-display.js (the drop-in drawing function for lane BH4) from the marked parts of display.html.
// usage: node make_dropin.js   (run it again after every change to look A in display.html; never edit bh-display.js by hand)
const fs=require('fs'),path=require('path'),src=fs.readFileSync(path.join(__dirname,'display.html'),'utf8');
const parts=[];src.replace(/\/\*<dropin>\*\/\n([\s\S]*?)\/\*<\/dropin>\*\/\n/g,(m,a)=>{parts.push(a);return m});
if(parts.length!==4)throw new Error('expected 4 marked parts, found '+parts.length);
const head=`/* ===== task BH3: the Black Hole display (look A, the lensed disk seen almost edge-on). docs/black-hole-display.md =====
   One name is added to the page: bhDisplay. Everything else lives inside it.
     k = bhDisplay(canvas, report, set, nowMs)
   canvas  a canvas of its own for this display (visible, or an OffscreenCanvas that the caller copies when k is not 0). Its
           pixels must stay as this function left them: it only repaints the part that changed.
   report  the engine's 56 numbers (array or Float32Array; null = the resting picture): 0..23 band levels dB (lows first),
           24..47 band radii r' 0..1 (1 = in orbit), 48 attack flash 0..1, 49 spin phase 0..1, 50 orbit phase 0..1,
           51 orbit level dB, 52 Hawking level dB, 53 freeze 0..1, 54 redshift now in semitones, 55 triggers counted.
   set     w, h (size in points), dpr (device pixels per point); mass, hor, hlabel, shift, bend, blue, sdir, dopp, orbits, pgap,
           pfade, pol (the device's own values); lod 0 full, 1 cheap; tok {bg, ink, mut, unit, red, blue, hole, grid} (colours:
           '#rrggbb', 'rgb()' or [r,g,b]) or theme 'dark' / 'light'; font; incl (view angle, 0 or missing = chosen by the box);
           lin 1 when numbers 51 and 52 are already 0..1; css 1 to also set the canvas's style size.
   returns 0 nothing drawn (same report, nothing moving), 1 drawn, 2 drawn and wants a call next frame even without a new report.
   Also: bhDisplay.stat(canvas), bhDisplay.forget(canvas), bhDisplay.repaint(canvas), bhDisplay.rest, bhDisplay.phys.
   Made by tools/bh-lab/make_dropin.js from tools/bh-lab/display.html: change it there, then run the script again. ===== */
const bhDisplay=(()=>{'use strict';
`;
const tail=`
let ready=false;
const REST=new Float32Array(56);for(let i=0;i<BH_NB;i++){REST[i]=-90;REST[24+i]=1}REST[51]=-90;REST[52]=-90;
function bhDisplay(cv,R,set,now){
  let S=cv._bh3;
  if(!S){if(!ready){bhRays();ready=true}S=cv._bh3=bhaMake(cv)}
  const fresh=bhaLayout(S,set.w,set.h,set.dpr||1,set),k=bhaDraw(S,R||REST,set,now===undefined?performance.now():now);
  return k||(fresh?1:0);
}
bhDisplay.rest=REST;
/* counters and layout of one display (for tests and the frame scheduler) */
bhDisplay.stat=cv=>{const S=cv._bh3;return S?{draws:S.draws,skips:S.skips,swallowed:S.txtSw,incl:S.incD,W:S.W,H:S.H,cx:S.cx,cy:S.cy,shadow:S.rsh,bandTop:S.by0,bandBottom:S.by1,lod:S.lod,moving:S.anim}:null};
/* drop the kept pictures of a canvas that goes away */
bhDisplay.forget=cv=>{delete cv._bh3};
/* the canvas was cleared or drawn on by somebody else: the next call paints everything again */
bhDisplay.repaint=cv=>{if(cv._bh3)cv._bh3.key=''};
/* the physics table, for checks: b(r, gamma) in M, the shadow edge, the view angle for a box */
bhDisplay.phys={b:(r,g)=>{if(!ready){bhRays();ready=true}return bhB(r,g)},shadow:BH_BC,incl:BH_INCL};
return bhDisplay})();
/* ===== end task BH3 display ===== */
`;
const out=head+parts.join('')+tail;fs.writeFileSync(path.join(__dirname,'bh-display.js'),out);
console.log('bh-display.js',out.length,'bytes',out.split('\n').length,'lines');
