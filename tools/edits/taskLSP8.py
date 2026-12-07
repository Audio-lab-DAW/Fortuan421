#!/usr/bin/env python3
"""Task LSP 8 (Ilja, 7 Dec 2026, 00:46): the light engine for the whole interface (see the head of taskLSP8_block.js). Replaces this task's own
engine block (LSP 3 to 7) with taskLSP8_block.js. Run from the repository root: python3 tools/edits/taskLSP8.py   (re-run after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 8' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP8_block.js'), encoding='utf-8').read()
A = "/* ===== task LSP 3 (Ilja, 6 Dec 2026; replaces the engine of LSP 2)"
B = "if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();\n"
assert s.count(A) == 1 and s.count(B) == 1, (s.count(A), s.count(B))
a = s.index(A); b = s.index(B) + len(B); assert a < b
for nm in ('lspPaint', 'lspRgb', 'lspWatch', 'lspHoles'):
    assert nm not in s, nm
s = s[:a] + blk + s[b:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
