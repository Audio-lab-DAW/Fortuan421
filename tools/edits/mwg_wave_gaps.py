"""Task MWG (10 Dec): the Map wave had gaps (short ones up to ~11 bars) while playing. Re-runnable anchor edit on index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MWG' in s: print('already applied');sys.exit(0)
A='/* ===== end task PR2 ===== */\n'
assert s.count(A)==1
B=r'''/* ===== task MWG (10 Dec 2026, Ilja: "sometimes it skips and it doesn't show the WAV file for a bit ... like 11 bars ... it needs to be one
   fluid, no mishaps or gaps"). The song wave was recorded only inside the Map strip's own drawing (ANZD.wave -> lfSgRec), which is
   skipped on many frames (every second frame, PR4's 12 a second when the page struggles, the strip's rest rules, the 'active' test,
   a hidden strip) and only reached back 341 ms. Each skip longer than that left a hole. Now a recorder of its own (mwgPump) runs on
   every screen frame and on a 100 ms timer, whatever the strip does, and records every song column since the last one:
   - 421Thalamus: every master sample the engine sends is kept in a 5.4 s ring (MWG.L/R, filled in nbMIn), so a page stall of up
     to 5 s loses nothing; samples the engine skipped on a late line are filled from that line's own samples.
   - web engine: the Map's own analysers read 32768 samples (683 ms at 48 kHz), counted by the audio clock.
   - if fewer samples than columns are at hand (a longer stall), the samples are spread over the missed columns, so the wave stays
     one piece; silence stays silence. A jump (seek, loop, a new play) starts fresh. UI.mwg=false = old recording. ===== */
const MWG={L:new Float32Array(262144),R:new Float32Array(262144),w:0,rd:0,lc:null,bL:null,tL:0,key:null,ct:null,was:false,n:0,str:0,max:0,fill:0,SL:null,SR:null,BL:null,BR:null};
function mwgOn(){return typeof UI!=='object'||!UI||UI.mwg!==false}
{const _mi=nbMIn;nbMIn=function(e){const w0=NBM.w,r=_mi.apply(this,arguments);try{const w1=NBM.w,f=w1-w0;if(f>0&&f<=32768&&mwgOn()){const M=MWG.L.length-1,L=MWG.L,R=MWG.R,NL=NBM.L,NR=NBM.R;let w=MWG.w,miss=Math.max(0,(+e.n||0)-f);if(miss>(NBM.sr||48000)*4)miss=0;
  if(miss){MWG.fill+=miss;for(let i=0;i<miss;i++){const k=(w0+i%f)&32767;L[w&M]=NL[k];R[w&M]=NR[k];w++}}
  for(let q=w0;q<w1;q++){const k=q&32767;L[w&M]=NL[k];R[w&M]=NR[k];w++}MWG.w=w}}catch(err){}return r}}
/* writes song columns c0..cE-1 from L/R[o..o+use): by time when the samples reach back past c0, else spread evenly over c0..cE */
/* the song position by the audio clock itself (not the smoothed display clock, which waits for the next screen frame after a stall) */
function mwgPos(){const d=DISP_T;DISP_T=null;try{return curDisp()}finally{DISP_T=d}}
function mwgRec(L,R,o,use,sr){const K=LFSG.K,bN=mwgPos(),now=ctx.currentTime*1000;if(!(use>0)||!isFinite(bN))return;let bS;try{bS=beatOf(secOf(bN)-use/sr)}catch(e){bS=bN-use/sr*(+S.bpm||120)/60}
  const bps=Math.max(.2,(bN-bS)/(use/sr)),cE=Math.floor(bN*K),cS=Math.ceil(bS*K),slack=Math.ceil(K*bps*6);let lc=MWG.lc;
  if(lc!=null&&MWG.bL!=null){/* a jump: the playhead is not where the time since the last recording puts it */const el=(now-MWG.tL)/1000,ex=MWG.bL+el*bps;if(bN<MWG.bL-1e-6||Math.abs(bN-ex)>bps*.35+el*bps*.25)lc=null}
  if(lc!=null&&(lc>cE||cE-lc>slack))lc=null;MWG.bL=bN;MWG.tL=now;
  const st=lc!=null&&lc<cS,c0=lc==null?Math.max(0,cS):Math.max(0,lc);MWG.lc=Math.max(cE,lc==null?cE:lc);LFSG.lc=MWG.lc;if(cE<=c0)return;
  const s=lfSgSt(),q=v=>Math.round(clamp(v,-1,1)*127),spb=use/Math.max(1e-9,bN-bS),span=cE-c0,len=L.length;let ck=null,ckk=-1;MWG.n++;if(st)MWG.str++;
  for(let c=c0;c<cE;c++){let i0,i1;if(st){i0=o+Math.floor((c-c0)/span*use);i1=o+Math.floor((c-c0+1)/span*use)}else{i0=o+Math.floor((c/K-bS)*spb);i1=o+Math.floor(((c+1)/K-bS)*spb)}
    i0=Math.max(o,Math.min(len-1,i0));i1=Math.max(i0+1,Math.min(len,i1));let mn=0,mx=0,va=0,vs=0;
    for(let i=i0;i<i1;i++){const a=L[i],b=R[i];if(a<mn)mn=a;if(b<mn)mn=b;if(a>mx)mx=a;if(b>mx)mx=b;const m2=(a+b)*.5,am=m2<0?-m2:m2;if(am>va){va=am;vs=m2}}
    const k=c>>12;if(k!==ckk){ckk=k;ck=s.ch.get(k);if(!ck){ck={v:new Int8Array(LFSG.CH*3),f:new Uint8Array(LFSG.CH)};s.ch.set(k,ck)}}const j=(c&4095)*3;ck.v[j]=q(mn);ck.v[j+1]=q(mx);ck.v[j+2]=q(vs);ck.f[c&4095]=Math.max(mx,-mn)>=.999?3:1}
  if(c0<s.lo)s.lo=c0;if(cE>s.hi)s.hi=cE}
function mwgPump(){try{if(!mwgOn()||typeof play!=='object'||!play.on||!ctx){MWG.was=false;return}const now=performance.now(),nat=typeof nbMLive==='function'&&nbMLive();
  if(!MWG.was||MWG.key!==nat){MWG.was=true;MWG.key=nat;MWG.lc=null;MWG.bL=null;MWG.rd=MWG.w;MWG.ct=ctx.currentTime;MWG.tP=now;return}
  const gap=now-(MWG.tP||now);MWG.tP=now;if(gap>MWG.max&&gap<60000)MWG.max=gap;
  if(nat){const M=MWG.L.length-1;let use=MWG.w-MWG.rd;if(use<=0)return;if(use>M)use=M;const from=MWG.w-use;MWG.rd=MWG.w;
    if(!MWG.SL||MWG.SL.length<use){const n=1<<Math.ceil(Math.log2(Math.max(4096,use)));MWG.SL=new Float32Array(n);MWG.SR=new Float32Array(n)}
    const SL=MWG.SL,SR=MWG.SR,L=MWG.L,R=MWG.R;for(let i=0;i<use;i++){const k=(from+i)&M;SL[i]=L[k];SR[i]=R[k]}
    mwgRec(SL.length===use?SL:SL.subarray(0,use),SR.length===use?SR:SR.subarray(0,use),0,use,NBM.sr||48000);return}
  const T=pr2MapTap();if(!T)return;const ct=ctx.currentTime,el=ct-MWG.ct;if(!(el>0))return;MWG.ct=ct;const sr=ctx.sampleRate;
  for(const a of T)if(a.fftSize!==32768)try{a.fftSize=32768}catch(e){}
  const n=T[0].fftSize;if(!MWG.BL||MWG.BL.length!==n){MWG.BL=new Float32Array(n);MWG.BR=new Float32Array(n)}T[0].getFloatTimeDomainData(MWG.BL);T[1].getFloatTimeDomainData(MWG.BR);
  const use=Math.max(1,Math.min(n,Math.round(el*sr)));mwgRec(MWG.BL,MWG.BR,n-use,use,sr)}catch(e){if(!MWG.err){MWG.err=1;console.error('task MWG',e)}}}
{const _r=lfSgRec;lfSgRec=function(){if(mwgOn()){mwgPump();return}return _r.apply(this,arguments)}}
{const f=()=>{requestAnimationFrame(f);mwgPump()};requestAnimationFrame(f);setInterval(mwgPump,100)}
window.MWG_HOOKS={st:MWG,pump:mwgPump};
/* ===== end task MWG ===== */
'''
s=s.replace(A,A+B)
# the performance report: the new recorder's numbers
R0="L.push('  recordings since the app started: '+PR2W.n+"
assert s.count(R0)==1
s=s.replace(R0,"if(typeof MWG==='object'&&mwgOn())L.push('  recorder (task MWG, every frame + 100 ms timer): '+MWG.n+' recordings · longest wait between two: '+pr2F(MWG.max,0)+' ms · stretches spread over missed columns: '+MWG.str+' · engine samples filled in: '+MWG.fill);"+R0)
open(p,'w',encoding='utf-8').write(s);print('ok')
