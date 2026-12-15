/* ===== task SNG1 core (16 Dec 2026): the Sing pitch tracker and note finder =====
   One function, so the same code runs in the page, in the audio worklet (toString) and in node tests (tools/sing/sing_eval.js).
   Pitch: the Cortex Live tracker exactly as docs/cortex-dsp.md section 2.1 (native/instruments/cortex_feat.h): the input resampled to
   16 kHz (32-tap windowed sinc), a 40 Hz high-pass, the normalised square difference (NSDF) for periods 8..320 samples with a window of
   max(period, 3 ms), so a candidate costs two of its own periods (about 9 ms at 400 Hz, 14 at 200, 29 at 80) instead of YIN's fixed
   25 ms; MPM key maxima, the first one >= 0.9 x the best, parabolic refinement, the octave-jump guard (3 frames). One frame every 4 ms.
   Notes (live, seg*): a note starts when the pitch has stayed within half a semitone for the response time; it is back-dated to where
   the voice started (the frame's window); a slide in the first 70 ms (a scoop) retunes the note instead of making a new one; a new
   pitch must hold for the change time measured against the note's own centre (a slow average, so vibrato and a singer who is a
   little sharp do not flip notes); a dip and rise of the level re-attacks the same note; a pause of the release time ends it.
   Takes (offline, sngTake): after Record stops, the whole take's frames are decoded again with look-ahead (a Viterbi path over
   silence and the notes, with the singer's own tuning offset taken out), which is what the written notes become. */
function sngCore(){
 var TWO_PI=Math.PI*2,FS=16000,HOP=64,TMIN=8,TMAX=320,TLOW=107,WMIN=48,GUARD=3,VOICED=0.60,PICK=0.90,GATE_DB=-60;
 /* ---- resampler to 16 kHz (cortex_feat.h Resampler16) ---- */
 function mkRs(sr){var K=32,P=512,H=64,step=sr/FS,tab=new Float32Array((P+1)*K),fc=Math.min(7200,0.45*sr)/sr,p,t;
  for(p=0;p<=P;p++){var fr=p/P,s=0;for(t=0;t<K;t++){var x=t-(K/2-1)-fr,sn=x===0?2*fc:Math.sin(TWO_PI*fc*x)/(Math.PI*x),wn=(x+K/2)/K,w=0.42-0.5*Math.cos(TWO_PI*wn)+0.08*Math.cos(2*TWO_PI*wn);tab[p*K+t]=sn*w;s+=sn*w}
   for(t=0;t<K;t++)tab[p*K+t]/=s}
  return{K:K,P:P,H:H,step:step,tab:tab,hist:new Float32Array(H*2),hw:0,pos:0,n:0,delay:K/2+1}}
 /* push one input sample; out(y) for every 16 kHz sample completed */
 function rsPush(R,x,out){var H=R.H,K=R.K;R.hist[R.hw]=R.hist[R.hw+H]=x;R.hw=(R.hw+1)&(H-1);R.n++;
  while(Math.floor(R.pos)+K/2+1<=R.n){var i0=Math.floor(R.pos),fr=R.pos-i0,h=Math.round(fr*R.P)*K,first=i0-(K/2-1),st=(R.hw-(R.n-first))&(H-1),y=0;
   for(var t=0;t<K;t++)y+=R.hist[st+t]*R.tab[h+t];out(y);R.pos+=R.step}}
 /* ---- the Live tracker (cortex_feat.h Tracker, Live part) ---- */
 function mkTrk(low){var T={x:new Float64Array(1024),n:0,hpA:Math.exp(-TWO_PI*40/FS),hpX:0,hpY:0,tmax:low?TMAX:TLOW,ns:new Float64Array(TMAX+2),
   ct:new Float64Array(64),cv:new Float64Array(64),lastF:0,lastTau:0,gap:1e9,pend:0,f0:0,per:0,voiced:false,db:-100,win:0,e2:0};return T}
 function trkLow(T,low){T.tmax=low?TMAX:TLOW}
 function at(T,i){return T.x[i&1023]}
 /* one 16 kHz sample; true when a 4 ms frame is complete (T.f0, T.per, T.voiced, T.db, T.win = seconds of input the pick looked at) */
 function trkPush(T,s){var y=T.hpA*(T.hpY+s-T.hpX);T.hpX=s;T.hpY=y;T.x[T.n&1023]=y;T.n++;
  /* running energy of the last 160 samples (10 ms) for the level, recomputed exactly every frame below */
  if(T.n%HOP)return false;trkFrame(T,T.n);return true}
 function parab(nv,L,i,o){if(i<=0||i>=L-1){o[0]=i;o[1]=nv[i];return}var a=nv[i-1],b=nv[i],c=nv[i+1],d=a-2*b+c;if(Math.abs(d)<1e-12){o[0]=i;o[1]=b;return}var s=0.5*(a-c)/d;o[0]=i+s;o[1]=b-0.25*(a-c)*s}
 var PO=[0,0];
 function trkFrame(T,n){var tau,j,W,r,m,a,b,tm=T.tmax,ns=T.ns;
  var e=0;for(j=1;j<=160;j++){a=n-j>=0?at(T,n-j):0;e+=a*a}T.db=10*Math.log10(e/160+1e-10);
  for(tau=TMIN;tau<=tm;tau++){W=tau>WMIN?tau:WMIN;if(n<W+tau){ns[tau]=0;continue}r=0;m=0;
   for(j=1;j<=W;j++){a=at(T,n-j);b=at(T,n-j-tau);r+=a*b;m+=a*a+b*b}ns[tau]=m>1e-12?2*r/m:0}
  /* key maxima */
  var L=tm-TMIN+1,i=0,c=0,nv=ns.subarray(TMIN),best=0;while(i<L&&nv[i]>0)i++;
  while(i<L){while(i<L&&nv[i]<=0)i++;if(i>=L)break;var bi=i;while(i<L&&nv[i]>0){if(nv[i]>nv[bi])bi=i;i++}
   if(i<L||bi<L-1){parab(nv,L,bi,PO);if(c<64){T.ct[c]=TMIN+PO[0];T.cv[c]=Math.min(PO[1],1);if(T.cv[c]>best)best=T.cv[c];c++}}}
  var pk=-1;if(c&&best>=VOICED&&T.db>GATE_DB)for(i=0;i<c;i++)if(T.cv[i]>=PICK*best){pk=i;break}
  if(pk>=0){var t=T.ct[pk],v=T.cv[pk];
   if(T.lastF>0&&T.gap===0){var cents=1200*Math.log2((FS/t)/T.lastF);
    if(Math.abs(Math.abs(cents)-1200)<60&&T.pend<GUARD){var k=Math.round(T.lastTau-TMIN);if(k>=0&&k<L&&nv[k]>=v-0.10){parab(nv,L,k,PO);t=PO[0]+TMIN;v=Math.min(PO[1],1);T.pend++}}else T.pend=0}
   T.f0=FS/t;T.voiced=true;T.per=v;T.lastF=T.f0;T.lastTau=t;T.gap=0;T.win=(Math.max(t,WMIN)+t)/FS}
  else{T.per=Math.max(0,best);T.gap++;T.f0=T.lastF;T.voiced=false}}
 function midi(f){return 69+12*Math.log2(f/440)}
 /* ---- live notes ----
    o: {on: frames for a note to start, ch: frames for a change, rel: frames of silence that end a note, gate: dB, scoop: frames,
        snap(m, prev) -> the note for pitch m (key snapping), dip: dB} */
 function mkSeg(o){return{o:o,cur:null,cand:null,unv:0,last:0,peak:-100,hist:[],tune:0,ev:[]}}
 function med(a){var b=Array.prototype.slice.call(a).sort(function(x,y){return x-y}),n=b.length;return n?(n&1?b[n>>1]:(b[n/2-1]+b[n/2])/2):0}
 /* the note for pitch m: the singer's own tuning (learnt from the notes so far) taken out, then the key (o.snap) or the nearest */
 function segNote(S,m,prev){m-=S.tune;return S.o.snap?S.o.snap(m,prev):Math.round(m)}
 function segClose(S,t,ft){var C=S.cur,ev=S.ev;if(!C)return;var pw=C.b.length>=8?segNote(S,med(C.b),C.p):C.p;ev.push({k:'off',p:C.p,pw:pw,t:t,ft:ft});
  if(C.n>=25){var d=C.c-S.tune-C.p;if(Math.abs(d)<0.5)S.tune+=(C.c-C.p-S.tune)*0.3;if(S.tune>0.45)S.tune=0.45;if(S.tune<-0.45)S.tune=-0.45}S.cur=null}
 /* f: {t: frame time (s), m: midi or 0, v: voiced, db, dl: seconds the pitch window reaches back}; returns S.ev (events since the
    last call: {k:'on',p,t,ft} {k:'off',p,t,ft} {k:'tune',p,from,t,ft}; t = where it belongs in the song, ft = when it was known).
    A new attack (the voice comes back after a short gap, or the level dips and rises fast) ends the note and looks again. */
 function segFrame(S,f){var o=S.o,ev=S.ev;ev.length=0;var vo=f.v&&f.db>o.gate&&f.m>0,C=S.cur,H=S.hist;
  if(vo){var m=f.m,gap=S.unv;S.unv=0;H.push(f.db);if(H.length>10)H.shift();
   if(C){var mn=Math.min.apply(null,H);S.peak=Math.max(S.peak-0.05,f.db);
    if((gap>=3&&C.n>=o.on)||(f.db-mn>=o.dip&&S.peak-mn>=o.dip&&C.n>30)){segClose(S,gap>=3?S.last:f.t-f.dl*o.back,f.t);C=null;S.peak=f.db;H.length=0;H.push(f.db)}}
   S.last=f.t;
   if(!C){var K=S.cand;if(K&&Math.abs(m-med(K.ms))<=0.6){K.ms.push(m);K.db=Math.max(K.db,f.db)}else K=S.cand={ms:[m],t0:f.t-f.dl*o.back,db:f.db};
    if(K.ms.length>=o.on){var mk=med(K.ms),p=segNote(S,mk,null);S.cur={p:p,t0:K.t0,c:mk,n:K.ms.length,db:K.db,r:K.ms.slice(-5),b:[]};S.cand=null;S.peak=Math.max(S.peak,f.db);ev.push({k:'on',p:p,t:K.t0,ft:f.t,db:K.db})}}
   else{C.n++;var a=C.n<20?1/C.n:0.035;C.c+=(m-C.c)*a;C.r.push(m);if(C.r.length>5)C.r.shift();if(C.n>o.scoop){C.b.push(m);if(C.b.length>600)C.b.shift()}
    if(C.n<=o.scoop+o.ch){/* a scoop: the start slid into the note; retune (one note) once the last 20 ms agree on another note */var rp=segNote(S,med(C.r),C.p);
     if(rp!==C.p&&Math.abs(med(C.r)-S.tune-rp)<0.4){C.sc=(C.sc||0)+1;if(C.sc>=o.ch){ev.push({k:'tune',p:rp,from:C.p,t:C.t0,ft:f.t});C.p=rp;C.c=med(C.r);C.sc=0}}else C.sc=0;S.cand=null}
    else if(Math.abs(m-C.c)>o.dev){var K2=S.cand;if(K2&&Math.abs(m-med(K2.ms))<=0.5)K2.ms.push(m);else K2=S.cand={ms:[m],t0:f.t-f.dl*o.back,db:f.db};
     var mm=med(K2.ms),np=segNote(S,mm,C.p),need=Math.abs(np-C.p)%12===0?o.ch*2:o.ch;
     if(np!==C.p&&K2.ms.length>=need){
      if(C.n-K2.ms.length<o.scoop){ev.push({k:'tune',p:np,from:C.p,t:C.t0,ft:f.t});C.p=np;C.c=mm;C.n=K2.ms.length}
      else{segClose(S,K2.t0,f.t);S.cur={p:np,t0:K2.t0,c:mm,n:K2.ms.length,db:f.db,r:K2.ms.slice(-5),b:K2.ms.slice()};ev.push({k:'on',p:np,t:K2.t0,ft:f.t,db:f.db})}
      S.cand=null}}
    else S.cand=null}}
  else{S.cand=null;S.unv++;if(C&&S.unv>=o.rel){segClose(S,S.last,f.t);S.peak=-100;H.length=0}}
  return ev}
 function segEnd(S,t){var ev=S.ev;ev.length=0;segClose(S,S.last||t,t);S.cand=null;return ev}
 /* ---- a whole take, with look-ahead ----
    F: frames [{t, m, v, db, dl}]; o: {gate, back, minS (shortest note, s), snap(m) or null}. Returns [{p, t0, t1}] in seconds. */
 function take(F,o){var N=F.length;if(!N)return[];var i,k,vo=new Uint8Array(N),M=new Float64Array(N);
  for(i=0;i<N;i++){vo[i]=F[i].v&&F[i].db>o.gate&&F[i].m>0?1:0;M[i]=F[i].m}
  /* the singer's own tuning: the median distance to the nearest semitone */
  var fr=[];for(i=0;i<N;i++)if(vo[i]){var d=M[i]-Math.round(M[i]);fr.push(d)}var tune=0;
  if(fr.length>20){/* circular median: try offsets, keep the one with the smallest mean |distance| */var bt=0,be=1e9;for(var q=-0.5;q<0.5;q+=0.02){var s=0;for(i=0;i<fr.length;i+=Math.max(1,(fr.length/400)|0)){var x=fr[i]-q;x-=Math.round(x);s+=Math.abs(x)}if(s<be){be=s;bt=q}}tune=bt}
  /* smoothed pitch (median of 5 voiced neighbours) */
  var S=new Float64Array(N);for(i=0;i<N;i++){if(!vo[i])continue;var w=[];for(k=Math.max(0,i-2);k<=Math.min(N-1,i+2);k++)if(vo[k])w.push(M[k]);S[i]=med(w)-tune}
  var lo=200,hi=-1;for(i=0;i<N;i++)if(vo[i]){var r=Math.round(S[i]);if(r<lo)lo=r;if(r>hi)hi=r}if(hi<0)return[];lo-=1;hi+=1;
  var NS=hi-lo+2,D=new Float64Array(NS),D2=new Float64Array(NS),BP=new Int16Array(N*NS),SW=o.sw||6,SIL=1.2,OCT=o.oct==null?0.35:o.oct;/* state 0 = silence, s = note lo+s-1 */
  for(var s0=0;s0<NS;s0++)D[s0]=s0===0?0:SW;
  for(i=0;i<N;i++){var bestS=0;for(var s1=1;s1<NS;s1++)if(D[s1]<D[bestS])bestS=s1;
   for(var s2=0;s2<NS;s2++){/* from s2 itself or from the best other state with a switch cost */var c1=D[s2],c2=D[bestS]+SW,b=s2;if(bestS!==s2&&c2<c1){c1=c2;b=bestS}
    if(bestS===s2){/* the second best */var sb=-1;for(var s3=0;s3<NS;s3++)if(s3!==s2&&(sb<0||D[s3]<D[sb]))sb=s3;if(sb>=0&&D[sb]+SW<c1){c1=D[sb]+SW;b=sb}}
    var em;if(s2===0)em=vo[i]?SIL:0;else if(!vo[i])em=0.9;else{var nk=lo+s2-1,dd=Math.min(Math.abs(S[i]-nk),Math.abs(S[i]-12-nk)+OCT,Math.abs(S[i]+12-nk)+OCT);/* an octave slip of the tracker costs a little, a real leap wins after a few frames */em=Math.min(dd,1.5);em=em*em*2.5}
    D2[s2]=c1+em;BP[i*NS+s2]=b}
   var mn=1e300;for(s2=0;s2<NS;s2++)if(D2[s2]<mn)mn=D2[s2];for(s2=0;s2<NS;s2++)D[s2]=D2[s2]-mn}
  var st=new Int16Array(N),cs=0;for(var s4=1;s4<NS;s4++)if(D[s4]<D[cs])cs=s4;for(i=N-1;i>=0;i--){st[i]=cs;cs=BP[i*NS+cs]}
  /* runs of one note: trim unvoiced ends, split at re-attacks (a dip and rise of the level) */
  var out=[],dl0=o.back;i=0;
  while(i<N){if(st[i]===0){i++;continue}var a=i,p=lo+st[i]-1;while(i<N&&st[i]===st[a])i++;var b2=i-1;while(a<=b2&&!vo[a])a++;while(b2>=a&&!vo[b2])b2--;if(b2<a)continue;
   /* a re-attack: the level fell at least dip dB below where it was and rose again by as much within 40 ms; or the voice came back
      after 3+ silent frames */
   var cuts=[a],dp0=o.dip||7;for(k=a+20;k<=b2;k++){if(k-cuts[cuts.length-1]<20)continue;var mi=k,z;for(z=k-10;z<k;z++)if(z>a&&F[z].db<F[mi].db)mi=z;
    var before=-200;for(z=Math.max(a,mi-40);z<mi-2;z++)if(F[z].db>before)before=F[z].db;
    if(mi<k&&F[k].db-F[mi].db>=dp0&&before-F[mi].db>=dp0&&mi-cuts[cuts.length-1]>=20){cuts.push(mi);continue}
    if(!vo[k-1]&&vo[k]){var g=0;for(z=k-1;z>=a&&!vo[z];z--)g++;if(g>=3)cuts.push(k)}}
   cuts.push(b2+1);
   for(var c=0;c+1<cuts.length;c++){var u=cuts[c],v=cuts[c+1]-1;while(v>u&&!vo[v])v--;var t0=F[u].t-F[u].dl*dl0,t1=F[v].t;if(t1-t0<(o.minS||0.06))continue;
    var pp=p,pd=-100;for(k=u;k<=v;k++)if(F[k].db>pd)pd=F[k].db;if(o.snap){var mm=[];for(k=u;k<=v;k++)if(vo[k])mm.push(S[k]);pp=o.snap(med(mm),null)}out.push({p:pp,t0:t0,t1:t1,db:pd})}}
  return out}
 return{FS:FS,HOP:HOP,mkRs:mkRs,rsPush:rsPush,mkTrk:mkTrk,trkLow:trkLow,trkPush:trkPush,midi:midi,mkSeg:mkSeg,segFrame:segFrame,segEnd:segEnd,take:take,med:med}}
