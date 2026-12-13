#!/usr/bin/env python3
"""Task ARX (13 Dec 2026): the ✕ on an automation lane removes (or archives) the automation instead of hiding the lane.
Re-runnable on a fresh index.html:  python3 tools/edits/arx/arx_edit.py index.html"""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(old,new,cnt=1):
    global s
    if new in s: return
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)
# 1. the lane header's ✕: asks, then removes / archives (take lanes keep Hide)
rep("if(la==='x'){t.lanes=t.lanes.filter(q=>q!==k);renderHeaders();changed(false)}","if(la==='x'){arxX(t,k,lh)/* task ARX */}")
rep("""${aqoBtn(t,k)}<button data-la="x" title="Hide lane">✕</button>""","""${aqoBtn(t,k)}<button data-la="x" title="${/^tk:/.test(k)?'Hide lane':'Remove this automation (asks first: Remove or Archive)'}">✕</button>""")
rep("['track.lane.hide','.lhd [data-la=x]','lane Hide button']","['track.lane.hide','.lhd [data-la=x]','lane remove button: removes or archives the automation (take lanes: hide)']")
# 2. "Clear automation on this track…" asks with the same pop-up instead of the browser's confirm()
rep("function aapClear(t){","async function aapClear(t){")
rep("if(!confirm('Remove all automation on '+t.name+' (its parameter lanes and the clip envelopes)?'))return;",
    "if(await askChoice('Remove all automation on “'+t.name+'”?','Every parameter lane and clip envelope of this track is deleted, so nothing on it is automated any more; only Undo (⌘Z) brings it back.',[{label:'Cancel',v:null},{label:'Remove all',v:1,cls:'dng pri'}],ARX_TRASH,{near:dnrNear(t)})!==1)return;/* task ARX */")
# 3. the block, right after the ARV block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'arx_block.js'),encoding='utf-8').read()
A='/* ===== task ARX';E='/* ===== end task ARX ===== */\n'
if A in s:
    a=s.index(A);b=s.index(E)+len(E);s=s[:a]+blk+s[b:]
else:
    m='/* ===== end task ARV ===== */\n'
    if s.count(m)!=1: raise SystemExit('ARV end anchor')
    s=s.replace(m,m+blk)
open(p,'w',encoding='utf-8').write(s)
print('ok')
