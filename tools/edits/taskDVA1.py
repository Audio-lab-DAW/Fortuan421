#!/usr/bin/env python3
"""Task DVA 1 (the user, 6 Dec 2026): a short motion when a device's picture or controls are hidden or shown, or the device folds.
Run from the repository root: python3 tools/edits/taskDVA1.py   (asserts a unique anchor; re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task DVA 1' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskDVA1_block.js'), encoding='utf-8').read()
A = "/* live fix: dial names never run into each other: where a name is wider than its column"
assert s.count(A) == 1, s.count(A)
assert 'function lfFoldApply(o){' in s and s.index('function lfFoldApply(o){') < s.index(A)
for nm in ('DVA', 'dvaOff', 'dvaDev', 'dvaVis', 'dvaKey', 'dvaParts', 'dvaSnap', 'dvaGone', 'dvaStop', 'dvaEnd', 'dvaMove', 'dvaRun'):
    assert ('function ' + nm + '(') not in s and ('const ' + nm + '=') not in s, nm
s = s.replace(A, blk + A)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
