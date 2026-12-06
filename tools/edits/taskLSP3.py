#!/usr/bin/env python3
"""Task LSP 3 (Ilja, 6 Dec 2026): the light engine rebuilt on a height map (what stands out, what is sunk in, how far) and the rules of real light.
Replaces this task's own LSP 2 engine block. Run from the repository root: python3 tools/edits/taskLSP3.py   (re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 3' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP3_block.js'), encoding='utf-8').read()
A = "/* ===== task LSP 2 (Ilja, 6 Dec 2026): a small light engine."
B = "if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();\n"
assert s.count(A) == 1 and s.count(B) == 1, (s.count(A), s.count(B))
a = s.index(A); b = s.index(B) + len(B); assert a < b
for nm in ('lspHeight', 'lspCross', 'lspSoon2', 'LSP_MAP'):
    assert nm not in s, nm
s = s[:a] + blk + s[b:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
