#!/usr/bin/env python3
"""Task VE4 (14 Dec 2026): the page sends values to 421Thalamus by handle (docs/perf/value-engine-ve4.md).
Appends tools/edits/ve4/ve4_block.js at the end of the main script's block (right before its closing brace), after the other VE blocks,
so its wrappers of nbKnobs, nbParams, nbRun, pwKnobGate, nbSend and nbSet are the outermost ones. The parts that lean on task VE1 run in a
microtask after the script. Wrappers only: no existing line is changed. Idempotent (replaces its own block):
python3 tools/edits/ve4/ve4_edit.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(D, 've4_block.js'), encoding='utf-8').read()
A, Z = '/* ===== task VE4 (', '/* ===== end of task VE4 ===== */\n'
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + s[j:]
for need in ('/* ===== task VE1 (', '/* ===== task VE3 (', 'function nbKnobs(', 'function pwKnobGate('):
    assert need in s, 'needs ' + need
END = "}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement"
assert s.count(END) == 1, s.count(END)
for name in re.findall(r'^function (ve[A-Z]\w*)\(', BLOCK, re.M) + ['const VE4=']:
    pat = name if name.startswith('const') else 'function %s(' % name
    assert pat not in s, 'name already used: ' + pat
s = s.replace(END, BLOCK + END)
open(P, 'w', encoding='utf-8').write(s)
print('ve4 ok')
