/* ---- v0.7xx (task PW 1): the web engine rests while 421Brain plays (the user, 5 Dec 14:44: "I want this software to run at
   240 frames plus"). Before: with 421Brain on and playing, the page still built every clip chain and scheduled every note into
   the web engine (muted at MON.out), so its worklets worked for nothing (38 % average load beside 421Brain's 1.3 %). Now the
   scheduler hands the web engine only what the screen still reads from it: the selected track, the tracks that flow into it
   (group members, sends into a return) and the sidechain keys of their devices, because those device displays (a Compressor's
   or Limiter's gain reduction, an EQ's spectrum, a multiband's bars) still read web nodes until 421Brain reports them (PW 3).
   The master selected, or UI.pwRest===false: everything as before. The click and the count-in stay in the web engine (not in
   421Brain). The background freezer (BGF) renders no new clips while 421Brain is on (its cache stays for the way back). 421Brain off: nothing changes (the web engine bit for bit). A track that becomes needed while playing joins
   within the look-ahead, as an unmuted track does. pwStat() gives the numbers for the performance report. ---- */
const PWR={skip:0,kept:0,need:null,needAt:0,needKey:''};
const PW_HOOKS=window.PW_HOOKS||{};window.PW_HOOKS=PW_HOOKS;
function pwOn(){try{return!!(UI.pwRest!==false&&NBE.on&&NBE.ready&&nbApi())}catch(e){return false}}
/* the ids (as strings) the web engine still plays while 421Brain plays, or null for all of them */
function pwNeed(){if(!pwOn())return null;const now=performance.now();let t=null;try{t=curT()}catch(e){}
  const key=String(selT)+'|'+(t?t.id:'')+'|'+S.tracks.length;if(PWR.needKey===key&&now-PWR.needAt<250)return PWR.need;PWR.needAt=now;PWR.needKey=key;
  if(!t||selT==='__m'||t.kind==='master'||!S.tracks.includes(t)){PWR.need=null;return null}
  const into=new Map(),add=(to,x)=>{const k=String(to);let a=into.get(k);if(!a)into.set(k,a=[]);a.push(x)};
  for(const x of S.tracks){let d=null;try{d=mxDestT(x)}catch(e){}if(d)add(d.id,x);for(const rid in(x.sends||{})){if(+x.sends[rid]>0||(typeof nbSdLane==='function'&&nbSdLane(x,rid)))add(rid,x)}}
  const N=new Set(),Q=[t];while(Q.length){const y=Q.pop(),id=String(y.id);if(N.has(id))continue;N.add(id);
    for(const s of into.get(id)||[])Q.push(s);
    for(const f of y.fx||[])if(f&&f.on&&f.p&&f.p.src!=null){const s=S.tracks.find(z=>String(z.id)===String(f.p.src));if(s)Q.push(s)}}
  PWR.need=N;return N}
/* the scheduler's question for one track: false = 421Brain plays it and nothing on screen reads it from the web engine */
function pwWeb(t,need){if(!need)return true;if(need.has(String(t.id))){PWR.kept++;return true}PWR.skip++;return false}
function pwStat(){let live=0,ms=0;try{const L=LTP.snd.filter(x=>performance.now()-x.at<2100);const ids=new Set();for(const x of L)for(const i in x.t){ids.add(i);ms+=x.t[i]}live=ids.size}catch(e){}
  return{on:pwOn(),need:PWR.need?[...PWR.need]:null,skipped:PWR.skip,kept:PWR.kept,ctx:ctx?ctx.state:'none',workletsMade:typeof LTP==='object'?LTP.idn:0,liveProcessors:live,processorMs2s:ms}}
/* PW_HOOKS.levels() for lane PM's drawing: 421Brain's last meter line as ONE shared buffer, rebuilt at most once per line (on the
   first read after it came): v = Float32Array of 5 per track in ids' order (peak L, peak R, RMS L, RMS R, correlation), then the
   master's 5 at v[5*n]; id(trackId) gives a track's index (-1: none); at = when the line came (performance.now()); null while the
   engine sends no meters (421Brain off or quiet for 600 ms). Read it in the frame's draw; never keep v past the frame. */
const PWLV={tick:-1,v:new Float32Array(0),ids:[],ix:new Map(),n:0,at:0};
function pwLevels(){try{if(!nbMLive())return null}catch(e){return null}if(PWLV.tick===NBM.tick)return PWLV.o;PWLV.tick=NBM.tick;
  const ids=[...NBM.t.keys()],n=ids.length,need=5*n+5;if(PWLV.v.length<need)PWLV.v=new Float32Array(need+40);const v=PWLV.v;v.fill(0,0,need);
  if(ids.length!==PWLV.ids.length||ids.some((x,i)=>x!==PWLV.ids[i])){PWLV.ids=ids;PWLV.ix=new Map(ids.map((x,i)=>[String(x),i]))}
  for(let i=0;i<n;i++){const a=NBM.t.get(ids[i]);if(a)for(let k=0;k<5;k++)v[5*i+k]=+a[k]||0}const m=NBM.m;if(m)for(let k=0;k<5;k++)v[5*n+k]=+m[k]||0;
  PWLV.n=n;PWLV.at=NBM.at;PWLV.o={v,n,ids:PWLV.ids,at:NBM.at,playing:NBM.playing,id:k=>{const i=PWLV.ix.get(String(k));return i==null?-1:i}};return PWLV.o}
PW_HOOKS.need=pwNeed;PW_HOOKS.stat=pwStat;PW_HOOKS.levels=pwLevels;
/* ---- end task PW 1 ---- */
