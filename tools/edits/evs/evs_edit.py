#!/usr/bin/env python3
"""task EVS: select several clip envelopes (box from outside / Shift-click) and merge them. Idempotent: python3 tools/edits/evs/evs_edit.py [index.html]"""
import sys, pathlib
here = pathlib.Path(__file__).resolve().parent
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here.parents[2] / 'index.html')
s = p.read_text()
MARK = '/* task EVS (Ilja, 13 Dec 2026)'
R = [
 # drawing: a piece is lit when its layer is among the selected ones
 ("(c.pi===undefined||!TL.ep.has(c.id+'|'+k)||TL.ep.get(c.id+'|'+k)===c.pi)", "(c.pi===undefined||evsOk(c.id+'|'+k,c.pi))"),
 # edge handles
 ("(TL.ep.has(key)&&TL.ep.get(key)!==L.id)||!tlEdgeOk", "!evsOk(key,L.id)||!tlEdgeOk"),
 # press
 ("was:TL.es.has(key)&&(!TL.ep.has(key)||TL.ep.get(key)===L.id)", "was:TL.es.has(key)&&evsOk(key,L.id)"),
 ("if(!E.was){if(!E.mod)TL.es=new Set();TL.es.add(E.key)}TL.ep.set(E.key,L.id);",
  "if(!E.was){const had=E.mod&&TL.es.has(E.key);if(!E.mod)TL.es=new Set();TL.es.add(E.key);if(had)evsAdd(E.key,L.id);else TL.ep.set(E.key,L.id)}else if(!(TL.ep.get(E.key) instanceof Set))TL.ep.set(E.key,L.id);"),
 # multi move
 ("const i=key.indexOf('|'),cid=key.slice(0,i),k=key.slice(i+1),id=TL.ep.get(key);for(const t of S.tracks)for(const c of t.clips||[])if(c.id===cid)for(const L of c.envL&&c.envL[k]||[]){if(id&&L.id!==id)continue;",
  "const i=key.indexOf('|'),cid=key.slice(0,i),k=key.slice(i+1);for(const t of S.tracks)for(const c of t.clips||[])if(c.id===cid)for(const L of c.envL&&c.envL[k]||[]){if(!evsOk(key,L.id))continue;"),
 ("E.go=true;if(TL.es.size>1&&TL.es.has(E.key)", "E.go=true;if(evsN()>1&&TL.es.has(E.key)"),
 # Delete key
 ("const id=TL.ep.get(key),LL=c.envL[k].filter(q=>id&&q.id!==id);", "const LL=c.envL[k].filter(q=>TL.ep.has(key)&&!evsOk(key,q.id));"),
 # click on a selected one: Shift/Cmd removes just that envelope, a plain click narrows to it
 ("if(!E.go){if(E.mod&&E.was)TL.es.delete(E.key);else if(!E.mod&&E.was&&TL.es.size>1)TL.es=new Set([E.key]);dirty=true}",
  "if(!E.go){if(E.mod&&E.was){if(evsDrop(E.key,E.lay.id))TL.es.delete(E.key)}else if(!E.mod&&E.was&&evsN()>1){TL.es=new Set([E.key]);TL.ep.set(E.key,E.lay.id)}dirty=true}"),
 # envelope right-click: several selected -> the menu for all of them
 ("if(tlDotAt(x,y)||tlSegAt(x,y))return;\n  e.preventDefault();e.stopImmediatePropagation();const key=E.c.id+'|'+E.k;TL.es=new Set([key]);",
  "if(tlDotAt(x,y)||tlSegAt(x,y))return;if(evsCtx(e,E))return;\n  e.preventDefault();e.stopImmediatePropagation();const key=E.c.id+'|'+E.k;TL.es=new Set([key]);"),
]
if MARK in s:
    print('already applied'); sys.exit(0)
for a, b in R:
    n = s.count(a)
    if n != 1:
        sys.exit(f'anchor found {n} times: {a[:90]}')
    s = s.replace(a, b)
# the block goes right after the envelope right-click listener (task EVM)
anchor = "evmMenu(e.clientX,e.clientY,E)},true);\n"
if s.count(anchor) != 1: sys.exit('EVM listener anchor missing')
blk = (here / 'evs_block.js').read_text()
hook = [l for l in blk.splitlines(True) if l.startswith('{const _m=uvAMarq;')]
assert len(hook) == 1
blk = blk.replace(hook[0], '')
s = s.replace(anchor, anchor + blk)
# the box hook wraps the clip-envelope box (task TLA), which is set later in the script
a2 = "PSEL.set=nP;PSEL.ids=null;PSEL.id=nid;TL.sel=nE;dirty=true};\n"
if s.count(a2) != 1: sys.exit('TLA box anchor missing')
s = s.replace(a2, a2 + '/* task EVS: a box that starts outside every envelope selects whole envelopes (see the task EVS block) */\n' + hook[0])
p.write_text(s); print('task EVS applied')
