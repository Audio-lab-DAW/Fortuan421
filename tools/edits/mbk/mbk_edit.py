#!/usr/bin/env python3
"""Task MBK (15 Dec 2026): MacBook B1 Light fixes. Idempotent: python3 tools/edits/mbk/mbk_edit.py [index.html]
Inserts mbk_block.js after task MXO and makes krwScan hand its dial lamps to mbkLampAll (two passes)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mbk_block.js'), encoding='utf-8').read()
REP = [
 ("  for(const {p,geo} of plan){p.classList.add('krwP');",
  "  const mbkJ=typeof mbkOn==='function'&&mbkOn('Krw')?[]:null;/* task MBK: lamps in two passes */\n  for(const {p,geo} of plan){p.classList.add('krwP');"),
 ("krwLamp(o.k,e,e,!!g.d)})}}\n  try{LSP_HOOKS.refresh()}catch(e){}}",
  "if(mbkJ)mbkJ.push([o.k,e,e,!!g.d]);else krwLamp(o.k,e,e,!!g.d)})}}\n  if(mbkJ)mbkLampAll(mbkJ);try{LSP_HOOKS.refresh()}catch(e){}}"),
]
s = open(P, encoding='utf-8').read()
for a, b in REP:
    if b in s: continue
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b)
M, E = '/* ===== task MBK (', '/* ===== end of task MBK ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXO ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MBK applied')
