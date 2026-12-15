#!/usr/bin/env python3
"""Task KRW: dials in one sunk-in screen per row, lit by their own value. Idempotent (block refreshed on re-run):
python3 tools/edits/krw/krw_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
def rep(a, b):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:80] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'krw_block.js'), encoding='utf8').read()
H = '/* ===== task KRW (Ilja'
if H in s:
    i = s.index(H); e = '/* ===== end task KRW ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== task MBS (Ilja'
    assert s.count(a) == 1
    s = s.replace(a, block + a)
rep("l.setAttribute('x2',x.toFixed(2));l.setAttribute('y2',y.toFixed(2))}\n  else if(C.kind==='fd')",
    "l.setAttribute('x2',x.toFixed(2));l.setAttribute('y2',y.toFixed(2));if(window.krwHk)krwHk(el,n,C)/* task KRW: the dial lights its screen's walls */}\n  else if(C.kind==='fd')")
# Ilja 15 Dec 05:40: the light engine drew light for dial screens of tabs that are hidden (visibility:hidden), a ghost band beside the Resonant Matter / Filament sections
rep("box=el=>{const r=el.getBoundingClientRect();if(r.width<3||r.height<3)return null;",
    "box=el=>{const r=el.getBoundingClientRect();if(r.width<3||r.height<3)return null;if((el.classList.contains('krwR')||el.classList.contains('krwLp'))&&el.checkVisibility&&!el.checkVisibility({visibilityProperty:true}))return null/* task KRW: a hidden tab's screens and lamps give and take no light */;")
rep("for(const x of D.querySelectorAll('[data-phpg]'))x.classList.toggle('on',+x.dataset.phpg===k)});",
    "for(const x of D.querySelectorAll('[data-phpg]'))x.classList.toggle('on',+x.dataset.phpg===k);try{LSP_HOOKS.refresh()}catch(e){}/* task KRW: the new tab's dial screens take their light */});")
# Ilja 15 Dec 05:52: a lit button (Mono) lit the old round well of every dial that is not in a row screen (a light ring round the dial). Dials take no light of their own any more; only a screen's sides do.
rep("['.kn>svg',-2.5", "['.kn>svg',0")
# Ilja 15 Dec 05:34: the screens are 1 px deeper: the lit wall band is as wide as the wall is drawn (KRWW 2.5)
rep("el.classList.contains('krwR')?1.5/* task KRW: the row screen's wall, as wide as it is drawn */","el.classList.contains('krwR')?2.5/* task KRW: the row screen's wall, as wide as it is drawn */")
open(P, 'w', encoding='utf8').write(s)
print('ok')
