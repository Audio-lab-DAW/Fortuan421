"""task NTFX (Ilja, 14 Dec 2026): notification layouts picked by content. Run from the repo root: python3 tools/edits/ntfx/ntfx_edit.py"""
import re,sys
P='index.html';s=open(P,encoding='utf-8').read()
if 'task NTFX' in s:sys.exit('already applied')
ANCHOR="window.OV_HOOKS=window.OV_HOOKS||{};OV_HOOKS.notify=notify;"
assert s.count(ANCHOR)==1
BLOCK=r'''/* ===== task NTFX (Ilja, 14 Dec 2026): notifications pick a layout from their content, so a long text never squeezes into a tall
   narrow column next to a wide button (the "iFi ... was unplugged" card). Four layouts:
   M  mini   short text, no buttons: one tight row.
   R  row    text and buttons fit one line, or one sentence of text alone: one row (the old card).
   S  stack  everything else: icon, title and ✕ on the top row, the text runs the full width, the buttons sit underneath it.
             A text of two or more sentences shows the first one as the title and the rest a little dimmer under it.
             Cards that carry an element (a job card, progress) stack when their text or button is long, with the element at full width.
   The pick counts characters only (no layout reads), once per notice; nothing runs while idle, no animation, no new effects.
   UI.ntfX=false turns it off (the old single row everywhere). The full text stays in the card's text and in the bell's list. */
const NTFX={v:'1.374',
 on(){try{return UI.ntfX!==false}catch(e){return true}},
 split(t){const m=/^([^]{12,110}?[.!?])\s+(?=[A-Z0-9“"(])([^]+)$/.exec(t);return m?[m[1],m[2]]:null},
 pick(L,a,node,two){if(node)return L<=48&&a<=16?'R':'S';if(!a&&L<=48)return 'M';if(!a&&L<=96&&!two)return 'R';if(a&&L+a<=62)return 'R';return 'S'},
 lay(el){const T=el.querySelector(':scope>.ovnT'),A=el.querySelector(':scope>.ovnA');if(!T)return '';
  const X=A&&A.querySelector(':scope>button.x'),B=A?[...A.querySelectorAll(':scope>button:not(.x)')]:[];
  const text=T.textContent,a=B.reduce((n,b)=>n+b.textContent.length+3,0),node=[...el.children].some(n=>!n.matches('.apiIc,.ovnT,.ovnA,.ntArr'));
  const p=text.length>40?NTFX.split(text):null,k=NTFX.pick(text.length,a,node,!!p);el.classList.add('ntf'+k);el.dataset.ntf=k;if(k!=='S')return k;
  if(p){T.textContent='';const h=document.createElement('b');h.className='ntfH';h.textContent=p[0];const r=document.createElement('span');r.className='ntfB';r.textContent=p[1];T.append(h,r)}
  if(X)el.insertBefore(X,A);if(A&&!A.children.length)A.classList.add('ntfE');return k}};
{const st=document.createElement('style');st.id='ntfxCss';st.textContent=
 '.ovn.ntfM{padding-top:5px;padding-bottom:5px;gap:10px}'+
 '.ovn.ntfS{display:grid;grid-template-columns:auto minmax(0,1fr) auto auto;column-gap:10px;row-gap:5px;align-items:start;padding:8px 6px 8px 14px;min-width:min(300px,88vw)}'+
 '.ovn.ntfS>.apiIc{grid-column:1;grid-row:1}'+
 '.ovn.ntfS>.ovnT{grid-column:2;grid-row:1;align-self:center;overflow-wrap:break-word}'+
 '.ovn.ntfS>.ntArr{grid-column:3;grid-row:1;align-self:center}'+
 '.ovn.ntfS>button.x{grid-column:4;grid-row:1;margin-top:-2px}'+
 '.ovn.ntfS>:not(.apiIc):not(.ovnT):not(.ntArr):not(.x):not(.ovnA){grid-column:2/-1}'+
 '.ovn.ntfS>.ovnA{grid-column:2/-1;justify-content:flex-start;flex-wrap:wrap;gap:6px;margin-left:-8px}'+
 '.ovn.ntfS>.ovnA.ntfE{display:none}'+
 '.ovn.ntfS>.ovnA>button:not(.q){background:var(--ov-tint)}'+
 '.ovn.ntfS .ntfH{display:block;font-weight:600}'+
 '.ovn.ntfS .ntfB{display:block;margin-top:1px;color:color-mix(in srgb,currentColor 74%,transparent)}';
 document.head.appendChild(st)}
{const ntfBase=notify;notify=function(o){const c=ntfBase.apply(this,arguments);try{if(c&&c.el&&NTFX.on())NTFX.lay(c.el)}catch(e){console.warn('task NTFX',e)}return c}}
/* the app's main code sits in one block: callers in other scripts reach notify through window */
try{window.notify=notify}catch(e){}
/* ===== end of task NTFX ===== */
'''
s=s.replace(ANCHOR,BLOCK+ANCHOR)
s=s.replace("const VERSION='1.373',","const VERSION='1.374',",1)
open(P,'w',encoding='utf-8').write(s);print('ok')
