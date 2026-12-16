/* ===== task CVA (Ilja, 16 Dec 2026: "Everything you do on the clip view stays on the clip view. Nothing goes to the arrangement. These are both
   separate."). The clip view (the loop dock left of the song start, Clips only = that dock over the whole area, or the old Clips grid) and the
   arrangement are two worlds. Every way to add or make a clip that starts in the clip view now makes a launcher clip (S.ses slot, shown in the
   loop dock), never a song clip:
   - double-click an empty dock row: an instrument track gets a new 1-bar MIDI clip (piano roll opens), an audio track asks for a sample;
     double-click a docked MIDI loop opens its notes;
   - right-click an empty dock row: the dock menu starts with "New MIDI clip" / "Add a sample…" for that track; a loop's menu gets Duplicate;
   - the track menu (header, Mixer) while Clips only is shown: Add MIDI clip here and Import audio… go into the clip view;
   - files from the computer and samples from the sample browser dropped on the dock, the browser's To a track / double-click while Clips only
     is shown, MIDI files, Split into stems and Convert to MIDI chosen while adding, Paste (⌘V), Capture (MIDI and sound), Bounce to new audio
     track and the transport Record button (MIDI take into a new slot of the armed instrument track) while Clips only is shown;
   - Delete / ⌘D cannot touch a song clip you cannot see: entering Clips only clears the arrangement selection.
   How: an add from the clip view puts its clip at a far-away start (CVA.AT); cvaSweep (after the action, and on changed()) moves every clip
   at that start into the first free slot of its track (a new "Dock N" scene when all are full). A bounce still rendering (akj) waits until it
   has its audio. Actions that compute their own start (capture, bounce, MIDI files) run in cvaScope: the clips they made are moved the same way.
   Deliberate song writes stay as they were: "Record the loops into the song", "Place in the song", dragging a loop into the song.
   CPU: nothing per frame; one pass over the track clip lists per changed() (no allocation unless something is moved).
   Off switch: UI.cvaX=false. window.CVA_HOOKS: on, clips, inDock, put, newMidi, importTo, sweep, scope. */
const CVA={AT:-1e6,imp:0,busy:0,menu:null,ctx:null,last:null};
function cvaOn(){return UI.cvaX!==false}
function cvaClips(){try{return cvaOn()&&typeof clvView==='function'&&clvView()==='clips'}catch(e){return false}}
function cvaFar(c){return!!c&&typeof c.start==='number'&&c.start<=CVA.AT/2}
/* the loop dock under a point of the arrangement canvas: left of the song start, on a track row (x only when rows=false) */
function cvaInDock(p,rows){if(!cvaOn()||!p||!odkOn())return false;const xs=X0+(0-V.x)*V.ppb;if(!(p.x>X0&&p.x<xs-4&&p.y>=AY))return false;if(rows===false)return true;const yy=p.y-AY+V.y;return yy>=0&&yy<TOTH}
function cvaRow(p){const yy=p.y-AY+V.y;if(yy<0||yy>=TOTH)return null;const t=S.tracks[trackAt(yy)];return t&&!HIDT.has(t)?t:null}
/* the first scene with an empty slot for this track, or a new "Dock N" scene */
function cvaSc(t){const s=ftF8Ses(true);let sc=s.sc.find(x=>!ftF8Slot(t.id,x.id));if(!sc){sc={id:rid(),n:ftF8Name('Dock '+(s.sc.length+1))};s.sc.push(sc)}return sc}
function cvaPut(t,c){const sc=cvaSc(t),k=odkCopy(c,0);ftF8Put(t.id,sc.id,k);CVA.last={t,sc,c:k};return CVA.last}
function cvaNewMidi(t){if(!t||t.kind!=='inst'){toast('MIDI clips go on instrument tracks.');return null}pushUndo();const sc=cvaSc(t),c=mkClip({start:0,len:ftF8Bar(),name:t.name,notes:[]});ftF8Put(t.id,sc.id,c);
  try{odkFit()}catch(e){}selectTrack(t.id);ftF8Done();ftF8Edit(t.id,sc.id);CVA.last={t,sc,c};return c}
function cvaImport(t){fileTarget={tid:t&&t.kind==='audio'?t.id:null,at:CVA.AT,idx:t?S.tracks.indexOf(t)+1:S.tracks.length};$('#file').click()}
/* move every clip parked at the far-away start into the clip view */
function cvaSweep(){if(CVA.busy)return 0;let n=0,any=false;for(const t of S.tracks){const L=t.clips;if(L)for(let i=0;i<L.length;i++)if(cvaFar(L[i])){any=true;break}if(any)break}if(!any)return 0;
  CVA.busy=1;try{for(const t of S.tracks){if(!t.clips||!t.clips.some(cvaFar))continue;const keep=[];for(const c of t.clips){if(!cvaFar(c)){keep.push(c);continue}
      if(c.akj&&!c.buf){keep.push(c);continue}/* a bounce still rendering: moved once it has its audio */
      if(!ftF8Fits(t,c)){c.start=0;keep.push(c);continue}
      const P=cvaPut(t,c);n++;if(selC===c.id)selC=null;try{SELCS.delete(c.id)}catch(e){}if(PR.open&&PR.cid===c.id)setTimeout(()=>{try{openPR(t,P.c)}catch(e){}},0)}
    t.clips=keep}
    if(n){try{odkFit()}catch(e){}ftF8Done();toast(n===1?'Added to the clip view.':'Added '+n+' clips to the clip view.')}}finally{CVA.busy=0}return n}
/* run an action that makes song clips at a start of its own; the clips it made go to the clip view */
function cvaScope(fn,self,args){const seen=new Set();for(const t of S.tracks)for(const c of t.clips||[])seen.add(c);
  const mv=()=>{for(const t of S.tracks)for(const c of t.clips||[])if(!seen.has(c))c.start=CVA.AT;cvaSweep()};let r;try{r=fn.apply(self,args)}catch(e){mv();throw e}
  if(r&&typeof r.then==='function')return r.then(v=>{mv();return v},e=>{mv();throw e});mv();return r}
{const _c=changed;changed=function(){const r=_c.apply(this,arguments);if(!CVA.imp&&!CVA.busy)try{cvaSweep()}catch(e){console.warn('Fortuan clip view adds',e)}return r}}
/* imports: from the clip view they start far away; Split into stems / Convert to MIDI / MIDI files follow (scope) */
{const _i=importFiles;importFiles=async function(files,tid,at,idx){if(!cvaOn()||!(at!=null&&at<=CVA.AT/2))return _i.apply(this,arguments);CVA.imp++;
  try{return await cvaScope(_i,this,arguments)}finally{CVA.imp--;try{cvaSweep()}catch(e){}}}}
/* stems from a clip-view import: the split removes a track that is left empty in the song; a track with docked loops stays */
{const _s=stemsFor;stemsFor=async function(t,c){if(!cvaFar(c))return _s.apply(this,arguments);const s=S.ses,row=s&&s.sl&&s.sl[String(t.id)],i=S.tracks.indexOf(t);
  try{return await _s.apply(this,arguments)}finally{if(row&&Object.keys(row).length&&!S.tracks.includes(t)){S.tracks.splice(Math.min(Math.max(0,i),S.tracks.length),0,t);ftF8Ses(true).sl[String(t.id)]=row;changed(true)}}}}
/* the sample browser: To a track / double-click / drag while the clip view is in front */
{const _u=ftsbUse;ftsbUse=async function(en,mode){if(mode==='sampler'||!cvaClips())return _u.apply(this,arguments);const f=await ftsbFile(en);if(!f)return false;const t=curT();
  importFiles([f],t&&t.kind==='audio'&&S.tracks.includes(t)?t.id:null,CVA.AT);return true}}
/* capture and bounce while Clips only is shown */
{const _a=capInsert;capInsert=function(){return cvaClips()?cvaScope(_a,this,arguments):_a.apply(this,arguments)}}
{const _a=capAudio;capAudio=function(){return cvaClips()?cvaScope(_a,this,arguments):_a.apply(this,arguments)}}
{const _a=c3KeepSound;c3KeepSound=function(){return cvaClips()?cvaScope(_a,this,arguments):_a.apply(this,arguments)}}
{const _a=bounceTrack;bounceTrack=function(){return cvaClips()?cvaScope(_a,this,arguments):_a.apply(this,arguments)}}
/* Paste (⌘V) while Clips only is shown: clips go into free slots of the tracks from the selected one down */
function cvaPaste(e){let P=null;const txt=e&&e.clipboardData?e.clipboardData.getData('text/plain'):'';if(txt&&txt.startsWith('AUDIOLAB:')){try{P=JSON.parse(txt.slice(9))}catch(x){}}
  if(CLIPB&&(!P||JSON.stringify(P).length===JSON.stringify(CLIPB).length))P=CLIPB;if(!P||P.kind==='notes'||P.kind==='track')return null;if(e)e.preventDefault();
  if(P.kind!=='clips'){toast('Automation is pasted in the arrangement. Turn the Arrangement on to paste it.');return true}
  pushUndo();const ti0=Math.max(0,S.tracks.findIndex(q=>q.id===selT));let n=0,made=0;const rowMap=new Map();
  for(const it of P.rows){let t=S.tracks[ti0+it.ri];if(!t||!ftF8Fits(t,it.c)||(t.kind!=='inst'&&t.kind!=='audio')){if(rowMap.has(it.ri))t=rowMap.get(it.ri);else{t=mkTrack(it.src.kind,it.src.kind==='inst'&&it.src.inst?it.src.inst.preset:null,it.src.name,it.src.color);if(it.src.inst)t.inst=JSON.parse(JSON.stringify(it.src.inst));t.fx=JSON.parse(JSON.stringify(it.src.fx||[])).map(f=>({...f,id:rid()}));S.tracks.push(t);rowMap.set(it.ri,t);made++}}
    if(!ftF8Fits(t,it.c))continue;cvaPut(t,it.c);n++}
  try{odkFit()}catch(x){}if(made)changed(true);ftF8Done();toast('Pasted '+n+' clip'+(n===1?'':'s')+' into the clip view'+(made?' · added '+made+' track'+(made>1?'s':''):'')+'.');return true}
{const _p=clipPaste;clipPaste=function(e){if(cvaClips()&&!(PR.open&&focusArea==='pr')){const r=cvaPaste(e);if(r!=null)return r}return _p.apply(this,arguments)}}
/* menus */
{const _tm=trackMenu;trackMenu=function(x,y,t,beat){if(cvaOn()&&(cvaClips()||(beat!=null&&beat<0&&odkOn())))CVA.menu={k:'t',t,at:performance.now()};try{return _tm.apply(this,arguments)}finally{CVA.menu=null}}}
{const _l=odkLoopMenu;odkLoopMenu=function(R){if(cvaOn()&&R&&R.t&&R.c)CVA.menu={k:'loop',R,at:performance.now()};try{return _l.apply(this,arguments)}finally{CVA.menu=null}}}
{const _d=odkMenuL;odkMenuL=function(cx,cy){const C=CVA.ctx;CVA.ctx=null;if(cvaOn()&&C&&performance.now()-C.at<400&&C.t)CVA.menu={k:'dock',t:C.t,at:performance.now()};try{return _d.apply(this,arguments)}finally{CVA.menu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const M=CVA.menu;if(M&&Array.isArray(items)&&performance.now()-M.at<300){CVA.menu=null;try{
    if(M.k==='t'){const t=M.t;items=items.map(o=>!o||typeof o!=='object'?o:o.label==='Add MIDI clip here'?Object.assign({},o,{sub:'Into the clip view',act:()=>cvaNewMidi(t)}):o.label==='Import audio…'?Object.assign({},o,{sub:'Into the clip view',act:()=>cvaImport(t)}):o)}
    else if(M.k==='dock'){const t=M.t,add=t.kind==='inst'?[{label:'New MIDI clip',sub:'On '+t.name,act:()=>cvaNewMidi(t)}]:t.kind==='audio'?[{label:'Add a sample…',sub:'On '+t.name,act:()=>cvaImport(t)}]:[];
      if(add.length){const i=items.findIndex(o=>o&&o.head);items=items.slice(0,i+1).concat(add,['-'],items.slice(i+1))}}
    else if(M.k==='loop'){const R=M.R,i=items.findIndex(o=>o&&o.label==='Remove from the dock');const it={label:'Duplicate',sub:'A copy in the next free slot',act:()=>{pushUndo();cvaPut(R.t,R.c);try{odkFit()}catch(e){}ftF8Done()}};
      if(i>=0)items=items.slice(0,i).concat([it],items.slice(i));else items=items.concat([it])}}catch(e){console.warn('Fortuan clip view menu',e)}}return _om.apply(this,arguments)}}
/* pointer and key routes (window capture: they run before the arrangement's own handlers) */
addEventListener('contextmenu',e=>{CVA.ctx=null;if(!cvaOn()||e.target!==arr)return;const p=arrPt(e);if(cvaInDock(p))CVA.ctx={t:cvaRow(p),at:performance.now()}},true);
addEventListener('dblclick',e=>{if(!cvaOn()||e.target!==arr)return;const p=arrPt(e);if(!cvaInDock(p))return;try{if(odkHitE(p))return}catch(x){}
  const eat=()=>{e.preventDefault();e.stopImmediatePropagation()};let R=null;try{R=odkHitL(p)}catch(x){}
  if(R){eat();if(R.c&&R.c.notes&&!R.c.steps)ftF8Edit(R.t.id,R.sc);return}
  const t=cvaRow(p);if(!t)return;eat();if(t.kind==='inst')cvaNewMidi(t);else if(t.kind==='audio')cvaImport(t)},true);
addEventListener('drop',e=>{if(!cvaOn()||e.target!==arr)return;const p=arrPt(e);if(!cvaInDock(p,false))return;const en=typeof FTSB==='object'&&FTSB.drag,files=e.dataTransfer?[...e.dataTransfer.files]:[];if(!en&&!files.length)return;
  e.preventDefault();e.stopImmediatePropagation();try{FDRAG=null}catch(x){}dirty=true;const t=cvaRow(p),tid=t&&t.kind==='audio'?t.id:null,idx=t?S.tracks.indexOf(t)+1:S.tracks.length;
  if(en){FTSB.drag=null;ftsbFile(en).then(f=>{if(f)importFiles([f],tid,CVA.AT,idx)})}else importFiles(files,tid,CVA.AT,idx)},true);
/* Delete / ⌘D on a song clip that Clips only hides: nothing happens to the arrangement */
addEventListener('keydown',e=>{if(!cvaClips()||e.defaultPrevented)return;const k=e.key,mod=e.metaKey||e.ctrlKey;if(!(k==='Delete'||k==='Backspace'||(mod&&String(k).toLowerCase()==='d')))return;
  const tg=e.target;if(tg&&(tg.isContentEditable||/INPUT|SELECT|TEXTAREA/.test(tg.tagName)))return;if(PR.open&&focusArea==='pr')return;
  if(SELR||SELCS.size||(selC&&findClip(selC))){selClear();selC=null;if(!(typeof clvOpen==='function'&&clvOpen()&&CLV.sel)){e.preventDefault();e.stopImmediatePropagation()}}},true);
{const _v=clvSetView;clvSetView=function(v){const r=_v.apply(this,arguments);try{if(cvaClips()){selClear();selC=null}}catch(e){}return r}}
/* the transport Record button while Clips only is shown: a MIDI take into a new slot of the armed instrument track (task CLV stage 3) */
function cvaRec(){if(CLV.rec){clvRecEnd(false);return}const T=S.tracks.filter(t=>t.arm&&!HIDT.has(t)),cur=T.find(t=>t.id===selT&&t.kind==='inst'),t=cur||T.find(t=>t.kind==='inst');
  if(!t){toast(T.length?'In the clip view, Record takes MIDI into an armed instrument track. Audio takes go into the arrangement: turn the Arrangement on for those.':'Arm an instrument track first: click the round ● button on a track.');return}
  clvRecGo(t,cvaSc(t))}
addEventListener('click',e=>{if(!cvaClips()||!e.target||!e.target.closest||!e.target.closest('#bRec'))return;if(REC.on)return;e.preventDefault();e.stopImmediatePropagation();cvaRec()},true);
window.CVA_HOOKS={on:cvaOn,clips:cvaClips,inDock:cvaInDock,put:cvaPut,newMidi:cvaNewMidi,importTo:cvaImport,sweep:cvaSweep,scope:cvaScope,paste:cvaPaste,rec:cvaRec,AT:CVA.AT,st:CVA};
/* ===== end of task CVA ===== */
