#!/usr/bin/env python3
"""Rewrites the 16 px and 32 px pictures of an .icns so macOS can draw them inside an app (task ICN, 17 Dec 2026).

Ilja's app list / Spotlight / Cmd-Tab rows showed "Fortuan 4-2-1 Alpha" with rainbow noise even on a fresh install. The cause:
the 16 px and 32 px entries were PNG files stored under the types 'icp4' and 'icp5'. macOS draws those fine when you open the .icns
on its own, but inside an .app bundle it reads them as raw pixels, which gives noise (measured for every macOS from 10.7 to 26:
https://relikd.github.io/icns-analysis/results/rendered-report.html). Every bigger size is drawn from its own PNG and looks right,
which is why the Dock and Finder icons were fine and only small rows were broken.

This replaces 'icp4'/'icp5' with the classic types every macOS draws, also inside apps: 'is32' + 's8mk' (16 px) and 'il32' + 'l8mk'
(32 px), RGB in Apple's PackBits-style run length coding plus an 8-bit mask. The pixels come from the old PNGs, so the picture does not
change. The bigger PNG sizes (ic11, ic12, ic07, ic13, ic08, ic14, ic09, ic10) are kept byte for byte. Stdlib only.

Usage: icns_small.py FILE.icns [...]   (rewrites in place; running it again does nothing)"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from icns_check import png, entries  # noqa: E402  (same folder; stdlib PNG decoder)

SMALL = {b'icp4': (16, b'is32', b's8mk'), b'icp5': (32, b'il32', b'l8mk')}


def packbits(chan):
    """Apple icns RLE for one colour plane: 0..127 = copy n+1 bytes, 128..255 = repeat the next byte n-125 times (3..130)."""
    out, i, n = bytearray(), 0, len(chan)
    while i < n:
        r = 1
        while i + r < n and r < 130 and chan[i + r] == chan[i]: r += 1
        if r >= 3:
            out += bytes((r + 125, chan[i])); i += r; continue
        j = i; lit = bytearray()
        while j < n and len(lit) < 128:
            if j + 2 < n and chan[j] == chan[j + 1] == chan[j + 2]: break
            lit.append(chan[j]); j += 1
        out.append(len(lit) - 1); out += lit; i = j
    return bytes(out)


def unpackbits(data, count):
    out, i = bytearray(), 0
    while len(out) < count:
        c = data[i]; i += 1
        if c < 128: out += data[i:i + c + 1]; i += c + 1
        else: out += bytes([data[i]]) * (c - 125); i += 1
    assert len(out) == count, 'RLE plane overruns'
    return bytes(out), i


def rgb_mask(img, size):
    w, h, bpp, rows = img
    assert (w, h) == (size, size), 'expected %d px, got %dx%d' % (size, w, h)
    planes = [bytearray(), bytearray(), bytearray()]; mask = bytearray()
    for r in rows:
        for x in range(w):
            q = x * bpp
            for k in range(3): planes[k].append(r[q + k])
            mask.append(r[q + 3] if bpp == 4 else 255)
    return b''.join(packbits(bytes(p)) for p in planes), bytes(mask)


def decode_small(rle, mask, size):
    """-> (w, h, 4, rows) like icns_check.png, so the check can compare it with the other sizes."""
    n = size * size; planes = []; o = 0
    for _ in range(3):
        p, used = unpackbits(rle[o:], n); planes.append(p); o += used
    assert o == len(rle), 'RGB data has %d extra bytes' % (len(rle) - o)
    assert len(mask) == n, 'mask should be %d bytes, is %d' % (n, len(mask))
    rows = []
    for y in range(size):
        line = bytearray()
        for x in range(size):
            i = y * size + x; line += bytes((planes[0][i], planes[1][i], planes[2][i], mask[i]))
        rows.append(line)
    return size, size, 4, rows


def fix(path):
    ents = entries(path); have = {t for t, _ in ents}
    if not (have & set(SMALL)): print('%s: no icp4/icp5, nothing to do' % path); return False
    front, rest = [], []
    for t, b in ents:
        if t in SMALL:
            size, rt, mt = SMALL[t]
            if b[:8] != b'\x89PNG\r\n\x1a\n': raise SystemExit('%s %s is not a PNG; refusing to guess' % (path, t.decode()))
            rle, mask = rgb_mask(png(b), size)
            front += [(rt, rle), (mt, mask)]
        elif t in (b'is32', b's8mk', b'il32', b'l8mk', b'TOC '): continue  # replaced / rebuilt below
        else: rest.append((t, b))
    front.sort(key=lambda e: [b'is32', b's8mk', b'il32', b'l8mk'].index(e[0]))
    body = b''.join(t + struct.pack('>I', len(b) + 8) + b for t, b in front + rest)
    open(path, 'wb').write(b'icns' + struct.pack('>I', len(body) + 8) + body)
    print('%s: 16/32 px now is32+s8mk / il32+l8mk; kept %s' % (path, ' '.join(t.decode() for t, _ in rest)))
    return True


if __name__ == '__main__':
    for f in sys.argv[1:]: fix(f)
