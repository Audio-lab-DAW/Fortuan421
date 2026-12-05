/* ===================== USER SCRIPTS, RUN ONCE (v0.732, task XT-DL13) =====================
   Workshop tab "Scripts" (docs/extensions-plan.md 9.6 e and 9.7 DL13; the sandbox is DL12's xtSandboxRun, docs/script-sandbox.md).
   A script gets a frozen copy of the project (al.project: tempo, length, tracks with devices and clips) and can only RECORD changes
   (setTempo, track.setName/setColor/setMuted/setSoloed/setVolume/setPan, device.set(param, value), clip.set({name,start,length}),
   clip.addNote/setNote/removeNote). When it ends, every change is checked here (ids that exist, the same ranges as the interface) and the good
   ones are applied as ONE undo step; the refused ones are listed with the reason. "Check only" lists what would change and applies nothing.
   Header (optional): // ==AudioLabScript==  // @name  // @id  // @version  // @api 0.1  // @runs once  // @asks none  // ==/AudioLabScript==
   Only "@runs once" and "@asks none" run in this step (scripts that stay and ask for the network are DL14); the sandbox's limits stay as
   they are (no network, no files, no page access). A run over 2 s asks "wait or stop" (K9b): at most 3 waits, then it is stopped.
   Stored: UI.xtScr = [{id,n,code}] (at most 20 scripts). Nothing runs at start, while idle or without a press of Run. */
const XTSR={MAX:20,LEN:60000,sel:null,msg:'',dirty:false,css:false,busy:null,last:null,WAIT:3,APPLY:300,
  EX:[['Colour tracks by name','// ==AudioLabScript==\n// @name        Colour tracks by name\n// @id          user.colour-by-name\n// @version     1.0.0\n// @api         0.1\n// @runs        once\n// @asks        none\n// ==/AudioLabScript==\nconst colours = { kick: \'#e5534b\', bass: \'#4c8dff\', lead: \'#e3b341\' };\nfor (const track of al.project.tracks) {\n  const hit = Object.keys(colours).find(k => track.name.toLowerCase().includes(k));\n  if (hit) track.setColor(colours[hit]);\n}\n'],
      ['Lower every track by 3 dB','// @name Lower every track by 3 dB\nfor (const track of al.project.tracks) {\n  track.setVolume(Math.max(-60, track.volume - 3));\n}\nconsole.log(al.project.tracks.length + \' tracks lowered\');\n'],
      ['List the tracks (changes nothing)','// @name List the tracks\nfor (const t of al.project.tracks) {\n  console.log(t.name + \' | \' + t.type + \' | \' + t.volume.toFixed(1) + \' dB | \' + t.clips.length + \' clips | \' + t.devices.length + \' devices\');\n}\nconsole.log(\'Tempo \' + al.project.tempo + \', \' + al.project.length + \' beats\');\n'],
      ['Halve every note length in clip 1','// @name Shorter notes\nconst t = al.project.tracks.find(t => t.clips.some(c => c.notes.length));\nif (t) {\n  const c = t.clips.find(c => c.notes.length);\n  for (const n of c.notes) c.setNote(n.index, { length: Math.max(0.05, n.length / 2) });\n  console.log(c.notes.length + \' notes in \' + t.name);\n}\n']]};
function xtSrList(){return Array.isArray(UI.xtScr)?UI.xtScr:[]}
/* the header: {name,id,version,api,runs,asks,errs} (a script with no header is fine) */
function xtSrHead(code){const R={name:'',id:'',version:'',api:'0.1',runs:'once',asks:'none',errs:[],has:false};code=String(code||'');
  const m=/^\s*\/\/\s*==AudioLabScript==[^\n]*\n([\s\S]*?)\n\s*\/\/\s*==\/AudioLabScript==/.exec(code);
  const body=m?m[1]:code.split('\n').slice(0,12).filter(l=>/^\s*\/\/\s*@\w+/.test(l)).join('\n');R.has=!!m;
  for(const l of body.split('\n')){const k=/^\s*\/\/\s*@(\w+)\s*(.*)$/.exec(l);if(!k)continue;const v=k[2].replace(/\s{2,}\/\/.*$/,'').trim();
    if(['name','id','version','api','runs','asks'].includes(k[1]))R[k[1]]=v.slice(0,80)}
  if(R.api&&R.api!=='0.1')R.errs.push('This script needs API '+R.api+'; this app speaks 0.1.');
  if(R.runs&&R.runs!=='once')R.errs.push('“@runs '+R.runs+'” (scripts that stay: buttons, panels, events) comes with a later step. Only “@runs once” runs now.');
  if(R.asks&&R.asks.toLowerCase()!=='none')R.errs.push('“@asks '+R.asks+'”: scripts that ask for the network come with a later step. Only “@asks none” runs now (scripts never get network by themselves).');
  return R}
function xtSrData(){const r=x=>Math.round(x*1000)/1000,dbOf=v=>v>0?Math.max(-60,r(20*Math.log10(v))):-60;let end=0;
  const tr=S.tracks.map(t=>{for(const c of t.clips||[])end=Math.max(end,(c.start||0)+(c.len||0));
    return{id:t.id,name:String(t.name||''),type:t.kind==='audio'?'audio':'instrument',instrument:(t.inst&&t.inst.preset)||'',color:String(t.color||''),muted:!!t.mute,soloed:!!t.solo,volume:dbOf(t.vol),pan:r(t.pan||0),
      devices:(t.fx||[]).map(f=>{const D=FXDEF[f.type],ps=[];if(D)for(const[k,d] of Object.entries(D.p))if(Array.isArray(d)&&typeof d[0]==='number'&&typeof f.p[k]==='number')ps.push({id:k,value:f.p[k],min:d[0],max:d[1],default:d[2],unit:d[3]||''});
        return{id:f.id,type:f.type,name:D?D.name:f.type,on:f.on!==false,params:ps}}),
      clips:(t.clips||[]).map(c=>({id:c.id,start:r(c.start||0),length:r(c.len||0),name:String(c.name||''),
        notes:Array.isArray(c.notes)?c.notes.slice(0,20000).map((n,i)=>({index:i,start:r(n.s),length:r(n.l),pitch:n.p,velocity:r(n.v==null?.8:n.v)})):[]}))}});
  return{project:{tempo:S.bpm,length:r(end),tracks:tr}}}
/* the script's side (runs inside the sandbox's worker; shipped as text, so it may use nothing outside itself) */
function xtSrWk(al){var R=al.input,C=al.change,P=R.project;
  function ch(o){C(o)}
  var tr=P.tracks.map(function(t){var o={id:t.id,name:t.name,type:t.type,instrument:t.instrument,color:t.color,muted:t.muted,soloed:t.soloed,volume:t.volume,pan:t.pan};
    o.devices=Object.freeze(t.devices.map(function(d){return Object.freeze({id:d.id,type:d.type,name:d.name,on:d.on,params:d.params,set:function(k,v){ch({op:'dev',t:t.id,d:d.id,k:k,v:v})}})}));
    o.clips=Object.freeze(t.clips.map(function(c){return Object.freeze({id:c.id,start:c.start,length:c.length,name:c.name,notes:c.notes,
      set:function(v){ch({op:'clip',t:t.id,c:c.id,v:v})},addNote:function(v){ch({op:'noteAdd',t:t.id,c:c.id,v:v})},
      setNote:function(i,v){ch({op:'noteSet',t:t.id,c:c.id,i:i,v:v})},removeNote:function(i){ch({op:'noteDel',t:t.id,c:c.id,i:i})}})}));
    [['setName','name'],['setColor','color'],['setMuted','muted'],['setSoloed','soloed'],['setVolume','volume'],['setPan','pan']].forEach(function(m){o[m[0]]=function(v){ch({op:'trk',t:t.id,k:m[1],v:v})}});
    return Object.freeze(o)});
  return Object.freeze({api:'0.1',project:Object.freeze({tempo:P.tempo,length:P.length,tracks:Object.freeze(tr),setTempo:function(v){ch({op:'tempo',v:v})}})})}
/* check the recorded changes against the live project: [{desc, why (null when fine), run}] */
function xtSrPlan(chg){const out=[],snap=new Map(),gone=new Set(),num=v=>typeof v==='number'&&isFinite(v);
  const nm=t=>'“'+String(t.name).slice(0,24)+'”',B=(desc,why,run)=>out.push({desc,why:why||null,run});
  const noteOf=(c,i)=>{if(!snap.has(c))snap.set(c,c.notes.slice());const a=snap.get(c);return Number.isInteger(i)&&i>=0&&i<a.length?a[i]:null};
  for(const c of chg){if(!c||typeof c!=='object'){B('A change that is not readable','It is not a change this app knows.');continue}
    if(c.op==='tempo'){const v=c.v;B('Tempo to '+(num(v)?Math.round(v):String(v).slice(0,12)),!num(v)?'Not a number.':(v<40||v>260)?'Tempo must be 40 to 260.':null,()=>{S.bpm=Math.round(v);const b=document.getElementById('bpm');if(b)b.value=S.bpm});continue}
    const t=typeof c.t==='string'?trkById(c.t):null;
    if(!t){B('A change to a track that does not exist','No track with that id.');continue}
    if(c.op==='trk'){const v=c.v,k=c.k;let why=null,d='';
      if(k==='name'){d=nm(t)+' renamed';why=typeof v!=='string'||!v.trim()?'The name must be some text.':v.length>40?'The name is longer than 40 characters.':null;B(d+(typeof v==='string'?' to “'+v.slice(0,24)+'”':''),why,()=>{t.name=v.trim()})}
      else if(k==='color'){why=typeof v!=='string'||!/^#[0-9a-f]{6}$/i.test(v)?'The colour must look like #e5534b.':null;B(nm(t)+' colour '+String(v).slice(0,9),why,()=>{t.color=v.toLowerCase()})}
      else if(k==='muted'||k==='soloed'){why=typeof v!=='boolean'?'It must be true or false.':null;B(nm(t)+(k==='muted'?(v?' muted':' unmuted'):(v?' soloed':' unsoloed')),why,()=>{if(k==='muted')t.mute=v;else t.solo=v})}
      else if(k==='volume'){why=!num(v)?'The volume must be a number in dB.':(v<-60||v>6)?'The volume must be between -60 and +6 dB.':null;B(nm(t)+' volume '+(num(v)?Math.round(v*10)/10+' dB':String(v).slice(0,10)),why,()=>{t.vol=Math.pow(10,v/20)})}
      else if(k==='pan'){why=!num(v)?'The pan must be a number.':(v<-1||v>1)?'The pan must be between -1 and 1.':null;B(nm(t)+' pan '+(num(v)?Math.round(v*100)/100:String(v).slice(0,10)),why,()=>{t.pan=v})}
      else B('An unknown track setting','There is no track setting “'+String(k).slice(0,20)+'”.');continue}
    if(c.op==='dev'){const f=(t.fx||[]).find(x=>x.id===c.d),D=f&&FXDEF[f.type],pd=D&&typeof c.k==='string'&&D.p[c.k],v=c.v;
      if(!f){B('A change to a device that does not exist','No device with that id on '+nm(t)+'.');continue}
      if(!Array.isArray(pd)||typeof pd[0]!=='number'||typeof f.p[c.k]!=='number'){B(D.name+' on '+nm(t)+': '+String(c.k).slice(0,20),'This device has no number parameter “'+String(c.k).slice(0,20)+'”.');continue}
      B(D.name+' on '+nm(t)+': '+c.k+' to '+(num(v)?Math.round(v*1000)/1000:String(v).slice(0,10))+(pd[3]?' '+pd[3]:''),!num(v)?'It must be a number.':(v<pd[0]||v>pd[1])?'The range is '+pd[0]+' to '+pd[1]+(pd[3]?' '+pd[3]:'')+'.':null,()=>{f.p[c.k]=v});continue}
    const cl=(t.clips||[]).find(x=>x.id===c.c);
    if(!cl){B('A change to a clip that does not exist','No clip with that id on '+nm(t)+'.');continue}
    const cn='clip “'+String(cl.name||'').slice(0,20)+'” on '+nm(t),v=c.v&&typeof c.v==='object'?c.v:{};
    if(c.op==='clip'){let why=null;for(const k of Object.keys(v)){if(!['name','start','length'].includes(k)){why='A clip has no setting “'+k.slice(0,20)+'”.';break}}
      if(!why&&v.name!==undefined&&(typeof v.name!=='string'||v.name.length>40))why='The name must be text of at most 40 characters.';
      if(!why&&v.start!==undefined&&(!num(v.start)||v.start<0||v.start>100000))why='The start must be 0 to 100000 beats.';
      if(!why&&v.length!==undefined&&(!num(v.length)||v.length<.01||v.length>100000))why='The length must be 0.01 to 100000 beats.';
      B(cn+': '+Object.keys(v).join(', ')+' changed',why,()=>{if(v.name!==undefined)cl.name=v.name;if(v.start!==undefined)cl.start=v.start;if(v.length!==undefined)cl.len=v.length});continue}
    if(!Array.isArray(cl.notes)){B('A note change in '+cn,'This clip has no notes (it is audio).');continue}
    const nv=o=>{for(const k of Object.keys(o))if(!['start','length','pitch','velocity'].includes(k))return'A note has no setting “'+k.slice(0,20)+'”.';
      if(o.start!==undefined&&(!num(o.start)||o.start<0||o.start>100000))return'The note start must be 0 to 100000 beats.';
      if(o.length!==undefined&&(!num(o.length)||o.length<.01||o.length>100000))return'The note length must be 0.01 to 100000 beats.';
      if(o.pitch!==undefined&&(!num(o.pitch)||o.pitch<0||o.pitch>127))return'The pitch must be 0 to 127.';
      if(o.velocity!==undefined&&(!num(o.velocity)||o.velocity<0||o.velocity>1))return'The velocity must be 0 to 1.';return null};
    if(c.op==='noteAdd'){let why=nv(v);if(!why&&(v.start===undefined||v.length===undefined||v.pitch===undefined))why='A new note needs start, length and pitch.';if(!why&&cl.notes.length>=20000)why='A clip holds at most 20000 notes.';
      B('Note added to '+cn,why,()=>{cl.notes.push({p:Math.round(v.pitch),s:v.start,l:v.length,v:v.velocity===undefined?.8:v.velocity})});continue}
    if(c.op==='noteSet'||c.op==='noteDel'){const n=noteOf(cl,c.i);if(!n){B('A note change in '+cn,'No note number '+String(c.i).slice(0,8)+'.');continue}
      if(gone.has(n)){B('A note change in '+cn,'That note was already removed.');continue}
      if(c.op==='noteDel'){gone.add(n);B('Note removed from '+cn,null,()=>{cl.notes=cl.notes.filter(x=>x!==n)});continue}
      B('Note changed in '+cn,nv(v),()=>{if(v.start!==undefined)n.s=v.start;if(v.length!==undefined)n.l=v.length;if(v.pitch!==undefined)n.p=Math.round(v.pitch);if(v.velocity!==undefined)n.v=v.velocity});continue}
    B('An unknown change','This app has no change called “'+String(c.op).slice(0,20)+'”.')}
  return out}
/* apply the good changes as one undo step. Returns {applied, refused:[{desc,why}], n} */
function xtSrApply(plan,name){const good=plan.filter(p=>!p.why),bad=plan.filter(p=>p.why).map(p=>({desc:p.desc,why:p.why}));if(!good.length)return{applied:0,refused:bad,n:plan.length};
  pushUndo();let n=0;for(const p of good){try{p.run();n++}catch(e){bad.push({desc:p.desc,why:'It could not be applied ('+String(e&&e.message||e).slice(0,60)+').'})}}
  if(!n){UNDO.pop();return{applied:0,refused:bad,n:plan.length}}
  try{if(typeof KCACHE!=='undefined')KCACHE.clear()}catch(_){}changed(true);toast('Script “'+String(name||'script').slice(0,30)+'”: '+n+' change'+(n===1?'':'s')+'. Undo puts them back in one step.');return{applied:n,refused:bad,n:plan.length}}
/* run a script: {ok, error, line, logs, plan, applied, refused, head, stopped, ms}. dry = check only. */
async function xtSrRun(code,opts){opts=opts||{};const head=xtSrHead(code),R={ok:false,error:null,line:0,logs:[],plan:[],applied:0,refused:[],head,stopped:null,ms:0,dry:!!opts.dry};
  if(head.errs.length){R.error=head.errs[0];return R}
  let waits=0,capped=false;const pre='const __a=('+xtSrWk.toString()+')(al);\nreturn await (async function(al){\n',post='\n})(__a);';
  const r=await xtSandboxRun(pre+String(code)+post,{input:xtSrData(),limit:opts.limit||2000,onLog:opts.onLog,
    onSlow:opts.noAsk?undefined:async ms=>{if(++waits>XTSR.WAIT){capped=true;return false}const a=await askChoice('This script is taking a while','It has run for '+(ms/1000).toFixed(1)+' seconds. Wait a little longer, or stop it? (Stopping changes nothing.)',[{label:'Stop it',v:0},{label:'Wait',v:1,cls:'pri'}]);return a===1}});
  R.ms=r.ms;R.logs=r.logs;R.stopped=r.stopped;R.line=Math.max(0,r.line-2);R.error=r.error;if(capped&&r.stopped==='user')R.error='stopped: it ran for '+(r.ms/1000).toFixed(1)+' seconds, and a script may wait at most '+XTSR.WAIT+' times';
  if(!r.ok){R.refused=[];return R}
  R.ok=true;R.plan=xtSrPlan(r.changes.slice(0,XTSR.APPLY*40));
  if(opts.dry){R.refused=R.plan.filter(p=>p.why).map(p=>({desc:p.desc,why:p.why}));R.applied=R.plan.filter(p=>!p.why).length;return R}
  const a=xtSrApply(R.plan,head.name||opts.name);R.applied=a.applied;R.refused=a.refused;return R}
function xtSrNew(name,code){const L=xtSrList().slice();if(L.length>=XTSR.MAX){XTSR.msg='At most '+XTSR.MAX+' scripts. Delete one first.';return null}
  const id='r'+Date.now().toString(36)+Math.floor(Math.random()*36).toString(36);L.push({id,n:String(name||'Script').trim().slice(0,40)||'Script',code:String(code||'').slice(0,XTSR.LEN)});UI.xtScr=L;saveUI();return id}
function xtSrPut(id,patch){UI.xtScr=xtSrList().map(s=>s.id===id?Object.assign({},s,patch):s);saveUI()}
function xtSrDel(id){UI.xtScr=xtSrList().filter(s=>s.id!==id);if(!UI.xtScr.length)delete UI.xtScr;saveUI()}
function xtSrMount(){const w=XT_WS.el;if(!w||w.querySelector('.xtsr'))return;xtChgMount();
  if(!XTSR.css){XTSR.css=true;const st=document.createElement('style');st.textContent=XTSR_CSS;document.head.appendChild(st)}
  const tabs=w.querySelector('.xttabs'),b=document.createElement('button');b.setAttribute('role','tab');b.setAttribute('aria-selected','false');b.dataset.xt='sr';b.textContent='Scripts';
  b.title='Small programs of your own that change the project once, in one undo step';b.addEventListener('click',()=>xtChgTab('sr'));tabs.appendChild(b);
  const p=document.createElement('div');p.className='xtsr';p.setAttribute('role','tabpanel');p.setAttribute('aria-label','Scripts');w.querySelector('.xtwb').appendChild(p);
  p.innerHTML=`<div class="xtcbar"><span>Advanced: a script reads a copy of the project and lists changes. Fortuan 4:2:1 checks every change, applies the good ones as one undo step and tells you about the rest. A script has no network, no files and no access to the page.</span>
    <button data-xr="new" class="pri" title="Start an empty script">New script</button><select class="xtsrex" aria-label="Add an example script" title="Add one of the examples"><option value="">Add an example…</option>${XTSR.EX.map((x,i)=>`<option value="${i}">${esc(x[0])}</option>`).join('')}</select></div>
    <div class="xtkmain"><div class="xtkl xtsrl" role="list" aria-label="Scripts"></div><div class="xtkr"><div class="xtfh xtsrh">Choose or add a script</div><textarea class="xtkta xtsrta" spellcheck="false" aria-label="The script" placeholder="// JavaScript. al.project.tracks … (see the examples)"></textarea>
    <div class="xtsrrep" role="status" aria-live="polite"></div><div class="xtkmsg" role="status"></div><div class="xtkb"><button data-xr="run" class="pri" title="Run it and apply the good changes as one undo step">Run</button><button data-xr="dry" title="Run it and list what would change, without changing anything">Check only</button><button data-xr="stop" title="Stop a running script">Stop</button><button data-xr="save" title="Keep the text">Save</button><button data-xr="ren" title="Rename it">Rename…</button><button data-xr="del" title="Delete this script">Delete</button></div></div></div>`;
  p.addEventListener('click',e=>{const k=e.target.closest('[data-xr]');if(k)xtSrAct(k.dataset.xr,k.dataset.id)});
  p.querySelector('.xtsrex').addEventListener('change',e=>{const i=e.target.value;e.target.value='';if(i==='')return;const x=XTSR.EX[+i],id=xtSrNew(x[0],x[1]);if(id){XTSR.sel=id;XTSR.msg='Example added.'}xtSrDraw(true)});
  p.querySelector('.xtsrta').addEventListener('input',()=>{XTSR.dirty=true})}
function xtSrText(){const p=XT_WS.el&&XT_WS.el.querySelector('.xtsr'),t=p&&p.querySelector('.xtsrta');return t?t.value:''}
async function xtSrAct(a,id){const L=xtSrList(),cur=L.find(s=>s.id===(id||XTSR.sel));
  if(a==='new'){const t=await askText('Name of the new script','');if(t===null||t===undefined)return;const n=xtSrNew(t||'Script','// @name '+(t||'Script')+'\nconsole.log(\'Tracks: \' + al.project.tracks.length);\n');if(n)XTSR.sel=n;return xtSrDraw(true)}
  if(a==='sel'){XTSR.sel=id;XTSR.msg='';XTSR.last=null;return xtSrDraw(true)}
  if(a==='stop'){xtSandboxStop();return}
  if(!cur)return;
  if(a==='save'){xtSrPut(cur.id,{code:xtSrText().slice(0,XTSR.LEN)});XTSR.dirty=false;XTSR.msg='Saved.';return xtSrDraw(false)}
  if(a==='ren'){const t=await askText('New name',cur.n);if(t&&t.trim())xtSrPut(cur.id,{n:t.trim().slice(0,40)});return xtSrDraw(false)}
  if(a==='del'){const r=await askChoice('Delete the script “'+cur.n+'”?','Its text is gone for good.',[{label:'Cancel',v:null},{label:'Delete',v:1,cls:'dng pri'}]);if(r===1){xtSrDel(cur.id);if(XTSR.sel===cur.id)XTSR.sel=null;XTSR.last=null;XTSR.msg='Script deleted.'}return xtSrDraw(true)}
  if(a==='run'||a==='dry'){if(XTSR.busy){XTSR.msg='A script is already running.';return xtSrDraw(false)}
    const code=xtSrText().slice(0,XTSR.LEN);xtSrPut(cur.id,{code});XTSR.dirty=false;XTSR.busy=cur.id;XTSR.last=null;XTSR.msg=a==='dry'?'Checking…':'Running…';xtSrDraw(false);
    let r;try{r=await xtSrRun(code,{dry:a==='dry',name:cur.n})}catch(e){r={ok:false,error:String(e&&e.message||e),logs:[],plan:[],refused:[],applied:0,head:{}}}
    XTSR.busy=null;XTSR.last=r;XTSR.msg=r.ok?(a==='dry'?'Checked: nothing was changed.':(r.applied?'Done.':'Done. Nothing was changed.')):'The script did not finish.';return xtSrDraw(false)}}
function xtSrRep(r){if(!r)return'';const logs=(r.logs||[]).map(l=>'<div class="xtsrl '+l.k+'">'+esc(l.v)+'</div>').join('');let h='';
  if(r.head&&r.head.name)h+=`<div class="xtsrmeta">${esc(r.head.name)}${r.head.version?' '+esc(r.head.version):''}</div>`;
  if(!r.ok)h+=`<div class="xtsrerr"><b>${esc(r.error||'The script did not finish.')}</b>${r.line?' (line '+r.line+')':''}${r.stopped?'':''}</div>`;
  else{const total=(r.plan||[]).length;h+=`<div><b>${r.dry?'Would apply ':'Applied '}${r.applied} of ${total} change${total===1?'':'s'}</b> in ${r.ms} ms${r.dry?'':(r.applied?'. One undo step puts them back.':'.')}</div>`;
    if(r.dry){const g=(r.plan||[]).filter(p=>!p.why).slice(0,12);if(g.length)h+='<ul class="xtsrok">'+g.map(p=>'<li>'+esc(p.desc)+'</li>').join('')+(r.applied>12?'<li>… and '+(r.applied-12)+' more</li>':'')+'</ul>'}
    if(r.refused&&r.refused.length)h+='<div class="xtsrno"><b>Left out ('+r.refused.length+')</b></div><ul class="xtsrno">'+r.refused.slice(0,25).map(x=>'<li>'+esc(x.desc)+': '+esc(x.why)+'</li>').join('')+(r.refused.length>25?'<li>… and '+(r.refused.length-25)+' more</li>':'')+'</ul>'}
  if(logs)h+='<div class="xtsrcon" aria-label="Console">'+logs+'</div>';return h}
function xtSrDraw(full){const w=XT_WS.el;if(!w||w.hidden)return;const p=w.querySelector('.xtsr');if(!p)return;const L=xtSrList();if(!L.find(s=>s.id===XTSR.sel))XTSR.sel=L.length?L[0].id:null;
  p.querySelector('.xtsrl').innerHTML=L.length?L.map(s=>{const h=xtSrHead(s.code);return`<div class="xtkcard xtsc${s.id===XTSR.sel?' open':''}" role="listitem"><div class="xtkh"><b>${esc(h.name||s.n)}</b><code>${esc(h.version||'')}</code></div>`+
    (h.errs.length?`<div class="xtks bad">${esc(h.errs[0])}</div>`:'')+`<div class="xtkb"><button data-xr="sel" data-id="${esc(s.id)}" title="Show its text">${s.id===XTSR.sel?'Showing':'Open'}</button></div></div>`}).join(''):'<div class="xtkno">No scripts yet. Press New script, or add an example from the list.</div>';
  const cur=L.find(s=>s.id===XTSR.sel),ta=p.querySelector('.xtsrta');p.querySelector('.xtsrh').textContent=cur?'Script: '+cur.n:'Choose or add a script';ta.disabled=!cur;
  if(full||!XTSR.dirty)ta.value=cur?cur.code:'';p.querySelector('.xtsrrep').innerHTML=xtSrRep(XTSR.last);
  for(const b of p.querySelectorAll('[data-xr="run"],[data-xr="dry"]'))b.disabled=!cur||!!XTSR.busy;const sb=p.querySelector('[data-xr="stop"]');if(sb)sb.disabled=!XTSR.busy;
  const m=p.querySelector('.xtkmsg');m.textContent=XTSR.msg;m.className='xtkmsg '+(/^Saved|^Done|^Checked|^Example|^Script deleted/.test(XTSR.msg)?'ok':/did not/.test(XTSR.msg)?'no':'')}
const XTSR_CSS='#xtWs .xtsr{display:none}#xtWs .xtwb.xtscron>.xtfirst,#xtWs .xtwb.xtscron>.xtbar,#xtWs .xtwb.xtscron>.xtmain,#xtWs .xtwb.xtscron>.xtchg,#xtWs .xtwb.xtscron>.xtctl,#xtWs .xtwb.xtscron>.xtmc,#xtWs .xtwb.xtscron>.xtmk,#xtWs .xtwb.xtscron>.xtsn{display:none!important}\n'+
'#xtWs .xtwb.xtscron>.xtsr{display:flex;flex:1;min-height:0;flex-direction:column}#xtWs .xtsrex{height:26px;font-size:var(--fs1)}#xtWs .xtsrrep{font-size:var(--fs1);max-height:200px;overflow:auto}#xtWs .xtsrrep ul{margin:2px 0 0;padding-left:16px}\n'+
'#xtWs .xtsrcon{margin-top:4px;padding:4px 6px;border-radius:6px;background:var(--tm-field,rgba(127,127,127,.12));font-family:ui-monospace,Menlo,Consolas,monospace;font-size:11px;max-height:110px;overflow:auto}#xtWs .xtsrl.warn{color:var(--warn,#e3b341)}#xtWs .xtsrl.error,#xtWs .xtsrerr{color:var(--bad,#ff6b6b)}#xtWs .xtsrno{color:var(--mut)}#xtWs .xtsrmeta{color:var(--mut)}#xtWs .xtsc.open{border-color:var(--tm-accent,#5b9dff)}';
{const _t=xtChgTab;xtChgTab=function(t){const w=XT_WS.el;if(t!=='sr'){const wb=w&&w.querySelector('.xtwb');if(wb)wb.classList.remove('xtscron');return _t.apply(this,arguments)}
  if(!w)return;xtSrMount();XT_SFM.tab='sr';const wb=w.querySelector('.xtwb');wb.classList.remove('xtchgon','xtctlon','xtmcon','xtmkon','xtsnon');wb.classList.add('xtscron');if(typeof XT_PK==='object'&&XT_PK.on)xtPkStop();
  for(const b of w.querySelectorAll('.xttabs [data-xt]')){const on=b.dataset.xt==='sr';b.classList.toggle('on',on);b.setAttribute('aria-selected',on)}xtSrDraw(true)}}
function xtSrOpen(){const w=xtWsOpen();xtChgTab('sr');return w}
XT_CMD_EXTRA.push({id:'view.scriptsTab',g:'view',l:'Workshop: my scripts (run once)',run:()=>xtSrOpen()});
XT_HOOKS.scriptRun={run:xtSrRun,head:xtSrHead,data:xtSrData,plan:xtSrPlan,apply:xtSrApply,list:xtSrList,open:xtSrOpen,add:xtSrNew};
