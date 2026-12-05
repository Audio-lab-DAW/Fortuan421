/* ===================== WORKSHOP COMMAND CONSOLE (v0.726, task XT-DL10) =====================
   A strip at the foot of every Workshop tab: each command that ran (by key, palette, toolbar, macro, lesson or this box) with its id, so a click
   on a button teaches its name. One line per command, newest last; a box runs a command by id (or by its old id). Clear empties it.
   Reads XT_CMD_LOG (the one door, runCommand); keys of the shortcut list are noted by xtCnNote. Draws only while the Workshop is open. */
const XTCN={sel:-1,css:false};
function xtCnTime(t){const d=new Date(t),p=n=>String(n).padStart(2,'0');return p(d.getHours())+':'+p(d.getMinutes())+':'+p(d.getSeconds())}
function xtCnNote(a,src){/* a shortcut-list entry that a key ran outside runCommand */
  const cid=(typeof xtCommandId==='function'&&a&&xtCommandId(a.id))||(a&&a.id)||'?';XT_CMD_LOG.push({id:cid,t:Date.now(),src:src||'key',ok:true});
  while(XT_CMD_LOG.length>xtV('workshop.consoleLines',50))XT_CMD_LOG.shift();xtCnPing()}
function xtCnPing(){if(XTCN.raf||!XT_WS.el||XT_WS.el.hidden)return;XTCN.raf=requestAnimationFrame(()=>{XTCN.raf=0;xtCnDraw()})}
function xtCnWhy(e){return e.ok?'':e.why==='unknown'?'no such command':e.why==='gesture'?'needs the mouse, so it cannot run from here':'it failed (see the browser console)'}
function xtCnDraw(){const w=XT_WS.el;if(!w)return;const p=w.querySelector('.xtcn');if(!p)return;const open=UI.xtCn!==false;p.classList.toggle('shut',!open);
  const tg=p.querySelector('.xtcnt');tg.setAttribute('aria-expanded',open);tg.querySelector('i').textContent=XT_CMD_LOG.length?'('+XT_CMD_LOG.length+')':'';
  if(!open)return;const L=p.querySelector('.xtcnl'),M=xtCommands();
  L.innerHTML=XT_CMD_LOG.length?XT_CMD_LOG.map((e,i)=>{const c=M.get(e.id);return `<div class="xtcnr${e.ok?'':' bad'}" data-i="${i}" role="listitem" title="Click to put the id in the box"><time>${xtCnTime(e.t)}</time><b>${esc(e.id)}</b><span>${esc(c?c.name:'')}</span><em>${esc(e.src||'')}</em>${e.ok?'':'<u>'+esc(xtCnWhy(e))+'</u>'}</div>`}).join(''):'<div class="xtcne">Nothing has run yet. Press a key, use the palette or run a command below: its id appears here.</div>';
  L.scrollTop=L.scrollHeight}
function xtCnRun(txt){txt=String(txt||'').trim();if(!txt)return null;const ok=runCommand(txt,'console');return ok}
function xtCnMount(){const w=XT_WS.el;if(!w)return;const wb=w.querySelector('.xtwb');if(!wb||wb.querySelector('.xtcn'))return;
  if(!XTCN.css){XTCN.css=true;const st=document.createElement('style');st.textContent=XTCN_CSS;document.head.appendChild(st)}
  const p=document.createElement('div');p.className='xtcn';p.setAttribute('role','region');p.setAttribute('aria-label','Command console');
  p.innerHTML=`<div class="xtcnh"><button class="xtcnt" aria-expanded="true" title="Show or hide the list of commands that ran">Command console <i></i></button><span class="xtcnm"></span>
    <input type="text" class="xtcni" list="xtcnd" placeholder="Run a command by id, e.g. transport.play" aria-label="Run a command by id" spellcheck="false" autocomplete="off" title="Type an id and press Enter. Ids are in the Commands tab">
    <datalist id="xtcnd"></datalist><button class="xtcnx" title="Run the command in the box">Run</button><button class="xtcnc" title="Empty the list">Clear</button></div><div class="xtcnl" role="list" aria-live="off"></div>`;
  wb.appendChild(p);
  const inp=p.querySelector('.xtcni'),msg=p.querySelector('.xtcnm');
  const run=()=>{const v=inp.value.trim();if(!v)return;const ok=xtCnRun(v);const cid=xtCommandId(v);msg.textContent=ok?'Ran '+cid+'.':cid?'It did not run: '+xtCnWhy(XT_CMD_LOG[XT_CMD_LOG.length-1]||{})+'.':'No command has the id “'+v+'”.';msg.classList.toggle('bad',!ok);if(ok)inp.value='';xtCnDraw()};
  inp.addEventListener('keydown',e=>{e.stopPropagation();if(e.key==='Enter'){e.preventDefault();run()}});
  inp.addEventListener('focus',()=>{const dl=p.querySelector('datalist');if(!dl.firstChild){dl.innerHTML=[...xtCommands().keys()].sort().map(k=>`<option value="${esc(k)}">`).join('')}});
  p.querySelector('.xtcnx').addEventListener('click',run);
  p.querySelector('.xtcnc').addEventListener('click',()=>{XT_CMD_LOG.length=0;msg.textContent='';xtCnDraw()});
  p.querySelector('.xtcnt').addEventListener('click',()=>{UI.xtCn=UI.xtCn===false;saveUI();xtCnDraw()});
  p.querySelector('.xtcnl').addEventListener('click',e=>{const r=e.target.closest('.xtcnr');if(!r)return;const x=XT_CMD_LOG[+r.dataset.i];if(x){inp.value=x.id;inp.focus()}});
  xtCnDraw()}
const XTCN_CSS='#xtWs .xtcn{order:99;flex:0 0 auto;display:flex;flex-direction:column;border-top:1px solid var(--tm-hair,rgba(255,255,255,.1));background:rgba(0,0,0,.18);max-height:38%}\n'+
'#xtWs .xtcnh{display:flex;align-items:center;gap:6px;padding:5px 12px;flex-wrap:wrap}#xtWs .xtcnt{font:var(--fw6) var(--fs1) var(--ffu);background:none;border:0;color:var(--ink);padding:2px 4px;cursor:pointer}#xtWs .xtcnt i{font-style:normal;color:var(--mut);font-weight:400}\n'+
'#xtWs .xtcnm{flex:1 1 120px;min-width:0;font-size:var(--fs1);color:var(--mut)}#xtWs .xtcnm.bad{color:#ff8c8c}#xtWs .xtcni{flex:1 1 220px;min-width:0;height:24px;padding:0 8px;border-radius:7px;font:var(--fs1) var(--fft)}#xtWs .xtcnh button:not(.xtcnt){font-size:var(--fs1);padding:3px 10px}\n'+
'#xtWs .xtcn.shut .xtcnl{display:none}#xtWs .xtcnl{overflow:auto;min-height:0;max-height:120px;padding:0 12px 6px;font:11px/1.5 var(--fft)}\n'+
'#xtWs .xtcnr{display:grid;grid-template-columns:62px minmax(0,auto) minmax(0,1fr) auto auto;gap:0 10px;cursor:pointer;color:var(--mut)}#xtWs .xtcnr:hover{background:rgba(255,255,255,.05)}#xtWs .xtcnr b{color:var(--ink);font-weight:500}#xtWs .xtcnr span,#xtWs .xtcnr em{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}#xtWs .xtcnr em{font-style:normal}#xtWs .xtcnr u{text-decoration:none;color:#ff8c8c}\n'+
'#xtWs .xtcne{color:var(--mut);padding:2px 0}@container (max-width:620px){#xtWs .xtcnr span{display:none}#xtWs .xtcnr{grid-template-columns:62px minmax(0,1fr) auto auto}}';
(()=>{const o=xtWsOpen;xtWsOpen=function(q){const w=o.apply(this,arguments);try{xtCnMount();xtCnDraw()}catch(e){console.error(e)}return w}})();
XT_HOOKS.console={mount:xtCnMount,draw:xtCnDraw,run:xtCnRun,note:xtCnNote,log:()=>XT_CMD_LOG.slice()};
