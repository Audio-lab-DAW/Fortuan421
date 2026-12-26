#!/usr/bin/env python3
"""The pictures of the Windows installer, drawn from the app icon (docs/brand): art/*.png. Needs Google Chrome.

  python3 tools/native-app/windows/make_art.py

- side-*.png: the tall picture beside the first and last page of the installer, for 100 to 200 percent.
- small-*.png: the icon at the top right of its other pages."""
import os, re, subprocess, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BRAND = os.path.join(HERE, '..', '..', '..', 'docs', 'brand')
OUT = os.path.join(HERE, 'art')
SVG = open(os.path.join(BRAND, 'fortuan-app-icon.svg'), encoding='utf-8').read()
CELLS = re.findall(r'<g opacity="0\.5">(<g transform="translate\(([\d.]+) ([\d.]+)\).*?</g>)</g>', SVG)
if len(CELLS) < 30:
    raise SystemExit('the signs were not found in the app icon')
ICON = re.sub(r'(<svg[^>]*?) width="1024" height="1024"', r'\1', SVG, count=1)


def signs(cols, rows, x0, y0, cell, colour, opacity, skip=lambda c, r: False):
    """The icon's hieroglyphs in columns with their lines, each sign once before one comes again."""
    k, w, h, n, out = cell / 108, cell, cell * 1.03, 0, []
    for c in range(cols + 1):
        out.append(f'<path d="M{x0 + c * w} {y0}V{y0 + rows * h}" stroke="{colour}" stroke-width="{2.2 * k}" fill="none"/>')
    for c in range(cols):
        for r in range(rows):
            if skip(c, r):
                continue
            g, x, y = CELLS[(n * 7) % len(CELLS)]
            n += 1
            out.append(f'<g transform="translate({x0 + (c + .5) * w} {y0 + (r + .5) * h}) scale({k}) translate(-{x} -{y})">{g}</g>')
    return f'<g fill="{colour}" stroke="{colour}" stroke-linejoin="round" stroke-linecap="round" opacity="{opacity}">{"".join(out)}</g>'


def shot(html, w, h, scale, name, clear=False):
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'a.html')
        open(p, 'w', encoding='utf-8').write(f'<!doctype html><meta charset=utf-8><style>*{{margin:0}}body{{width:{w}px;height:{h}px;overflow:hidden;font-family:Inter}}svg{{display:block}}</style>{html}')
        subprocess.run(['google-chrome', '--headless=new', '--no-sandbox', '--disable-gpu', '--hide-scrollbars', f'--window-size={w},{h}',
                        f'--force-device-scale-factor={scale}', *(['--default-background-color=00000000'] if clear else []),
                        f'--screenshot={os.path.join(OUT, name)}', 'file://' + p], check=True, capture_output=True)
        print(name)


os.makedirs(OUT, exist_ok=True)
cell = 40
side = f'''<svg width="164" height="314" viewBox="0 0 164 314"><defs><linearGradient id="q" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2c3284"/><stop offset="1" stop-color="#0f133d"/></linearGradient></defs>
<rect width="164" height="314" fill="url(#q)"/>{signs(4, 8, 2, -8, cell, "#6f7ce0", .42, lambda c, r: 2 <= r <= 5)}
<rect y="74" width="164" height="166" fill="#232972"/>
<svg x="37" y="96" width="90" height="90" viewBox="150 280 740 460">{re.search(r"</g></g><g filter.*", ICON, re.S)[0] if False else ""}</svg></svg>'''
small = ICON
for p in (100, 125, 150, 175, 200):
    logo = os.path.join(BRAND, 'fortuan-app-icon-small.svg')
    s = open(logo, encoding='utf-8').read()
    s = re.sub(r'<svg ', '<svg style="position:absolute;left:32px;top:96px;width:100px;height:100px" ', re.sub(r' width="1024" height="1024"', '', s, count=1), count=1)
    shot(f'<div style="position:relative">{side}{s}<div style="position:absolute;left:0;top:204px;width:164px;text-align:center;color:#fff;font-weight:700;font-size:20px;letter-spacing:-.2px">Fortuan</div></div>', 164, 314, p / 100, f'side-{p}.png')
    shot(re.sub('<svg ', '<svg style="width:58px;height:58px" ', re.sub(r' width="1024" height="1024"', '', open(logo, encoding='utf-8').read(), count=1), count=1), 58, 58, p / 100, f'small-{p}.png', clear=True)
