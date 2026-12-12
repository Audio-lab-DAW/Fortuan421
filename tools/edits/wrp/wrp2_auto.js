// for: task WRP2 (drum score and auto Beats check; run with wrp_t2.py)
(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,t=mkTrack('audio',null,'T');S.tracks.push(t);const R={};
 const mk=(name,fill,sec)=>{const n=sr*sec,ab=ctx.createBuffer(2,n,sr);fill(ab.getChannelData(0),n);ab.copyToChannel(ab.getChannelData(0),1);return [name,ab]};
 let seed=3;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 const L=[];
 L.push(mk('drums 8ths',(x,n)=>{for(let k=0;k<32;k++){const i0=Math.round(k*.25*sr);for(let i=0;i<sr*.18&&i0+i<n;i++)x[i0+i]+=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*Math.exp(-i/(sr*.03))}},8));
 L.push(mk('drums 16ths+hats',(x,n)=>{for(let k=0;k<64;k++){const i0=Math.round(k*.125*sr);const big=k%8==0||k%8==4;for(let i=0;i<sr*.12&&i0+i<n;i++)x[i0+i]+=(big?Math.sin(2*Math.PI*55*i/sr)*.8:(rnd()*2-1)*.25)*Math.exp(-i/(sr*(big?.05:.015)))}},8));
 L.push(mk('pad chords',(x,n)=>{for(let i=0;i<n;i++){const t=i/sr,ch=Math.floor(t/2);const env=Math.min(1,(t%2)/.3);x[i]=env*.2*(Math.sin(2*Math.PI*(220+ch*20)*t)+Math.sin(2*Math.PI*(277+ch*20)*t)+Math.sin(2*Math.PI*(330+ch*20)*t))}},8));
 L.push(mk('plucked bass',(x,n)=>{for(let k=0;k<16;k++){const i0=Math.round(k*.5*sr);for(let i=0;i<sr*.5&&i0+i<n;i++)x[i0+i]+=Math.sin(2*Math.PI*55*(1+k%3*.25)*i/sr)*.6*Math.exp(-i/(sr*.4))}},8));
 for(const f of ['01','02','03','04','05','06','07','08','09','10']){try{const ab=await ctx.decodeAudioData(await (await fetch('vox/fractals_vox_'+f+'.flac')).arrayBuffer());L.push(['vox '+f,ab])}catch(e){R['vox'+f]='err '+e}}
 for(const [name,ab] of L){const id=addBuf(ab);const c=mkClip({start:0,len:8,off:0,name,buf:id,dur:ab.duration});t.clips.push(c);warpToggle(c);
   let i=0;for(;i<100&&!WARPBUF.has(warpKey(c));i++){warpRun(c);await sl(100)}R[name]={score:+(WRPDR.get(id)||0).toFixed(2),mode:c.warp.mode||'smooth',ons:(WRPON.get(id)||[]).length,dur:+ab.duration.toFixed(1)}}
 // explicit Smooth pick survives toggling
 const c=t.clips[0];wrpMode(c,'');warpToggle(c);warpToggle(c);await sl(300);warpRun(c);R.pickedSmoothStays=c.warp.mode||'smooth';
 return JSON.stringify(R,null,0)})()
