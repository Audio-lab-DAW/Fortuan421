/* v0.000 (task NP 29, lane V): the count-in's clicks come from 421Thalamus. Before: with 421Thalamus playing, the count-in clicked
   in the web engine (its own output and latency) while the song's first beat came from 421Thalamus, and NB's 'play' head start was
   capped at 2 s, so a longer count-in (2 bars, a slow tempo) let the song start before the count-in ended. Now, with an engine
   whose 'caps' says cin (alengine 1.14): start() still schedules the count-in, but each click far enough ahead (NPCI.margin) is
   kept here instead of in the web engine; when NB's tick sends 'play', a 'cin' goes first with those clicks as seconds before the
   song's first sound (the metronome's own two sounds, rendered once by PW 5's pwkRender at the engine's rate, at the click
   level), and 'play' gets the whole head start (play.t0 - now, up to 30 s) instead of at most 2 s. The engine plays them sample
   exact in its head start, where the metronome's click goes. A click too close to Play, an engine without cin, a 'cin' refused,
   or a 'play' that was not sent within NPCI.wait ms: those clicks play in the web engine as before. 421Thalamus off, no count-in
   or UI.npCin===false: as before (the web engine bit for bit). The web engine still runs during the count-in (the page's clock).
   Engine: native/engine/mix/np_cin.h; check tools/native-lab/np_cin_check.py; page test tools/ui-tests/taskNP_29.py. */
const NPCI={caps:null,cb:false,key:'',hi:'',lo:'',busy:false,at:0,pend:null,margin:.15,wait:90,sent:0,kept:0,web:0,err:''};
function npCiCaps(){if(NPCI.caps!==null||NPCI.cb)return NPCI.caps===true;const A=nbApi();if(!A)return false;NPCI.cb=true;
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPCI.caps=!!(r&&r.ok&&r.cin)}).catch(()=>{NPCI.caps=false}).finally(()=>{NPCI.cb=false});return false}
function npCiKey(){return[UI.clickSnd,UI.clickHi,UI.clickLo,typeof pwkSr==='function'?pwkSr():48000].join('|')}
function npCiOn(){try{return!!(UI.npCin!==false&&NBE.on&&NBE.ready&&nbApi()&&typeof pwkRender==='function'&&NPCI.caps===true&&!NPCI.busy&&NPCI.key===npCiKey()&&NPCI.hi)}catch(e){return false}}
/* the two sounds at the engine's rate, ready before a Play needs them */
function npCiTick(){try{if(!NBE.on||!NBE.ready){NPCI.caps=null;return}if(UI.npCin===false||!npCiCaps()||NPCI.busy||typeof pwkRender!=='function')return;
  const k=npCiKey();if(k===NPCI.key||performance.now()<NPCI.at)return;NPCI.busy=true;const sr=pwkSr();
  (async()=>{const hi=await pwkRender(2,sr),lo=await pwkRender(1,sr);NPCI.hi=hi;NPCI.lo=lo;NPCI.key=k;NPCI.err=''})()
    .catch(e=>{NPCI.err=String(e&&e.message||e);NPCI.at=performance.now()+5000}).finally(()=>{NPCI.busy=false})}catch(e){NPCI.err=String(e&&e.message||e)}}
const _npCiCs=clickSound;
/* the kept clicks of this Play go back to the web engine (the engine will not play them) */
function npCiWeb(P,why){if(!P||P.gone)return;P.gone=true;if(NPCI.pend===P)NPCI.pend=null;NPCI.err=why||'';
  if(!ctx||!play.on||play.pass!==P.pass)return;for(const x of P.clicks)if(x.w>ctx.currentTime+.005){NPCI.web++;try{_npCiCs(ctx,clickOut,x.w,x.lvl,x.kind)}catch(e){}}}
clickSound=function(c,dest,w,lvl,kind){
  try{if(c===ctx&&dest===clickOut&&play.on&&play.counting&&w<play.t0-1e-3&&w>=c.currentTime+NPCI.margin&&npCiOn()){
    let P=NPCI.pend;if(!P||P.pass!==play.pass||P.gone){P=NPCI.pend={pass:play.pass,t0:play.t0,clicks:[],gone:false,sent:false};
      setTimeout(()=>{if(!P.sent)npCiWeb(P,'no play sent in time')},NPCI.wait)}
    P.clicks.push({w,lvl,kind});NPCI.kept++;return}}catch(e){}
  return _npCiCs.apply(this,arguments)};
/* NB's bridge: a 'play' of the Play whose count-in is kept here gets its 'cin' first and the whole head start */
/* (a Proxy, as NP 7's npTmApi: the bridge object may be frozen or itself a Proxy that ignores new properties) */
const NPCIW=new WeakMap();
{const _na=nbApi;nbApi=function(){const A=_na.apply(this,arguments);if(!A||typeof A!=='object')return A;let w=NPCIW.get(A);if(w)return w;
  const cmdOf=c=>function(name,o){const P=NPCI.pend;
    if(name!=='play'||!P||P.gone||P.sent||!play.on||play.pass!==P.pass||!ctx||ctx.currentTime>=P.t0){
      /* any count-in Play: the head start as it is now, not capped at 2 s (the engine takes up to 30 s) */
      if(name==='play'&&UI.npCin!==false&&o&&o.inMs>0&&play.on&&play.counting&&ctx&&ctx.currentTime<play.t0)return c('play',Object.assign({},o,{inMs:Math.min(30000,(play.t0-ctx.currentTime)*1000)}));
      return c.apply(null,arguments)}
    P.sent=true;const now=ctx.currentTime,inMs=Math.min(30000,Math.max(0,(P.t0-now)*1000)),
      cl=P.clicks.filter(x=>x.w>now+.01),before=cl.map(x=>Math.max(1e-4,P.t0-x.w).toFixed(6)+':'+(x.lvl===2?2:1)).join(',');
    if(!cl.length){NPCI.pend=null;return c('play',Object.assign({},o||{},{inMs}))}
    return Promise.resolve().then(()=>c('cin',{hi:NPCI.hi,lo:NPCI.lo,before,gain:(UI.clickLvl??50)/100})).catch(e=>({ok:false,error:String(e&&e.message||e)})).then(r=>{
      if(!(r&&r.ok))npCiWeb(P,'cin: '+((r&&r.error)||'no answer'));else{NPCI.sent++;if(NPCI.pend===P)NPCI.pend=null;P.gone=true}
      return c('play',Object.assign({},o||{},{inMs:Math.min(30000,Math.max(0,(P.t0-ctx.currentTime)*1000))}))})}
  w=new Proxy({},{has(_,k){return k in A},get(_,k){const v=A[k];if(k==='cmd'&&typeof v==='function')return cmdOf((...a)=>v.apply(A,a));return typeof v==='function'?v.bind(A):v}});
  NPCIW.set(A,w);return w}}
setInterval(npCiTick,500);
window.NP_HOOKS=window.NP_HOOKS||{};window.NP_HOOKS.countIn=()=>({caps:NPCI.caps,on:npCiOn(),kept:NPCI.kept,sent:NPCI.sent,web:NPCI.web,err:NPCI.err});
/* end of task NP 29 */
