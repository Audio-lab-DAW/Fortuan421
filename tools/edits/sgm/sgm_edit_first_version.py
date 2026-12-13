import sys,re
p=sys.argv[1];blk=open(sys.argv[2]).read();s=open(p).read()
def rep(old,new,cnt=1):
    global s
    n=s.count(old)
    assert n==cnt,(n,old[:90])
    s=s.replace(old,new)
# 1. the block after NEUV
a="const NEUV='1.20.1',NEUBASE=`https://cdn.jsdelivr.net/npm/onnxruntime-web@${NEUV}/dist/`;\n"
i=s.index(a)
# insert after neuCached (end of neural section) so neuTo44 etc exist; the block only defines functions/consts that read NEUM
b="async function neuCached(kind){"
j=s.index(b);j=s.index("\n",j)+1
s=s[:j]+blk+s[j:]
# 2. neuSeparate dispatches spectrogram models
rep("async function neuSeparate(buf,kind,keep,prog,onCols){const M=NEUM[kind],",
    "async function neuSeparate(buf,kind,keep,prog,onCols){if(NEUM[kind]&&NEUM[kind].fam==='rf')return sgmSeparate(buf,kind,keep,prog,onCols);/* task SGM */const M=NEUM[kind],")
# neuCached: either file of a spectrogram model
rep("async function neuCached(kind){try{const c=await caches.open('audiolab-models');return!!(await c.match(NEUM[kind].url))}catch(e){return false}}",
    "async function neuCached(kind){try{const c=await caches.open('audiolab-models'),M=NEUM[kind];if(M.fam==='rf')return!!((await c.match(M.url16))||(await c.match(M.url32)));return!!(await c.match(M.url))}catch(e){return false}}")
# 3. stop also stops the spectrogram worker
rep("function sgStopNeural(){if(NEUWK){NEUWK.terminate();NEUWK=null}",
    "function sgStopNeural(){if(NEUWK){NEUWK.terminate();NEUWK=null}if(typeof SGMWK!=='undefined'&&SGMWK){SGMWK.terminate();SGMWK=null}")
# 4. sgJob: chunk geometry per model
rep("function sgJob(o){const quick=o.kind==='quick',sr=quick?o.sr:44100,total=quick?o.len:Math.ceil(o.len*44100/o.sr),N=343980,ST=N-Math.floor(N/4);",
    "function sgJob(o){const quick=o.kind==='quick',sr=quick?o.sr:44100,total=quick?o.len:Math.ceil(o.len*44100/o.sr),RM=!quick&&NEUM[o.kind]&&NEUM[o.kind].M,N=RM?(RM.logical||RM.L):343980,ST=RM?Math.floor(N*.75):N-Math.floor(N/4);/* task SGM: spectrogram models step 3/4 of their segment */")
# 5. sheet label and sub line, pill text
rep("<span class=\"sgEn\">${esc(j.kind==='quick'?eng:(j.kind==='n6'?'HTDemucs 6 stems':'HTDemucs 4 stems'))}</span>",
    "<span class=\"sgEn\">${esc(sgmLabel(j.kind))}</span>")
rep("'HTDemucs v4 by Meta on this computer. You can keep working; Stop changes nothing.'",
    "(j.kind==='n4'||j.kind==='n6'?'HTDemucs v4 by Meta':sgmInfo(j.kind).model)+' on this computer'+(NEUM[j.kind]&&NEUM[j.kind].ep==='webgpu'?' (graphics chip)':NEUM[j.kind]&&NEUM[j.kind].ep==='wasm'?' (no graphics chip found: slow)':'')+'. You can keep working; Stop changes nothing.'")
rep("mdJob('stem',j.kind==='quick'?'Splitting into stems':'Separating with HTDemucs',j.done/j.n)",
    "mdJob('stem',j.kind==='quick'?'Splitting into stems':'Separating with '+sgmLabel(j.kind),j.done/j.n)")
# 6. stemAsk: the dropdown
old_eng=s[s.index("<div class=\"stEng\">${[['n4','🧠 Neural · 4 stems'"):]
old_eng=old_eng[:old_eng.index("</div><div class=\"stQ\" hidden>")+len("</div>")]
new_eng="<div class=\"stEng sgmPick\"><label class=\"sgmL\"><span>Model</span><select name=\"steng\" data-al=\"stem.model\" title=\"Which model splits the audio\">${SGM_LIST.map(([g,a])=>`<optgroup label=\"${g}\">${a.map(([k,l])=>`<option value=\"${k}\">${esc(l)}</option>`).join('')}</optgroup>`).join('')}</select></label><div class=\"sgmD\"><b></b><span></span><em></em></div></div>"
assert s.count(old_eng)==1;s=s.replace(old_eng,new_eng)
rep("const eng=()=>m.querySelector('[name=steng]:checked').value,",
    "const sel=m.querySelector('[name=steng]');if(UI.sgEng&&NEUM[UI.sgEng]||UI.sgEng==='quick')sel.value=UI.sgEng;const eng=()=>sel.value,")
rep("m.addEventListener('change',e=>{if(e.target.name==='steng')drawC()});drawC();for(const k of['n4','n6'])neuCached(k).then(c=>{const el=m.querySelector(`[data-cache=\"${k}\"]`);if(el&&c)el.textContent='downloaded'});",
    "const drawD=async()=>{const k=eng(),I=sgmInfo(k),D=m.querySelector('.sgmD');D.querySelector('b').textContent=I.model;D.querySelector('span').textContent=I.best;const em=D.querySelector('em');em.textContent='';if(k==='quick'){em.textContent='Built in, no download.';return}\n"
    "    const M=await sgmPlan(k),c=await neuCached(k);if(eng()!==k)return;em.textContent=(c?'Downloaded: works offline.':'Downloads '+M.mb+' MB once, then works offline.')+(M.ep==='webgpu'?' Runs on the graphics chip.':M.ep==='wasm'?' No graphics chip found: this model will be slow here.':'')};/* task SGM */\n"
    "  m.addEventListener('change',e=>{if(e.target.name==='steng'){drawC();drawD()}});drawC();drawD();")
rep("$('#stGo',m).onclick=()=>{const P={engine:eng()};",
    "$('#stGo',m).onclick=()=>{const P={engine:eng()};UI.sgEng=P.engine;saveUI();")
# 7. stemsFor: plan first, keep the source for listening, replace the original clip
rep("  for(;;){const q=PS.engine==='quick',M=q?null:NEUM[PS.engine],names=q?names0:M.stems,cols=q?cols0:M.cols;",
    "  for(;;){const q=PS.engine==='quick',M=q?null:NEUM[PS.engine],names=q?names0:M.stems,cols=q?cols0:M.cols;if(!q&&M.fam==='rf')await sgmPlan(PS.engine);")
rep("const got=j.stems.map(x=>bufs[x.k]);j.bufs=got;",
    "const got=j.stems.map(x=>bufs[x.k]);j.bufs=got;j.src=src;")
rep("  if(j.sheet){sgDrop(j,j.sheet);j.sheet.remove();j.sheet=null}\n  if(!pick||!pick.length)",
    "  sgmStop();if(j.sheet){sgDrop(j,j.sheet);j.sheet.remove();j.sheet=null}\n  if(!pick||!pick.length)")
rep("pick.forEach((li,n)=>{const x=j.stems[li],b=got[li],id=addBuf(b),nt=mkTrack('audio',null,t.name+' · '+x.name,x.col);S.tracks.splice(at+n,0,nt);",
    "pick.forEach((li,n)=>{const x=j.stems[li],b=got[li],id=addBuf(b),nt=mkTrack('audio',null,t.name+' · '+x.name,x.col);if(t.grp)nt.grp=t.grp;S.tracks.splice(at+n,0,nt);")
rep("  c.mute=true;changed(true);j.added=pick.length;j.under=t.name;",
    "  /* task SGM (Ilja 13 Dec 19:47): the stems replace the original clip; its track goes too when nothing else is on it (one undo step) */\n"
    "  t.clips=t.clips.filter(x=>x!==c);if(!t.clips.length&&t.kind==='audio'){S.tracks=S.tracks.filter(x=>x!==t);if(PR.tid===t.id)closePR();if(selT===t.id)selT=S.tracks[at-1]?S.tracks[at-1].id:null}\n"
    "  changed(true);j.added=pick.length;j.under=t.name;")
rep("added below. The original clip is muted. Quick split is approximate: use it for sketching and remixing.'",
    "added. They replace the original clip (Undo brings it back). Quick split is approximate: use it for sketching and remixing.'",2)
rep("added below. The original clip is muted.`","added. They replace the original clip (Undo brings it back).`",2)
rep("'<span class=\"ph\">The original clip is muted.</span>'","'<span class=\"ph\">They replace the original clip.</span>'")
# 8. listen buttons when done
rep("    if(d&&!m.querySelector('.sgCk'))m.querySelectorAll('.sgLn[data-s]')",
    "    if(d)sgmListen(m,j);/* task SGM: play each stem before adding */\n    if(d&&!m.querySelector('.sgCk'))m.querySelectorAll('.sgLn[data-s]')")
rep("dis.onclick=()=>{if(j.pick)j.pick(null)};","dis.onclick=()=>{sgmStop();if(j.pick)j.pick(null)};")
# 9. css
css=(".sgmPick{display:flex;flex-direction:column;gap:6px}.sgmL{display:flex;align-items:center;gap:10px}.sgmL span{color:#9a9fb0;font-size:var(--fs1)}.sgmL select{flex:1;min-width:0}"
 ".sgmD{display:flex;flex-direction:column;gap:2px;padding:8px 10px;border-radius:9px;border:1px solid rgba(255,255,255,.1);background:rgba(255,255,255,.03)}.sgmD b{font-weight:600}.sgmD span{color:#9a9fb0;font-size:var(--fs1)}.sgmD em{font-style:normal;color:#6fe6ae;font-size:var(--fs1)}"
 ".sgmPb{flex:none;width:18px;height:18px;padding:0;border-radius:4px;font-size:9px;line-height:18px;text-align:center}.sgmPb.on{background:var(--blue,#2f6fe0);color:#fff}.sgLn.sgmOn .sgNm{color:#fff}.sgCv.sgmSeek{cursor:pointer}"
 ".sgmPh{position:absolute;inset:0;pointer-events:none;will-change:transform}.sgmPh::before{content:'';position:absolute;top:0;bottom:0;left:0;border-left:1px solid #fff;box-shadow:0 0 4px rgba(255,255,255,.6)}.sgOv{overflow:hidden}\n")
anchor=".sgL{position:relative;display:flex;"
k=s.index(anchor);s=s[:k]+css+s[k:]
open(p,'w').write(s);print('ok')
