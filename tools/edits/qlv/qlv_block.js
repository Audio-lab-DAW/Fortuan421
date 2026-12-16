/* ===== task QLV (Ilja, 16 Dec 2026, 04:15 Brussels): the Quantize / Feel window is live, movable and one fixed size.
   1. It floats on the page (position fixed, outside the piano roll box): it opens just below the piano roll's bar when there is room,
      otherwise over the piano roll (above the floating bar), and it is dragged by any spot that is not a control. It stays on screen.
   2. Live: every setting changes the notes at once and STAYS (closing or switching tabs no longer throws the change away). Quantize:
      one undo step per gesture (a slider drag, a click, a key); on the selected notes, or on all notes of the clip when none is selected.
      Groove pool / Humanize: they already move the notes while you drag; now closing keeps it (one undo step per visit of the tab).
      Revert puts the notes back to how they were when the window opened.
   3. The live dial (#prQl): above 0% the dial and the Quantize key light up at once and the notes quantize while it moves; 0% = off.
      The dial and the window's Strength are the same amount: moving one moves the other, and quantizing all notes of a clip from the
      window sets the clip's live amount.
   4. One fixed size for every tab, no scrolling: Humanize and Groove pool are packed into two columns; the footer sits at the bottom.
   Source: tools/edits/qlv/ (qlv_edit.py, re-runnable). CPU (docs/perf/cpu-rules.md): no loop, no timer, no observer, no canvas; work
   happens only on the user's own pointer / key / input events. Off: UI.qlvX=false. ===== */
const QLV={on:UI.qlvX!==false,ug:false,down:false,d:null,snap:null,n:0,c:0};
function qlvLive(){return QLV.on&&!!document.getElementById('feelP')&&FEEL.tab==='quant'}
/* commit the live change: the preview becomes the notes (no restore later) */
function qlvCommit(){const pv=PQZ.pv;if(!pv)return;PQZ.pv=null;const T=pqzTargets();if(T){fitClip(T.o.c);
    if(!T.some&&!PQZ.tc){const c=T.o.c,O=PQZ.o;if(O.st&&O.str>0)c.lq=O.str;else delete c.lq;try{pqlSync()}catch(e){}}}
  QLV.c++;if(qlvLive()){QLV.act=true;QLV.sel=qzwSelSig()}changed(false);dirty=true}
{const _pp=pqzPreview;pqzPreview=function(){if(!qlvLive())return _pp.apply(this,arguments);
  if(!QLV.ug){qlvCommit();pushUndo();QLV.ug=true}const r=_pp.apply(this,arguments);if(!QLV.down){qlvCommit();QLV.ug=false}return r}}
/* a new selection while the window is in use (a setting was changed since it opened): the settings quantize the newly selected
   notes too, live (old ones keep theirs). Only on pointer-up / key-up, never in the middle of a note drag. */
{const _q=qzwSelChk;qzwSelChk=function(e){const r=_q.apply(this,arguments);if(!qlvLive()||!QLV.act||QLV.down||PQZ.tc||(e&&e.type==='pointerdown'))return r;const g=qzwSelSig();if(g!==QLV.sel){QLV.sel=g;QLV.ug=false;pqzPreview();QLV.ug=false;try{feelDraw()}catch(er){}}return r}}
window.addEventListener('pointerup',e=>{if(QLV.act&&e.target&&e.target.closest&&!e.target.closest('#feelP'))qzwSelChk(e)});
function qlvEnd(){if(QLV.down){QLV.down=false;if(PQZ.pv&&qlvLive())qlvCommit()}QLV.ug=false}
window.addEventListener('pointerup',qlvEnd,true);window.addEventListener('pointercancel',qlvEnd,true);window.addEventListener('blur',qlvEnd);
document.addEventListener('keyup',()=>{if(!QLV.down)QLV.ug=false},true);
/* Groove pool / Humanize: leaving the tab or closing keeps what was done; only Revert (the window's own button) throws it away */
{const _fc=feelCancel;feelCancel=function(){if(!QLV.on||QLV.rv)return _fc.apply(this,arguments);if(FEEL.orig){FEEL.orig=null;changed(false);dirty=true}}}
function qlvSnap(){const o=prClip();QLV.snap=o?{c:o.c,m:new Map(o.c.notes.map(n=>[n,{s:n.s,l:n.l,v:n.v,qo:n.qo,ql:n.ql}])),lq:o.c.lq}:null}
function qlvRevert(){const S0=QLV.snap,o=prClip();if(!S0||!o||o.c!==S0.c){toast('Nothing to revert in this clip.');return}
  PQZ.pv=null;FEEL.orig=null;pushUndo();let k=0;for(const[n,q] of S0.m){if(!o.c.notes.includes(n))continue;if(n.s!==q.s||n.l!==q.l||n.v!==q.v)k++;n.s=q.s;n.l=q.l;n.v=q.v;
    if(q.qo)n.qo=q.qo;else delete n.qo;if(q.ql)n.ql=q.ql;else delete n.ql}if(S0.lq)o.c.lq=S0.lq;else delete o.c.lq;fitClip(o.c);changed(false);dirty=true;try{pqlSync()}catch(e){}
  toast(k?k+' note'+(k===1?'':'s')+' back to how they were when the window opened.':'The notes are as they were when the window opened.');feelDraw()}
/* clicks inside the window, before the window's own handlers (document capture runs first) */
document.addEventListener('click',e=>{if(!QLV.on||!e.target.closest)return;const P=e.target.closest('#feelP');if(!P)return;
  const b=e.target.closest('[data-pq="cancel"],[data-fa="cancel"]');if(b){e.stopImmediatePropagation();e.preventDefault();qlvRevert();return}},true);
/* the live dial: lit above 0, moves the window's Strength too */
{const _s=pqlSet;pqlSet=function(o,v){const r=_s.apply(this,arguments);if(QLV.on&&o&&o.c&&o.c.notes){const w=clamp(Math.round(v),0,100);if(w>0&&PQZ.o.str!==w){PQZ.o.str=w;QLV.sv=1;
      const P=document.getElementById('feelP'),i=P&&FEEL.tab==='quant'&&P.querySelector('input[data-pq="str"]');if(i){i.value=w;const out=i.parentElement.querySelector('output');if(out)out.textContent=w+'%';try{qzwStrip()}catch(e){}}}}return r}}
{const i=document.querySelector('#prQl input');if(i)i.addEventListener('change',()=>{if(QLV.sv){QLV.sv=0;pqzSave()}})}
{const _y=pqlSync;pqlSync=function(){const r=_y.apply(this,arguments);if(!QLV.on)return r;const el=document.getElementById('prQl'),q=document.getElementById('prQz');const on=!!(el&&el.classList.contains('on'));
  if(el){el.dataset.lspPow='.7';el.title=on?'Live quantize is on: the notes of this clip are quantized by this amount while you move it. 0% (or a double-click) turns it off':'Live quantize: slide above 0% to quantize this clip live'}
  if(q&&q.classList.contains('qlvOn')!==on){q.classList.toggle('qlvOn',on);qlvLit();if(window.LSP_HOOKS)try{LSP_HOOKS.touch(q)}catch(e){}}return r}}
function qlvLit(){if(QLV.lit||!window.LSP_HOOKS||!LSP_HOOKS.roomOf)return;const r=LSP_HOOKS.roomOf('#pr.ptb>.prbar');if(!r)return;QLV.lit=1;r.lit+=',#pr.ptb>.prbar #prQz.qlvOn,#pr.ptb>.prbar #prQl.on';try{LSP_HOOKS.refresh()}catch(e){}}
/* placement: below the bar when there is room, else over the piano roll; always on screen */
function qlvClamp(P){const z=ZOOM||1,r=P.getBoundingClientRect(),vw=innerWidth,vh=innerHeight;let X=r.left,Y=r.top;if(X+r.width>vw-4)X=vw-4-r.width;if(X<4)X=4;if(Y+r.height>vh-4)Y=vh-4-r.height;if(Y<4)Y=4;
  if(Math.abs(X-r.left)>.5)P.style.left=(parseFloat(P.style.left)||0)+(X-r.left)/z+'px';if(Math.abs(Y-r.top)>.5)P.style.top=(parseFloat(P.style.top)||0)+(Y-r.top)/z+'px'}
function qlvPlace(P){const z=ZOOM||1,bar=document.querySelector('#pr>.prbar'),pr=document.getElementById('pr');P.style.left='0px';P.style.top='0px';const r=P.getBoundingClientRect(),w=r.width,h=r.height,vh=innerHeight,vw=innerWidth;
  const b=bar&&bar.getBoundingClientRect(),pb=pr&&pr.getBoundingClientRect();let X,Y,where;
  if(b&&b.width){X=Math.min(b.right,vw-4)-w;if(b.bottom+6+h<=vh-4){Y=b.bottom+6;where='below'}else if(b.top-6-h>=4&&(!pb||b.top>pb.top+20)){Y=b.top-6-h;where='over'}else{Y=Math.max(4,(pb?pb.top+8:vh-4-h));where='over'}}
  else{X=vw-w-14;Y=80;where='over'}
  P.style.left=(X-r.left)/z+'px';P.style.top=(Y-r.top)/z+'px';qlvClamp(P);P.dataset.qlvAt=where}
/* dragging: any spot of the window that is not a control */
document.addEventListener('pointerdown',e=>{if(!QLV.on||!e.target.closest)return;const P=e.target.closest('#feelP.qlvF');if(!P)return;
  if(e.target.closest('input[type=range]'))QLV.down=true;if(e.button!==0||e.target.closest('button,input,select,textarea,a,[role=switch],.qzwV,.hviz,.qzwGpV'))return;
  e.preventDefault();QLV.d={x:e.clientX,y:e.clientY,l:parseFloat(P.style.left)||0,t:parseFloat(P.style.top)||0,P};P.classList.add('qlvDrag');
  const mv=ev=>{const d=QLV.d;if(!d)return;const z=ZOOM||1;d.P.style.left=d.l+(ev.clientX-d.x)/z+'px';d.P.style.top=d.t+(ev.clientY-d.y)/z+'px';qlvClamp(d.P)},
    up=()=>{if(QLV.d)QLV.d.P.classList.remove('qlvDrag');QLV.d=null;window.removeEventListener('pointermove',mv,true);window.removeEventListener('pointerup',up,true);window.removeEventListener('pointercancel',up,true);try{if(window.LSP_HOOKS)LSP_HOOKS.refresh()}catch(er){}};
  window.addEventListener('pointermove',mv,true);window.addEventListener('pointerup',up,true);window.addEventListener('pointercancel',up,true)},true);
addEventListener('resize',()=>{const P=document.getElementById('feelP');if(P&&P.classList.contains('qlvF'))qlvClamp(P)});
/* open / close */
{const _fo=feelOpen;feelOpen=function(){const had=!!document.getElementById('feelP');if(had&&QLV.on){qlvEnd();if(PQZ.pv)qlvCommit()}const r=_fo.apply(this,arguments);const P=document.getElementById('feelP');
  if(!had&&P&&QLV.on&&!P.classList.contains('qlvF')){QLV.n++;QLV.act=false;qlvSnap();document.body.appendChild(P);P.classList.add('qlvF');P.style.right='auto';P.style.maxHeight='none';P.style.overflowY='';qlvPlace(P);try{if(window.LSP_HOOKS)LSP_HOOKS.refresh()}catch(e){}}return r}}
{const _c=closePR;closePR=function(){if(QLV.on&&document.getElementById('feelP'))try{feelOpen()}catch(e){}return _c.apply(this,arguments)}}
/* layout: Humanize in two columns, the Feel tabs' footers live (no Apply), texts say it is live */
{const _fd=feelDraw;feelDraw=function(){_fd.apply(this,arguments);const P=document.getElementById('feelP');if(!P||!QLV.on)return;P.classList.add('qlv');const B=P.querySelector('.fb');if(!B)return;
  for(const a of B.querySelectorAll('[data-fa="apply"]'))a.remove();
  for(const a of B.querySelectorAll('button[data-fa="cancel"],button[data-pq="cancel"]')){a.title='Revert: the notes go back to how they were when you opened this window';if(a.dataset.fa)a.innerHTML=QZIC.back+'<span>Revert</span>'}
  const F=feelNotes(),tgt=F?(F.o.c.notes.some(n=>n.sel)?F.ns.length+' selected notes':'all '+F.ns.length+' notes'):'no clip open';
  if(FEEL.tab==='human'){const sl=[...B.querySelectorAll(':scope>.fsl')];if(sl.length){const g=document.createElement('div');g.className='qlvG2';sl[0].before(g);for(const s of sl)g.appendChild(s)}
    const ck=B.querySelector(':scope>label.chk'),fa=B.querySelector(':scope>.fact');if(ck&&fa){const sm=fa.querySelector('small');if(sm)sm.textContent='Live on '+tgt+'.';const rr=fa.querySelector('[data-fa="reroll"]');if(rr)rr.after(ck);else fa.prepend(ck)}}
  if(FEEL.tab==='groove'){const sl=[...B.querySelectorAll(':scope>.fsl')];if(sl.length){const g=document.createElement('div');g.className='qlvG3';sl[0].before(g);for(const s of sl)g.appendChild(s)}
    const sm=B.querySelector(':scope>.fact small');if(sm)sm.textContent='Live on '+tgt+': the notes move while you drag.'}}}
window.QLV_HOOKS={info:()=>({on:QLV.on,opened:QLV.n,commits:QLV.c,at:(document.getElementById('feelP')||{dataset:{}}).dataset.qlvAt||null})};
{const st=document.createElement('style');st.id='qlvCss';st.textContent=`
#feelP.qlvF{position:fixed!important;right:auto;z-index:70;width:440px;height:320px;max-height:none!important;box-sizing:border-box;cursor:grab;touch-action:none}
#feelP.qlvF.qlvDrag{cursor:grabbing}
#feelP.qlvF .fh{flex:none}
#feelP.qlvF .fb{flex:1 1 auto;min-height:0;overflow:hidden!important}
#feelP.qlvF .fb>.fact{margin-top:auto}
#feelP.qlvF.qzwQ .fb>.qzwO{margin-top:auto}#feelP.qlvF.qzwQ .fb>.qzwF{margin-top:0}
#feelP.qlvF :is(button,select,input,[role=switch]){cursor:pointer}
#feelP.qlvF .qzwGv{height:28px;padding:0 9px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-size:11px}#feelP.qlvF .qzwGv svg{width:13px;height:13px}
#feelP.qlvF .qlvG2{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px 16px}
#feelP.qlvF .qlvG3{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px 14px}
#feelP.qlvF :is(.qlvG2,.qlvG3)>.fsl{display:grid;grid-template-columns:1fr auto;grid-template-rows:auto 16px;gap:3px 6px;align-items:center}
#feelP.qlvF :is(.qlvG2,.qlvG3)>.fsl span{grid-area:1/1;white-space:nowrap;overflow:hidden;font-size:11.5px}#feelP.qlvF :is(.qlvG2,.qlvG3)>.fsl output{grid-area:1/2;font-size:11.5px;min-width:0}
#feelP.qlvF :is(.qlvG2,.qlvG3)>.fsl input{grid-area:2/1/3/3;width:100%;margin:0;height:16px}
#feelP.qlvF .hviz{flex:none}#feelP.qlvF .hviz svg{height:46px;display:block}
#feelP.qlvF .fact{flex-wrap:wrap;gap:6px;padding-top:6px;border-top:1px solid rgba(255,255,255,.075)}#feelP.qlvF .fact small{flex:1 1 100%;font-size:11px;line-height:1.35}
#feelP.qlvF .fact label.chk{display:flex;align-items:center;gap:6px;font-size:11.5px;color:#c9cdd8;white-space:nowrap}
#feelP.qlvF .fact button{min-height:26px;padding:0 9px;display:flex;align-items:center;gap:5px;white-space:nowrap}#feelP.qlvF .fact button svg{width:13px;height:13px;flex:none}
#feelP.qlvF .fact>button[data-fa="cancel"]{margin-left:auto}
#feelP.qlvF .gpool{grid-template-columns:repeat(3,minmax(0,1fr))}
body #pr.ptb>.prbar .ptbR #prQl.on{border-color:color-mix(in srgb,var(--pa,#7da6ff) 70%,#000);background:color-mix(in srgb,var(--pa,#7da6ff) 14%,transparent);--lspLamp:rgb(125,166,255)}
body #pr.ptb>.prbar .ptbR #prQl.on b{color:var(--pa,#7da6ff);opacity:1;font-weight:var(--fw6,600)}
body #pr #prQz.qlvOn{color:var(--pa,#7da6ff);border-color:color-mix(in srgb,var(--pa,#7da6ff) 60%,#000);--lspLamp:rgb(125,166,255)}
`;document.head.appendChild(st)}
setTimeout(()=>{try{pqlSync()}catch(e){}},0);
/* ===== end task QLV ===== */
