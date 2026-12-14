#!/usr/bin/env python3
"""Task MBH: the Mixer button slides from the level screen to MIXER on hover. Idempotent (the block is refreshed):
python3 tools/edits/mbh/mbh_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mbh_block.js'), encoding='utf8').read()
if '/* ===== task MBH (Ilja' in s:
    i = s.index('/* ===== task MBH (Ilja'); e = '/* ===== end task MBH ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task MBS ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once: end task MBS')
    s = s.replace(a, a + block)
open(P, 'w', encoding='utf8').write(s)
print('ok')
