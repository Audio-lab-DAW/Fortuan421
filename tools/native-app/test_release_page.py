#!/usr/bin/env python3
"""release_page.py against a release that is a dictionary in memory."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from release_page import MANIFEST, tidy

WIN, MAC = 'Fortuan-Native-windows-x64.zip', 'Fortuan-Native-mac-universal.zip'
NOTES = 'v1.863 Fortuan runs on Linux.\nv1.863 A second line.\nv1.862 An older line.'


class Fake:
    def __init__(self, names, tag='fortuan-1.863-build1500'):
        self.files = {i + 1: n for i, n in enumerate(names)}
        self.tag, self.title, self.body, self.calls = tag, 'Fortuan 1.863 (native app, build 1500)', 'Old text.\n  Commit 0123456789, run 77.', []

    def release(self, tag=None, rid=None):
        return {'id': 9, 'tag_name': self.tag, 'name': self.title, 'body': self.body, 'assets': [{'id': i, 'name': n} for i, n in self.files.items()]}

    def rename(self, asset, name): self.calls.append('rename'); self.files[asset] = name
    def drop(self, asset): self.calls.append('drop'); del self.files[asset]
    def read(self, asset): return json.dumps({'notes': NOTES})
    def write(self, rid, title, body): self.calls.append('write'); self.title, self.body = title, body
    def names(self): return sorted(self.files.values())


fails = 0
def check(ok, what):
    global fails
    fails += not ok
    print('ok  ' if ok else 'FAIL', what)


L = 'Fortuan-Native-linux-x64.'
g = Fake([MAC, WIN, MANIFEST, L + 'AppImage', L + 'deb', L + 'rpm', L + 'flatpak', L + 'snap'])
tidy(g, 'o/r')
check(g.names() == sorted([MAC, WIN, MANIFEST, 'Fortuan-Linux.AppImage', 'Fortuan-Linux.deb', 'Fortuan-Linux.rpm']), 'Linux has three short names, the store packages are off the page')
check({1: MAC, 2: WIN, 3: MANIFEST}.items() <= g.files.items(), 'the update zips and the manifest are the same files as before')
check(g.title == 'Fortuan 1.863', 'the title is the name and the version')
b = g.body
check('releases/download/fortuan-1.863-build1500/Fortuan-Linux.deb' in b and f'download/fortuan-1.863-build1500/{WIN})' in b and 'Unzip it and open' in b, 'every file is a link with what to do')
check('## New in 1.863\n- Fortuan runs on Linux.\n- A second line.\n' in b and 'older line' not in b, "only this version's changes are listed")
check(b.rstrip().endswith('Build 1500, commit 0123456789, run 77.'), 'the build line is kept')
check('flatpak' not in b and 'Fortuan OS' not in b and 'docs/install.md' in b, 'nothing about files that are not there')
n = len(g.calls)
tidy(g, 'o/r')
check(len(g.calls) == n, 'a second run changes nothing')

g = Fake([MAC, WIN, MANIFEST, 'Fortuan-Linux.deb', L + 'deb', L + 'rpm'])
tidy(g, 'o/r')
check(g.names() == sorted([MAC, WIN, MANIFEST, 'Fortuan-Linux.deb', 'Fortuan-Linux.rpm']) and g.files[5] == 'Fortuan-Linux.deb', 'a run that stopped halfway is finished')

g = Fake([MAC, WIN, MANIFEST])
tidy(g, 'o/r')
check('**Linux**' not in g.body and g.names() == sorted([MAC, WIN, MANIFEST]), 'a release without Linux files says nothing about Linux')

g = Fake([MAC, WIN, MANIFEST, 'Fortuan-Windows.exe', 'Fortuan-Mac.pkg', 'Fortuan-OS-MacBook.img.xz'])
tidy(g, 'o/r')
check('Fortuan-Windows.exe)' in g.body and 'Fortuan-Mac.pkg)' in g.body and g.body.count('follow the installer') == 2, 'installers take the place of the zips in the table')
check(f'`{MANIFEST}`, `{WIN}`, `{MAC}` are for the updates' in g.body and 'Fortuan-OS-MacBook.img.xz)' in g.body, 'the zips are then named as update files, and the system has its line')

g = Fake([MAC], tag='cortex-models')
try:
    tidy(g, 'o/r'); check(False, 'another release is refused')
except SystemExit:
    check(g.calls == [], 'another release is refused and left alone')
print(f'{fails} failed')
sys.exit(fails > 0)
