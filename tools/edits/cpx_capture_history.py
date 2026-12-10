"""task CPX (10 Dec 2026): wider Capture button with per-track scrolling mini clip, flash, and right-click history.
Run from the repo root: python3 tools/edits/cpx_capture_history.py"""
import os
H='index.html';s=open(H,encoding='utf-8').read()
if 'task CPX (Ilja' in s: raise SystemExit('already applied')
R=[
 # capGroup works per track (the selected one by default) and skips notes already placed
 ("function capGroup(){const N=RETRO.notes;if(!N.length)return[];",
  "function capGroup(tid){if(tid===undefined&&typeof cpxTid==='function')tid=cpxTid();const N=RETRO.notes.filter(n=>!n.u&&(tid==null||n.tr.includes(tid)));if(!N.length)return[];"),
 # capBuild can build from any list of notes (history takes)
 ("function capBuild(){const G=capGroup();if(!G.length)return null;",
  "function capBuild(G){G=G||capGroup();if(!G.length)return null;"),
 # placed notes stay in the history, marked as placed
 ("RETRO.notes=RETRO.notes.filter(n=>!C.G.includes(n));if(t.id!==selT)",
  "for(const n of C.G)n.u=1;if(t.id!==selT)"),
 ("function capDragStart(e){const C=capBuild();if(!C)return false;",
  "function capDragStart(e,C0){const C=C0||capBuild();if(!C)return false;"),
 # the button's own paint also updates the new label and the mini clip
 ("function capPaint(){const b=$('#bCap');if(b){",
  "function capPaint(){if(typeof cpxPaint==='function')cpxPaint();const b=$('#bCap');if(b){"),
 # right-click opens the per-track history (options are in its ... button)
 ("b.addEventListener('contextmenu',e=>{e.preventDefault();capMenu(e.clientX/ZOOM,e.clientY/ZOOM)});b.title='Capture: click for the panel, drag onto the arrangement to place what you just played, right-click for options. ⇧⌘C captures straight away.'}}",
  "b.addEventListener('contextmenu',e=>{e.preventDefault();cpxHistOpen()});b.title='Capture: click for the panel, drag onto the arrangement to place what you just played on this track, right-click for its history. ⇧⌘C captures straight away.'}}"),
]
for a,b in R:
  assert s.count(a)==1,a[:60]
  s=s.replace(a,b)
blk=open(os.path.join(os.path.dirname(__file__),'cpx_block.js'),encoding='utf-8').read()
anchor="document.addEventListener('keydown',e=>{if((e.metaKey||e.ctrlKey)&&e.shiftKey&&(e.key==='c'||e.key==='C')"
assert s.count(anchor)==1
s=s.replace(anchor,blk+anchor)
open(H,'w',encoding='utf-8').write(s)
print('ok')
