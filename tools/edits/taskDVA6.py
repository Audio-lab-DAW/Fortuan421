#!/usr/bin/env python3
"""Task DVA 6 (the user, 7 Dec 2026, 02:32: "make the blue a little bit darker blue, so it's easier to see the white on the top logo"):
the Fractal's blue (title, icon, side bar tint) goes from #7fe7ff to #36a6e6.
Run from the repository root: python3 tools/edits/taskDVA6.py   (asserts the anchors; re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if "task DVA 6" in s: sys.exit('already applied')
OLD, NEW = '#7fe7ff', '#36a6e6'
for a in ("function crkMark(){/* task DVA 4", "const W=124,c='#7fe7ff',", ".devh.devh{background:color-mix(in srgb,#7fe7ff 8%,", "LOGO.crk=['#7fe7ff','#7fe7ff',logo,'FRACTAL'];", "logo:['#7fe7ff','#7fe7ff',logo,'FRACTAL'],"):
    assert s.count(a) == 1, (s.count(a), a)
assert s.count(OLD) == 6, s.count(OLD)
s = s.replace(OLD, NEW).replace("function crkMark(){/* task DVA 4", "function crkMark(){/* task DVA 6: a darker blue, so the white of the icon reads; task DVA 4")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
