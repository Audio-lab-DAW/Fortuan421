#!/usr/bin/env python3
"""Task VE5 (14 Dec 2026): recording, override and learn from the value engine's events (docs/perf/value-engine-ve5.md).
Appends tools/edits/ve5/ve5_block.js at the end of the main script's block (after task VE1, whose registry and events it uses), so its
pmScan / tlTick / paRec / aqoOverride / macLearn / macFollow / ctlMsg wrappers see the finished functions. Wrappers only: no existing line
is changed. Idempotent (replaces its own block): python3 tools/edits/ve5/ve5_edit.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(D, 've5_block.js'), encoding='utf-8').read()
A, Z = '/* ===== task VE5 (', '/* ===== end of task VE5 ===== */\n'
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + s[j:]
assert '/* ===== end of task VE1 ===== */' in s, 'task VE1 must be in the file first'
# the main script is one { } block (its const / let names live inside it): the block goes right before that block's closing brace
END = "}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement"
assert s.count(END) == 1, s.count(END)
assert s.index('/* ===== end of task VE1 ===== */') < s.index(END)
for name in re.findall(r'^function (ve5\w*)\(', BLOCK, re.M) + ['const VE5=']:
    pat = name if name.startswith('const') else 'function %s(' % name
    assert pat not in s, 'name already used: ' + pat
s = s.replace(END, BLOCK + END)
open(P, 'w', encoding='utf-8').write(s)
print('ve5 ok')
