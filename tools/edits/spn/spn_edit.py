# task SPN (Ilja, 21 Dec 2026): Ilja's new splash picture, with the title drawn live on it.
# The picture (tools/edits/spn/source.png, text painted out by spn_clean.py) replaces the splash card's picture in the
# splash window (desktop/spl/splash.jpg) and the page's copy (#spwCss, inline WebP). The text sits exactly where Ilja's
# picture had it: every size and position below is measured on the 1920 px wide picture and written in cqw (1 cqw =
# 19.2 px there). Lines are placed by their baseline (line-height 1: Inter's baseline is 0.8636 em below the top).
#   "Fortuan"     Inter 700, 170 px, letter-spacing -3.5 px, baseline y 1438, centre x 968, white
#   "4 : 2 : 1"   five cells 163.6 px apart (centre x 967.6), Inter 500, 91 px, baseline y 1589, #8cd6dc
#   "v<ver> · Axolotl"  Inter 400, 81 px, letter-spacing 10.2 px, baseline y 1703, centre x 961.5, #8eb4c0
# The old dark gradient over the bottom is gone (the picture is already dark there).
# About window (Ilja 21 Dec, 04:49: "use this for the about page"): his wide picture (text painted out by spn_about_clean.py)
# fills the About card (cover, right-aligned: card 1.72:1, picture 2:1), and the same three lines sit where his picture had
# them under the axolotl (sizes measured on the 2816 px picture; 0.041293 cqw per picture px, x - 16.28 cqw). The old
# top-left title goes; the feature list, info row and buttons stay.
# Settings card (Ilja 04:49: "replace the settings one with the new one for the splash screen"): look 1 (the default)
# shows the splash picture filling the card; its own name lines already sit where the splash has them.
#   python3 tools/edits/spn/spn_edit.py <splash clean.png> <about clean.png>   (run from the repository root; Pillow)
import base64, io, re, sys
from PIL import Image

clean = Image.open(sys.argv[1]).convert('RGB')
h = 1279
w = round(clean.width * h / clean.height)
card = clean.resize((w, h), Image.LANCZOS)
l = (w - 1200) // 2
card = card.crop((l, 0, l + 1200, h))
card.save('desktop/spl/splash.jpg', quality=90, optimize=True, progressive=True)
card.save('native/app/res/splash.jpg', quality=90, optimize=True, progressive=True)
b = io.BytesIO()
card.save(b, 'WEBP', quality=78, method=6)
webp = base64.b64encode(b.getvalue()).decode()
wide = Image.open(sys.argv[2]).convert('RGB').resize((2400, 1200), Image.LANCZOS)
wide.save('native/app/res/about.jpg', quality=88, optimize=True, progressive=True)
b = io.BytesIO()
wide.save(b, 'WEBP', quality=80, method=6)
about = base64.b64encode(b.getvalue()).decode()

D_OLD = '<div class="d">4:2:1</div>'
D_NEW = '<div class="d"><span>4</span><span>:</span><span>2</span><span>:</span><span>1</span></div>'


def text_css(p):
    """the text rules for card class p ('.spwc' in the page, '.c' in the splash window)"""
    return (f'{p} .t{{position:absolute;z-index:1;inset:0;display:block}}'
            f'{p} .n,{p} .d,{p} .v{{position:absolute;left:0;right:0;text-align:center;line-height:1;white-space:nowrap;margin:0}}'
            f'{p} .n{{top:67.25cqw;font-size:8.854cqw;font-weight:700;letter-spacing:-.182cqw;padding-left:.66cqw;color:#fff}}'
            f'{p} .d{{top:78.67cqw;font-size:4.74cqw;font-weight:500;letter-spacing:0;padding-left:.79cqw;color:#8cd6dc}}'
            f'{p} .d>span{{display:inline-block;width:8.52cqw;text-align:center;font-style:normal}}'
            f'{p} .v{{top:85.05cqw;font-size:4.22cqw;font-weight:400;letter-spacing:.53cqw;padding-left:.69cqw;color:#8eb4c0}}')


def sub1(s, pat, rep, what, count=1):
    n = len(re.findall(pat, s))
    if n != count:
        sys.exit(f'spn_edit: expected {count} x {what}, found {n}')
    return re.sub(pat, lambda m: rep, s)


# ---- the page
s = open('index.html', encoding='utf-8').read()
s = sub1(s, r'(?<=\.spwc::before\{content:"";position:absolute;inset:0;background:url\(data:image/webp;base64,)[A-Za-z0-9+/=]+(?=\))',
         webp, 'page splash picture')
s = sub1(s, r'\.spwc::after\{content:"";position:absolute;inset:0;background:linear-gradient\([^}]*\}', '', 'page gradient')
s = sub1(s, r'\.spwc \.t\{[^}]*\}\.spwc \.n\{[^}]*\}\.spwc \.d\{[^}]*\}\.spwc \.v\{[^}]*\}', text_css('.spwc'), 'page text rules')
n = s.count(D_OLD)
if n != 3:
    sys.exit(f'spn_edit: expected 3 page copies of the 4:2:1 line, found {n}')
s = s.replace(D_OLD, D_NEW)
s = s.replace('task SPX (21 Dec 2026): the wireframe axolotl, wide card, name on the right */',
              'task SPX (21 Dec 2026): the wireframe axolotl, wide card, name on the right; task SPN (21 Dec 2026): Ilja\'s new picture, the title placed where his picture had it (tools/edits/spn) */', 1)
# ---- the About window
ABA_IMG = '<script type="text/plain" id="abaImgData">'
i = s.find(ABA_IMG)
if i < 0 or 'id="spnAboutData"' in s:
    sys.exit('spn_edit: About picture anchor missing, or the new picture is already there')
j = s.find('</script>', i) + len('</script>')
s = s[:j] + '\n<script type="text/plain" id="spnAboutData">' + about + '</script>' + s[j:]
s = sub1(s, re.escape("function abaImg(){if(ABA.img)return;ABA.img=true;try{/* the 1920 x 1200 picture (WebP in #abaImgData), decoded once into a blob URL at the first opening */\n  const d=document.getElementById('abaImgData')"),
         "function abaImg(){if(ABA.img)return;ABA.img=true;try{/* task SPN: Ilja's wide picture (WebP in #spnAboutData, 2400 x 1200), decoded once into a blob URL at the first opening */\n  const d=document.getElementById('spnAboutData')||document.getElementById('abaImgData')", 'abaImg')
OLD_T = ("+'<div class=\"abaT\"><h1>Fortuan<span class=\"abaS\">4<span>:</span>2<span>:</span>1</span></h1><div class=\"abaV\">VERSION '+esc(VERSION)+'</div>"
         "<div class=\"abaR\"><span class=\"g\">'+esc((RELEASE_NAME||'Axolotl').toUpperCase())+'</span><span>·</span><span>ALPHA</span></div></div>'")
NEW_T = ("+'<div class=\"abaT\"><div class=\"n\">Fortuan</div>" + D_NEW + "<div class=\"v\">v'+esc(VERSION)+' · '+esc(RELEASE_NAME||'Axolotl')+'</div></div>'")
s = sub1(s, re.escape(OLD_T), NEW_T, 'About title markup')
s = sub1(s, r'#splash\.aba \.abaP::before\{content:[^}]*\}',
         '#splash.aba .abaP::before{content:"";position:absolute;inset:0;background-color:#04111a;background-position:100% 50%;background-size:cover;background-repeat:no-repeat;filter:none}',
         'About picture rule')
s = sub1(s, r'#splash\.aba \.abaP::after\{[^}]*\}',
         '#splash.aba .abaP::after{content:"";position:absolute;inset:0;background:linear-gradient(90deg,rgba(2,8,12,.62) 0%,rgba(2,8,12,.42) 30%,rgba(2,8,12,0) 56%),linear-gradient(0deg,rgba(2,8,12,.6) 0%,rgba(2,8,12,0) 16%)}'
         '#splash.aba .abaT{position:absolute;inset:0;pointer-events:none;z-index:1}#splash.aba .abaT>div{position:absolute;white-space:nowrap;line-height:1;transform:translateX(-50%)}'
         '#splash.aba .abaT .n{left:71.16cqw;top:36.75cqw;font-size:4.827cqw;font-weight:700;letter-spacing:.091cqw;padding-left:.091cqw;color:#fff}'
         '#splash.aba .abaT .d{left:71.14cqw;top:43.01cqw;font-size:2.556cqw;font-weight:500;color:#92d9e9}#splash.aba .abaT .d>span{display:inline-block;width:4.955cqw;text-align:center}'
         '#splash.aba .abaT .v{left:70.95cqw;top:46.47cqw;font-size:2.329cqw;font-weight:500;letter-spacing:.366cqw;padding-left:.366cqw;color:#90cddf}',
         'About gradient rule')
s = sub1(s, re.escape('aspect-ratio:1.72;border-radius:14px;overflow:hidden;container-type:inline-size;background:#000;'),
         'aspect-ratio:1.72;border-radius:14px;overflow:hidden;container-type:inline-size;background:#04111a;', 'About card colour')

# ---- the Settings card: look 1 = the splash picture filling the card (read once from #spwCss, the splash card's own copy)
END_SXA = '/* ===== end of task SXA */'
SPN_SXA = END_SXA + r'''
/* ===== task SPN (Ilja, 21 Dec 2026: "replace the settings one with the new one for the splash screen"): the Settings card's look 1
   (the default) shows the new splash picture filling the card, like the splash; the card's own name lines already sit where the splash
   has them. The picture is the splash card's own copy (#spwCss), read once; static CSS, nothing runs afterwards. Edit script: tools/edits/spn/spn_edit.py ===== */
function spnSxa(){if(document.getElementById('spnSxaCss'))return;try{const c=document.getElementById('spwCss'),m=c&&/url\((data:image\/[a-z]+;base64,[A-Za-z0-9+\/=]+)\)/.exec(c.textContent);if(!m)return;
  const st=document.createElement('style');st.id='spnSxaCss';st.textContent='#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA{inset:0;left:0;top:0;width:auto;height:auto;aspect-ratio:auto;background-image:url('+m[1]+');background-size:cover;background-position:50% 0}'
   +'#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA::after,#setNav .navAtom.sxaOn[data-sxa="1"]>.sxaW::after{display:none}';document.head.appendChild(st)}catch(e){}}
setTimeout(()=>{try{spnSxa()}catch(e){}},0);
/* ===== end of task SPN */'''
s = sub1(s, re.escape(END_SXA), SPN_SXA, 'end of SXA')
open('index.html', 'w', encoding='utf-8').write(s)

# ---- the splash window
p = open('desktop/spl/splash.html', encoding='utf-8').read()
p = sub1(p, r'\.c::after\{content:"";position:absolute;inset:0;background:linear-gradient\([^}]*\}\n', '', 'window gradient')
p = sub1(p, r'\.c \.t\{[^}]*\}\n\.c \.n\{[^}]*\}\n\.c \.d\{[^}]*\}\n\.c \.v\{[^}]*\}\n',
         '/* task SPN (Ilja, 21 Dec 2026): his new picture; the title sits where his picture had it (tools/edits/spn/spn_edit.py) */\n'
         + text_css('.c').replace('}', '}\n'), 'window text rules')
if p.count(D_OLD) != 1:
    sys.exit('spn_edit: the splash window has no 4:2:1 line')
p = p.replace(D_OLD, D_NEW)
open('desktop/spl/splash.html', 'w', encoding='utf-8').write(p)
print('spn_edit: done')
