#!/usr/bin/env python3
# task NUI stage 6: Fractals as a .421 WITH its vocals (the 10 FLACs of tools/test-songs/vox as audio/ parts), for the
# native app's play check (fortuan_native_play_test) and for trying the preview without the Electron app.
#   python3 tools/native-app/make_fractals_421.py <almodel> <out.421>
# The song is the native lab's reference Fractals (tools/native-lab/ref/doc/fractals.json.gz, saved by the page, with the
# "Vocals (original)" track whose clips name buffers frxvox01..10); almodel writes the .421, this script adds the audio
# parts and their manifest rows (spec docs/project-file-v2-spec.md, section 5). No peaks: the app makes them on open.
import gzip, json, os, struct, subprocess, sys, tempfile, zipfile

almodel, out = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.normpath(os.path.join(here, '..', '..'))
with tempfile.TemporaryDirectory() as td:
    src = os.path.join(td, 'fractals.json')
    with gzip.open(os.path.join(repo, 'tools/native-lab/ref/doc/fractals.json.gz')) as f, open(src, 'wb') as g:
        g.write(f.read())
    base = os.path.join(td, 'base.421')
    subprocess.run([almodel, 'save', src, base], check=True)
    rows, parts = [], []
    for i in range(1, 11):
        fl = os.path.join(repo, 'tools/test-songs/vox/fractals_vox_%02d.flac' % i)
        b = open(fl, 'rb').read()
        assert b[:4] == b'fLaC'
        si = b[8:8 + 34]  # STREAMINFO body
        x = int.from_bytes(si[10:18], 'big')
        sr, ch, bps, n = x >> 44, ((x >> 41) & 7) + 1, ((x >> 36) & 31) + 1, x & ((1 << 36) - 1)
        bid = 'frxvox%02d' % i
        rows.append({'id': bid, 'sr': sr, 'ch': ch, 'len': n, 'enc': 'flac%d' % bps, 'bytes': len(b),
                     'part': 'audio/%s.flac' % bid, 'name': 'Vocal %d' % i, 'src': 'embed'})
        parts.append(('audio/%s.flac' % bid, b))
    zin = zipfile.ZipFile(base)
    man = json.loads(zin.read('manifest.json'))
    man['audio'] = rows
    req = man.get('required') or []
    if 'flac' not in req:
        man['required'] = req + ['flac']
    with zipfile.ZipFile(out, 'w') as z:
        for it in zin.infolist():
            if it.filename == 'manifest.json':
                continue
            z.writestr(it, zin.read(it.filename))
        for name, b in parts:
            z.writestr(zipfile.ZipInfo(name), b, compress_type=zipfile.ZIP_STORED)
        z.writestr('manifest.json', json.dumps(man, separators=(',', ':')), compress_type=zipfile.ZIP_DEFLATED)
print(out)
