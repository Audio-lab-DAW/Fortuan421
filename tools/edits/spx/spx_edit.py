#!/usr/bin/env python3
"""task SPX (Ilja, 21 Dec 2026): the wireframe axolotl is the splash picture from now on, everywhere it shows:
   the start splash (app window desktop/spl/splash.html and the page's own card #spwCss), the About window and the Settings card.
   The picture is wide (2400 x 1029, about 2.33 : 1) with the axolotl on the LEFT and open water on the right, so the cards take
   the picture's own shape and the name sits on the right: "Fortuan", the version, then AXOLOTL.
   Source: desktop/spl/splash.jpg (made from Ilja's PNG). Re-runnable: run from the repo root, `python3 tools/edits/spx/spx_edit.py`."""
import re, io, base64, os
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
src = Image.open(os.path.join(ROOT, 'desktop/spl/splash.jpg')).convert('RGB')
R = src.size[0] / src.size[1]


def wb(w, q):
    b = io.BytesIO(); src.resize((w, round(w / R)), Image.LANCZOS).save(b, 'WEBP', quality=q, method=6)
    return base64.b64encode(b.getvalue()).decode()


p = os.path.join(ROOT, 'index.html'); t = open(p, encoding='utf-8').read()

# 1) the page's splash card (#spwCss): picture's own shape, name on the right
CARD_OLD = '<div class="spwc"><div class="t"><h1><sup>4<i>:</i>2<i>:</i>1</sup></h1><div class="v">VERSION <span class="spv">'
CARD_NEW = '<div class="spwc"><div class="t"><div class="n">Fortuan</div><div class="v">VERSION <span class="spv">'
TAIL_OLD = '</div><div class="r"><b>AXOLOTL</b><span>·</span><span>ALPHA</span></div></div>'
TAIL_NEW = '</div><div class="r">AXOLOTL</div></div>'
if CARD_OLD in t:
    assert t.count(CARD_OLD) == 3 and t.count(TAIL_OLD) == 3, (t.count(CARD_OLD), t.count(TAIL_OLD))
    t = t.replace(CARD_OLD, CARD_NEW).replace(TAIL_OLD, TAIL_NEW)
assert t.count(CARD_NEW) == 3
i = t.index('<style id="spwCss">'); j = t.index('#spwHand{', i)
a = t.index('.spwc{', i)
css = ('.spwc{grid-area:1/1;place-self:center;position:relative;width:min(1008px,86vw,calc(80vh * %.4f));aspect-ratio:%d/%d;border-radius:12px;overflow:hidden;container-type:inline-size;background:#05090c;box-shadow:0 24px 80px rgba(0,0,0,.6);color:#f5f8f8;font-family:Inter,-apple-system,BlinkMacSystemFont,\'Segoe UI\',system-ui,sans-serif;text-align:left;cursor:default}' % (R, src.size[0], src.size[1])
       + '.spwc::before{content:"";position:absolute;inset:0;background:url(data:image/webp;base64,' + wb(1600, 84) + ') center/cover no-repeat}'
       # task SPX: the name in the open water right of the axolotl, Fortuan just above the picture's faint middle line, version and AXOLOTL under it
       + '.spwc .t{position:absolute;left:62cqw;top:14.2cqw}'
       + '.spwc .n{font-size:6cqw;font-weight:600;line-height:1;letter-spacing:-.05cqw;color:#f2f7f8;text-shadow:0 0 2.4cqw rgba(120,200,215,.22)}'
       + '.spwc .v{margin-top:2.6cqw;font-size:1.28cqw;letter-spacing:.34cqw;color:rgba(170,222,226,.86);font-weight:500}'
       + '.spwc .r{margin-top:.95cqw;font-size:1.28cqw;letter-spacing:.34cqw;color:rgba(214,178,104,.95);font-weight:600}'
       + '.spwc .s{position:absolute;left:62cqw;bottom:3.8cqw;font-size:1.08cqw;letter-spacing:.04cqw;color:rgba(190,215,218,.6)}')
t = t[:a] + css + t[j:]
t = t.replace('/* task SPW 2: the axolotl card of the start splash (same as desktop/spl/splash.html) */', '/* task SPW 2: the axolotl card of the start splash (same as desktop/spl/splash.html); task SPX (21 Dec 2026): the wireframe axolotl, wide card, name on the right */', 1)

# 2) About window: the wide picture, axolotl moved to the right side of the card (the text and features list stay on the left)
ab_old = re.search(r'#splash\.aba \.abaP::before\{content:"";[^}]*\}', t).group(0)
# the picture is 78 % of the card's height, sitting on the card's bottom, so the whole axolotl fits right of the feature list (its left hand ends at ~57 %%
# of the card, the list at 56.7 %%) and below the close button; its left and top edges fade out (a static mask, drawn once)
ab_new = ('#splash.aba .abaP::before{content:"";position:absolute;bottom:0;height:78%%;left:46.2%%;aspect-ratio:%.4f;background-color:#05090c;background-position:center;background-size:cover;background-repeat:no-repeat;'
          'filter:brightness(1.12) saturate(1.05);-webkit-mask-image:linear-gradient(90deg,transparent,#000 12%%),linear-gradient(180deg,transparent,#000 16%%);-webkit-mask-composite:source-in;'
          'mask-image:linear-gradient(90deg,transparent,#000 12%%),linear-gradient(180deg,transparent,#000 16%%);mask-composite:intersect}' % R)
t = t.replace(ab_old, ab_new, 1)
t = re.sub(r'(<script type="text/plain" id="abaImgData">)[^<]*(</script>)', lambda m: m.group(1) + wb(2400, 82) + m.group(2), t, count=1)

# 3) Settings card (task SXA): boxes measured on the new picture, its shape, a lighter filter (the new picture is not dark)
SX = [
    ('BOX:{whole:[.502,.275,.392,.512,.698],head:[.506,.275,.285,.29,.647]}', 'BOX:{whole:[.104,.102,.402,.76,.305],head:[.21,.102,.29,.43,.355]}'),
    ('/* where the axolotl is in the picture (fractions of the 960 x 600 JPEG): x, y, width, height, centre x */', '/* where the axolotl is in the picture (fractions of the splash picture, task SPX wireframe axolotl): x, y, width, height, centre x */'),
    ('.sxaA{position:absolute;aspect-ratio:1.6;background-color:#030608;', '.sxaA{position:absolute;aspect-ratio:%.4f;background-color:#04080b;' % R),
    ('filter:brightness(1.6) saturate(1.08)}', 'filter:brightness(1.12) saturate(1.05)}'),
    ('calc((100cqw - 2*var(--mx)) / (1.6*var(--bw)))', 'calc((100cqw - 2*var(--mx)) / (%.4f*var(--bw)))' % R),
    ('left:calc(50cqw - 1.6*var(--cx)*var(--ih))', 'left:calc(50cqw - %.4f*var(--cx)*var(--ih))' % R),
    ('background:linear-gradient(90deg,#030608 0%,rgba(3,6,8,0) 22%,rgba(3,6,8,0) 78%,#030608 100%),linear-gradient(0deg,#030608 0%,rgba(3,6,8,0) 34%)}',
     'background:linear-gradient(90deg,#04080b 0%,rgba(4,8,11,0) 22%,rgba(4,8,11,0) 78%,#04080b 100%),linear-gradient(0deg,#04080b 0%,rgba(4,8,11,0) 34%),linear-gradient(180deg,#04080b 0%,rgba(4,8,11,0) 18%)}'),
    ('left:calc(50cqw - 1.6*.672*var(--ih));top:calc(8px - .275*var(--ih))', 'left:calc(50cqw - %.4f*.305*var(--ih));top:calc(8px - .102*var(--ih))' % R),
    ('background-size:cover;background-position:78% 30%}', 'background-size:cover;background-position:16% 30%}'),
]
for fp in (p, os.path.join(ROOT, 'tools/edits/sxa/sxa_block.js')):
    s = t if fp == p else open(fp, encoding='utf-8').read()
    for o, n in SX:
        if o in s: s = s.replace(o, n)
        else: assert n in s, (fp, o[:60])
    if fp == p: t = s
    else: open(fp, 'w', encoding='utf-8').write(s)
ac = os.path.join(ROOT, 'tools/edits/aba/aba.css'); s = open(ac, encoding='utf-8').read()
m = re.search(r'#splash\.aba \.abaP::before\{content:"";[^}]*\}', s); s = s.replace(m.group(0), ab_new); open(ac, 'w', encoding='utf-8').write(s)
open(p, 'w', encoding='utf-8').write(t); print('ok', round(R, 4))
