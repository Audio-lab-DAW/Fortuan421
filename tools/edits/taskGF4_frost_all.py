#!/usr/bin/env python3
"""task GF 4 (10 Dec 2026): every Frosting frosts. Ilja (Chrome 158, Mac): at Light and Regular the background behind Settings stayed readable.
Causes: (1) the clear mix (an unblurred copy mixed into windows and header glass, task GBR) was still 100 % of .55 at Light and 40 % at Regular;
(2) Light blurred with one quarter-size level only. Now no clear mix at any Frosting (GF_K all 0; the sharp copy is not even drawn), and one level
deeper per preset: Light = what Regular was, Regular = what Heavy was, Heavy one level more. Idempotent. Usage: taskGF4_frost_all.py [index.html]"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new):
    global s
    if new in s: return
    if s.count(old) != 1: sys.exit('anchor: ' + old)
    s = s.replace(old, new)
rep("var BLUR = { light: 2, regular: 3, heavy: 4 };", "var BLUR = { light: 3, regular: 4, heavy: 5 };   /* task GF 4: one level deeper each (was 2, 3, 4) */")
rep("const GF_K={light:1,regular:.4,heavy:0}", "const GF_K={light:0,regular:0,heavy:0}/* task GF 4: frosted at every Frosting (was 1, .4, 0) */")
open(p, 'w', encoding='utf-8').write(s)
print('ok')
