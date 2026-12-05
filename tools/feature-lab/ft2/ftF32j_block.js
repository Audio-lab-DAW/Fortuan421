/* v0.6xx (task FT-F32j, lane I2): the Clip launcher's scenes and clip slots in DAWproject export and import (F32a to F32i left them out).
   Export: every scene becomes a DAWproject Scene, one ClipSlot per launcher track (an empty slot has a stop button, as in Fortuan where a
   scene stops the tracks it has no clip for); slot clips loop over their own length. Fortuan-only parts (follow actions, launch quantise)
   go into fortuan/scenes.json. Import: Scenes and ClipSlots from Bitwig, Studio One or Fortuan become the new project's launcher (S.ses);
   with fortuan/scenes.json the follow actions and quantise come back too. Slot clips never play in the arrangement, so playback is unchanged.
   Names ftF32j*, FTF32J; two marked hook lines (ftF32Build before the Project element, ftF32Import after the markers).
   NB needs: nothing (song data; 421Brain plays launched slots through nbScene as before). */
const FTF32J={path:'fortuan/scenes.json',FA:new Set(['next','prev','rand','other','again','stop'])};
async function ftF32jScenes(c){const PS=c.PS,s=PS&&PS.ses,R=c.R;if(!s||!Array.isArray(s.sc)||!s.sc.length)return null;
  const sl=s.sl&&typeof s.sl==='object'?s.sl:{},used=PS.tracks.filter(t=>(t.kind==='inst'||t.kind==='audio')&&c.TR.has(t.id)&&sl[String(t.id)]&&Object.keys(sl[String(t.id)]).length);
  const out=[],J={v:1,sc:[]};let n=0;
  for(const sc of s.sc){if(!sc||!sc.id)continue;const slots=[],fa={};
    for(const t of used){const cl=sl[String(t.id)][sc.id],tid=c.TR.get(t.id);let e=null;
      if(cl&&ftF8Fits(t,cl)){e=await c.clipE(t,Object.assign({},cl,{start:0}));
        if(e){R.clips--;n++;const o=+cl.off||0;e.a.loopStart=o;e.a.loopEnd=o+(+cl.len||0);if(cl.fa&&FTF32J.FA.has(cl.fa.a))fa[tid]={a:cl.fa.a,n:Math.max(1,Math.round(+cl.fa.n||1))}}}
      slots.push(ftF32E('ClipSlot',{id:c.ID(),track:tid,hasStop:e?undefined:'true'},e))}
    out.push(ftF32E('Scene',{id:c.ID(),name:String(sc.n||'Scene').slice(0,200)},ftF32E('Lanes',{id:c.ID(),timeUnit:'beats'},slots)));J.sc.push({fa})}
  if(!out.length)return null;if(s.q!=null)J.q=+s.q;R.scenes=out.length;R.slots=n;
  if(c.files)c.files.push({path:FTF32J.path,bytes:new TextEncoder().encode(JSON.stringify(J)),deflate:true});
  return ftF32E('Scenes',{},out)}
async function ftF32jImport(c){const SC=ftF32bKid(c.P,'Scenes');if(!SC)return;const R=c.R,NS=c.NS;let J=null;
  if(c.Z&&c.Z.has(FTF32J.path)&&c.Z.size(FTF32J.path)<2**20){try{J=JSON.parse(await c.Z.text(FTF32J.path))}catch(e){J=null}}
  const ses={v:1,sc:[],sl:{}};let i=0;
  for(const se of ftF32bKids(SC,'Scene')){const scid=rid(),jx=J&&Array.isArray(J.sc)&&J.sc[i]||null;i++;
    ses.sc.push({id:scid,n:(ftF32bStr(se,'name')||'Scene '+i).slice(0,60)});
    const slots=[],find=(el,u)=>{for(const k of el.children){if(k.tagName==='ClipSlot')slots.push({e:k,u:ftF32bStr(k,'timeUnit')||u});else if(k.tagName==='Lanes')find(k,ftF32bStr(k,'timeUnit')||u)}};
    find(se,ftF32bStr(se,'timeUnit')||c.AU);
    for(const{e,u}of slots){const tref=ftF32bStr(e,'track'),tk=c.TRM.get(tref),cl=ftF32bKid(e,'Clip');if(!cl||!tk||tk==='master')continue;
      const before=new Map(NS.tracks.map(t=>[t,t.clips.length])),nc=R.clips;c.clipIn(cl,tk,u);R.clips=nc;
      for(const t of NS.tracks){if(t.clips.length<=(before.get(t)||0))continue;const x=t.clips.pop();x.start=0;
        const fa=jx&&jx.fa&&jx.fa[tref];if(fa&&FTF32J.FA.has(fa.a))x.fa={a:fa.a,n:Math.max(1,Math.min(64,Math.round(+fa.n||1)))};
        (ses.sl[String(t.id)]=ses.sl[String(t.id)]||{})[scid]=x;R.slots=(R.slots||0)+1;break}}}
  if(!ses.sc.length)return;if(J&&J.q!=null&&FTF8B_Q.some(o=>o[0]===+J.q)&&+J.q!==1)ses.q=+J.q;NS.ses=ses;R.scenes=ses.sc.length}
FT32.scenes=ftF32jScenes;FT32B.scenes=ftF32jImport;
{const _r=ftF32Report;ftF32Report=function(R){const L=_r.apply(this,arguments);try{if(R&&R.scenes)L.push('Clip launcher: '+R.scenes+(R.scenes===1?' scene':' scenes')+' with '+(R.slots||0)+((R.slots||0)===1?' clip':' clips')+' go across as scenes and clip slots; follow actions and launch quantise are kept for Fortuan 4:2:1.')}catch(e){}return L}}
{const _r=ftF32ImpReport;ftF32ImpReport=function(R){const L=_r.apply(this,arguments);try{if(R&&R.scenes)L.push('Clip launcher: '+R.scenes+(R.scenes===1?' scene':' scenes')+' with '+(R.slots||0)+((R.slots||0)===1?' clip':' clips')+' (open it from the command palette: Clip launcher).')}catch(e){}return L}}
Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,scenes:{build:ftF32jScenes,read:ftF32jImport}});
