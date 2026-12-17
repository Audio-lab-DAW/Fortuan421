#!/usr/bin/env python3
"""Fails when an .icns (or a .png) does not decode to the Fortuan logo (task ICG, 15 Dec 2026).
Ilja's Dock showed multicoloured noise instead of the rings. This reads every picture inside the icns with a stdlib-only PNG decoder
(no Pillow on the runner), and for each size checks: it decodes, the size matches its icns type, it is a few flat colours (noise has thousands),
and at 32 px it matches the icon's own biggest picture, whose centre must be the logo's yellow dot on navy. Usage: icns_check.py FILE.icns|FILE.png [...]
Task ICN (17 Dec): the noise came back on a fresh install because the 16/32 px pictures were PNGs under 'icp4'/'icp5', which macOS draws
as noise inside an .app (fine when the .icns is opened alone). An .icns now fails if it has 'icp4'/'icp5' at all and must carry
'is32'+'s8mk' and 'il32'+'l8mk' instead (tools/mac-icon/icns_small.py writes them); those are decoded and compared like the PNG sizes."""
import struct, sys, zlib, os
SIZES = {b'is32': 16, b'il32': 32, b'ic11': 32, b'ic12': 64, b'ic07': 128, b'ic08': 256, b'ic13': 256, b'ic09': 512, b'ic14': 512, b'ic10': 1024}

def png(d):
    assert d[:8] == b'\x89PNG\r\n\x1a\n', 'not a PNG'
    o, idat, hdr = 8, b'', None
    while o < len(d):
        n = struct.unpack('>I', d[o:o + 4])[0]; t = d[o + 4:o + 8]; b = d[o + 8:o + 8 + n]; o += 12 + n
        if t == b'IHDR': hdr = struct.unpack('>IIBBBBB', b)
        elif t == b'IDAT': idat += b
    w, h, depth, ct, _, _, il = hdr
    assert depth == 8 and ct in (2, 6) and il == 0, 'PNG must be 8-bit RGB/RGBA, not interlaced (got depth %d type %d interlace %d)' % (depth, ct, il)
    bpp = 4 if ct == 6 else 3; raw = zlib.decompress(idat); st = w * bpp; rows = []; prev = bytearray(st); p = 0
    for _ in range(h):
        f = raw[p]; line = bytearray(raw[p + 1:p + 1 + st]); p += 1 + st
        for i in range(st):
            a = line[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line); prev = line
    return w, h, bpp, rows

def small(img, n=32):
    """box-shrink to n x n, RGBA over white -> list of (r,g,b)"""
    w, h, bpp, rows = img; out = []
    for y in range(n):
        for x in range(n):
            x0, x1, y0, y1 = x * w // n, max(x * w // n + 1, (x + 1) * w // n), y * h // n, max(y * h // n + 1, (y + 1) * h // n)
            s = [0, 0, 0]; c = 0
            for yy in range(y0, y1, max(1, (y1 - y0) // 4)):
                r = rows[yy]
                for xx in range(x0, x1, max(1, (x1 - x0) // 4)):
                    q = xx * bpp; a = r[q + 3] / 255 if bpp == 4 else 1
                    for k in range(3): s[k] += r[q + k] * a + 255 * (1 - a)
                    c += 1
            out.append(tuple(v / c for v in s))
    return out

def colours(img):
    w, h, bpp, rows = img; seen = set()
    for y in range(0, h, max(1, h // 64)):
        r = rows[y]
        for x in range(0, w, max(1, w // 64)):
            q = x * bpp; seen.add((r[q] >> 5, r[q + 1] >> 5, r[q + 2] >> 5, (r[q + 3] >> 6) if bpp == 4 else 3))
    return len(seen)

def diff(a, b): return sum(abs(p - q) for u, v in zip(a, b) for p, q in zip(u, v)) / (len(a) * 3)

def entries(path):
    d = open(path, 'rb').read()
    if d[:4] != b'icns': return [(b'png', d)]
    assert struct.unpack('>I', d[4:8])[0] == len(d), 'icns length field does not match the file'
    o, out = 8, []
    while o < len(d):
        n = struct.unpack('>I', d[o + 4:o + 8])[0]; out.append((d[o:o + 4], d[o + 8:o + n])); o += n
    return out

def centre(img):
    w, h, bpp, rows = img; r = rows[h // 2]; q = (w // 2) * bpp; return r[q], r[q + 1], r[q + 2]

def main(files):
    bad = []; logo = True
    for f in files:
        if f == '--any-art': logo = False; continue  # following files (doc.icns) need not have the logo's yellow centre
        ents = entries(f); seen = set(); dec = {}
        raw = dict(ents)
        for t, b in ents:
            if t in (b'icp4', b'icp5'):
                bad.append('%s %s: macOS draws %s as noise inside an app (task ICN); run tools/mac-icon/icns_small.py on it' % (f, t.decode(), 'a PNG' if b[:4] == b'\x89PNG' else 'this entry')); continue
            if t in (b's8mk', b'l8mk', b'TOC ', b'info', b'name'): continue
            try:
                if t in (b'is32', b'il32'):
                    from icns_small import decode_small
                    mk = b's8mk' if t == b'is32' else b'l8mk'
                    if mk not in raw: raise AssertionError('has no %s mask' % mk.decode())
                    dec[t] = decode_small(b, raw[mk], SIZES[t])
                else: dec[t] = png(b)
                seen.add(t)
            except Exception as e: bad.append('%s %s: %s' % (f, t.decode(), e))
        if not dec: bad.append(f + ': no picture inside'); continue
        top = max(dec.values(), key=lambda m: m[0]); ref = small(top); r, g, b = centre(top)
        if logo and not (r > 180 and g > 150 and b < 140 and r - b > 80): bad.append('%s: the centre of the biggest picture is (%d,%d,%d), the logo has a yellow dot there' % (f, r, g, b))
        for t, im in dec.items():
            try:
                if t in SIZES and (im[0], im[1]) != (SIZES[t], SIZES[t]): raise AssertionError('%s should be %d px, is %dx%d' % (t.decode(), SIZES[t], im[0], im[1]))
                nc = colours(im); dd = diff(small(im), ref)
                print('%s %-5s %4dpx colours %3d difference to the biggest picture %.1f' % (os.path.basename(f), t.decode(), im[0], nc, dd))
                if nc > 120: raise AssertionError('%d colours: looks like noise, not the logo' % nc)
                if dd > 25 and im[0] >= 32: raise AssertionError('does not look like the other sizes (difference %.1f)' % dd)
            except Exception as e: bad.append('%s %s: %s' % (f, t.decode(), e))
        if f.endswith('.icns'):
            miss = [k.decode() for k in (b'is32', b'il32', b'ic07', b'ic08', b'ic09', b'ic10') if k not in seen]
            if miss: bad.append('%s: missing sizes %s' % (f, miss))
    if bad: print('ICON CHECK FAILED:\n  ' + '\n  '.join(bad)); sys.exit(1)
    print('icon check ok')
if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    main(sys.argv[1:])
