/* ---- v0.7xx (task PW 3): the displays of Compressor, Limiter, Gate, OTT and Multiband read 421Thalamus. PW 2c rests the web engine while
   421Thalamus plays, but not while the devices panel shows one of these displays on the selected track's path: they read the web
   worklets' reports (gain reduction, levels, the gate's state). alengine 0.70 sends them in its meter line ("dr": per fx id, the
   numbers the web worklet posts, and how many of its windows passed). While the web engine rests, each report goes into the
   device's own message handler (X.node.port.onmessage, once per window, as the worklet would have posted), and a Compressor's input
   analyser answers with the engine's input peak, so the displays draw with their own code, unchanged. With an engine that says
   devGr in 'caps', these five no longer keep the web engine awake (pwcWhy's 'display'); EQ and Ducker still do (PW 3b).
   UI.pwGr===false, an older engine, 421Thalamus off or the web engine running: nothing changes. ---- */
const PWG={caps:null,busy:false,ix:new Map(),ixAt:0,lines:0,fed:0,miss:0,pk:new Map()};
const PWG_T=/^(comp|limit|gate|ott|mband)$/;
function pwgCaps(){if(!NBE.on){PWG.caps=null;return false}if(PWG.caps!==null||PWG.busy)return PWG.caps===true;const A=nbApi();if(!A||!NBE.on)return false;PWG.busy=true;
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{PWG.caps=!!(r&&r.ok&&r.devGr)}).catch(()=>{PWG.caps=false}).finally(()=>{PWG.busy=false});return false}
/* fx id -> {X: the web device object the display reads, t: its type}, rebuilt at most twice a second or when an id is unknown */
function pwgX(id){let o=PWG.ix.get(id);const now=performance.now();if(o||now-PWG.ixAt<500)return o;PWG.ixAt=now;PWG.ix=new Map();
  try{for(const t of S.tracks){const N=NODES.get(t.id);if(!N||!N.fxm)continue;for(const f of t.fx||[])if(f&&PWG_T.test(f.type)){const X=N.fxm.get(f.id);if(X)PWG.ix.set(String(f.id),{X,t:f.type})}}}catch(e){}return PWG.ix.get(id)}
/* a Compressor's input analyser: the engine's input peak while it is fed (the display reads the peak over the analyser's window) */
function pwgAn(X){const an=X&&X.an;if(!an||an._pwg)return;an._pwg=1;const own=an.getFloatTimeDomainData;
  an.getFloatTimeDomainData=function(a){const q=PWG.pk.get(an);if(q&&performance.now()-q.at<300&&PWZ.on){a.fill(0);if(a.length)a[0]=q.v;return}return own.call(an,a)}}
function pwgIn(e){if(UI.pwGr===false||!e.dr||!PWZ.on)return;PWG.lines++;
  for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length<2)continue;const o=pwgX(id),X=o&&o.X,h=X&&X.node&&X.node.port&&X.node.port.onmessage;if(!h){PWG.miss++;continue}
    const n=Math.max(1,Math.min(16,v[0]|0)),c=v.length-1;let d=null;
    if(o.t==='comp'&&c===2){d={g:+v[1]};pwgAn(X);if(X.an)PWG.pk.set(X.an,{v:+v[2]||0,at:performance.now()})}
    else if(o.t==='gate'&&c===3)d={lv:+v[1],g:+v[2],open:+v[3]};
    else if(o.t==='limit'&&c===3)d={i:+v[1],o:+v[2],g:+v[3]};
    else if((o.t==='ott'||o.t==='mband')&&c===6)d={g:[+v[1],+v[2],+v[3]],lv:[+v[4],+v[5],+v[6]]};
    if(!d){PWG.miss++;continue}try{for(let k=0;k<n;k++)h.call(X.node.port,{data:d});PWG.fed+=n}catch(err){PWG.miss++}}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)pwgIn(e)}catch(err){}return r}}
/* pwcWhy's 'display': a device whose display 421Thalamus feeds no longer keeps the web engine awake */
function pwgFed(f){return!!(f&&UI.pwGr!==false&&PWG_T.test(f.type)&&pwgCaps())}
PW_HOOKS.gr=()=>({caps:PWG.caps,lines:PWG.lines,fed:PWG.fed,miss:PWG.miss});
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.grLines=PWG.lines;r.grFed=PWG.fed;r.grCaps=PWG.caps}catch(e){}return r};PW_HOOKS.stat=pwStat}
/* ---- end task PW 3 ---- */
