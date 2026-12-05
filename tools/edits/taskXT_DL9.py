"""Task XT-DL9: customisation file (save and open as one file). Re-runnable.  python3 tools/edits/taskXT_DL9.py [index.html]"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(HERE, 'taskXT_DL9_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
MARK = '/* ===================== CUSTOMISATION FILE (v0.'
if MARK in s:
    a = s.index(MARK); b = s.index('XT_HOOKS.customise=', a); b = s.index('\n', b) + 1
    s = s[:a] + B + s[b:]; print('block replaced')
else:
    anc = "XT_HOOKS.share={canon:xtIcCanon,seal:xtIcSeal,verify:xtIcVerify,offer:xtIcOffer,key:xtIcKey,sum:xtIcSum};\n"
    assert s.count(anc) == 1
    s = s.replace(anc, anc + B)
    css = "#xtWs .xtcfoot span{flex:1 1 200px}"
    assert s.count(css) == 1
    s = s.replace(css, css + "#xtWs .xtcfoot .xtcf{flex:0 0 auto;display:flex;gap:6px}")
    v = "const VERSION='0.716'"
    assert s.count(v) == 1
    s = s.replace(v, "const VERSION='0.717'")
open(P, 'w', encoding='utf-8').write(s)
