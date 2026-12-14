#!/usr/bin/env python3
"""Task VE8 (the value engine, docs/perf/value-engine-design.md): the page takes 421Thalamus' value report (alengine 1.46, "pv" on the
meter line) through nbMIn and hands it to VE_HOOKS.rep. Block after task VE4's. Idempotent: python3 tools/edits/ve8/ve8_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(H, 've8_block.js'), encoding='utf-8').read()
if not BLOCK.endswith('\n'): BLOCK += '\n'
END = "/* ===== end of task VE4 ===== */\n"
A, Z = "/* ===== task VE8 (the value engine", "/* ===== end of task VE8 ===== */\n"
if A in s:
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + BLOCK + s[j:]
else:
    assert s.count(END) == 1, 'task VE4 block end not found once'
    s = s.replace(END, END + BLOCK)
open(P, 'w', encoding='utf-8').write(s)
print('ve8 ok')
