#!/usr/bin/env python3
"""Task BAK (15 Dec 2026): bake static drawing. Idempotent: python3 tools/edits/bak/bak_edit.py [index.html]
Inserts bak_block.js right after task MXF (same main-script block)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'bak_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task BAK (', '/* ===== end of task BAK ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXF ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
# Solid: the arrangement canvas is made opaque (alpha:false) at its first getContext, so the compositor can skip what lies under it.
# Context attributes are fixed at the first call, so this sits at the very top of the first script and reads the saved settings.
EARLY = "/* task BAK Solid: the arrangement canvas #arr is opaque (it paints every pixel itself; holes for the glass are a clip-path), so it is made with alpha:false and the compositor can skip the full-size glass canvas under it. UI.bakSolid=false (or UI.bakX=false) = transparent as before, from the next start */(function(){try{var u=JSON.parse(localStorage.getItem('audiolab-ui')||'{}');if(u.bakSolid===false||u.bakX===false)return;var g=HTMLCanvasElement.prototype.getContext;window.__bakSolid=0;HTMLCanvasElement.prototype.getContext=function(t,o){if(t==='2d'&&this.id==='arr'&&!window.__bakSolid){window.__bakSolid=1;o=Object.assign({},o||{},{alpha:false})}return g.call(this,t,o)}}catch(e){}})();\n"
if 'task BAK Solid:' not in s:
    A = '<script>\n'
    i = s.index(A) + len(A); s = s[:i] + EARLY + s[i:]
open(P, 'w', encoding='utf-8').write(s)
print('task BAK applied')
