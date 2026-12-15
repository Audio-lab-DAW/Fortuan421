/* ===== task SNG2 (16 Dec 2026): the Sing device. Put it on an instrument track, press Listen and sing: the track's own instrument (shown
   inside Sing: "Plays ...", Instrument... changes it) plays your voice live. docs/sing/sing-plan.md stage 2.
   A MIDI device (ND, midi:1, passes the track's clip notes through untouched). The voice goes through the SNG1 worklet ('al-sng', the
   Cortex Live tracker) and SNG1's note finder (sngCore mkSeg/segFrame) with the device's response; notes play through voiceOn, so in the
   desktop app they already reach 421Thalamus as live notes (and Glide as pitch bend there). While the track is armed and Record runs the
   notes are recorded into the take like keyboard notes. One Sing listens at a time. No loop, timer or canvas of its own: the display is
   drawn by the device display engine (VIZX). Stage 3 moves the tracker into 421Thalamus for the lowest latency. */
const SGD={f:null,t:null,st:null,src:null,node:null,mute:null,S:null,trace:[],hs:new Map(),cur:null,rec:null,bend:0,db:-100,msg:'',
 RESP:{instant:[1,3,12],fast:[2,4,12],steady:[5,6,15]}};
function sgdTrack(f){return S.tracks.find(t=>t.fx&&t.fx.includes(f))||null}
function sgdSnap(f){const p=f.p;let k=null;if(p.key==='project'){try{k=FT_HOOKS.projectKey()}catch(e){}}const sc=k&&SCALES[k.scale];return sc?(m,prev)=>VXC.snap(m,k.root|0,sc,prev==null?0:prev,.2):null}
function sgdSeg(f){const p=f.p,r=SGD.RESP[p.resp]||SGD.RESP.fast;return SNG.K.mkSeg({on:r[0],ch:r[1],rel:Math.max(r[2],Math.round((p.rel||60)/4)),gate:p.gate!=null?p.gate:-48,dev:.62,scoop:18,dip:12,back:.75,snap:sgdSnap(f)})}
async function sgdStart(f,t){if(SGD.f===f)return true;sgdStop();t=t||sgdTrack(f);if(!t||t.kind!=='inst'){toast('Sing goes on an instrument track.');return false}
 try{ensureCtx();if(ctx.state!=='running')await ctx.resume();if(!ctx.audioWorklet)throw new Error('worklet');
  if(!ctx._sng){const u=URL.createObjectURL(new Blob([SNGWL],{type:'application/javascript'}));ctx._sng=ctx.audioWorklet.addModule(u)}await ctx._sng;
  const st=await navigator.mediaDevices.getUserMedia(inCons()),src=ctx.createMediaStreamSource(st),nd=new AudioWorkletNode(ctx,'al-sng',{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[1],channelCount:1,channelCountMode:'explicit'}),mu=ctx.createGain();
  mu.gain.value=0;src.connect(nd);nd.connect(mu);mu.connect(ctx.destination);nd.port.postMessage({low:f.p.range!=='high'});
  Object.assign(SGD,{f,t,st,src,node:nd,mute:mu,S:sgdSeg(f),trace:[],cur:null,rec:null,bend:0,sig:sgdSig(f)});nd.port.onmessage=e=>{try{sgdFrame(e.data)}catch(err){console.warn('Sing',err)}};
  f.p._live=true;if(!UI.sgdHp){UI.sgdHp=1;try{saveUI()}catch(e){}toast('Sing: use headphones, so the speakers do not feed back into the microphone.')}}
 catch(e){sgdStop();toast('The microphone could not be opened. Allow audio input for Fortuan first.');return false}
 try{renderFx()}catch(e){}return true}
function sgdStop(){const f=SGD.f;sgdAllOff(ctx?ctx.currentTime:0);try{SGD.node&&SGD.node.disconnect();SGD.src&&SGD.src.disconnect();SGD.mute&&SGD.mute.disconnect()}catch(e){}
 try{SGD.st&&SGD.st.getTracks().forEach(x=>x.stop())}catch(e){}Object.assign(SGD,{f:null,t:null,st:null,src:null,node:null,mute:null,S:null,cur:null,trace:[]});if(f){f.p._live=false;try{renderFx()}catch(e){}}}
function sgdSig(f){const p=f.p;return[p.resp,p.gate,p.rel,p.key,p.range].join('|')}
/* the sounding note: one voiceOn per note; Glide bends it toward the exact sung pitch in the desktop app (pitch bend, +-2 semitones) */
function sgdVel(f,db){const a=(f.p.vel!=null?f.p.vel:100)/100;return Math.max(.05,Math.min(1,.85*(1-a)+a*Math.max(.3,Math.min(1,(db+50)/40))))}
function sgdNoteOn(p,db,tb){const f=SGD.f,t=SGD.t;if(!f||!t)return;const q=Math.max(0,Math.min(127,p+12*(f.p.oct|0))),v=sgdVel(f,db);let h=null;try{h=voiceOn(t,q,v)}catch(e){}
 SGD.cur={p,q,v,h,b:tb};sgdBend(0,true)}
function sgdNoteOff(tf){const C=SGD.cur;if(!C)return;SGD.cur=null;try{C.h&&C.h.off()}catch(e){}
 if(C.b!=null&&REC.on&&SGD.t&&SGD.t.arm&&play.on&&!play.counting){let e=sgdBeat(tf);if(e<C.b&&S.loop)e=loopB();const l=e-C.b;if(l>=1/32){const id=SGD.t.id;if(!REC.notes.has(id))REC.notes.set(id,[]);REC.notes.get(id).push({p:C.q,s:Math.max(0,C.b),l,v:+C.v.toFixed(3)})}}}
function sgdAllOff(tf){sgdNoteOff(tf);sgdBend(0,true)}
function sgdBeat(tf){return curDisp()-Math.max(0,ctx.currentTime-tf)*S.bpm/60}
function sgdBend(st,force){const t=SGD.t;if(!t)return;const v=Math.max(-1,Math.min(1,st/2));if(!force&&Math.abs(v-SGD.bend)<.01)return;SGD.bend=v;try{if(typeof nbLiveOk==='function'&&nbLiveOk(t)){const A=nbApi();A.live({n:String(t.id),t:'bend',v})}}catch(e){}}
function sgdFrame(d){const f=SGD.f,t=SGD.t;if(!f||!t)return;
 if(!f.on||!t.fx.includes(f)||!S.tracks.includes(t)){sgdStop();return}
 SGD.db=d.db;SGD.trace.push([d.t,d.v&&d.db>(f.p.gate!=null?f.p.gate:-48)?d.m:0,SGD.cur?SGD.cur.p:0]);if(SGD.trace.length>800)SGD.trace.splice(0,200);
 const sig=sgdSig(f);if(sig!==SGD.sig){sgdAllOff(d.t);SGD.S=sgdSeg(f);SGD.sig=sig;try{SGD.node.port.postMessage({low:f.p.range!=='high'})}catch(e){}}
 const rec=REC.on&&t.arm&&play.on&&!play.counting;
 for(const e of SNG.K.segFrame(SGD.S,d)){if(e.k==='on')sgdNoteOn(e.p,e.db,rec?sgdBeat(e.t):null);else if(e.k==='off')sgdNoteOff(e.t);else if(e.k==='tune'){const b=SGD.cur?SGD.cur.b:null;sgdNoteOff(d.t);sgdNoteOn(e.p,d.db,b)}}
 if(SGD.cur&&d.v&&(f.p.glide|0)>0){const st=(d.m-SGD.S.tune-SGD.cur.p)*(f.p.glide/100);sgdBend(st)}}
/* the display: the sung pitch (thin) and the note played (bright) over the last 3 s, what plays inside Sing, the delay */
function sgdDraw(g,w,h,f){vbg(g,w,h);const t=sgdTrack(f),on=SGD.f===f;if(f.p._live&&!on)f.p._live=false;
 const inst=t&&t.inst?((PRESETS[t.inst.preset]||{}).name||t.inst.name||t.inst.preset||'the instrument'):'nothing yet';
 txt(g,'PLAYS',10,14,'rgba(255,255,255,.4)',8);txt(g,inst,44,14,'#e9ecf3',10);
 if(!on){txt(g,'Press Listen and sing or hum: '+inst+' follows your voice. Use headphones.',10,h-10,'rgba(255,255,255,.4)',9);return}
 const now=ctx.currentTime,tr=SGD.trace,ms=[];for(const x of tr)if(x[0]>now-3&&x[1]>0)ms.push(x[1]);let lo=48,hi=76;if(ms.length){const a=Math.min(...ms),b=Math.max(...ms);lo=Math.min(lo,Math.floor(a)-2);hi=Math.max(hi,Math.ceil(b)+2);if(hi-lo>36){lo=Math.round(ms[ms.length-1]-18);hi=lo+36}}
 const top=22,bot=h-16,Y=m=>bot-(m-lo)/(hi-lo)*(bot-top),X=tt=>(tt-(now-3))/3*w;
 for(let m=lo;m<=hi;m++)if(((m%12)+12)%12===0){g.fillStyle='rgba(255,255,255,.07)';g.fillRect(0,Y(m),w,1);txt(g,'C'+(m/12-1),2,Y(m)-2,'rgba(255,255,255,.25)',7)}
 const line=(k,col,lw)=>{g.strokeStyle=col;g.lineWidth=lw;g.beginPath();let open=false;for(const x of tr){if(x[0]<now-3)continue;if(x[k]>0){const y=Y(x[k]);open?g.lineTo(X(x[0]),y):g.moveTo(X(x[0]),y);open=true}else open=false}g.stroke()};
 line(1,'rgba(255,255,255,.45)',1);line(2,'#3ecf8e',3);
 if(SGD.cur){const p=SGD.cur.q;txt(g,FTVCN[((p%12)+12)%12]+Math.floor(p/12-1),w-10,14,'#fff',12,'right')}
 txt(g,sgdLatText(f,t),10,h-5,'rgba(255,255,255,.35)',8)}
/* the read-out under the trace (task SNG3 replaces it while 421Thalamus hears the voice itself) */
function sgdLatText(f,t){const lat=Math.round(((ctx.baseLatency||0)+(ctx.outputLatency||0))*1000);return'Listening · voice to sound about '+(lat+(SGD.RESP[f.p.resp]||[2])[0]*4+14)+' ms in the browser'+(typeof nbLiveOk==='function'&&t&&nbLiveOk(t)?' (421Thalamus plays it)':'')}
ND('sing',{name:'Sing',vw:560,midi:1,grp:['MIDI','#b583ff'],desc:'Sing or hum and the track\'s instrument plays your voice live: put Sing on an instrument track, choose its instrument, press Listen',
 hint:'Listen turns the microphone on · Instrument… changes what your voice plays · Glide lets the sound follow every bend of your voice',
 logo:['#3ecf8e','#b583ff','<rect x="18" y="6" width="12" height="20" rx="6" fill="none" stroke-width="2.4"/><path d="M12 22a12 12 0 0 0 24 0M24 34v6M18 40h12" stroke-width="2.4" fill="none"/>','SING'],
 p:{glide:[0,100,0,'%'],oct:[-2,2,0,'n'],gate:[-70,-20,-48,'dB'],vel:[0,100,100,'%'],rel:[30,300,60,'ms']},dial:['glide','oct','gate','vel','rel'],
 lab:{glide:'Glide',oct:'Octave',gate:'Gate',vel:'Loudness to velocity',rel:'Release'},
 init:{resp:'fast',key:'free',range:'mid'},
 sel:[['resp','Response',[['instant','Instant'],['fast','Fast'],['steady','Steady']]],['key','Stay in key',[['free','Free'],['project','Project key']]],['range','Voice',[['low','Low'],['mid','Middle'],['high','High']]]],
 btn:[['live','Listen','Turn the microphone on: your voice plays this track\'s instrument (headphones advised)'],['inst','Instrument…','Choose the instrument your voice plays (it plays inside Sing)']],
 act:{live:(f,t)=>{SGD.f===f?sgdStop():sgdStart(f,t)},inst:(f,t)=>{t=t||sgdTrack(f);if(t)openBrowser(t)}},
 node:c=>{const i=c.createGain(),o=c.createGain();i.connect(o);return{in:i,out:o,set(){}}},
 draw:sgdDraw});
FT_HOOKS.singDevice={state:SGD,start:sgdStart,stop:sgdStop,frame:sgdFrame};
/* ===== end task SNG2 ===== */
