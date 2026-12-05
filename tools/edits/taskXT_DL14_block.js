/* ===================== USER SCRIPTS THAT STAY (v0.735, task XT-DL14) =====================
   docs/extensions-plan.md 9.7 DL14, docs/script-api.md. A script with "@runs stay" keeps one sandbox frame and worker alive (DL12's walls are
   the same: no network, no files, no page). It asks for what it wants in "@asks" (events, commands, panel, project), you answer once on a permission
   card, and the page enforces the answer: a message of a kind that was not allowed is dropped, whatever the script sends.
   - events: al.on('play'|'stop'|'change'|'tempo', (event, project) => ...). Sent as messages, dropped while the script is busy; 'change' waits 400 ms
     after the last edit and is not sent for 0.7 s after the script's own changes. A handler over 50 ms is slow (8 slow ones in a row stop the script),
     one over 2 s stops it at once.
   - commands: al.command(id, label, (event, project) => ...) becomes the command script.<script id>.<id> (command palette, keys, toolbar via the
     Workshop Commands tab or the "To toolbar" button of the Scripts tab). The command goes away when the script stops.
   - panel: al.panel.set(lines) shows up to 12 short lines in a small card (#xtSpn); al.toast(text) a short message.
   - project: handlers get the frozen project copy of DL13 and its change methods; the good changes of one handler are one undo step.
   Stored: UI.xtScr items get on (start at launch) and ok (the answers given). Nothing runs at start unless the user switched it on; safe mode starts none. */
const XTSY={run:new Map(),LIM:5,HLIM:2000,SLOW:50,ASK:['events','commands','panel','project'],EV:['play','stop','change','tempo'],sub:{play:0,stop:0,change:0,tempo:0},bpm:0,t:0,mute:0,hide:false,css:false,msg:{},n:0,booted:false,
  TXT:{events:'hear when you play, stop, change the tempo or edit the project',commands:'add commands that you can put on your toolbar or give a key',panel:'show a small panel with a few lines of text, and short messages',project:'read the project and change it (every change is checked, and what one event changes is one undo step)'}};
/* the script's side of a script that stays (runs inside the sandbox's worker; shipped as text) */
function xtSyWk(WK){var P=null,N=0,C=0,H={},CM={},A={},EV=['play','stop','change','tempo'];
  function out(m){if(P)P.postMessage(m)}
  function cp(x){return JSON.parse(JSON.stringify(x===undefined?null:x))}
  function txt(v,n){return String(v).slice(0,n)}
  function str(a){return Array.prototype.map.call(a,function(x){if(typeof x==='string')return x;try{return JSON.stringify(x)}catch(e){return String(x)}}).join(' ').slice(0,500)}
  function lg(k){return function(){if(N++<20)out({t:'log',k:k,v:str(arguments)})}}
  var con={log:lg('log'),info:lg('log'),warn:lg('warn'),error:lg('error')};
  function need(k){if(!A[k])throw new Error('This script did not ask for "'+k+'". Add it to @asks.')}
  setInterval(function(){N=0},1000);
  self.onmessage=function(e){if(P||!e.data||e.data.t!=='xt-sbx-port'||!e.ports[0])return;P=e.ports[0];self.onmessage=null;
    ((e.data.input&&e.data.input.allow)||[]).forEach(function(k){A[k]=true});
    var al=Object.freeze({api:'0.1',stay:true,
      on:function(n,f){need('events');if(EV.indexOf(n)<0)throw new Error('There is no event "'+txt(n,20)+'". Events: '+EV.join(', ')+'.');if(typeof f!=='function')throw new Error('al.on needs a function.');
        if(!H[n]){H[n]=[];out({t:'sub',v:n})}if(H[n].length>=5)throw new Error('At most 5 handlers for one event.');H[n].push(f)},
      command:function(id,label,f){need('commands');id=txt(id,32);if(!/^[a-z0-9][a-z0-9-]*$/i.test(id))throw new Error('A command id uses letters, digits and dashes.');if(typeof f!=='function')throw new Error('al.command needs a function.');
        if(!CM[id]&&Object.keys(CM).length>=10)throw new Error('At most 10 commands.');CM[id]=f;out({t:'cmd',id:id,label:txt(label||id,40)})},
      panel:Object.freeze({set:function(lines){need('panel');if(!Array.isArray(lines))lines=[lines];out({t:'panel',v:lines.slice(0,12).map(function(x){return txt(x,120)})})},clear:function(){need('panel');out({t:'panel',v:[]})}}),
      toast:function(t){need('panel');out({t:'toast',v:txt(t,120)})}});
    P.onmessage=function(m){var d=m.data;if(!d||typeof d!=='object')return;
      var run=d.t==='ev'?(H[d.name]||[]):d.t==='run'?(CM[d.cmd]?[CM[d.cmd]]:[]):null;if(!run)return;
      var t0=performance.now(),pj=null;C=0;
      try{if(d.input&&A.project)pj=WK({input:d.input,change:function(c){if(C++>=300)throw new Error('At most 300 changes in one go.');out({t:'chg',v:cp(c)})}}).project}catch(x){}
      var ev=Object.freeze({name:txt(d.name||d.cmd||'',20),bpm:+d.bpm||0,position:+d.pos||0});
      var p=Promise.resolve();run.forEach(function(f){p=p.then(function(){return f(ev,pj)}).catch(function(x){out({t:'log',k:'error',v:txt(x&&x.message||x,300)})})});
      p.then(function(){out({t:'evdone',id:d.id,ms:Math.round(performance.now()-t0)})})};
    self.__xtGo(al,con).then(function(){out({t:'ready'})},function(x){out({t:'err',v:txt(x&&x.message||x,500),stack:txt(x&&x.stack||'',1000)})})}}
const XT_SBY_PRE='"use strict";('+xtSyWk.toString()+')('+xtSrWk.toString()+');\nself.__xtGo=async function(al,console){\n';
const XT_SBY_PRE_LINES=XT_SBY_PRE.split('\n').length-1;
/* a sandbox that stays. opts: input (plain data for the worker), onMsg(d) (every message but the heartbeat), onEnd(R). Returns {id, ready (Promise of true/false), send(msg), stop(why), alive, busy}.
   Setup must end within 2 s; a handler may take 2 s; no heartbeat for 1.5 s means the frame's process died; more than 1 MB of messages in one second stops it. */
function xtSandboxStay(code,opts){opts=opts||{};const id=++XT_SBX.n,t0=performance.now(),R={id,error:null,line:0,stopped:null,ms:0};
  const H={id,alive:false,busy:false,R};let ready=false,done=false,wd=0,beat=performance.now(),busyAt=0,bytes=0,bt=performance.now(),resReady=null;
  H.ready=new Promise(r=>{resReady=r});
  const f=document.createElement('iframe'),ch=new MessageChannel(),nl=typeof code==='string'?code.split('\n').length:0;
  const end=()=>{try{opts.onEnd&&opts.onEnd(R)}catch(e){}};
  const fin=why=>{if(done)return;done=true;H.alive=false;clearInterval(wd);try{ch.port1.postMessage({t:'kill'})}catch(e){}
    ch.port1.onmessage=null;try{ch.port1.close()}catch(e){}f.remove();XT_SBX.stays.delete(id);if(why)R.stopped=why;R.ms=Math.round(performance.now()-t0);resReady(false);end()};
  H.stop=why=>{if(!done){if(!R.error)R.error=why==='user'||!why?'stopped':String(why);fin(why==='user'||!why?'user':why)}};
  H.send=v=>{if(done||!ready||busyAt||!v||typeof v!=='object')return false;try{ch.port1.postMessage({t:'to',v})}catch(e){return false}if(v.t==='ev'||v.t==='run'){busyAt=performance.now();H.busy=true}return true};
  if(typeof code!=='string'||code.length>XT_SBX.MAXCODE){R.error='the script is empty or larger than 256 kB';done=true;resReady(false);end();return H}
  let inp=null;try{inp=opts.input===undefined?null:JSON.parse(JSON.stringify(opts.input))}catch(e){R.error='the input is not plain data';done=true;resReady(false);end();return H}
  f.setAttribute('sandbox','allow-scripts');f.setAttribute('aria-hidden','true');f.tabIndex=-1;f.dataset.xtSby=id;
  f.style.cssText='position:fixed;width:0;height:0;border:0;left:-9px;top:-9px;visibility:hidden;pointer-events:none';
  ch.port1.onmessage=e=>{if(done)return;const d=e.data;if(!d||typeof d!=='object'||typeof d.t!=='string')return;beat=performance.now();if(d.t==='hb')return;
    let sz=0;try{sz=JSON.stringify(d).length}catch(x){sz=XT_SBX.MAXOUT+1}const n=performance.now();if(n-bt>1000){bt=n;bytes=0}bytes+=sz;
    if(sz>XT_SBX.MAXOUT||bytes>XT_SBX.MAXOUT){R.error='the script sent more than 1 MB in a second';fin('size');return}
    if(d.t==='ready'){ready=true;H.alive=true;busyAt=0;resReady(true)}
    else if(d.t==='evdone'){busyAt=0;H.busy=false}
    else if(d.t==='err'){R.error=String(d.v).slice(0,500);R.line=Math.max(0,(d.line|0)-XT_SBY_PRE_LINES);
      if(!R.line&&d.stack){const m=/blob:[^\s)]*?:(\d+):\d+/.exec(String(d.stack));if(m)R.line=Math.max(0,(+m[1])-XT_SBY_PRE_LINES)}if(R.line)R.line=Math.min(R.line,nl);fin(null);return}
    try{opts.onMsg&&opts.onMsg(d)}catch(x){}};
  wd=setInterval(()=>{if(done)return;const n=performance.now();
    if(n-beat>XT_SBX.DEAD){R.error='the script used too much memory or crashed its sandbox, and was stopped';fin('memory');return}
    if(!ready&&n-t0>XTSY.HLIM){R.error='the script took more than 2 seconds to start, and was stopped';fin('time');return}
    if(busyAt&&n-busyAt>XTSY.HLIM){R.error='an event handler ran for more than 2 seconds, and the script was stopped';fin('time')}},250);
  XT_SBX.stays.set(id,H);
  f.srcdoc='<!doctype html><meta http-equiv="Content-Security-Policy" content="'+XT_SBX.CSP.replace(/"/g,'&quot;')+'"><script>'+XT_SBX_FRAME+'<\/script>';
  f.addEventListener('load',()=>{if(done)return;beat=performance.now();try{f.contentWindow.postMessage({t:'xt-sbx-init',src:XT_SBY_PRE+code+'\n};',input:inp},'*',[ch.port2])}catch(e){R.error='the sandbox could not start';fin(null)}},{once:true});
  (document.body||document.documentElement).appendChild(f);return H}
/* ---- the page's side ---- */
function xtSyKey(s,head){return String((head&&head.id)||s.id).toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-+|-+$/g,'').slice(0,40)||s.id}
function xtSyAskText(need){return need.length?'This script stays running and wants to: '+need.map((k,i)=>'('+(i+1)+') '+XTSY.TXT[k]).join('; ')+'. It never gets the network, your files or the rest of the page. You can stop it any time in the Workshop, Scripts tab.':'This script stays running but asks for nothing, so it can do nothing you can see.'}
function xtSyRecount(){for(const k of XTSY.EV)XTSY.sub[k]=0;for(const r of XTSY.run.values())for(const k of r.sub)XTSY.sub[k]++}
function xtSyLog(R,k,v){R.logs.push({k,v:String(v).slice(0,300)});while(R.logs.length>40)R.logs.shift()}
function xtSyDrop(){XT_CMD.map=null;try{xtMcBarDraw()}catch(e){}}
function xtSyMsg(R,d){const al=R.allow;
  if(d.t==='log'){xtSyLog(R,['log','warn','error'].includes(d.k)?d.k:'log',d.v);return}
  if(d.t==='sub'){if(al.includes('events')&&XTSY.EV.includes(d.v)&&!R.sub.has(d.v)){R.sub.add(d.v);xtSyRecount();if(!XTSY.bpm)XTSY.bpm=S.bpm}return}
  if(d.t==='cmd'){if(!al.includes('commands')||typeof d.id!=='string'||!/^[a-z0-9][a-z0-9-]*$/i.test(d.id)||d.id.length>32)return;
    const cid='script.'+R.key+'.'+d.id.toLowerCase();if(!R.cmds.has(cid)&&R.cmds.size>=10)return;R.cmds.set(cid,String(d.label||d.id).slice(0,40));
    XT_CMD_DYN.set(cid,{id:cid,g:'script',l:R.name+': '+String(d.label||d.id).slice(0,40),run:()=>xtSyCmdRun(R,d.id)});xtSyDrop();xtSyDraw();return}
  if(d.t==='panel'){if(!al.includes('panel')||!Array.isArray(d.v))return;const n=performance.now();if(n-R.pt<250)return;R.pt=n;R.panel=d.v.slice(0,12).map(x=>String(x).slice(0,120));xtSyPanelDraw();xtSyDraw();return}
  if(d.t==='toast'){if(!al.includes('panel'))return;const n=performance.now();if(n-R.tt<2000)return;R.tt=n;toast('Script “'+R.name.slice(0,24)+'”: '+String(d.v).slice(0,120));return}
  if(d.t==='chg'){if(al.includes('project')&&R.chg.length<XTSR.APPLY)R.chg.push(d.v);return}
  if(d.t==='evdone'){R.busy=null;const slow=(+d.ms||0)>XTSY.SLOW;R.slow=slow?R.slow+1:0;
    if(R.chg.length){const chg=R.chg;R.chg=[];const plan=xtSrPlan(chg),a=xtSrApply(plan,R.name);XTSY.mute=performance.now()+700;
      for(const x of a.refused.slice(0,3))xtSyLog(R,'warn','Left out: '+x.desc+': '+x.why)}
    if(R.slow>=8){R.h.R.error='its handlers kept taking longer than '+XTSY.SLOW+' ms, and the script was stopped';R.h.stop('slow');return}
    xtSyDraw()}}
function xtSyEnd(R,r){XTSY.run.delete(R.id);for(const cid of R.cmds.keys())XT_CMD_DYN.delete(cid);xtSyRecount();xtSyDrop();xtSyPanelDraw();
  const bad=r&&r.stopped!=='user'&&(r.error||r.stopped);
  if(bad){XTSY.msg[R.id]='Stopped: '+String(r.error||r.stopped)+(r.line?' (line '+r.line+')':'')+'.';xtSrPut(R.id,{on:false});toast('Script “'+R.name.slice(0,24)+'” stopped: '+String(r.error||r.stopped).slice(0,80))}
  else if(!XTSY.msg[R.id]||/^Running|^Starting/.test(XTSY.msg[R.id]))XTSY.msg[R.id]='Stopped.';
  xtSyDraw()}
/* start a script that stays. opts.noAsk: never open the permission card (start-up). Resolves {ok, error} */
async function xtSyStart(id,opts){opts=opts||{};const s=xtSrList().find(x=>x.id===id);if(!s)return{ok:false,error:'No such script.'};
  const fail=m=>{XTSY.msg[id]=m;xtSyDraw();return{ok:false,error:m}};if(XTSY.run.has(id))return{ok:true,already:true};
  const head=xtSrHead(s.code);if(head.errs.length)return fail(head.errs[0]);if(head.runs!=='stay')return fail('This script runs once: use Run.');
  if(XTSY.run.size>=XTSY.LIM)return fail('At most '+XTSY.LIM+' scripts can stay at once. Stop one first.');
  if(typeof XT_SAFE==='object'&&XT_SAFE.on)return fail('Safe mode: scripts that stay do not start.');
  const need=head.askList,got=Array.isArray(s.ok)?s.ok:[];
  if(!need.every(k=>got.includes(k))){if(opts.noAsk)return fail('It needs your permission: press Start.');
    const a=await askChoice('“'+(head.name||s.n).slice(0,40)+'” asks for permission',xtSyAskText(need),[{label:'Not now',v:null},{label:'Allow and start',v:1,cls:'pri'}]);
    if(a!==1)return fail('Not started: no permission given.');xtSrPut(id,{ok:need.slice()})}
  if(XTSY.run.has(id))return{ok:true,already:true};
  const R={id,key:xtSyKey(s,head),name:String(head.name||s.n).slice(0,40),allow:need.slice(),cmds:new Map(),sub:new Set(),panel:[],logs:[],busy:null,slow:0,chg:[],pt:0,tt:0,h:null};
  XTSY.msg[id]='Starting…';xtSrPut(id,{on:true});XTSY.run.set(id,R);
  R.h=xtSandboxStay('return await (async function(al){\n'+String(s.code)+'\n})(al);',{input:{allow:R.allow},onMsg:d=>xtSyMsg(R,d),onEnd:r=>xtSyEnd(R,r)});
  const ok=await R.h.ready;if(ok){XTSY.msg[id]='Running.';xtSyDraw();return{ok:true}}
  return{ok:false,error:R.h.R.error||'It did not start.'}}
function xtSyStop(id,keepOn){const R=XTSY.run.get(id);if(!keepOn&&xtSrList().some(s=>s.id===id))xtSrPut(id,{on:false});if(R){XTSY.msg[id]='Stopped.';R.h.stop('user')}else xtSyDraw()}
/* send an event to every running script that listens and is not busy */
function xtSyEmit(name,extra){let n=0;for(const R of XTSY.run.values()){if(!R.sub.has(name)||R.busy||!R.h||!R.h.alive)continue;if(xtSySend(R,Object.assign({t:'ev',name},extra)))n++}return n}
function xtSySend(R,m){m.id=++XTSY.n;m.bpm=S.bpm;m.pos=typeof pos==='number'?pos:0;if(R.allow.includes('project')){try{m.input=xtSrData()}catch(e){}}R.chg=[];
  if(R.h.send(m)){R.busy=m.id;return true}return false}
function xtSyCmdRun(R,cid){if(!R.h.alive)return;if(R.busy){toast('The script “'+R.name.slice(0,24)+'” is busy. Try again in a moment.');return}xtSySend(R,{t:'run',cmd:cid,name:cid})}
function xtSyChg(){clearTimeout(XTSY.t);XTSY.t=setTimeout(()=>{if(performance.now()<XTSY.mute)return;if(S.bpm!==XTSY.bpm){XTSY.bpm=S.bpm;xtSyEmit('tempo')}xtSyEmit('change')},400)}
async function xtSyBoot(){if(XTSY.booted||CHILD)return;XTSY.booted=true;if(typeof XT_SAFE==='object'&&XT_SAFE.on)return;
  for(const s of xtSrList().filter(x=>x.on))try{await xtSyStart(s.id,{noAsk:true})}catch(e){}}
/* the panel card */
const XTSY_CSS='#xtSpn{position:fixed;right:12px;bottom:64px;z-index:60;max-width:260px;min-width:140px;padding:8px 26px 8px 10px;border-radius:10px;border:1px solid var(--tm-line,rgba(127,127,127,.35));background:var(--tm-panel,#1d1f24);color:var(--tm-ink,#e8e8e8);font-size:var(--fs1,12px);box-shadow:0 6px 24px rgba(0,0,0,.35)}#xtSpn .xtspt{color:var(--tm-mut,#999);font-size:11px;margin-top:4px}#xtSpn .xtspt:first-of-type{margin-top:0}#xtSpn button{position:absolute;top:2px;right:4px;background:none;border:0;color:var(--tm-mut,#999);cursor:pointer;font-size:16px;line-height:1}\n'+
 '#xtWs .xtsy{margin-top:6px;font-size:var(--fs1)}#xtWs .xtsy .xtsyc{display:flex;gap:6px;align-items:center;margin-top:2px}#xtWs .xtsy .xtsyc button{height:22px;font-size:11px}#xtWs .xtsy .xtsym{color:var(--tm-mut,#999)}\n';
function xtSyPanelDraw(){const L=[...XTSY.run.values()].filter(r=>r.panel.length);let el=document.getElementById('xtSpn');
  if(!L.length||XTSY.hide){if(el)el.remove();return}
  if(!XTSY.css){XTSY.css=true;const st=document.createElement('style');st.textContent=XTSY_CSS;document.head.appendChild(st)}
  if(!el){el=document.createElement('div');el.id='xtSpn';el.setAttribute('role','region');el.setAttribute('aria-label','Script panels');document.body.appendChild(el);
    el.addEventListener('click',e=>{if(e.target.closest('[data-x="close"]')){XTSY.hide=true;xtSyPanelDraw()}})}
  el.innerHTML='<button data-x="close" aria-label="Hide script panels" title="Hide (the scripts keep running; the command View: script panels brings it back)">×</button>'+L.map(r=>'<div class="xtspt">'+esc(r.name)+'</div>'+r.panel.map(x=>'<div>'+esc(x)+'</div>').join('')).join('')}
/* the Scripts tab: a card badge, a status block, the Run button turned into Start / Stop */
function xtSyBadge(s){const R=XTSY.run.get(s.id);return'<div class="xtks '+(R?'ok':'')+'">Stays: '+(R?'running':'stopped')+'</div>'}
function xtSyRep(cur){if(!cur)return'';const head=xtSrHead(cur.code);if(head.runs!=='stay'||head.errs.length)return'';const R=XTSY.run.get(cur.id),msg=XTSY.msg[cur.id]||'';
  const got=(Array.isArray(cur.ok)?cur.ok:[]).filter(k=>XTSY.ASK.includes(k));let h='<div class="xtsy"><div><b>'+(R?'Running':'Stopped')+'</b> · asks: '+(head.askList.length?esc(head.askList.join(', ')):'nothing')+' · allowed: '+(got.length?esc(got.join(', ')):'not yet')+'</div>';
  if(msg&&!/^Running\.$/.test(msg))h+='<div class="xtsym">'+esc(msg)+'</div>';
  if(R){const tb=(xtMcGet().toolbar||[]);for(const[cid,l] of R.cmds)h+='<div class="xtsyc"><code>'+esc(cid)+'</code><span class="xtsym">'+esc(l)+'</span><button data-xr="tb" data-id="'+esc(cid)+'" title="Put this command on your own toolbar, or take it off again">'+(tb.includes(cid)?'Off toolbar':'To toolbar')+'</button></div>';
    for(const l of R.logs.slice(-8))h+='<div class="xtsrl '+l.k+'">'+esc(l.v)+'</div>'}
  return h+'</div>'}
function xtSyDraw(){try{xtSrDraw(false)}catch(e){}}
function xtSyBtns(p,cur){const head=cur?xtSrHead(cur.code):null,stay=!!head&&head.runs==='stay',R=cur&&XTSY.run.get(cur.id),b=p.querySelector('[data-xr="run"]');
  if(b){b.textContent=stay?(R?'Stop script':'Start'):'Run';b.title=stay?(R?'Stop this script that stays':'Start this script and keep it running (it asks first what it may do)'):'Run it and apply the good changes as one undo step';if(stay)b.disabled=!cur}}
async function xtSyAct(a,cur){const code=xtSrText().slice(0,XTSR.LEN),was=XTSY.run.has(cur.id);xtSrPut(cur.id,{code});XTSR.dirty=false;const s=xtSrList().find(x=>x.id===cur.id),head=xtSrHead(code);
  if(a==='dry'){XTSR.last=null;XTSR.msg=head.errs.length?'The script did not pass: '+head.errs[0]:'Checked: it asks for '+(head.askList.length?head.askList.join(', '):'nothing')+'. Nothing was started.';return xtSrDraw(false)}
  if(was){xtSyStop(cur.id);XTSR.msg='Done. The script was stopped.';return xtSrDraw(false)}
  XTSR.last=null;XTSR.msg='Starting…';xtSrDraw(false);const r=await xtSyStart(s.id);XTSR.msg=r.ok?'Done. The script stays running.':'The script did not start: '+r.error;return xtSrDraw(false)}
XT_CMD_EXTRA.push({id:'view.scriptPanels',g:'view',l:'Show or hide the panels of scripts that stay',run:()=>{XTSY.hide=!XTSY.hide;xtSyPanelDraw()}});
{const _s=start;start=function(){const r=_s.apply(this,arguments);if(XTSY.sub.play)xtSyEmit('play');return r};
 const _p=stop;stop=function(){const w=play.on,r=_p.apply(this,arguments);if(w&&XTSY.sub.stop)xtSyEmit('stop');return r};
 const _c=changed;changed=function(){const r=_c.apply(this,arguments);if(XTSY.sub.change||XTSY.sub.tempo)xtSyChg();return r}}
setTimeout(()=>{try{xtSyBoot()}catch(e){}},4000);
XT_HOOKS.scriptStay={start:xtSyStart,stop:xtSyStop,emit:xtSyEmit,running:XTSY.run,boot:xtSyBoot,msg:xtSyMsg};
