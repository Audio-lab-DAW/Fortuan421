#!/usr/bin/env python3
"""task SPX 4 (Ilja, 21 Dec 2026): the splash looks like the Settings card: the tall wireframe axolotl in the water (desktop/spl/splash.jpg,
   Ilja's high-res render cropped in so the axolotl is larger: x 214-1780, y 82-1751 of the 1982 x 2112 original), the axolotl centred and a
   little high, and under it "Fortuan", 4 : 2 : 1 and "v<version> · Axolotl", centred. Replaces the wide splash of task SPX (PR 1034).
   Order when re-running everything: spx_edit.py, spx_black.py, then this one. Run from the repo root."""
import io, base64, os
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
src = Image.open(os.path.join(ROOT, 'desktop/spl/splash.jpg')).convert('RGB')
W0, H0 = src.size
b = io.BytesIO(); src.resize((1000, round(1000 * H0 / W0)), Image.LANCZOS).save(b, 'WEBP', quality=84, method=6)
DATA = base64.b64encode(b.getvalue()).decode()

# the text, in container units (100cqw = the card's width), shared by the page card and the splash window
TXT = ('{P}::after{{content:"";position:absolute;inset:0;background:linear-gradient(0deg,rgba(3,7,10,.9) 0%,rgba(3,7,10,.62) 24%,rgba(3,7,10,0) 44%)}}'
       '{P} .t{{position:absolute;z-index:1;left:0;right:0;top:72.6cqw;display:flex;flex-direction:column;align-items:center;text-align:center}}'
       '{P} .n{{font-size:8.6cqw;font-weight:700;line-height:1;letter-spacing:-.06cqw;color:#f4f7f8}}'
       '{P} .d{{margin-top:2.6cqw;font-size:3.6cqw;font-weight:500;line-height:1;letter-spacing:2.3cqw;margin-right:-2.3cqw;color:#9fd3d6}}'
       '{P} .v{{margin-top:2cqw;font-size:3cqw;font-weight:500;line-height:1;letter-spacing:.12cqw;color:rgba(170,215,220,.88)}}'
       '{P} .s{{position:absolute;z-index:1;left:0;right:0;bottom:3.4cqw;text-align:center;font-size:1.9cqw;letter-spacing:.06cqw;color:rgba(190,215,218,.55)}}')

p = os.path.join(ROOT, 'index.html'); t = open(p, encoding='utf-8').read()
# 1) markup (three copies): Fortuan / 4 : 2 : 1 / v<version> · Axolotl
A_OLD = '<div class="spwc"><div class="t"><div class="n">Fortuan</div><div class="v">VERSION <span class="spv">'
A_NEW = '<div class="spwc"><div class="t"><div class="n">Fortuan</div><div class="d">4:2:1</div><div class="v">v<span class="spv">'
B_OLD = '</span></div><div class="r">AXOLOTL</div></div>'
B_NEW = '</span> · Axolotl</div></div>'
if A_OLD in t:
    assert t.count(A_OLD) == 3 and t.count(B_OLD) == 3
    t = t.replace(A_OLD, A_NEW).replace(B_OLD, B_NEW)
assert t.count(A_NEW) == 3 and t.count(B_NEW) == 3
# 2) the card's CSS (#spwCss): the picture's own shape, centred in the window
i = t.index('<style id="spwCss">'); a = t.index('.spwc{', i); j = t.index('#spwHand{', i)
css = ('.spwc{grid-area:1/1;place-self:center;position:relative;width:min(600px,80vw,calc(82vh * %d / %d));aspect-ratio:%d/%d;border-radius:12px;overflow:hidden;container-type:inline-size;background:#05090c;box-shadow:0 24px 80px rgba(0,0,0,.6);color:#f5f8f8;font-family:Inter,-apple-system,BlinkMacSystemFont,\'Segoe UI\',system-ui,sans-serif;text-align:left;cursor:default}' % (W0, H0, W0, H0)
       + '.spwc::before{content:"";position:absolute;inset:0;background:url(data:image/webp;base64,' + DATA + ') center/cover no-repeat}'
       + TXT.format(P='.spwc'))
t = t[:a] + css + t[j:]
open(p, 'w', encoding='utf-8').write(t)

# 3) the app's splash window
p = os.path.join(ROOT, 'desktop/spl/splash.html'); s = open(p, encoding='utf-8').read()
a = s.index('/* task SPX'); b2 = s.index('</style>')
s = s[:a] + ('/* task SPX 4 (Ilja, 21 Dec 2026): like the Settings card: the tall axolotl picture in its own shape (600 x %d), the axolotl centred and a little high,\n'
             '   Fortuan / 4 : 2 : 1 / v<version> · Axolotl centred under it. No filter on the picture. */\n' % round(600 * H0 / W0)
             + '.c{position:relative;width:600px;aspect-ratio:%d/%d;container-type:inline-size;border-radius:12px;overflow:hidden;background:#05090c;\n' % (W0, H0)
             + 'transition:opacity .75s ease .05s,transform .8s cubic-bezier(.3,.6,.3,1)}\n'
             + ".c::before{content:'';position:absolute;inset:0;background:url(splash.jpg) center/cover no-repeat}\n.c.out{opacity:0;transform:scale(1.22)}\n"
             + TXT.format(P='.c').replace('}', '}\n') + '.s{transition:opacity .18s}\n.s.f{opacity:.25}\n') + s[b2:]
o = s[s.index('<div class="t">'):s.index('<div class="s"')]
s = s.replace(o, '<div class="t"><div class="n">Fortuan</div><div class="d">4:2:1</div>\n<div class="v" id="v">Axolotl</div></div>\n')
s = s.replace("document.getElementById('v').textContent='VERSION '+(q.get('v')||'');", "document.getElementById('v').textContent=(q.get('v')?'v'+q.get('v')+' · ':'')+'Axolotl';")
assert "'v'+q.get('v')+' · '" in s
o = s[s.index('function fit(){'):s.index("addEventListener('resize',fit)")]
s = s.replace(o, "function fit(){var k=Math.min(1,innerWidth/736,innerHeight/784);   /* task SPX 4: the card (600 x %d) plus room for the 1.22x dive; shrinks on small screens so nothing is cut */document.getElementById('k').style.transform='translate(-50%%,-50%%) scale('+(k>0?k:1)+')'}\nfit();" % round(600 * H0 / W0))
s = s.replace('<div id="k" style="transform-origin:center">', '<div id="k" style="position:absolute;left:50%;top:50%;transform-origin:center">')   # centred even when the window is smaller than the card
open(p, 'w', encoding='utf-8').write(s)
p = os.path.join(ROOT, 'desktop/spl-window.js'); s = open(p, encoding='utf-8').read()
o = s[s.index('const W = '):s.index('\n', s.index('const W = '))]
s = s.replace(o, "const W = 736, H = 784;   // task SPX 4 (Ilja, 21 Dec 2026): the tall axolotl card (600 x %d) with room for the 1.22x dive; never more than 80%% of the screen (task SPC below)" % round(600 * H0 / W0))
open(p, 'w', encoding='utf-8').write(s)
print('ok', W0, H0)
