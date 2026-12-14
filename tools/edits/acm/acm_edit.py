#!/usr/bin/env python3
"""Task ACM: the assistant helps with chords and melodies (chord sets, Generate engine, piano roll button).
Idempotent (the block is refreshed on a re-run): python3 tools/edits/acm/acm_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'acm_block.js'), encoding='utf8').read()
if '/* ===== task ACM (Ilja' in s:
    i = s.index('/* ===== task ACM (Ilja'); e = '/* ===== end task ACM ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task VE0 ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
# the system prompt can be extended by later blocks (task ACM adds the music tools to it)
if 'let AISYS=()=>' not in s:
    a = 'const AISYS=()=>`You are the assistant built into Fortuan'
    if s.count(a) != 1: sys.exit('AISYS anchor not found once')
    s = s.replace(a, 'let AISYS=()=>`You are the assistant built into Fortuan')
open(P, 'w', encoding='utf8').write(s)
print('ok')
