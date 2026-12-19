/* ===== task RMK (song remake in the native app, 19 Dec 2026): renders for the remake framework through 421Thalamus =====
   AudioLab.render() renders on the web engine. The remake loop must score what the native app plays, so these render
   through the engine's own offline export (nbBounce): the mix, one track (only) or a list of tracks (the others muted for
   the render, then put back). Used by tools/remake/native.py. Nothing here runs unless a script calls it. */
try{(()=>{const RMK_R=new Map();let rmkN=0;const b64=u=>{let o='';for(let i=0;i<u.length;i+=0x8000)o+=String.fromCharCode.apply(null,u.subarray(i,i+0x8000));return btoa(o)};
  Object.assign(window.AudioLab,{
    nativeOn(){try{return !!(NBE.on&&NBE.ready&&nbApi()&&nbApi().bounce)}catch(e){return false}},
    nativeInfo(){try{return {on:!!NBE.on,ready:!!NBE.ready,info:NBE.info||null,last:NBX.last}}catch(e){return {on:false,error:String(e)}}},
    async nativeStart(){try{if(!NBE.on)await nbSet(true)}catch(e){}return this.nativeOn()},
    async renderNative(o){o=o||{};if(!this.nativeOn())throw new Error('421Thalamus is not on');ensureCtx();
      const sr=o.sr||48000,b0=o.b0||0,b1=o.b1!=null?o.b1:Math.max(4,...S.tracks.flatMap(t=>t.clips.map(c=>c.start+c.len))),sv=S.tracks.map(t=>[t.mute,t.solo]);
      const keep=o.tracks||(o.only!=null?[o.only]:null);let buf;
      try{if(keep)for(const t of S.tracks){t.solo=false;t.mute=!keep.includes(t.id)&&t.kind!=='return'&&t.kind!=='group'}
        buf=await nbBounce(sr,b0,b1,o.tail||0,null)}
      finally{S.tracks.forEach((t,i)=>{t.mute=sv[i][0];t.solo=sv[i][1]})}
      const id='n'+(++rmkN);RMK_R.set(id,buf);return{id,sr:buf.sampleRate,ch:buf.numberOfChannels,len:buf.length,skipped:(NBX.last&&NBX.last.skipped)||[],renderMs:NBX.last&&NBX.last.renderMs}},
    pullNative(id,ch,off,cnt){const x=RMK_R.get(id);if(!x)return null;const d=x.getChannelData(ch).subarray(off,off+cnt);return b64(new Uint8Array(d.buffer,d.byteOffset,d.byteLength))},
    freeNative(id){RMK_R.delete(id)}})})()}catch(e){}
/* end task RMK */
