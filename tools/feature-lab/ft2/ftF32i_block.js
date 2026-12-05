/* v0.6xx (task FT-F32i, lane I2): track modulators (LFO, Envelope, Sidechain, Steps, particles) in DAWproject export and import
   (F32a to F32h left them out). DAWproject 1.0 has no place for a modulator, so other apps play the controls at their set value;
   Fortuan: every modulator, its settings and its targets go into fortuan/mods.json, targets by DAWproject parameter id (instrument
   knobs and macro controls by Track id), the Sidechain's source by Track id; opening the file in Fortuan 4:2:1 puts them back on the
   new tracks. Targets not in the file are left out and the report says how many. The open song is never changed.
   Names ftF32i*, FTF32I; no hook lines (wraps ftF32Build, FT32B.ext and the two reports).
   NB needs: nothing (song data; 421Brain runs modulators as before). */
const FTF32I={path:'fortuan/mods.json',ire:/^(i|c|x):([^:]+):(.+)$/,key:/^\w{1,24}$/};
/* plain values only: numbers, booleans, short strings, short lists of numbers */
function ftF32iPlain(o,skip){const r={};if(!o||typeof o!=='object')return r;
  for(const[k,v]of Object.entries(o)){if(skip&&skip.has(k)||!FTF32I.key.test(k))continue;
    if(typeof v==='number'){if(isFinite(v))r[k]=v}else if(typeof v==='boolean')r[k]=v;else if(typeof v==='string')r[k]=v.slice(0,80);
    else if(Array.isArray(v)&&v.length<=256&&v.every(x=>typeof x==='number'&&isFinite(x)))r[k]=v.slice()}return r}
/* export: fortuan/mods.json */
function ftF32iExt(c,X){const pid=c.pid,TR=c.TR,R=c.R,out=[];let n=0,lost=0;
  for(const t of X.tracks||[]){if(!t||!Array.isArray(t.mods)||!t.mods.length||!TR.has(t.id))continue;const list=[];
    for(const m of t.mods){if(!m||typeof m.type!=='string')continue;const o=ftF32iPlain(m,new Set(['p','routes']));o.p=ftF32iPlain(m.p);o.routes=[];
      if(typeof o.p.src==='string'&&o.p.src!=='master'){if(TR.has(o.p.src))o.p.src='T:'+TR.get(o.p.src);else{o.p.src='master';lost++}}
      for(const r of Array.isArray(m.routes)?m.routes:[]){if(!r||typeof r.pid!=='string')continue;const q=ftF32iPlain(r,new Set(['pid','last']))/* last: live value, not song data */,T=pid&&pid.get(r.pid),k=FTF32I.ire.exec(r.pid);
        if(T)q.p=T.id;else if(k&&TR.has(k[2]))Object.assign(q,{k:k[1],it:TR.get(k[2]),p:k[3]});else{lost++;continue}o.routes.push(q)}
      list.push(o);n++}
    if(list.length)out.push({track:TR.get(t.id),list})}
  if(!out.length)return;
  c.files.push({path:FTF32I.path,bytes:new TextEncoder().encode(JSON.stringify({v:1,mods:out})),deflate:true});R.mods=n;R.modLost=lost}
{const _b=ftF32Build;ftF32Build=async function(o){o=Object.assign({},o||{});const X=o.song||S,ex=o.ext;
  o.ext=c=>{try{if(ex)ex(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}try{ftF32iExt(c,X)}catch(e){console.error('Fortuan 4:2:1 DAWproject modulators',e)}};
  return _b.call(this,o)}}
FT_HOOKS.dawproject.build=ftF32Build;
/* import: a Fortuan-made file brings its modulators back (after the macros, so links to macro controls find them) */
async function ftF32iImport(c){const Z=c.Z;if(!Z||!Z.has(FTF32I.path)||Z.size(FTF32I.path)>2**22)return;let J=null;try{J=JSON.parse(await Z.text(FTF32I.path))}catch(e){return}
  if(!J||J.v!==1||!Array.isArray(J.mods))return;const PM=c.PM||new Map(),seen=new Set(),trk=id=>{const u=c.TRM.get(id);return u&&u!=='master'?u:null};let n=0,lost=0;
  for(const x of J.mods.slice(0,512)){const t=x&&trk(x.track);if(!t||!Array.isArray(x.list))continue;const L=[];
    for(const raw of x.list.slice(0,64)){if(!raw||typeof raw.type!=='string'||!MODT[raw.type])continue;const m=ftF32iPlain(raw,new Set(['p','routes']));
      m.id=typeof m.id==='string'&&/^[\w-]{1,40}$/.test(m.id)&&!seen.has(m.id)?m.id:'m'+rid();seen.add(m.id);m.off=!!m.off;m.p=ftF32iPlain(raw.p);m.routes=[];
      if(typeof m.p.src==='string'&&m.p.src!=='master'){const u=m.p.src.startsWith('T:')&&c.TRM.get(m.p.src.slice(2));m.p.src=u&&u!=='master'&&u!==t?u.id:(u==='master'?'master':(lost++,'master'))}
      for(const r of(Array.isArray(raw.routes)?raw.routes:[]).slice(0,256)){if(!r||typeof r.p!=='string')continue;let aid=null;
        if(r.k==='i'||r.k==='c'){const u=trk(r.it);if(u&&u.inst&&/^[\w.-]{1,80}$/.test(r.p)&&(r.k!=='i'||u.inst.preset==='venom'))aid=r.k+':'+u.id+':'+r.p}
        else if(r.k==='x'){const u=trk(r.it);if(u&&u.macro&&Array.isArray(u.macro.items)&&u.macro.items.some(i=>i&&i.id===r.p))aid='x:'+u.id+':'+r.p}
        else{const M=PM.get(r.p);if(M)aid=M.aid}
        if(!aid){lost++;continue}const q=ftF32iPlain(r,new Set(['p','k','it']));q.pid=aid;q.d=clamp(isFinite(+q.d)?+q.d:0,-8,8);if(q.b!=null)q.b=clamp(+q.b||0,0,1);m.routes.push(q)}
      L.push(m);n++}
    if(L.length)t.mods=L}
  c.R.mods=n;c.R.modLost=lost}
{const _x=FT32B.ext;FT32B.ext=async function(c){let r;try{if(_x)r=await _x.apply(this,arguments)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}
  try{await ftF32iImport(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject modulators',e)}return r}}
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{if(R&&R.mods)L.push((R.mods===1?'1 modulator is':R.mods+' modulators are')+' kept for Fortuan 4:2:1 with their targets (other apps have no modulators and play those controls at their set value).');
  if(R&&R.modLost)L.push(R.modLost===1?'1 modulator target is not in the file and was left out.':R.modLost+' modulator targets are not in the file and were left out.')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.mods)L.push(R.mods===1?'1 modulator came back with its targets.':R.mods+' modulators came back with their targets.');
  if(R&&R.modLost)L.push((R.modLost===1?'1 modulator target':R.modLost+' modulator targets')+' found nothing to move and were left out.')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,mods:{read:ftF32iImport,plain:ftF32iPlain}});
