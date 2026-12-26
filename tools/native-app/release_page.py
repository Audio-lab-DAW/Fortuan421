#!/usr/bin/env python3
"""The download page of a release: short file names, a plain title and a text that says what each file is for.

  release_page.py --repo Fortuan-Audio/Fortuan [--tag fortuan-1.863-build1500 | --id 123] [--dry]

Run by downloads.yml after native-ui.yml has published (no --tag: the Latest release), and by whoever adds a file to the
page later. Running it twice changes nothing. It renames by GitHub's own "rename a file of a release", so no file is sent
again, and it never touches the two zips of the app's own updates or fortuan-native-manifest.json: installed copies find
their update through those names (native/app/frame/updater.h). --dry only reads, and prints what it would write."""
import argparse, json, re, subprocess, sys

# on the page -> as the build writes it
RENAME = {'Fortuan-Linux.AppImage': 'Fortuan-Native-linux-x64.AppImage', 'Fortuan-Linux.deb': 'Fortuan-Native-linux-x64.deb',
          'Fortuan-Linux.rpm': 'Fortuan-Native-linux-x64.rpm'}
# for the two Linux stores, not for the page: from a file they need a Terminal command and reach fewer devices
DROP = ('Fortuan-Native-linux-x64.flatpak', 'Fortuan-Native-linux-x64.snap')
MANIFEST = 'fortuan-native-manifest.json'
STORE = 'https://apps.microsoft.com/detail/9P05V47HX6KB'


class Gh:
    """A repository's releases, through `gh api`."""
    def __init__(self, repo, dry=False):
        self.repo, self.dry = repo, dry

    def api(self, path, *a):
        return subprocess.run(['gh', 'api', f'repos/{self.repo}/{path}', *a], check=True, capture_output=True, text=True).stdout

    def release(self, tag=None, rid=None):
        return json.loads(self.api(f'releases/{rid}' if rid else f'releases/tags/{tag}' if tag else 'releases/latest'))

    def rename(self, asset, name):
        self.dry or self.api(f'releases/assets/{asset}', '-X', 'PATCH', '-f', f'name={name}')

    def drop(self, asset):
        self.dry or self.api(f'releases/assets/{asset}', '-X', 'DELETE')

    def read(self, asset):
        return self.api(f'releases/assets/{asset}', '-H', 'Accept: application/octet-stream')

    def write(self, rid, title, body):
        print(title, body, sep='\n\n') if self.dry else self.api(f'releases/{rid}', '-X', 'PATCH', '-f', f'name={title}', '-f', f'body={body}')


def new_in(notes, version):
    """This version's own lines of the update notes, without the version in front."""
    return [m[1] for m in (re.match(rf'v{re.escape(version)} (.+)', l.strip()) for l in notes.split('\n')) if m]


def text(repo, tag, version, names, notes, tail):
    """The page's text for the files that are there."""
    link = lambda n: f'[`{n}`](https://github.com/{repo}/releases/download/{tag}/{n})'
    doc = f'https://github.com/{repo}/blob/main/docs/install.md'
    first = lambda *c: next((n for n in c if n in names), None)
    rows = []
    win = first('Fortuan-Windows.exe', 'Fortuan-Native-windows-x64.zip')
    if win:
        how = 'Open it and follow the installer.' if win.endswith('.exe') else 'Unzip it and open `Fortuan Native.exe` in the folder.'
        rows.append(f'| **Windows** 10 or 11 | {link(win)} | {how} Signed and kept up to date: [Fortuan in the Microsoft Store]({STORE}). |')
    mac = first('Fortuan-Mac.pkg', 'Fortuan-Mac.dmg', 'Fortuan-Native-mac-universal.zip')
    if mac:
        how = {'pkg': 'Open it and follow the installer.', 'dmg': 'Open it and drag Fortuan into Applications.'}.get(mac.rsplit('.', 1)[1], 'Unzip it and move `Fortuan Native.app` into Applications.')
        rows.append(f'| **Mac** with Apple Silicon or Intel, macOS 12 or newer | {link(mac)} | {how} |')
    linux = [(n, w) for n, w in (('Fortuan-Linux.AppImage', 'every distribution: allow it to run as a program, then open it'),
                                 ('Fortuan-Linux.deb', 'Ubuntu, Debian, Mint'), ('Fortuan-Linux.rpm', 'Fedora, openSUSE')) if n in names]
    if linux:
        rows.append('| **Linux**, 64-bit PC | ' + '<br>'.join(link(n) for n, _ in linux) + ' | ' + '<br>'.join(w[0].upper() + w[1:] for _, w in linux) + ' |')
    system = sorted(n for n in names if n.startswith('Fortuan-OS-'))
    if system:
        rows.append('| **Fortuan OS**, the computer starts straight into Fortuan. For now: MacBook Pro 15-inch, 2017 | ' + '<br>'.join(link(n) for n in system) +
                    f' | [How to put it on the MacBook](https://github.com/{repo}/blob/main/tools/own-system/README.md) |')
    out = ['Fortuan is a free and open source DAW, in alpha.', '', '| For | Download | Then |', '|---|---|---|', *rows, '']
    if win or mac:
        out += [f'The Windows and Mac downloads here are not signed yet, so the computer asks once before the first start. [How to answer it]({doc}).', '']
    if MANIFEST in names:
        both = [n for n in ('Fortuan-Native-windows-x64.zip', 'Fortuan-Native-mac-universal.zip') if n in names and n not in (win, mac)]
        out += [f'`{MANIFEST}`' + ''.join(f', `{n}`' for n in both) + (' are' if both else ' is') + ' for the updates inside the app.', '']
    lines = new_in(notes, version)
    if lines:
        out += [f'## New in {version}', *('- ' + l for l in lines), '']
    if tail:
        out.append(tail)
    return '\n'.join(out).rstrip() + '\n'


def tidy(gh, repo, tag=None, rid=None):
    r = gh.release(tag, rid)
    have = {a['name']: a['id'] for a in r['assets']}
    for name in DROP:
        if name in have:
            gh.drop(have.pop(name))
            print('off the page:', name)
    for new, old in RENAME.items():
        if old not in have:
            continue
        if new in have:  # a run before this one stopped halfway: the file with the build's name is the newer one
            gh.drop(have.pop(new))
        gh.rename(have[old], new)
        have[new] = have.pop(old)
        print(old, '->', new)
    m = re.fullmatch(r'fortuan-(\d+(?:\.\d+)+)-build(\d+)', r['tag_name'])
    if not m:
        sys.exit(f'{r["tag_name"]} is not an app release')
    notes = ''
    if MANIFEST in have:
        try:
            notes = json.loads(gh.read(have[MANIFEST])).get('notes', '')
        except Exception as e:  # the page is fine without the list of changes
            print(f'::warning title=Download page::the changes were not read: {getattr(e, "stderr", None) or e}')
    tail = next((l.strip() for l in (r.get('body') or '').split('\n') if re.match(r'\s*(Commit|Build) ', l)), '')
    tail = re.sub(r'^Commit (\w+), run (\d+)\.?$', rf'Build {m[2]}, commit \1, run \2.', tail)
    title, body = f'Fortuan {m[1]}', text(repo, r['tag_name'], m[1], set(have), notes, tail)
    if (r.get('name'), (r.get('body') or '').replace('\r\n', '\n')) != (title, body):
        gh.write(r['id'], title, body)
        print('title and text written')
    return sorted(have)


if __name__ == '__main__':
    a = argparse.ArgumentParser()
    a.add_argument('--repo', required=True)
    a.add_argument('--tag')
    a.add_argument('--id')
    a.add_argument('--dry', action='store_true')
    a = a.parse_args()
    print('on the page:', ', '.join(tidy(Gh(a.repo, a.dry), a.repo, a.tag, a.id)))
