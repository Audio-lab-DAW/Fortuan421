/* ===== task SLF (10 Dec 2026, Ilja: "let's have smooth LFOs ... everything needs to be seamless") =====
   LFO, Random and Steps modulators now run inside 421Thalamus (alengine 1.38) while the song plays: each knob they move goes to the
   engine as a parameter lane with "mods" (the modulator's settings, the same formulas as modVal), and the engine works the value out
   at every quantum (2.7 ms) from its own play position; volume, pan and sends glide over each quantum, so the line is smooth. The page
   keeps drawing the knobs moving as before, but no longer sends them while the engine plays them (nbVals gets the knob's own value).
   Envelope, Sidechain and Vector Map modulators, macros, VST3 knobs and stopped playback work as before (the page's steps).
   Free (and Hz without Restart) count from Play, in the page too, so both start at the same point. Exports by 421Thalamus get them too. */
const SLF={eng:new Map(),sig:'',t:0,p0:0,wp:false};
/* the knobs that engine modulators move: pid -> {mods, base}; a knob that also has an Envelope, Sidechain or Vector Map stays on the page */
function slfLanes(){const out=new Map();if(!S||!S.tracks||!S.tracks.some(t=>t.mods&&t.mods.length))return out;const page=new Set();
  for(const t of S.tracks)for(const m of t.mods||[]){if(m.off||!m.routes||!m.routes.length)continue;const ok=m.type==='lfo'||m.type==='rnd'||m.type==='steps';
    for(const r of m.routes){if(!r||!r.pid)continue;if(!ok){page.add(r.pid);continue}const P=m.p||{},amt=P.amt==null?1:+P.amt;let o;
      if(m.type==='steps'){const n=Math.max(2,Math.min(16,P.n|0||16));o={t:2,rt:P.rt|0,n,per:MODSY[P.sync|0][1]/(P.v2?1:4),gl:+P.gl||0,bi:P.bi?1:0,st:(P.st||[]).slice(0,16).map(x=>+x||0)}}
      else o={t:m.type==='lfo'?0:1,sh:P.sh|0,mode:P.mode==null?1:P.mode|0,rt:P.rt|0,per:P.syn?MODSY[P.sync|0][1]:0,hz:+P.hz||1,ph:+P.ph||0,uni:P.uni?1:0,sd:P.sd|0};
      o.amt=amt;o.d=+r.d||0;let L=out.get(r.pid);if(!L){L={mods:[],r0:r};out.set(r.pid,L)}L.mods.push(o)}}
  for(const id of page)out.delete(id);
  for(const[id,L]of out){let b=L.r0.b;if(b==null){const e=PAREG.get(id);try{b=e?e.spec.n(e.get()):null}catch(er){b=null}}if(b==null||!isFinite(b)){out.delete(id);continue}L.base=clamp(+b,0,1)}
  return out}
/* what the engine must hear again: the modulators, and the knob's own value unless a lane draws it */
function slfSig(M){let s='';for(const[id,L]of M){const pa=(S.pauto||{})[id],auto=pa&&pa.length&&!aqoOff(id);s+=id+'|'+JSON.stringify(L.mods)+'|'+(auto?'a':L.base.toFixed(4))+';'}return s}
/* the engine's lanes: the old ones, plus one lane per modulated knob (its automation, or the knob's value, with "mods") */
{const _a=nbAutoList;nbAutoList=function(){const a=arguments,th=this;return mlWith(()=>{let M;try{M=slfLanes()}catch(e){M=new Map()}if(!M.size){SLF.eng=new Map();return _a.apply(th,a)}
  const full=S.pauto,off=S.pautoOff,rest=Object.assign({},full||{});for(const id of M.keys())delete rest[id];const eng=new Map();let L;
  try{S.pauto=rest;L=_a.apply(th,a);
    for(const[id,X]of M){const pa=full&&full[id],auto=!!(pa&&pa.length&&!(off&&off[id]));S.pauto={[id]:auto?pa:[{b:0,v:X.base,c:0}]};S.pautoOff={};let one=[];try{one=_a.apply(th,a)}catch(e){}
      if(one.length===1){const o=one[0];o.mods=X.mods;L.push(o);eng.set(id,{n:o.n,k:o.k,i:o.i,key:o.key,from:o.from,map:o.map,base:X.base})}}}
  finally{S.pauto=full;S.pautoOff=off}SLF.eng=eng;return L})}}
/* a turned knob (its base) or a changed modulator reaches the engine within about 40 ms (the 25 ms check) */
function slfCheck(){if(!NBE.on||!NBE.ready||NBA.busy)return;const now=performance.now();if(now-SLF.t<40)return;let sig;try{sig=slfSig(slfLanes())}catch(e){return}if(sig===SLF.sig)return;SLF.sig=sig;SLF.t=now;NBA.pre='';nbAutoSync(true)}
{const _k=nbKnobs;nbKnobs=function(){try{slfCheck()}catch(e){if(!slfCheck._e){slfCheck._e=1;console.warn('task SLF',e)}}return _k.apply(this,arguments)}}
/* while the engine plays a modulated knob, the page sends the knob's own value (it never changes with the wave: no traffic) */
function slfRaw(map,v){const m=map&&map.length;if(!m)return v;if(m<2)return map[0];const x=clamp(v,0,1)*(m-1),i=Math.min(m-2,Math.floor(x));return map[i]+(map[i+1]-map[i])*(x-i)}
{const _v=nbVals;nbVals=function(sc){const P=_v.apply(this,arguments);if(!play.on||!SLF.eng.size)return P;const J=JSON.stringify;
  for(const[,o]of SLF.eng){const raw=slfRaw(o.map,o.base);if(!isFinite(raw))continue;try{
    if(o.k==='vol'||o.k==='pan'||o.k==='gain'){const k=o.n+'|'+o.k;if(k in P)P[k]=J(raw)}
    else if(o.k==='send'){const k=o.n+'|send|'+o.from;if(k in P)P[k]=J(raw)}
    else if(o.k==='fx'||o.k==='inst'){const k=o.k==='fx'?o.n+'|fx|'+o.i:o.n+'|inst';if(!(k in P))continue;const q=JSON.parse(P[k]);if(typeof q[o.key]!=='number')continue;q[o.key]=raw;P[k]=J(q)}}catch(e){}}
  return P}}
/* Free and Hz rates count from Play, as the engine's do (stopped: the page's own clock as before) */
{const _x=mlX;mlX=function(t,st,now,dt,b,per,hz,rt,ph){if(play.on&&!SLF.wp)SLF.p0=now;SLF.wp=!!play.on;
  if(play.on&&rt===2){if(st.slfP!==SLF.p0){st.slfP=SLF.p0;st.fx=0}}
  else if(play.on&&rt===0&&!per){return(now-SLF.p0)/1000*hz+(ph||0)}
  return _x.apply(this,arguments)}}
/* ===== end of task SLF ===== */
