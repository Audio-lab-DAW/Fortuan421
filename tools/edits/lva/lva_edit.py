#!/usr/bin/env python3
"""Task LVA: LIVE button next to the Mixer, quiet assistant button. Idempotent (the block is refreshed on a re-run):
python3 tools/edits/lva/lva_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lva_block.js'), encoding='utf8').read()
if '/* ===== task LVA (Ilja' in s:
    i = s.index('/* ===== task LVA (Ilja'); e = '/* ===== end task LVA ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end of task LVM ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
def rep(a, b):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:70] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
# light engine hook: a lamp can ask for a longer throw (data-lsp-far, 1 to 4), so the small sun of the Fortuan mark reaches the assistant button
rep("function lspS0(L,far){return(6+L.span*.3)*far}", "function lspS0(L,far){return(6+L.span*.3)*far*(L.far||1)}")
rep("const d=el.dataset;if(+d.lspBoost>1)b.pow*=+d.lspBoost;", "const d=el.dataset;if(+d.lspFar>1)b.far=Math.min(4,+d.lspFar);/* task LVA: a longer throw for a small lamp */if(+d.lspBoost>1)b.pow*=+d.lspBoost;")
# LVA 3: the AI speaks as the axolotl
rep("AISYS=()=>`You are the assistant built into Fortuan, a browser DAW. ", "AISYS=()=>`You are the assistant built into Fortuan, a browser DAW. In the app you appear as a friendly axolotl (Fortuan's mascot; release 1 is named Axolotl): a light axolotl touch now and then is welcome, but stay short, plain and useful. ")
open(P, 'w', encoding='utf8').write(s)
print('ok')
