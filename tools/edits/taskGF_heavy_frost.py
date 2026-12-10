#!/usr/bin/env python3
"""task GF (10 Dec 2026): Frosting really frosts. Ilja: at Frosting Heavy the background behind the Settings window was still sharp and readable.
Cause: windows/sheets (UVP.clr .55) and the header glass (UVG.clr .72) mix an unblurred copy of the background into the glass (task GBR 'clear'),
whatever the Frosting choice. Now that clear mix follows Frosting: Light keeps it, Regular 40 %, Heavy none (pure blur; the sharp copy is not
even made, so Heavy costs less). Idempotent. Usage: taskGF_heavy_frost.py [index.html]"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
MARK = '/* task GF: the clear mix follows Frosting */'
if MARK not in s:
    a = "function uvPClr(k){"
    i = s.index(a); j = s.index('\n', i)
    if s.count(a) != 1 or s.count("function uvHgClr(){") != 1: sys.exit('anchor')
    s = s[:j+1] + MARK + "\nconst GF_K={light:1,regular:.4,heavy:0};function gfK(){try{const k=GF_K[gleBlur()];return k==null?1:k}catch(e){return 1}}\n" \
        "{const _p=uvPClr;uvPClr=function(k){return +(_p(k)*gfK()).toFixed(3)}}\n{const _h=uvHgClr;uvHgClr=function(){return +(_h()*gfK()).toFixed(3)};try{UV_HOOKS.hgClear=uvHgClr}catch(e){}}\n" + s[j+1:]
open(p, 'w', encoding='utf-8').write(s)
print('ok')
