/* v0.000 (task NP 2, lane V): Sampler zones and round robin (FT-F24) in 421Brain. The zones (I.zones, ftZnPick) played only in the web
   engine: 421Brain's Sampler got the plain sample. Here the instrument sent to 421Brain carries "npz": one entry per zone in the same
   order, {f: the zone's own sample (its buffer key; the file goes with the scene's bufs as the Sampler's own "sfile" does) or b: a
   built-in '@choir'/'@glass'/'@rain', lo, hi, root, vlo, vhi}, and "zrr" as it is. 421Brain picks the zones per note itself (one per
   range, round robin in turn or at random, never twice in a row), so the live keys play them too. Grains mode ignores zones, as the
   page does. The same object in the lite and the full scene (so a zone edit is a structure change: the scene is sent again).
   The web engine is unchanged. Names np*. */
function npZnInst(I,bufs,r){if(!I||I.preset!=='sampler'||!Array.isArray(I.zones)||!I.zones.length||I.mode==='grain'||!r)return r;
  const o=Object.assign({},r);delete o.zones;o.npz=[];const num=(x,d)=>isFinite(+x)&&x!==null&&x!==''?+x:d;
  for(const z of I.zones){if(!z)continue;const e={lo:num(z.lo,0),hi:num(z.hi,127),root:num(z.root,60),vlo:num(z.vlo,1),vhi:num(z.vhi,127)};
    if(typeof z.buf==='string'&&z.buf[0]==='@')e.b=z.buf;
    else{const E=typeof z.buf==='string'&&typeof BUFS!=='undefined'?BUFS.get(z.buf):null,B=E&&E.buf?E.buf:(z.buf&&z.buf.numberOfChannels?z.buf:null);
      if(B&&B.numberOfChannels){const key=nbKey(B);e.f=key;
        if(bufs&&!NBE.sentKeys.has(key)&&!bufs.some(b=>b.key===key)){const ch=[];for(let i=0;i<Math.min(2,B.numberOfChannels);i++)ch.push(B.getChannelData(i));bufs.push({key,sr:B.sampleRate,ch})}}}
    o.npz.push(e)}
  return o}
{const _ni=niSmpInst;niSmpInst=function(I,bufs){const r=_ni.apply(this,arguments);try{return npZnInst(I,bufs,r)}catch(e){console.error('Fortuan 4:2:1 sampler zones (421Thalamus)',e);return r}}}
/* end of task NP 2 */
