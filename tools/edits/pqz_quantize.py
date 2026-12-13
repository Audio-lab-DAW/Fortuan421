# task PQZ (Ilja, 13 Dec 2026): Quantize in the piano roll. A Quantize button + panel (grid, strength, swing, starts / ends / lengths,
# live preview, one undo step, Q / Shift+Q), right-click-drag selects notes with a box, right-click opens the notes' menu.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PQZ' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)

# 1. right button: a box selection instead of erasing (the Delete tool still erases with both buttons)
rep("if(e.button===2||PR.tool==='delete'){pushUndo();if(n)c.notes=c.notes.filter(q=>q!==n);pd={k:'erase'};dirty=true;return}",
    "if(e.button===2&&PR.tool!=='delete'){/* task PQZ: right-drag = box selection, right-click = the notes' menu */pd={k:'rect',x0:x,y0:y,x1:x,y1:y,keep:new Set(e.shiftKey?c.notes.filter(q=>q.sel):[]),rc:1,n};dirty=true;return}\n"
    "  if(e.button===2||PR.tool==='delete'){pushUndo();if(n)c.notes=c.notes.filter(q=>q!==n);pd={k:'erase'};dirty=true;return}")
rep("if(pd.k==='rect'){pd.x1=x;pd.y1=y;const a1=",
    "if(pd.k==='rect'){if(pd.rc&&!pd.mv){if(Math.abs(x-pd.x0)<4&&Math.abs(y-pd.y0)<4)return;pd.mv=1}pd.x1=x;pd.y1=y;const a1=")
rep("  if(pd){const o=prClip();\n    if(o&&pd.k==='slice')",
    "  if(pd&&pd.k==='rect'&&pd.rc){const m=pd;pd=null;dirty=true;if(!m.mv)pqzMenu(e,m.n);return}/* task PQZ */\n"
    "  if(pd){const o=prClip();\n    if(o&&pd.k==='slice')")

# 2. keys: Q quantizes with the panel's settings, Shift+Q opens the panel
rep("  if(!mod&&!e.shiftKey&&PRKEYS[k.toLowerCase()]&&",
    "  if(!mod&&!e.altKey&&k.toLowerCase()==='q'){e.preventDefault();e.shiftKey?pqzOpen():pqzApply();return true}/* task PQZ */\n"
    "  if(!mod&&!e.shiftKey&&PRKEYS[k.toLowerCase()]&&")

# 3. the panel is a tab of the Feel panel
rep("""if(FEEL.tab==='groove'){B.innerHTML=`<div class="gpool">""",
    """if(FEEL.tab==='quant'){B.innerHTML=pqzHTML()}
  else if(FEEL.tab==='groove'){B.innerHTML=`<div class="gpool">""")
rep("""<div class="fh"><div class="seg"><button data-ft="groove">""",
    """<div class="fh"><div class="seg"><button data-ft="quant">${PRICO.snap} Quantize</button><button data-ft="groove">""")
rep("let P=$('#feelP');if(P){feelCancel();P.remove();", "let P=$('#feelP');if(P){feelCancel();pqzRestore();P.remove();")
rep("P.addEventListener('click',e=>{const t=e.target.closest('[data-ft]');if(t){feelCancel();", "pqzBind(P);P.addEventListener('click',e=>{const t=e.target.closest('[data-ft]');if(t){feelCancel();")
rep("function closePR(){prevOff();", "function closePR(){try{pqzRestore()}catch(e){}prevOff();")
rep(" '[data-fm=timing]':'Timing|",
    " '#prQz':'Quantize (Q)|Pulls notes onto the grid. Click for the settings: grid, strength, swing, and whether starts, ends or lengths move. Q quantizes the selected notes (or all), Shift+Q opens the settings. Right-drag in the notes selects with a box, right-click opens the notes\\' menu.',\n"
    " '[data-fm=timing]':'Timing|")

BLOCK=r"""
/* ===== task PQZ (Ilja, 13 Dec 2026): Quantize in the piano roll. One settings object (UI.pqz) used by the Quantize tab of the Feel panel,
   the Q key and the notes' right-click menu. Works on the selected notes, or on all notes when none is selected. The panel previews live
   without an undo step; Quantize restores, takes ONE undo step and applies. Nothing runs unless the user acts (no loop, no timer). ===== */
const PQZ={pv:null,o:Object.assign({g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false},UI.pqz||{})};
function pqzGrid(){const O=PQZ.o;return O.g?O.g*(O.mod==='t'?2/3:O.mod==='d'?1.5:1):(PR.snap||.25)}
function pqzName(){const O=PQZ.o;if(!O.g){const q=PR.snap||.25,f=SNAPS.find(x=>Math.abs(x[1]-q)<1e-6);return f?f[0].replace(' (beat)',''):'1/16'}return'1/'+Math.round(4/O.g)+(O.mod==='t'?' triplet':O.mod==='d'?' dotted':'')}
function pqzNear(x,g,sw){const off=(sw/50-1)*g;if(off<1e-9)return Math.round(x/g)*g;const m=Math.floor(x/(2*g)+1e-9)*2*g;let best=m,bd=Math.abs(x-m);for(const t of[m+g+off,m+2*g]){const d=Math.abs(x-t);if(d<bd){bd=d;best=t}}return best}
function pqzTargets(){const o=prClip();if(!o)return null;const sel=o.c.notes.filter(n=>n.sel);return{o,ns:sel.length?sel:o.c.notes,some:sel.length>0}}
function pqzRestore(){const P=PQZ.pv;if(!P)return;for(const[n,q] of P.m){n.s=q.s;n.l=q.l}PQZ.pv=null;dirty=true}
function pqzDo(ns){const O=PQZ.o,g=pqzGrid(),k=O.str/100,mn=1/64;for(const n of ns){
    if(O.st)n.s=Math.max(0,n.s+(pqzNear(n.s,g,O.sw)-n.s)*k);
    if(O.ln)n.l=Math.max(mn,n.l+(Math.max(g,Math.round(n.l/g)*g)-n.l)*k);
    if(O.en){const e=n.s+n.l;let t=pqzNear(e,g,O.sw);if(t<=n.s+1e-6)t+=g;n.l=Math.max(mn,n.l+(t-e)*k)}}}
function pqzPreview(){pqzRestore();const T=pqzTargets();if(!T||!T.ns.length)return;PQZ.pv={m:new Map(T.ns.map(n=>[n,{s:n.s,l:n.l}]))};pqzDo(T.ns);dirty=true}
function pqzApply(grid){pqzRestore();const T=pqzTargets();if(!T){toast('Open a MIDI clip first.');return}if(!T.ns.length){toast('There are no notes to quantize.');return}
  const O=PQZ.o,was=[O.g,O.mod];if(grid){O.g=grid[0];O.mod=grid[1]}pushUndo();pqzDo(T.ns);const nm=pqzName();if(grid){O.g=was[0];O.mod=was[1]}fitClip(T.o.c);changed(false);dirty=true;
  toast('Quantized '+(T.some?T.ns.length+' selected note'+(T.ns.length===1?'':'s'):'all '+T.ns.length+' notes')+' to '+nm+(O.str<100?' at '+O.str+'%':'')+(O.sw>50?', swing '+O.sw+'%':'')+'.');if($('#feelP')&&FEEL.tab==='quant')feelDraw()}
function pqzStat(T){const g=pqzGrid(),O=PQZ.o;let off=0,far=0;for(const n of T.ns){const q=PQZ.pv&&PQZ.pv.m.get(n),s0=q?q.s:n.s,d=Math.abs(pqzNear(s0,g,O.sw)-s0);if(d>1e-4){off++;far=Math.max(far,d)}}return{off,ms:Math.round(far*60000/S.bpm)}}
function pqzHTML(){const O=PQZ.o,T=pqzTargets(),cnt=T?T.ns.length:0,tgt=T?(T.some?cnt+' selected note'+(cnt===1?'':'s'):'all '+cnt+' notes in the clip'):'no clip open',st=T&&cnt?pqzStat(T):null;
  const sl=(k,l,mn,mx,v,ic,tip)=>`<label class="fsl" title="${tip}"><span>${ic}${l}</span><input type="range" data-pq="${k}" min="${mn}" max="${mx}" value="${v}"><output>${v}%</output></label>`,ck=(k,l,tip)=>`<label class="chk" title="${tip}"><input type="checkbox" data-pq="${k}"${O[k]?' checked':''}> ${l}</label>`;
  return`<div class="seg fsg pqg">${[[0,'Snap'],[1,'1/4'],[.5,'1/8'],[.25,'1/16'],[.125,'1/32'],[.0625,'1/64']].map(([g,l])=>`<button data-pqg="${g}" class="${O.g===g?'on':''}"${g?'':` title="Follows the piano roll's Snap setting (now ${esc(pqzName())})"`}>${l}</button>`).join('')}</div>
    <div class="seg fsg">${[['s','Straight'],['t','Triplet'],['d','Dotted']].map(([m,l])=>`<button data-pqm="${m}" class="${O.g&&O.mod===m?'on':''}"${O.g?'':' disabled'}>${l}</button>`).join('')}</div>
    ${sl('str','Strength',0,100,O.str,FIC.push,'100% puts notes exactly on the grid; less moves them only part of the way and keeps some of the feel')}${sl('sw','Swing',50,75,O.sw,FIC.clk,'50% is straight. Higher delays every second grid step; 67% is a triplet shuffle')}
    <div class="pqck">${ck('st','Starts','Move note starts to the grid; the length stays')}${ck('en','Ends','Move note ends to the grid')}${ck('ln','Lengths','Round note lengths to whole grid steps')}</div>
    <div class="fact"><small>Applies to ${tgt}${st?' · '+(st.off?st.off+' off the '+esc(pqzName())+' grid, furthest '+st.ms+' ms':'all on the '+esc(pqzName())+' grid'):''}. You see and hear it while you adjust; Q quantizes from anywhere in the piano roll.</small><button data-pq="cancel">Undo preview</button><button class="pri" data-pq="go">Quantize</button></div>`}
function pqzSave(){UI.pqz={...PQZ.o};saveUI()}
function pqzBind(P){P.addEventListener('click',e=>{if(e.target.closest('[data-ft],[data-fa="x"]')){pqzRestore();return}
    const g=e.target.closest('[data-pqg]'),m=e.target.closest('[data-pqm]'),a=e.target.closest('button[data-pq]');
    if(g){PQZ.o.g=+g.dataset.pqg;pqzSave();pqzPreview();feelDraw()}else if(m){PQZ.o.mod=m.dataset.pqm;pqzSave();pqzPreview();feelDraw()}
    else if(a){if(a.dataset.pq==='go')pqzApply();else{pqzRestore();feelDraw()}}},true);
  P.addEventListener('input',e=>{const r=e.target.closest('input[data-pq]');if(!r)return;const k=r.dataset.pq,O=PQZ.o;if(r.type==='checkbox'){O[k]=r.checked;if(!O.st&&!O.en&&!O.ln){O.st=true;const b=P.querySelector('input[data-pq=st]');if(b&&b!==r)b.checked=true;else r.checked=true}}else{O[k]=+r.value;const o=r.parentElement.querySelector('output');if(o)o.textContent=r.value+'%'}pqzPreview()});
  P.addEventListener('change',e=>{if(e.target.closest('input[data-pq]'))pqzSave()})}
function pqzOpen(){const P=$('#feelP');if(P&&FEEL.tab==='quant'){feelOpen();return}FEEL.tab='quant';if(P){feelCancel();feelDraw()}else feelOpen()}
/* the notes' menu: right-click a note (it becomes the selection unless it already is part of it) or the empty grid */
function pqzMenu(e,n){const o=prClip();if(!o)return;const c=o.c;if(n&&!n.sel){if(!e.shiftKey)c.notes.forEach(q=>q.sel=false);n.sel=true;dirty=true}
  const sel=c.notes.filter(q=>q.sel),tg=sel.length?sel:c.notes.slice(),N=tg.length,O=PQZ.o;
  if(!N){openMenu(e.clientX,e.clientY,[{head:'Piano roll'},{label:'Quantize settings…',key:'⇧Q',ic:PRICO.snap,act:pqzOpen}]);return}
  const ed=f=>()=>{pqzRestore();pushUndo();f();fitClip(c);changed(false);dirty=true},vel=f=>ed(()=>tg.forEach((q,i)=>q.v=clamp(f(q.v,i),.05,1))),tr=d=>ed(()=>{tg.forEach(q=>q.p=clamp(q.p+d,0,127));preview(o.t,tg[0].p,tg[0].v)}),
    byT=tg.slice().sort((a,b)=>a.s-b.s||a.p-b.p),ix=new Map(byT.map((q,i)=>[q,i])),ramp=up=>ed(()=>tg.forEach(q=>{const f=N>1?ix.get(q)/(N-1):1;q.v=clamp(.3+.7*(up?f:1-f),.05,1)})),
    muted=tg.every(q=>q.m),avg=tg.reduce((a,q)=>a+q.v,0)/N,g=pqzGrid(),G=[['1/4',1,'s'],['1/8',.5,'s'],['1/16',.25,'s'],['1/32',.125,'s'],['1/8T',.5,'t'],['1/16T',.25,'t']];
  openMenu(e.clientX,e.clientY,[{head:sel.length?N+' selected note'+(N===1?'':'s'):'All '+N+' notes (none selected)'},
    {label:'Quantize',sub:pqzName()+' · '+O.str+'%'+(O.sw>50?' · swing '+O.sw+'%':'')+' · '+[O.st&&'starts',O.en&&'ends',O.ln&&'lengths'].filter(Boolean).join(' + '),key:'Q',ic:PRICO.snap,act:()=>pqzApply()},
    {chips:G.map(([l,gg,m])=>({label:l,tip:'Quantize to '+l+' now (strength and swing from the settings)',act:()=>pqzApply([gg,m])}))},
    {label:'Quantize settings…',sub:'Grid, strength, swing, starts / ends / lengths',key:'⇧Q',act:pqzOpen},'-',
    {label:'Velocity',sub:'now '+Math.round(avg*127)+(N>1?' on average':''),ic:FIC.vel,kids:[{head:'Velocity'},{label:'Louder',sub:'+10%',act:vel(v=>v+.1)},{label:'Softer',sub:'−10%',act:vel(v=>v-.1)},{head:'Set to'},{chips:[['32',.25],['64',.5],['96',.75],['127',1]].map(([l,v])=>({label:l,act:vel(()=>v)}))},'-',
      {label:'Even out',sub:'All get the average velocity',dis:N<2,act:vel(()=>avg)},{label:'Fade in',sub:'Soft to loud over the notes',dis:N<2,act:ramp(true)},{label:'Fade out',sub:'Loud to soft over the notes',dis:N<2,act:ramp(false)}]},
    {label:'Length',ic:FIC.len,kids:[{head:'Length'},{label:'One grid step',sub:pqzName()+' each',act:ed(()=>tg.forEach(q=>q.l=g))},{label:'Half',act:()=>prTool('half')},{label:'Double',act:()=>prTool('double')},{label:'Legato',sub:'Stretch each note to the next one',act:()=>prTool('legato')},{label:'Quantize ends',sub:'Snap note ends to the grid',act:()=>prTool('qends')}]},
    {label:'Transpose',ic:PRICO.scale,kids:[{head:'Transpose'},{label:'Semitone up',key:'↑',act:tr(1)},{label:'Semitone down',key:'↓',act:tr(-1)},{label:'Octave up',key:'⇧↑',act:tr(12)},{label:'Octave down',key:'⇧↓',act:tr(-12)}]},
    {label:'Select',kids:[{head:'Select'},{label:'All notes',key:'⌘A',act:()=>{c.notes.forEach(q=>q.sel=true);dirty=true}},{label:'Same pitch',sub:'Every note on the selected pitches',act:()=>{const ps=new Set(tg.map(q=>q.p));c.notes.forEach(q=>q.sel=ps.has(q.p));dirty=true}},{label:'Invert',act:()=>{c.notes.forEach(q=>q.sel=!q.sel);dirty=true}},{label:'None',key:'Esc',act:()=>{c.notes.forEach(q=>q.sel=false);dirty=true}}]},'-',
    {label:'Duplicate',key:'⌘B',crow:'dup',act:ed(()=>{const a=Math.min(...tg.map(q=>q.s)),z=Math.max(...tg.map(q=>q.s+q.l)),sp=Math.ceil((z-a)/g-1e-6)*g;c.notes.forEach(q=>q.sel=false);tg.forEach(q=>c.notes.push({...q,s:q.s+sp,sel:true}))})},
    {label:muted?'Unmute':'Mute',crow:muted?'mute':'spk',crowL:muted?'Unmute':'Mute',act:ed(()=>tg.forEach(q=>{if(muted)delete q.m;else q.m=true}))},
    {label:'Delete',key:'⌫',danger:1,crow:'del',act:ed(()=>{c.notes=c.notes.filter(q=>!tg.includes(q))})}])}
{const st=document.createElement('style');st.textContent='body #pr #prQz{flex:none;white-space:nowrap;padding:0 10px 0 9px!important;gap:5px;margin-right:4px}body #pr.prcmp #prQz{padding:0 6px!important;margin-right:0}body #pr.prcmp #prQz span{display:none}#prQz.on{background:#2a3c5e;border-color:#4c8dff;color:#fff}#prQz svg{width:14px;height:14px}'+
  '#feelP .fh .seg button svg{width:13px;height:13px;flex:none}#feelP .pqg button{padding:0}#feelP .fsg button:disabled{opacity:.35}#feelP .pqck{display:flex;gap:14px}';document.head.appendChild(st);
  const fl=$('#prFeel');if(fl&&!$('#prQz')){fl.insertAdjacentHTML('beforebegin','<button id="prQz" class="prsel" aria-label="Quantize">'+PRICO.snap+'<span>Quantize</span></button>');$('#prQz').onclick=pqzOpen;fl.onclick=()=>{const P=$('#feelP'),tb=UI.feelTab&&UI.feelTab!=='quant'?UI.feelTab:'groove';if(P&&FEEL.tab==='quant'){pqzRestore();FEEL.tab=tb;feelDraw();return}if(!P&&FEEL.tab==='quant')FEEL.tab=tb;feelOpen()};
    const _fd=feelDraw;feelDraw=function(){_fd();const b=$('#prQz');if(b)b.classList.toggle('on',!!$('#feelP')&&FEEL.tab==='quant');const f=$('#prFeel');if(f&&$('#feelP'))f.classList.toggle('on',FEEL.tab!=='quant')};
    const _fo=feelOpen;feelOpen=function(){_fo();if(!$('#feelP')){const b=$('#prQz');if(b)b.classList.remove('on')}}}}
"""
ANCH="$('#prFeel')&&($('#prFeel').onclick=feelOpen)}"
assert s.count(ANCH)==1
s=s.replace(ANCH,ANCH+BLOCK,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
