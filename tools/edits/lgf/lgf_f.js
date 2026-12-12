/*LGF-F*/
/* task LGF F (Ilja, 12 Dec): a quiet audio clip zooms its waveform in while the mouse is over it, like Logic's waveform zoom.
   Only when the loudest part stays under about -10 dB. No loop of its own: the zoom eases over 120 ms inside the normal
   arrangement frames (dirty=true only while it moves), only the hovered clip's cached picture is redrawn. UI.lgqz=false turns it
   off; off in Lightest. */
const LGQ={m:new Map(),pk:new Map(),ms:120};
function lgqPeak(c){const V0=srcView(c);if(!V0)return 0;const D=dsBands(V0);if(!D)return 0;const k=c.buf+'|'+c.off+'|'+c.len+'|'+V0.full+'|'+(c.warp&&c.warp.on?1:0);
  const e=LGQ.pk.get(c.id);if(e&&e.k===k)return e.v;let v=0;for(const A of(D.ch&&D.ch.length?D.ch:[D.mono]))if(A){const N=A.length/3,q0=Math.max(0,Math.floor(c.off/V0.full*N)),q1=Math.min(N,Math.ceil((c.off+c.len)/V0.full*N));for(let q=3*q0,e2=3*q1;q<e2;q++)if(A[q]>v)v=A[q]}
  if(LGQ.pk.size>400)LGQ.pk.clear();LGQ.pk.set(c.id,{k,v});return v}
function lgqTarget(c){if(UI.lgqz===false||c.notes||c.id!==hovC||document.body.classList.contains('fxmin'))return 1;const ga=Math.pow(10,(c.gain||0)/20),p=lgqPeak(c)*ga;
  if(!(p>0.0005)||p>=.32)return 1;return Math.min(8,.82/p)}
function lgqZ(c){const tg=lgqTarget(c);let e=LGQ.m.get(c.id);if(!e){if(tg===1)return 1;e={z:1,a:1,b:tg,t0:performance.now()};LGQ.m.set(c.id,e)}
  if(e.b!==tg){e.a=e.z;e.b=tg;e.t0=performance.now()}const u=Math.min(1,(performance.now()-e.t0)/LGQ.ms),k=1-Math.pow(1-u,3);e.z=e.a+(e.b-e.a)*k;
  if(u<1)dirty=true;else if(e.b===1){LGQ.m.delete(c.id);return 1}return e.z}
{const _sig=clipSig;clipSig=function(t,c){const s=_sig(t,c);if(c.notes||(!LGQ.m.size&&c.id!==hovC))return s;const z=lgqZ(c);return z===1?s:s+'|qz'+z.toFixed(3)}}
{const _dw=dsWaveDraw;dsWaveDraw=function(g,c,G,w,col){const e=LGQ.m.get(c.id),z=e?e.z:1;if(z<=1.01)return _dw(g,c,G,w,col);const g0=c.gain;c.gain=(g0||0)+20*Math.log10(z);let r;try{r=_dw(g,c,G,w,col)}finally{if(g0===undefined)delete c.gain;else c.gain=g0}return r}}
/*LGF-F-END*/
