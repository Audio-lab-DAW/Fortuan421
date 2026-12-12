(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));const c=__c;const out={};
 const want=[];for(let k=1;k<32;k++)want.push(k*250);
 const err=W=>{const on=audioOnsets(W.buf).map(s=>s*1000+4);let mx=0,dbl=0;for(const w of want){let b=1e9;for(const o of on)b=Math.min(b,Math.abs(o-w));mx=Math.max(mx,b)}for(let i=1;i<on.length;i++)if(on[i]-on[i-1]<60)dbl++;return {n:on.length,maxErrMs:+mx.toFixed(1),doubled:dbl}};
 warpTransients(c,true);c.warp.mode=undefined;delete c.warp.mode;
 const P0=JSON.stringify(c.warp.pts);
 for(const m of ['','beats','pitch']){c.warp.pts=JSON.parse(P0);if(m)c.warp.mode=m;else delete c.warp.mode;warpQuantize(c,.5,1);if(!m)delete c.warp.mode;warpRun(c);let W;for(let i=0;i<100&&!(W=WARPBUF.get(warpKey(c)));i++)await sl(100);
   out[m||'smooth']=W?err(W):'no render'}
 return JSON.stringify(out)})()
