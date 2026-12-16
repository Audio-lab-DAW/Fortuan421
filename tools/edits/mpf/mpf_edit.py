#!/usr/bin/env python3
"""Task MPF (Ilja 16 Dec 2026): Mixer moves only by its tab again; the pinned Master really stays in view.
   python3 tools/edits/mpf/mpf_edit.py [index.html]   (idempotent)"""
import sys, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
# 1) remove task MDG's grab-from-empty-background listener (the group bridge / empty top moved the window while scrolling)
a = s.find("/* task MDG (Ilja 16 Dec): the Mixer also moves when grabbed")
if a >= 0:
    b = s.index("w.addEventListener('pointerdown',e=>{", a)
    # the listener ends right before "w.querySelector('.fwx').innerHTML="
    end = s.index("w.querySelector('.fwx').innerHTML=", b)
    s = s[:a] + "/* task MPF (Ilja 16 Dec): the Mixer moves only when grabbed by its tab again (task MDG's grab from the empty background is gone: grabbing the group bridge moved the window while scrolling) */" + s[end:]
# 2) the pinned Master stays sticky even when it, or the channel just left of it, is selected
BLOCK = """/* ===== task MPF (Ilja 16 Dec 2026): a pinned Master that did not stay in view =====
   Cause: the selection look gives the selected strip and the strip right after it position:relative (html body #mixWin .mx.sel / .mx.sel+.mx),
   and that selector is stronger than the Master's position:sticky. So with the Master selected, or the last channel selected, the pin button
   showed pinned but the Master scrolled with the channels. One CSS rule, nothing runs. */
{const st=document.createElement('style');st.id='mpfCss';st.textContent='html body #mixWin:not(.mxunpin) .mxs>.mx.master{position:sticky!important}';document.head.appendChild(st)}
/* ===== end of task MPF ===== */
"""
if '/* ===== task MPF (' not in s:
    anchor = "/* ===== end of task CVA ===== */\n"
    i = s.index(anchor) + len(anchor)
    s = s[:i] + BLOCK + s[i:]
open(F, 'w', encoding='utf-8').write(s)
print('MPF applied')
