(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr);const ab=ctx.createBuffer(2,n,sr);const L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};const hits=[];
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd());const t=k*spb/2+(k?jit:0);hits.push(t);const i0=Math.round(t*sr);
  for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03));const v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}}
 const id=addBuf(ab);const t=mkTrack('audio',null,'Drums');S.tracks.push(t);const c=mkClip({start:0,len:beats,off:0,name:'Loop',buf:id,dur:ab.duration});t.clips.push(c);
 window.__c=c;window.__hits=hits;layoutRows();renderHeaders();dirty=true;return hits.length})()
