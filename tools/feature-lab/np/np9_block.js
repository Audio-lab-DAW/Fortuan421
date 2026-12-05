/* v0.000 (task NP 9, lane V): racks (FT-F33) read right in 421Brain. Racks already played there by a scene split (the track's
   node keeps what comes before the rack, one group node per playing chain '<track>~rk<i>c<j>', the node '<track>~rk<i>' after
   the rack carries the fader, pan and sends). Three things still followed the web engine's picture or were lost:
   (1) meters: the track's meter, mixer strip and stereo field read the track's own node, which in 421Brain is the sound BEFORE
   the rack (no fader either); now they read the node after the last rack (as the web engine shows them);
   (2) CPU per track and device (FT-F37, UF1): the chains' and the after-rack nodes' costs carried ids no track has and were
   dropped; now they count for their track, and a chain's devices and summing count for the Rack device's badge;
   (3) the Rack's Output knob automation was dropped from the engine's lanes (it is no device in 421Brain); now it goes as a
   volume lane on each playing chain node (Output x the chain's level), so it plays and exports.
   No rack: nothing changes. The web engine is unchanged. Names npRk..., NPRK. */
const NPRK={P:new Map(),at:0,lanes:0,mlines:0,costs:0};
/* the tracks with a playing rack: track id -> ftF33NbPlan (fin = the node after its last rack); refreshed every half second */
function npRkPlans(){const now=performance.now();if(now-NPRK.at<500)return NPRK.P;NPRK.at=now;const P=new Map();
  try{for(const t of S.tracks)if((t.fx||[]).some(f=>f&&f.type===FTR33.TYPE&&f.on!==false)){const pl=ftF33NbPlan(t);if(pl&&pl.any)P.set(String(t.id),pl)}}catch(e){}
  NPRK.P=P;return P}
/* (1) meters: the track's line is the after-rack node's line */
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{const P=npRkPlans();if(P.size&&e&&e.t){let k=0;for(const[id,pl] of P){const v=NBM.t.get(pl.fin);if(v){NBM.t.set(id,v);k++}}if(k)NPRK.mlines++}}catch(x){}return r}}
/* (2) costs: '<track>~rk<i>' and '<track>~rk<i>c<j>' count for <track>; a chain node's devices and its summing for the Rack */
function npRkCosts(L){const out=[];for(const c of L||[]){if(!c){out.push(c);continue}const m=/^(.*)~rk(\d+)(c\d*)?$/.exec(String(c.track));if(!m){out.push(c);continue}
    const t=S.tracks.find(x=>String(x.id)===m[1]);if(!t){out.push(c);continue}const o=Object.assign({},c,{track:t.id});
    if(m[3]!=null&&c.device!=='instrument'){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type),rk=fl[+m[2]];if(rk&&rk.type===FTR33.TYPE)o.device=rk.id}
    out.push(o)}
  return out}
{const _cn=ftF37Nat;ftF37Nat=function(){let s=null,orig=null;
  try{s=typeof NBE==='object'&&NBE.st;if(s&&Array.isArray(s.costs)&&s.costs.some(c=>c&&/~rk\d/.test(String(c.track)))&&npRkPlans().size){orig=s.costs;s.costs=npRkCosts(orig);NPRK.costs++}}catch(e){orig=null}
  try{return _cn.apply(this,arguments)}finally{if(orig)s.costs=orig}}}
/* (3) the Rack's Output lane ('f:<track>:<rack>:out') as a volume lane on each playing chain node (an empty rack: its dry node) */
function npRkOutLanes(){const out=[],pa=S.pauto||{},M=65;
  for(const t of S.tracks){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type);fl.forEach((f,i)=>{if(f.type!==FTR33.TYPE)return;const P=pa['f:'+t.id+':'+f.id+':out'];if(!P||!P.length)return;
    const p=f.p||{},ch=ftF33Chains(p),act=ftF33Act(p),sp=specD(FXDEF[FTR33.TYPE].p.out),pts=[];for(const q of P)pts.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);
    const lane=(id,g)=>{const map=[];for(let x=0;x<M;x++){let v=ftF33Db(+sp.v(x/(M-1))||0)*g;if(!isFinite(v))v=0;map.push(Math.round(v*1e6)/1e6)}out.push({n:id,k:'vol',map,pts:pts.slice()})};
    const base=String(t.id)+'~rk'+i;
    if(!ch.length)lane(base+'c',1);else ch.forEach((q,j)=>{if(act[j])lane(base+'c'+j,ftF33Db(q.g??0))})})}
  return out}
{const _na=nbAutoList;nbAutoList=function(){const L=_na.apply(this,arguments);try{const X=npRkOutLanes();NPRK.lanes=X.length;if(X.length)return L.concat(X)}catch(e){console.error('Fortuan 4:2:1 rack Output lane (421Thalamus)',e)}return L}}
/* end of task NP 9 */
