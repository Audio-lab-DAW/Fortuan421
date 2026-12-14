#!/usr/bin/env python3
"""Task VE2 (14 Dec 2026): one paint pass for control values (docs/perf/value-engine-ve2.md).
Appends tools/edits/ve2/ve2_block.js at the end of the main script's block (after task VE1, whose registry and set events it uses), so its
wrappers of mglPaintAuto, pcaPaint, culKnobRow, pwauPaint and ctlPaintId are the outermost ones. Wrappers only: no existing line is changed.
Idempotent (replaces its own block): python3 tools/edits/ve2/ve2_edit.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(D, 've2_block.js'), encoding='utf-8').read()
A, Z = '/* ===== task VE2 (', '/* ===== end of task VE2 ===== */\n'
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + s[j:]
assert '/* ===== end of task VE1 ===== */' in s, 'task VE1 must be in the file first'
END = "}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement"
assert s.count(END) == 1, s.count(END)
for name in re.findall(r'^function (ve\w*)\(', BLOCK, re.M) + ['const VE2=']:
    pat = name if name.startswith('const') else 'function %s(' % name
    assert pat not in s, 'name already used: ' + pat
s = s.replace(END, BLOCK + END)
open(P, 'w', encoding='utf-8').write(s)
print('ve2 ok')
