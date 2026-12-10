#!/usr/bin/env python3
"""task GZ (10 Dec 2026): glass engines draw at the real screen pixels when the UI size (CSS zoom on <html>) is not 100 %.
The engine sized its canvases as clientWidth * devicePixelRatio, but clientWidth is in unzoomed CSS px, so at UI size 170 %
on a 1x 4K screen the glass was drawn at 1/1.7 of the screen's pixels and stretched: soft, blocky glass in the Mac app.
Now: device px per canvas px = devicePixelRatio * ZOOM (capped by maxDpr), and a UI size change resizes the engines.
Idempotent. Usage: taskGZ_glass_zoom.py [index.html]"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, n=1):
    global s
    if new in s: return
    c = s.count(old)
    if c != n: sys.exit('anchor count %d != %d: %s' % (c, n, old[:80]))
    s = s.replace(old, new)
# engine option + resize
rep("      dpr: o.dpr || 0,                                         /* 0 = follow the screen */\n",
    "      dpr: o.dpr || 0,                                         /* 0 = follow the screen */\n"
    "      zoom: typeof o.zoom === 'function' ? o.zoom : null,      /* task GZ: the page's CSS zoom (UI size); device px per canvas px = devicePixelRatio * zoom */\n")
rep("var d = dpr || opt.dpr || Math.min(opt.maxDpr, root.devicePixelRatio || 1), w, h;",
    "var z = 1; if (opt.zoom) { try { z = +opt.zoom() || 1; } catch (e) { z = 1; } }\n"
    "        var d = dpr || opt.dpr || Math.min(opt.maxDpr, (root.devicePixelRatio || 1) * z), w, h;")
# the three engines in the app
rep("AudioLabGlass.create(c,{level:'glass',lens:gleLens(),blur:gleBlur(),maxDpr:2,",
    "AudioLabGlass.create(c,{level:'glass',lens:gleLens(),blur:gleBlur(),maxDpr:2,zoom:ZF/* task GZ */,")
rep("AudioLabGlass.create(c,{level:GLE.lv==='light'?'light':'glass',lens:gleLens(),blur:gleBlur(),maxDpr:2,",
    "AudioLabGlass.create(c,{level:GLE.lv==='light'?'light':'glass',lens:gleLens(),blur:gleBlur(),maxDpr:2,zoom:ZF/* task GZ */,", 2)
# a UI size change resizes every glass engine (the canvas box may keep its size in unzoomed px)
anchor = "{const _s=applyScale;applyScale=function(){const r=_s.apply(this,arguments);try{if(AS4CK.ck){AS4CK.ck.resize();as4cKick()}}catch(e){}return r}}"
rep(anchor, anchor + "\n/* task GZ: glass engines follow the UI size (devicePixelRatio * ZOOM) */\n"
    "{const _s=applyScale;applyScale=function(){const r=_s.apply(this,arguments);try{const E=[GLE.g,...GLF.L.map(L=>L&&L.g)];if(typeof DVG==='object'&&DVG)E.push(DVG.g);for(const g of E)if(g&&g.resize)g.resize();dirty=true}catch(e){}return r}}")
open(p, 'w', encoding='utf-8').write(s)
print('ok')
