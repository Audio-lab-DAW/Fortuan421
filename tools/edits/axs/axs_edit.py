#!/usr/bin/env python3
"""Task AXS: assistant settings (several AIs at once, your own AI, answers, cards, targets, advanced) in the chat's settings sheet.
Idempotent (the block is refreshed on a re-run): python3 tools/edits/axs/axs_edit.py
Anchor: after task AXR's block when it is there, else after task AXC's."""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'axs_block.js'), encoding='utf8').read()
if not block.endswith('\n'): block += '\n'
if '/* ===== task AXS (Ilja' in s:
    i = s.index('/* ===== task AXS (Ilja'); e = '/* ===== end task AXS ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    for a in ('/* ===== end task AXR ===== */\n', '/* ===== end task AXC ===== */\n'):
        if s.count(a) == 1:
            j = s.index(a) + len(a); s = s[:j] + block + s[j:]; break
    else:
        sys.exit('anchor not found once')
open(P, 'w', encoding='utf8').write(s)
print('ok')
