/* The worklet: the Cortex Live tracker on every input sample, one frame every 4 ms to the page: {t: the frame's time (s, audio clock),
   m: pitch (midi, 0 none), v: voiced, per, db, dl: seconds the pitch window reaches back} plus the beatbox features of the old al-vc
   (zero crossings, high-frequency share, low-pass share), so Drums mode works the same. */
function sngWLF(){
 const V=vxCore(),K=sngCore();
 registerProcessor('al-sng',class extends AudioWorkletProcessor{
  constructor(){super();this.low=true;this.port.onmessage=e=>{if(e.data&&'low' in e.data){this.low=!!e.data.low;K.trkLow(this.T,this.low)}};this.R=K.mkRs(sampleRate);this.T=K.mkTrk(true);this.D=V.mkDec(sampleRate);this.px=0;this.ss=0;this.sdf=0;this.sl=0;this.zc=0;this.n=0;this.i=0}
  process(ins){const x=ins[0]&&ins[0][0];if(!x)return true;const T=this.T,R=this.R,me=this,dly=R.delay/sampleRate;
   const out=y=>{if(K.trkPush(T,y)){const n=me.n||1,en=me.ss+1e-12;me.port.postMessage({t:currentTime+(me.i+1)/sampleRate-dly,m:T.voiced?K.midi(T.f0):0,v:T.voiced,per:T.per,db:T.db,dl:T.voiced?T.win:0,
     zc:me.zc/n*sampleRate/48000,hf:me.sdf/en*Math.pow(sampleRate/48000,2),lf:me.sl/en});me.ss=0;me.sdf=0;me.sl=0;me.zc=0;me.n=0}};
   for(let i=0;i<x.length;i++){const s=x[i],z=V.decStep(this.D,s);this.ss+=s*s;const df=s-this.px;this.sdf+=df*df;this.sl+=z*z;if((s>=0)!==(this.px>=0))this.zc++;this.px=s;this.n++;this.i=i;K.rsPush(R,s,out)}
   return true}})}
const SNGWL='(()=>{const vxCore='+vxCore.toString()+';const sngCore='+sngCore.toString()+';('+sngWLF.toString()+')()})();';
const SNG={K:sngCore(),S:null,tk:null,lastB:null,
 /* response: frames to start a note, to change it, of silence to end it (4 ms each) */
 RESP:{fast:[3,4,12],balanced:[5,6,15],steady:[10,10,25]}};
function sngOn(){return !UI.sngOld}
function sngSnap(m,prev){const k=ftvcKey();return k?VXC.snap(m,k.root,k.sc,prev==null?0:prev,.2):Math.round(m)}
function sngSeg(){const c=ftvcCfg(),r=SNG.RESP[c.resp]||SNG.RESP.balanced;return SNG.K.mkSeg({on:r[0],ch:r[1],rel:Math.max(r[2],Math.round(c.relMs/4)),gate:c.gate,dev:.62,scoop:18,dip:12,back:.75,snap:sngSnap})}
function sngCfgSend(){if(FTVC.node&&sngOn())FTVC.node.port.postMessage({low:ftvcCfg().voice!=='high'})}
/* the live notes: the same note on / off of Sing to notes (sound, chords, octave, writing), fed by the new note finder */
function sngRetune(p,db,t0){const C=FTVC.cur;if(C){for(const k of C.keys){ftvcSilent(k);const h=FTVC.held.get(k);if(h&&FTVC.o){FTVC.o.c.notes=FTVC.o.c.notes.filter(n=>n!==h.n);FTVC.held.delete(k)}}FTVC.cur=null}ftvcNoteOn(p,db,t0)}
function sngFrame(f){const c=ftvcCfg();if(c.mode==='drums'||!sngOn()){ftvcFrame(f);return}
 FTVC.db=f.db;const tf=f.t-f.dl*.75;FTVC.trace.push([f.t,f.v&&f.db>c.gate?f.m:0,f.db]);if(FTVC.trace.length>1000)FTVC.trace.shift();
 if(FTVC.cal){FTVC.cal.push(f.db);if(FTVC.cal.length>=300){const a=FTVC.cal,m=a.reduce((x,y)=>x+y,0)/a.length;c.gate=Math.round(Math.max(-70,Math.min(-22,m+14)));FTVC.cal=null;ftvcSave();ftvcPaint();toast('Room noise measured. The gate is now at '+c.gate+' dB.')}}
 const sig=c.resp+'|'+c.gate+'|'+c.relMs+'|'+c.key+'|'+c.root+'|'+c.scale;if(!SNG.S||SNG.sig!==sig){if(SNG.S)for(const e of SNG.K.segEnd(SNG.S,f.t))if(e.k==='off')ftvcNoteOff(e.t);SNG.S=sngSeg();SNG.sig=sig}
 /* the song looped back while recording: end what sounds, start a new part of the take */
 if(play.on&&FTVC.rec){const b=ftvcBeat(Math.max(0,ctx.currentTime-f.t));if(SNG.lastB!=null&&b<SNG.lastB-.5){for(const e of SNG.K.segEnd(SNG.S,f.t))if(e.k==='off')ftvcNoteOff(e.t);if(SNG.tk)SNG.tk.push([])}SNG.lastB=b;
  if(SNG.tk&&!play.counting){const P=SNG.tk[SNG.tk.length-1];if(P.length<60000)P.push({t:f.t,m:f.m,v:f.v,db:f.db,dl:f.dl,b})}}
 for(const e of SNG.K.segFrame(SNG.S,f)){if(e.k==='on')ftvcNoteOn(e.p,e.db,e.t);else if(e.k==='off')ftvcNoteOff(e.t);else if(e.k==='tune')sngRetune(e.p,f.db,e.t)}
 if(FTVC.cur&&FTVC.rec)ftvcGrow(f.v?f.t:SNG.S.last||f.t)}
/* Record starts: an empty take; Record stops: the take is decoded again with look-ahead and replaces what was written live */
function sngTakeStart(){SNG.tk=sngOn()&&ftvcCfg().mode!=='drums'?[[]]:null;SNG.lastB=null;SNG.S=null;SNG.w0=FTVC.o?new Set(FTVC.o.c.notes):null}
function sngTakeEnd(){const T=SNG.tk,o=FTVC.o;SNG.tk=null;SNG.S=null;if(!T||!o||!SNG.w0)return 0;const c=ftvcCfg(),q=c.quant,shift=12*(c.oct|0),bps=S.bpm/60,a=o.c.off||0,z=a+o.c.len,add=[];
 for(const P of T){if(P.length<10)continue;const N=SNG.K.take(P,{gate:c.gate,back:.75,minS:Math.max(.03,c.minMs/1000),dip:10,snap:sngSnap});
  const bAt=t=>{let i=0,j=P.length-1;while(j-i>1){const h=(i+j)>>1;if(P[h].t<=t)i=h;else j=h}const f=Math.abs(P[i].t-t)<Math.abs(P[j].t-t)?P[i]:P[j];return f.b+(t-f.t)*bps};
  for(const n of N){const s=ftvcQ(ftvcLocal(o,bAt(n.t0)),q),e=ftvcLocal(o,bAt(n.t1));if(s<a-1e-6||s>=z)continue;let l=Math.max(1/16,ftvcQ(e-s,q>0?q:0));l=Math.min(l,z-s);
   const v=c.vel?Math.max(.3,Math.min(1,(n.db+50)/40)):.85,ps=c.mode==='chords'?ftvcChord(n.p,c.chord,ftvcKey()):[n.p];if(c.mode==='chords'&&c.bass)ps.unshift(ps[0]-12);
   for(const p of ps)add.push({id:rid(),p:p+shift,s:+s.toFixed(5),l:+l.toFixed(5),v:+v.toFixed(3)})}}
 /* nothing found while something was written live: keep the live notes */
 if(!add.length)return 0;o.c.notes=o.c.notes.filter(n=>SNG.w0.has(n)).concat(add);SNG.w0=null;return add.length}
SNG.core=sngCore;FT_HOOKS.sing={state:SNG,frame:sngFrame,takeEnd:sngTakeEnd,on:sngOn};
/* ===== end task SNG1 ===== */
