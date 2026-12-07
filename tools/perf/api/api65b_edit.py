#!/usr/bin/env python3
"""Task API-65 (speed, light engine): the rim highlights (.lspH) are drawn as an SVG path inside their box instead of a
full-width coloured box cut by clip-path:path() (the clip cost Chromium ~3.5 ms of Layerize a playing frame on the runner).
NOT APPLIED (7 Dec): same look (2 of ~22k lit px differ by >20/255) but no measurable gain in 3 interleaved layerize_bisect rounds.
Same pixels: the same path, the same colour, the same fill rule (nonzero), the box still clips what lies outside it."""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
old = """out.push('<i class="lspH" style="'+h.col+'left:0;top:'+px(B.y)+';width:'+px(fx.scrollWidth)+';height:440px;background:'+mix(h.al,10)+';clip-path:path(\\''+h.d+'\\')"></i>')"""
new = """out.push('<i class="lspH" style="'+h.col+'left:0;top:'+px(B.y)+';width:'+px(fx.scrollWidth)+';height:440px"><svg width="100%" height="100%" style="display:block"><path style="fill:'+mix(h.al,10)+'" d="'+h.d+'"/></svg></i>')/* task API-65: an SVG path, not a clipped box (clip-path cost Layerize every frame) */"""
if new in s: print('already applied'); sys.exit(0)
assert s.count(old) == 1, 'anchor not found'
open(p, 'w', encoding='utf-8').write(s.replace(old, new)); print('applied')
