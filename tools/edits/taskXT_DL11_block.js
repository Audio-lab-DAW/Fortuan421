/* ===================== CSS SNIPPETS (v0.728, task XT-DL11) =====================
   Small stylesheets of the user, each with its own switch (UI.xtCss = [{id,n,css,on,why}], at most 12, 30000 characters each).
   Guard rails: every rule is rewritten to start with "body " (so it reaches only this window), every declaration gets !important and all
   snippets sit in one cascade layer, which makes them win over the app's own rules (important declarations in a layer beat unlayered ones);
   @import, @font-face, other at-rules, url(), image-set(), expression(), position: fixed, behavior and -moz-binding are left out and listed.
   Named parts that stay: .al-strip, .al-track, .al-device, .al-panel, .al-meter (rewritten to the app's classes below), [al="control.id"]
   (the control ids of DL1) and the --tm-* colour variables on :root. After applying, each snippet is tried alone: if a control that was
   visible without it (Play, Stop, Record, Tempo, the Workshop tabs) is hidden, off the window or smaller than 4 px, the snippet is switched
   off with a sentence. Safe mode ignores all of it (UI.xtCss is in XT_SAFE.K). Nothing runs while idle: one <style> only when a snippet is on. */
const XTSN={MAX:12,LEN:30000,sel:null,msg:'',dirty:false,css:false,
  PART:[['.al-strip','.mx'],['.al-track','.hdr'],['.al-device','.dev'],['.al-panel','.fw'],['.al-meter',':is(.vm,canvas.mxv)'],['.al-clip','.al-clip-none']],
  PROT:['transport.play','transport.stop','transport.record','transport.tempo'],PROTX:['#xtWs .xttabs button'],
  EX:[['Larger channel names','/* the name above each mixer channel */\n.al-strip .mxn { font-size: 13px; font-weight: 600; }\n'],
      ['Warmer accent colour','/* the colour variables of the theme format */\n:root { --tm-accent: #ff9a3c; }\n'],
      ['Quieter meters','.al-meter { opacity: .55; }\n'],
      ['A control by its id','/* [al="..."] is a control id from the Workshop (Controls tab) */\n[al="transport.metronome"] { outline: 1px solid var(--tm-accent); }\n']]};
function xtSnList(){return Array.isArray(UI.xtCss)?UI.xtCss:[]}
function xtSnSplit(s,ch){const o=[];let d=0,q='',cur='';for(let i=0;i<s.length;i++){const c=s[i];if(q){cur+=c;if(c==='\\'){cur+=s[++i]||''}else if(c===q)q='';continue}
  if(c==='"'||c==="'"){q=c;cur+=c;continue}if(c==='('||c==='[')d++;else if(c===')'||c===']')d--;if(c===ch&&d<=0){o.push(cur);cur='';continue}cur+=c}o.push(cur);return o}
function xtSnSel(s){s=s.trim();if(!s||s.length>300||/[{}@;]/.test(s))return null;
  for(const [a,b] of XTSN.PART)s=s.split(a).join(b);s=s.replace(/\[\s*al\s*([~|^$*]?=)/g,'[data-al$1');
  if(/^(:root|html|body)(?![\w-])/.test(s))s=s.replace(/^(:root|html|body)/,'body');else s='body '+s;return s}
/* one declaration: the cleaned text, or null with a reason in L */
function xtSnDecl(d,L){const i=d.indexOf(':');if(i<1)return null;const p=d.slice(0,i).trim().toLowerCase();let v=d.slice(i+1).trim().replace(/\s*!important\s*$/i,'');if(!v||!/^[-\w]+$/.test(p))return null;
  if(p==='behavior'||p==='-moz-binding'){L.add(p+' left out');return null}
  if(/url\s*\(|image-set\s*\(|expression\s*\(|javascript:|@import|\\[0-9a-f]/i.test(v)){L.add('a value with url(), image-set() or an escape in “'+p+'” left out (no files, no network)');return null}
  if(p==='position'&&/^fixed$/i.test(v)){L.add('position: fixed left out');return null}
  return p+':'+v+' !important'}
function xtSnBody(b,L){const o=[];for(const d of xtSnSplit(b,';')){if(!d.trim())continue;const r=xtSnDecl(d,L);if(r)o.push(r)}return o.join(';')}
function xtSnWalk(src,dep,out,L,K){let i=0;const n=src.length;
  while(i<n){let j=i,d=0,q='';for(;j<n;j++){const c=src[j];if(q){if(c==='\\')j++;else if(c===q)q='';continue}if(c==='"'||c==="'"){q=c;continue}if(c==='('||c==='[')d++;else if(c===')'||c===']')d--;else if(d<=0&&(c==='{'||c===';'))break}
    const pre=src.slice(i,j).trim();if(j>=n){if(pre)L.add('text after the last rule was left out');break}
    if(src[j]===';'){if(pre)L.add((pre.match(/^@[\w-]+/)||['A statement'])[0]+' left out'+(/^@import/i.test(pre)?' (no files, no network)':''));i=j+1;continue}
    let e=j+1,dd=1;q='';for(;e<n;e++){const c=src[e];if(q){if(c==='\\')e++;else if(c===q)q='';continue}if(c==='"'||c==="'"){q=c;continue}if(c==='{')dd++;else if(c==='}'&&--dd===0)break}
    const body=src.slice(j+1,e);i=e+1;if(!pre)continue;
    if(pre[0]==='@'){const nm=(pre.match(/^@([\w-]+)/)||[])[1].toLowerCase();
      if((nm==='media'||nm==='supports')&&dep<3&&!/url\s*\(/i.test(pre)){const inner=[];xtSnWalk(body,dep+1,inner,L,K);if(inner.length)out.push('@'+nm+pre.slice(nm.length+1).replace(/\s+/g,' ')+'{'+inner.join('')+'}')}
      else if(/^(-\w+-)?keyframes$/.test(nm)){const fr=[];for(const m of body.matchAll(/([^{}]+)\{([^{}]*)\}/g)){const t=xtSnBody(m[2],L);if(t&&/^[\d.%,\sa-z]+$/i.test(m[1]))fr.push(m[1].trim()+'{'+t+'}')}if(fr.length)out.push('@'+nm+' '+pre.slice(nm.length+1).trim().replace(/[^\w-]/g,'')+'{'+fr.join('')+'}')}
      else L.add('@'+nm+' left out'+(nm==='font-face'||nm==='import'?' (no files, no network)':' (not allowed in a snippet)'));continue}
    const sels=[];for(const s of xtSnSplit(pre,',')){const r=xtSnSel(s);if(r)sels.push(r);else if(s.trim())L.add('a selector that is too long or has odd characters left out')}
    const t=xtSnBody(body,L);if(sels.length&&t){out.push(sels.join(',')+'{'+t+'}');for(const s of sels)K.push(s)}else if(sels.length&&body.trim())L.add('a rule with nothing usable in it left out')}}
function xtSnClean(text){text=String(text||'').slice(0,XTSN.LEN).replace(/\/\*[\s\S]*?\*\//g,'');const out=[],L=new Set(),K=[];try{xtSnWalk(text,0,out,L,K)}catch(e){L.add('the text could not be read')}
  return{css:out.join('\n'),rules:out.length,sels:K,left:[...L]}}
/* the controls that must stay usable: [label, element] for those visible now */
function xtSnProt(){const o=[];const ok=e=>{if(!e)return false;const r=e.getBoundingClientRect(),c=getComputedStyle(e);return r.width>=4&&r.height>=4&&c.visibility!=='hidden'&&c.display!=='none'&&+c.opacity>.05&&r.right>0&&r.bottom>0&&r.left<innerWidth&&r.top<innerHeight};
  for(const id of XTSN.PROT){const c=XTCI.get(id),e=c&&document.querySelector(c[1]);if(e)o.push([id,e,ok])}
  for(const s of XTSN.PROTX){for(const e of document.querySelectorAll(s))o.push([s,e,ok])}return o}
function xtSnSet(css,chk){let st=document.getElementById('xtSnSt');if(!css){if(st)st.remove();return}if(!st){st=document.createElement('style');st.id='xtSnSt';document.head.appendChild(st)}st.textContent='@layer xtsnip{'+(chk?'body *,body *::before,body *::after{transition:none!important;animation:none!important}\n':'')+css+'}'}
/* applies every snippet that is on; switches off the ones that hide a protected control. Returns the list of switched-off names. */
function xtSnApply(){const L=xtSnList(),off=[];if(XT_SAFE.on){xtSnSet('');return off}const on=L.filter(s=>s.on);if(!on.length){xtSnSet('');return off}
  xtSnSet('x{}',true);const base=xtSnProt().filter(x=>x[2](x[1])).map(x=>x[1]);
  if(base.length){for(const s of on){const c=xtSnClean(s.css);xtSnSet(c.css,true);const bad=base.find(e=>!e.isConnected||!xtSnProt0(e));if(bad){s.on=false;s.why='Switched off: it hides or shrinks the '+xtSnName(bad)+'.';off.push(s.n)}else s.why=''}}
  xtSnSet(L.filter(s=>s.on).map(s=>xtSnClean(s.css).css).join('\n'));if(off.length)saveUI();return off}
function xtSnProt0(e){const r=e.getBoundingClientRect(),c=getComputedStyle(e);return r.width>=4&&r.height>=4&&c.visibility!=='hidden'&&c.display!=='none'&&+c.opacity>.05&&r.right>0&&r.bottom>0&&r.left<innerWidth&&r.top<innerHeight}
function xtSnName(e){const a=e.dataset&&e.dataset.al,c=a&&XTCI.get(a);if(c)return c[2];if(e.closest&&e.closest('#xtWs'))return 'Workshop tabs';return e.id?('#'+e.id+' control'):'control'}
/* selectors that match nothing on this page right now (up to 60 tried) */
function xtSnMiss(sels){let n=0;for(const s of sels.slice(0,60)){try{if(!document.querySelector(s.replace(/::?[\w-]+(\([^)]*\))?$/,'')||'body'))n++}catch(e){}}return n}
function xtSnNew(name,css){const L=xtSnList().slice();if(L.length>=XTSN.MAX){XTSN.msg='At most '+XTSN.MAX+' snippets. Delete one first.';return null}
  const id='s'+Date.now().toString(36)+Math.floor(Math.random()*36).toString(36);L.push({id,n:String(name||'Snippet').trim().slice(0,40)||'Snippet',css:String(css||'').slice(0,XTSN.LEN),on:false,why:''});UI.xtCss=L;saveUI();return id}
function xtSnPut(id,patch){const L=xtSnList().map(s=>s.id===id?Object.assign({},s,patch):s);UI.xtCss=L;saveUI();return xtSnApply()}
function xtSnDel(id){UI.xtCss=xtSnList().filter(s=>s.id!==id);if(!UI.xtCss.length)delete UI.xtCss;saveUI();xtSnApply()}
function xtSnMount(){const w=XT_WS.el;if(!w||w.querySelector('.xtsn'))return;xtChgMount();
  if(!XTSN.css){XTSN.css=true;const st=document.createElement('style');st.textContent=XTSN_CSS;document.head.appendChild(st)}
  const tabs=w.querySelector('.xttabs'),b=document.createElement('button');b.setAttribute('role','tab');b.setAttribute('aria-selected','false');b.dataset.xt='sn';b.textContent='Snippets';
  b.title='Small stylesheets of your own, each with its own switch';b.addEventListener('click',()=>xtChgTab('sn'));tabs.appendChild(b);
  const p=document.createElement('div');p.className='xtsn';p.setAttribute('role','tabpanel');p.setAttribute('aria-label','Snippets');w.querySelector('.xtwb').appendChild(p);
  p.innerHTML=`<div class="xtcbar"><span>Advanced: your own CSS. Rules reach only this window and win over the app's; files, @import and position: fixed are left out. Name parts: .al-strip, .al-track, .al-device, .al-panel, .al-meter, [al="control.id"], --tm-* colours.</span>
    <button data-xs="new" class="pri" title="Start an empty snippet">New snippet</button><select class="xtsnex" aria-label="Add an example snippet" title="Add one of the examples"><option value="">Add an example…</option>${XTSN.EX.map((x,i)=>`<option value="${i}">${esc(x[0])}</option>`).join('')}</select></div>
    <div class="xtkmain"><div class="xtkl xtsnl" role="list" aria-label="Snippets"></div><div class="xtkr"><div class="xtfh xtsnh">Choose or add a snippet</div><textarea class="xtkta xtsnta" spellcheck="false" aria-label="The snippet's CSS" placeholder="/* CSS here */"></textarea>
    <div class="xtsnrep" role="status" aria-live="polite"></div><div class="xtkmsg" role="status"></div><div class="xtkb"><button data-xs="save" class="pri" title="Check the text, keep what is allowed and use it if the switch is on">Save</button><button data-xs="ren" title="Rename it">Rename…</button><button data-xs="del" title="Delete this snippet">Delete</button></div></div></div>`;
  p.addEventListener('click',e=>{const k=e.target.closest('[data-xs]');if(k)xtSnAct(k.dataset.xs,k.dataset.id)});
  p.querySelector('.xtsnex').addEventListener('change',e=>{const i=e.target.value;e.target.value='';if(i==='')return;const x=XTSN.EX[+i],id=xtSnNew(x[0],x[1]);if(id){XTSN.sel=id;XTSN.msg='Example added, switched off. Press its switch to use it.'}xtSnDraw(true)});
  p.querySelector('.xtsnta').addEventListener('input',()=>{XTSN.dirty=true;xtSnRep(xtSnClean(p.querySelector('.xtsnta').value),true)})}
async function xtSnAct(a,id){const L=xtSnList(),cur=L.find(s=>s.id===(id||XTSN.sel));const p=XT_WS.el.querySelector('.xtsn');
  if(a==='new'){const t=await askText('Name of the new snippet','');if(t===null||t===undefined)return;const n=xtSnNew(t||'Snippet','/* CSS here */\n');if(n)XTSN.sel=n;return xtSnDraw(true)}
  if(a==='sel'){XTSN.sel=id;XTSN.msg='';return xtSnDraw(true)}
  if(!cur)return;
  if(a==='tog'){const turnOn=!cur.on;const off=xtSnPut(cur.id,{on:turnOn,why:''});const c=xtSnList().find(s=>s.id===cur.id);XTSN.msg=turnOn?(c&&c.on?'Switched on.':(c&&c.why)||'Not switched on.'):'Switched off.';return xtSnDraw(false)}
  if(a==='save'){const t=p.querySelector('.xtsnta').value;XTSN.dirty=false;const c=xtSnClean(t);xtSnPut(cur.id,{css:t.slice(0,XTSN.LEN)});const n=xtSnList().find(s=>s.id===cur.id);XTSN.msg='Saved. '+c.rules+' rule'+(c.rules===1?'':'s')+(c.left.length?', '+c.left.length+' thing'+(c.left.length>1?'s':'')+' left out (see below)':'')+'.'+(n&&n.why?' '+n.why:'');return xtSnDraw(true)}
  if(a==='ren'){const t=await askText('New name',cur.n);if(t&&t.trim())xtSnPut(cur.id,{n:t.trim().slice(0,40)});return xtSnDraw(false)}
  if(a==='del'){const r=await askChoice('Delete the snippet “'+cur.n+'”?','Its text is gone for good.',[{label:'Cancel',v:null},{label:'Delete',v:1,cls:'dng pri'}]);if(r===1){xtSnDel(cur.id);if(XTSN.sel===cur.id)XTSN.sel=null;XTSN.msg='Snippet deleted.'}return xtSnDraw(true)}}
function xtSnRep(c,live){const w=XT_WS.el,r=w&&w.querySelector('.xtsnrep');if(!r)return;
  const m=live?0:xtSnMiss(c.sels);r.innerHTML=`<b>${c.rules} rule${c.rules===1?'':'s'} will be used</b>`+(c.left.length?'<ul>'+c.left.map(x=>'<li>Left out: '+esc(x)+'</li>').join('')+'</ul>':'')+(!live&&m?`<div class="xtsnmi">${m} selector${m===1?'':'s'} match nothing on screen right now (the part may be closed, or the name is wrong).</div>`:'')}
function xtSnDraw(full){const w=XT_WS.el;if(!w||w.hidden)return;const p=w.querySelector('.xtsn');if(!p)return;const L=xtSnList();if(!L.find(s=>s.id===XTSN.sel))XTSN.sel=L.length?L[0].id:null;
  p.querySelector('.xtsnl').innerHTML=L.length?L.map(s=>{const c=xtSnClean(s.css);return`<div class="xtkcard xtsc${s.id===XTSN.sel?' open':''}" role="listitem"><div class="xtkh"><b>${esc(s.n)}</b><code>${c.rules} rule${c.rules===1?'':'s'}</code></div>`+
    (s.why?`<div class="xtks bad">${esc(s.why)}</div>`:'')+`<div class="xtkb"><button data-xs="tog" data-id="${esc(s.id)}" class="xtsnsw${s.on?' on':''}" role="switch" aria-checked="${!!s.on}" title="Use or stop using this snippet">${s.on?'On':'Off'}</button><button data-xs="sel" data-id="${esc(s.id)}" title="Show its text">${s.id===XTSN.sel?'Showing':'Edit'}</button></div></div>`}).join(''):'<div class="xtkno">No snippets yet. Press New snippet, or add an example from the list.</div>';
  const cur=L.find(s=>s.id===XTSN.sel),ta=p.querySelector('.xtsnta');p.querySelector('.xtsnh').textContent=cur?'Snippet: '+cur.n:'Choose or add a snippet';ta.disabled=!cur;
  if(full||!XTSN.dirty)ta.value=cur?cur.css:'';xtSnRep(xtSnClean(ta.value),false);const m=p.querySelector('.xtkmsg');m.textContent=XTSN.msg;m.className='xtkmsg '+(/^Saved|^Switched on|^Switched off|^Example|^Snippet/.test(XTSN.msg)?'ok':XTSN.msg?'no':'')}
const XTSN_CSS='#xtWs .xtsn{display:none}#xtWs .xtwb.xtsnon>.xtfirst,#xtWs .xtwb.xtsnon>.xtbar,#xtWs .xtwb.xtsnon>.xtmain,#xtWs .xtwb.xtsnon>.xtchg,#xtWs .xtwb.xtsnon>.xtctl,#xtWs .xtwb.xtsnon>.xtmc,#xtWs .xtwb.xtsnon>.xtmk{display:none!important}\n'+
'#xtWs .xtwb.xtsnon>.xtsn{display:flex;flex:1;min-height:0;flex-direction:column}#xtWs .xtsnex{height:26px;font-size:var(--fs1)}#xtWs .xtsnsw{min-width:48px}#xtWs .xtsnsw.on{background:var(--tm-accent,#5b9dff);color:#fff}\n'+
'#xtWs .xtsnrep{font-size:var(--fs1);color:var(--mut);max-height:90px;overflow:auto}#xtWs .xtsnrep ul{margin:2px 0 0;padding-left:16px}#xtWs .xtsnmi{margin-top:2px}#xtWs .xtsc.open{border-color:var(--tm-accent,#5b9dff)}';
{const _t=xtChgTab;xtChgTab=function(t){const w=XT_WS.el;if(t!=='sn'){const wb=w&&w.querySelector('.xtwb');if(wb)wb.classList.remove('xtsnon');return _t.apply(this,arguments)}
  if(!w)return;xtSnMount();XT_SFM.tab='sn';const wb=w.querySelector('.xtwb');wb.classList.remove('xtchgon','xtctlon','xtmcon','xtmkon');wb.classList.add('xtsnon');if(typeof XT_PK==='object'&&XT_PK.on)xtPkStop();
  for(const b of w.querySelectorAll('.xttabs [data-xt]')){const on=b.dataset.xt==='sn';b.classList.toggle('on',on);b.setAttribute('aria-selected',on)}xtSnDraw(true)}}
function xtSnOpen(){const w=xtWsOpen();xtChgTab('sn');return w}
XT_CMD_EXTRA.push({id:'view.snippetsTab',g:'view',l:'Workshop: my CSS snippets',run:()=>xtSnOpen()});
XT_SAFE.K.push('xtCss');if(XT_SAFE.on)delete UI.xtCss;
setTimeout(()=>{try{if(xtSnList().some(s=>s.on))xtSnApply()}catch(e){console.error(e)}},900);
XT_HOOKS.snippets={clean:xtSnClean,apply:xtSnApply,list:xtSnList,open:xtSnOpen,add:xtSnNew,put:xtSnPut};
