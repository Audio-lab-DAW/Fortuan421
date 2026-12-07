#!/usr/bin/env python3
"""Task PR2 speed-up 1 (7 Dec 2026): the glass engine's sharp copy (task GBR) is drawn only under the faces that use it.
sharpen() redrew the whole canvas (scene + every flat, up to 4 million device pixels) on every backdrop change, i.e. every frame
while the song plays with a floating glass window open. The faces only ever sample that copy inside their own outline (the lens
moves samples inward), so the copy is now drawn inside each such face plus a margin (the blur margin the area cull of the first
pyramid already uses, at least 16 css px). Same pixels where they are seen; the rest of the copy is left as it was (never read)."""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
def rep(old, new):
    global s
    if new in s: return
    assert s.count(old) == 1, old[:90]; s = s.replace(old, new)
rep("""      var T = P.hi, bc = opt.backdropColor;
      gl.disable(gl.BLEND); gl.bindFramebuffer(gl.FRAMEBUFFER, T.f); gl.viewport(0, 0, w, h); gl.clearColor(bc[0], bc[1], bc[2], 1);
      if (kind === 'scene') drawScene(T, null);
      else {
        gl.clear(gl.COLOR_BUFFER_BIT);""", """      var T = P.hi, bc = opt.backdropColor, srs = sharpRegs();
      gl.disable(gl.BLEND); gl.bindFramebuffer(gl.FRAMEBUFFER, T.f); gl.viewport(0, 0, w, h); gl.clearColor(bc[0], bc[1], bc[2], 1);
      if (kind === 'scene') drawScene(T, srs);
      else {
        each(srs, T, function () { gl.clear(gl.COLOR_BUFFER_BIT); });""")
rep("""        gl.uniform2f(prog.d.u.px, 0, 0); gl.uniform1f(prog.d.u.flip, 1); gl.uniform1f(prog.d.u.cw, 4); tri();
      }
      drawFlats(T);
      P.sharp = T.t;""", """        gl.uniform2f(prog.d.u.px, 0, 0); gl.uniform1f(prog.d.u.flip, 1); gl.uniform1f(prog.d.u.cw, 4); each(srs, T, tri);
      }
      if (srs) { each(srs, T, function () { drawFlats(T); }); stats.sharpCut = (stats.sharpCut || 0) + 1; } else drawFlats(T);
      P.sharp = T.t;""")
rep("""    /* task GBR: the backdrop the faces show unblurred, drawn again at device resolution (only while a face over flats uses it) */
    function sharpen(P) {""", """    /* task PR2 (7 Dec 2026): the sharp copy is read only inside the faces that use it (the lens moves samples inward): draw it there only,
       with the blur margin regions() uses (at least 16 css px). null = the whole canvas (most of it under such faces anyway). */
    function sharpRegs() {
      if (!opt.regionCull) return null;
      var pl = plan(), M = Math.max(16, 8 * pl[pl.length - 1]) * D, out = [], area = 0, i, p, x0, y0, x1, y1, j, a, b, hit;
      for (i = 0; i < order.length; i++) {
        p = order[i]; if (!(p.visible && p.opacity > 0 && p.over === 'flats' && p.clear > 0)) continue;
        x0 = Math.max(0, Math.floor((p.x - OX) * D - M)); y0 = Math.max(0, Math.floor((p.y - OY) * D - M)); x1 = Math.min(W, Math.ceil((p.x - OX + p.w) * D + M)); y1 = Math.min(H, Math.ceil((p.y - OY + p.h) * D + M));
        if (x1 > x0 && y1 > y0) out.push([x0, y0, x1, y1]);
      }
      /* overlapping boxes become their common box (each pixel is drawn once: the copy is opaque, a second pass over it would be the same) */
      do { hit = false; for (i = 0; i < out.length && !hit; i++) for (j = i + 1; j < out.length; j++) { a = out[i]; b = out[j];
        if (a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]) { out[i] = [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[2], b[2]), Math.max(a[3], b[3])]; out.splice(j, 1); hit = true; break; } } } while (hit);
      for (i = 0; i < out.length; i++) { a = out[i]; area += (a[2] - a[0]) * (a[3] - a[1]); out[i] = [a[0], a[1], a[2] - a[0], a[3] - a[1]]; }
      return !out.length || area > 0.8 * W * H ? null : out;
    }
    /* task GBR: the backdrop the faces show unblurred, drawn again at device resolution (only while a face over flats uses it) */
    function sharpen(P) {""")
open(P, 'w', encoding='utf-8').write(s); print('PR2 glass edit applied to', P)
