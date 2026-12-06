#!/usr/bin/env python3
"""Task MQ (the user, 6 Dec 2026): the master loudness map reacts at once and says when it is up to date.
Run from the repository root: python3 tools/design-lab/mq/mq1.py   (asserts unique anchors; re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task MQ 1' in s: sys.exit('already applied')

def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:90])
    s = s.replace(a, b)

def span(a, z, new):
    """replace from the start of anchor a up to (not including) anchor z"""
    global s
    assert s.count(a) == 1, (s.count(a), a[:90]); assert s.count(z) == 1, (s.count(z), z[:90])
    i, j = s.index(a), s.index(z); assert i < j
    s = s[:i] + new + s[j:]

# 1) the estimate: measured cells follow an edit at once (scaled by how much the estimate moved), until they are measured again
span("function mapEstimate(){", "function mapSchedule(ms){", r"""function mapEstimate(){if(!S.tracks.length)return;const D=mapAlloc();if(!D)return;const N=D.N,nch=Math.ceil(D.end/MAPCH),need=[],H=mpqHashes(D);for(let ci=0;ci<nch;ci++){const hs=H[ci];
    if(D.h[ci]===hs&&D.sf[ci]){/* task MQ 1: the edit was taken back (undo): the measurement is valid again, shown at once; a piece whose values were replaced by a guess is measured again */
      if(D.sf[ci]===2)D.h[ci]=0;else{const a=ci*MAPCH*4,b=Math.min(N,(ci+1)*MAPCH*4);for(let q=a;q<b;q++){mpqScale(D,q,1);if(D.st[q]===3)D.st[q]=2}D.sf[ci]=0;MPQ.gen++;MPQ.lu=1;dirty=true}}
    if(D.h[ci]!==hs){need.push(ci);if(MPK.hs&&MPK.hs[ci]!==undefined&&MPK.hs[ci]!==hs)MPK.fill(0,ci*MAPCH*4,Math.min(MPK.length,(ci+1)*MAPCH*4));(MPK.hs=MPK.hs||[])[ci]=hs}}
  MPQ.todo=need.length;MPQ.nch=nch;if(!need.length&&MAP.A&&MAP.A.length===N){if(MPQ.lu){MPQ.lu=0;mapLU(D)}return}
  const A=new Float32Array(N),LO=new Float32Array(N),MD=new Float32Array(N),HI=new Float32Array(N),solo=S.tracks.some(t=>t.solo),spb=60/S.bpm;
  const add=(q,a,fl,fm,fh)=>{if(q<0||q>=N||!(a>=0)||!isFinite(a))return;A[q]+=a;const e=a*a;LO[q]+=e*fl;MD[q]+=e*fm;HI[q]+=e*fh};
  for(const t of S.tracks){if(solo?!t.solo:t.mute)continue;let ag=1,am=false;{/* task MQ 1: the groups a track plays through count too (their faders and mutes) */let p=t,k=0;while(k++<8){let gp=null;try{gp=mxDestT(p)}catch(e){}if(!gp||gp===t)break;ag*=gp.vol;if(gp.mute)am=true;p=gp}}if(am)continue;const I=t.inst,pr=I&&I.preset,tg=ag*t.vol*(I&&I.gain!=null?Math.min(1.2,I.gain*1.4):.8);
    for(const c of t.clips){if(c.mute)continue;const q0=Math.max(0,Math.floor(c.start*4)),q1=Math.min(N,Math.ceil((c.start+c.len)*4));
      if(c.notes){const perc=pr==='kick'||pr==='drums'||pr==='perc'||pr==='pluck'||pr==='keys'||/^z/.test(pr||''),sfx=pr==='sfx';
        for(const n of c.notes){if(n.m||n.s<c.off||n.s>=c.off+c.len)continue;const nb=c.start+n.s-c.off,ln=Math.min(n.l,c.off+c.len-n.s),f=440*Math.pow(2,(n.p-69)/12);let fl=f<200?1:f<500?.4:.12,fm=f<200?.15:f<2000?.7:.3,fh=f<2000?.1:.7;
          if(pr==='kick'){fl=1;fm=.1;fh=.05}else if(pr==='drums'||/^z/.test(pr||'')){if(n.p===36||n.p===35){fl=1;fm=.1;fh=.05}else if(n.p>=42&&n.p<=46||n.p>=49){fl=0;fm=.15;fh=1}else{fl=.1;fm=1;fh=.4}}else if(pr==='perc'){fl=.15;fm=1;fh=.35}else if(sfx){fl=.1;fm=.6;fh=1}
          const s0=Math.floor(nb*4),s1=Math.min(N,Math.ceil((nb+ln)*4)),base=n.v*tg;for(let q=Math.max(0,s0);q<Math.max(s1,s0+1)&&q<N;q++){const u=(q-s0)/4;let a=base;if(perc)a*=Math.exp(-u/(pr==='kick'?.35:pr==='drums'?.2:.8));else if(sfx){const w=Math.max(.25,ln);a*=.35+.65*Math.min(1,(q-s0)/4/w)}else a*=u<.1?.7+u*3:1;if(q<q0||q>=q1)continue;add(q,a*(pr==='kick'||pr==='drums'?1:.75),fl,fm,fh)}}}
      else{const B=srcView(c);if(!B||!B.buf)continue;const ch=B.buf.getChannelData(0),sr=B.buf.sampleRate,g=(c.gain!=null?c.gain:1)*t.vol*ag;for(let q=q0;q<q1;q++){const sb=c.off+(q/4-c.start),i0=Math.floor(sb*spb*sr),i1=Math.floor((sb+.25)*spb*sr);if(i1<0||i0>=ch.length)continue;let pk=0;const st=Math.max(1,Math.floor((i1-i0)/48));for(let i=Math.max(0,i0);i<Math.min(ch.length,i1);i+=st){const v=Math.abs(ch[i]);if(v>pk)pk=v}add(q,pk*g,.34,.33,.33)}}}}
  MAP.A=A;
  for(const ci of need){const a=ci*MAPCH*4,b=Math.min(N,(ci+1)*MAPCH*4);let lost=0,was=0;for(let q=a;q<b;q++){const gs=()=>{const v=Math.min(1.6,A[q]*.55);D.mx[q]=v;D.mn[q]=-v*.92;D.lo[q]=LO[q];D.mid[q]=MD[q];D.hi[q]=HI[q];const r=A[q]*.3;D.ms[q]=r*r*2;D.pk[q]=v};
      if(D.st[q]>=2){was=1;/* task MQ 1: measured before. The real measurement stays (shown dimmed) and follows the edit at once: it is scaled by how much the estimate of this cell moved
          (a fader, a mute, notes added or removed), so the map answers while you drag; the new measurement then replaces it. Where there was silence before, the estimate itself is shown */
        const e=D.es[q];if(e>1e-6)mpqScale(D,q,Math.min(4,Math.max(.001,A[q]/e)));else if(A[q]>1e-6||D.sc[q]<0){gs();D.sc[q]=-1;lost=1}D.st[q]=3;continue}
      gs();D.st[q]=1}
    if(was)D.sf[ci]=lost?2:1}
  MPQ.lu=0;MPQ.gen++;mapLU(D);dirty=true}
/* ===== task MQ 1 (the user, 6 Dec 2026: "improve the loudness map so it is basically instant ... it's just loading all the time and you don't really know if it's already loaded ... it needs to be dynamic",
   without taking much CPU). What changed, all inside the map's own code (no sound engine change; the pieces are still rendered by renderMix in its fast mode at 11 kHz):
   - an edit shows at once: measured cells are scaled by how much the instant estimate moved (mapEstimate above), and an undo brings the old measurement straight back;
   - only what is heard in the map's render makes a piece out of date: effect settings are not part of it (the fast render never had effects), so turning an effect knob no longer re-measures the song;
   - measuring no longer stops while the song plays or while the mouse moves: one piece at a time, nearest to the playhead (playing) or to the middle of the view (stopped), with a pause after each
     piece (longer while playing: at least 0.7 s, six times the piece's own render time), and it waits during a drag and while scrolling;
   - the piece list is looked at again before every piece, so a new edit is measured next instead of after the whole pass;
   - the lane says what it is doing: "updating 63 %" or "up to date" (mpqState), and it checks by itself every 2 s that nothing was missed. ===== */
const MPQ={gen:0,chg:0,run:0,dn:0,dt:0,todo:0,nch:0,hk:null,hg:-1,ht:0,lu:0,chk:0};
addEventListener('pointerdown',()=>{MPQ.dn=1;MPQ.dt=performance.now()},{passive:true,capture:true});for(const k of['pointerup','pointercancel','blur'])addEventListener(k,()=>{MPQ.dn=0},{passive:true,capture:true});
/* a drag or a scroll is going on (a pointer that went down and was never seen coming up stops counting after 4 s without movement) */
function mpqHands(){const n=performance.now();return(MPQ.dn&&n-Math.max(MPQ.dt,LPTR||0)<4000)||n-(LWH||0)<300}
/* every piece's fingerprint, worked out once per change (and, while stopped, at most 2 s old, for a change that did not announce itself; while playing only an announced change counts, so values that playback itself moves never start a measurement) */
function mpqHashes(D){const nch=Math.ceil(D.end/MAPCH),n=performance.now();if(MPQ.hk&&MPQ.hg===MPQ.chg&&MPQ.hk.length===nch&&MPQ.hb===S.bpm&&(play.on||n-MPQ.ht<2000))return MPQ.hk;const SG=mapSigs(),H=[];for(let ci=0;ci<nch;ci++)H.push(mapHash(ci,SG));MPQ.hk=H;MPQ.hg=MPQ.chg;MPQ.hb=S.bpm;MPQ.ht=n;return H}
/* one cell's measured values brought to the scale r (1 = as measured) */
function mpqScale(D,q,r){const o=D.sc[q];if(!(o>0)||o===r)return;const f=r/o,f2=f*f;D.ms[q]*=f2;D.lo[q]*=f2;D.mid[q]*=f2;D.hi[q]*=f2;D.pk[q]*=f;D.mn[q]*=f;D.mx[q]*=f;D.sc[q]=r}
const mpqWait=ms=>new Promise(r=>setTimeout(r,ms));
/* the state, written after the lane's own label: how much of the song is measured for the song as it is now */
function mpqState(g,w,h){const MH=mshOf(),y=AY+TOTH+MSY0-V.y;if(y>h||y+MH<AY)return;const D=MAP.d,n=performance.now();
  if(D&&!MPQ.run&&!MAP.tm&&!MAP.et&&n-MPQ.chk>2000&&AOS.fg&&!IBCTX&&!play.on){MPQ.chk=n;try{const H=mpqHashes(D);let t=0;for(let ci=0;ci<H.length;ci++)if(D.h[ci]!==H[ci])t++;MPQ.todo=t;MPQ.nch=H.length;if(t)mapSchedule(60)}catch(e){}}
  if(MH<30||!D)return;const view=UI.mapView||'loud';g.save();g.font='600 9px Inter,system-ui,sans-serif';const x=Math.max(X0,0)+10+g.measureText('MASTER · '+({loud:'loudness map',wave:'waveform',color:'colour waveform',outline:'outline waveform'}[view]||'')).width,nch=Math.max(1,MPQ.nch),todo=Math.min(nch,MPQ.todo);
  if(todo>0){g.fillStyle='rgba(255,255,255,.5)';g.fillText(' · updating '+Math.min(99,Math.floor((nch-todo)/nch*100))+' %',x,y+11)}else{g.fillStyle='rgba(62,207,142,.8)';g.fillText(' · up to date',x,y+11)}g.restore()}
{const _d=drawMasterLane;drawMasterLane=function(g,w,h){const r=_d.apply(this,arguments);try{mpqState(g,w,h)}catch(e){}return r}}
/* the glass engine's copy of the lane is rebuilt when the map's values change (its own check only counts measured cells, and not while playing) */
{const _q=uvXQuick;uvXQuick=function(){return gleStr(_q.apply(this,arguments),'mq'+MPQ.gen)}}
""")

# 2) scheduling: the estimate after 30 ms, measuring after 150 ms, also while playing
span("function mapSchedule(ms){", "const MAPCH=16,MAPPRE=1;", r"""function mapSchedule(ms){MPQ.chg++;if(!MAP.et)MAP.et=setTimeout(()=>{MAP.et=0;try{mapEstimate()}catch(e){}},30);clearTimeout(MAP.tm);MAP.tm=setTimeout(()=>{MAP.tm=0;if(MPQ.run){MAP.again=1;return}if(IBCTX)return;mapAnalyze()},ms||150)}
""")

# 3) effects are not in the map's render (renderMix fast mode builds no effects): they do not make a piece out of date
rep("m.set(t.id,JSON.stringify([t.id,mod.has('t:'+t.id+':vol')?'~':t.vol,mod.has('t:'+t.id+':pan')?'~':t.pan,t.mute,t.solo,fx,inst]))}return m};",
    "m.set(t.id,JSON.stringify([t.id,mod.has('t:'+t.id+':vol')?'~':t.vol,mod.has('t:'+t.id+':pan')?'~':t.pan,t.mute,t.solo,inst]))}return m};/* task MQ 1: without the effects (fx above is no longer used): the map's fast render has none */")

# 4) the data: the estimate at the time of measuring (es), the scale now applied (sc), per piece 'shown scaled' (sf)
rep("function mapNewD(N,end,bpm){const F=n=>new Float32Array(n);return{N,mn:F(N),mx:F(N),lo:F(N),mid:F(N),hi:F(N),ms:F(N),pk:F(N),lu:F(N).fill(-120),st:new Uint8Array(N),end,bpm,h:[]}}",
    "function mapNewD(N,end,bpm){const F=n=>new Float32Array(n);return{N,mn:F(N),mx:F(N),lo:F(N),mid:F(N),hi:F(N),ms:F(N),pk:F(N),lu:F(N).fill(-120),st:new Uint8Array(N),es:F(N),sc:F(N).fill(1),end,bpm,h:[],sf:[]}}")
rep("for(const k of['mn','mx','lo','mid','hi','ms','pk','lu','st'])if(O[k])D[k].set(O[k].subarray(0,n));D.h=O.h.slice(0,Math.ceil(n/(MAPCH*4)))}",
    "for(const k of['mn','mx','lo','mid','hi','ms','pk','lu','st','es','sc'])if(O[k])D[k].set(O[k].subarray(0,n));D.h=O.h.slice(0,Math.floor(n/(MAPCH*4)));D.sf=(O.sf||[]).slice(0,D.h.length)}")

# 5) measuring: one piece at a time, the list looked at again before each, paced, also while playing
span("async function mapAnalyze(){", "const MPK=new Float32Array(4*4000);", r"""async function mapAnalyze(){const end=mapSongEnd();if(!end||!S.tracks.length)return;if(MPQ.run){MAP.again=1;return}MPQ.run=1;dirty=true;const bpm=S.bpm,N=Math.ceil(end*4);
  if(!MAP.d||MAP.d.N!==N||MAP.d.bpm!==bpm)MAP.d=mapGrow(MAP.d,N,end,bpm);
  const D=MAP.d,nch=Math.ceil(end/MAPCH),sr=11025,spq=sr*60/bpm/4,k1=1-Math.exp(-6.2832*200/sr),k2=1-Math.exp(-6.2832*2000/sr),bad=new Set();let back=0;
  try{for(;;){if(!AOS.fg){back=1;MAP.again=1;break}if(S.bpm!==bpm||MAP.d!==D||IBCTX||mapSongEnd()!==end){MAP.again=1;break}
      if(MAP.et||!MAP.A||MAP.A.length!==N){clearTimeout(MAP.et);MAP.et=0;try{mapEstimate()}catch(e){}if(MAP.d!==D){MAP.again=1;break}}
      /* the next piece: out of date and nearest to where you listen (ahead of the playhead first) or look */
      const H=mpqHashes(D),cur=play.on?curDisp()/MAPCH:(V.x+arrW/V.ppb/2)/MAPCH;let ci=-1,bd=1e9,todo=0;for(let c=0;c<nch;c++){if(D.h[c]===H[c])continue;todo++;if(bad.has(c))continue;const m=c+.5-cur,d=play.on&&m<-.5?-m+nch:Math.abs(m);if(d<bd){bd=d;ci=c}}
      MPQ.todo=todo;MPQ.nch=nch;if(ci<0)break;const hs=H[ci],t0=performance.now(),q0=ci*MAPCH*4,qN=Math.min(N,(ci+1)*MAPCH*4),A0=MAP.A.slice(q0,qN);
      try{const b0=Math.max(0,ci*MAPCH-mapPre(ci*MAPCH)),b1=Math.min(end,(ci+1)*MAPCH),buf=await renderMix(sr,b0,b1,0,false,null,true);if(MAP.d!==D)break;
        const L=buf.getChannelData(0),R=buf.getChannelData(buf.numberOfChannels>1?1:0),KL=kFilter(L,sr),KR=buf.numberOfChannels>1?kFilter(R,sr):KL,off=(ci*MAPCH-b0)*60/bpm*sr,n=qN-q0;
        const mn=new Float32Array(n),mx=new Float32Array(n),lo=new Float32Array(n),md=new Float32Array(n),hi=new Float32Array(n),ms=new Float32Array(n),pk=new Float32Array(n),cn=new Float32Array(n);let l1=0,l2=0;
        for(let i=Math.max(0,Math.floor(off-spq*2));i<L.length;i++){const x=(L[i]+R[i])*.5;l1+=k1*(x-l1);l2+=k2*(x-l2);if(i<off)continue;const q=Math.floor((i-off)/spq);if(q>=n)break;
          if(x<mn[q])mn[q]=x;if(x>mx[q])mx[q]=x;lo[q]+=l1*l1;const m=l2-l1;md[q]+=m*m;const hh=x-l2;hi[q]+=hh*hh;ms[q]+=KL[i]*KL[i]+KR[i]*KR[i];cn[q]++;const a=Math.max(Math.abs(L[i]),Math.abs(R[i]));if(a>pk[q])pk[q]=a}
        for(let q=0;q<n;q++){const Q=q0+q;D.mn[Q]=mn[q];D.mx[Q]=mx[q];D.lo[Q]=lo[q];D.mid[Q]=md[q];D.hi[Q]=hi[q];D.ms[Q]=cn[q]?ms[q]/cn[q]:0;D.pk[Q]=pk[q];D.st[Q]=2;D.es[Q]=A0[q];D.sc[Q]=1}
        D.h[ci]=hs;D.sf[ci]=0;MPQ.todo=Math.max(0,todo-1);MPQ.gen++;mapLU(D);dirty=true;
        if(MAP.et){/* edited while this piece was rendered: what was just measured follows the edit at once and is measured again */clearTimeout(MAP.et);MAP.et=0;try{mapEstimate()}catch(e){}if(MAP.d!==D)break}
      }catch(err){/* one piece failing never blanks the map: its old values stay and it is tried again next time */bad.add(ci);console.warn('AudioLab loudness map: piece',ci,err)}
      /* pacing: stopped, one piece per idle gap; playing, a pause of at least 0.7 s (six times the piece's render time, at most 3 s) so playback and scrolling keep their frames; never during a drag or a scroll */
      const T=performance.now()-t0;await new Promise(r=>(window.requestIdleCallback||setTimeout)(r,{timeout:200}));
      const gap=play.on?Math.min(3000,Math.max(700,6*T)):performance.now()-(LPTR||0)<250?200:0;if(gap)await mpqWait(gap);while(mpqHands())await mpqWait(120)}
  }catch(e){}finally{MPQ.run=0;dirty=true;MPQ.bk=bad.size?Math.min(12,(MPQ.bk||0)+1):0;/* in the background nothing is scheduled: the lane's own check (mpqState) starts it again when the app is in front; a piece that keeps failing is tried again ever more slowly */if(back)MAP.again=0;else if(MAP.again||bad.size){MAP.again=0;mapSchedule(bad.size?5000*MPQ.bk:400)}}}
""")

io.open(P, 'w', encoding='utf-8').write(s)
print('task MQ 1 applied')
