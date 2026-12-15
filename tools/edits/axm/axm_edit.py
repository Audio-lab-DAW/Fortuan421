#!/usr/bin/env python3
"""Task AXM: the assistant console tabs list everything the built-in rules can do, in sections (wrappers on AXC only).
Idempotent: python3 tools/edits/axm/axm_edit.py   Anchor: after `end task ARF` (else the last assistant block)."""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'axm_block.js'), encoding='utf8').read()
if '/* ===== task AXM (Ilja' in s:
    i = s.index('/* ===== task AXM (Ilja'); e = '/* ===== end task AXM ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    for t in ('ARF', 'AMK', 'AXR', 'AXS', 'AXC'):
        a = '/* ===== end task %s ===== */\n' % t
        if a in s: break
    else: sys.exit('no assistant block found')
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
