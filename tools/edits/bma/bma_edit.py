#!/usr/bin/env python3
"""Task BMA (14 Dec 2026): Lightest on Ilja's 2017 MacBook Pro (benchmark B1 1.455). 421Thalamus comes back by itself after it stopped,
half resolution in Lightest on a Retina Mac (shell: desktop/main.js 'al:bma-scale'), 30 fps floor of the automatic cap in Lightest.
Idempotent: python3 tools/edits/bma/bma_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'bma_block.js'), encoding='utf-8').read()
if '/* ===== task BMA (14 Dec 2026' not in s:
    A = '/* ===== end of task VE8 ===== */\n}'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, '/* ===== end of task VE8 ===== */\n' + B + '}')
a = 'nMax=Math.max(1,Math.floor(hz/60+.01))'
b = "nMax=Math.max(1,Math.floor(hz/(typeof bmaFloorHz==='function'?bmaFloorHz():60)+.01))/* task BMA: 30 in Lightest */"
if b not in s:
    assert s.count(a) == 1, 'cap'
    s = s.replace(a, b)
open(P, 'w', encoding='utf-8').write(s)
print('task BMA applied')
