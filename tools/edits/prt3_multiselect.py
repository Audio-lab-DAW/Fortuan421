#!/usr/bin/env python3
# task PRT 3 (Ilja, 13 Dec 2026 08:48): multi-select notes with modifier keys like FL Studio / Ableton.
# Shift-click or Cmd/Ctrl-click a note = add it to / take it out of the selection (Shift-click used to undo itself).
# Shift-drag or Alt/Option-drag a note = copy (Alt copy keeps the snap; hold Cmd/Ctrl while dragging to move off the grid).
# Box select keeps the selection with Shift (all tools, Select tool too) or Cmd/Ctrl (Select/Hand tool, right-drag box).
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:90],s.count(a));s=s.replace(a,b)
if 'task PRT 3' in s: print('already applied');raise SystemExit
rep("    if(!n.sel){if(!e.shiftKey)c.notes.forEach(q=>q.sel=false);n.sel=true}",
    "    const tg=e.shiftKey||e.ctrlKey||e.metaKey,was=!!n.sel;/* task PRT 3: modifier click = add / remove */\n    if(!n.sel){if(!tg)c.notes.forEach(q=>q.sel=false);n.sel=true}")
rep("pd={k:(nx-x<7&&big)?'res':(x-sx<6&&big)?'resL':'move',n,b0:b,p0:p,lp:p,clone:e.shiftKey,moved:false,",
    "pd={k:tg?'move':(nx-x<7&&big)?'res':(x-sx<6&&big)?'resL':'move',n,b0:b,p0:p,lp:p,clone:e.shiftKey||e.altKey,acp:e.altKey,tg,was,moved:false,")

rep("  const sn=e.altKey?0:PR.snap,b=bAt(x),p=pAt(y);",
    "  const sn=(e.altKey&&!pd.acp)||((e.ctrlKey||e.metaKey)&&/^(move|res|resL)$/.test(pd.k))?0:PR.snap,b=bAt(x),p=pAt(y);/* task PRT 3: Alt-copy snaps, Cmd/Ctrl = off grid */")
rep("pd.k==='move'&&pd.clone&&!pd.moved){pd.n.sel=!pd.n.sel}","pd.k==='move'&&(pd.clone||pd.tg)&&!pd.moved){if(pd.tg&&pd.was)pd.n.sel=false}")
rep("clone:e.shiftKey||e.altKey,acp:e.altKey,tg,was,moved:false,","clone:e.shiftKey||e.altKey,acp:e.altKey,tg,was,x0:x,y0:y,moved:false,")
rep("  if(pd.k==='move'){const dp=p-pd.p0;","  if(pd.k==='move'&&pd.tg&&!pd.moved&&Math.abs(x-pd.x0)<4&&Math.abs(y-pd.y0)<4)return;/* task PRT 3: a modifier click does not nudge */\n  if(pd.k==='move'){const dp=p-pd.p0;")
rep("if(!e.shiftKey||PR.tool==='move'||PR.tool==='select')c.notes.forEach(q=>q.sel=false);",
    "if(!(e.shiftKey||((e.ctrlKey||e.metaKey)&&(PR.tool==='move'||PR.tool==='select'))))c.notes.forEach(q=>q.sel=false);")
rep("keep:new Set(e.shiftKey?c.notes.filter(q=>q.sel):[]),rc:1,n}","keep:new Set(e.shiftKey||e.ctrlKey||e.metaKey?c.notes.filter(q=>q.sel):[]),rc:1,n}")
rep("Shift-drag copies.","Shift- or Cmd/Ctrl-click adds or removes a note from the selection, Shift- or Alt-drag copies.")
open(p,'w',encoding='utf-8').write(s);print('ok')
