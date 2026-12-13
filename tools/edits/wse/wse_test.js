// for: task WSE (Auto picks, Complex render length and hit timing, Light vs Normal speed, stretchPitch, off switch)
(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,t=mkTrack('audio',null,'T');S.tracks.push(t);const R={};
 const mk=(fill,sec)=>{const n=Math.round(sr*sec),ab=ctx.createBuffer(2,n,sr);fill(ab.getChannelData(0),n);ab.copyToChannel(ab.getChannelData(0),1);return ab};
 let seed=3;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 const drums=mk((x,n)=>{for(let k=0;k<32;k++){const i0=Math.round(k*.25*sr);for(let i=0;i<sr*.18&&i0+i<n;i++)x[i0+i]+=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*Math.exp(-i/(sr*.03))}},8);
 const pad=mk((x,n)=>{for(let i=0;i<n;i++){const t=i/sr,ch=Math.floor(t/2);const env=Math.min(1,(t%2)/.3);x[i]=env*.2*(Math.sin(2*Math.PI*(220+ch*20)*t)+Math.sin(2*Math.PI*(277+ch*20)*t)+Math.sin(2*Math.PI*(330+ch*20)*t))}},8);
 const clicks=mk((x,n)=>{for(let k=1;k<8;k++){const i0=k*sr;for(let j=0;j<400;j++)x[i0+j]=Math.exp(-j/50)*Math.sin(j*.7)}},8);
 const wait=async c=>{let W;for(let i=0;i<300&&!(W=WARPBUF.get(warpKey(c)));i++){warpRun(c);await sl(50)}return W};
 const add=(ab,name)=>{const id=addBuf(ab);const c=mkClip({start:0,len:16,off:0,name,buf:id,dur:ab.duration});t.clips.push(c);return c};
 // Auto
 for(const [nm,ab] of [['drums',drums],['pad',pad]]){const c=add(ab,nm);warpToggle(c);c.warp.pts=[{s:0,b:0},{s:8,b:16*1.25*S.bpm/120*0+20}];const W=await wait(c);R['auto_'+nm]={mode:c.warp.mode,au:c.warp.au,label:wseLabel(c),len:W&&W.buf.length,want:Math.round(20*60/S.bpm*sr)}}
 // Complex hit timing with markers, Normal and Light
 for(const q of ['','l']){const c=add(clicks,'clicks'+q);c.warp={on:true,mode:'cx',mp:1,pts:[{s:0,b:0},{s:3,b:8},{s:8,b:18}]};if(q)c.warp.q=q;const t0=performance.now();const W=await wait(c);const ms=performance.now()-t0;
  const d=W.buf.getChannelData(0),og=0,errs=[];for(let k=1;k<8;k++){const b=warpMap(c.warp.pts,k),want=Math.round(b*60/S.bpm*sr);if(want>d.length-sr/4)continue;let f=-1,pk=0;for(let i=want-2000;i<want+2000;i++)pk=Math.max(pk,Math.abs(d[i]||0));for(let i=want-2000;i<want+2000;i++)if(Math.abs(d[i]||0)>pk*.3){f=i;break}errs.push(+((f-want)/sr*1000).toFixed(2))}
  R['cx'+(q||'n')]={len:W.buf.length,want:Math.round(18*60/S.bpm*sr),hitErrMs:errs,ms:Math.round(ms),key:warpKey(c).slice(-12)}}
 // speed on 60 s stereo
 const long=mk((x,n)=>{for(let i=0;i<n;i++)x[i]=Math.sin(i*.05)*Math.exp(-(i%22050)/3000)*.5},60);
 for(const q of ['','l']){const c=add(long,'long'+q);c.warp={on:true,mode:'cx',mp:1,pts:[{s:0,b:0},{s:60,b:60*S.bpm/60*1.25}]};if(q)c.warp.q=q;const t0=performance.now();await wait(c);R['speed60s_'+(q||'n')]=Math.round(performance.now()-t0)+' ms'}
 R.rates=JSON.stringify(WSE.rate);R.menu=wseItems(t.clips[2]).map(x=>x.head||(x.chips||[]).map(y=>y.label+(y.on?'*':'')).join(',')).join(' | ');R.tip=wseItems(t.clips[2])[0].chips[2].tip;
 // stretchPitch in a worker built from the same code
 const code=wseSrc()+'\n('+wseWk.toString()+')();\n'+wseCx.toString()+'\nonmessage=async e=>{const o=await stretchPitch([e.data],44100,7,0,true);postMessage(o[0],[o[0].buffer])}';
 const w=new Worker(URL.createObjectURL(new Blob([code],{type:'text/javascript'})));const tone=new Float32Array(sr*3);for(let i=0;i<tone.length;i++)tone[i]=.3*Math.sin(2*Math.PI*440*i/sr);
 const o=await new Promise(res=>{w.onmessage=e=>res(e.data);w.postMessage(tone)});let zc=0;for(let i=sr;i<2*sr;i++)if(o[i-1]<0&&o[i]>=0)zc++;R.stretchPitch={len:o.length,hz:zc,want:+(440*Math.pow(2,7/12)).toFixed(1)};w.terminate();
 // off switch: Complex clip renders (Smooth) under another key
 UI.wseX=false;const c=t.clips[2];const k0=warpKey(c);const W=await wait(c);R.off={keyChanged:k0!==warpKey(t.clips[2])||k0.endsWith('|x'),len:W&&W.buf.length,menu:wseItems(c)[0].chips.map(y=>y.label).join(',')};delete UI.wseX;
 return JSON.stringify(R,null,1)})()
