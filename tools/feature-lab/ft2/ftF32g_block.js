/* v0.6xx (task FT-F32g, lane I2): send automation and instrument knob automation in DAWproject export and import (F32a left them out).
   Sends: a send lane (FT-F21's 't:<track>:sd-<return>') targets the Send's own Volume parameter, which DAWproject 1.0 has, so Bitwig,
   Studio One and Cubase play the send moving; a send that is only automated (its knob at 0) is written too. Import reads such lanes from
   any app. Instrument knobs (Venom's 'i:' lanes and the instrument controls' 'c:' lanes) have no place in another app's file (the
   instrument is a Fortuan device there), so they go into fortuan/lanes.json by DAWproject Track id: Fortuan puts them back exactly.
   Macro lanes stay left out (the report says so). The open song is never changed.
   Names ftF32g*, FTF32G; hook lines marked task FT-F32g in ftF32Build's chan (FT32.sends, FT32.sendId) and ftF32Import (send map).
   NB needs: nothing (song data; 421Brain plays the restored lanes as before). */
const FTF32G={path:'fortuan/lanes.json',re:/^(i|c):([^:]+):(.+)$/};
/* the sends of a track to write: its real sends, plus returns it only sends to through automation (level 0 now) */
function ftF32gSends(t,PS){const o=Object.entries(t.sends||{}).filter(([r,lv])=>lv>0),pa=PS.pauto||{};
  for(const r of PS.tracks)if(r.kind==='return'&&!o.some(e=>e[0]===r.id)){const L=pa['t:'+t.id+':sd-'+r.id];if(Array.isArray(L)&&L.length)o.push([r.id,0])}return o}
/* the Send's Volume id: send lanes point at it */
function ftF32gSendId(pid,t,r,id,PS,R){const aid='t:'+t.id+':sd-'+r;pid.set(aid,{id,v:x=>SPEC_SEND.v(x)});const L=(PS.pauto||{})[aid];if(Array.isArray(L)&&L.length)R.sendLanes=(R.sendLanes||0)+1;return id}
FT32.sends=ftF32gSends;FT32.sendId=ftF32gSendId;
/* the instrument lanes of the song, by DAWproject Track id: [{track,k,p,pts}] */
function ftF32gLanes(PS,TR){const o=[];for(const[k,P]of Object.entries(PS.pauto||{})){const m=FTF32G.re.exec(k);if(!m||!Array.isArray(P)||!P.length)continue;
    const t=PS.tracks.find(x=>x.id===m[2]);if(!t||!t.inst||!TR.has(t.id))continue;
    o.push({track:TR.get(t.id),k:m[1],p:m[3],pts:P.filter(q=>q&&isFinite(+q.b)&&isFinite(+q.v)).map(q=>({b:+q.b,v:+q.v,...(q.c?{c:+q.c}:{})}))})}return o}
{const _b=ftF32Build;ftF32Build=async function(o){o=Object.assign({},o||{});const ex=o.ext;
  o.ext=c=>{try{if(ex)ex(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}
    try{const L=ftF32gLanes(c.PS,c.TR);if(L.length){c.files.push({path:FTF32G.path,bytes:new TextEncoder().encode(JSON.stringify({v:1,lanes:L})),deflate:true});
      for(const x of L){if(c.R.autoSkip[x.k]>0&&!--c.R.autoSkip[x.k])delete c.R.autoSkip[x.k]}c.R.instLanes=L.length}}catch(e){console.error('Fortuan 4:2:1 DAWproject lanes',e)}};
  return _b.call(this,o)}}
FT_HOOKS.dawproject.build=ftF32Build;
/* import: a Fortuan-made file brings its instrument lanes back (only onto Fortuan instruments that came back) */
async function ftF32gImport(c){const Z=c.Z;if(!Z||!Z.has(FTF32G.path)||Z.size(FTF32G.path)>2**22)return;let J=null;try{J=JSON.parse(await Z.text(FTF32G.path))}catch(e){return}
  if(!J||J.v!==1||!Array.isArray(J.lanes))return;let n=0;c.NS.pauto=c.NS.pauto||{};
  for(const x of J.lanes.slice(0,4096)){const t=x&&c.TRM.get(x.track);if(!t||t==='master'||!t.inst||(x.k!=='i'&&x.k!=='c')||typeof x.p!=='string'||!/^[\w.-]{1,80}$/.test(x.p)||!Array.isArray(x.pts))continue;
    if(x.k==='i'&&t.inst.preset!=='venom')continue;
    const L=x.pts.filter(q=>q&&isFinite(+q.b)&&isFinite(+q.v)).slice(0,20000).map(q=>{const r={b:Math.max(0,+q.b),v:clamp(+q.v,0,1)};if(isFinite(+q.c)&&+q.c)r.c=clamp(+q.c,-5,5);return r}).sort((a,z)=>a.b-z.b);
    if(L.length){c.NS.pauto[x.k+':'+t.id+':'+x.p]=L;n++}}
  c.R.instLanes=n}
{const _x=FT32B.ext;FT32B.ext=async function(c){try{await ftF32gImport(c)}catch(e){console.error('Fortuan 4:2:1 DAWproject lanes',e)}if(_x)return _x.apply(this,arguments)}}
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{
  const sk=R&&R.autoSkip?Object.keys(R.autoSkip):[],i=L.findIndex(l=>/a macro or a send was|macros or sends were/.test(l));
  if(i>=0&&sk.length===1&&sk[0]==='x'){const n=R.autoSkip.x;L[i]=n+(n===1?' macro automation lane was':' macro automation lanes were')+' left out.'}
  if(R&&R.sendLanes)L.push(R.sendLanes===1?'1 send automation lane came across on its send.':R.sendLanes+' send automation lanes came across on their sends.');
  if(R&&R.instLanes)L.push((R.instLanes===1?'1 automation lane of an instrument knob is':R.instLanes+' automation lanes of instrument knobs are')+' kept for Fortuan 4:2:1 only (other apps show the instrument as missing).')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.instLanes)L.push(R.instLanes===1?'1 instrument knob lane came back.':R.instLanes+' instrument knob lanes came back.')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,lanes:{sends:ftF32gSends,list:ftF32gLanes,read:ftF32gImport}});