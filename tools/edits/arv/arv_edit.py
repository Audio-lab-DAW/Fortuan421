#!/usr/bin/env python3
"""Task ARV (13 Dec 2026): archive tracks instead of deleting them. Re-runnable on a fresh index.html.
python3 tools/edits/arv/arv_edit.py index.html"""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(old,new,cnt=1):
    global s
    if new in s: return
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)
# 1. the Archive button at the top left of the clip dock
rep("odkRuler(g,w);/* task ODK */","odkRuler(g,w);/* task ODK */arvBtn(g,w);/* task ARV */")
# 2. the delete pop-ups get an Archive button (track header pop-up and the instrument's delete)
rep("[{label:'Keep it',v:null},{label:'Delete track',v:1,cls:'dng pri'}]","[{label:'Keep it',v:null},{label:'Archive',v:2},{label:'Delete track',v:1,cls:'dng pri'}]",2)
rep("if(r===1)delTrack(t)}","if(r===1)delTrack(t);else if(r===2)arvArchive(t)/* task ARV */}")
rep(".then(ok=>{if(ok&&S.tracks.includes(t))delTrack(t)})",".then(ok=>{if(ok===2){arvArchive(t);return}/* task ARV */if(ok&&S.tracks.includes(t))delTrack(t)})")
rep("Deleting it removes all of that. You can undo with ⌘Z.`","Deleting it removes all of that. Archive keeps it, silent, in the clip dock. You can undo with ⌘Z.`")
# 3. the track's right-click menu: Archive next to Delete
rep("'-',{label:'Delete track',danger:1,crow:'del',crowL:'Delete',act:()=>delTrack(t)}]);",
    "'-',{label:'Archive track',sub:'Out of the song and silent; bring it back from Archive in the clip dock',crow:'arch',crowL:'Archive',act:()=>arvArchive(t)}/* task ARV */,{label:'Delete track',danger:1,crow:'del',crowL:'Delete',act:()=>delTrack(t)}]);")
# 4. the block, right after the ODK block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'arv_block.js'),encoding='utf-8').read()
A='/* ===== task ARV';E='/* ===== end task ARV ===== */\n'
if A in s:
    a=s.index(A);b=s.index(E)+len(E);s=s[:a]+blk+s[b:]
else:
    m='/* ===== end task ODK ===== */\n'
    if s.count(m)!=1: raise SystemExit('ODK end anchor')
    s=s.replace(m,m+blk)
open(p,'w',encoding='utf-8').write(s)
print('ok')
