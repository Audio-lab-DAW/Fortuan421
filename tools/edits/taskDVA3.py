#!/usr/bin/env python3
"""Task DVA 3 (the user, 6 Dec 2026): the device motion made clean: one distance for everything that moves, the glass layer steps aside, 50 ms slower.
Replaces the block of task DVA 1 with tools/edits/taskDVA1_block.js as it is now.
Run from the repository root: python3 tools/edits/taskDVA3.py   (asserts unique anchors; re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task DVA 3' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskDVA1_block.js'), encoding='utf-8').read()
A = "/* ===== task DVA 1 (the user"
Z = "/* live fix: dial names never run into each other: where a name is wider than its column"
assert s.count(A) == 1 and s.count(Z) == 1 and s.index(A) < s.index(Z)
s = s[:s.index(A)] + blk + s[s.index(Z):]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
