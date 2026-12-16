#!/usr/bin/env python3
"""task DFC (Ilja, 16 Dec 2026): device frames. Run from the repo root: python3 tools/edits/dfc/dfc_edit.py
No track colour line on top of a device (only the track box keeps it), no track colour in the section headers (Sampler's SAMPLE / FILTER / AMP),
one inner corner radius for everything inside a device (--dvri) and an outer radius that follows it (--dvro = --dvri + the ~4 px inset), a little
more height (the panel's top padding 5 -> 3 px, the 2 px colour border -> 1 px). Idempotent."""
import re, sys
F = 'index.html'
s = open(F, encoding='utf-8').read()
if 'task DFC' in s:
    print('already applied'); sys.exit(0)
BLOCK = r"""/* ===== task DFC (Ilja, 16 Dec 2026): device frames. Only the track box (.tdev) keeps the track colour line on top; no track colour in section headers;
   inner corners = --dvri for boxes, buttons, selects and screens inside a device, the frame's corners follow them (--dvro = --dvri + the 4 px inset of the
   rail/pictures); the panel's top padding and the colour border give 3 px more height. Plain CSS, no loop: off with UI.dfcOff=true (reload). Edit script tools/edits/dfc/dfc_edit.py ===== */
{const P='html body #fxin#fxin',D=P+' .dev',I=D+':not(.pbx):not(.gridd)',
  css=P+'{--dvri:8px;--dvro:12px}html body #fx:not(.popped) #fxin#fxin{padding-top:3px!important}'
  +D+'{border-radius:var(--dvro)!important}'
  +D+':not(.tdev){border-top-width:1px!important;border-top-color:var(--ln)!important}'
  +D+'.dvf>.devb>.dvrail{border-radius:calc(var(--dvro) - 1px)!important}'
  +D+' :is(button,select,output,.kpre,.abx,.dvtr,.acxTabs,.eqov2,.dspr,.ggrp,.lfdm,.sqchip,.phis,.crxdz,.eqb,.mxbm,.eqc)'
   +':not(.krwLp):not(.ghelp):not(.as-glow){border-radius:var(--dvri)!important}'
  +I+' canvas:is(.viz,.ivz,.kviz,.phiviz,.qsviz,.spfv,.duviz,.eqv){border-radius:var(--dvri)!important}'
  +D+' .spt{color:var(--mut,#8b90a0)!important}';
  if(!(typeof UI==='object'&&UI&&UI.dfcOff)){const st=document.createElement('style');st.id='dfcCss';st.textContent=css;document.head.appendChild(st)}}
"""
anchor = "function spwPreview(n){"
i = s.index(anchor); j = s.index('\n', i) + 1
s = s[:j] + BLOCK + s[j:]
# the glass panel of a rail has the rail's CSS radius (--dvro - 1 = 11), not a fixed 12
old = "radius:R._dvgRad||12,"
assert s.count(old) == 1
s = s.replace(old, "radius:R._dvgRad||(R.classList.contains('dvrail')?11:12),")
open(F, 'w', encoding='utf-8').write(s)
print('applied')
