#!/usr/bin/env python3
"""Task XLT (15 Dec 2026): Extra light mode. Idempotent: python3 tools/edits/xlt/xlt_edit.py [index.html]
Inserts xlt_block.js right after task MXO (same block, so it can wrap MXO's helpers)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'xlt_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task XLT (', '/* ===== end of task XLT ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXO ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
# the canvas half-resolution switch must be in place before any canvas is sized: a getter on devicePixelRatio at the very top
EARLY = "/* task XLT: Extra light draws canvases at 1x on a Retina screen (UI.xltDpr=false keeps them sharp); XLT_DPR0() = the real ratio */(function(){try{var u=JSON.parse(localStorage.getItem('audiolab-ui')||'{}');window.__xltDpr=u.xlt===true&&u.xltDpr!==false;var d=Object.getOwnPropertyDescriptor(window,'devicePixelRatio')||Object.getOwnPropertyDescriptor(Window.prototype,'devicePixelRatio');if(!d||!d.get)return;window.XLT_DPR0=function(){return d.get.call(window)};Object.defineProperty(window,'devicePixelRatio',{configurable:true,enumerable:true,get:function(){var r=d.get.call(window);return window.__xltDpr?Math.min(r,1):r},set:function(){}})}catch(e){}})();\n"
if 'task XLT: Extra light draws canvases at 1x' not in s:
    A = '<script>\n'
    assert s.startswith(A) or s.count(A) >= 1
    i = s.index(A) + len(A); s = s[:i] + EARLY + s[i:]
OLD = 'devicePixelRatio>=1.5||st.now===1'
if OLD in s: s = s.replace(OLD, '(window.XLT_DPR0?XLT_DPR0():devicePixelRatio)>=1.5||st.now===1')
open(P, 'w', encoding='utf-8').write(s)
print('task XLT applied')
