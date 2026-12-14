#!/usr/bin/env python3
"""Task VE1 (14 Dec 2026): the value engine's page registry, gestures and value-versus-edit split (docs/perf/value-engine-ve1.md).
Appends tools/edits/ve1/ve1_block.js at the end of the main script's block, after every other block, so its changed() wrapper is the
outermost one and its CT / paEnum / pmScan / ctlMsg wrappers see the finished functions. Wrappers only: no existing line is changed.
Idempotent (replaces its own block): python3 tools/edits/ve1/ve1_edit.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(D, 've1_block.js'), encoding='utf-8').read()
A, Z = '/* ===== task VE1 (', '/* ===== end of task VE1 ===== */\n'
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + s[j:]
# the main script is one { } block (its const / let names live inside it): the block goes right before that block's closing brace
END = "}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement"
assert s.count(END) == 1, s.count(END)
for name in re.findall(r'^function (ve[A-Z]\w*)\(', BLOCK, re.M) + ['const VE=', 'const VE_HAND=']:
    pat = name if name.startswith('const') else 'function %s(' % name
    assert pat not in s, 'name already used: ' + pat
s = s.replace(END, BLOCK + END)
open(P, 'w', encoding='utf-8').write(s)
print('ve1 ok')
