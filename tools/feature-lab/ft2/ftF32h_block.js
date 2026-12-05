/* v0.6xx (task FT-F32h, lane I2): track macro panels and their automation in DAWproject export and import (F32a to F32g left them out).
   Other apps: a macro has no place in a DAWproject 1.0 file, so where a macro lane moves a control that has no lane of its own, that
   control gets the lane the macro plays (its range a to b, upside down when inverted, curves kept), so Bitwig, Studio One and Cubase
   hear the same move. Fortuan: the panels (every control, its links and ranges) and the macro lanes go into fortuan/macros.json, links
   by DAWproject parameter id (instrument knobs by Track id); opening the file in Fortuan puts them back and removes the lanes written
   only for other apps. Modulators are not in the file yet. The open song is never changed.
   Names ftF32h*, FTF32H; hook lines marked task FT-F32h in ftF32Build (pid passed to o.ext) and FT-F32e's fold (o.song folded too).
   NB needs: nothing (song data; 421Brain plays macro lanes as before). */
const FTF32H={path:'fortuan/macros.json',ire:/^(i|c):([^:]+):(.+)$/,K:new Set(['dial','hs','vs','xy','btn','label']),col:/^[#\w(),.% -]{1,40}$/};
function ftF32hPts(P){return ftF32ePts(P).slice(0,20000).map(q=>{const r={b:q.b,v:q.v};if(isFinite(+q.c)&&+q.c)r.c=clamp(+q.c,-5,5);return r})}
/* the song as other apps should hear it: controls moved only by a macro lane get that lane. Returns {song, aids} or null */
function ftF32hFold(X){const pa=X.pauto||{},add={},aids=[];
  for(const t of X.tracks||[]){const M=t&&t.macro;if(!M||!Array.isArray(M.items))continue;
    for(const it of M.items){if(!it||it.kind==='label'||!Array.isArray(it.routes))continue;const P=pa['x:'+t.id+':'+it.id];if(!Array.isArray(P)||!P.length)continue;
      for(const r of it.routes){if(!r||typeof r.pid!=='string'||r.ax==='y'||r.pid.startsWith('x:')||FTF32H.ire.test(r.pid))continue;
        if(Array.isArray(pa[r.pid])&&pa[r.pid].length||add[r.pid])continue;const a=clamp(+r.a||0,0,1),b=clamp(isFinite(+r.b)?+r.b:1,0,1);
        add[r.pid]=ftF32hPts(P).map(q=>{const f=r.inv?1-q.v:q.v,o={b:q.b,v:clamp(a+(b-a)*f,0,1)};if(q.c&&Math.abs(b-a)>1e-9)o.c=q.c;return o});aids.push(r.pid)}}}
  return aids.length?{song:Object.assign({},X,{pauto:Object.assign({},pa,add)}),aids}:null}
/* export: fortuan/macros.json with the panels by DAWproject Track id, links by parameter id, and the lanes written for other apps */
function ftF32hExt(c,X,F){const pid=c.pid,TR=c.TR,R=c.R,pa=X.pauto||{},out=[],dec=k=>{if(R.autoSkip[k]>0&&!--R.autoSkip[k])delete R.autoSkip[k]};let lanes=0,lost=0;
  if(F)for(const aid of F.aids)if(!pid||!pid.get(aid))dec(aid.split(':')[0]);
  const baked=F&&pid?F.aids.map(a=>pid.get(a)).filter(Boolean).map(T=>T.id):[];
  for(const t of X.tracks||[]){const M=t&&t.macro;if(!M||!Array.isArray(M.items)||!M.items.length||!TR.has(t.id))continue;
    const items=M.items.filter(Boolean).map(it=>{const o={};for(const[k,v]of Object.entries(it))if(k!=='routes'&&(typeof v==='number'||typeof v==='string'||typeof v==='boolean'))o[k]=v;o.routes=[];
      for(const r of it.routes||[]){if(!r||typeof r.pid!=='string')continue;const q={a:+r.a||0,b:isFinite(+r.b)?+r.b:1,inv:!!r.inv,ax:r.ax==='y'?'y':'x'},T=pid&&pid.get(r.pid),m=FTF32H.ire.exec(r.pid);
        if(T)o.routes.push(Object.assign(q,{p:T.id}));else if(m&&TR.has(m[2]))o.routes.push(Object.assign(q,{k:m[1],it:TR.get(m[2]),p:m[3]}));else lost++}
      const P=pa['x:'+t.id+':'+it.id];if(it.kind!=='label'&&Array.isArray(P)&&P.length){const L=ftF32hPts(P);if(L.length){o.lane=L;lanes++;dec('x')}}return o});
    out.push({track:TR.get(t.id),items})}
  if(!out.length&&!baked.length)return;
  c.files.push({path:FTF32H.path,bytes:new TextEncoder().encode(JSON.stringify({v:1,macros:out,baked})),deflate:true});
  R.macros=out.reduce((n,x)=>n+x.items.filter(i=>i.kind!=='label').length,0);R.macroLanes=lanes;R.macroFold=baked.length;R.macroLost=lost}
{const _b=ftF32Build;ftF32Build=async function(o){o=Object.assign({},o||{});const X=o.song||S,ex=o.ext;let F=null;
  try{F=ftF32hFold(X)}catch(e){console.error('Fortuan 4:2:1 DAWproject macro fold',e);F=null}if(F)o.song=F.song;
  o.ext=c=>{try{if(ex)ex(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}try{ftF32hExt(c,X,F)}catch(e){console.error('Fortuan 4:2:1 DAWproject macros',e)}};
  return _b.call(this,o)}}
FT_HOOKS.dawproject.build=ftF32Build;
/* import: one control of a panel, only plain values kept */
function ftF32hClean(it){if(!it||typeof it!=='object')return null;const o={};
  for(const[k,v]of Object.entries(it)){if(k==='routes'||k==='lane'||!/^\w{1,24}$/.test(k))continue;if(typeof v==='number'&&isFinite(v)||typeof v==='boolean')o[k]=v;else if(typeof v==='string')o[k]=v.slice(0,80)}
  if(!FTF32H.K.has(o.kind))return null;o.id=typeof o.id==='string'&&/^[\w-]{1,40}$/.test(o.id)?o.id:'k'+rid();o.v=clamp(+o.v||0,0,1);if(o.v2!=null)o.v2=clamp(+o.v2||0,0,1);
  for(const k of['x','y'])o[k]=Math.max(0,Math.min(80,Math.round(+o[k]||0)));for(const k of['w','h'])o[k]=Math.max(1,Math.min(16,Math.round(+o[k]||2)));
  o.name=String(o.name||'Macro').slice(0,40);if(typeof o.col!=='string'||!FTF32H.col.test(o.col))o.col='#3ecf8e';o.routes=[];return o}
/* import: a Fortuan-made file brings its macro panels, links and lanes back (after the other extras, so the lanes written for other apps go) */
async function ftF32hImport(c){const Z=c.Z;if(!Z||!Z.has(FTF32H.path)||Z.size(FTF32H.path)>2**22)return;let J=null;try{J=JSON.parse(await Z.text(FTF32H.path))}catch(e){return}
  if(!J||J.v!==1)return;const NS=c.NS,PM=c.PM||new Map(),seen=new Set();NS.pauto=NS.pauto||{};let n=0,lanes=0,lost=0,fold=0;
  for(const id of(Array.isArray(J.baked)?J.baked:[]).slice(0,4096)){const M=typeof id==='string'&&PM.get(id);if(M&&NS.pauto[M.aid]){delete NS.pauto[M.aid];fold++}}
  for(const x of(Array.isArray(J.macros)?J.macros:[]).slice(0,512)){const t=x&&c.TRM.get(x.track);if(!t||t==='master'||!Array.isArray(x.items))continue;const items=[];
    for(const raw of x.items.slice(0,64)){const it=ftF32hClean(raw);if(!it)continue;if(seen.has(it.id))it.id='k'+rid();seen.add(it.id);
      for(const r of(Array.isArray(raw.routes)?raw.routes:[]).slice(0,256)){if(!r||typeof r.p!=='string')continue;let aid=null;
        if(r.k==='i'||r.k==='c'){const u=c.TRM.get(r.it);if(u&&u!=='master'&&u.inst&&/^[\w.-]{1,80}$/.test(r.p)&&(r.k!=='i'||u.inst.preset==='venom'))aid=r.k+':'+u.id+':'+r.p}
        else{const M=PM.get(r.p);if(M)aid=M.aid}
        if(!aid){lost++;continue}it.routes.push({pid:aid,a:clamp(+r.a||0,0,1),b:clamp(isFinite(+r.b)?+r.b:1,0,1),inv:!!r.inv,ax:r.ax==='y'?'y':'x'})}
      if(it.kind!=='label'&&Array.isArray(raw.lane)){const L=ftF32hPts(raw.lane);if(L.length){NS.pauto['x:'+t.id+':'+it.id]=L;lanes++}}
      items.push(it)}
    if(items.length){t.macro={items};n+=items.filter(i=>i.kind!=='label').length}}
  c.R.macros=n;c.R.macroLanes=lanes;c.R.macroFold=fold;c.R.macroLost=lost}
{const _x=FT32B.ext;FT32B.ext=async function(c){let r;try{if(_x)r=await _x.apply(this,arguments)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}
  try{await ftF32hImport(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject macros',e)}return r}}
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{if(R&&R.macros){const pl=(n,w)=>n+' '+w+(n===1?'':'s');
    L.push(pl(R.macros,'macro control')+(R.macroLanes?' and '+pl(R.macroLanes,'macro automation lane'):'')+' are kept for Fortuan 4:2:1 with their links.')}
  if(R&&R.macroFold)L.push(R.macroFold===1?'1 control moved by a macro lane gets that move as its own lane, so other apps play it.':R.macroFold+' controls moved by macro lanes get those moves as their own lanes, so other apps play them.');
  if(R&&R.macroLost)L.push(R.macroLost===1?'1 macro link points at a control that is not in the file and was left out.':R.macroLost+' macro links point at controls that are not in the file and were left out.')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.macros)L.push((R.macros===1?'1 macro control came back with its links':R.macros+' macro controls came back with their links')+(R.macroLanes?' and '+(R.macroLanes===1?'1 automation lane':R.macroLanes+' automation lanes'):'')+'.');
  if(R&&R.macroLost)L.push((R.macroLost===1?'1 macro link':R.macroLost+' macro links')+' found no control to move and were left out.')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,macros:{fold:ftF32hFold,read:ftF32hImport}});
