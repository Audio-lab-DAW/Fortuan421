#!/usr/bin/env python3
"""Task KRW: dials in one sunk-in screen per row, lit by their own value. Idempotent (block refreshed on re-run):
python3 tools/edits/krw/krw_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
def rep(a, b):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:80] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'krw_block.js'), encoding='utf8').read()
H = '/* ===== task KRW (Ilja'
if H in s:
    i = s.index(H); e = '/* ===== end task KRW ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== task MBS (Ilja'
    assert s.count(a) == 1
    s = s.replace(a, block + a)
rep("l.setAttribute('x2',x.toFixed(2));l.setAttribute('y2',y.toFixed(2))}\n  else if(C.kind==='fd')",
    "l.setAttribute('x2',x.toFixed(2));l.setAttribute('y2',y.toFixed(2));if(window.krwHk)krwHk(el,n,C)/* task KRW: the dial lights its screen's walls */}\n  else if(C.kind==='fd')")
open(P, 'w', encoding='utf8').write(s)
print('ok')
