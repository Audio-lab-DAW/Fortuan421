#!/usr/bin/env python3
"""Task PNS: puts tools/edits/taskPNS_block.js into index.html right after the end of task UF3 (replacing an older copy). Run from the repository root."""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskPNS_block.js'), encoding='utf-8').read()
A, B = '/* ===== task PNS (Ilja', '/* ===== end of task PNS ===== */\n'
if A in s:
    a = s.index(A); b = s.index(B) + len(B); s = s[:a] + blk + s[b:]
else:
    K = '/* ===== end of task UF3 ===== */'
    assert s.count(K) == 1
    i = s.index(K) + len(K); s = s[:i] + '\n' + blk + s[i:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
