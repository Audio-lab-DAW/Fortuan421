/* task CDM (13 Dec 2026): editing commands for audio clips in the clip menu.
   Edit audio > Strip silence…, Split at hits, Crop to clip / selection; Consolidate; Bounce in place.
   One-shot commands: no timers, no loops. The renders use trackRender's path (renderMixChunked, idle, FRZBUSY guards them).
   Off switch: UI.cdmX=false hides the items. Do not touch the clip device core (c.cd, CDVBUF). */
const cdmOn=()=>UI.cdmX!==false;
const cdmReady=c=>!c.notes&&BUFS.has(c.buf)&&!(c.warp&&c.warp.on&&!WARPBUF.has(warpKey(c)));
/* audio clips the command works on: the selected ones when c is one of several, else c alone */
function cdmTargets(t,c){const out=[];if(SELCS.size>1&&SELCS.has(c.id)){for(const q of S.tracks)for(const k of q.clips)if(SELCS.has(k.id)&&!k.notes&&BUFS.has(k.buf))out.push({t:q,c:k})}
  if(!out.length)out.push({t,c});return out}
/* source seconds at local beat u of the clip (what plays there), and the inverse by bisection */
const cdmSec=(c,u)=>clipAudioSpan(c,u)[0];
function cdmU(c,s){let a=0,b=c.len;if(s<=cdmSec(c,0))return 0;if(s>=cdmSec(c,c.len))return c.len;for(let i=0;i<36;i++){const m=(a+b)/2;if(cdmSec(c,m)<s)a=m;else b=m}return(a+b)/2}
function cdmSlice(buf,s0,s1){const sr=buf.sampleRate,a=clamp(Math.floor(s0*sr),0,buf.length),b=clamp(Math.ceil(s1*sr),a+1,buf.length),r=new AudioBuffer({numberOfChannels:buf.numberOfChannels,length:b-a,sampleRate:sr});for(let k=0;k<buf.numberOfChannels;k++)r.copyToChannel(buf.getChannelData(k).subarray(a,b),k);return r}
/* cut the clip at the given absolute beats; returns the pieces left to right (splitClip does the clip, fades, envelopes and layers) */
function cdmCuts(t,c,bs){const out=[c];bs=[...new Set(bs.map(b=>+b.toFixed(5)))].sort((a,b)=>b-a);for(const b of bs)if(splitClip(t,c,b))out.splice(1,0,t.clips[t.clips.length-1]);return out}
/* ---- strip silence ---- */
function cdmEnv(c){const B=srcView(c),buf=B.buf,sr=buf.sampleRate,blk=Math.max(1,Math.round(sr*.001)),n=Math.ceil(buf.length/blk),E=new Float32Array(n);
  for(let ch=0;ch<buf.numberOfChannels;ch++){const d=buf.getChannelData(ch);for(let i=0;i<n;i++){let m=0;const e=Math.min(buf.length,(i+1)*blk);for(let j=i*blk;j<e;j++){const v=d[j]<0?-d[j]:d[j];if(v>m)m=v}if(m>E[i])E[i]=m}}
  return{E,bs:blk/sr,dur:buf.duration}}
/* the parts to keep, as source seconds, for one clip's source span */
function cdmKeep(V,s0,s1,o){const E=V.E,bs=V.bs,i0=clamp(Math.floor(s0/bs),0,E.length),i1=clamp(Math.ceil(s1/bs),i0,E.length),thr=Math.pow(10,o.thr/20),minB=Math.max(1,Math.round(o.min/1000/bs)),pre=Math.round(o.pre/1000/bs),post=Math.round(o.post/1000/bs),keep=[];
  let i=i0,ks=-1;const close=(e)=>{if(ks>=0&&e>ks){keep.push([Math.max(i0,ks-pre),Math.min(i1,e+post)])}ks=-1};
  while(i<i1){if(E[i]>=thr){if(ks<0)ks=i;i++;continue}let j=i;while(j<i1&&E[j]<thr)j++;if(j-i>=minB&&ks>=0)close(i);else if(j-i>=minB&&ks<0){/* leading silence */}i=j}
  if(ks>=0)close(i1);
  const m=[];for(const k of keep){const p=m[m.length-1];if(p&&k[0]<=p[1])p[1]=Math.max(p[1],k[1]);else m.push([k[0],k[1]])}
  return m.filter(k=>(k[1]-k[0])*bs>=.002).map(k=>[k[0]*bs,k[1]*bs])}
function cdmStripApply(items,o,V){pushUndo();let cut=0,sec=0,fail=0;
  for(const{t,c}of items){const v=V.get(c.id);if(!v)continue;const s0=cdmSec(c,0),s1=cdmSec(c,c.len),kp=cdmKeep(v,s0,s1,o);if(!kp.length){fail++;continue}
    const O=c.start,ks=kp.map(([a,b])=>[cdmU(c,a),cdmU(c,b)]),bs=[];for(const[a,b]of ks){if(a>.01)bs.push(O+a);if(b<c.len-.01)bs.push(O+b)}
    const pcs=cdmCuts(t,c,bs),drop=new Set();for(const p of pcs){const m=p.start+p.len/2-O;if(!ks.some(([a,b])=>m>=a-1e-6&&m<=b+1e-6))drop.add(p)}
    if(drop.size===pcs.length)continue;for(const p of drop){cut++;sec+=p.len*60/S.bpm}
    t.clips=t.clips.filter(k=>!drop.has(k));if(drop.has(c)&&selC===c.id){selC=pcs.find(p=>!drop.has(p)).id}}
  changed(true);toast(cut?'Removed '+cut+' silent part'+(cut>1?'s':'')+' ('+sec.toFixed(1)+' s).':(fail?'That clip is all silence at this threshold, so nothing was removed.':'No silence found at these settings.'))}
function cdmStripOpen(t,c){const items=cdmTargets(t,c).filter(x=>cdmReady(x.c));if(!items.length){toast('The audio is still loading or warping. Try again in a moment.');return}
  const V=new Map();for(const x of items)V.set(x.c.id,cdmEnv(x.c));const o={thr:-45,min:200,pre:10,post:30},z=ZOOM;
  const w=fwin('cdmWin','Strip silence',{x:Math.round(innerWidth/z/2-250),y:Math.round(innerHeight/z/2-150),w:500,h:300},()=>{});w.hidden=false;w.querySelector('.fwt').textContent='Strip silence'+(items.length>1?' · '+items.length+' clips':'');
  const rg=(k,l,mn,mx,st,u)=>`<label class="a2r"><span>${l}</span><input type="range" data-cd="${k}" min="${mn}" max="${mx}" step="${st}" value="${o[k]}"><output>${o[k]}${u}</output></label>`;
  w.querySelector('.fwb').innerHTML=`<div class="cdmw"><canvas></canvas><div class="cdmi"></div>${rg('thr','Threshold',-80,-10,1,' dB')}${rg('min','Min silence',20,2000,10,' ms')}${rg('pre','Pad before',0,200,5,' ms')}${rg('post','Pad after',0,500,5,' ms')}<div class="cdmb"><button data-cd="x">Cancel</button><button data-cd="ok" class="pri">Strip silence</button></div></div>`;
  const cv=w.querySelector('canvas'),inf=w.querySelector('.cdmi'),first=items[0].c;
  const draw=()=>{const{g,w:cw,h:ch}=fit(cv),v=V.get(first.id),s0=cdmSec(first,0),s1=cdmSec(first,first.len),kp=cdmKeep(v,s0,s1,o),mid=ch/2;g.clearRect(0,0,cw,ch);
    const i0=Math.floor(s0/v.bs),i1=Math.ceil(s1/v.bs),n=Math.max(1,i1-i0);g.fillStyle='rgba(255,90,90,.22)';g.fillRect(0,0,cw,ch);
    for(const[a,b]of kp){g.fillStyle='rgba(255,255,255,.07)';g.fillRect((a-s0)/(s1-s0)*cw,0,(b-a)/(s1-s0)*cw,ch)}
    for(let x=0;x<cw;x++){const a=i0+Math.floor(x/cw*n),b=Math.max(a+1,i0+Math.floor((x+1)/cw*n));let m=0;for(let i=a;i<b&&i<v.E.length;i++)if(v.E[i]>m)m=v.E[i];const h=Math.max(.5,Math.min(1,m)*mid*.95),sx=s0+(x+.5)/cw*(s1-s0);g.fillStyle=kp.some(k=>sx>=k[0]&&sx<=k[1])?'rgba(255,255,255,.9)':'rgba(255,255,255,.3)';g.fillRect(x,mid-h,1,h*2)}
    const ty=mid-Math.pow(10,o.thr/20)*mid*.95;g.fillStyle='rgba(255,200,80,.8)';g.fillRect(0,ty,cw,1);g.fillRect(0,2*mid-ty,cw,1);
    g.fillStyle='#7fe0a0';for(const[a,b]of kp){g.fillRect((a-s0)/(s1-s0)*cw,0,1.5,ch);g.fillRect((b-s0)/(s1-s0)*cw-1.5,0,1.5,ch)}
    const rem=(s1-s0)-kp.reduce((q,k)=>q+k[1]-k[0],0);inf.textContent=kp.length?kp.length+' part'+(kp.length>1?'s':'')+' kept, '+rem.toFixed(1)+' s removed'+(items.length>1?' (first clip shown)':''):'Everything is quieter than the threshold.'};
  w.oninput=e=>{const k=e.target.dataset.cd;if(!k)return;o[k]=+e.target.value;const u=e.target.parentElement.querySelector('output');u.textContent=o[k]+' '+(k==='thr'?'dB':'ms');draw()};
  w.onclick=e=>{const b=e.target.closest('[data-cd]');if(!b||b.tagName!=='BUTTON')return;if(b.dataset.cd==='ok')cdmStripApply(items,o,V);w.hidden=true};
  draw()}
/* ---- split at hits ---- */
function cdmHits(t,c){const items=cdmTargets(t,c).filter(x=>cdmReady(x.c));if(!items.length){toast('The audio is still loading or warping. Try again in a moment.');return}
  if(items.some(x=>!Array.isArray(WRPON.get(x.c.buf)))){for(const x of items)wrpOns(x.c);toast('The hits of this clip are still being found. Try again in a moment.');return}
  pushUndo();let n=0;for(const{t:q,c:k}of items){const hb=typeof wzHitBeats==='function'?wzHitBeats(k):null;if(!hb)continue;const bs=hb.filter(b=>b>k.start+.02&&b<k.start+k.len-.02);if(bs.length)n+=cdmCuts(q,k,bs).length-1}
  changed(true);toast(n?'Split at '+n+' hit'+(n>1?'s':'')+'.':'No hits found inside this clip.')}
/* ---- crop: the clip gets a buffer holding only the used part; warp markers are shifted with it ---- */
function cdmCropOne(c){let s0,s1;const sv=srcView(c);
  if(c.warp&&c.warp.on){const P=c.warp.pts;s0=wrpInv(P,c.off);s1=wrpInv(P,c.off+c.len);const raw=BUFS.get(c.buf).buf;s1=Math.min(s1,raw.duration);if(s1-s0<.001)return false;
    const nb=cdmSlice(raw,s0,s1),inner=P.filter(q=>q.s>s0+1e-6&&q.s<s1-1e-6).map(q=>({...q,s:q.s-s0,b:q.b-c.off}));
    c.warp={...c.warp,pts:[{...P[0],s:0,b:0},...inner,{...P[P.length-1],s:nb.duration,b:c.len}]};c.buf=addBuf(nb);c.dur=nb.duration;c.off=0;return true}
  s0=clipAudioSpan(c,0)[0];s1=Math.min(sv.buf.duration,s0+clipAudioSpan(c,0)[1]);if(s1-s0<.001)return false;
  const nb=cdmSlice(BUFS.get(c.buf).buf,s0,s1);c.buf=addBuf(nb);c.dur=nb.duration;c.off=0;return true}
function cdmCrop(t,c,toSel){const items=cdmTargets(t,c).filter(x=>cdmReady(x.c));if(!items.length)return;pushUndo();let n=0;
  for(const{t:q,c:k0}of items){let k=k0;
    if(toSel&&SELR){const lo=Math.max(SELR.b0,k.start),hi=Math.min(SELR.b1,k.start+k.len);if(hi-lo<.02)continue;const bs=[];if(lo>k.start+.01)bs.push(lo);if(hi<k.start+k.len-.01)bs.push(hi);const pcs=cdmCuts(q,k,bs),mid=pcs.find(p=>Math.abs(p.start-lo)<.02)||pcs[0];q.clips=q.clips.filter(p=>p===mid||!pcs.includes(p));k=mid;selC=k.id}
    if(cdmCropOne(k))n++}
  changed(true);toast(n?'Cropped '+n+' clip'+(n>1?'s':'')+'. The file now holds only what plays.':'Nothing to crop.')}
/* ---- consolidate and bounce in place: render the clips offline (idle) and put the result in a new clip ---- */
async function cdmRender(t,clips,mode,tailS,prog){const b0=Math.min(...clips.map(c=>c.start)),b1=Math.max(...clips.map(c=>c.start+c.len));stop();ensureCtx();
  const keep={mfx:S.mfx,master:S.master,bp:UI.bitPerfect,vol:t.vol,pan:t.pan,fx:t.fx,clips:t.clips,mu:clips.filter(c=>c.mute)};/* task AED fix (Ilja 16 Dec 04:07): a clip already bounced once is muted; rendering it muted gave a silent bounce, so the picked clips always sound here */for(const c of keep.mu)c.mute=false;S.mfx=[];S.master=0;UI.bitPerfect=true;t.vol=1;t.pan=0;t.clips=clips;if(mode==='pre')t.fx=t.fx.filter(f=>MIDIFX.has(f.type));else t.fx=t.fx.slice(0,frzCutTo(t,mode));
  try{let buf=await renderMixChunked(ctx.sampleRate,b0,b1,tailS,false,t.id,prog||null,true);const lat=mode==='pre'||UI.pdc===false?0:trkLat(t,ctx.sampleRate);
    if(lat>0&&lat<buf.length){const nb=new AudioBuffer({numberOfChannels:buf.numberOfChannels,length:buf.length-lat,sampleRate:buf.sampleRate});for(let k=0;k<buf.numberOfChannels;k++)nb.copyToChannel(buf.getChannelData(k).subarray(lat),k);buf=nb}
    return{buf,b0,b1}}finally{S.mfx=keep.mfx;S.master=keep.master;UI.bitPerfect=keep.bp;t.vol=keep.vol;t.pan=keep.pan;t.fx=keep.fx;t.clips=keep.clips;for(const c of keep.mu)c.mute=true}}
function cdmSameTrack(t,c){if(SELCS.size<2||!SELCS.has(c.id))return null;const L=t.clips.filter(k=>SELCS.has(k.id)&&!k.notes);return L.length>=2&&L.length===SELCS.size?L:null}
async function cdmConsolidate(t,c){const L=cdmSameTrack(t,c);if(!L||L.some(k=>!BUFS.has(k.buf))){toast('Select two or more audio clips on one track first.');return}
  if(FRZBUSY){toast('Another track is still being rendered.');return}FRZBUSY=true;let R;try{toast('Consolidating '+L.length+' clips…');R=await cdmRender(t,L,'pre',0)}catch(e){toast('Consolidate did not work ('+(e&&e.message||e)+'). Nothing was changed.');return}finally{FRZBUSY=false}
  const id=addBuf(R.buf);pushUndo();const nc=mkClip({start:R.b0,len:R.b1-R.b0,name:L[0].name+' (consolidated)',buf:id,dur:R.buf.duration,gain:0,fi:0,fo:0});
  t.clips=t.clips.filter(k=>!L.includes(k));t.clips.push(nc);SELCS.clear();selC=nc.id;changed(true);toast('Consolidated '+L.length+' clips into one. Gain, fades and clip envelopes are in the sound now.')}
async function cdmBounce(t,c){const L=cdmTargets(t,c).filter(x=>x.t===t&&BUFS.has(x.c.buf)).map(x=>x.c);if(!L.length)return;
  if(FRZBUSY){toast('Another track is still being rendered.');return}FRZBUSY=true;let R;const wet=t.fx.some(f=>f.on&&/reverb|hall|delay|conv|blur|vocoder|comb|clouds/.test(f.type)),tailS=wet?6:1;
  try{toast('Bouncing '+(L.length>1?L.length+' clips':c.name)+' with the track’s devices…');R=await cdmRender(t,L,'post',tailS)}catch(e){toast('Bounce in place did not work ('+(e&&e.message||e)+'). Nothing was changed.');return}finally{FRZBUSY=false}
  const id=addBuf(R.buf);pushUndo();const nt=mkTrack('audio',null,t.name+' (bounced)',t.color);nt.vol=t.vol;nt.pan=t.pan;
  nt.clips.push(mkClip({start:R.b0,len:R.buf.duration*S.bpm/60,name:(L.length>1?t.name:c.name)+' bounce',buf:id,dur:R.buf.duration,gain:0,fi:0,fo:0}));S.tracks.splice(S.tracks.indexOf(t)+1,0,nt);for(const k of L)k.mute=true;selectTrack(nt.id);changed(true);
  toast('Bounced to a new audio track. The original '+(L.length>1?'clips are':'clip is')+' muted, not deleted.',{track:nt.id})}
function cdmItems(t,c){if(!cdmOn())return[];const dis=!BUFS.has(c.buf),n=cdmTargets(t,c).length,same=cdmSameTrack(t,c);
  return['-',{label:'Edit audio',sub:'strip silence, split at hits, crop',kids:[
    {label:'Strip silence…',sub:n>1?n+' clips':'cut out the quiet parts',dis,act:()=>cdmStripOpen(t,c)},
    {label:'Split at hits',sub:'one clip per hit',dis,act:()=>cdmHits(t,c)},
    {head:'Crop'},{label:'Crop to clip',sub:'drop the unused part of the file',dis,act:()=>cdmCrop(t,c,false)},
    {label:'Crop to selection',sub:'keep only the selected time range',dis:dis||!SELR||SELR.b1<=c.start||SELR.b0>=c.start+c.len,act:()=>cdmCrop(t,c,true)}]},
    {label:'Consolidate',sub:same?same.length+' clips into one':'select several clips on one track',dis:!same,act:()=>cdmConsolidate(t,c)},
    {label:'Bounce in place',sub:'through the track’s devices, to a new track',dis,act:()=>cdmBounce(t,c)}]}
