(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));const c=__c;warpTransients(c,true);delete c.warp.mode;
 const P=c.warp.pts;for(let i=1;i<P.length-1;i++)P[i].b=Math.round(P[i].b*2)/2;warpRun(c);let W;for(let i=0;i<100&&!(W=WARPBUF.get(warpKey(c)));i++)await sl(100);
 const d=W.buf.getChannelData(0);let h=0;for(let i=0;i<d.length;i+=7)h=(h*31+Math.round(d[i]*1e6))%1000000007;
 const on=audioOnsets(BUFS.get(c.buf).buf);
 // timing on a 3 minute stereo buffer
 const sr=44100,n=sr*180,ab=ctx.createBuffer(2,n,sr);for(let ch=0;ch<2;ch++){const x=ab.getChannelData(ch);for(let i=0;i<n;i++)x[i]=Math.sin(i*.05)*Math.exp(-(i%22050)/3000)*.5}
 const id=addBuf(ab);const t=S.tracks[S.tracks.length-1];const c2=mkClip({start:0,len:360,off:0,name:'Long',buf:id,dur:180});t.clips.push(c2);const T={};
 for(const m of ['','beats','pitch']){c2.warp={on:true,pts:[{s:0,b:0},{s:180,b:340}]};if(m)c2.warp.mode=m;const t0=performance.now();warpRun(c2);let X;for(let i=0;i<600&&!(X=WARPBUF.get(warpKey(c2)));i++)await sl(25);T[m||'smooth']=Math.round(performance.now()-t0)}
 return JSON.stringify({hash:h,len:d.length,ons:on.length+':'+on.slice(0,5).map(x=>x.toFixed(5)).join(','),ms:T})})()
