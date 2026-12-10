#!/usr/bin/env python3
"""task GF 2 (10 Dec 2026): Heavy frosting is CPU light. At Heavy nothing behind the glass is readable (task GF), so the page copies behind windows
(UVP: the transport, device panel, headers painted onto 2D canvases) are painted at a third of the size, at the same refresh rates (task GF 3: Ilja wants no lag). Light and Regular unchanged.
Idempotent. Usage: taskGF2_heavy_lean.py [index.html]"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
MARK = '/* task GF 2: Heavy frosting paints lighter page copies */'
if MARK not in s:
    a = "{const _p=uvPClr;uvPClr=function(k){return +(_p(k)*gfK()).toFixed(3)}}\n"
    if s.count(a) != 1: sys.exit('anchor (run taskGF_heavy_frost.py first)')
    add = MARK + "\nconst GF2={base:null,heavy:{s:.35}/* task GF 3: same refresh rates as Light (Ilja: no lag) */};\n" \
      "function gf2Apply(){try{if(!GF2.base)GF2.base={s:UVP.s,dt:UVP.dt,dtPlay:UVP.dtPlay,dtCv:UVP.dtCv};const H=gleBlur()==='heavy',v=H?GF2.heavy:GF2.base;if(UVP.s===v.s)return;" \
      "UVP.s=v.s;for(const T of UVP.T){T.dirty=true}}catch(e){}}\n" \
      "{const _ga=gleApply;gleApply=function(){const r=_ga.apply(this,arguments);gf2Apply();return r}}\ngf2Apply();\n"
    s = s.replace(a, a + add)
open(p, 'w', encoding='utf-8').write(s)
print('ok')
