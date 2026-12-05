/* v0.000 (task VX-5, lane V): Sing Synth and Mouth Kit play in 421Brain. With 421Brain on, the native instruments 'vxsyn' and 'vxkit'
   (native/instruments/vx_synth.cpp, vx_kit.cpp) make the sound: notes from clips and keys as for every instrument; the voice live as below.
   The microphone stays in the page for now (421Brain does not yet hand input blocks to instruments): the Sing Synth's tracker (worklet al-vxs)
   sends every frame (2.5 ms) to the track's native synth as two live controllers (cc 102 the sung pitch, cc 103 loudness, brightness and
   breath packed in three bytes), and the correction and the synth run in 421Brain; cc 104 when Listen stops. The Mouth Kit's detector and
   classifier stay in the page and each hit goes to 421Brain as a live note (the open/closed hat fix as a nearly silent closed hat, which
   chokes the open one). The resolved key goes in the scene as kr (root, -1 free) and ks (scale). With 421Brain off nothing changes. */
function vxnKeyOf(I){const K=vxsKey(I);let ks='chrom';for(const k in VXS_SC)if(VXS_SC[k]&&VXS_SC[k]===K.sc)ks=k;return{kr:K.root<0||!K.sc?-1:K.root,ks}}
try{const _ni=niSmpInst;niSmpInst=function(I){const r=_ni.apply(this,arguments);try{if(r&&r.preset==='vxsyn'){const k=vxnKeyOf(I);return Object.assign({},r,k)}}catch(e){}return r}}catch(e){console.warn('Sing Synth 421Thalamus key',e)}
function vxnOn(t){try{return typeof nbLiveOk==='function'&&!!nbLiveOk(t)&&!!nbApi()}catch(e){return false}}
function vxnSend(t,d){const A=nbApi(),n=String(t.id),q=x=>Math.max(0,Math.min(255,Math.round((+x||0)*255)));
  A.live({n,t:'cc',p:102,v:d[8]?Math.max(0,Math.min(1,d[1]/128)):0});A.live({n,t:'cc',p:103,v:(q(d[5])*65536+q(d[6])*256+q(d[7]))/16777216})}
{const _f=vxsFrame;vxsFrame=function(L,d){const r=_f.apply(this,arguments);try{if(VXS.live===L){const nb=vxnOn(L.t);
   if(nb!==!!L.nb){L.nb=nb;L.node.port.postMessage({nb:nb?1:0});if(!nb)try{nbApi()&&nbApi().live({n:String(L.t.id),t:'cc',p:104,v:1})}catch(e){}}
   if(nb&&d.length>8)vxnSend(L.t,d)}}catch(e){}return r}}
{const _s=vxsStop;vxsStop=function(){const L=VXS.live;const r=_s.apply(this,arguments);try{if(L&&L.nb&&nbApi())nbApi().live({n:String(L.t.id),t:'cc',p:104,v:1})}catch(e){}return r}}
{const _p=vxkPad;vxkPad=function(t,cls,v,w){if(!t||vxkTgtT(t.inst)||!vxnOn(t))return _p.apply(this,arguments);const i=VXK_C.indexOf(cls);if(i<0)return;
  const h=voiceOn(t,VXK_N[i],Math.max(.05,Math.min(1,v)));if(h)setTimeout(()=>{try{h.off()}catch(e){}},cls==='ohat'?900:450)}}
{const _t=vxkTail;vxkTail=function(L,d){const h=L.hits.find(x=>x.id===d.tl),was=h&&h.cls;const r=_t.apply(this,arguments);
  try{if(h&&was==='ohat'&&h.cls==='chat'&&!vxkTgtT(L.t.inst)&&vxnOn(L.t)){const k=voiceOn(L.t,42,.01);if(k)setTimeout(()=>{try{k.off()}catch(e){}},60)}}catch(e){}return r}}
