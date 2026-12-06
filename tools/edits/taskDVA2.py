#!/usr/bin/env python3
"""Task DVA 2 (the user, 6 Dec 2026, pick "1 Ice"): the Fractal title on the side bar without the glow, in ice blue:
thin, wide-spaced upright letters with a hairline beside them; the icon and the bar's tint follow the colour.
Run from the repository root: python3 tools/edits/taskDVA2.py   (asserts unique anchors; re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task DVA 2' in s: sys.exit('already applied')

def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90])
    s = s.replace(a, b)

def span(a, z, new):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90]); assert s.count(z) == 1, (s.count(z), z[:90])
    i, j = s.index(a), s.index(z); assert i < j
    s = s[:i] + new + s[j:]

# the wordmark itself
span("function crkMark(){", "function crkMarks(){", """function crkMark(){/* task DVA 2 (the user's pick "1 Ice", 6 Dec 2026): no glow, no gradient; thin wide-spaced upright letters in ice blue with a hairline beside them */
  return '<svg class="frwm" viewBox="0 0 100 22" width="100" height="22" role="img" aria-label="Fractal"><text x="1" y="14.5" font-family="Inter,-apple-system,system-ui,sans-serif" font-weight="600" font-size="12" letter-spacing="4.2" fill="#7fe7ff">FRACTAL</text><path d="M1 20.5H97" stroke="#7fe7ff" stroke-width="1" opacity=".4"/></svg>'}
""")
# its box: no glow, 100 px long
rep("#fxin svg.frwm{display:block;height:22px;width:82px;filter:drop-shadow(0 0 6px rgba(255,95,162,.35))}",
    "#fxin svg.frwm{display:block;height:22px;width:100px}#fxin .dev:is(.ckd,.pbx-crk).du.ds>.devh.devh{background:color-mix(in srgb,#7fe7ff 8%,rgba(255,255,255,.03))!important}")
rep("#fxin .dev.du.ds>.devh>span.frwmh svg.frwm{position:absolute;left:50%;top:0;width:82px;height:22px;transform-origin:0 0;transform:rotate(-90deg) translate(-82px,-11px)}",
    "#fxin .dev.du.ds>.devh>span.frwmh svg.frwm{position:absolute;left:50%;top:0;width:100px;height:22px;transform-origin:0 0;transform:rotate(-90deg) translate(-100px,-11px)}")
# the icon in the same colour
rep("LOGO.crk=[CRKAC,'#ffb36b',logo,'FRACTAL'];", "LOGO.crk=['#7fe7ff','#7fe7ff',logo,'FRACTAL'];")
rep("logo:[CRKAC,'#ffb36b',logo,'FRACTAL'],", "logo:['#7fe7ff','#7fe7ff',logo,'FRACTAL'],")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
