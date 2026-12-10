#!/usr/bin/env python3
"""Task MXK (Ilja, 10 Dec 2026): Mixer drawing and zoom stalls. Inserts mxk_block.js (beside this file) before the live fix marker
(inside the main block, so it can wrap the block's own functions) and makes two small edits. Run again after editing the block:
the old block is replaced and the edits are not doubled."""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read(); blk = open(os.path.join(HERE, 'mxk_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = re.sub(r"/\* ===== task MXK \(Ilja.*?/\* ===== end task MXK ===== \*/\n", lambda m: '', s, flags=re.S)
END = '/* ===== live fix 6 Dec (inside the main block, so the wrappers reach the block\'s own functions) ===== */'
assert s.count(END) == 1; s = s.replace(END, blk + END)
def rep(old, new):
    global s
    if new in s: return
    assert s.count(old) == 1, (old[:70], s.count(old)); s = s.replace(old, new)
# 3: the compact-size switch rebuilds the headers only
rep("LFHG.rhq=setTimeout(()=>{LFHG.rhq=0;try{renderHeaders()}catch(e){console.error(e)}},0)",
    "LFHG.rhq=setTimeout(()=>{LFHG.rhq=0;try{if(window.MXK_HOOKS)MXK_HOOKS.hdrOnly(renderHeaders);else renderHeaders()}catch(e){console.error(e)}},0)/* task MXK: the Mixer did not change */")
# 5: drawMixer first in the frame (before the arrangement, clock and transform writes); UI.mxkOrd=false = old place
rep("const PFXO=UI.pfxOrd!==false;if(vz&&PFXO){drawViz();drawKick();drawPads();drawIV()}",
    "const PFXO=UI.pfxOrd!==false;if(vz&&PFXO){drawViz();drawKick();drawPads();drawIV()}if(window.MXK_HOOKS&&MXK_HOOKS.early())drawMixer();/* task MXK: the Mixer first too */")
rep("if(vz&&!PFXO){drawViz();drawKick();drawPads();drawIV()}drawMixer();",
    "if(vz&&!PFXO){drawViz();drawKick();drawPads();drawIV()}if(!(window.MXK_HOOKS&&MXK_HOOKS.done()))drawMixer();")
open(P, 'w', encoding='utf-8').write(s); print('task MXK edit ok')
