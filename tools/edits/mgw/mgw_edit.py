#!/usr/bin/env python3
"""Task MGW (14 Dec 2026): memory growth across benchmark looks. Offline renders from a hidden frame that is dropped (Chromium never frees
an OfflineAudioContext that loaded a worklet), benchmark trace limits. Idempotent: python3 tools/edits/mgw/mgw_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'mgw_block.js'), encoding='utf-8').read()
if '/* ===== task MGW (14 Dec 2026' not in s:
    A = "}\n\n{const u=document.querySelector('#bUndo')"
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, B + A)
a = 'a trace of the first look of each size and of each Mixer pass'
b = 'a trace of the first look and of the Mixer pass of Light and Normal (Heavy is not traced: its trace alone needed about 1 GB of memory)'
if b not in s:
    assert s.count(a) == 1, 'hint'
    s = s.replace(a, b)
open(P, 'w', encoding='utf-8').write(s)
print('task MGW applied')
