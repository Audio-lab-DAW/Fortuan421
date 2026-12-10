#!/usr/bin/env python3
"""Task RN step 2 (5 Dec 2026): the Fortuan 4:2:1 app icon everywhere, from one vector (fortuan-icon.svg, numbers in geom.py).
The user: "we're using this exact logo for all our shortcut icons on Mac and Windows for the app" (reference docs/brand/fortuan-app-icon.png).
Writes:
  tools/icon-lab/fortuan/fortuan-icon.svg            the master (1024, Apple grid) and fortuan-icon-full.svg (edge to edge)
  desktop/icon-assets/fortuan/AppIcon-<n>.png       16 to 1024 (Apple grid), 16 and 32 pixel-fitted, plus full-<n>.png edge to edge
  desktop/icon-assets/icon.icns, icon.ico, icon.png, dock-icon.png, desktop/dock-icon.png, desktop/build/icon.*   (the app, the installer,
      the shortcuts and the Start menu: electron-builder takes build/icon.ico for the app, the installer and the uninstaller)
  desktop/icon-assets/doc.* and desktop/build/doc.*  the song file's icon (a page with the tile on it)
  desktop/build/background.png, background@2x.png, volume icon = build/icon.icns (the DMG)
  desktop/icon-assets/fortuan-icon.png               512 px, shipped next to 421Brain (bin/) so the plug-in host shows it
  desktop/icon-assets/mac-icon/AppIcon.icon         the Icon Composer document (macOS 26; Assets.car is compiled on the Mac runner)
  desktop/icon-assets/picker/fortuan.png, thumb/, small/ and icons.json (Fortuan 4:2:1 first and the default)
  favicon-16/32/48.png, apple-touch-icon.png, icon-192.png, icon-512.png, desktop/icon-assets/web-*.png   (website and PWA)
Run: python3 tools/icon-lab/fortuan/ship.py     (Pillow, numpy, rsvg-convert; a few seconds)"""
import io, json, os, shutil, struct, subprocess, sys
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import geom
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
D = os.path.join(ROOT, 'desktop'); IA = os.path.join(D, 'icon-assets'); PK = os.path.join(IA, 'picker'); FT = os.path.join(IA, 'fortuan')
os.makedirs(FT, exist_ok=True)


def render(code, px):
    return subprocess.run(['rsvg-convert', '-w', str(px), '-h', str(px)], input=code.encode(), stdout=subprocess.PIPE, check=True).stdout


def png_of(px, frame):
    """frame 'mac' = Apple's grid (tile 824 of 1024), 'full' = edge to edge (Windows, the web). 16 and 32 px are pixel-fitted."""
    if frame == 'full' and px == 16:
        code = geom.svg(16, S=16, cx=8, cy=8, stroke=1.0, r=(3.5, 5.5, 7.5), dot=1.4, corner=3.4, grey=0.12)
    elif frame == 'full' and px == 32:
        code = geom.svg(32, S=32, cx=16, cy=16, stroke=2.0, r=(6.0, 10.0, 14.0), dot=2.3, corner=6.5, grey=0.16)
    elif frame == 'mac' and px == 16:
        code = geom.svg(16, S=14, cx=8, cy=8, stroke=0.9, r=(2.5, 4.6, 6.5), dot=1.25, corner=3.0, grey=0.2)
    elif frame == 'mac' and px == 32:
        code = geom.svg(32, S=26, cx=16, cy=16, stroke=1.6, r=(5.0, 8.2, 11.6), dot=1.9, corner=5.4, grey=0.16)
    else:
        code = geom.svg(px, tile_frac=(824 / 1024) if frame == 'mac' else 1.0)
    return render(code, px)


def save(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write(data)


def main():
    # ---- the masters
    open(os.path.join(HERE, 'fortuan-icon.svg'), 'w').write(geom.svg(1024))
    open(os.path.join(HERE, 'fortuan-icon-full.svg'), 'w').write(geom.svg(1024, tile_frac=1.0))
    mac = {n: png_of(n, 'mac') for n in (16, 32, 64, 128, 256, 512, 1024)}
    full = {n: png_of(n, 'full') for n in (16, 20, 24, 32, 40, 48, 64, 96, 128, 180, 192, 256, 512, 1024)}
    for n, b in mac.items(): save(os.path.join(FT, 'AppIcon-%d.png' % n), b)
    for n, b in full.items(): save(os.path.join(FT, 'full-%d.png' % n), b)

    # ---- icon.icns: 16 and 32 pt at 1x pixel-fitted, their 2x drawn for the point size (16@2x = the 32 px fitted one), 64 to 1024 the vector
    plan = [('icp4', mac[16]), ('ic11', mac[32]), ('icp5', mac[32]), ('ic12', mac[64]), ('ic07', mac[128]), ('ic13', mac[256]),
            ('ic08', mac[256]), ('ic14', mac[512]), ('ic09', mac[512]), ('ic10', mac[1024])]
    ch = b''.join(t.encode() + struct.pack('>I', len(d) + 8) + d for t, d in plan)
    icns = b'icns' + struct.pack('>I', len(ch) + 8) + ch
    save(os.path.join(IA, 'icon.icns'), icns)

    # ---- icon.ico: edge to edge, 16 to 256
    def ico(imgs):
        hdr = struct.pack('<HHH', 0, 1, len(imgs)); off = 6 + 16 * len(imgs); ent = b''
        for s, d in imgs:
            ent += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(d), off); off += len(d)
        return hdr + ent + b''.join(d for _, d in imgs)
    save(os.path.join(IA, 'icon.ico'), ico([(s, full[s]) for s in (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)]))
    save(os.path.join(IA, 'icon.png'), mac[1024]); save(os.path.join(IA, 'dock-icon.png'), mac[1024]); save(os.path.join(D, 'dock-icon.png'), mac[1024])
    for f in ('icon.icns', 'icon.ico', 'icon.png'): shutil.copy(os.path.join(IA, f), os.path.join(D, 'build', f))
    save(os.path.join(IA, 'fortuan-icon.png'), mac[512])

    # ---- the song file's icon: a page with the tile on it
    def doc_svg(px):
        k = px / 1024
        tile = geom.svg(1024, tile_frac=1.0).split('\n', 1)[1].rsplit('</svg>', 1)[0]
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 1024 1024">' % (px, px) +
                '<path d="M190,60 H654 L854,260 V928 Q854,964 818,964 H190 Q154,964 154,928 V96 Q154,60 190,60 Z" fill="#FFFFFF" stroke="#C9C9CF" stroke-width="6"/>'
                '<path d="M654,60 V224 Q654,260 690,260 H854 Z" fill="#E4E4EA" stroke="#C9C9CF" stroke-width="6" stroke-linejoin="round"/>'
                '<g transform="translate(504 560) scale(0.52) translate(-512 -512)">' + tile + '</g></svg>')
    open(os.path.join(IA, 'doc.svg'), 'w').write(doc_svg(1024))
    docs = {n: render(doc_svg(n), n) for n in (16, 32, 64, 128, 256, 512, 1024)}
    plan = [('icp4', docs[16]), ('ic11', docs[32]), ('icp5', docs[32]), ('ic12', docs[64]), ('ic07', docs[128]), ('ic13', docs[256]),
            ('ic08', docs[256]), ('ic14', docs[512]), ('ic09', docs[512]), ('ic10', docs[1024])]
    ch = b''.join(t.encode() + struct.pack('>I', len(d) + 8) + d for t, d in plan)
    save(os.path.join(IA, 'doc.icns'), b'icns' + struct.pack('>I', len(ch) + 8) + ch)
    save(os.path.join(IA, 'doc.ico'), ico([(s, docs[s] if s in docs else render(doc_svg(s), s)) for s in (16, 32, 48, 64, 128, 256)]))
    save(os.path.join(IA, 'doc.png'), docs[512])
    for f in ('doc.icns', 'doc.ico'): shutil.copy(os.path.join(IA, f), os.path.join(D, 'build', f))

    # ---- the DMG: background (540 x 380 and @2x) with the drag hint; the volume icon is build/icon.icns
    def bg_svg(k):
        w, h = 540 * k, 380 * k
        rings = ''.join('<circle cx="%d" cy="%d" r="%d" fill="none" stroke="#ffffff" stroke-opacity="0.05" stroke-width="%d"/>' % (140 * k, 170 * k, r * k, 10 * k) for r in (70, 110, 150, 190))
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">' % (w, h, w, h) +
                '<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1a1f3f"/><stop offset="1" stop-color="#0f1224"/></linearGradient></defs>'
                '<rect width="%d" height="%d" fill="url(#g)"/>' % (w, h) + rings +
                '<path d="M%d %d H%d" stroke="#e2c85e" stroke-width="%d" stroke-linecap="round"/>' % (222 * k, 170 * k, 312 * k, 4 * k) +
                '<path d="M%d %d L%d %d L%d %d" fill="none" stroke="#e2c85e" stroke-width="%d" stroke-linecap="round" stroke-linejoin="round"/>' % (298 * k, 158 * k, 314 * k, 170 * k, 298 * k, 182 * k, 4 * k) +
                '<text x="%d" y="%d" fill="#ffffff" fill-opacity="0.85" font-family="Helvetica Neue, Helvetica, Arial, sans-serif" font-size="%d" text-anchor="middle">Drag Fortuan 4:2:1 Alpha to Applications</text>' % (270 * k, 318 * k, 15 * k) +
                '<text x="%d" y="%d" fill="#ffffff" fill-opacity="0.5" font-family="Helvetica Neue, Helvetica, Arial, sans-serif" font-size="%d" text-anchor="middle">Your settings from AudioLab Pro come along</text>' % (270 * k, 342 * k, 12 * k) +
                '</svg>')
    for k, name in ((1, 'background.png'), (2, 'background@2x.png')):
        b = subprocess.run(['rsvg-convert'], input=bg_svg(k).encode(), stdout=subprocess.PIPE, check=True).stdout
        save(os.path.join(D, 'build', name), b)

    # ---- the website and the PWA
    web = {16: full[16], 32: full[32], 48: full[48], 180: full[180], 192: full[192], 512: full[512]}
    for n, b in web.items(): save(os.path.join(IA, 'web-%d.png' % n), b)
    for n in (16, 32, 48): save(os.path.join(ROOT, 'favicon-%d.png' % n), web[n])
    save(os.path.join(ROOT, 'apple-touch-icon.png'), web[180]); save(os.path.join(ROOT, 'icon-192.png'), web[192]); save(os.path.join(ROOT, 'icon-512.png'), web[512])

    # ---- the picker: Fortuan 4:2:1 first and the default (the earlier icons stay choosable)
    save(os.path.join(PK, 'fortuan.png'), mac[512])
    save(os.path.join(PK, 'thumb', 'fortuan.png'), full[128])
    for n in (16, 32, 48): save(os.path.join(PK, 'small', 'fortuan-%d.png' % n), full[n])
    pj = os.path.join(PK, 'icons.json'); J = json.load(open(pj))
    J['default'] = 'fortuan'   # previous_default stays (it only maps choices saved before IC4)
    ic = {'id': 'fortuan', 'name': 'Fortuan 4:2:1', 'file': 'fortuan.png', 'small': {'16': 'small/fortuan-16.png', '32': 'small/fortuan-32.png', '48': 'small/fortuan-48.png'},
          'design_code': 'docs/brand/fortuan-app-icon.png', 'added': 'RN'}
    g0 = J['groups'][0]
    g0['icons'] = [ic] + [x for x in g0['icons'] if x.get('id') != 'fortuan']
    g0['name'] = 'Fortuan 4:2:1 and the field'
    json.dump(J, open(pj, 'w'), indent=1); open(pj, 'a').write('\n')

    # ---- Icon Composer (macOS 26): the marks without the tile, full bleed, over the tile's colour as the fill
    layer = render(geom.svg(1024, tile_frac=1.0, tile=False, bg=geom.TILE), 1024)
    lp = os.path.join(HERE, 'out', 'layer-1024.png'); save(lp, layer)
    subprocess.run([sys.executable, os.path.join(IA, 'mac-icon', 'make_icon.py'), lp, geom.TILE], check=True)
    print('icons written: icns %d bytes, ico 10 sizes, %d app pictures, DMG background, doc icons, favicons, picker' % (len(icns), len(mac) + len(full)))


if __name__ == '__main__':
    main()
