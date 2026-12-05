/* v0.000 (task NP 5, lane V): stems (File > Export > Stems, one file per track) are rendered by 421Brain too. NB's export path
   (nbBounceOk) took only the whole mix; every stem went to the web engine. Now, while the native engine is on and the Export
   dialog renders a stem, the bounce gets the project's scene cut to that one track: its node (with a rack, its '<track>~rk'
   nodes), sends left out, its output straight to the master (the master's devices and level stay, as in the web stem), the
   other tracks' sounds not sent. A soloed song: the stem's track is soloed for the render (like group stems' ftx10With). A
   track inside a muted group, a tempo map, or an engine error: the web engine renders that stem as before. Group stems
   (FT-X10) already went through the mix path. The web engine is unchanged. Names np..., NPST. */
const NPST={n:0,last:null};
function npStemCut(sc,only){const id=String(only),keep=n=>!!n&&(String(n.id)===id||String(n.id).indexOf(id+'~rk')===0);
  const nodes=(sc.nodes||[]).filter(keep),K=new Set(nodes.map(n=>String(n.id))),inputs={'@master':[]};
  for(const to in sc.inputs||{})for(const c of sc.inputs[to]||[]){if(!c||!K.has(String(c.from))||typeof c.send==='number')continue;
    const d=K.has(to)?to:'@master',o=Object.assign({},c);(inputs[d]=inputs[d]||[]).push(o)}
  return Object.assign({},sc,{nodes,inputs})}
function npStemBufs(nodes,bufs){const J=JSON.stringify(nodes);return(bufs||[]).filter(b=>b&&J.indexOf(JSON.stringify(String(b.key)))>=0)}
function npStemOk(b0,b1,only){try{if(only==null||typeof EXR==='undefined'||!EXR||!EXR.stems||EXR.phase!=='render'||NBX.busy)return false;
  const t=trkById(only),c=document.getElementById('exCancel');if(!t||t.kind==='group'||t.kind==='return'||t.name!==EXR.label||!c||c.hidden)return false;
  if(grpAnc(t).some(g=>g.mute))return false;return nbBounceOk(b0,b1,null)}catch(e){return false}}
try{const _rmc=renderMixChunked;renderMixChunked=async function(sr,b0,b1,tail,lim,only,prog,fastMode){
  if(!npStemOk(b0,b1,only))return _rmc.apply(this,arguments);
  const id=String(only),A=nbApi(),sv=S.tracks.some(t=>t.solo)?S.tracks.map(t=>[t,t.solo]):null,_api=nbApi;
  const P=new Proxy(A,{get(o,k){if(k==='bounce')return(scene,bufs,opt)=>{const c=npStemCut(scene,id);NPST.last={id,nodes:c.nodes.length};return o.bounce(c,npStemBufs(c.nodes,bufs),opt)};const v=o[k];return typeof v==='function'?v.bind(o):v}});
  try{if(sv)for(const[t]of sv)t.solo=String(t.id)===id;nbApi=()=>P;const b=await nbBounce(sr,b0,b1,tail,prog);NPST.n++;return b}
  catch(e){if(e&&e.message==='cancelled')throw e;console.warn('Fortuan 4:2:1 native stem',e);toast(((e&&e.message)||'421Thalamus could not render the stem')+'; the web engine renders this stem instead.')}
  finally{nbApi=_api;if(sv)for(const[t,v]of sv)t.solo=v}
  return _rmc.apply(this,arguments)}}catch(e){}
/* end of task NP 5 */
