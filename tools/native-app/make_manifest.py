#!/usr/bin/env python3
"""Task IAU: the list the installed app reads to find a new version (native/app/frame/updater.h).

  make_manifest.py --version 1.803 --build 290 --base https://github.com/<repo>/releases/download/<tag> \
      --mac Fortuan-Native-mac-universal.zip --win Fortuan-Native-windows-x64.zip --notes update-notes.txt --out fortuan-native-manifest.json

Size and SHA-256 are those of the files given here. The Mac zip is universal, so Apple Silicon (top level) and Intel
(block macx64) name the same file. An app only offers what is newer than itself, and refuses a file that differs."""
import argparse, hashlib, json, os, re, sys


def entry(path, base):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    size = os.path.getsize(path)
    if not size:
        sys.exit(f'{path} is empty')
    return {'url': f'{base.rstrip("/")}/{os.path.basename(path)}', 'size': size, 'sha256': h.hexdigest()}


def main():
    a = argparse.ArgumentParser()
    for k in ('version', 'build', 'base', 'mac', 'win', 'notes', 'out'):
        a.add_argument('--' + k, required=True)
    a = a.parse_args()
    if not re.fullmatch(r'\d+(\.\d+)+', a.version):
        sys.exit(f'not a version: {a.version!r}')
    if not a.base.startswith('https://github.com/'):
        sys.exit('the app only takes downloads from https://github.com/')
    with open(a.notes, encoding='utf-8') as f:
        notes = [l.strip() for l in f if re.match(r'v\d+(\.\d+)+ ', l)][:40]  # newest first; the app shows those newer than itself
    m = {'version': a.version, 'build': int(a.build), 'notes': '\n'.join(notes), **entry(a.mac, a.base)}
    m['macx64'] = entry(a.mac, a.base)
    m['win'] = entry(a.win, a.base)
    with open(a.out, 'w', encoding='utf-8') as f:
        json.dump(m, f, ensure_ascii=False, indent=1)
    print(json.dumps({k: v for k, v in m.items() if k != 'notes'}, indent=1))


main()
