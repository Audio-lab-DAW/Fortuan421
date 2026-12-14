/* ===== task AMK (Ilja, 14 Dec 2026: the assistant measures before it mixes) =====
   Six measurement-heavy skills for the Axolotl assistant, registered in task APX's skill registry (AIS):
   1 kick and bass phase line-up (polarity and timing at the fundamental, flip or nudge the bass with a Sample Delay),
   2 mono and translation check (fold to mono, what disappears, small speakers: bass that lives only under 60 Hz),
   3 vocal chain from the measured take (high pass, resonance cuts, de-ess, two compressors, presence lift, ducked delay and reverb sends,
     level-matched so the chain's on/off A/B is fair),
   4 stereo width staging (centre, wide, lows in mono, warns when wide sounds cancel in mono),
   5 automation rides on a vocal or lead from short-term loudness, written as Volume dots you can edit,
   6 export check before bouncing (true peak, loudness per platform, clicks at start and end, silence, DC offset).
   Checks only measure; fixes only run when asked in words that are not a question. Engine sound is never changed: every fix is a normal
   device, switch, send or automation dot, undone with one undo.
   Review ASR2 (14 Dec 2026, docs/assistant/skills-review.md, wave 2): "add a ride cymbal", "a narrow cut at 300 Hz", "translate this" and "make the
   kick mono" no longer start a measurement of the whole mix (one named track is simply set); harmonics for a sub-only bass keep the low end at its
   measured level; width staging never widens past what the fold to mono allows and leaves parts that were panned on purpose; the vocal chain's second
   compressor is set from what the first one puts out, narrow cuts skip the sung notes' harmonics, and a synth lead is not taken for a vocal; rides
   are measured before the track's devices, where the Volume dots act.
   CPU: nothing per frame, no timer, no canvas, no light, no observer; offline renders only while a request runs. Off: UI.amkX=false. */
const AMK={on:typeof UI!=='object'||!UI||UI.amkX!==false,last:{},busy:false};
const AMK_HOOKS={};
const amkLow=s=>String(s||'').toLowerCase();
const amkDb=x=>x>1e-12?10*Math.log10(x):-120;
const amkF1=x=>(Math.round(x*10)/10).toFixed(1);
const amkSgn=x=>(x>0?'+':'')+amkF1(x);
const amkBar=b=>Math.floor(b/4)+1;
const amkSum=x=>x<-40?'under -40 dB (they cancel)':amkSgn(x)+' dB';
/* a question is answered, never acted on (AIS.ask comes with the skills review; the fallback reads the shape of the sentence) */
function amkAsk(s){try{if(typeof AIS.ask==='function')return!!AIS.ask(s)}catch(e){}return/\?\s*$/.test(s)||/^(what|why|how|does|do|did|is|are|was|can|could|should|would|will|which|where)\b/.test(String(s).trim())}
function amkSilent(fn){const pu=pushUndo,to=typeof toast==='function'?toast:null;pushUndo=()=>{};if(to)toast=()=>{};try{return fn()}finally{pushUndo=pu;if(to)toast=to}}
/* ---------- offline listening ---------- */
async function amkRender(sr,b0,b1,only,noMaster,tail){const keep=S.mfx;if(noMaster)S.mfx=[];try{return await renderMix(sr,b0,b1,tail||0,false,only||null,false)}finally{S.mfx=keep}}
function amkCh(buf){const L=buf.getChannelData(0),R=buf.getChannelData(Math.min(1,buf.numberOfChannels-1));return[L,R]}
function amkBq(x,sr,type,f,q){q=q||Math.SQRT1_2;const w=2*Math.PI*Math.min(f,sr*.45)/sr,cs=Math.cos(w),al=Math.sin(w)/(2*q),a0=1+al;let b0,b1,b2;
  if(type==='lp'){b0=(1-cs)/2;b1=1-cs;b2=b0}else if(type==='hp'){b0=(1+cs)/2;b1=-(1+cs);b2=b0}else{b0=al;b1=0;b2=-al}
  b0/=a0;b1/=a0;b2/=a0;const a1=-2*cs/a0,a2=(1-al)/a0,y=new Float32Array(x.length);let x1=0,x2=0,y1=0,y2=0;
  for(let i=0;i<x.length;i++){const v=x[i],o=b0*v+b1*x1+b2*x2-a1*y1-a2*y2;x2=x1;x1=v;y2=y1;y1=o;y[i]=o}return y}
/* Linkwitz-Riley style 24 dB/oct: two Butterworth passes */
const amkLR=(x,sr,t,f)=>amkBq(amkBq(x,sr,t,f),sr,t,f);
function amkMid(L,R){const n=Math.min(L.length,R.length),m=new Float32Array(n);for(let i=0;i<n;i++)m[i]=(L[i]+R[i])*.5;return m}
const amkE=x=>{let a=0;for(let i=0;i<x.length;i++)a+=x[i]*x[i];return a};
/* stereo facts of one buffer: correlation, mono drop, side level, the same below 150 Hz, small-speaker loss, share under 60 Hz */
function amkStereo(buf){const sr=buf.sampleRate,[L,R]=amkCh(buf),n=Math.min(L.length,R.length);let sl=0,sr2=0,lr=0,em=0,es=0;
  for(let i=0;i<n;i++){const a=L[i],b=R[i];sl+=a*a;sr2+=b*b;lr+=a*b;const m=(a+b)*.5,d=(a-b)*.5;em+=m*m;es+=d*d}
  const st=(sl+sr2)/2,LL=amkLR(L,sr,'lp',150),RL=amkLR(R,sr,'lp',150);let lm=0,ls=0;for(let i=0;i<n;i++){const m=(LL[i]+RL[i])*.5,d=(LL[i]-RL[i])*.5;lm+=m*m;ls+=d*d}
  const M=amkMid(L,R),hp=amkE(amkLR(M,sr,'hp',150)),sub=amkE(amkLR(M,sr,'lp',60));
  return{corr:sl>0&&sr2>0?lr/Math.sqrt(sl*sr2):1,drop:st>0?amkDb(em/st):0,side:em>0?amkDb(es/em):-120,sideLow:lm>0?amkDb(ls/lm):-120,phone:em>0?amkDb(hp/em):0,sub:em>0?sub/em:0,e:st/Math.max(1,n),lowE:lm/Math.max(1,n)}}
/* averaged spectra over the sounding frames: stereo power, mid power, side power per bin */
function amkSpec(buf,N){N=N||4096;const sr=buf.sampleRate,[L,R]=amkCh(buf),F=Math.floor(Math.min(L.length,R.length)/N),w=new Float64Array(N);for(let i=0;i<N;i++)w[i]=.5-.5*Math.cos(2*Math.PI*i/(N-1));
  const pS=new Float64Array(N/2),pM=new Float64Array(N/2),pD=new Float64Array(N/2),lr=new Float64Array(N),li=new Float64Array(N),rr=new Float64Array(N),ri=new Float64Array(N);let fa=0;
  for(let f=0;f<F;f++){let e=0;for(let i=0;i<N;i++){const a=L[f*N+i],b=R[f*N+i];e+=a*a+b*b;lr[i]=a*w[i];rr[i]=b*w[i];li[i]=0;ri[i]=0}if(Math.sqrt(e/(2*N))<.0018)continue;fa++;fftIP(lr,li);fftIP(rr,ri);
    for(let k=1;k<N/2;k++){pS[k]+=(lr[k]*lr[k]+li[k]*li[k]+rr[k]*rr[k]+ri[k]*ri[k])/2;const mr=(lr[k]+rr[k])/2,mi=(li[k]+ri[k])/2,dr=(lr[k]-rr[k])/2,di=(li[k]-ri[k])/2;pM[k]+=mr*mr+mi*mi;pD[k]+=dr*dr+di*di}}
  return{sr,N,pS,pM,pD,fa}}
function amkBandSum(P,sp,a,b){let s=0;for(let k=Math.max(1,Math.ceil(a*sp.N/sp.sr));k<Math.min(sp.N/2,b*sp.N/sp.sr);k++)s+=P[k];return s}
/* short-term levels (dB) of a mono signal in blocks of ms */
function amkBlocks(x,sr,ms){const n=Math.max(1,Math.round(sr*ms/1000)),out=[];for(let i=0;i+n<=x.length;i+=n){let a=0;for(let j=i;j<i+n;j++)a+=x[j]*x[j];out.push(amkDb(a/n))}return out}
function amkPct(a,p){if(!a.length)return-120;const s=a.slice().sort((x,y)=>x-y);return s[Math.min(s.length-1,Math.max(0,Math.floor(p*(s.length-1))))]}
/* the bars to listen to for one or two tracks: the loop range when they play there, else the 16 bars where they play together most */
function amkWin(ids,max){max=max||16;const T=ids.map(id=>trkById(id)).filter(Boolean),N=Math.max(1,Math.ceil(songEnd()/4)),cnt=new Array(N).fill(0);
  for(const t of T){const on=new Set();for(const c of t.clips){if(c.mute)continue;for(let b=Math.floor(c.start/4);b<Math.ceil((c.start+c.len)/4-1e-6)&&b<N;b++)on.add(b)}for(const b of on)cnt[b]++}
  if(S.loopRange&&S.loopRange.b>S.loopRange.a){const a=Math.floor(S.loopRange.a/4),b=Math.ceil(S.loopRange.b/4);let all=true;for(let i=a;i<b&&i<N;i++)if(cnt[i]<T.length)all=false;if(all)return{b0:S.loopRange.a,b1:Math.min(S.loopRange.b,S.loopRange.a+max*4),why:'the loop range'}}
  const L=Math.min(max,N);let best=0,bs=-1;for(let i=0;i+L<=N;i++){let s=0;for(let j=i;j<i+L;j++)s+=cnt[j]>=T.length?2:cnt[j];if(s>bs){bs=s;best=i}}
  return{b0:best*4,b1:(best+L)*4,why:'bars '+(best+1)+' to '+(best+L)}}
function amkRole(t){try{return apxRole(t)}catch(e){return'other'}}
function amkPick(id,roles,sel){if(id!=null&&id!==''){const t=aiTrack(id);if(t)return t}const s=S.tracks.find(x=>x.id===selT);if(sel&&s&&roles.includes(amkRole(s)))return s;
  for(const r of roles){const t=S.tracks.find(x=>x.kind!=='group'&&x.kind!=='return'&&!x.mute&&amkRole(x)===r&&x.clips.length);if(t)return t}return null}
function amkEq(t,tag,at){let f=t.fx.find(x=>x.type==='eq'&&x.amk===tag);if(f)return f;f=mkFx('eq');f.amk=tag;f.p.bands.forEach(b=>{b.on=false;b.g=0});if(at==null)t.fx.push(f);else t.fx.splice(at,0,f);return f}
/* ---------- skill 1: kick and bass phase line-up ---------- */
function amkPhaseCore(kb,bb,maxMs){const sr=kb.sampleRate,D=4,sd=sr/D,prep=buf=>{const[L,R]=amkCh(buf),y=amkLR(amkMid(L,R),sr,'lp',150),o=new Float32Array(Math.floor(y.length/D));for(let i=0;i<o.length;i++)o[i]=y[i*D];return o};
  const k=prep(kb),b=prep(bb),n=Math.min(k.length,b.length),env=new Float32Array(n),a=Math.exp(-1/(sd*.03));let e=0,pk=0;for(let i=0;i<n;i++){e=Math.max(Math.abs(k[i]),e*a);env[i]=e;if(e>pk)pk=e}
  const ML=Math.round(maxMs*sd/1000),G=[];for(let i=ML;i<n-ML;i++)if(env[i]>pk*.1)G.push(i);let Ek=0;for(const i of G)Ek+=k[i]*k[i];const lags=[];
  for(let l=-ML;l<=ML;l++){let Eb=0,C=0;for(const i of G){const v=b[i-l];Eb+=v*v;C+=k[i]*v}lags.push({l,ms:l*1000/sd,Eb,C})}
  const sum=(x,s)=>{const p=Ek+x.Eb;return p>0?amkDb((p+2*s*x.C)/p):0},z=lags[ML],base=sum(z,1),flip=sum(z,-1);let nud=z,nf=z;
  for(const x of lags){if(sum(x,1)>sum(nud,1))nud=x;if(sum(x,-1)>sum(nf,-1))nf=x}
  const opts=[{k:'as',flip:false,ms:0,db:base,pen:0},{k:'flip',flip:true,ms:0,db:flip,pen:0},{k:'nudge',flip:false,ms:nud.ms,db:sum(nud,1),pen:.25},{k:'both',flip:true,ms:nf.ms,db:sum(nf,-1),pen:.5}];
  const best=opts.reduce((p,x)=>x.db-x.pen>p.db-p.pen?x:p,opts[0]);return{Ek,G:G.length,sd,corr:Ek>0&&z.Eb>0?z.C/Math.sqrt(Ek*z.Eb):0,opts,best}}
async function amkPhase(o){o=o||{};const K=amkPick(o.kick_id,['kick','drums']),B=amkPick(o.bass_id,['sub','bass']);
  if(!K||!B||K===B)return'I need a kick (or drum kit) track and a bass track that play together. Name them Kick and Bass, or tell me which ones.';
  const W=amkWin([K.id,B.id],8);const kb=await amkRender(24000,W.b0,W.b1,K.id,true),bb=await amkRender(24000,W.b0,W.b1,B.id,true);
  const P=amkPhaseCore(kb,bb,8);if(P.G<200||P.Ek<1e-6)return'The '+K.name+' and '+B.name+' do not hit together in '+W.why+', so there is no low end to line up.';
  let f0=0;try{f0=amxMeasure(kb).low}catch(e){}const nm=x=>x.k==='as'?'as it is':x.k==='flip'?'bass flipped':x.k==='nudge'?'bass '+(x.ms>0?'later':'earlier')+' by '+amkF1(Math.abs(x.ms))+' ms':'flipped and '+(x.ms>0?'later':'earlier')+' by '+amkF1(Math.abs(x.ms))+' ms';
  const gainTxt=g=>g>40?'more than 40 dB':amkSgn(g)+' dB',tbl=P.opts.filter(x=>x.k==='as'||x.k==='flip'||Math.abs(x.ms)>=.05).map(x=>nm(x)+' '+amkSum(x.db)).join(', '),gain=P.best.db-P.opts[0].db,weak=P.opts.reduce((p,x)=>x.db<p.db?x:p);
  AMK.last.phase={K:K.id,B:B.id,P,W,f0};
  let txt='Kick and bass phase ('+W.why+', kick fundamental about '+(f0||'?')+' Hz): where the '+K.name+' hits, the low end below 150 Hz sums '+tbl+' against the two played side by side. Correlation '+amkF1(P.corr)+'.';
  if(gain<1){txt+=' 🟢 They already line up well enough (less than 1 dB to win); nothing to change.';return txt}
  txt+=' 🟡 '+(weak.k==='as'?'As it is they sum weakest: they '+(P.opts[0].db<-12?'cancel':'partly cancel')+'. ':'')+'Best: '+nm(P.best)+' ('+gainTxt(gain)+' more low end on the hits).';
  if(!o.apply)return txt+' Say “line up the kick and bass” and I '+(P.best.flip?'flip the '+B.name+(P.best.ms?' and ':''):'')+(P.best.ms?'nudge it '+amkF1(Math.abs(P.best.ms))+' ms with a Sample Delay':'')+' (one undo).';
  const a0=AI.acts.length;aiPush();if(P.best.flip){B.phase=!B.phase;apxDid(B.name+': polarity '+(B.phase?'flipped':'back to normal'),'At the kick fundamental the two waves pushed against each other; flipped they push together.')}
  if(Math.abs(P.best.ms)>=.05){let f=B.fx.find(x=>x.type==='sdly'&&x.amk==='ph');if(!f){f=mkFx('sdly');f.amk='ph';f.p.u='ms';B.fx.push(f)}f.p.ms=+Math.max(-SDL.MAX,Math.min(SDL.MAX,(+f.p.ms||0)+P.best.ms)).toFixed(2);
    apxDid(B.name+': Sample Delay '+amkSgn(f.p.ms)+' ms','A '+amkF1(Math.abs(P.best.ms))+' ms shift moves the bass cycle under the kick cycle, so the lows add up instead of cancelling.')}
  aiDone();try{syncGraph()}catch(e){}
  /* listen again: the bass with the fix against the same kick */
  let after=null;try{const b2=await amkRender(24000,W.b0,W.b1,B.id,true),Q=amkPhaseCore(kb,b2,1);after=Q.opts[0].db}catch(e){}
  return'Lined up: '+AI.acts.slice(a0).join('; ')+'. The low end on the hits went from '+amkSum(P.opts[0].db)+' to '+(after!=null?amkSum(after):amkSum(P.best.db)+' (expected)')+'.'+apxTeachTail()}
/* ---------- skill 2: mono and translation check ---------- */
async function amkTracks(W,sr,list){const out=[];let i=0;list=list||S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return'&&trkAudible(t,S.tracks.some(x=>x.solo))&&t.clips.some(c=>!c.mute&&c.start<W.b1&&c.start+c.len>W.b0));
  for(const t of list){i++;try{apxProgress('Listening… '+t.name+' ('+i+' of '+list.length+')')}catch(e){}const b=await amkRender(sr,W.b0,W.b1,t.id,true),m=amkStereo(b);if(m.e<1e-9)continue;m.id=t.id;m.name=t.name;m.role=amkRole(t);out.push(m);await new Promise(r=>setTimeout(r,0))}return out}
async function amkMono(o){o=o||{};const W=amxWindow(16),sr=48000;const T=await amkTracks(W,24000);if(!T.length)return'Nothing plays in '+W.why+' yet.';
  try{apxProgress('Listening to the mix in mono…')}catch(e){}const mb=await amkRender(sr,W.b0,W.b1,null,false),mx=amkStereo(mb),sp=amkSpec(mb);
  const bands=AMX_BANDS.map(([nm,a,b])=>({nm,a,b,d:amkDb(amkBandSum(sp.pM,sp,a,b)/Math.max(1e-20,amkBandSum(sp.pS,sp,a,b)))}));
  const [L,R]=amkCh(mb),M=amkMid(L,R),lu=amxLufs(mb),luM=amxLufs({sampleRate:sr,length:M.length,numberOfChannels:2,getChannelData:()=>M}),ph=amxLufs({sampleRate:sr,length:M.length,numberOfChannels:2,getChannelData:(()=>{const h=amkLR(amkLR(M,sr,'hp',150),sr,'lp',12000);return()=>h})()});
  const gone=T.filter(t=>t.drop<-3).sort((a,b)=>a.drop-b.drop),phone=T.filter(t=>['bass','sub'].includes(t.role)&&t.phone<-10).sort((a,b)=>a.phone-b.phone),stereoLow=T.filter(t=>t.lowE>1e-9&&t.sideLow>-15);
  AMK.last.mono={W,T,bands,mx,lu,luM,ph,gone,phone,stereoLow};
  const Lx=['Mono check ('+W.why+'): the mix '+(Math.abs(luM-lu)<.5?'keeps its loudness':'gets '+amkF1(Math.abs(luM-lu))+' LU '+(luM<lu?'quieter':'louder'))+' in mono (correlation '+amkF1(mx.corr)+').'];
  const bl=bands.filter(b=>b.d<-1.5);if(bl.length)Lx.push((bl.some(b=>b.d<-4)?'🟡':'🔵')+' Bands that thin out in mono: '+bl.map(b=>b.nm+' '+amkF1(b.d)+' dB').join(', ')+'.');
  for(const t of gone.slice(0,5))Lx.push((t.drop<-8||t.corr<0?'🔴 ':'🟡 ')+t.name+' loses '+amkF1(-t.drop)+' dB in mono'+(t.corr<0?' (correlation '+amkF1(t.corr)+': its sides are out of phase, it nearly vanishes on a mono speaker)':t.drop<-8?' (it almost disappears)':'')+'.');
  if(stereoLow.length)Lx.push('🟡 Stereo below 150 Hz on '+stereoLow.slice(0,4).map(t=>t.name).join(', ')+': on mono club systems and vinyl the lows should be in the middle.');
  Lx.push('Small speakers (phone or laptop, nothing under about 150 Hz): the mix is '+amkF1(lu-ph)+' LU quieter there.');
  for(const t of phone.slice(0,3))Lx.push('🟡 '+t.name+' loses '+amkF1(-t.phone)+' dB on small speakers'+(t.sub>.5?': it lives only under 60 Hz ('+Math.round(t.sub*100)+'% of its energy), so a phone plays almost nothing of it':'')+'.');
  if(!gone.length&&!stereoLow.length&&!phone.length&&!bl.length)Lx.push('🟢 Nothing disappears in mono and the low end reaches small speakers.');
  const fx=[];if(stereoLow.length)fx.push('“make the lows mono”');if(phone.length)fx.push('“add harmonics to the '+phone[0].name+'”');if(gone.length)fx.push('“stage the stereo width”');if(fx.length)Lx.push('Say '+fx.join(' or ')+' and I fix it.');
  return Lx.join('\n')}
/* the low end (below 150 Hz, mid) and the small-speaker level (above 150 Hz) of one track, as power */
async function amkLowHigh(t,W){const b=await amkRender(24000,W.b0,W.b1,t.id,true),[L,R]=amkCh(b),M=amkMid(L,R),n=Math.max(1,M.length);return{lo:amkE(amkLR(M,24000,'lp',150))/n,hi:amkE(amkLR(M,24000,'hp',150))/n}}
async function amkMonoFix(o){o=o||{};let r=AMK.last.mono;if(!r)await amkMono({}),r=AMK.last.mono;if(!r)return'Nothing plays yet.';const a0=AI.acts.length;aiPush();let n=0;const notes=[];
  if(o.lows!==false&&r.stereoLow.length){S.bmono={on:true,f:120};n++;apxDid('Master: lows in mono below 120 Hz','Below about 120 Hz you cannot hear direction, but stereo lows cancel on mono systems and vinyl.')}
  if(o.harmonics!==false)for(const m of r.phone.filter(x=>!o.track||x.id===o.track.id).slice(0,2)){const t=trkById(m.id);if(!t||t.fx.some(f=>f.amk==='hm'))continue;/* review ASR2: at Saturate's own level the fix made the bass about 7 dB louder (measured on a sine sub). The drive only works on the low band, and
       the output is set by measurement so the low end stays exactly where it was: only the overtones are new. */
    let b0=null;try{b0=await amkLowHigh(t,r.W)}catch(e){}
    const f=mkFx('sat');f.amk='hm';Object.assign(f.p,{d1:10,d2:0,d3:0,mix:50,out:0});t.fx.push(f);n++;let b1=null;
    if(b0&&b0.lo>1e-12)for(let pass=0;pass<3;pass++){try{changed(false)}catch(e){}try{apxProgress('Matching the low end of '+t.name+'…')}catch(e){}try{b1=await amkLowHigh(t,r.W)}catch(e){break}const d=amkDb(b0.lo/Math.max(1e-20,b1.lo));if(Math.abs(d)<.3)break;f.p.out=+Math.max(-24,Math.min(6,(+f.p.out||0)+d)).toFixed(1)}
    if(b0&&b1)notes.push(t.name+': low end '+amkSgn(amkDb(b1.lo/Math.max(1e-20,b0.lo)))+' dB (kept), level above 150 Hz '+amkSgn(amkDb(b1.hi/Math.max(1e-20,b0.hi)))+' dB');
    apxDid(t.name+': Saturate for harmonics (low band 10 %, mix 50 %, output '+amkSgn(+f.p.out||0)+' dB)','Saturation adds overtones at 2x and 3x the bass notes, which phones can play, so the brain hears the low note. The output is set so the low end keeps its measured level: only the overtones are new.')}
  aiDone();try{syncGraph()}catch(e){}AMK.last.mono=null;return n?'Done: '+AI.acts.slice(a0).join('; ')+'.'+(notes.length?' Measured: '+notes.join('; ')+'.':'')+apxTeachTail():'Nothing to fix for mono.'}
/* ---------- skill 4: stereo width staging ---------- */
const AMK_WR={kick:{w:0,c:1},sub:{w:0,c:1},bass:{w:100,c:1,bm:1},snare:{w:80,c:1},vocal:{w:100,c:1},lead:{w:100},drums:{w:100,bm:1},chords:{w:120,bm:1},keys:{w:110,bm:1},pluck:{w:120,bm:1},
  synth:{w:110,bm:1},pad:{w:140,bm:1},hats:{w:100},perc:{w:100},fx:{w:140,bm:1},audio:{w:100},other:{w:100}};
async function amkWidth(o){o=o||{};const W=amxWindow(16),T=await amkTracks(W,24000);if(!T.length)return'Nothing plays in '+W.why+' yet.';const plan=[];
  for(const m of T){const t=trkById(m.id);if(!t)continue;const R=AMK_WR[m.role]||AMK_WR.other,cur=t.width??100;let w=R.w;
    if(m.drop<-3||m.corr<.2)w=Math.min(w,Math.min(cur,80));
    if(m.side<-30&&w>100)w=100;/* a mono source gains nothing from more width: it stays where it is */
    /* review ASR2: Width scales the side signal, so the loss in mono after widening is known before it is done: 10·log10(1 + g²·side/mid).
       Nothing is widened past 2 dB of loss; a track that is already wider than that is left where it is (the warning below handles the bad ones). */
    if(w>100&&m.side>-60){const cap=Math.floor(Math.sqrt((Math.pow(10,.2)-1)/Math.pow(10,m.side/10))*20)*5;if(w>cap)w=Math.max(Math.min(cur,w),Math.min(w,Math.max(100,cap)))}
    const p={id:m.id,name:m.name,role:m.role,cur,w,pan:t.pan||0,pan2:R.c&&(m.role==='kick'||m.role==='sub'||m.role==='bass'||Math.abs(t.pan||0)<.15)?0:t.pan||0,bm:!!R.bm&&m.lowE>1e-9&&m.sideLow>-20&&!(t.bmono&&t.bmono.on),warn:m.drop<-3||m.corr<.2?m:null};plan.push(p)}
  const per=plan.filter(p=>(p.role==='hats'||p.role==='perc')&&Math.abs(p.pan)<.05);if(per.length>=2)per.forEach((p,i)=>p.pan2=(i%2?-1:1)*(.15+.1*Math.floor(i/2)));
  AMK.last.width={W,plan};const ch=plan.filter(p=>p.w!==p.cur||Math.abs(p.pan2-p.pan)>.02||p.bm);
  const Lx=['Stereo width ('+W.why+'): centre = '+plan.filter(p=>AMK_WR[p.role]&&AMK_WR[p.role].c).map(p=>p.name).join(', ')+(plan.some(p=>(AMK_WR[p.role]||{}).w>110)?'; wide = '+plan.filter(p=>(AMK_WR[p.role]||{}).w>110).map(p=>p.name).join(', '):'')+'.'];
  for(const p of plan.filter(p=>p.warn))Lx.push('🟡 '+p.name+' is wide in a way that cancels in mono ('+amkF1(-p.warn.drop)+' dB lost, correlation '+amkF1(p.warn.corr)+'): I would not widen it'+(p.w<p.cur?', and narrow it to '+p.w+'%':'')+'.');
  if(!o.apply){if(!ch.length)return Lx.concat('🟢 Width already staged: nothing to change.').join('\n');
    Lx.push('Plan: '+ch.slice(0,8).map(p=>p.name+(p.w!==p.cur?' width '+p.cur+'→'+p.w+'%':'')+(Math.abs(p.pan2-p.pan)>.02?' pan '+Math.round(p.pan2*100):'')+(p.bm?' lows mono':'')).join('; ')+'. Say “stage the stereo width” to do it (one undo).');return Lx.join('\n')}
  if(!ch.length)return Lx.concat('🟢 Width already staged: nothing to change.').join('\n');const a0=AI.acts.length;aiPush();
  for(const p of ch){const t=trkById(p.id);if(!t)continue;if(p.w!==p.cur){t.width=p.w;apxDid(t.name+' width '+p.w+'%',p.w===0?'A '+p.role+' anchors the middle: one point in the centre hits hardest and survives mono.':p.w<p.cur?'Its sides cancel in mono, so less width keeps it in the mix everywhere.':'Wide supporting parts leave the middle free for the kick, bass and lead.')}
    if(Math.abs(p.pan2-p.pan)>.02){t.pan=+p.pan2.toFixed(2);apxDid(t.name+' pan '+Math.round(p.pan2*100),p.pan2===0?'Lead and low parts belong in the centre.':'Small, opposite pans for percussion open the stereo field without moving the beat off centre.')}
    if(p.bm){t.bmono={on:true,f:120};apxDid(t.name+': lows mono below 120 Hz','Stereo lows waste headroom and cancel on mono systems; the highs keep their width.')}}
  aiDone();try{syncGraph()}catch(e){}AMK.last.width=null;return'Width staged: '+AI.acts.slice(a0).join('; ')+'.'+apxTeachTail()}
/* ---------- skill 3: vocal chain from the measured take ---------- */
function amkLogSpec(sp,f0,f1,step){const out=[];for(let f=f0;f<=f1;f*=Math.pow(2,step)){const a=f*Math.pow(2,-step/2),b=f*Math.pow(2,step/2);let s=0,c=0;for(let k=Math.max(1,Math.floor(a*sp.N/sp.sr));k<=Math.min(sp.N/2-1,Math.ceil(b*sp.N/sp.sr));k++){s+=sp.pS[k];c++}out.push({f,d:amkDb(s/Math.max(1,c)/Math.max(1,sp.fa))})}return out}
function amkVocalPlan(buf,bpm){const sr=buf.sampleRate,sp=amkSpec(buf,4096),[L,R]=amkCh(buf),M=amkMid(L,R),G=amkLogSpec(sp,60,16000,1/24);
  /* pitch region: the strongest 1/24 octave between 80 and 400 Hz */
  let f0=150,best=-999;for(const g of G)if(g.f>=80&&g.f<=400&&g.d>best){best=g.d;f0=g.f}const male=f0<165,hp=Math.round(Math.max(70,Math.min(140,f0*.75)));
  /* resonances: narrow peaks over the one-octave average between 200 Hz and 6 kHz */
  const brd=G.map((g,i)=>{let s=0,c=0;for(let j=Math.max(0,i-12);j<=Math.min(G.length-1,i+12);j++){s+=G[j].d;c++}return s/c}),cand=[];
  /* review ASR2: a sung note and its first harmonics are narrow peaks too, and cutting them cuts the performance. A peak within 4 % of a multiple
     (1 to 8) of the strongest pitch is the voice, not the room or the microphone, and is left alone. */
  const sung=f=>{const k=Math.round(f/f0);return k>=1&&k<=8&&Math.abs(f/(k*f0)-1)<.04};
  G.forEach((g,i)=>{if(g.f<200||g.f>6000||i<1||i>=G.length-1||sung(g.f))return;const x=g.d-brd[i];if(x>4&&g.d>=G[i-1].d&&g.d>=G[i+1].d)cand.push({f:g.f,x})});cand.sort((a,b)=>b.x-a.x);const res=[];for(const c of cand){if(res.every(r=>Math.abs(Math.log2(r.f/c.f))>.5))res.push(c);if(res.length>=2)break}
  const band=(a,b)=>amkDb(amkBandSum(sp.pS,sp,a,b)/Math.max(1,sp.fa)/Math.max(1,(b-a)*sp.N/sp.sr)),body=band(200,1000),mud=band(250,500),mid=band(1000,2500),pres=band(3000,5000),air=band(10000,16000),sib=band(5000,10000);
  let sf=6500,sv=-999;for(const g of G)if(g.f>=4500&&g.f<=10000&&g.d>sv){sv=g.d;sf=g.f}
  const H=amkLR(M,sr,'hp',Math.min(4500,sf*.75)),sb=amkBlocks(H,sr,5).filter(x=>x>-80),fb=amkBlocks(M,sr,10),act=fb.filter(x=>x>amkPct(fb,.98)-30&&x>-70),slow=amkBlocks(M,sr,300).filter(x=>x>-60);
  const sibDb=amkDb(amkBandSum(sp.pS,sp,5000,10000)/Math.max(1e-20,amkBandSum(sp.pS,sp,1000,4000)));
  return{f0:Math.round(f0),male,hp,res,body,mud,mid,pres,air,sib,sf:Math.round(sf),sibDb,sibThr:Math.max(-50,Math.min(-10,Math.round(amkPct(sb,.99)-6))),pk:amkPct(act,.98),med:amkPct(slow,.5),lufs:amxLufs(buf)}}
function amkRet(name,type,p,tag,owner){let r=S.tracks.find(x=>x.kind==='return'&&x.amkv===owner+'|'+tag);if(r){const f=r.fx.find(x=>x.type===type);if(f)Object.assign(f.p,p);return r}
  r=amkSilent(()=>retNew(type));r.name=name;r.amkv=owner+'|'+tag;if(r.fx[0]){Object.assign(r.fx[0].p,p);r.fx[0].amk='v'}return r}
async function amkVocal(o){o=o||{};/* review ASR2: a vocal track, or the selected track (never a synth lead that happens to be first) */
  const selV=S.tracks.find(x=>x.id===selT),t=amkPick(o.track_id,['vocal'],true)||(selV&&selV.kind!=='group'&&selV.kind!=='return'&&selV.clips.length&&!['kick','sub','bass','drums','hats','snare','perc'].includes(amkRole(selV))?selV:null);
  if(!t)return'I need a vocal track: name it Vocal, or select the track with the voice and ask again.';
  const W=amkWin([t.id],16);
  /* measure the take as it is, without an older assistant chain */
  const old=t.fx.filter(f=>f.amk==='v');old.forEach(f=>f.on=false);let buf;try{buf=await amkRender(48000,W.b0,W.b1,t.id,true)}finally{old.forEach(f=>f.on=true)}
  const V=amkVocalPlan(buf,S.bpm);if(V.lufs<-60)return t.name+' is silent in '+W.why+'.';
  aiPush();t.fx=t.fx.filter(f=>f.amk!=='v');
  /* 1 clean-up EQ: high pass under the voice, the two strongest narrow resonances, mud */
  const e1=mkFx('eq');e1.amk='v';e1.p.bands.forEach(b=>{b.on=false;b.g=0});const B=e1.p.bands;B[0].t='highpass';B[0].f=V.hp;B[0].sl=24;B[0].on=true;
  V.res.forEach((r,i)=>{const b=B[2+i];b.t='peaking';b.f=Math.round(r.f);b.g=-+Math.min(4,Math.max(2,r.x-1)).toFixed(1);b.q=5;b.on=true});
  if(V.mud-V.mid>3){const b=B[4];b.t='peaking';b.f=350;b.g=-2;b.q=1;b.on=true}
  /* 2 de-esser on the measured sibilance */
  const ds=mkFx('deess');ds.amk='v';Object.assign(ds.p,{freq:Math.max(4000,Math.min(11000,V.sf)),q:1.5,thr:V.sibThr,ratio:4,range:V.sibDb>-12?10:5,att:1,rel:60,out:0,mode:'split'});
  /* 3 and 4: fast peak compressor, then a slow levelling one */
  const c1=mkFx('comp');c1.amk='v';Object.assign(c1.p,{threshold:Math.round(Math.max(-40,Math.min(-6,V.pk-8))),ratio:4,attack:3,release:60,knee:3,rms:0,makeup:0,mix:100});
  const c2=mkFx('comp');c2.amk='v';Object.assign(c2.p,{threshold:Math.round(Math.max(-40,Math.min(-6,V.med-1))),ratio:2,attack:15,release:250,knee:6,rms:80,makeup:0,mix:100});
  /* 5 presence and air, and the level match at its output */
  const e2=mkFx('eq');e2.amk='v';e2.p.bands.forEach(b=>{b.on=false;b.g=0});const P=e2.p.bands,lift=V.pres<V.mid-4?3:V.pres<V.mid-1?2:1;P[3].t='peaking';P[3].f=V.male?3500:4500;P[3].g=lift;P[3].q=.8;P[3].on=true;
  if(V.air<V.pres-18){P[5].t='highshelf';P[5].f=12000;P[5].g=1.5;P[5].on=true}
  t.fx.push(e1,ds,c1);
  /* review ASR2: the second compressor hears what the first one puts out (its own gain included), so its threshold comes from that level, measured */
  try{changed(false);try{apxProgress('Listening after the first compressor…')}catch(e){}const bm=await amkRender(24000,W.b0,W.b1,t.id,true),[l2,r2]=amkCh(bm),sl=amkBlocks(amkMid(l2,r2),24000,300).filter(x=>x>-60);if(sl.length)c2.p.threshold=Math.round(Math.max(-40,Math.min(-6,amkPct(sl,.5)-1)))}catch(e){}
  t.fx.push(c2,e2);
  apxDid(t.name+': high pass '+V.hp+' Hz'+(V.res.length?', cuts at '+V.res.map(r=>apxHz(r.f)).join(' and '):''),'The voice sits around '+V.f0+' Hz, so nothing useful is under '+V.hp+' Hz; '+(V.res.length?'narrow peaks '+V.res.map(r=>amkF1(r.x)+' dB').join(' and ')+' above their surroundings, away from the sung notes and their harmonics, ring out (room or mic); a narrow cut takes them down. Switch each cut off and on by ear: the peak that looks biggest is not always the one that hurts.':'the take has no ringing peaks to cut.'));
  apxDid('De-esser at '+apxHz(ds.p.freq)+', threshold '+ds.p.thr+' dB','The esses peak at '+apxHz(V.sf)+' ('+amkF1(V.sibDb)+' dB against the 1-4 kHz body); the threshold sits 6 dB under the loudest esses so only they are turned down.');
  apxDid('Compressor 1: 4:1, 3 ms, threshold '+c1.p.threshold+' dB','A fast compressor catches the peaks first (about 4 to 6 dB on the loudest syllables)...');
  apxDid('Compressor 2: 2:1, slow, threshold '+c2.p.threshold+' dB','...then a slow 2:1 one evens out whole phrases; two gentle stages sound more natural than one hard one.');
  apxDid('Presence +'+lift+' dB at '+apxHz(P[3].f)+(P[5].on?', air +1.5 dB':''),'Presence measured '+amkF1(V.pres-V.mid)+' dB against the mids; a lift around '+apxHz(P[3].f)+' brings the words forward.');
  /* sends: a dotted-eighth delay that ducks while the voice sings, and a short plate */
  if(o.sends!==false){const beat=60/S.bpm,dt=+Math.max(.05,Math.min(2,beat*.75)).toFixed(3);
    const dr=amkRet(t.name+' delay','tdelay',{time:dt,feedback:28,mix:100,lowcut:300,highcut:6000,drive:10,wow:10},'dly',t.id);
    if(!dr.fx.some(f=>f.type==='duck')){const d=mkFx('duck');d.amk='v';Object.assign(d.p,{amt:60,th:-32,gain:0,at:5,hd:40,rl:300,cv:0,la:0,ff:120,fo:'all',ls:false});d.p.src=t.id;dr.fx.push(d)}
    const rv=amkRet(t.name+' reverb','hall',{mode:'plate',decay:+Math.max(1.2,Math.min(2.6,beat*3.6)).toFixed(1),pdl:Math.round(Math.max(15,Math.min(80,beat*1000/8))),lowcut:250,damp:7000,duck:35,mix:100,width:110},'rev',t.id);
    t.sends=t.sends||{};t.sends[dr.id]=t.sends[dr.id]||.18;t.sends[rv.id]=t.sends[rv.id]||.2;
    apxDid('Sends: '+dr.name+' (dotted 1/8, '+Math.round(dt*1000)+' ms, ducked) and '+rv.name+' (plate, '+rv.fx[0].p.decay+' s)','The delay ducks while the voice sings and blooms in the gaps, so the words stay clear; a plate with '+rv.fx[0].p.pdl+' ms pre-delay keeps the reverb behind the voice.')}
  aiDone();try{syncGraph()}catch(e){}
  /* level match: the chain on and off at the same loudness, so the A/B is fair */
  let got=V.lufs;for(let pass=0;pass<3;pass++){try{apxProgress('Matching the level of the chain…')}catch(e){}const b2=await amkRender(48000,W.b0,W.b1,t.id,true);got=amxLufs(b2);const d=V.lufs-got;if(Math.abs(d)<.3)break;e2.p.out=+Math.max(-12,Math.min(12,(+e2.p.out||0)+d)).toFixed(1);try{changed(false);syncGraph()}catch(e){}}
  AMK.last.vocal={tid:t.id,on:true};
  return'Vocal chain on '+t.name+' from the measured take ('+(V.male?'lower':'higher')+' voice around '+V.f0+' Hz): high pass '+V.hp+' Hz'+(V.res.length?', '+V.res.length+' resonance cut'+(V.res.length>1?'s':''):'')+', de-esser at '+apxHz(ds.p.freq)+', two compressors, presence +'+lift+' dB'+(o.sends!==false?', ducked delay and plate sends':'')+'. Level-matched within '+amkF1(Math.abs(V.lufs-got))+' LU, so “vocal chain off” and “vocal chain on” compare fairly.'+apxTeachTail()}
function amkVocalAB(on){const L=AMK.last.vocal,t=L&&trkById(L.tid)||S.tracks.find(x=>x.fx.some(f=>f.amk==='v'));if(!t)return'There is no assistant vocal chain yet. Say “build a vocal chain”.';
  t.fx.forEach(f=>{if(f.amk==='v')f.on=on});changed(false);try{syncGraph()}catch(e){}try{renderFx()}catch(e){}if(L)L.on=on;return'Vocal chain '+(on?'on':'off')+' on '+t.name+' (same loudness both ways; the sends stay).'}
/* ---------- skill 5: automation rides on a vocal or lead ---------- */
function amkRdp(P,tol){if(P.length<3)return P.slice();const keep=new Uint8Array(P.length);keep[0]=keep[P.length-1]=1;const st=[[0,P.length-1]];
  while(st.length){const[a,b]=st.pop();let md=0,mi=-1;for(let i=a+1;i<b;i++){const u=(P[i].b-P[a].b)/Math.max(1e-9,P[b].b-P[a].b),y=P[a].db+(P[b].db-P[a].db)*u,d=Math.abs(P[i].db-y);if(d>md){md=d;mi=i}}if(md>tol&&mi>0){keep[mi]=1;st.push([a,mi],[mi,b])}}
  return P.filter((_,i)=>keep[i])}
async function amkRides(o){o=o||{};const t=amkPick(o.track_id,['vocal','lead'],true);if(!t)return'I need a vocal or lead track: select it and ask again.';
  const cl=t.clips.filter(c=>!c.mute);if(!cl.length)return t.name+' has no clips.';const amt=Math.max(0,Math.min(100,o.amount!=null?+o.amount:70))/100,rng=Math.max(1,Math.min(12,o.range_db!=null?+o.range_db:6));
  const b0=Math.min(...cl.map(c=>c.start)),b1=Math.min(Math.max(...cl.map(c=>c.start+c.len)),b0+256),sr=24000;
  /* review ASR2: a clip's Volume dots act before the track's devices (measured: -12 dB on the clip gives -1.6 LU after a hard compressor), so the
     ride is read from the performance before them; the spread before and after is still measured as it is heard, with the devices. */
  const dyn=t.fx.filter(f=>f.on!==false&&!(FXDEF[f.type]&&FXDEF[f.type].midi));let buf,wet=null;dyn.forEach(f=>f.on=false);try{buf=await amkRender(sr,b0,b1,t.id,true)}finally{dyn.forEach(f=>f.on=true)}
  if(dyn.length)try{wet=await amkRender(sr,b0,b1,t.id,true)}catch(e){}
  const[L,R]=amkCh(buf),K=kFilter(amkMid(L,R),sr);
  /* momentary loudness (400 ms) every 100 ms */
  const hop=Math.round(sr*.1),win=Math.round(sr*.4),fr=[];for(let i=0;i+win<=K.length;i+=hop){let a=0;for(let j=i;j<i+win;j++)a+=K[j]*K[j];fr.push({s:(i+win/2)/sr,l:-.691+amkDb(a/win)})}
  const act=fr.filter(x=>x.l>-55),tgt=o.target_lufs!=null?+o.target_lufs:amkPct(act.map(x=>x.l),.5);if(act.length<6)return t.name+' barely plays in bars '+amkBar(b0)+' to '+amkBar(b1)+'; there is nothing to ride.';
  let spread0=amkPct(act.map(x=>x.l),.9)-amkPct(act.map(x=>x.l),.1);
  if(wet)try{const Kw=kFilter(amkMid(...amkCh(wet)),sr),fw=[];for(let i=0;i+win<=Kw.length;i+=hop){let x=0;for(let j=i;j<i+win;j++)x+=Kw[j]*Kw[j];const l=-.691+amkDb(x/win);if(l>-55)fw.push(l)}if(fw.length>5)spread0=amkPct(fw,.9)-amkPct(fw,.1)}catch(e){}
  /* the ride: towards the target, never boosting breaths or gaps, smoothed both ways (no lag) */
  let g=fr.map(x=>x.l>-55&&x.l>tgt-14?Math.max(-rng,Math.min(rng,(tgt-x.l)*amt)):null);let last=0;g=g.map(v=>v==null?last*.7:(last=v));
  const a=.55;for(let i=1;i<g.length;i++)g[i]=g[i-1]+(g[i]-g[i-1])*a;for(let i=g.length-2;i>=0;i--)g[i]=g[i+1]+(g[i]-g[i+1])*a;
  /* a Volume dot can lift at most +2.5 dB (1.0 against 0.75): a bigger boost moves into the track Gain and every dot comes down the same */
  const top=Math.max(...g),lift=top>2.4?+(top-2.4).toFixed(1):0;if(lift)g=g.map(v=>v-lift);
  const P=fr.map((x,i)=>({b:beatOf(secOf(b0)+x.s),db:+g[i].toFixed(2)}));aiPush();let dots=0;if(lift){t.trim=Math.min(24,+((t.trim||0)+lift).toFixed(1));apxDid(t.name+' Gain '+amkSgn(lift)+' dB','A Volume dot lifts at most 2.5 dB, so the rest of the boost goes into the Gain and the dots ride down from there.')}
  for(const c of cl){const e=c.start+c.len,Q=P.filter(p=>p.b>=c.start&&p.b<=e);if(Q.length<2)continue;const S2=amkRdp(Q,.5),old=c.env&&c.env.vol&&c.env.vol.length?c.env.vol.slice():null,dbAt=b=>{let i=1;while(i<S2.length&&S2[i].b<b)i++;if(i>=S2.length)return S2[S2.length-1].db;const p=S2[i-1],q=S2[i];return p.db+(q.db-p.db)*(b-p.b)/Math.max(1e-9,q.b-p.b)};
    const pts=S2.map(p=>({b:+(p.b-c.start).toFixed(4),v:(old?envAt(old,p.b-c.start,.75):.75)*Math.pow(10,p.db/40)}));if(old)for(const q of old)if(!pts.some(p=>Math.abs(p.b-q.b)<.05))pts.push({b:q.b,v:q.v*Math.pow(10,dbAt(c.start+q.b)/40)});
    pts.sort((x,y)=>x.b-y.b);if(pts[0].b>.01)pts.unshift({b:0,v:pts[0].v});if(pts[pts.length-1].b<c.len-.01)pts.push({b:c.len,v:pts[pts.length-1].v});
    c.env=c.env||{};c.env.vol=pts.map(p=>({b:Math.max(0,Math.min(c.len,p.b)),v:+clamp(p.v,0,1).toFixed(4)}));c.envShow='vol';dots+=c.env.vol.length}
  t.lanes=t.lanes||[];if(!t.lanes.includes('vol'))t.lanes.push('vol');
  const mx=Math.max(...g)+lift,mn=Math.min(...g)+lift;apxDid(t.name+': rides '+amkSgn(mn)+' to '+amkSgn(mx)+' dB, '+dots+' Volume dots','Short-term loudness moved '+amkF1(spread0)+' LU between quiet and loud phrases; rides towards the median ('+amkF1(tgt)+' LUFS) at '+Math.round(amt*100)+'% keep every word at a similar level before the compressor has to (the dots act before the track\'s devices).');
  aiDone();let spread1=null;try{const b2=await amkRender(sr,b0,b1,t.id,true),K2=kFilter(amkMid(...amkCh(b2)),sr),f2=[];for(let i=0;i+win<=K2.length;i+=hop){let x=0;for(let j=i;j<i+win;j++)x+=K2[j]*K2[j];const l=-.691+amkDb(x/win);if(l>-55)f2.push(l)}spread1=amkPct(f2,.9)-amkPct(f2,.1)}catch(e){}
  return'Rode '+t.name+' (bars '+amkBar(b0)+' to '+amkBar(b1)+'): '+dots+' dots on its Volume lane, '+amkSgn(mn)+' to '+amkSgn(mx)+' dB at '+Math.round(amt*100)+'%. Quiet-to-loud spread '+amkF1(spread0)+' LU'+(spread1!=null?' → '+amkF1(spread1)+' LU':'')+'. Every dot is yours to drag; one undo takes them all back.'+apxTeachTail()}
/* ---------- skill 6: export check before bouncing ---------- */
const AMK_PLAT=[['Spotify',-14,-1,'up'],['Apple Music',-16,-1,'up'],['YouTube',-14,-1,'down'],['Tidal',-14,-1,'down'],['Amazon Music',-14,-2,'down'],['Deezer',-15,-1,'down'],['SoundCloud',null,-1,'none'],['Club / DJ',null,-.3,'none']];
function amkTp(ch,sr){let sp=0;const bl=1024,cand=[];for(const a of ch)for(let i=0;i<a.length;i+=bl){let m=0;for(let j=i;j<Math.min(a.length,i+bl);j++){const v=Math.abs(a[j]);if(v>m)m=v}if(m>sp)sp=m;cand.push([m,a,i])}
  cand.sort((x,y)=>y[0]-x[0]);let tp=sp;for(const[m,a,i]of cand.slice(0,48)){if(m<sp*.5)break;try{tp=Math.max(tp,NI_truePeak(a,i,Math.min(a.length,i+bl)))}catch(e){}}return{sp,tp}}
async function amkExport(o){o=o||{};const q=id=>document.getElementById(id),tail=q('exTail')?+q('exTail').value||0:2,lim=q('exLim')?!!q('exLim').checked:false,norm=q('exNorm')?q('exNorm').value:'off',bits=q('exBit')?+q('exBit').value:24,dith=q('exDit')?q('exDit').value:'tpdf';
  const b1=loopEnd(),sr=48000;if(songEnd()<=0)return'The song is empty; there is nothing to export.';try{apxProgress('Rendering the export to check it…')}catch(e){}
  const buf=b1>32&&typeof renderMixChunked==='function'?await renderMixChunked(sr,0,b1,tail,lim,null,()=>{},false):await renderMix(sr,0,b1,tail,lim,null,false);
  const{ch}=postProc(buf,32,'off',norm,lim),[L,R]=ch,n=L.length,fb={sampleRate:sr,length:n,numberOfChannels:2,getChannelData:c=>ch[c?1:0]};try{apxProgress('Measuring true peak and loudness…')}catch(e){}
  const{sp,tp}=amkTp(ch,sr),lu=amxLufs(fb);let st=-70;{const w=sr*3,h=sr;for(let i=0;i+w<=n;i+=h){const sub={sampleRate:sr,length:w,numberOfChannels:2,getChannelData:c=>ch[c?1:0].subarray(i,i+w)};const v=amxLufs(sub);if(v>st)st=v}}
  let dl=0,dr=0;for(let i=0;i<n;i++){dl+=L[i];dr+=R[i]}dl/=n;dr/=n;const dc=Math.max(Math.abs(dl),Math.abs(dr));
  const th=Math.pow(10,-60/20),first=(()=>{for(let i=0;i<n;i++)if(Math.abs(L[i])>th||Math.abs(R[i])>th)return i;return n})(),lastI=(()=>{for(let i=n-1;i>=0;i--)if(Math.abs(L[i])>th||Math.abs(R[i])>th)return i;return-1})();
  const e1=Math.round(sr*.001),headMax=Math.max(...[L,R].map(a=>{let m=0;for(let i=0;i<Math.min(n,e1);i++)m=Math.max(m,Math.abs(a[i]));return m})),tailMax=Math.max(...[L,R].map(a=>{let m=0;for(let i=Math.max(0,n-e1);i<n;i++)m=Math.max(m,Math.abs(a[i]));return m}));
  const tq=Math.round(sr*.25),tailRms=amkDb([L,R].reduce((s,a)=>{let x=0;for(let i=Math.max(0,n-tq);i<n;i++)x+=a[i]*a[i];return s+x},0)/(2*tq));
  let clips=0,run=0;for(const a of ch){run=0;for(let i=0;i<n;i++){if(Math.abs(a[i])>=.999){if(++run===3)clips++}else run=0}}
  const gaps=[];{const w=Math.round(sr*.05),lim2=Math.pow(10,-70/20);let s0=-1;for(let i=first;i<lastI;i+=w){let m=0;for(let j=i;j<Math.min(lastI,i+w);j++)m=Math.max(m,Math.abs(L[j]),Math.abs(R[j]));if(m<lim2){if(s0<0)s0=i}else{if(s0>=0&&(i-s0)/sr>=2)gaps.push([s0/sr,i/sr]);s0=-1}}}
  const R2={lu,st,spDb:20*Math.log10(Math.max(1e-9,sp)),tpDb:20*Math.log10(Math.max(1e-9,tp)),dc,dcDb:20*Math.log10(Math.max(1e-9,dc)),lead:first/sr,trail:(n-1-lastI)/sr,headMax,tailMax,tailRms,clips,gaps,tail,lim,bits,dith,secs:n/sr};AMK.last.exp=R2;
  const L0=1,Lx=['Export check ('+Math.floor(R2.secs/60)+':'+String(Math.round(R2.secs%60)).padStart(2,'0')+' at '+sr/1000+' kHz, as the Export window is set: tail '+tail+' s, safety limiter '+(lim?'on':'off')+'): '+amkF1(lu)+' LUFS integrated, loudest 3 s '+amkF1(st)+' LUFS, sample peak '+amkF1(R2.spDb)+' dBFS, true peak '+amkF1(R2.tpDb)+' dBTP.'];
  if(R2.tpDb>-1)Lx.push((R2.tpDb>0?'🔴':'🟡')+' True peak '+amkF1(R2.tpDb)+' dBTP: above -1 dBTP, MP3 and AAC versions on streaming services can distort.');
  if(clips)Lx.push('🔴 '+clips+' places hit full scale (clipping).');
  if(R2.headMax>.02&&R2.lead<.001)Lx.push('🟡 Click at the start: sound begins at full level on the very first sample (no fade-in).');
  if(R2.tailMax>.003)Lx.push('🔴 Click at the end: the file stops while sound is still playing ('+amkF1(20*Math.log10(R2.tailMax))+' dBFS at the last sample). Use a longer Tail or let the song end.');
  else if(R2.tailRms>-50)Lx.push('🟡 The tail is cut short: the last 250 ms still sound at '+amkF1(R2.tailRms)+' dBFS. A longer Tail lets the reverb ring out.');
  if(R2.lead>.5)Lx.push('🟡 '+amkF1(R2.lead)+' s of silence at the start.');if(R2.trail>tail+1.5)Lx.push('🔵 '+amkF1(R2.trail)+' s of silence at the end.');
  for(const g of gaps.slice(0,3))Lx.push('🔵 Silent from '+amkF1(g[0])+' s to '+amkF1(g[1])+' s (bar '+amkBar(beatOf(g[0]))+' to '+amkBar(beatOf(g[1]))+'): check it is meant.');
  if(R2.dcDb>-60)Lx.push('🟡 DC offset '+amkF1(R2.dcDb)+' dBFS: the wave is pushed off centre, which wastes headroom and thumps at cuts.');
  if(bits<=16&&dith==='off')Lx.push('🟡 16-bit without dither: quiet fades will get grainy. Turn dither on.');
  const probs=Lx.length-L0;
  const pl=AMK_PLAT.map(([nm,t,c,how])=>{if(t==null)return nm+': plays as it is';const d=t-lu;if(d<-.5)return nm+': turns it down '+amkF1(-d)+' dB';if(d>.5)return nm+': '+(how==='up'?'turns it up '+amkF1(Math.min(d,Math.max(0,c-R2.tpDb)))+' dB'+(c-R2.tpDb<d?' (peaks limit it)':''):'plays it '+amkF1(d)+' dB quieter than louder songs');return nm+': about right'});
  Lx.push('Per platform (about): '+pl.join('; ')+'.');
  if(lu>-14&&R2.tpDb>-2&&R2.tpDb<=-1)Lx.push('🔵 Louder than -14 LUFS: Spotify asks for -2 dBTP on masters this loud, because its lossy versions overshoot more.');
  const tp2=AMK_PLAT.filter(p=>R2.tpDb>p[2]).map(p=>p[0]);if(tp2.length&&R2.tpDb<=-1)Lx.push('🔵 Above '+tp2.join(', ')+'\'s peak limit.');
  if(!probs)Lx.splice(1,0,'🟢 No clicks, no silence, no DC offset, no clipping: ready to bounce.');
  const fx=[];if(R2.tpDb>-1||clips)fx.push('limit the true peak');if(R2.tailMax>.003||R2.tailRms>-50)fx.push('lengthen the tail');if(R2.dcDb>-60)fx.push('remove the DC offset');if(bits<=16&&dith==='off')fx.push('turn on dither');if(fx.length)Lx.push('Say “fix the export” and I '+fx.join(', ')+'.');
  return Lx.join('\n')}
function amkExportFix(){const R2=AMK.last.exp;if(!R2)return'Run the export check first: say “export check”.';const q=id=>document.getElementById(id),done=[];aiPush();
  if(R2.tpDb>-1||R2.clips){const li=(S.mfx||[]).filter(f=>f.type==='limit'&&f.on).pop();if(li){li.p.ceil=Math.min(+li.p.ceil||-.3,-1);li.p.tp=true;done.push('master Limiter ceiling '+li.p.ceil+' dB with true peak')}
    else if(q('exLim')&&!q('exLim').checked){q('exLim').checked=true;q('exLim').dispatchEvent(new Event('change'));done.push('the Export safety limiter (−1 dBTP) on')}}
  if((R2.tailMax>.003||R2.tailRms>-50)&&q('exTail')){const o=[...q('exTail').options].map(x=>+x.value).find(v=>v>R2.tail);if(o!=null){q('exTail').value=String(o);q('exTail').dispatchEvent(new Event('change'));done.push('Tail '+o+' s')}}
  if(R2.dcDb>-60){S.mfx=S.mfx||[];const f=amkEq({fx:S.mfx},'dc',0);const b=f.p.bands[0];b.t='highpass';b.f=20;b.sl=12;b.on=true;done.push('a 20 Hz high pass on the master for the DC offset')}
  if(R2.bits<=16&&R2.dith==='off'&&q('exDit')){q('exDit').value='tpdf';q('exDit').dispatchEvent(new Event('change'));done.push('dither on')}
  aiDone();try{syncGraph()}catch(e){}AMK.last.exp=null;if(!done.length)return'Nothing to fix: the export check found no problems I can fix here.';for(const d of done)aiLog(d);
  return'Fixed for the export: '+done.join('; ')+'. Say “export check” to measure again.'}
/* ---------- the built-in rules ---------- */
/* the track a sentence names (longest name first), and one plain width move on it: no measurement, one undo */
function amkNamed(s){return S.tracks.filter(t=>t.kind!=='return'&&t.name&&t.name.length>1&&new RegExp('\\b'+amkLow(t.name).replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+'\\b').test(s)).sort((a,b)=>b.name.length-a.name.length)[0]||null}
function amkWidthOne(t,w,why){const cur=t.width??100;w=Math.max(0,Math.min(200,Math.round(w/5)*5));if(w===cur)return t.name+' is already at width '+cur+' %.';aiPush();t.width=w;apxDid(t.name+' width '+cur+' → '+w+' %',why);aiDone();try{changed(false);syncGraph()}catch(e){}try{renderHeaders()}catch(e){}
  return t.name+': width '+cur+' → '+w+' %'+(w===0?' (mono)':'')+'.'+(w>cur&&w>100?' Wider also means more is lost when the mix is folded to mono: say “mono check” to measure it.':'')+apxTeachTail()}
function amkRule(q){if(!AMK.on)return null;const s=amkLow(q).trim();if(!s)return null;const ask=amkAsk(s),act=v=>!ask&&v;
  const kb=/\b(kick|bd)\b/.test(s)&&/\b(bass|808|sub)\b/.test(s)||/\blow end\b/.test(s);
  if(kb&&/\b(phase|polarity|line(d)? ?up|align|cancel|in phase|out of phase|flip|nudge)\b/.test(s))return amkPhase({apply:act(/\b(fix|line ?up|align|correct|flip|nudge|sort out|make)\b/.test(s)&&!/\b(check|test|measure|analy[sz]e|is|are)\b/.test(s))});
  if(/\b(vocal|vox)\b/.test(s)&&/\bchain\b/.test(s)&&/\b(off|bypass|dry)\b/.test(s))return amkVocalAB(false);
  if(/\b(vocal|vox)\b/.test(s)&&/\bchain\b/.test(s)&&/\bon\b/.test(s)&&!/\b(build|make|set up)\b/.test(s)&&AMK.last.vocal)return amkVocalAB(true);
  /* review ASR2: a ride cymbal is not a volume ride */
  const rideW=/\b(ride|rides|riding)\b/.test(s)&&!(/\bcymbal|\bride (pattern|bell|hit|sound|sample)|\bdrums?\b|\bhats?\b|\bbeat\b|\bgroove\b/.test(s)||/\b(add|put|write|program|play)\b.*\bride\b/.test(s)&&!/\b(vocal|vox|voice|lead|volume|level)\b/.test(s));
  if(rideW||/\bgain rid/.test(s)||/\b(even out|level out|smooth out)\b.*\b(vocal|vox|lead)/.test(s)||/\bvocal automation\b/.test(s)){if(ask)return'I can ride the vocal or lead: I measure its short-term loudness and write Volume dots towards the median, at 70% by default and at most ±6 dB. Say “ride the vocal” (or “ride the lead at 50%”).';
    const am=(s.match(/(\d{1,3})\s*%/)||[])[1],rg=(s.match(/(\d{1,2})\s*db/)||[])[1];return amkRides({track_id:/\blead\b/.test(s)&&!/\bvocal/.test(s)?(S.tracks.find(t=>amkRole(t)==='lead')||{}).id:null,amount:am!=null?+am:null,range_db:rg!=null?+rg:null})}
  if(/\b(vocal|vox|voice)\b/.test(s)&&(/\bchain\b/.test(s)||/\b(mix|process|treat|set up|build|polish)\b.*\b(vocal|vox|voice)/.test(s)||/\bde-?ess/.test(s))){if(ask)return'I can build a vocal chain from the measured take: high pass, resonance cuts, de-esser, two compressors, presence lift, and ducked delay and plate sends, level-matched so you can switch it off and on fairly. Say “build a vocal chain”.';return amkVocal({sends:!/\bno sends?\b/.test(s)})}
  if(/\bexport\b|\bbounc|\brender(ing)?\b/.test(s)&&/\b(check|ready|before|safe|problems?|ok)\b/.test(s)||/\btrue.?peak\b/.test(s)&&/\b(check|what|how)\b/.test(s)||/\b(loudness|lufs)\b.*\b(platforms?|spotify|apple music|youtube|tidal|streaming)\b/.test(s)&&!/\bmaster\b/.test(s)){if(/\bfix\b/.test(s)&&!ask)return amkExportFix();return amkExport({})}
  if(/\bfix (the )?export\b/.test(s)&&!ask)return amkExportFix();
  /* review ASR2: one named track asked to be mono, wider or narrower is simply set; nothing is measured */
  const nm=amkNamed(s),wEq=/\b(eq|cut|bell|band|notch|shelf|reverb|delay|echo|filter|chorus|hz|khz|pulse|q)\b/.test(s);
  if(nm&&!ask&&/\bmono\b/.test(s)&&/\b(make|set|put|sum|turn|switch|keep|fold)\b/.test(s)&&!/\b(check|test|synth|mode|voice)\b/.test(s)&&!/\b(lows?|low end) (in |to )?mono\b/.test(s))return amkWidthOne(nm,0,'A mono track sits in the centre and sounds the same on every speaker.');
  if(nm&&!ask&&!wEq&&!/\bmono\b/.test(s)&&!/\bmake (a|an|me)\b/.test(s)&&(/\b(widen|wider|narrow(er)?)\b/.test(s)||/\b(wide|width)\b/.test(s)&&/\b(make|set|put|turn)\b/.test(s))){const pc=(s.match(/(\d{1,3})\s*%/)||[])[1],cur=nm.width??100;
    return amkWidthOne(nm,pc!=null?+pc:/\bnarrow/.test(s)?cur-30:cur<100?100:cur+20,/\bnarrow/.test(s)?'Less width moves a part towards the centre and makes it safer in mono.':'More width takes a supporting part out of the middle.')}
  if(/\b(make|put|keep|set) (the )?(lows?|low end|bass(es)?|sub) (in )?mono\b|\bmono (the )?(lows?|low end)\b/.test(s)&&!ask)return amkMonoFix({harmonics:false});
  if(/\badd harmonics\b|\bharmonics (to|on)\b/.test(s)&&!ask){const nm=S.tracks.filter(t=>t.kind!=='return'&&t.name.length>1&&s.includes(amkLow(t.name))).sort((a,b)=>b.name.length-a.name.length)[0];return amkMonoFix({lows:false,track:nm||null})}
  /* review ASR2: "a narrow cut at 300 Hz" and "a wide reverb" are not about the stereo field */
  if(!wEq&&(/\b(width|stereo (image|field|staging|spread|width)|widen|wider|narrower)\b/.test(s)||/\b(wide|narrow)\b/.test(s)&&/\b(stereo|mix|sounds?|too|check)\b/.test(s))&&!/\bmono\b/.test(s)&&!/\bmake (a|an|me)\b/.test(s)){
    const doIt=act(/\b(stage|set( up)?|fix|do|apply|sort|organi[sz]e|place)\b/.test(s)&&!/\b(check|analy[sz]e|look|how)\b/.test(s));return amkWidth({apply:doIt})}
  /* review ASR2: the mono check is a measurement of the whole mix, so it needs to be asked for ("mono check", "how does it sound in mono", "does the mix
     translate"); "translate this" or "a mono synth" is not that */
  if((/\bmono\b/.test(s)&&(/\b(check|test|compat\w*|fold\w*|collaps\w*|how|sounds?|listen|hear|fix)\b/.test(s)||/\bin mono\b/.test(s)||/^mono\??$/.test(s))||/\btranslat\w*/.test(s)&&/\b(mix|song|track|master|speakers?|phones?|systems?|well|car|club)\b/.test(s)||/\b(small|phone|laptop|tiny|car) speakers?\b|\bon (a )?phone\b/.test(s))&&!/\bmono (synth|mode|sum (the )?track)\b/.test(s)){if(/\bfix\b/.test(s)&&!ask)return amkMonoFix({});return amkMono({})}
  return null}
/* ---------- register right after the sidechain skill (it keeps the front), ahead of the older ones, so “check my mix in mono” is not taken by the mix check ---------- */
if(typeof AIS==='object'&&AIS&&AIS.add&&AMK.on){
 AIS.add({id:'amk',title:'Measured mixing checks',chips:ctx=>ctx==='pr'?[]:['Kick and bass phase','Mono check','Build a vocal chain','Stereo width check','Ride the vocal','Export check'],
  match:s=>/phase|polarity|line.?up|align|mono|translat|speaker|phone|width|wide|widen|narrow|harmonic|vocal|vox|ride|export|bounce|true.?peak|lufs/i.test(s),run:amkRule,
  sys:()=>'Measured checks: check_kick_bass_phase measures polarity and timing of kick and bass at the fundamental (apply:true flips or nudges the bass); mono_check folds the mix to mono and reports what disappears and what small speakers lose; mono_fix makes the master lows mono and adds harmonics to a sub-only bass; stereo_width plans centre/wide/lows-mono staging, never widens past 2 dB of loss in mono, leaves deliberate pans, and warns about tracks that cancel in mono (apply:true does it); vocal_chain builds a measured, level-matched vocal chain with ducked delay and plate sends; ride_track writes Volume automation rides on a vocal or lead from short-term loudness; export_check renders the export and reports true peak, loudness per platform, clicks at start and end, silence and DC offset; export_fix fixes what it can. Checks only measure; act only when the user asks for the change.',
  tools:[
   {name:'check_kick_bass_phase',description:'Render kick and bass alone where they play together and measure the low end (<150 Hz) at the kick hits for: as is, bass flipped, bass nudged (±8 ms), both. Report the sum in dB for each. apply:true flips the bass polarity and/or adds a Sample Delay to the bass, whichever sums strongest (one undo). Optional kick_id, bass_id.',inputSchema:{type:'object',properties:{apply:{type:'boolean'},kick_id:{type:'string'},bass_id:{type:'string'}}},run:i=>amkPhase(i||{})},
   {name:'mono_check',description:'Fold the mix to mono and report the loudness change, bands that thin out, tracks that lose level or vanish (with correlation), stereo lows, and what a small speaker (nothing under 150 Hz) loses, including basses that live only under 60 Hz. Measures only.',inputSchema:{type:'object',properties:{}},run:()=>amkMono({})},
   {name:'mono_fix',description:'After mono_check: lows mono below 120 Hz on the master (lows:true) and Saturate on sub-only basses for harmonics (harmonics:true). Only when asked.',inputSchema:{type:'object',properties:{lows:{type:'boolean'},harmonics:{type:'boolean'}}},run:i=>amkMonoFix(i||{})},
   {name:'stereo_width',description:'Measure each track\'s width and mono safety, plan width staging (kick/sub/bass/snare/vocal centre, chords/keys/plucks a little wide, pads and fx wide, lows mono below 120 Hz, small opposite pans for percussion) and warn about wide tracks that cancel in mono. apply:true sets it (one undo).',inputSchema:{type:'object',properties:{apply:{type:'boolean'}}},run:i=>amkWidth(i||{})},
   {name:'vocal_chain',description:'Measure the vocal take (pitch region, resonances, sibilance frequency and level, peak and phrase levels, presence) and build: Pro EQ (high pass, resonance cuts, mud), De-Esser, fast 4:1 compressor, slow 2:1 compressor, Pro EQ presence/air with a level-matched output, plus a ducked dotted-1/8 delay return and a plate reverb return with sends. track_id optional (selected or vocal). sends:false skips the returns. on:true/false only switches an existing chain (A/B).',inputSchema:{type:'object',properties:{track_id:{type:'string'},sends:{type:'boolean'},on:{type:'boolean'}}},run:i=>i&&i.on!=null?amkVocalAB(!!i.on):amkVocal(i||{})},
   {name:'ride_track',description:'Automation rides: measure 400 ms loudness of a vocal or lead every 100 ms and write Volume dots on its clips towards the median (or target_lufs), amount 0-100 (default 70), range_db max change (default 6), smoothed, simplified to 0.5 dB, combined with any existing volume automation. Editable afterwards.',inputSchema:{type:'object',properties:{track_id:{type:'string'},amount:{type:'number'},range_db:{type:'number'},target_lufs:{type:'number'}}},run:i=>amkRides(i||{})},
   {name:'export_check',description:'Render the whole song as the Export window is set (tail, safety limiter, normalize) at 48 kHz and report integrated and loudest 3 s loudness, sample and true peak, what Spotify, Apple Music, YouTube, Tidal, Amazon, Deezer, SoundCloud and clubs do with it, clipping, clicks at start and end, cut tails, silence at start, end and inside, DC offset, 16-bit without dither. Measures only.',inputSchema:{type:'object',properties:{}},run:()=>amkExport({})},
   {name:'export_fix',description:'After export_check: master limiter ceiling to -1 dBTP (or the Export safety limiter on), a longer Tail, a 20 Hz master high pass for DC offset, dither on for 16-bit. Only when asked.',inputSchema:{type:'object',properties:{}},run:()=>amkExportFix()}]});
 {const i=AIS.list.findIndex(x=>x.id==='amk');if(i>0){const[x]=AIS.list.splice(i,1);const g=AIS.list.findIndex(y=>y.id==='asg');AIS.list.splice(g>=0?g+1:0,0,x)}}
}
/* the console (task AXC) groups chips by name: ours go under Mix with a technical sub-line */
if(typeof axcKnown==='function'){const _k=axcKnown;axcKnown=function(){const o=_k.apply(this,arguments)||{};return Object.assign(o,{
  'kick and bass phase':['Mix','Polarity and timing at the kick fundamental (<150 Hz): as is, flipped, nudged up to ±8 ms'],
  'mono check':['Mix','Fold to mono: bands and tracks that drop, correlation, small-speaker loss under 150 Hz'],
  'build a vocal chain':['Mix','From the take: HPF, resonance cuts, de-esser, 4:1 + 2:1 comps, presence, ducked delay + plate, level-matched'],
  'stereo width check':['Mix','Width and mono safety per track; plan: centre, wide, lows mono below 120 Hz'],
  'ride the vocal':['Mix','400 ms loudness every 100 ms to Volume dots toward the median, 70%, at most ±6 dB'],
  'export check':['Mix','Render as Export is set: true peak, LUFS per platform, clicks, silence, DC offset']})}}
Object.assign(AMK_HOOKS,{phase:amkPhase,phaseCore:amkPhaseCore,mono:amkMono,monoFix:amkMonoFix,width:amkWidth,vocal:amkVocal,vocalAB:amkVocalAB,vocalPlan:amkVocalPlan,rides:amkRides,exportCheck:amkExport,exportFix:amkExportFix,rule:amkRule,stereo:amkStereo});
/* ===== end task AMK ===== */
