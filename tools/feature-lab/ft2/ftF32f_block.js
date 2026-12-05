/* v0.6xx (task FT-F32f, lane I2): curved automation survives DAWproject export and import (F32a wrote every segment as a straight line).
   DAWproject 1.0 points are only 'linear' or 'hold', and other apps draw the line between parameter values (gain, hertz) where Fortuan
   draws it on the knob's own scale; so a curved segment (FT-F3's shapes, the S-curve's halves, the steep steps) and a straight one on a
   bent scale (volume, frequency) is written as short straight pieces that stay within 0.2% of the knob's travel (up to 256 a segment). The lanes as drawn go into fortuan/curves.json (other apps ignore it): Fortuan puts the original points and shapes back. Importing a
   file from another app reads its 'hold' points as steps. The open song is never changed.
   Names ftF32f*, FTF32F; hook lines marked task FT-F32f in ftF32Build's points (FT32.pts) and ftF32Import (hold points, PM to FT32B.ext).
   NB needs: nothing (song data; 421Brain reads the restored lanes as before). */
const FTF32F={path:'fortuan/curves.json',tol:.002,depth:8};
/* the normalized value whose parameter value is y (tv is monotonic on 0..1): bisection */
function ftF32fInv(tv,y){let lo=0,hi=1;const up=tv(1)>=tv(0);for(let k=0;k<30;k++){const m=(lo+hi)/2;if((tv(m)<y)===up)lo=m;else hi=m}return(lo+hi)/2}
/* pieces of one segment a->z: adaptive halving until the straight line other apps draw between parameter values (tv) is within tol
   of what Fortuan plays (the curve in normalized values), measured in normalized values */
function ftF32fBake(a,z,tv){const out=[],c=+a.c||0,f=t=>a.v+(z.v-a.v)*crvF(t,c);tv=tv||(x=>x);
  const err=(t0,v0,t1,v1,u)=>{const y0=tv(v0),y1=tv(v1);return Math.abs(ftF32fInv(tv,y0+(y1-y0)*u)-f(t0+(t1-t0)*u))};
  const rec=(t0,v0,t1,v1,d)=>{const tm=(t0+t1)/2,vm=f(tm);
    if(d<FTF32F.depth&&Math.max(err(t0,v0,t1,v1,.5),err(t0,v0,t1,v1,.25),err(t0,v0,t1,v1,.75))>FTF32F.tol){rec(t0,v0,tm,vm,d+1);out.push({t:tm,v:vm});rec(tm,vm,t1,v1,d+1)}};
  rec(0,a.v,1,z.v,0);return out.map(q=>({b:a.b+(z.b-a.b)*q.t,v:q.v}))}
/* the points of one lane for DAWproject: [{b,v}] (linear); R.curvesBaked counts the segments written as pieces */
function ftF32fPts(P,R,tv){const L=P.filter(q=>q&&isFinite(+q.b)&&isFinite(+q.v)).slice().sort((a,b)=>a.b-b.b),o=[];
  for(let k=0;k<L.length;k++){const a=L[k],z=L[k+1];o.push({b:+a.b,v:+a.v});
    if(!z||Math.abs(z.v-a.v)<1e-9||z.b-a.b<1e-9)continue;const B=ftF32fBake(a,z,tv);if(B.length)R.curvesBaked=(R.curvesBaked||0)+1;
    for(const q of B)o.push({b:q.b,v:clamp(q.v,0,1)})}
  R.points+=o.length;return o}
/* export: FT32.pts writes the points; the curved lanes as drawn go into fortuan/curves.json by DAWproject parameter id */
FT32.pts=(P,T,R,keep)=>{let tv=T.v;try{const a=tv(0),z=tv(1);if(!isFinite(a)||!isFinite(z)||a===z)tv=null}catch(e){tv=null}
  const o=ftF32fPts(P,R,tv);if(keep&&(o.length>P.length||P.some(q=>q&&q.c)))keep.set(T.id,P.map(q=>({b:+q.b,v:+q.v,...(q.c?{c:+q.c}:{})})));
  return o.map(q=>ftF32E('RealPoint',{time:q.b,value:T.v(q.v),interpolation:'linear'}))};
{const _b=ftF32Build;ftF32Build=async function(o){o=Object.assign({},o||{});const K=new Map(),ex=o.ext;o.keepCurves=K;
  o.ext=c=>{try{if(ex)ex(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}
    if(K.size){const J={v:1,lanes:Object.fromEntries(K)};c.files.push({path:FTF32F.path,bytes:new TextEncoder().encode(JSON.stringify(J)),deflate:true});c.R.curveLanes=K.size}};
  return _b.call(this,o)}}
FT_HOOKS.dawproject.build=ftF32Build;
/* import: a Fortuan-made file brings its curved lanes back exactly (then FT-F32e's VCA lanes, which win for VCA members) */
async function ftF32fImport(c){const Z=c.Z;if(!Z||!c.PM||!Z.has(FTF32F.path)||Z.size(FTF32F.path)>2**22)return;let J=null;try{J=JSON.parse(await Z.text(FTF32F.path))}catch(e){return}
  if(!J||J.v!==1||!J.lanes||typeof J.lanes!=='object')return;let n=0;c.NS.pauto=c.NS.pauto||{};
  for(const[pid,P]of Object.entries(J.lanes)){const M=c.PM.get(pid);if(!M||!Array.isArray(P))continue;
    const L=P.filter(q=>q&&isFinite(+q.b)&&isFinite(+q.v)).slice(0,20000).map(q=>{const r={b:Math.max(0,+q.b),v:clamp(+q.v,0,1)};if(isFinite(+q.c)&&+q.c)r.c=clamp(+q.c,-5,5);return r}).sort((a,z)=>a.b-z.b);
    if(L.length){c.NS.pauto[M.aid]=L;n++}}
  c.R.curveLanes=n}
{const _x=FT32B.ext;FT32B.ext=async function(c){try{await ftF32fImport(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject curves',e)}if(_x)return _x.apply(this,arguments)}}
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{if(R&&R.curvesBaked)L.push((R.curvesBaked===1?'1 automation segment (a curve, or a line on a volume or frequency scale) was':R.curvesBaked+' automation segments (curves, or lines on a volume or frequency scale) were')+
  ' written as short straight pieces so other apps play the same move; Fortuan 4:2:1 opens them as drawn.')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.curveLanes)L.push(R.curveLanes===1?'1 automation lane came back as drawn, with its curves.':R.curveLanes+' automation lanes came back as drawn, with their curves.');
  if(R&&R.holdPts&&!R.curveLanes)L.push(R.holdPts+(R.holdPts===1?' step point (hold) was':' step points (hold) were')+' read as steps.')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,curves:{points:ftF32fPts,bake:ftF32fBake,read:ftF32fImport}});
