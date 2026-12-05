/* v0.6xx (task FT-F32e, lane I2): VCA faders in DAWproject export and import (F32a left them out). DAWproject 1.0 has a 'vca' channel role
   but no way to say which channels a VCA moves, so other apps get each member's real level: the VCA's level and mute are folded into
   the member's channel volume, and where the VCA or the member has automation, the member's volume lane is written as the level it
   really plays at (FT-F27b's bake, within 0.05 dB). The VCAs themselves go into fortuan/vca.json (other apps ignore it): Fortuan reads
   it back and restores each VCA, its lane, its members and their own faders and volume lanes exactly. The open song is never changed.
   Names ftF32e*, FTF32E; hook lines marked task FT-F32e in ftF32Build (o.song, o.ext) and ftF32Import (FT32B.ext); FT_HOOKS.dawproject.vca.
   NB needs: nothing (export and import read and write song data; 421Brain plays the restored VCAs as before). */
const FTF32E={path:'fortuan/vca.json'};
/* the song as other apps should hear it: members carry their VCA, the VCA lanes are left out. Returns {song, info} or null (no VCAs) */
function ftF32eFold(X){const vs=Array.isArray(X.vca)?X.vca.filter(v=>v&&v.id):[];if(!vs.length)return null;
  const pa=Object.assign({},X.pauto||{}),info={v:1,vca:vs.map(v=>({id:v.id,n:v.n,db:v.db,mute:!!v.mute})),lanes:{},members:[]};
  for(const k of Object.keys(pa))if(k.startsWith('vca:')){const id=k.slice(4);if(vs.some(v=>v.id===id)&&(pa[k]||[]).length)info.lanes[id]=JSON.parse(JSON.stringify(pa[k]));delete pa[k]}
  const tracks=X.tracks.map(t=>{if(!t.vca||t.kind==='return')return t;const v=vs.find(q=>q.id===t.vca);if(!v)return t;
    const own=(X.pauto||{})['t:'+t.id+':vol'],m={id:t.id,vca:v.id,vol:+t.vol||0,lane:own&&own.length?JSON.parse(JSON.stringify(own)):null};info.members.push(m);
    if(m.lane||info.lanes[v.id])pa['t:'+t.id+':vol']=ftF27bBaked(t,v);
    return Object.assign({},t,{vol:(+t.vol||0)*ftF27Lin(v)})});
  return{song:Object.assign({},X,{tracks,pauto:pa}),info}}
/* export: fold, then write fortuan/vca.json with the members by their DAWproject Track ids */
{const _b=ftF32Build;ftF32Build=async function(o){o=Object.assign({},o||{});let F=null;
  if(!o.song){try{F=ftF32eFold(S)}catch(e){console.error('Fortuan 4:2:1 DAWproject VCA fold',e);F=null}}
  if(F){o.song=F.song;const ex=o.ext;o.ext=c=>{try{if(ex)ex(c)}catch(e){}const J=Object.assign({},F.info,{members:F.info.members.map(m=>Object.assign({},m,{track:c.TR.get(m.id)})).filter(m=>m.track)});
    J.members.forEach(m=>delete m.id);c.files.push({path:FTF32E.path,bytes:new TextEncoder().encode(JSON.stringify(J)),deflate:true});c.R.vca=J.vca.length;c.R.vcaMembers=J.members.length}}
  return _b.call(this,o)}}
if(FT_HOOKS.dawproject&&FT_HOOKS.dawproject.build!==ftF32Build)FT_HOOKS.dawproject.build=ftF32Build;
function ftF32ePts(P){return(Array.isArray(P)?P:[]).filter(q=>q&&isFinite(+q.b)&&isFinite(+q.v)).map(q=>Object.assign({},q,{b:Math.max(0,+q.b),v:clamp(+q.v,0,1)})).sort((a,z)=>a.b-z.b)}
/* import: a Fortuan-made file brings its VCAs back (members by Track id), others have no fortuan/vca.json and nothing changes */
async function ftF32eImport(c){const Z=c.Z;if(!Z||!Z.has(FTF32E.path)||Z.size(FTF32E.path)>2**20)return;let J=null;try{J=JSON.parse(await Z.text(FTF32E.path))}catch(e){return}
  if(!J||J.v!==1||!Array.isArray(J.vca))return;const NS=c.NS,vs=J.vca.filter(v=>v&&typeof v.id==='string'&&v.id).slice(0,64).map(v=>({id:v.id,n:String(v.n||'VCA').slice(0,60),db:Math.max(-60,Math.min(6,Math.round((+v.db||0)*10)/10)),mute:!!v.mute}));
  if(!vs.length)return;const ids=new Set(vs.map(v=>v.id));NS.vca=vs;NS.pauto=NS.pauto||{};
  for(const[id,P]of Object.entries(J.lanes||{})){const L=ftF32ePts(P);if(ids.has(id)&&L.length)NS.pauto['vca:'+id]=L}
  let n=0;for(const m of J.members||[]){const t=m&&c.TRM.get(m.track);if(!t||t==='master'||!ids.has(m.vca)||t.kind==='return')continue;
    t.vca=m.vca;t.vol=Math.max(0,+m.vol||0);const k='t:'+t.id+':vol',L=ftF32ePts(m.lane);if(L.length)NS.pauto[k]=L;else delete NS.pauto[k];n++}
  c.R.vca=vs.length;c.R.vcaMembers=n}
FT32B.ext=ftF32eImport;
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{if(R&&R.vca)L.push((R.vca===1?'1 VCA fader was':R.vca+' VCA faders were')+' folded into the levels of '+
  (R.vcaMembers===1?'its member':'their '+R.vcaMembers+' members')+' for other apps; Fortuan 4:2:1 opens them as VCAs again.')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.vca)L.push((R.vca===1?'1 VCA fader came':R.vca+' VCA faders came')+' back with '+
  (R.vcaMembers===1?'its member':'their '+R.vcaMembers+' members')+' and automation.')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,vca:{fold:ftF32eFold,read:ftF32eImport}});
