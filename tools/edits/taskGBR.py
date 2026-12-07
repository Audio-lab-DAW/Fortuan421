#!/usr/bin/env python3
"""task GBR (Ilja, 7 Dec 2026 00:51): the glass background is a faithful, sharper copy.
1. A see-through canvas under floating glass (the Ducker / sidechain graph: dim fill, bright outline) was copied onto an opaque
   2D canvas that was never cleared, so every refresh laid the dim fill over the last one until it was solid. Now each copy starts
   from the colour the page shows under that canvas (gsmBg, for every canvas, also the docked device glass).
2. Windows show 55 % of the backdrop before its blur (task UV H19); that sharp picture was the first blur level, a quarter of the
   CSS size. The engine now draws a separate sharp copy at device resolution (opt.sharp, capped at opt.sharpMax pixels), only while a
   face uses it, with the canvases uploaded at that size (mipmapped for the blur levels). Page copies (UVP) go from half to full CSS size.
Run: python3 tools/edits/taskGBR.py index.html  (idempotent)"""
import sys

p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
if 'task GBR' in s:
    print('already applied'); sys.exit(0)


def rep(old, new, n=1):
    global s
    c = s.count(old)
    if c != n:
        raise SystemExit('anchor found %d times (want %d): %r' % (c, n, old[:90]))
    s = s.replace(old, new)


# --- engine: options
rep("      maxDpr: o.maxDpr || 2,\n",
    "      maxDpr: o.maxDpr || 2,\n"
    "      sharp: o.sharp != null ? +o.sharp : 0,                   /* task GBR: the backdrop faces see unblurred (clear), in target px per device px (0 = the first blur level) */\n"
    "      sharpMax: o.sharpMax || 4e6,                             /* task GBR: at most this many pixels for that copy */\n")

# --- engine: free the sharp copy with its pyramid
rep("      P.lev.forEach(function (L) { gl.deleteTexture(L.t); gl.deleteFramebuffer(L.f);",
    "      if (P.hi) { gl.deleteTexture(P.hi.t); gl.deleteFramebuffer(P.hi.f); P.hi = null; }   /* task GBR */\n"
    "      P.lev.forEach(function (L) { gl.deleteTexture(L.t); gl.deleteFramebuffer(L.f);")

# --- engine: the sharp copy, after the pyramid with flats
rep("    /* ---------- the blur pyramid ---------- */\n    function build(P, withFlats) {",
    "    /* task GBR: the backdrop the faces show unblurred, drawn again at device resolution (only while a face over flats uses it) */\n"
    "    function sharpen(P) {\n"
    "      var want = false, i, p, w, h, k;\n"
    "      if (opt.sharp > 0) for (i = 0; i < order.length; i++) { p = order[i]; if (p.visible && p.opacity > 0 && p.over === 'flats' && p.clear > 0) { want = true; break; } }\n"
    "      if (!want) { if (P.hi) { gl.deleteTexture(P.hi.t); gl.deleteFramebuffer(P.hi.f); P.hi = null; } return; }\n"
    "      k = Math.min(opt.sharp, Math.sqrt(opt.sharpMax / Math.max(1, W * H))); w = Math.max(2, Math.round(W * k)); h = Math.max(2, Math.round(H * k));\n"
    "      if (!P.hi || P.hi.w !== w || P.hi.h !== h) { if (P.hi) { gl.deleteTexture(P.hi.t); gl.deleteFramebuffer(P.hi.f); } var a = target(w, h); P.hi = { t: a.t, f: a.f, w: w, h: h, div: W / w }; }\n"
    "      var T = P.hi, bc = opt.backdropColor;\n"
    "      gl.disable(gl.BLEND); gl.bindFramebuffer(gl.FRAMEBUFFER, T.f); gl.viewport(0, 0, w, h); gl.clearColor(bc[0], bc[1], bc[2], 1);\n"
    "      if (kind === 'scene') drawScene(T, null);\n"
    "      else {\n"
    "        gl.clear(gl.COLOR_BUFFER_BIT);\n"
    "        var sr = srcRect ? { x: srcRect.x - OX, y: srcRect.y - OY, w: srcRect.w, h: srcRect.h } : { x: 0, y: 0, w: W / D, h: H / D }, sx = w * D / W, sy = h * D / H;\n"
    "        var vx = Math.round(sr.x * sx), vw = Math.max(1, Math.round(sr.w * sx)), vh = Math.max(1, Math.round(sr.h * sy)), vy = h - Math.round(sr.y * sy) - vh;\n"
    "        gl.viewport(vx, vy, vw, vh); gl.useProgram(prog.d.p); gl.bindTexture(gl.TEXTURE_2D, srcH.tex);\n"
    "        gl.uniform2f(prog.d.u.px, 0, 0); gl.uniform1f(prog.d.u.flip, 1); gl.uniform1f(prog.d.u.cw, 4); tri();\n"
    "      }\n"
    "      drawFlats(T);\n"
    "      P.sharp = T.t; stats.sharpDraws = (stats.sharpDraws || 0) + 1; stats.sharpPixels = w * h;\n"
    "    }\n"
    "    /* ---------- the blur pyramid ---------- */\n    function build(P, withFlats) {")

# --- engine: canvases at the sharp size, every copy starts from the colour under the canvas
rep("    function upload(h, s, cssW, cssH) {\n"
    "      try {\n"
    "        var sw = s.width || s.videoWidth, sh = s.height || s.videoHeight, tw, th;\n"
    "        if (!sw || !sh) return 0;\n"
    "        tw = Math.max(2, Math.round(cssW / LV.base)); th = Math.max(2, Math.round(cssH / LV.base));\n"
    "        if (!h.tex) h.tex = tex(0, 0);\n"
    "        gl.bindTexture(gl.TEXTURE_2D, h.tex);\n"
    "        if (sw * sh <= tw * th * 1.5 && !h.bg) {",
    "    function upload(h, s, cssW, cssH, hi) {\n"
    "      try {\n"
    "        var sw = s.width || s.videoWidth, sh = s.height || s.videoHeight, tw, th, hk;\n"
    "        if (!sw || !sh) return 0;\n"
    "        tw = Math.max(2, Math.round(cssW / LV.base)); th = Math.max(2, Math.round(cssH / LV.base));\n"
    "        /* task GBR: a flat for the sharp copy: as many pixels as the screen shows (never more than the canvas has, at most 1.5 M) */\n"
    "        if (hi) { hk = Math.min(D * opt.sharp, sw / Math.max(1, cssW), sh / Math.max(1, cssH)); hk = Math.min(hk, Math.sqrt(1.5e6 / Math.max(1, cssW * cssH))); tw = Math.max(tw, Math.round(cssW * hk)); th = Math.max(th, Math.round(cssH * hk)); }\n"
    "        if (!h.tex) h.tex = tex(0, 0);\n"
    "        gl.bindTexture(gl.TEXTURE_2D, h.tex);\n"
    "        if (sw * sh <= tw * th * 1.5 && !h.bg && (h.alpha || h === srcH)) {")
rep("          if (h.bg) { h.qx.fillStyle = h.bg; h.qx.fillRect(0, 0, tw, th); }   /* task GSM */\n",
    "          if (h.bg) { h.qx.fillStyle = h.bg; h.qx.fillRect(0, 0, tw, th); }   /* task GSM */\n"
    "          else if (!h.alpha) { var bk = opt.backdropColor; h.qx.fillStyle = 'rgb(' + Math.round(bk[0] * 255) + ',' + Math.round(bk[1] * 255) + ',' + Math.round(bk[2] * 255) + ')'; h.qx.fillRect(0, 0, tw, th); }   /* task GBR: never over the last copy */\n")
rep("          gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, h.q);\n        }\n",
    "          gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, h.q);\n        }\n"
    "        /* task GBR: the blur levels read a large flat through its mipmaps (no shimmer); a small one stays plain */\n"
    "        if (hi && tw * th > 4096) { gl.generateMipmap(gl.TEXTURE_2D); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR); }\n"
    "        else gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);\n")

# --- engine: render passes
rep("flats.forEach(function (f) { if (f.source && f.dirty) { if (fdue || !f.tex) { f.ok = !!upload(f, f.source, f.w, f.h); ",
    "flats.forEach(function (f) { if (f.source && f.dirty) { if (fdue || !f.tex) { f.ok = !!upload(f, f.source, f.w, f.h, opt.sharp > 0); ")
rep("if (bDirty || !pyrB) { if (!pyrB) pyrB = makePyr(); build(pyrB, true); bDirty = false; rebuilt = true; }",
    "if (bDirty || !pyrB) { if (!pyrB) pyrB = makePyr(); build(pyrB, true); sharpen(pyrB); bDirty = false; rebuilt = true; }")
rep("if (pyrB) build(pyrB, true); } },",
    "if (pyrB) { build(pyrB, true); sharpen(pyrB); } } },")

# --- floating glass: ask for the sharp copy
rep("maxDpr:2,copyQuality:'medium'/* task GSM */,",
    "maxDpr:2,copyQuality:'medium'/* task GSM */,sharp:1/* task GBR */,")
# --- every canvas under floating glass is laid on the colour under it (it was only the strip's)
rep("const R=glfR(r),bg=gsmStrip(cv)?gsmBg(cv):null;",
    "const R=glfR(r),bg=gbrBg(cv,n)/* task GBR: every canvas (was the strip's only) */;")
# --- the docked device glass the same
rep("if(DVG.flats.get(fk)!==sig){DVG.flats.set(fk,sig);g.setFlat(fk,{rect:fr,radius:2,source:cv});",
    "if(DVG.flats.get(fk)!==sig){DVG.flats.set(fk,sig);g.setFlat(fk,{rect:fr,radius:2,source:cv,bg:gbrBg(cv,performance.now())/* task GBR */});")

# --- helper, next to gsmBg
rep("function gsmFresh(L,W){",
    "/* task GBR: gsmBg kept for a second per canvas (glfSlow reads it four times a second) */\n"
    "function gbrBg(cv,n){if(cv._gbrT&&n-cv._gbrT<1000&&n>=cv._gbrT)return cv._gbrB;cv._gbrT=n;return cv._gbrB=gsmBg(cv)}\n"
    "function gsmFresh(L,W){")

# --- page copies keep their holes and see-through parts (was the Map strip's only): an opaque copy covered the live displays under it
rep("source:T.cv,alpha:T.k==='mp'/* task GSM */}", "source:T.cv,alpha:true/* task GBR: every copy (task GSM: was the Map strip's only) */}")
# --- page copies at full CSS size (was half)
rep("const UVP={on:true,s:.5,", "const UVP={on:true,s:1/* task GBR: was .5 */,")

open(p, 'w', encoding='utf-8').write(s)
print('task GBR applied')
