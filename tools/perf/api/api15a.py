#!/usr/bin/env python3
"""Task API row 15a (7 Dec 2026): the glass engine's flats pyramid (the blur of the backdrop with the fed canvases, e.g. the mixer's meters,
used only by faces with over:'flats') is built only around those faces, with the same blur margin regions() uses for the plain pyramid.
Before: build(P, true) always ran over the whole canvas (3840x1993 at the user's size with the mixer open), every frame while playing.
Same pixels inside the faces; the rest of that pyramid is never sampled. Re-runnable: python3 tools/perf/api/api15a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 15a' in s: print('already in'); sys.exit(0)
assert 'function apiFlatRegs' not in s
def rep(a, b):
    global s
    assert s.count(a) == 1, 'anchor: ' + a[:90]
    s = s.replace(a, b, 1)
rep("    /* task GBR: the backdrop the faces show unblurred, drawn again at device resolution (only while a face over flats uses it) */\n    function sharpen(P) {",
"""    /* task API 15a (7 Dec 2026): the flats pyramid only around the faces that read it (over 'flats'), with regions()'s blur margin; overlapping boxes
       joined; null = the whole canvas (no such face, or they cover most of it). Same pixels inside the faces. */
    function apiFlatRegs() {
      if (!opt.regionCull) return null;
      var pl = plan(), M = 8 * pl[pl.length - 1] * D, out = [], area = 0, i, j, p, a, b, hit, x0, y0, x1, y1;
      for (i = 0; i < order.length; i++) {
        p = order[i]; if (!(p.visible && p.opacity > 0 && p.over === 'flats')) continue;
        x0 = Math.max(0, Math.floor((p.x - OX) * D - M)); y0 = Math.max(0, Math.floor((p.y - OY) * D - M)); x1 = Math.min(W, Math.ceil((p.x - OX + p.w) * D + M)); y1 = Math.min(H, Math.ceil((p.y - OY + p.h) * D + M));
        if (x1 > x0 && y1 > y0) out.push([x0, y0, x1, y1]);
      }
      do { hit = false; for (i = 0; i < out.length && !hit; i++) for (j = i + 1; j < out.length; j++) { a = out[i]; b = out[j];
        if (a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]) { out[i] = [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[2], b[2]), Math.max(a[3], b[3])]; out.splice(j, 1); hit = true; break; } } } while (hit);
      for (i = 0; i < out.length; i++) { a = out[i]; area += (a[2] - a[0]) * (a[3] - a[1]); out[i] = [a[0], a[1], a[2] - a[0], a[3] - a[1]]; }
      return !out.length || area > 0.8 * W * H ? null : out;
    }
    /* task GBR: the backdrop the faces show unblurred, drawn again at device resolution (only while a face over flats uses it) */
    function sharpen(P) {""")
rep("var L = P.lev, m = L.length, rs = withFlats ? null : regs, i, t, l0 = L[0], bc = opt.backdropColor;",
    "var L = P.lev, m = L.length, rs = withFlats ? apiFlatRegs()/* task API 15a */ : regs, i, t, l0 = L[0], bc = opt.backdropColor;\n      if (withFlats && rs) stats.flatCut = (stats.flatCut || 0) + 1;")
rep("      if (withFlats) drawFlats(l0);\n      /* 2: down */",
    "      if (withFlats) { if (rs) each(rs, l0, function () { drawFlats(l0); }); else drawFlats(l0); }/* task API 15a */\n      /* 2: down */")
open(f, 'w', encoding='utf-8').write(s); print('ok')
