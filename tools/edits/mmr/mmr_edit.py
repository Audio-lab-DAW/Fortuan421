#!/usr/bin/env python3
"""Task MMR (15 Dec 2026): Mac mini B1 1.533 fixes. Idempotent: python3 tools/edits/mmr/mmr_edit.py [index.html]
Inserts mmr_block.js right after the native two-buffer Auto step (task NB H26 step 3), in the same scope as LT2/NBE/NBT."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mmr_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
REP = [("    else if(sh>.06)D.okT=now;", "    else if(sh>(typeof mmrCheap==='function'&&mmrCheap(D,vs)?.15:.06))D.okT=now;/* task MMR (3) */")]
for a, b in REP:
    if b in s: continue
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b)
M, E = '/* ===== task MMR (', '/* ===== end of task MMR ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = "  if(msg){try{toast(msg)}catch(e){}try{ltTwoPaint()}catch(e){}}}}catch(e){}\n/* task NB H31 b"
    assert s.count(A) == 1, 'anchor'
    i = s.index(A) + len(A) - len('/* task NB H31 b')
    s = s[:i] + B + s[i:]
open(P, 'w', encoding='utf-8').write(s)
print('task MMR applied')
