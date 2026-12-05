/* v0.000 (task NP 8, lane V): the Mastering page's album (FT-F28a) plays through 421Brain while 421Brain is on. Before, its
   Play ran on the web engine's output: the system output, not the chosen DAC (and nothing at all while 421Brain holds the DAC in
   exclusive use). Now the album goes to 421Brain as a scene of its own: one track per song, its recording as one audio clip at
   its album second (the scene runs at 60 bpm, so an engine beat is a second), its gain as the clip gain, its fades as clip fades
   (Smooth, Straight and Slow as the curve exponents .5, 1 and 2), straight to a master at 1 with no master devices (the songs
   carry their own master chain), no loop and no automation. While the album plays the song is not sent (nbSend and the lanes
   wait); Stop, the album's end, the song's own Play or a change that restarts the album stop 421Brain and send the song back.
   The play head runs on the page's clock as before. 421Brain off, busy (an export) or refusing the album: the web engine plays
   it as before (named once). The web engine is unchanged. Names npAl..., NPAL. */
const NPAL={pl:null,tok:0,n:0,last:null,err:'',K:{eq:.5,lin:1,slow:2}};
function npAlOn(){try{return !!(typeof NBE==='object'&&NBE.on&&NBE.ready&&!NBX.busy&&nbApi()&&nbApi().project)}catch(e){return false}}
/* the album as a scene: L = ftF28Layout().L, keyOf(it,i) = the engine's key of that song's recording (null: left out) */
function npAlScene(L,keyOf,sr){const nodes=[],inp=[];
  (L||[]).forEach((l,i)=>{const it=(l&&l.it)||{},len=+l.len||0,k=len>0?keyOf(it,i):null;if(!k)return;
    const fi=Math.min(len,Math.max(0,+it.fi||0)),fo=Math.min(len,Math.max(0,+it.fo||0)),ck=NPAL.K[it.fc]||NPAL.K.eq,id='npal'+i;
    const A={key:k,at:Math.max(0,+l.t0||0),off:0,dur:len,gain:Math.pow(10,(+it.g||0)/20)};if(fi>0){A.fi=fi;A.ki=ck}if(fo>0){A.fo=fo;A.ko=ck}
    nodes.push({id,kind:'audio',vol:1,pan:0,fx:[],aclips:[A]});inp.push({from:id})});
  return{sr:sr||48000,quantum:128,bpm:60,master:1,masterFx:[],nodes,inputs:{'@master':inp}}}
/* the engine's calls without task NP 7's tempo warp (the album has its own straight second line) */
function npAlRaw(f){const w=typeof NPTM==='object';if(w)NPTM.skip++;try{return f(nbApi())}finally{if(w)NPTM.skip--}}
/* the song back into 421Brain (everything sent again at the next send) */
function npAlBack(){NPAL.pl=null;try{NBE.sent='';NBA.pre='';NBA.sent='';NBE.loop='\u0000';NBE.last={on:false,pass:NBE.starts}}catch(e){}return nbRun(()=>nbSend(true))}
function npAlPlay(T,web){const{L,total}=ftF28Layout();if(!L.length)return false;T=clamp(T==null?FT28.cur:T,0,total);if(T>=total-.05)T=0;
  try{ensureCtx();ctx.resume()}catch(e){return false}
  if(play.on){stop();try{NBE.last={on:false,pass:NBE.starts}}catch(e){}}
  const bufs=[],keyOf=it=>{const b=ftF28Buf(it);if(!b)return null;const key=nbKey(b);
    if(!NBE.sentKeys.has(key)&&!bufs.some(x=>x.key===key)){const ch=[];for(let i=0;i<Math.min(2,b.numberOfChannels);i++)ch.push(b.getChannelData(i));bufs.push({key,sr:b.sampleRate,ch})}return key};
  const sc=npAlScene(L,keyOf,ctx.sampleRate);if(!sc.nodes.length)return false;
  const tok=++NPAL.tok,p={out:ctx.createGain(),src:[],t0:ctx.currentTime-T+.12,total,S,np:true};
  FT28.pl=NPAL.pl=p;ftF28Loop();ftF28Paint();
  nbRun(async()=>{if(tok!==NPAL.tok)return;
    try{await npAlRaw(A=>A.cmd('stop'));await npAlRaw(A=>A.cmd('loop',{on:false}));await npAlRaw(A=>A.cmd('auto',{list:'[]'}));
      const r=await npAlRaw(A=>A.project(sc,bufs));if(!r||!r.ok)throw new Error((r&&r.error)||'no answer');
      for(const b of bufs)NBE.sentKeys.add(b.key);
      if(tok!==NPAL.tok)return;
      const q=await npAlRaw(A=>A.cmd('play',{beat:T,inMs:0}));if(q&&q.ok===false)throw new Error(q.error||'no play');
      if(tok!==NPAL.tok){await npAlRaw(A=>A.cmd('stop'));return}
      p.t0=ctx.currentTime-T;NPAL.n++;NPAL.err='';NPAL.last={songs:sc.nodes.length,T,bufs:bufs.length}}
    catch(e){if(tok!==NPAL.tok)return;NPAL.tok++;NPAL.err=String((e&&e.message)||e);if(FT28.pl===p)FT28.pl=null;npAlBack();
      toast('421Thalamus could not play the album ('+NPAL.err+'); the web engine plays it instead.');try{web(T)}catch(x){}}});
  return true}
try{const _pl=ftF28Play;ftF28Play=function(T){if(!npAlOn())return _pl.apply(this,arguments);ftF28Stop();return npAlPlay(T,x=>_pl.call(this,x))}}catch(e){}
try{const _st=ftF28Stop;ftF28Stop=function(){const p=FT28.pl;if(!p||!p.np)return _st.apply(this,arguments);
  NPAL.tok++;const r=_st.apply(this,arguments);nbRun(()=>npAlRaw(A=>A.cmd('stop')));npAlBack();return r}}catch(e){}
/* while the album plays, the song waits (it would replace the album in 421Brain); the song's Play stops the album first */
try{const _ns=nbSend;nbSend=function(){if(NPAL.pl)return Promise.resolve();return _ns.apply(this,arguments)}}catch(e){}
try{const _as=nbAutoSync;nbAutoSync=function(){if(NPAL.pl)return;return _as.apply(this,arguments)}}catch(e){}
try{const _sa=start;start=function(){if(NPAL.pl){try{ftF28Stop()}catch(e){}}return _sa.apply(this,arguments)}}catch(e){}
/* end of task NP 8 */
