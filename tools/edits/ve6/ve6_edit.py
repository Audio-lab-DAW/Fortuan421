#!/usr/bin/env python3
"""Task VE6 (14 Dec 2026): one controller tick, maps on parameter ids (docs/perf/value-engine-ve6.md).
Appends tools/edits/ve6/ve6_block.js at the end of the main script's block (right before its closing brace), so its wrappers see the
finished controller functions. The parts that lean on task VE1 run in a microtask after the script, so the order of the VE blocks does not
matter. Wrappers only: no existing line is changed. Idempotent (replaces its own block): python3 tools/edits/ve6/ve6_edit.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(D, 've6_block.js'), encoding='utf-8').read()
A, Z = '/* ===== task VE6 (', '/* ===== end of task VE6 ===== */\n'
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + s[j:]
assert '/* ===== task VE1 (' in s, 'task VE1 must be in the file'
END = "}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement"
assert s.count(END) == 1, s.count(END)
for name in re.findall(r'^function (ve[A-Z]\w*)\(', BLOCK, re.M) + ['const VETK=']:
    pat = name if name.startswith('const') else 'function %s(' % name
    assert pat not in s, 'name already used: ' + pat
s = s.replace(END, BLOCK + END)
open(P, 'w', encoding='utf-8').write(s)
print('ve6 ok')
