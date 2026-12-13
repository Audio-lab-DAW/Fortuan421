#!/usr/bin/env python3
"""Task ODK (13 Dec 2026): grids outside the song, the shelf above the ruler, docked loops left of the song start.
Re-runnable: on a fresh index.html it puts everything in; on one that already has an ODK block it swaps the block and adds the missing hooks.
python3 tools/edits/odk/odk_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
ver=sys.argv[2] if len(sys.argv)>2 else '?'
def rep(old,new,cnt=1):
    global s
    if new in s: return
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)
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
# 5. stage 2: the shelf (now the clip dock) is drawn by odkOver
# v1.317 (Ilja 13 Dec): the ruler is back at the very top; the clip dock lives above the first track, left of the song start
s=s.replace("K.f=FRN;TY=K.t+odkShH()/* task ODK: the shelf */;BY=K.b}","K.f=FRN;TY=K.t;BY=K.b}")
rep("  const RCL=0;g.fillStyle=TH.ruler;","  odkOver(g,w,h);/* task ODK: shelf and drag ghosts */const RCL=0;g.fillStyle=TH.ruler;")
# 5b. v1.321 (Ilja 13 Dec): no bars / seconds / position read-out or arrow while moving a clip (the clip already says its length)
rep("if((k==='move'||k==='res'||k==='resl')&&ad.c&&ad.t&&ad.pushed){","if((k==='res'||k==='resl')&&ad.c&&ad.t&&ad.pushed){")
# 6. stage 3: docked loops are drawn with the clips
rep("  drawMasterLane(g,w,h);\n  drawXfades(g,w,h);","  odkLoops(g,w,h);/* task ODK */drawMasterLane(g,w,h);\n  drawXfades(g,w,h);")
# 7. the block, at the end of the app's main block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'odk_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
END='/* ===== end task ODK ===== */\n'
i=s.find('/* v');m=re.search(r'/\* v[0-9.?]+ \(task ODK, Ilja 13 Dec 2026\)',s)
if m:
    a=m.start()
    if END in s: b=s.index(END)+len(END)
    else:
        b=s.index('window.ODK_HOOKS=',a);b=s.index('\n',b)+1
    s=s[:a]+blk+s[b:]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
    if s.count(anchor)!=1: raise SystemExit('block anchor')
    s=s.replace(anchor,"\n"+blk+anchor[1:])
open(p,'w',encoding='utf-8').write(s)
print('ok')
