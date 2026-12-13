#!/usr/bin/env python3
"""Task ODK (13 Dec 2026): grids outside the song (right of the end, loop dock on the left). Stage 1 of the loop dock.
Re-runnable on a fresh index.html: python3 tools/edits/odk/odk_edit.py index.html [version]"""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task ODK' in s: print('already applied');sys.exit(0)
def rep(old,new,cnt=1):
    global s
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)
ver=sys.argv[2] if len(sys.argv)>2 else '?'
# 1. the grid: lglGrid hands over
rep("function lglGrid(g,o,w,h){if(UI.lglGrid===false){dsA1Bands(g,o);dsA1Lines(g,o);return}",
    "function lglGrid(g,o,w,h){if(UI.lglGrid===false){dsA1Bands(g,o);dsA1Lines(g,o);return}if(odkOn()){odkGrid(g,o,w,h);return}/* task ODK: own grids outside the song */")
# 2. the ruler strip above the dock
rep("drawLoopRuler(g,w);\n","drawLoopRuler(g,w);odkRuler(g,w);/* task ODK */\n")
# 3. the view may scroll left far enough to show the whole dock
rep("const vis=arrW/V.ppb,lo=-Math.max(8,vis*.4);","const vis=arrW/V.ppb,lo=-Math.max(8,vis*.4,odkLeft()/* task ODK: room for the loop dock */);")
# 3b. the veil after the song end fades in with the Fade out style
rep("g.fillStyle='rgba(0,0,0,.42)';const xr=X0+arrW;","g.fillStyle=odkVeil(g,xe)/* task ODK */;const xr=X0+arrW;")
# 4. the Grid menu on the top bar lists the right-hand styles
rep("{label:'Show sixteenth lines',check:UI.subTicks!==false,keep:true,act:()=>{UI.subTicks=UI.subTicks===false?true:false;try{saveUI()}catch(e){}dirty=true}}])}",
    "{label:'Show sixteenth lines',check:UI.subTicks!==false,keep:true,act:()=>{UI.subTicks=UI.subTicks===false?true:false;try{saveUI()}catch(e){}dirty=true}}].concat(odkOn()?odkMenuR(cx,cy):[]))}")
# 5. the block, at the end of the app's main block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'odk_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
rep(anchor,"\n"+blk+anchor[1:])
open(p,'w',encoding='utf-8').write(s)
print('ok')
