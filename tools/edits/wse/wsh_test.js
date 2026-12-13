// for: task WSH (Complex High: render length, hit timing, key, menu chip, heavy mark, speed vs Normal, off switch)
(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=48000,t=mkTrack('audio',null,'T');S.tracks.push(t);const R={};
 const mk=(fill,sec)=>{const n=Math.round(sr*sec),ab=ctx.createBuffer(2,n,sr);fill(ab.getChannelData(0),n);ab.copyToChannel(ab.getChannelData(0),1);return ab};
 // psy-like groove: kick on the beat, three short bass notes after it (busy bass line, 145 bpm)
 const bt=60/145,groove=mk((x,n)=>{for(let b=0;b*bt<8;b++){const i0=Math.round(b*bt*sr);for(let i=0;i<sr*.12&&i0+i<n;i++){const e=i/sr;x[i0+i]+=.6*Math.sin(2*Math.PI*(50*e+4*(1-Math.exp(-30*e))))*Math.exp(-12*e)}
   for(let k=1;k<4;k++){const j0=i0+Math.round(k*bt/4*sr),L=Math.round(bt/4*sr*.8);for(let i=0;i<L&&j0+i<n;i++){const e=i/sr;x[j0+i]+=.35*Math.tanh(3*Math.sin(2*Math.PI*55*e))*Math.min(1,i/48)*Math.min(1,(L-i)/96)}}}},8);
 const clicks=mk((x,n)=>{for(let k=1;k<8;k++){const i0=k*sr;for(let j=0;j<400;j++)x[i0+j]=Math.exp(-j/50)*Math.sin(j*.7)}},8);
 const wait=async c=>{let W;for(let i=0;i<400&&!(W=WARPBUF.get(warpKey(c)));i++){warpRun(c);await sl(50)}return W};
 const add=(ab,name)=>{const id=addBuf(ab);const c=mkClip({start:0,len:16,off:0,name,buf:id,dur:ab.duration});t.clips.push(c);return c};
 // hit timing with markers (High bends the map around hits; the hits must still land on the markers)
 for(const q of ['','h']){const c=add(clicks,'clicks'+q);c.warp={on:true,mode:'cx',mp:1,pts:[{s:0,b:0},{s:3,b:8},{s:8,b:18}]};if(q)c.warp.q=q;const W=await wait(c);
  const d=W.buf.getChannelData(0),errs=[];let pk=0;for(const v of d)pk=Math.max(pk,Math.abs(v));for(let k=1;k<8;k++){const b=warpMap(c.warp.pts,k),want=Math.round(b*60/S.bpm*sr);if(want>d.length-sr/4)continue;let f=-1,p=0;for(let i=want-2000;i<want+2000;i++)p=Math.max(p,Math.abs(d[i]||0));for(let i=want-2000;i<want+2000;i++)if(Math.abs(d[i]||0)>p*.3){f=i;break}errs.push(+((f-want)/sr*1000).toFixed(2))}
  R['clicks_'+(q||'n')]={len:W.buf.length,want:Math.round(18*60/S.bpm*sr),hitErrMs:errs,peak:+pk.toFixed(2),key:warpKey(c).slice(-8)}}
 // groove slowed to 1.25x: Normal vs High, render time and peak
 for(const q of ['','h']){const c=add(groove,'groove'+q);c.warp={on:true,mode:'cx',mp:1,pts:[{s:0,b:0},{s:8,b:8*S.bpm/60*1.25}]};if(q)c.warp.q=q;const t0=performance.now();const W=await wait(c);let pk=0,bad=0;for(const v of W.buf.getChannelData(0)){if(!isFinite(v))bad++;pk=Math.max(pk,Math.abs(v))}
  R['groove_'+(q||'n')]={ms:Math.round(performance.now()-t0),len:W.buf.length,want:Math.round(10*sr),peak:+pk.toFixed(2),bad}}
 const c=t.clips[t.clips.length-1];R.menu=wseItems(c).map(x=>x.head||(x.chips||[]).map(y=>y.label+(y.on?'*':'')).join(',')).join(' | ');
 R.tipHigh=wseItems(c)[2].chips[2].tip;R.label=wseLabel(c);R.rates=JSON.stringify(WSE.rate);
 UI.wseX=false;R.off={key:warpKey(c).slice(-6),menu:wseItems(c)[0].chips.map(y=>y.label).join(',')};delete UI.wseX;
 return JSON.stringify(R,null,1)})()
