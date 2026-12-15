/* ===== task CPE (13 Dec 2026): Pitch Editor for audio clips. Ilja: an audio clip device "with all the features that we would need",
   pitch editor included, "all integrated intuitively". A clip device (CDV_HOOKS.device) after the Audio Clip device: the clip's sung or
   played notes as blobs over the waveform (found with Convert to MIDI's analysis, a2mCore, in a worker). Drag a blob up or down to retune
   it (whole semitones, Alt = free), double-click to split it, Join, Snap to scale (the piano roll's key), Flatten drift, Vibrato amount,
   Formant and Gain per note. Stored in c.cd.pe; RENDERED ONCE through CDV_HOOKS.stage('pitchEdit') in its own worker with a
   pitch-synchronous shifter (PSOLA, keeps the voice's formants, formant shift per note), so nothing runs while the song plays and
   421Thalamus plays the same copy. Untouched notes stay sample-identical. Off: UI.cpeX=false. Docs: docs/clip-devices.md (Pitch Editor). ===== */
const CPE={w:null,seq:0,cb:new Map(),an:new Map(),job:new Map(),sel:new Set(),cid:null,v:null,src:null,box:null,busy:null,win:null,tab:null};
const CPEP={thr:38,ap:.3,lo:28,hi:100};
function cpeOn(){return typeof UI!=='object'||UI.cpeX!==false}
function cpeP(c){const d=cdvP(c);return d&&d.pe&&d.pe.on!==false&&cpeOn()?d.pe:null}
function cpeEd(n){return !!(n.d||n.dr||(n.vb!=null&&n.vb!==1)||n.fm||n.g||n.t||(n.k!=null&&n.k!==1)||cpeHasPl(n))}
/* v1.494 (task CPT2): a note can also move in time (n.t, seconds) and stretch (n.k, length factor), and carry a drawn pitch line
   (n.pl: points spread evenly over the note, semitones from the note's own pitch, null = not drawn) */
function cpeHasPl(n){return !!(n.pl&&n.pl.some(v=>v!=null))}
function cpeTX(n,t){return n.s+(+n.t||0)+(t-n.s)*(n.k||1)}
function cpeTI(n,x){return n.s+(x-n.s-(+n.t||0))/(n.k||1)}
function cpeShift(c){const d=c.cd||{};return(+d.st||0)+(+d.ct||0)/100}
/* the part of the audio (before the clip devices) the clip plays, with a little room on both sides */
function cpeReg(c,B){const n=B.buf.length,sr=B.buf.sampleRate,f=B.full>0?n/B.full:0,s0=Math.max(0,Math.floor(c.off*f-.25*sr)),s1=Math.min(n,Math.ceil((c.off+c.len)*f+.25*sr));return{s0,s1,k:cdvBid(B.buf)+':'+s0+':'+s1}}
/* ---------- worker: Convert to MIDI's analysis + the shifter ---------- */
function cpeWorker(){if(CPE.w)return CPE.w;const code=fftIP.toString()+'\n'+a2mCore.toString()+'\n'+cpeWOff.toString()+'\n'+cpeWRender.toString()+'\nonmessage=e=>{const d=e.data;try{if(d.op==="an"){const r=a2mCore(d.x,d.sr);const o={F:r.F,H:r.H,W:r.W,f0:r.f0,ap:r.ap,rms:r.rms,flux:r.flux};postMessage({id:d.id,out:o},[o.f0.buffer,o.ap.buffer,o.rms.buffer,o.flux.buffer])}else{const out=cpeWRender(d.chs,d.sr,d);postMessage({id:d.id,out},out.map(a=>a.buffer))}}catch(err){postMessage({id:d.id,err:String(err&&err.message||err)})}};';
  CPE.w=new Worker(URL.createObjectURL(new Blob([code],{type:'text/javascript'})));CPE.w.onmessage=e=>{const d=e.data,f=CPE.cb.get(d.id);if(!f)return;CPE.cb.delete(d.id);f(d)};
  CPE.w.onerror=e=>{for(const f of CPE.cb.values())f({err:e.message||'pitch editor worker failed'});CPE.cb.clear();CPE.w=null};return CPE.w}
function cpeCall(op,o,tr){return new Promise((res,rej)=>{const id=++CPE.seq;CPE.cb.set(id,d=>d.err?rej(new Error(d.err)):res(d.out));cpeWorker().postMessage({...o,id,op},tr||[])})}
/* target minus sung pitch for one note's frames (fa..fb): slow part (drift) and fast part (vibrato) of the sung line, Melodyne-style */
function cpeWOff(cv,fa,fb,R,n,out){const vb=n.vb==null?1:+n.vb,dr=+n.dr||0,d=+n.d||0,P=n.pl&&n.pl.length>1?n.pl:null,nP=P?P.length-1:0,sp=Math.max(1,fb-fa);for(let f=fa;f<=fb;f++){const v=cv[f];if(!(v===v)){out[f-fa]=NaN;continue}
  if(P){const u=(f-fa)/sp*nP,i=Math.min(nP,Math.floor(u)),w=u-i,a=P[i],b=P[Math.min(nP,i+1)],q=a!=null&&b!=null?a+(b-a)*w:a!=null&&w<.5?a:b!=null&&w>=.5?b:null;if(q!=null){out[f-fa]=n.p+d+q-v;continue}}
  let s=0,k=0;
  for(let j=Math.max(fa,f-R),J=Math.min(fb,f+R);j<=J;j++){const u=cv[j];if(u===u){s+=u;k++}}const sl=s/k;out[f-fa]=n.p+d+(1-dr)*(sl-n.p)+vb*(v-sl)-v}}
/* the render: only around changed notes; pitch-synchronous overlap-add (grains of two periods at the sung pitch marks, laid down at the
   new period; formant = each grain read faster or slower). Where nothing changes the grains sit on their own marks, which gives the
   input back exactly. Gain per note on top. chs are changed in place. */
function cpeWRender(chs,sr,o){const N=chs[0].length,C=chs.length,cv=o.cv,F=cv.length,hop=o.hop,o0=o.o0,R=Math.max(1,Math.round(.075*sr/hop));
  const off=new Float32Array(F),fq=new Float32Array(F),gd=new Float32Array(F),tmp=new Float32Array(F),B=[];
  for(const n of o.n){const fa=Math.max(0,Math.ceil((n.a-o0)/hop)),fb=Math.min(F-1,Math.floor((n.b-o0)/hop));if(fb<fa)continue;const tg=new Float32Array(fb-fa+1);cpeWOff(cv,fa,fb,R,n,tg);
    for(let f=fa;f<=fb;f++){const t=tg[f-fa];off[f]=t===t?t:(+n.d||0);fq[f]=+n.fm||0;gd[f]=+n.g||0}B.push([Math.max(0,Math.floor(n.a-.06*sr)),Math.min(N,Math.ceil(n.b+.06*sr))])}
  const r2=Math.max(1,Math.round(.012*sr/hop));for(const A of[off,fq,gd]){tmp.set(A);for(let f=0;f<F;f++){let a=0,k=0;for(let j=Math.max(0,f-r2),J=Math.min(F-1,f+r2);j<=J;j++){a+=tmp[j];k++}A[f]=a/k}}
  /* timing (v1.494): o.tm = [[source, output], ...] sample anchors (note starts/ends), identity at both ends; output -> source is linear between them */
  const TD=[],TS=[];if(o.tm&&o.tm.length>2){for(const q of o.tm){TS.push(q[0]);TD.push(q[1])}
    for(let a=1;a<TD.length-1;a++){if(Math.abs(TS[a]-TD[a])<=.5)continue;let b=a;while(b+1<TD.length-1&&Math.abs(TS[b+1]-TD[b+1])>.5)b++;B.push([Math.max(0,Math.floor(TS[a-1]-.02*sr)),Math.min(N,Math.ceil(TS[b+1]+.02*sr)),1]);a=b}}
  const srcOf=(y,j)=>{while(j+1<TD.length-1&&y>=TD[j+1])j++;while(j>0&&y<TD[j])j--;const d=TD[j+1]-TD[j];return[TS[j]+(d>0?(y-TD[j])*(TS[j+1]-TS[j])/d:0),j]};
  B.sort((a,b)=>a[0]-b[0]);const M=[];for(const b of B){const l=M[M.length-1];if(l&&b[0]<=l[1]+.1*sr){l[1]=Math.max(l[1],b[1]);l[2]=l[2]||b[2]}else M.push(b.slice())}
  const at=(A,s)=>{const fr=(s-o0)/hop;if(fr<=0)return A[0];if(fr>=F-1)return A[F-1];const k=Math.floor(fr),u=fr-k;return A[k]+(A[k+1]-A[k])*u};
  const cvAt=s=>{const fr=(s-o0)/hop;const k=Math.max(0,Math.min(F-1,Math.floor(fr))),a=cv[k],b=cv[Math.min(F-1,k+1)],u=Math.max(0,Math.min(1,fr-k));if(a===a&&b===b)return a+(b-a)*u;return a===a?a:b};
  for(const[b0,b1,tw]of M){const L=b1-b0;if(L<64)continue;let mo=0,mq=0;for(let s=b0;s<b1;s+=hop>>1){mo=Math.max(mo,Math.abs(at(off,s)));mq=Math.max(mq,Math.abs(at(fq,s)))}
    const SP=new Float64Array(L);if(tw){let j=0;for(let i=0;i<L;i++){const r=srcOf(b0+i,j);SP[i]=r[0]-b0;j=r[1]}}else for(let i=0;i<L;i++)SP[i]=i;
    const gain=new Float32Array(L);for(let i=0;i<L;i++)gain[i]=Math.pow(10,at(gd,b0+SP[i])/20);
    if(!tw&&mo<1e-3&&mq<1e-3){for(const a of chs)for(let i=0;i<L;i++)a[b0+i]*=gain[i];continue}
    const m=new Float32Array(L);for(const a of chs)for(let i=0;i<L;i++)m[i]+=a[b0+i];
    const mk=[];let t=0,pv=false;while(t<L){const v=cvAt(b0+t);
      if(v===v){const T=Math.max(16,sr/(440*Math.pow(2,(v-69)/12)));let p=Math.round(t);const lo=Math.max(0,Math.round(t-T*(pv?.25:0))),hi=Math.min(L-1,Math.round(t+T*(pv?.25:1)));let bv=-1e9;for(let i=lo;i<=hi;i++)if(m[i]>bv){bv=m[i];p=i}
        if(pv&&p<mk[mk.length-1].t+T*.6)p=Math.round(t);mk.push({t:p,T,v:1});pv=true;t=p+T}
      else{const T=Math.round(sr*.005);mk.push({t:Math.round(t),T,v:0});pv=false;t+=T}}
    const acc=chs.map(()=>new Float32Array(L)),ws=new Float32Array(L);let ts=0,i=0,last=-1e9;
    while(ts<L&&mk.length){const sp=SP[Math.min(L-1,Math.round(ts))];while(i+1<mk.length&&Math.abs(mk[i+1].t-sp)<=Math.abs(mk[i].t-sp))i++;const K=mk[i],T=K.T,os=K.v?at(off,b0+sp):0,q=Math.pow(2,at(fq,b0+sp)/12);
      const still=!tw&&Math.abs(os)<1e-3&&Math.abs(q-1)<1e-4;let tc,Ts;
      if(still){if(K.t<=last){if(i+1<mk.length){i++;ts=mk[i].t;continue}break}tc=K.t;Ts=(i+1<mk.length?mk[i+1].t:L)-ts;if(Ts<=0)Ts=1}else{tc=Math.round(ts);Ts=Math.max(8,T/Math.pow(2,os/12))}
      const Lw=Math.max(8,Math.round((still?T:T/q))),qq=still?1:q;
      for(let j=-Lw;j<=Lw;j++){const y=tc+j;if(y<0||y>=L)continue;const xp=b0+K.t+j*qq,k=Math.floor(xp);if(k<0||k+1>=N)continue;const u=xp-k,w=.5+.5*Math.cos(Math.PI*j/Lw);ws[y]+=w;
        for(let ch=0;ch<C;ch++){const a=chs[ch];acc[ch][y]+=w*(a[k]+(a[k+1]-a[k])*u)}}
      last=tc;ts+=Ts}
    const xf=Math.min(L>>2,Math.round(sr*.005));
    for(let ch=0;ch<C;ch++){const a=chs[ch],y=acc[ch];for(let i=0;i<L;i++){const w=ws[i];const v=w>=.35?y[i]/w:y[i]/.35+a[b0+i]*(1-w/.35);const e=i<xf?i/xf:i>=L-xf?(L-1-i)/xf:1;a[b0+i]=(a[b0+i]*(1-e)+v*e)*gain[i]}}}
  return chs}
/* ---------- analysis on the page side: pitch line + notes ---------- */
async function cpeAnalyse(c,B){const g=cpeReg(c,B),k=g.k;const A0=CPE.an.get(k);if(A0)return A0;let P=CPE.job.get(k);if(P)return P;
  P=(async()=>{const sr=B.buf.sampleRate,dec=sr>50000?2:1,n=Math.max(1,Math.floor((g.s1-g.s0)/dec)),x=new Float32Array(n),C=B.buf.numberOfChannels,chs=[];for(let i=0;i<C;i++)chs.push(B.buf.getChannelData(i));
    for(let i=0;i<n;i++){let v=0;for(let d=0;d<dec;d++){const q=g.s0+i*dec+d;for(const a of chs)v+=a[q]||0}x[i]=v/(dec*C)}
    const r=await cpeCall('an',{x,sr:sr/dec},[x.buffer]);const A=cpeCurve(r,g.s0,dec,sr);CPE.an.set(k,A);if(CPE.an.size>12)CPE.an.delete(CPE.an.keys().next().value);return A})();
  CPE.job.set(k,P);P.finally(()=>CPE.job.delete(k)).catch(()=>{});return P}
function cpeCurve(r,s0,dec,sr){const F=r.F,m=new Float32Array(F).fill(NaN);let rmax=-200;for(let f=0;f<F;f++)if(r.rms[f]>rmax)rmax=r.rms[f];const thr=Math.max(-58,rmax-CPEP.thr);
  for(let f=0;f<F;f++){const h=r.f0[f];if(r.rms[f]>thr&&r.ap[f]<CPEP.ap&&h>30){const v=69+12*Math.log2(h/440);if(v>=CPEP.lo&&v<=CPEP.hi)m[f]=v}}
  const cv=new Float32Array(F).fill(NaN);for(let f=0;f<F;f++){if(!(m[f]===m[f]))continue;const w=[];for(let k=-2;k<=2;k++){const v=m[f+k];if(v!==undefined&&v===v)w.push(v)}w.sort((a,b)=>a-b);cv[f]=w[w.length>>1]}
  for(let f=1;f<F;f++){if(!(cv[f]===cv[f]))continue;let ref=NaN;for(let k=1;k<12&&!(ref===ref);k++){if(f-k>=0&&cv[f-k]===cv[f-k])ref=cv[f-k]}if(ref===ref){const d=cv[f]-ref;if(Math.abs(Math.abs(d)-12)<.6)cv[f]-=Math.sign(d)*12}}
  for(let f=0;f<F;){if(!(cv[f]===cv[f])){f++;continue}let e=f;while(e<F&&cv[e]===cv[e])e++;if(e-f<3)for(let k=f;k<e;k++)cv[k]=NaN;f=e}
  const hop=r.H*dec;return{s0,dec,sr,H:r.H,W:r.W,F,cv,rms:r.rms,fl:r.flux,rmax,hop,o0:s0+r.W/2*dec}}
const cpeT=(A,f)=>(A.o0+f*A.hop)/A.sr;
function cpeMed(A,s,e){const a=Math.max(0,Math.ceil((s*A.sr-A.o0)/A.hop)),b=Math.min(A.F-1,Math.floor((e*A.sr-A.o0)/A.hop)),w=[];for(let f=a;f<=b;f++){const v=A.cv[f];if(v===v)w.push(v)}if(!w.length)return NaN;w.sort((x,y)=>x-y);return w[w.length>>1]}
/* notes: voiced runs, split where the slow pitch line settles on another semitone or where a new note is struck */
function cpeSeg(A){const cv=A.cv,F=A.F,R=Math.max(1,Math.round(.07*A.sr/A.hop)),sl=new Float32Array(F).fill(NaN),out=[];
  for(let f=0;f<F;f++){if(!(cv[f]===cv[f]))continue;let s=0,k=0;for(let j=Math.max(0,f-R);j<=Math.min(F-1,f+R);j++){const u=cv[j];if(u===u){s+=u;k++}}sl[f]=s/k}
  let cur=null,gap=0,far=0,farAt=0;const end=f=>{if(cur){cur.b=f;out.push(cur);cur=null}};
  for(let f=0;f<F;f++){const v=sl[f];if(!(v===v)){if(cur&&++gap>3)end(f-gap);continue}gap=0;
    if(!cur){cur={a:f,L:Math.round(v)};far=0;continue}if(f-cur.a===3)cur.L=Math.round(v);
    if(Math.abs(v-cur.L)>.7){if(!far)farAt=f;if(++far>=5){end(farAt-1);cur={a:farAt,L:Math.round(v)};far=0;continue}}else far=0;
    const fl=A.fl;if(f-cur.a>10&&fl[f]>.4&&fl[f]>fl[f-1]&&f>=3&&A.rms[f]-A.rms[f-3]>4){end(f-1);cur={a:f,L:Math.round(v)};far=0}}
  if(cur)end(F-1);const h=A.hop/A.sr/2;
  return out.filter(n=>cpeT(A,n.b)-cpeT(A,n.a)>=.05).map(n=>{const s=cpeT(A,n.a)-h,e=cpeT(A,n.b)+h;return{s:+s.toFixed(4),e:+e.toFixed(4),p:+cpeMed(A,s,e).toFixed(3)}}).filter(n=>n.p===n.p)}
/* find (or find again) the notes; edits move over to the new note that overlaps them most */
async function cpeFind(c,again){const B=cdvBase(c);if(!B)return;const d=c.cd=c.cd||{};const pe=d.pe=d.pe||{on:true,n:[]};CPE.busy=c.id;cpeStatus();
  try{const A=await cpeAnalyse(c,B);const N=cpeSeg(A);if(again&&pe.n.length){for(const n of N){let best=null,bo=0;for(const o of pe.n){const ov=Math.min(n.e,o.e)-Math.max(n.s,o.s);if(ov>bo){bo=ov;best=o}}
      if(best&&bo>.5*(n.e-n.s)&&cpeEd(best)){for(const k of['dr','vb','fm','g','t','k','pl'])if(best[k]!=null)n[k]=best[k];if(best.d)n.d=+(best.p+best.d-n.p).toFixed(3)}}}
    pe.n=N;pe.f=1;CPE.sel.clear();CPE.v=null;changed(false);if(!N.length)toast('No sung or played notes found in this clip (the Pitch Editor works on one voice or instrument at a time).')}
  catch(e){console.warn('task CPE',e);toast('Could not find the notes: '+(e&&e.message||e))}
  finally{CPE.busy=null;if(CDV.shown===c.id)renderFx()}}
/* ---------- the render stage ---------- */
CDV_HOOKS.stage('pitchEdit',{order:25,active:c=>{const pe=cpeP(c);return !!pe&&pe.n.some(cpeEd)},
  key:c=>JSON.stringify(c.cd.pe.n.filter(cpeEd).map(n=>[n.s,n.e,+(n.p||0).toFixed(3),+(+n.d||0).toFixed(3),n.dr||0,n.vb==null?1:n.vb,n.fm||0,n.g||0,+(+n.t||0).toFixed(4),n.k||1,cpeHasPl(n)?n.pl:0])),
  run:async(chs,sr,c,x)=>{const A=await cpeAnalyse(c,x.base),sh=cpeShift(c),rt=chs[0].length/x.base.buf.length;
    const cv=new Float32Array(A.F);for(let f=0;f<A.F;f++)cv[f]=A.cv[f]+sh;
    const n=c.cd.pe.n.filter(cpeEd).map(q=>({a:q.s*sr*rt,b:q.e*sr*rt,p:q.p+sh,d:+q.d||0,dr:+q.dr||0,vb:q.vb==null?1:+q.vb,fm:+q.fm||0,g:+q.g||0,pl:cpeHasPl(q)?q.pl:null}));
    const tm=cpeTm(c.cd.pe.n,sr*rt,chs[0].length);
    return cpeCall('r',{chs,sr,cv,hop:A.hop*rt,o0:A.o0*rt,n,tm},[...chs.map(a=>a.buffer),cv.buffer])}});
/* note starts/ends as [source, output] sample anchors for the render's time map (null when no note moved in time) */
function cpeTm(L,f,N){if(!L.some(n=>n.t||(n.k!=null&&n.k!==1)))return null;const o=[[0,0]];for(const n of[...L].sort((a,b)=>a.s-b.s)){o.push([n.s*f,cpeTX(n,n.s)*f]);o.push([n.e*f,cpeTX(n,n.e)*f])}o.push([N,N]);
  const q=f/44100;for(let i=1;i<o.length;i++){if(o[i][0]<o[i-1][0]+q)o[i][0]=o[i-1][0]+q;if(o[i][1]<o[i-1][1]+q)o[i][1]=o[i-1][1]+q}return o}
/* ---------- the device ---------- */
const CPETABS=[['note','Note'],['correct','Correct']];
const CPEPRE=[['Natural',{d:0,dr:0,vb:1}],['Gentle tune',{snap:.5,dr:.3}],['Tight tune',{snap:1,dr:.8,vb:.7}],['Robot',{snap:1,dr:1,vb:0}],['Wide vibrato',{vb:1.6}],['Reset every note',{d:0,dr:0,vb:1,fm:0,g:0,t:0,k:1,pl:null}]];
const CPENM=['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'];
function cpeKey(pe){const r=pe&&pe.key!=null?+pe.key:typeof PR==='object'?PR.root|0:0,s=pe&&pe.sc?pe.sc:typeof PR==='object'&&PR.scale&&PR.scale!=='none'?PR.scale:'chromatic';return{r,s,iv:s==='chromatic'?null:(SCALES[s]||null)}}
function cpeIn(K,m){return !K.iv||K.iv.includes(((Math.round(m)-K.r)%12+12)%12)}
function cpeSnapP(K,m){let best=Math.round(m),bd=99;for(let d=-3;d<=3;d++){const q=Math.round(m)+d;if(cpeIn(K,q)&&Math.abs(q-m)<bd){bd=Math.abs(q-m);best=q}}return best}
function cpeSelN(pe){const L=pe.n.filter(n=>CPE.sel.has(n));return L.length?L:pe.n}
function cpeApply(pe,o,L){const K=cpeKey(pe);for(const n of L||cpeSelN(pe)){if(o.snap!=null){const q=cpeSnapP(K,n.p+(+n.d||0));n.d=+((q-n.p)*o.snap).toFixed(3)}for(const k of['d','dr','vb','fm','g','t','k'])if(o[k]!=null)n[k]=o[k];if(n.vb===1)delete n.vb;if(n.k===1)delete n.k;if(n.t===0)delete n.t;if(o.pl===null)delete n.pl}}
function cpeStatus(){const el=fxin.querySelector('.cpedev .cpest');if(!el)return;const f=CDV.shown&&findClip(CDV.shown);if(!f)return;const pe=cpeP(f.c);
  el.textContent=CPE.busy===f.c.id?'finding the notes…':!pe?'':(pe.n.length+' notes'+(pe.n.some(cpeEd)?' · '+pe.n.filter(cpeEd).length+' changed':'')+(cdvBusy(f.c)?' · rendering…':''))}
CDV_HOOKS.device('cpe',{
  html(t,c){if(!cpeOn())return'';const pe=cpeP(c);if(CPE.cid!==c.id){CPE.cid=c.id;CPE.sel.clear();CPE.v=null}
    if(!pe||!pe.f)return`<div class="dev cpedev cpeoff" data-d="cpe" style="--c:${t.color}"><div class="devh"><span>Pitch Editor</span><em class="cpest">${CPE.busy===c.id?'finding the notes…':''}</em></div><div class="devb"><p class="cdvnote">Shows the notes of a voice or a solo instrument as blobs you can drag to retune, with drift, vibrato, formant and gain per note.</p><button class="tdbtn" data-cpea="find"${CPE.busy===c.id?' disabled':''}>Find the notes</button></div></div>`;
    const tab=CPETABS.find(x=>x[0]===UI.cpeTab)?UI.cpeTab:'note',L=cpeSelN(pe),n0=L[0]||{},sel=pe.n.filter(n=>CPE.sel.has(n)).length,K=cpeKey(pe);
    const kn=(id,l,sp,g,s)=>ctl('kn','fx:cpe:'+id,l,sp,g,v=>{const P=cpeP(c);if(!P)return;s(v,cpeSelN(P));changed(false);cpePaint()});
    const each=(k,f)=>(v,L)=>{for(const n of L){n[k]=f(v);if(k==='vb'&&n.vb===1)delete n.vb}};
    let pane;if(tab==='note')pane=`<p class="cdvnote cpehint">${sel?sel+' note'+(sel===1?'':'s')+' selected':'No note selected: the knobs change every note'}. Drag a note up or down (Alt = free), double-click to split, drag on empty space to select.</p><div class="fxk">${kn('d','Pitch',specD([-12,12,0,'f1']),()=>+n0.d||0,each('d',v=>Math.abs(v)<.02?0:+v.toFixed(2)))}${kn('dr','Drift',specD([0,1,0,'x']),()=>+n0.dr||0,each('dr',v=>+v.toFixed(2)))}${kn('vb','Vibrato',specD([0,2,1,'x']),()=>n0.vb==null?1:+n0.vb,each('vb',v=>+v.toFixed(2)))}${kn('fm','Formant',specD([-12,12,0,'f1']),()=>+n0.fm||0,each('fm',v=>Math.abs(v)<.05?0:+v.toFixed(1)))}${kn('g','Gain',specD([-24,12,0,'dB']),()=>+n0.g||0,each('g',v=>Math.abs(v)<.05?0:+v.toFixed(1)))}</div>`;
    else pane=`<div class="cdvtgs"><label class="cdvlb">Key <select data-cpek>${CPENM.map((m,i)=>`<option value="${i}"${i===K.r?' selected':''}>${m}</option>`).join('')}</select></label><label class="cdvlb">Scale <select data-cpes>${['chromatic',...Object.keys(SCALES).filter(s=>s!=='none')].map(s=>`<option${s===K.s?' selected':''}>${s}</option>`).join('')}</select></label>${pe.key==null&&!pe.sc?'<span class="cdvlb">(from the piano roll)</span>':''}</div>
      <div class="fxk">${ctl('kn','fx:cpe:amt','Amount',specD([0,1,1,'x']),()=>UI.cpeAmt??1,v=>{UI.cpeAmt=+v.toFixed(2);saveUI()})}</div>
      <div class="cdvtgs"><button class="tdbtn" data-cpea="snap" title="Moves each note to the nearest note of the key, by the Amount">Snap to scale</button><button class="tdbtn" data-cpea="flat" title="Takes out the slow wandering of the pitch inside each note, by the Amount (vibrato stays)">Flatten drift</button><button class="tdbtn" data-cpea="join" title="Joins the selected notes that follow each other">Join</button><button class="tdbtn" data-cpea="reset">Reset</button><button class="tdbtn" data-cpea="again" title="Finds the notes again (after trimming the clip); edits stay on the notes they overlap">Find again</button></div>`;
    const pre=`<label class="cdvpre">Preset <select data-cpepre><option value="">${sel?'For '+sel+' selected':'For every note'}</option>${CPEPRE.map(([n],i)=>`<option value="${i}">${esc(n)}</option>`).join('')}</select></label>`;
    const tabs=`<div class="acxTabs cdvtabs" role="tablist" aria-label="Pitch Editor">${CPETABS.map(([k,n])=>`<button class="acxT${k===tab?' on':''}" role="tab" aria-selected="${k===tab}" data-cpetab="${k}">${n}</button>`).join('')}</div>`;
    return`<div class="dev cpedev" data-d="cpe" style="--c:${t.color}"><div class="devh"><span>Pitch Editor</span><em class="cpest"></em><button class="tdbtn cpeonc" data-cpea="clip" title="Edit the notes right on the clip in the arrangement (Pitch tool)">On the clip</button><button class="tdbtn cpebig" data-cpea="big" title="Open the Pitch Editor in a large window">⤢</button></div><div class="devb cdvb"><div class="cpepic"><canvas class="cpecv" title="Notes of the clip: drag up/down to retune, double-click to split. Wheel = up/down, Shift+wheel = sideways, Ctrl/⌘+wheel = zoom"></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${tabs}</div><div class="cdvpane">${pane}</div></div></div></div>`},
  wire(t,c){const pe=cpeP(c);if(pe&&pe.f){const B=cdvBase(c);if(B&&!CPE.an.has(cpeReg(c,B).k))cpeAnalyse(c,B).then(()=>cpePaint()).catch(()=>{})}cpePaint();cpeStatus()}});
/* ---------- drawing (on change only; no loop) ---------- */
function cpeCtx(){const f=CDV.shown&&findClip(CDV.shown);if(!f)return null;const c=f.c,pe=cpeP(c);if(!pe||!pe.f)return null;const B=cdvBase(c);if(!B)return null;const A=CPE.an.get(cpeReg(c,B).k)||null;return{f,c,pe,B,A}}
function cpeView(X){const{c,pe,B}=X,sr=B.buf.sampleRate,dur=B.buf.length/sr,t0=B.full>0?c.off/B.full*dur:0,t1=B.full>0?Math.min(dur,(c.off+c.len)/B.full*dur):dur,sh=cpeShift(c);
  if(!CPE.v){let lo=1e9,hi=-1e9;for(const n of pe.n){const m=n.p+(+n.d||0)+sh;lo=Math.min(lo,m);hi=Math.max(hi,m)}if(lo>hi){lo=55;hi=72}const mid=(lo+hi)/2,span=Math.max(14,hi-lo+6);CPE.v={t0,t1,p0:mid-span/2,p1:mid+span/2}}return CPE.v}
function cpeCanvases(){const o=[];const a=fxin.querySelector('.cpecv');if(a)o.push(a);if(CPE.win){const b=CPE.win.querySelector('.cpecv');if(b)o.push(b)}return o}
function cpePaint(){const X=cpeCtx();cpeStatus();if(!X)return;for(const cv of cpeCanvases())cpeDraw(cv,X)}
function cpeDraw(cv,X){const{c,pe,B,A,f}=X,V=cpeView(X),W=cv.clientWidth,H=cv.clientHeight;if(W<8||H<8)return;const k=[cdvSig(c),W,H,V.t0,V.t1,V.p0,V.p1,!!A,[...CPE.sel].map(n=>pe.n.indexOf(n)).join(','),CPE.box?CPE.box.join(','):''].join('|');if(cv._k===k)return;cv._k=k;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1);cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);
  const col=f.t.color||'#8ab4e8',sh=cpeShift(c),K=cpeKey(pe),xs=t=>(t-V.t0)/(V.t1-V.t0)*W,ys=m=>H-(m-V.p0)/(V.p1-V.p0)*H,rh=H/(V.p1-V.p0);
  for(let m=Math.floor(V.p0);m<=Math.ceil(V.p1);m++){const y=ys(m+.5);g.fillStyle=cpeIn(K,m)?'rgba(255,255,255,.045)':'rgba(0,0,0,.16)';g.fillRect(0,y,W,rh);if(((m%12)+12)%12===0){g.fillStyle='rgba(255,255,255,.12)';g.fillRect(0,ys(m-.5),W,1);if(rh>5){g.font='10px system-ui,sans-serif';g.fillStyle='rgba(255,255,255,.45)';g.fillText('C'+(Math.floor(m/12)-1),3,ys(m)+3)}}}
  if(B.peaks){const P=B.peaks,N=P.length/2,dur=B.buf.length/B.buf.sampleRate;g.fillStyle='rgba(255,255,255,.07)';for(let x=0;x<W;x++){const a=Math.floor((V.t0+(V.t1-V.t0)*x/W)/dur*N),b=Math.max(a+1,Math.floor((V.t0+(V.t1-V.t0)*(x+1)/W)/dur*N));let mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++)mx=Math.max(mx,P[2*q+1],-P[2*q]);g.fillRect(x,H/2-mx*H*.45,1,Math.max(1,mx*H*.9))}}
  if(!A){g.font='12px system-ui,sans-serif';g.fillStyle='rgba(255,255,255,.6)';g.fillText(CPE.busy?'Finding the notes…':'Reading the pitch…',10,18);return}
  const R=Math.max(1,Math.round(.075*A.sr/A.hop)),fr=t=>(t*A.sr-A.o0)/A.hop,cvs=new Float32Array(A.F);for(let q=0;q<A.F;q++)cvs[q]=A.cv[q]+sh;
  for(const n of pe.n){const x0=xs(cpeTX(n,n.s)),x1=xs(cpeTX(n,n.e));if(x1<0||x0>W)continue;const fa=Math.max(0,Math.ceil(fr(n.s))),fb=Math.min(A.F-1,Math.floor(fr(n.e))),y=ys(n.p+(+n.d||0)+sh),on=CPE.sel.has(n),ed=cpeEd(n);
    g.beginPath();const top=[],bot=[];for(let fi=fa;fi<=fb;fi+=Math.max(1,Math.floor((fb-fa)/60))){const xx=xs(cpeTX(n,cpeT(A,fi))),a=clamp((A.rms[fi]-(A.rmax-40))/40,0,1),hh=Math.max(2,a*rh*.9);top.push([xx,y-hh]);bot.push([xx,y+hh])}
    if(top.length<2){g.rect(x0,y-rh*.35,Math.max(2,x1-x0),rh*.7)}else{g.moveTo(x0,y);for(const p of top)g.lineTo(p[0],p[1]);g.lineTo(x1,y);for(let i=bot.length-1;i>=0;i--)g.lineTo(bot[i][0],bot[i][1]);g.closePath()}
    g.globalAlpha=ed?.85:.6;g.fillStyle=col;g.fill();g.globalAlpha=1;if(on){g.strokeStyle='#fff';g.lineWidth=1.5;g.stroke()}
    if(fb>fa){const tg=new Float32Array(fb-fa+1),nn={p:n.p+sh,d:n.d,dr:n.dr,vb:n.vb,pl:n.pl};cpeWOff(cvs,fa,fb,R,nn,tg);
      g.strokeStyle='rgba(255,255,255,.35)';g.lineWidth=1;g.beginPath();let pen=false;for(let q=fa;q<=fb;q++){const v=cvs[q];if(!(v===v)){pen=false;continue}const xx=xs(cpeTX(n,cpeT(A,q))),yy=ys(v+(+n.d||0));pen?g.lineTo(xx,yy):g.moveTo(xx,yy);pen=true}g.stroke();
      if(ed){g.strokeStyle='#fff';g.lineWidth=1.4;g.beginPath();pen=false;for(let q=fa;q<=fb;q++){const v=cvs[q],o=tg[q-fa];if(!(v===v&&o===o)){pen=false;continue}const xx=xs(cpeTX(n,cpeT(A,q))),yy=ys(v+o);pen?g.lineTo(xx,yy):g.moveTo(xx,yy);pen=true}g.stroke()}}
    if(x1-x0>26&&rh>6){g.font='600 10px system-ui,sans-serif';g.fillStyle='rgba(255,255,255,.9)';const m=n.p+(+n.d||0)+sh,cn=Math.round((m-Math.round(m))*100);g.fillText(nname(Math.round(m))+(cn?(cn>0?' +':' ')+cn:''),x0+3,y-Math.max(4,rh*.55))}}
  if(CPE.box){const[a,b,cc,d]=CPE.box;g.strokeStyle='rgba(255,255,255,.7)';g.setLineDash([3,3]);g.strokeRect(Math.min(a,cc),Math.min(b,d),Math.abs(cc-a),Math.abs(d-b));g.setLineDash([])}}
/* ---------- editing on the picture ---------- */
function cpeHit(cv,X,x,y){const V=cpeView(X),W=cv.clientWidth,H=cv.clientHeight,t=V.t0+(V.t1-V.t0)*x/W,rh=H/(V.p1-V.p0),sh=cpeShift(X.c);let best=null,bd=1e9;
  for(const n of X.pe.n){if(t<cpeTX(n,n.s)||t>cpeTX(n,n.e))continue;const yy=H-(n.p+(+n.d||0)+sh-V.p0)/(V.p1-V.p0)*H,d=Math.abs(yy-y);if(d<Math.max(rh*.8,7)&&d<bd){bd=d;best=n}}return{n:best,t}}
function cpeAud(c,n){if(UI.cpeAud===false)return;try{ensureCtx();ctx.resume();if(CPE.src){try{CPE.src.stop()}catch(e){}}const v=srcView(c);if(!v||!v.buf)return;const s=ctx.createBufferSource();s.buffer=v.buf;s.connect(prevIn);s.start(0,Math.max(0,n.s),Math.min(4,n.e-n.s+.04));CPE.src=s}catch(e){}}
document.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cpecv');if(!cv)return;const X=cpeCtx();if(!X||!X.A)return;e.preventDefault();
  const x=e.offsetX,y=e.offsetY,{n,t}=cpeHit(cv,X,x,y),pe=X.pe,H=cv.clientHeight,V=cpeView(X),rh=H/(V.p1-V.p0);
  if(n){if(e.shiftKey){CPE.sel.has(n)?CPE.sel.delete(n):CPE.sel.add(n)}else if(!CPE.sel.has(n)){CPE.sel.clear();CPE.sel.add(n)}
    const L=pe.n.filter(q=>CPE.sel.has(q)),o=L.map(q=>+q.d||0);let mv=false;cv.setPointerCapture(e.pointerId);
    const M=ev=>{const dy=(ev.offsetY-y)/rh;if(!mv&&Math.abs(ev.offsetY-y)<3)return;if(!mv){mv=true;pushUndo()}L.forEach((q,i)=>{let d=o[i]-dy;if(!ev.altKey)d=Math.round(q.p+d)-q.p;q.d=Math.abs(d)<.005?0:+d.toFixed(3)});cpePaint()};
    const U=()=>{cv.removeEventListener('pointermove',M);cv.removeEventListener('pointerup',U);if(mv)changed(false);else cpeAud(X.c,n);if(CDV.shown)renderFx()};cv.addEventListener('pointermove',M);cv.addEventListener('pointerup',U);return}
  if(!e.shiftKey)CPE.sel.clear();cv.setPointerCapture(e.pointerId);CPE.box=[x,y,x,y];cpePaint();
  const M=ev=>{CPE.box[2]=ev.offsetX;CPE.box[3]=ev.offsetY;cpePaint()};
  const U=()=>{cv.removeEventListener('pointermove',M);cv.removeEventListener('pointerup',U);const[a,b,cc,d]=CPE.box;CPE.box=null;const W=cv.clientWidth,sh=cpeShift(X.c);
    const ta=V.t0+(V.t1-V.t0)*Math.min(a,cc)/W,tb=V.t0+(V.t1-V.t0)*Math.max(a,cc)/W,pa=V.p0+(H-Math.max(b,d))/H*(V.p1-V.p0),pb=V.p0+(H-Math.min(b,d))/H*(V.p1-V.p0);
    if(Math.abs(cc-a)>3||Math.abs(d-b)>3)for(const q of pe.n){const m=q.p+(+q.d||0)+sh;if(q.e>ta&&q.s<tb&&m>pa-.5&&m<pb+.5)CPE.sel.add(q)}if(CDV.shown)renderFx();cpePaint()};
  cv.addEventListener('pointermove',M);cv.addEventListener('pointerup',U)},true);
/* split note n at source time t (both halves keep their place in time and their share of a drawn pitch line) */
function cpeSplitAt(A,pe,n,t){if(!A||t-n.s<.03||n.e-t<.03)return null;const i=pe.n.indexOf(n),b={...n,s:+t.toFixed(4)},fr=(t-n.s)/(n.e-n.s);
  if(n.t||(n.k&&n.k!==1)){const bt=(+n.t||0)+(t-n.s)*((n.k||1)-1);if(Math.abs(bt)>1e-5)b.t=+bt.toFixed(4);else delete b.t}
  if(n.pl&&n.pl.length>1){const m=(n.pl.length-1)*fr;b.pl=n.pl.slice(Math.floor(m));n.pl=n.pl.slice(0,Math.ceil(m)+1);if(n.pl.length<2)delete n.pl;if(b.pl.length<2)delete b.pl}
  n.e=+t.toFixed(4);const pa=cpeMed(A,n.s,n.e),pb=cpeMed(A,b.s,b.e),tg=n.p+(+n.d||0);
  if(pa===pa)n.p=+pa.toFixed(3);if(pb===pb)b.p=+pb.toFixed(3);if(n.d)n.d=+(tg-n.p).toFixed(3);if(b.d)b.d=+(tg-b.p).toFixed(3);pe.n.splice(i+1,0,b);CPE.sel.clear();CPE.sel.add(b);return b}
document.addEventListener('dblclick',e=>{const cv=e.target.closest&&e.target.closest('.cpecv');if(!cv)return;const X=cpeCtx();if(!X||!X.A)return;const H=cpeHit(cv,X,e.offsetX,e.offsetY),n=H.n;if(!n)return;
  pushUndo();if(cpeSplitAt(X.A,X.pe,n,cpeTI(n,H.t))){changed(false);renderFx()}else UNDO.pop()},true);
document.addEventListener('wheel',e=>{const cv=e.target.closest&&e.target.closest('.cpecv');if(!cv)return;const X=cpeCtx();if(!X)return;e.preventDefault();const V=cpeView(X),W=cv.clientWidth,H=cv.clientHeight,dd=(e.deltaY||e.deltaX)/100;
  if(e.ctrlKey||e.metaKey){const t=V.t0+(V.t1-V.t0)*e.offsetX/W,z=Math.pow(1.15,dd);V.t0=t-(t-V.t0)*z;V.t1=t+(V.t1-t)*z}
  else if(e.shiftKey||Math.abs(e.deltaX)>Math.abs(e.deltaY)){const s=(V.t1-V.t0)*.08*dd;V.t0+=s;V.t1+=s}else{const s=(V.p1-V.p0)*.06*dd;V.p0-=s;V.p1-=s}cpePaint()},{capture:true,passive:false});
/* ---------- buttons, presets, key ---------- */
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cpea],[data-cpetab]');if(!b||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c;
  if(b.dataset.cpetab){UI.cpeTab=b.dataset.cpetab;saveUI();renderFx();return}const a=b.dataset.cpea,pe=cpeP(c);
  if(a==='find'){pushUndo();cpeFind(c,false);renderFx();return}if(a==='big'){cpeWin(true);return}if(!pe)return;const amt=UI.cpeAmt??1,L=cpeSelN(pe);
  if(a==='again'){pushUndo();cpeFind(c,true);return}pushUndo();
  if(a==='snap')cpeApply(pe,{snap:amt},L);else if(a==='flat')cpeApply(pe,{dr:amt},L);else if(a==='reset')cpeApply(pe,{d:0,dr:0,vb:1,fm:0,g:0,t:0,k:1,pl:null},L);
  else if(a==='join'){const S2=pe.n.filter(n=>CPE.sel.has(n)).sort((x,y)=>x.s-y.s);if(S2.length<2){toast('Select two or more notes that follow each other, then Join.');return}
    for(let i=S2.length-1;i>0;i--){const p=S2[i-1],q=S2[i];if(q.s-p.e>.15)continue;const tg=p.p+(+p.d||0);p.e=q.e;const m=cpeMed(CPE.an.get(cpeReg(c,cdvBase(c)).k)||{cv:[],F:0,sr:1,o0:0,hop:1},p.s,p.e);if(m===m)p.p=+m.toFixed(3);if(p.d)p.d=+(tg-p.p).toFixed(3);pe.n.splice(pe.n.indexOf(q),1);CPE.sel.delete(q)}}
  changed(false);renderFx()});
fxin.addEventListener('change',e=>{const s=e.target;if(!s.closest||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const pe=cpeP(f.c);if(!pe)return;
  if(s.matches('[data-cpek]')){pe.key=+s.value;const K=cpeKey(pe);if(!pe.sc)pe.sc=K.s;changed(false);renderFx()}
  else if(s.matches('[data-cpes]')){pe.sc=s.value;if(pe.key==null)pe.key=cpeKey(pe).r;changed(false);renderFx()}
  else if(s.matches('[data-cpepre]')){const P=CPEPRE[+s.value];if(!P)return;pushUndo();cpeApply(pe,P[1]);changed(false);renderFx()}});
/* the large window: the same picture, bigger (the knobs stay in the dock below) */
function cpeWin(on){if(!on){if(CPE.win){CPE.win.remove();CPE.win=null}return}if(CPE.win){cpeWin(false);return}const w=document.createElement('div');w.className='cpewin';
  w.innerHTML='<div class="cpewh"><b>Pitch Editor</b><span class="cdvlb">Drag notes up/down (Alt = free) · double-click splits · Ctrl/⌘+wheel zooms · the knobs are in the dock</span><button class="tdbtn" data-cpex>Close</button></div><canvas class="cpecv"></canvas>';
  document.body.appendChild(w);CPE.win=w;w.querySelector('[data-cpex]').onclick=()=>cpeWin(false);cpePaint()}
{const _ch=changed;changed=function(){const r=_ch.apply(this,arguments);try{if(CPE.win&&(!CDV.shown||!cpeCtx()))cpeWin(false)}catch(e){}return r}}
{const st=document.createElement('style');st.textContent=`
#fxin .cpedev{min-width:820px}#fxin .cpedev.cpeoff{min-width:0;max-width:300px}#fxin .cpedev.cpeoff .devb{display:flex;flex-direction:column;gap:8px;padding:8px 12px}
#fxin .cpepic{flex:0 0 440px;display:flex}#fxin .cpecv{width:440px;height:100%;min-height:140px;border-radius:8px;background:rgba(0,0,0,.3);display:block;touch-action:none;cursor:ns-resize}
#fxin .cpedev .devh .cpest{font-style:normal;opacity:.7;font-size:11px;margin-left:8px}#fxin .cpebig{margin-left:auto;padding:0 7px;font-size:12px}#fxin .cpehint{max-width:380px}
.cpewin{position:fixed;left:5vw;right:5vw;top:9vh;height:52vh;z-index:900;display:flex;flex-direction:column;gap:6px;padding:10px;border-radius:12px;background:rgba(20,22,28,.96);border:1px solid rgba(255,255,255,.12)}
.cpewin .cpewh{display:flex;gap:12px;align-items:center}.cpewin .cpewh button{margin-left:auto}.cpewin .cpecv{flex:1 1 auto;width:100%;min-height:0;border-radius:8px;background:rgba(0,0,0,.35);touch-action:none;cursor:ns-resize}`;document.head.appendChild(st)}
/* ===== end of task CPE ===== */
