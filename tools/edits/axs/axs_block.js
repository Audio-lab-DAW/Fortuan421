/* ===== task AXS (Ilja, 14 Dec 2026: assistant settings: several AIs at once, your own AI, answers, cards, targets, advanced) =====
   Ilja: "in the settings, you should also be able to connect multiple APIs, so you can use your own AI if you want" and "have some
   advanced settings ... settings of how to answer, how the cards look ... simple mode or the advanced mode, it's standard going to be
   in an advanced mode".
   - Where keys live (unchanged): in the desktop app every provider has its own Keychain entry and its own model, kept by the shell's
     main process (desktop/as-assistant.js, account '<id>-api-key', pmodels); requests to Claude, Gemini, Groq, OpenRouter, Ollama, ChatGPT
     and the OpenAI-compatible "custom" address are made there. The page never sees a shell key. Without the shell (browser) the new
     "Your own AI" row talks to an OpenAI-compatible address from the page with fetch; its optional key stays in memory only (AXS.webKey,
     shown as the last 4 characters, sent only to that address, never saved).
   - The ⚙ sheet (asSetRender replaced, asClick kept): AI connections (solid rows, connected state, Use, details with key, model, Test,
     fallback order), Answers, Cards, Targets, Advanced, Reset. Quick switcher next to the gear (active AI and its model).
   - Fallback (UI.axsFb): a failed answer (quota, rate, busy, network, auth, no key, no address, credit) that made no edit is retried on the
     next connected AI in the row order; the answer says so; the chosen AI is put back afterwards.
   - Keys on UI (saveUI): axsMode, axsLen, axsDense, axsScope, axsConfirm, axsTemp, axsNames, axsNote, axsLufs, axsTp, axsPeak, axsBars,
     axsFb, axsOrder, axsAct ('' auto | 'web' | 'rules'), axsWeb {base, model}, axsSeen. AISYS is wrapped; targets reach APX's rules by
     wrapping apxGainStage, apxMaster and amxAnalyze (their own option fields). Nothing periodic: no timer, loop, observer or canvas. */
const AXS={msg:{},models:{},open:null,menu:false,webKey:'',ctl:null,chunk:[],inModel:false,note:''};
const AXS_SHORT={claude:'Claude',gemini:'Gemini',groq:'Groq',openrouter:'OpenRouter',ollama:'Ollama',openai:'ChatGPT',custom:'Own AI',web:'Own AI',claudeai:'claude.ai',rules:'Rules'};
const AXS_DEF={axsMode:'advanced',axsLen:'normal',axsDense:true,axsScope:'song',axsConfirm:'off',axsTemp:null,axsNames:true,axsNote:'',axsLufs:null,axsTp:null,axsPeak:-6,axsBars:16,axsFb:false};
const AXS_FB=['quota','rate','busy','network','auth','nokey','nobase','credit','api'];
function axsG(k){const v=typeof UI==='object'&&UI?UI[k]:undefined;return v===undefined?AXS_DEF[k]:v}
function axsSave(){try{saveUI()}catch(e){}}
function axsSet(k,v){if(typeof UI!=='object'||!UI)return;UI[k]=v;axsSave();axsClass()}
function axsClass(){const w=document.getElementById('aip');if(!w)return;w.classList.toggle('axs-simple',axsG('axsMode')==='simple');w.classList.toggle('axs-roomy',axsG('axsDense')===false)}
function axsEsc(x){return typeof esc==='function'?esc(String(x==null?'':x)):String(x==null?'':x).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function axsK4(k){k=String(k||'');return k?'•••• '+k.slice(-4):''}
function axsRedact(s){s=String(s==null?'':s);if(AXS.webKey)s=s.split(AXS.webKey).join('[key]');return s.replace(/\b(?:sk-[A-Za-z0-9_\-]{8,}|gsk_[A-Za-z0-9]{8,}|AIza[A-Za-z0-9_\-]{8,})/g,'[key]').slice(0,300)}
function axsWeb(){const w=(typeof UI==='object'&&UI&&UI.axsWeb)||{};return{base:String(w.base||''),model:String(w.model||'')}}
function axsWebOk(){const w=axsWeb();return!!(w.base&&w.model)}
function axsShell(){return!!(AS.api&&AS.st&&AS.st.supported)}
function axsWebOn(){return!axsShell()&&UI.axsAct==='web'&&axsWebOk()}
function axsBase(b){b=String(b||'').trim();if(!b)return'';try{const u=new URL(b);if(!/^https?:$/.test(u.protocol))return null;return u.href.replace(/\/+$/,'')}catch(e){return null}}
/* ---------- the system prompt: mode, length, scope, confirmation, targets, privacy, notes ---------- */
function axsSys(){const L=[],sel=(S.tracks||[]).find(t=>t.id===selT),f=x=>(x>0?'+':'')+x;
  if(axsG('axsMode')==='simple')L.push('Answer style SIMPLE (this overrides any earlier note about technical language): short plain sentences, no jargon and no tables; give a number only when it matters and say in a few words what it means.');
  else L.push('Answer style ADVANCED: precise technical language with numbers and units (dB, dBFS, LUFS, dBTP, Hz, ms, ratios, bars); short lists or tables are fine for values before and after.');
  const ln=axsG('axsLen');L.push(ln==='brief'?'Length BRIEF: at most two short sentences after an edit; no preamble.':ln==='detailed'?'Length DETAILED: list each step with its values before and after and why it helps.':'Length NORMAL: two to four sentences.');
  L.push(axsG('axsScope')==='sel'?'Scope: unless the user names other tracks or the whole song, act only on the selected track'+(sel?' (now '+sel.name+')':'')+'.':'Scope: the whole song unless the user names tracks.');
  const cf=axsG('axsConfirm');if(cf==='big')L.push('Confirm big edits: before an edit that touches more than one track, the master chain or the arrangement, describe the plan as a short list with values and wait until the user says go; a small edit on one track runs at once.');
  else if(cf==='always')L.push('Confirm every edit: before any edit, describe the plan as a short list with values and wait until the user says go (this overrides "do not ask permission").');
  const lu=axsG('axsLufs'),tp=axsG('axsTp'),pk=axsG('axsPeak'),bs=axsG('axsBars');
  L.push('User targets: master loudness '+(lu==null?'by genre':f(lu)+' LUFS integrated')+', true-peak ceiling '+(tp==null?'by genre':tp+' dBTP')+', gain staging mix peak '+pk+' dBFS pre-master, analysis window '+bs+' bars. Pass them to master_song (target_lufs, true_peak), fix_gain_staging (target_peak_db) and analyze_mix (bars) unless the user asks for other values.');
  if(axsG('axsNames')===false)L.push('Privacy: track names are hidden; tracks are called Track 1, Track 2 and so on. Use the ids.');
  const n=String(axsG('axsNote')||'').trim();if(n)L.push('The user’s standing notes for you: '+n.slice(0,600));
  return L.join(' ')}
function axsNameMap(){const T=(S.tracks||[]).map((t,i)=>[String(t.name||''),'Track '+(i+1)]).filter(x=>x[0].length>=2&&!/^Track \d+$/.test(x[0]));return T.sort((a,b)=>b[0].length-a[0].length)}
function axsAnon(s){s=String(s);for(const[n,a]of axsNameMap()){const r=new RegExp('(^|[^A-Za-z0-9])'+n.replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+'(?![A-Za-z0-9])','g');s=s.replace(r,'$1'+a)}return s}
function axsAnonOut(r){if(!AXS.inModel||axsG('axsNames')!==false||r==null)return r;if(typeof r.then==='function')return r.then(axsAnonOut);if(typeof r==='string')return axsAnon(r);if(typeof r==='object'){try{return JSON.parse(axsAnon(JSON.stringify(r)))}catch(e){return r}}return r}
function axsWrapTools(){if(typeof AIT!=='object')return;for(const k of Object.keys(AIT)){const f=AIT[k];if(typeof f!=='function'||f.axsW)continue;const g=function(){return axsAnonOut(f.apply(this,arguments))};g.axsW=1;AIT[k]=g}}
{const _s=AISYS;AISYS=function(){let t=_s.apply(this,arguments);try{t+=' '+axsSys()}catch(e){}try{if(axsG('axsNames')===false)t=axsAnon(t)}catch(e){}return t}}
/* ---------- targets into APX's rules (their own option fields; defaults untouched unless the user picked a value) ---------- */
if(typeof apxGainStage==='function'){const _g=apxGainStage;apxGainStage=function(o){o=Object.assign({},o||{});if(o.target_peak_db==null&&UI.axsPeak!=null&&UI.axsPeak!==-6)o.target_peak_db=+UI.axsPeak;return _g.call(this,o)}}
if(typeof apxMaster==='function'){const _m=apxMaster;apxMaster=function(o){o=Object.assign({},o||{});const sv=o.streaming||/stream|spotify|youtube|apple/i.test(String(o.q||''));
  if(!sv&&o.target_lufs==null&&UI.axsLufs!=null)o.target_lufs=+UI.axsLufs;if(!sv&&o.true_peak==null&&UI.axsTp!=null)o.true_peak=+UI.axsTp;return _m.call(this,o)}}
if(typeof amxAnalyze==='function'){const _a=amxAnalyze;amxAnalyze=function(o){o=Object.assign({},o||{});if(!o.bars&&UI.axsBars&&+UI.axsBars!==16)o.bars=+UI.axsBars;return _a.call(this,o)};try{if(typeof AMX_HOOKS==='object')AMX_HOOKS.analyze=amxAnalyze}catch(e){}}
/* ---------- "Your own AI" from the page (no desktop shell): OpenAI chat/completions, the Claude-format turn converted both ways ---------- */
function axsOaiMsgs(system,messages){const out=[];if(system)out.push({role:'system',content:system});
  for(const m of messages||[]){if(typeof m.content==='string'){out.push({role:m.role,content:m.content});continue}const bl=Array.isArray(m.content)?m.content:[],txt=bl.filter(b=>b&&b.type==='text').map(b=>b.text).join('');
    if(m.role==='assistant'){const tc=bl.filter(b=>b&&b.type==='tool_use').map(b=>({id:b.id,type:'function',function:{name:b.name,arguments:JSON.stringify(b.input||{})}}));out.push(tc.length?{role:'assistant',content:txt||null,tool_calls:tc}:{role:'assistant',content:txt})}
    else{for(const b of bl)if(b&&b.type==='tool_result')out.push({role:'tool',tool_call_id:b.tool_use_id,content:(b.is_error?'Error: ':'')+(typeof b.content==='string'?b.content:JSON.stringify(b.content))});if(txt)out.push({role:'user',content:txt})}}
  return out}
function axsOaiTools(t){return Array.isArray(t)&&t.length?t.map(x=>({type:'function',function:{name:x.name,description:x.description||'',parameters:x.input_schema||{type:'object',properties:{}}}})):undefined}
async function axsWebSend(req,o){o=o||{};req=req||{};const W=axsWeb(),key=AXS.webKey,pn='Your own AI';if(!W.base||!W.model)return{ok:false,code:'nobase',error:'Set the address and the model first.',providerName:pn};
  const body={model:W.model,messages:axsOaiMsgs(String(req.system||''),req.messages||[]),stream:false,max_tokens:o.max||2048};const tl=axsOaiTools(req.tools);if(tl)body.tools=tl;
  const tp=axsG('axsTemp');if(typeof tp==='number')body.temperature=tp;const hd={'content-type':'application/json'};if(key)hd.authorization='Bearer '+key;
  const ctl=new AbortController();AXS.ctl=ctl;let res;
  try{res=await fetch(W.base+'/chat/completions',{method:'POST',headers:hd,body:JSON.stringify(body),signal:ctl.signal})}
  catch(e){AXS.ctl=null;return ctl.signal.aborted?{ok:false,code:'stopped',error:'Stopped.',providerName:pn}:{ok:false,code:'network',error:'No answer from '+W.base+' (is the server running, and does it allow this page: CORS?)',providerName:pn}}
  AXS.ctl=null;let j=null;try{j=await res.json()}catch(e){j=null}
  if(!res.ok){const er=j&&j.error;return{ok:false,status:res.status,code:res.status===401||res.status===403?'auth':res.status===429?'rate':'api',error:axsRedact((er&&er.message)||er||('HTTP '+res.status)),providerName:pn}}
  const ch=j&&j.choices&&j.choices[0],msg=(ch&&ch.message)||{},content=[];
  if(msg.content){const t=String(msg.content);content.push({type:'text',text:t});for(const f of AXS.chunk.slice())try{f({id:req.id,text:t})}catch(e){}}
  (msg.tool_calls||[]).forEach((tc,i)=>{if(!tc||!tc.function||!tc.function.name)return;let inp={};try{inp=typeof tc.function.arguments==='string'?JSON.parse(tc.function.arguments||'{}'):(tc.function.arguments||{})}catch(e){inp={}}content.push({type:'tool_use',id:tc.id||('call_'+i),name:tc.function.name,input:inp})});
  const us=(j&&j.usage)||{};return{ok:true,content,stopReason:content.some(b=>b.type==='tool_use')?'tool_use':'end_turn',usage:{in:us.prompt_tokens||0,out:us.completion_tokens||0},usd:0,free:true,providerName:pn,model:W.model}}
const AXS_WEBAPI={onChunk(cb){AXS.chunk.push(cb);return()=>{AXS.chunk=AXS.chunk.filter(f=>f!==cb)}},stop(){if(AXS.ctl)AXS.ctl.abort();return true},send:req=>axsWebSend(req)};
async function axsWebTest(){const W=axsWeb();if(!W.base)return{ok:false,error:'Set the address first (it ends in /v1).'};const hd={};if(AXS.webKey)hd.authorization='Bearer '+AXS.webKey;
  try{const r=await fetch(W.base+'/models',{headers:hd});if(r.ok){const j=await r.json().catch(()=>null),l=((j&&j.data)||[]).map(m=>String(m&&m.id||'')).filter(Boolean);if(l.length)return{ok:true,models:l}}}catch(e){}
  if(!W.model)return{ok:false,error:'The address did not list any models. Type the model name and test again.'};
  const r=await axsWebSend({id:'axs-test',system:'',messages:[{role:'user',content:'Reply with OK.'}]},{max:1});return r.ok?{ok:true,one:true}:{ok:false,error:r.error}}
/* ---------- which AI answers: shell provider, own AI in the page, Claude inside claude.ai, or the built-in rules ---------- */
if(typeof aiGetSample==='function'){const _g=aiGetSample;aiGetSample=async function(){if(UI.axsAct==='rules'||axsWebOn())return null;const s=await _g.apply(this,arguments);if(typeof s!=='function')return s;
  return async function(){AXS.inModel=true;try{return await s.apply(this,arguments)}finally{AXS.inModel=false}}}}
if(typeof asReady==='function'){const _r=asReady;asReady=async function(){if(UI.axsAct==='rules')return false;if(!AS.api)return axsWebOn();const ok=await _r.apply(this,arguments);if(ok)return true;
  if(!AS.st)return axsWebOn();if(axsG('axsFb')&&AS.st.supported&&AS.creditOut!==asMonth()&&axsFbList(AS.st).length)return true;return false}}
function axsConn(P,st){if(!P)return false;if(P.id==='custom')return!!(st&&st.customBase)&&!!P.model;if(P.key===true)return!!P.keySaved;return!!((UI.axsSeen||{})[P.id])}
function axsProv(st){return st&&st.providers?st.providers.slice():st?[{id:'claude',name:'Claude (Anthropic API)',key:true,keySaved:!!st.hasKey,model:st.model}]:[]}
function axsSort(L){const O=Array.isArray(UI.axsOrder)?UI.axsOrder:[],ix=id=>{const i=O.indexOf(id);return i<0?99:i};return L.map((x,i)=>[x,i]).sort((a,b)=>(ix(a[0].id)-ix(b[0].id))||(a[1]-b[1])).map(a=>a[0])}
function axsFbList(st){const cur=st&&st.provider;return axsSort(axsProv(st)).filter(P=>P.id!==cur&&axsConn(P,st)).map(P=>P.id)}
if(typeof asRun==='function'){const _run=asRun;asRun=async function(m,signal){axsWrapTools();AXS.inModel=true;
  try{if(!AS.api){if(!axsWebOn())return{ok:false,code:'nokey'};AS.api=AXS_WEBAPI;try{return await _run.call(this,m,signal)}finally{AS.api=null}}
    const a0=AI.acts.length;let r=await _run.call(this,m,signal);if(r&&r.ok||!axsG('axsFb')||signal&&signal.aborted||!r||AXS_FB.indexOf(r.code)<0||AI.acts.length>a0)return r;
    const st=AS.st||await asStatus();if(!st||!st.providers)return r;const cur=st.provider,nm=id=>AXS_SHORT[id]||id,why=c=>({quota:'free limit used up',rate:'busy or at its limit',busy:'busy',network:'not reachable',auth:'key refused',nokey:'no key',nobase:'no address set',credit:'credit used up',api:'error'}[c]||c);
    const L=axsFbList(st),fail=[nm(cur)+' '+why(r.code)];let last=r;
    try{for(const id of L){if(signal&&signal.aborted)break;try{await AS.api.set({provider:id});await asStatus()}catch(e){continue}m.t='';delete m.as;const b=AI.acts.length;
        last=await _run.call(this,m,signal);if(last&&last.ok){m.t='('+fail.join('; ')+': answered by '+nm(id)+'.) '+(m.t||'');AXS.note=m.t;return last}
        fail.push(nm(id)+' '+why(last&&last.code));if(AI.acts.length>b)break}}
    finally{try{await AS.api.set({provider:cur});await asStatus()}catch(e){}}
    return last}
  finally{AXS.inModel=false}}}
if(typeof aiSend==='function'){const _a=aiSend;aiSend=function(){try{if(axsG('axsNames')===false)axsWrapTools()}catch(e){}return _a.apply(this,arguments)}}
/* switch the shell's provider for one call (model, test) and put the chosen one back */
async function axsWith(id,fn){const cur=AS.st&&AS.st.provider;if(!cur||cur===id)return fn();await AS.api.set({provider:id});try{return await fn()}finally{try{await AS.api.set({provider:cur})}catch(e){}}}
function axsActive(){if(UI.axsAct==='rules')return'rules';if(axsShell())return AS.st.provider||'claude';if(axsWebOn())return'web';if(window.claude&&claude.use&&AI.sample!==null)return'claudeai';return'rules'}
function axsActModel(){const a=axsActive();if(a==='web')return axsWeb().model;if(axsShell()&&a!=='rules'){const P=axsProv(AS.st).find(x=>x.id===a);return(P&&P.model)||AS.st.model||''}return''}
/* ---------- the rows of "AI connections" ---------- */
function axsRows(st){const R=[],act=axsActive();
  if(st&&st.supported){for(const P of axsSort(axsProv(st))){const c=axsConn(P,st);R.push({id:P.id,kind:'shell',P,name:P.id==='custom'?'Your own AI (OpenAI-compatible)':P.name,on:c,
      state:c?(P.key===true?'Connected · key in '+(st.where||'Keychain'):P.id==='custom'?'Connected · '+st.customBase:'Connected · no key needed'):(P.key===true?'Not connected · no key':P.id==='custom'?'Not connected · no address':'Not tested · press Test'),model:P.model||'',act:act===P.id})}}
  else{if(window.claude&&claude.use)R.push({id:'claudeai',kind:'claudeai',name:'Claude inside claude.ai',on:AI.sample!==null,state:AI.sample===null?'Not granted':'Connected by claude.ai',model:'',act:act==='claudeai'});
    const W=axsWeb(),ok=axsWebOk();R.push({id:'web',kind:'web',name:'Your own AI (OpenAI-compatible)',on:ok,state:ok?'Set · '+W.base+(AXS.webKey?' · key '+axsK4(AXS.webKey):''):'Not connected · no address or model',model:W.model,act:act==='web'})}
  R.push({id:'rules',kind:'rules',name:'Built-in rules (offline)',on:true,state:'Always available · no AI',model:'',act:act==='rules'});return R}
function axsRowHtml(r,st){const open=AXS.open===r.id,ms=AXS.msg[r.id];
  let h='<div class="axsR'+(r.act?' act':'')+'" data-axsrow="'+r.id+'"><button type="button" class="axsRh" data-axsexp="'+r.id+'" aria-expanded="'+open+'" title="'+axsEsc(r.name)+': show the key, model and Test"><i class="axsDot'+(r.on?' on':'')+'"></i><span class="axsRn"><b>'+axsEsc(r.name)+'</b><small>'+axsEsc(r.state)+(r.model?' · '+axsEsc(r.model):'')+'</small></span></button>'+
    '<button type="button" class="axsUse'+(r.act?' on':'')+'" data-axsuse="'+r.id+'" title="'+(r.act?'This AI answers now':'Answer with '+axsEsc(r.name))+'">'+(r.act?'In use':'Use')+'</button></div>';
  if(!open)return h;let d='';
  if(r.kind==='shell'){const P=r.P,ml=[...new Set([P.model].concat(AXS.models[r.id]||[]).concat(P.id===st.provider?(st.models||[]):[]).filter(Boolean))];
    if(P.id==='custom')d+='<label class="axsF" title="The server address, ending in /v1 (LM Studio http://localhost:1234/v1, llama.cpp http://localhost:8080/v1, vLLM http://localhost:8000/v1, Ollama http://localhost:11434/v1)"><span>Address</span><input data-axsf="customBase" value="'+axsEsc(st.customBase||'')+'" placeholder="http://localhost:1234/v1" spellcheck="false"></label>';
    if(P.key)d+='<div class="axsF"><span>Key</span><em class="'+(P.keySaved?'on':'')+'">'+(P.keySaved?'Saved in '+axsEsc(st.where||'Keychain'):P.key==='optional'?'None (optional)':'No key yet')+'</em><button type="button" class="axsB" data-axskey="'+r.id+'" title="Type the key into the desktop app’s own key window; it goes to '+axsEsc(st.where||'the Keychain')+'">'+(P.keySaved?'Replace…':'Set key…')+'</button>'+(P.keySaved?'<button type="button" class="axsB" data-axsrm="'+r.id+'" title="Delete this key from '+axsEsc(st.where||'the Keychain')+'">Remove</button>':'')+'</div>';
    d+='<label class="axsF" title="The model this AI uses; each AI keeps its own"><span>Model</span><input data-axsm="'+r.id+'" list="axsml-'+r.id+'" value="'+axsEsc(P.model||'')+'" spellcheck="false"><datalist id="axsml-'+r.id+'">'+ml.map(x=>'<option value="'+axsEsc(x)+'">').join('')+'</datalist></label>'}
  else if(r.kind==='web'){const W=axsWeb(),ml=[...new Set([W.model].concat(AXS.models.web||[]).filter(Boolean))];
    d+='<label class="axsF" title="An OpenAI-compatible server, ending in /v1: LM Studio http://localhost:1234/v1, llama.cpp server or LocalAI http://localhost:8080/v1, vLLM http://localhost:8000/v1, Ollama http://localhost:11434/v1. A browser needs the server to allow this page (CORS)."><span>Address</span><input data-axsw="base" value="'+axsEsc(W.base)+'" placeholder="http://localhost:1234/v1" spellcheck="false"></label>'+
      '<label class="axsF" title="The model name as the server knows it; Test lists them"><span>Model</span><input data-axsw="model" list="axsml-web" value="'+axsEsc(W.model)+'" spellcheck="false" placeholder="e.g. qwen2.5-7b-instruct"><datalist id="axsml-web">'+ml.map(x=>'<option value="'+axsEsc(x)+'">').join('')+'</datalist></label>'+
      '<label class="axsF" title="Only if the server needs one. Kept in memory until the app closes, never saved, sent only to this address."><span>Key</span>'+(AXS.webKey?'<em class="on">'+axsK4(AXS.webKey)+' (this session)</em><button type="button" class="axsB" data-axswforget title="Forget the key now">Forget</button>':'<input data-axswk type="password" autocomplete="off" placeholder="optional" spellcheck="false">')+'</label>'}
  else if(r.kind==='claudeai')d+='<p class="axsP">Inside claude.ai the page can ask Claude through claude.ai itself; claude.ai decides the model and the limits.</p>';
  else d+='<p class="axsP">The rules built into the app: mix check, gain staging, mastering, drums, arrangement, chords and the simple edits. No AI and nothing leaves the computer.</p>';
  if(r.kind==='shell'||r.kind==='web')d+='<div class="axsF"><span></span><button type="button" class="axsB" data-axstest="'+r.id+'" title="List the models, or send a one-token request, and show the plain result">Test connection</button>'+(r.kind==='shell'?'<button type="button" class="axsB" data-axsup="'+r.id+'" title="Move this AI up in the fallback order">Move up</button>':'')+'</div>';
  if(ms)d+='<div class="axsMsg">'+axsEsc(ms)+'</div>';
  return h+'<div class="axsD">'+d+'</div>'}
/* ---------- controls ---------- */
function axsSeg(k,opts,ti,tip,cur){cur=cur===undefined?axsG(k):cur;return'<div class="axsF" title="'+axsEsc(tip)+'"><span>'+axsEsc(ti)+'</span><div class="seg axsSeg" role="group" aria-label="'+axsEsc(ti)+'">'+
  opts.map(o=>'<button type="button" data-axsk="'+k+'" data-axsv="'+axsEsc(String(o[0]))+'" class="'+(String(cur)===String(o[0])?'on':'')+'" aria-pressed="'+(String(cur)===String(o[0]))+'" title="'+axsEsc(o[2]||o[1])+'">'+axsEsc(o[1])+'</button>').join('')+'</div></div>'}
/* a switch as a button: task AXC's click handler on #aip (data-axc on the panel itself) cancels the default action of every click, so a checkbox could not toggle */
function axsTg(k,on,ti,tip){return'<div class="axsF axsT" title="'+axsEsc(tip)+'"><span>'+axsEsc(ti)+'</span><button type="button" role="switch" class="axsTgl'+(on?' on':'')+'" aria-checked="'+!!on+'" aria-label="'+axsEsc(ti)+'" data-axsb="'+k+'"><i></i></button></div>'}
function axsVal(v){return v==='null'?null:v==='true'?true:v==='false'?false:(v!==''&&isFinite(+v))?+v:v}
function axsSheet(st){const shell=!!(st&&st.supported),mo=(st&&st.month)||{},d=x=>'$'+(+x||0).toFixed(2);
  let h='<div class="axsHd"><b>Assistant settings</b><small>Advanced is the standard; everything here is saved on this computer.</small></div>';
  h+='<section class="axsS"><h4>AI connections</h4>';
  if(AS.api&&!st)h+='<p class="axsP">The desktop app did not answer. Restart it and try again.</p>';
  else if(st&&!st.supported)h+='<p class="axsP">API keys are kept by the desktop app on a Mac for now; here the Assistant can use your own AI or its built-in rules.</p>';
  else if(!AS.api)h+='<p class="axsP">'+(window.audiolabDesktop?'Update the desktop app to connect Claude, Gemini, Groq, OpenRouter, Ollama or ChatGPT with their keys.':'Claude, Gemini, Groq, OpenRouter, Ollama and ChatGPT connect in the desktop app (keys in the Mac’s Keychain). Here: your own AI, claude.ai or the built-in rules.')+'</p>';
  h+='<div class="axsRows">'+axsRows(st).map(r=>axsRowHtml(r,st)).join('')+'</div>';
  if(shell)h+=axsTg('axsFb',axsG('axsFb'),'Fall back to the next AI','When the AI in use fails (limit, busy, offline, key refused) and nothing was changed yet, ask the next connected AI in this order and say so in the answer');
  if(shell){h+='<label class="axsF" title="The desktop app stops calling paid AIs once this month’s estimate reaches this amount (shared by all AIs)"><span>Monthly stop $</span><input data-axsf="stopUsd" type="number" min="0" step="1" value="'+(+st.stopUsd||0)+'"></label>'+
      axsTg('touchId',!!st.touchId,'Touch ID first','Ask for Touch ID or the Mac password before the first use after each start')+
      '<div class="axsMo">This month: '+d(mo.usd)+' of $'+(+st.stopUsd||0)+' · '+(mo.in||0).toLocaleString('en-US')+' in / '+(mo.out||0).toLocaleString('en-US')+' out tokens · '+(mo.calls||0)+' calls (estimate)'+(st.over?' · <b>stop reached</b>':'')+'</div>'}
  h+='</section><section class="axsS"><h4>Answers</h4>'+
    axsSeg('axsMode',[['advanced','Advanced','Precise technical language with numbers, cards with tables'],['simple','Simple','Short plain sentences, no jargon, no tables']],'Mode','How the assistant talks and how its cards look')+
    axsSeg('axsLen',[['brief','Brief'],['normal','Normal'],['detailed','Detailed']],'Length','How long the answers are')+
    axsTg('teach',!!(window.AIS&&AIS.teach),'Teaching mode','After every edit, say why it helps, with the numbers')+
    axsSeg('axsConfirm',[['off','Off','Edits run at once (one undo each)'],['big','Big edits','The AI describes a plan and waits for go before edits on several tracks, the master or the arrangement'],['always','Always','The AI describes every edit and waits for go']],'Confirm first','Ask before editing (AI only; the built-in rules always run at once)')+
    axsSeg('axsTemp',[['null','Auto','The model’s own default'],['0.2','Low','Precise'],['0.7','Mid','Balanced'],['1','High','Creative']],'Creativity','Temperature for your own AI from the page (desktop AIs use their default)')+'</section>';
  h+='<section class="axsS"><h4>Cards</h4>'+axsSeg('axsDense',[['true','Compact','Tight rows, more on screen'],['false','Roomy','More space between lines and rows']],'Density','How the answer cards and lists are spaced')+'</section>';
  h+='<section class="axsS"><h4>Targets</h4>'+
    axsSeg('axsLufs',[['null','Genre','By genre: pop -9, hip-hop -8, techno -8, jazz -16, cinematic -18'],['-14','-14'],['-11','-11'],['-9','-9'],['-8','-8']],'Loudness LUFS','Integrated loudness the mastering aims for; “for streaming” in a request still means -14')+
    axsSeg('axsTp',[['null','Genre','By genre (-1 dBTP, clubs -0.3)'],['-2','-2'],['-1','-1'],['-0.3','-0.3']],'True peak dBTP','The limiter’s true-peak ceiling when mastering')+
    axsSeg('axsPeak',[['-12','-12'],['-9','-9'],['-6','-6'],['-3','-3']],'Gain staging dBFS','Mix peak before the master chain that “fix gain staging” aims for')+
    axsSeg('axsBars',[['4','4'],['8','8'],['16','16']],'Analysis bars','How many bars a mix check listens to (the loop, else the busiest bars)')+
    axsSeg('axsScope',[['sel','Selected','The AI acts on the selected track unless you name others'],['song','Whole song','The AI acts on the whole song unless you name tracks']],'Scope','What a request means when it names no track')+'</section>';
  h+='<section class="axsS"><h4>Advanced</h4>'+
    axsTg('axsNames',axsG('axsNames')!==false,'Send track names','Off: the AI sees Track 1, Track 2 … instead of your track names (prompt and tool results)')+
    (shell?axsSeg('maxTokens',[['1024','1k'],['2048','2k'],['4096','4k'],['8192','8k']],'Max tokens','Longest single model turn in the desktop app (more allows bigger tool calls, costs more)',String(st.maxTokens||2048)):'')+
    '<label class="axsF axsN" title="Standing notes sent with every AI request, for example your genre, monitors or habits"><span>Notes for the AI</span><textarea data-axsnote rows="2" maxlength="600" placeholder="e.g. I mix techno on Genelecs, prefer subtractive EQ">'+axsEsc(axsG('axsNote')||'')+'</textarea></label>'+
    '<div class="axsF"><span></span><button type="button" class="axsB axsRst" data-axsreset title="Answers, cards, targets and advanced back to the standard; connections and keys stay">Reset assistant settings</button></div>'+(AXS.msg._?'<div class="axsMsg">'+axsEsc(AXS.msg._)+'</div>':'')+'</section>';
  return h}
asSetRender=async function(){const w=document.getElementById('aip'),p=w&&w.querySelector('.asset');axsSw();if(!p||p.hidden)return;axsBind(p);const st=AS.api?await asStatus():null;
  const top=p.scrollTop;p.innerHTML=axsSheet(st);p.scrollTop=top;axsSw()};
async function axsUse(id){if(AI.busy){AXS.msg[id]='Wait until the answer is done.';return}
  if(id==='rules'){UI.axsAct='rules'}else if(id==='web'){if(!axsWebOk()){AXS.open='web';AXS.msg.web='Set the address and the model first.';return}UI.axsAct='web'}
  else if(id==='claudeai'){UI.axsAct=''}else if(AS.api){await AS.api.set({provider:id});UI.axsAct='';AS.creditOut='';await asStatus()}axsSave()}
async function axsTest(id){AXS.msg[id]='Testing…';asSetRender();let r=null;try{
    if(id==='web'){r=await axsWebTest();if(r.models)AXS.models.web=r.models;AXS.msg.web=r.ok?(r.models?'It works: '+r.models.length+' model'+(r.models.length===1?'':'s')+' found ('+r.models.slice(0,4).join(', ')+(r.models.length>4?', …':'')+').':'It works: the model answered.'):'Test failed: '+axsRedact(r.error||'no answer');return}
    r=await axsWith(id,()=>AS.api.test());if(r&&r.models&&r.models.length)AXS.models[id]=r.models;if(r&&r.ok&&id==='ollama'){UI.axsSeen=Object.assign({},UI.axsSeen,{ollama:true});axsSave()}
    AXS.msg[id]=r&&r.ok?'It works.'+(r.models&&r.models.length?' '+r.models.length+' models found (see the Model list).':''):r&&r.code==='nokey'?'Set a key first.':r&&r.code==='nobase'?'Set the address first.':r&&r.code==='network'?'Not reachable: '+axsRedact(r.error||''):'Test failed: '+axsRedact((r&&r.error)||'no answer')}
  catch(e){AXS.msg[id]='Something went wrong.'}}
function axsBind(p){if(p.dataset.axs)return;p.dataset.axs='1';
  p.addEventListener('keydown',e=>{if(e.target&&/^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName))e.stopPropagation()});
  p.addEventListener('click',e=>{const t=e.target.closest('[data-axsexp],[data-axsuse],[data-axsk],[data-axskey],[data-axsrm],[data-axstest],[data-axsup],[data-axsreset],[data-axswforget],[data-axsb]');if(!t||!p.contains(t))return;e.preventDefault();const d=t.dataset;
    const go=async()=>{try{
      if(d.axsexp!=null){AXS.open=AXS.open===d.axsexp?null:d.axsexp}
      else if(d.axsuse!=null)await axsUse(d.axsuse);
      else if(d.axsk!=null){const v=axsVal(d.axsv);if(d.axsk==='maxTokens'){if(AS.api)await AS.api.set({maxTokens:v})}else axsSet(d.axsk,v)}
      else if(d.axskey!=null){const r=await AS.api.keyWindow(d.axskey);AXS.msg[d.axskey]=r&&r.ok?'Key saved.':''}
      else if(d.axsrm!=null){const r=await AS.api.remove(d.axsrm);AXS.msg[d.axsrm]=r&&r.ok?'Key removed.':'The key could not be removed.'}
      else if(d.axstest!=null)await axsTest(d.axstest);
      else if(d.axsup!=null){const ids=axsSort(axsProv(AS.st)).map(x=>x.id),i=ids.indexOf(d.axsup);if(i>0){ids.splice(i,1);ids.splice(i-1,0,d.axsup)}UI.axsOrder=ids;axsSave()}
      else if(d.axswforget!=null){AXS.webKey=''}
      else if(d.axsb!=null){const on=t.getAttribute('aria-checked')!=='true';if(d.axsb==='teach'){if(typeof aisTeach==='function')aisTeach(on)}else if(d.axsb==='touchId'){if(AS.api)await AS.api.set({touchId:on})}else axsSet(d.axsb,on)}
      else if(d.axsreset!=null)axsReset()}catch(x){AXS.msg._='Something went wrong.'}asSetRender()};go()});
  p.addEventListener('change',e=>{const i=e.target,d=i.dataset||{};const go=async()=>{try{
      if(d.axsm!=null){const id=d.axsm,v=i.value.trim();if(v&&AS.api)await axsWith(id,()=>AS.api.set({model:v}))}
      else if(d.axsf!=null){if(AS.api)await AS.api.set({[d.axsf]:i.type==='number'?+i.value:i.value});AS.creditOut=''}
      else if(d.axsw!=null){const W=axsWeb();if(d.axsw==='base'){const b=axsBase(i.value);if(b===null){AXS.msg.web='That is not an http or https address.';return}W.base=b}else W.model=i.value.trim().slice(0,120);UI.axsWeb=W;axsSave()}
      else if(d.axswk!=null){AXS.webKey=i.value.trim().slice(0,400);i.value=''}
      else if(d.axsnote!=null){axsSet('axsNote',i.value.slice(0,600));return}
      else return}catch(x){AXS.msg._='Something went wrong.'}asSetRender()};go()})}
function axsReset(){for(const k of Object.keys(AXS_DEF))delete UI[k];delete UI.axsAct;try{if(typeof aisTeach==='function'&&window.AIS&&AIS.teach)aisTeach(false)}catch(e){}axsSave();axsClass();AXS.msg={_:'Assistant settings are back to the standard (Advanced). Connections and keys are unchanged.'}}
/* ---------- the quick switcher next to the gear: the AI in use and its model ---------- */
function axsSw(){const w=document.getElementById('aip'),h=w&&w.querySelector('.aih');if(!h)return;let b=h.querySelector('.axsSw');
  if(!b){const g=h.querySelector('[data-asset]');if(!g)return;b=document.createElement('button');b.type='button';b.className='aix axsSw';b.dataset.axssw='1';b.setAttribute('aria-haspopup','menu');g.before(b)}
  const a=axsActive(),m=axsActModel(),t=AXS_SHORT[a]||a;b.textContent=t+' ▾';b.title='AI in use: '+t+(m?' · '+m:'')+'. Click to switch the AI or its model.';b.setAttribute('aria-expanded',String(!!AXS.menu));
  let M=w.querySelector(':scope>.axsMenu');if(!AXS.menu){if(M)M.remove();return}
  if(!M){M=document.createElement('div');M.className='axsMenu';M.setAttribute('role','menu');w.appendChild(M)}M.style.top=(h.offsetTop+h.offsetHeight)+'px';
  const R=axsRows(AS.st&&AS.st.supported?AS.st:null).filter(r=>r.on||r.act);let x='<div class="axsMt">AI</div>'+R.map(r=>'<button type="button" role="menuitemradio" aria-checked="'+r.act+'" data-axsmi="'+r.id+'" class="'+(r.act?'on':'')+'" title="'+axsEsc(r.name)+'">'+axsEsc(r.name)+'</button>').join('');
  let ml=[];if(a==='web')ml=[...new Set([axsWeb().model].concat(AXS.models.web||[]).filter(Boolean))];else if(axsShell()&&a!=='rules')ml=[...new Set([m].concat(AXS.models[a]||[]).concat(AS.st.models||[]).filter(Boolean))];
  if(ml.length)x+='<div class="axsMt">Model</div>'+ml.slice(0,10).map(v=>'<button type="button" role="menuitemradio" aria-checked="'+(v===m)+'" data-axsmm="'+axsEsc(v)+'" class="'+(v===m?'on':'')+'">'+axsEsc(v)+'</button>').join('');
  x+='<button type="button" class="axsMs" data-axsmset>All assistant settings…</button>';M.innerHTML=x}
function axsDress(){const w=document.getElementById('aip');if(!w)return;axsClass();axsSw();if(w.dataset.axs)return;w.dataset.axs='1';
  w.addEventListener('click',e=>{const t=e.target.closest&&e.target.closest('[data-axssw],[data-axsmi],[data-axsmm],[data-axsmset]');
    if(!t){if(AXS.menu&&!(e.target.closest&&e.target.closest('.axsMenu'))){AXS.menu=false;axsSw()}return}
    e.preventDefault();e.stopPropagation();const d=t.dataset;
    const go=async()=>{try{if(d.axssw!=null){AXS.menu=!AXS.menu;if(AXS.menu&&AS.api)await asStatus()}
        else if(d.axsmi!=null){await axsUse(d.axsmi);AXS.menu=false}
        else if(d.axsmm!=null){const a=axsActive();if(a==='web'){UI.axsWeb=Object.assign(axsWeb(),{model:d.axsmm});axsSave()}else if(AS.api&&a!=='rules')await AS.api.set({model:d.axsmm});await asStatus();AXS.menu=false}
        else if(d.axsmset!=null){AXS.menu=false;const p=w.querySelector('.asset');if(p&&p.hidden){p.hidden=false;AS.msg=''}}}catch(x){}
      axsSw();asSetRender()};go()},true);
  w.addEventListener('keydown',e=>{if(AXS.menu&&e.key==='Escape'){e.stopPropagation();AXS.menu=false;axsSw()}},true);
  if(AS.api)asStatus().then(()=>axsSw()).catch(()=>{})}
{const _o=aiOpen;aiOpen=function(){const r=_o.apply(this,arguments);try{axsDress()}catch(e){}return r}}
{const st=document.createElement('style');st.id='axsCss';st.textContent=
  '#aip .aih{min-width:0}#aip .aih .aictx{min-width:0;flex:0 1 auto}#aip .aih .axsSw{flex:none;max-width:104px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;background:#1c1f28;border:1px solid rgba(255,255,255,.1);color:#cfd4df}#aip .aih .axsSw:hover{background:#252a37;color:#fff}'+
  '#aip>.asset{position:relative;z-index:1;background:#101116;padding:10px 12px 12px;gap:8px;max-height:72%;overflow-y:auto;overflow-x:hidden;overscroll-behavior:contain;scrollbar-width:thin;border-bottom:1px solid rgba(255,255,255,.1)}'+
  '#aip .asset *{box-sizing:border-box;min-width:0}#aip .axsHd{display:flex;flex-direction:column;gap:1px}#aip .axsHd b{font-size:13px;color:#e4e7ef}#aip .axsHd small{color:#8a90a0;font-size:11px}'+
  '#aip .axsS{background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;padding:8px 10px;display:flex;flex-direction:column;gap:6px}#aip .axsS h4{margin:0;font-size:10.5px;font-weight:600;letter-spacing:.12em;text-transform:uppercase;color:#6f7482}'+
  '#aip .axsP{margin:0;color:#8a90a0;font-size:11.5px;line-height:1.4;opacity:1}#aip .axsRows{display:flex;flex-direction:column;border:1px solid rgba(255,255,255,.1);border-radius:8px;overflow:hidden;background:#1c1f28}'+
  '#aip .axsR{display:flex;align-items:center;gap:6px;padding:0 8px 0 0;border-top:1px solid rgba(255,255,255,.07)}#aip .axsRows>.axsR:first-child{border-top:0}#aip .axsR.act{background:#1f2733}'+
  '#aip .axsRh{flex:1;display:flex;align-items:center;gap:8px;min-height:38px;height:auto;padding:5px 8px;background:transparent;border:0;border-radius:0;color:inherit;text-align:left;font:inherit;text-transform:none;letter-spacing:0;cursor:pointer}#aip .axsRh:hover{background:#222735}'+
  '#aip .axsDot{flex:none;width:8px;height:8px;border-radius:50%;background:#4a4f5c}#aip .axsDot.on{background:#7be0b0}#aip .axsRn{display:flex;flex-direction:column;min-width:0}#aip .axsRn b{font-size:12.5px;font-weight:500;color:#e4e7ef;white-space:normal}#aip .axsRn small{font-size:11px;color:#8a90a0;overflow-wrap:anywhere}'+
  '#aip .axsUse{flex:none;height:22px;min-height:22px;padding:0 9px;border-radius:6px;background:#252a37;border:1px solid rgba(255,255,255,.12);color:#cfd4df;font-size:11.5px;text-transform:none;letter-spacing:0}#aip .axsUse:hover{color:#fff;background:#2c3242}#aip .axsUse.on{background:#16323b;border-color:rgba(76,201,240,.6);color:#4cc9f0}'+
  '#aip .axsD{display:flex;flex-direction:column;gap:6px;padding:7px 10px 9px 24px;background:#171a22;border-top:1px solid rgba(255,255,255,.07)}'+
  '#aip .axsF{display:flex;align-items:center;gap:8px;flex-wrap:wrap;font-size:12px;color:#aab0bf}#aip .axsF>span:first-child{flex:0 0 108px;color:#aab0bf}#aip .axsD .axsF>span:first-child{flex-basis:52px}#aip .axsF>em{flex:1 1 110px;font-style:normal;color:#8a90a0;font-size:11.5px}#aip .axsF>em.on{color:#7be0b0}'+
  '#aip .axsF input:not([type=checkbox]),#aip .axsF textarea{flex:1 1 140px;width:100%;background:#101116;border:1px solid rgba(255,255,255,.14);border-radius:6px;color:#e4e7ef;padding:3px 6px;font:inherit;font-size:12px}#aip .axsF textarea{resize:vertical;min-height:38px}#aip .axsN{align-items:flex-start}'+
  '#aip .axsSeg{flex:1 1 150px;display:flex;background:#101116;border:1px solid rgba(255,255,255,.12);border-radius:7px;overflow:hidden}#aip .axsSeg button{flex:1 1 0;min-width:0;height:24px;min-height:24px;margin:0;padding:0 4px;border:0;border-right:1px solid rgba(255,255,255,.08);border-radius:0;background:transparent;color:#aab0bf;font-size:11.5px;text-transform:none;letter-spacing:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}'+
  '#aip .axsSeg button:last-child{border-right:0}#aip .axsSeg button:hover{background:#1f2330;color:#fff}#aip .axsSeg button.on{background:#252a37 linear-gradient(#4cc9f0,#4cc9f0) no-repeat 0 100%/100% 2px;color:#fff;font-weight:600}'+
  '#aip .axsTgl{flex:none;width:34px;height:20px;min-height:20px;padding:0;margin:0;border-radius:10px;background:#2c2d35;border:1px solid rgba(255,255,255,.12);position:relative;transition:background .15s}#aip .axsTgl i{position:absolute;top:2px;left:2px;width:14px;height:14px;border-radius:50%;background:#9a9ca8;transition:transform .15s,background .15s}#aip .axsTgl.on{background:#1d6f8c;border-color:rgba(76,201,240,.6)}#aip .axsTgl.on i{transform:translateX(14px);background:#fff}#aip .axsB{height:24px;min-height:24px;padding:0 9px;border-radius:6px;background:#252a37;border:1px solid rgba(255,255,255,.12);color:#cfd4df;font-size:11.5px;text-transform:none;letter-spacing:0}#aip .axsB:hover{background:#2c3242;color:#fff}#aip .axsRst{border-color:rgba(255,184,107,.45);color:#ffb86b}'+
  '#aip .axsMsg{color:#ffb86b;font-size:11.5px;overflow-wrap:anywhere}#aip .axsMo{color:#8a90a0;font-size:11px}'+
  '#aip>.axsMenu{position:absolute;right:10px;z-index:6;width:230px;max-height:60%;overflow-y:auto;overflow-x:hidden;background:#1c1f28;border:1px solid rgba(255,255,255,.14);border-radius:10px;padding:4px 0;display:flex;flex-direction:column}'+
  '#aip .axsMenu button{display:block;width:100%;height:auto;min-height:28px;margin:0;padding:5px 12px;border:0;border-radius:0;background:transparent;color:#e4e7ef;text-align:left;font-size:12px;text-transform:none;letter-spacing:0;white-space:normal;overflow-wrap:anywhere}#aip .axsMenu button:hover{background:#252a37}#aip .axsMenu button.on{color:#4cc9f0}#aip .axsMenu button.on::before{content:"● ";font-size:9px}'+
  '#aip .axsMt{padding:6px 12px 2px;font-size:10px;letter-spacing:.12em;text-transform:uppercase;color:#6f7482}#aip .axsMenu .axsMs{border-top:1px solid rgba(255,255,255,.08);margin-top:4px;color:#aab0bf}'+
  '#aip.axs-roomy .aib{padding-top:10px;padding-bottom:10px;line-height:1.6}#aip.axs-roomy .axcL button{padding:10px 12px}#aip.axs-roomy .axcS{padding:12px 13px;gap:6px}';
  document.head.appendChild(st)}
/* ===== end task AXS ===== */
