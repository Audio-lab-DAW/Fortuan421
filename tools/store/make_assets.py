#!/usr/bin/env python3
"""The Store package's pictures (tools/store/assets) from the app icon in docs/brand. Needs Pillow. Run again after a new icon."""
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BRAND = os.path.join(HERE, '..', '..', 'docs', 'brand')
OUT = os.path.join(HERE, 'assets')
big = Image.open(os.path.join(BRAND, 'fortuan-app-icon-master.png')).convert('RGB')           # with the hieroglyphs
small = Image.open(os.path.join(BRAND, 'fortuan-app-icon-small-master.png')).convert('RGB')   # a larger cartouche without them, for small sizes


def save(name, px):
    src = small if px <= 64 else big
    src.resize((px, px), Image.LANCZOS).save(os.path.join(OUT, name + '.png'), optimize=True)


os.makedirs(OUT, exist_ok=True)
for scale in (100, 200, 400):
    save('Square150x150Logo.scale-%d' % scale, 150 * scale // 100)
    save('Square44x44Logo.scale-%d' % scale, 44 * scale // 100)
    save('StoreLogo.scale-%d' % scale, 50 * scale // 100)
for px in (16, 24, 32, 48, 256):
    save('Square44x44Logo.targetsize-%d' % px, px)
    save('Square44x44Logo.targetsize-%d_altform-unplated' % px, px)
