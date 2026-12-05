/* v0.6xx (task FT-F23n, lane I2): sliced Samplers (FT-F23's "To Sampler", I.slices) play in 421Brain. 421Brain's Sampler has no
   slice mode, but it plays key zones (task NP 2, "npz"). So the Sampler sent to 421Brain carries one zone per key (0 to 127) whose
   sample is that key's slice, cut from the Sampler's sample as the page plays it (key 36 = slice 1, wrapping round as ftSlSamp does,
   2 ms fade in and 6 ms out as ftSlHit), played at its own pitch, One-shot, no loop, whole slice (start 0, end 1). The cut slices are
   kept per sample (the same object each time, so the lite and the full scene agree and each slice file goes to the engine once).
   Not when the Sampler has zones (they win, as in sampPlay) or is in Grains (the page ignores slices there).
   The web engine and the song file are unchanged. NB needs: Drum kit pads of type 'smp' (FT-F23's "To pads": pads[i] {buf, s, e}
   in seconds, tune, dec, lvl, pan) are still silent in 421Brain; the page now sends each such pad's sample key as pads[i].f (the
   sample goes with the scene's files, written as <safe key>.wav like a zone's), so drumkit.cpp needs a pad type 'smp' that plays
   f from s to e seconds (end shortened by dec, 2 ms in, 6 ms out, rate 2^(tune/12)) and scene_load.h to load pads[i].f as it
   loads npz's "f". Names ftF23n*. */
const FTF23N={c:new WeakMap(),max:512};
function ftF23nCut(B,q){let M=FTF23N.c.get(B);if(!M){M=new Map();FTF23N.c.set(B,M)}const k=(+q[0]).toFixed(6)+','+(+q[1]).toFixed(6);let o=M.get(k);if(o)return o;
  if(M.size>FTF23N.max)M.clear();const N=B.length,a=Math.max(0,Math.min(N-1,Math.floor(Math.min(q[0],q[1])*N))),z=Math.max(a+16,Math.min(N,Math.ceil(Math.max(q[0],q[1])*N))),n=Math.max(16,z-a),ch=Math.min(2,B.numberOfChannels);
  o=new AudioBuffer({length:n,numberOfChannels:ch,sampleRate:B.sampleRate});const fi=Math.max(1,Math.round(.002*B.sampleRate)),fo=Math.max(1,Math.round(.006*B.sampleRate));
  for(let c=0;c<ch;c++){const S0=B.getChannelData(c),D=o.getChannelData(c);for(let i=0;i<n;i++){const j=a+i;let x=j<N?S0[j]:0;if(i<fi)x*=i/fi;const r=n-1-i;if(r<fo)x*=r/fo;D[i]=x}}
  M.set(k,o);return o}
function ftF23nSend(B,bufs){const key=nbKey(B);if(bufs&&!NBE.sentKeys.has(key)&&!bufs.some(b=>b.key===key)){const ch=[];for(let i=0;i<Math.min(2,B.numberOfChannels);i++)ch.push(B.getChannelData(i));bufs.push({key,sr:B.sampleRate,ch})}return key}
function ftF23nInst(I,bufs,r){if(!r||!I)return r;
  if(I.preset==='drums'&&Array.isArray(I.pads)&&I.pads.some(p=>p&&p.type==='smp'&&p.buf)){const o=Object.assign({},r);
    o.pads=(r.pads||I.pads).map(p=>{if(!p||p.type!=='smp'||!p.buf)return p;const B=typeof sampleBuf==='function'?sampleBuf(p.buf):null;if(!B||!B.numberOfChannels)return p;return Object.assign({},p,{f:ftF23nSend(B,bufs)})});return o}
  if(I.preset!=='sampler'||!Array.isArray(I.slices)||!I.slices.length||I.mode==='grain'||(Array.isArray(I.zones)&&I.zones.length)||typeof I.buf!=='string')return r;
  const B=typeof sampleBuf==='function'?sampleBuf(I.buf):null;if(!B||!B.numberOfChannels||B.length<16)return r;
  const n=I.slices.length,keys=I.slices.map(q=>Array.isArray(q)&&q.length>1&&isFinite(q[0])&&isFinite(q[1])?ftF23nSend(ftF23nCut(B,q),bufs):null);
  const o=Object.assign({},r);delete o.slices;delete o.zones;o.npz=[];
  for(let p=0;p<128;p++){const i=((p-ftSlNote0)%n+n)%n;if(keys[i])o.npz.push({f:keys[i],lo:p,hi:p,root:p,vlo:1,vhi:127})}
  Object.assign(o,{mode:'oneshot',loop:false,rev:false,start:0,end:1});return o}
{const _ni=niSmpInst;niSmpInst=function(I,bufs){const r=_ni.apply(this,arguments);try{return ftF23nInst(I,bufs,r)}catch(e){console.error('Fortuan 4:2:1 slices (421Thalamus)',e);return r}}}
if(FT_HOOKS.slicer)FT_HOOKS.slicer.nb=ftF23nInst;
