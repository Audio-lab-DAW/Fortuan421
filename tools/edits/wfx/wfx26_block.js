/* task WFX stage 26 (Ilja 16 Dec 2026, 04:11): "the normal WAV file ... you can't see the hits ... every hit is slowly going up in volume".
   Cause: the resting wave (task SWV) draws only the loudness body, a 30 ms running RMS. That running average rises AFTER each attack (so every
   hit swells up late) and a short, sharp hit has little RMS, so a drum loop's hits vanish behind its bass. The detailed look (while dragging)
   draws true peaks, which is why it looked right. Now the resting wave keeps the same one-colour body, centred on the hit (the body is read
   20 ms ahead, which takes away the late swell), with the true peaks drawn faintly behind it in the same colour, so every attack shows as a
   sharp spike. Same once-per-buffer analysis, one extra fill into the clip's cached picture. Off: UI.wfxPk=false. */
const WFXPK={a:.45/* peak outline strength */,ms:.02/* look-ahead of the body */,m:new WeakMap()};
function wfxPkAhead(R,d){if(d<1)return R;let o=WFXPK.m.get(R);if(o&&o.d===d)return o.r;const N=R.length/3,r=new Float32Array(R.length);
  for(let b=0;b<3;b++)for(let i=0;i<N;i++){let v=R[i*3+b];for(let k=1;k<=d&&i+k<N;k++){const z=R[(i+k)*3+b];if(z>v)v=z}r[i*3+b]=v}WFXPK.m.set(R,{d,r});return r}
{const _bc=dsBandCols;dsBandCols=function(g,c,full,A,x,y,w,h,ga,xmax,R){if(!R||UI.swX===false||UI.wfxPk===false||!A)return _bc.apply(this,arguments);
  try{const N=R.length/3,sec=full*60/(S.bpm||120)/N,d=sec>0?Math.min(8,Math.round(WFXPK.ms/sec)):0;
    const a0=g.globalAlpha;g.globalAlpha=a0*WFXPK.a;SWV.draw(g,c,full,A,x,y,w,h,ga,xmax);g.globalAlpha=a0;
    return _bc.call(this,g,c,full,A,x,y,w,h,ga,xmax,wfxPkAhead(R,d))}catch(e){return _bc.apply(this,arguments)}}}
/* ===== end task WFX stage 26 ===== */
