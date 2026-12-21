#!/usr/bin/env python3
"""task SPX 3 (Ilja, 21 Dec 2026): the Settings card (bottom left of Settings) and the About window use the wireframe axolotl on BLACK
   (tools/edits/spx/axolotl-black.jpg, same composition as the splash picture); the splash keeps the water picture.
   The Settings card's axolotl is zoomed in (4 px above the gills instead of 40), still 14 px above the name.
   The picture is stored once (#abaImgData, WebP 2400 wide); the Settings card decodes it into a blob URL like the About window does.
   Re-runnable from the repo root: python3 tools/edits/spx/spx_black.py"""
import re, io, base64, os
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
src = Image.open(os.path.join(ROOT, 'tools/edits/spx/axolotl-black.jpg')).convert('RGB')
R = src.size[0] / src.size[1]
b = io.BytesIO(); src.resize((2400, round(2400 / R)), Image.LANCZOS).save(b, 'WEBP', quality=84, method=6)
DATA = base64.b64encode(b.getvalue()).decode()

OLD_IMG = re.compile(r"function sxaImg\(\)\{if\(document\.getElementById\('sxaImgCss'\)\)return true;try\{const s=document\.getElementById\('spwCss'\).*?catch\(e\)\{return false\}\}", re.S)
NEW_IMG = ("function sxaImg(){if(document.getElementById('sxaImgCss'))return true;try{/* task SPX 3: the black-background axolotl of the About window (#abaImgData, WebP), decoded once into a blob URL */\n"
           "  const d=document.getElementById('abaImgData'),b=d&&d.textContent.trim();if(!b)return false;const s=atob(b),a=new Uint8Array(s.length);for(let i=0;i<s.length;i++)a[i]=s.charCodeAt(i);\n"
           "  const u=URL.createObjectURL(new Blob([a],{type:'image/webp'})),st=document.createElement('style');st.id='sxaImgCss';st.textContent='#setNav .navAtom .sxaA{background-image:url('+u+')}';document.head.appendChild(st);return true}catch(e){return false}}")


def black_card(s):
    """About card on pure black, so the black picture has no visible edge (no mask: cpu-rules)"""
    def fix(m): return m.group(0).replace('#04080b', '#000').replace('rgba(4,8,11,', 'rgba(0,0,0,')
    s = re.sub(r'#splash\.aba \.abaC\{[^}]*\}', fix, s, count=1)
    return re.sub(r'#splash\.aba \.abaP::after\{[^}]*\}', fix, s, count=1)

SX = [
    # the picture's data sits after the app's script, so on the first try it can still be unread: try again once the page is parsed
    ("  if(!sxaImg())return false;", "  if(!sxaImg()){if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',()=>{try{sxaCard()}catch(e){}},{once:true});return false}"),
    # zoomed in: 4 px above the gills (was 40), the box still ends 14 px above the name (--tb)
    ("+'#setNav .navAtom.sxaOn[data-sxa=\"1\"] .sxaA{'+box(SXA.BOX.whole,40)+'}'", "+'#setNav .navAtom.sxaOn[data-sxa=\"1\"] .sxaA{'+box(SXA.BOX.whole,4)+'}'"),
    # black picture: no brightening, no top fade (the gills are near the card's top now)
    ("filter:brightness(1.12) saturate(1.05)}'", "filter:none}'"),
    ("linear-gradient(0deg,#04080b 0%,rgba(4,8,11,0) 34%),linear-gradient(180deg,#04080b 0%,rgba(4,8,11,0) 18%)}", "linear-gradient(0deg,#04080b 0%,rgba(4,8,11,0) 34%)}"),
]
for fp in ('index.html', 'tools/edits/sxa/sxa_block.js'):
    p = os.path.join(ROOT, fp); s = open(p, encoding='utf-8').read()
    if OLD_IMG.search(s): s = OLD_IMG.sub(lambda m: NEW_IMG, s, count=1)
    assert NEW_IMG in s, fp
    for o, n in SX:
        if o in s: s = s.replace(o, n, 1)
        else: assert n in s, (fp, o[:70])
    if fp == 'index.html':
        s = re.sub(r'(<script type="text/plain" id="abaImgData">)[^<]*(</script>)', lambda m: m.group(1) + DATA + m.group(2), s, count=1)
        s = black_card(s)
        # About: the black picture needs no brightening either
        s = re.sub(r'(#splash\.aba \.abaP::before\{content:"";[^}]*?)background-color:#05090c;([^}]*?)filter:brightness\(1\.12\) saturate\(1\.05\)\}', r'\1background-color:#000;\2filter:none}', s, count=1)
    open(p, 'w', encoding='utf-8').write(s)
ac = os.path.join(ROOT, 'tools/edits/aba/aba.css'); s = black_card(open(ac, encoding='utf-8').read())
open(ac, 'w', encoding='utf-8').write(re.sub(r'(#splash\.aba \.abaP::before\{content:"";[^}]*?)background-color:#05090c;([^}]*?)filter:brightness\(1\.12\) saturate\(1\.05\)\}', r'\1background-color:#000;\2filter:none}', s, count=1))
print('ok')
