#!/usr/bin/env python3
"""Builds the app icon's files from the logo's two 1024 px pictures in docs/brand/ (needs Pillow):
  fortuan-app-icon-master.png         the shortcut icon: the cartouche over faint hieroglyphs in columns
  fortuan-app-icon-small-master.png   up to 64 px, where the signs cannot be seen: a larger cartouche without them
(both are the .svg of the same name opened in a browser at 1024 x 1024 and saved as PNG)
Writes native/app/res/icon/icon.icns (Mac: the rounded tile with its margin and shadow; 16 and 32 px as is32 / il32,
because PNGs under icp4 / icp5 show as noise inside an .app), native/app/res/icon/icon.ico (Windows: the tile fills the
square) and docs/brand/fortuan-app-icon.png. Afterwards: python3 tools/native-app/check_icon.py"""
import io, pathlib, struct
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[2]
BRAND, OUT = ROOT / "docs/brand", ROOT / "native/app/res/icon"
FULL = Image.open(BRAND / "fortuan-app-icon-master.png").convert("RGB")
SMALL = Image.open(BRAND / "fortuan-app-icon-small-master.png").convert("RGB")
SMALL_UP_TO = 64

def mask(margin):
    """the tile's shape, a superellipse, on a 1024 square"""
    n, r, big = 5.0, 512 - margin, 4096
    pts = []
    for i in range(720):
        a = 6.283185307 * i / 720
        import math
        c, s = math.cos(a), math.sin(a)
        k = (abs(c) ** n + abs(s) ** n) ** (-1 / n)
        pts.append((big / 2 + c * k * r * 4, big / 2 + s * k * r * 4))
    m = Image.new("L", (big, big), 0)
    ImageDraw.Draw(m).polygon(pts, fill=255)
    return m.resize((1024, 1024), Image.LANCZOS)

MASK = {True: mask(100), False: mask(8)}

def tile(art, mac):
    m = 100 if mac else 8
    body = Image.new("RGB", (1024, 1024))
    body.paste(art.resize((1024 - 2 * m, 1024 - 2 * m), Image.LANCZOS), (m, m))
    shape = MASK[mac]
    rim = ImageChops.multiply(shape, ImageChops.invert(shape.filter(ImageFilter.GaussianBlur(5)))).point(lambda v: min(255, int(v * 0.7)))
    fade = Image.linear_gradient("L").resize((1024, 1024)).point(lambda v: 255 - v)
    body.paste((255, 255, 255), (0, 0), ImageChops.multiply(rim, fade))  # a light edge at the top
    out = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
    if mac:
        out.putalpha(ImageChops.offset(shape.filter(ImageFilter.GaussianBlur(12)), 0, 10).point(lambda v: int(v * 0.35)))
    body = body.convert("RGBA")
    body.putalpha(shape)
    out.alpha_composite(body)
    return out

def at(size, mac):
    t = tile(SMALL if size <= SMALL_UP_TO else FULL, mac).resize((size, size), Image.LANCZOS)
    return t.filter(ImageFilter.UnsharpMask(0.6, 60, 0)) if size <= 32 else t

def png(im):
    b = io.BytesIO()
    im.save(b, "PNG")
    return b.getvalue()

def rle(ch):
    """the icns run-length code of one colour channel"""
    out, i, n = bytearray(), 0, len(ch)
    while i < n:
        run = 1
        while i + run < n and run < 130 and ch[i + run] == ch[i]:
            run += 1
        if run >= 3:
            out += bytes([run + 125, ch[i]])
            i += run
            continue
        j = i
        while j < n and j - i < 128 and not (j + 2 < n and ch[j] == ch[j + 1] == ch[j + 2]):
            j += 1
        out += bytes([j - i - 1]) + bytes(ch[i:j])
        i = j
    return bytes(out)

def icns():
    parts = []
    for size, rgb, alpha in ((16, b"is32", b"s8mk"), (32, b"il32", b"l8mk")):
        r, g, b, a = at(size, True).split()
        parts += [(rgb, rle(r.tobytes()) + rle(g.tobytes()) + rle(b.tobytes())), (alpha, a.tobytes())]
    for kind, size in ((b"ic11", 32), (b"ic12", 64), (b"ic07", 128), (b"ic13", 256), (b"ic08", 256), (b"ic14", 512), (b"ic09", 512), (b"ic10", 1024)):
        parts.append((kind, png(at(size, True))))
    body = b"".join(k + struct.pack(">I", len(d) + 8) + d for k, d in parts)
    return b"icns" + struct.pack(">I", len(body) + 8) + body

def ico():
    sizes = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
    pics = [png(at(s, False)) for s in sizes]
    head, off = struct.pack("<HHH", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for s, p in zip(sizes, pics):
        head += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(p), off)
        off += len(p)
    return head + b"".join(pics)

if __name__ == "__main__":
    (OUT / "icon.icns").write_bytes(icns())
    (OUT / "icon.ico").write_bytes(ico())
    at(256, True).save(BRAND / "fortuan-app-icon.png")
    print("app icon written:", OUT)
