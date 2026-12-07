#!/usr/bin/env python3
"""Task LSP (light engine): puts tools/edits/taskLSP8_block.js, the one source of the engine block, into index.html in place of the block that is
there. Edit the block file, then run from the repository root: python3 tools/edits/taskLSP_sync.py   (re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP8_block.js'), encoding='utf-8').read()
A = "/* ===== task LSP 8 (Ilja, 7 Dec 2026): the light engine for the whole interface."
B = "if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();\n"
assert s.count(A) == 1 and s.count(B) == 1 and blk.startswith(A) and blk.endswith(B), (s.count(A), s.count(B))
a = s.index(A); b = s.index(B) + len(B); assert a < b
if s[a:b] == blk: sys.exit('already in sync')
s = s[:a] + blk + s[b:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
