#!/usr/bin/env python3
"""Task IAU: keeps the builds that a new one replaces, so "Revert to older version" in the app has something to go back to.

  keep_older.py --repo Fortuan-Audio/Fortuan --new fortuan-1.832-build500 [--keep 30]

Run by native-ui.yml after a new release is out. Every older app release (fortuan-<version>-build<n>) moves into ONE release,
"Older versions" (tag older-versions, a pre-release, so it is never the Latest one), and is deleted from the page. The app
reads its list, older-versions.json: newest first, one build per version, each with its own changes and, per platform, url,
size and SHA-256 (the fields of make_manifest.py). A release that could not be moved stays where it is until the next time."""
import argparse, hashlib, json, os, re, subprocess, sys, tempfile

TAG, INDEX, MANIFEST = 'older-versions', 'older-versions.json', 'fortuan-native-manifest.json'
MAC, WIN = 'Fortuan-Native-mac-universal.zip', 'Fortuan-Native-windows-x64.zip'
FIRST = (1, 811)  # versions before this one cannot take part in an update


def num(v):
    return tuple(int(x) for x in v.split('.'))


class Gh:
    """The releases of a repository, through the gh program."""
    def __init__(self, repo):
        self.repo = repo

    def run(self, *a):
        return subprocess.run(['gh', *a], check=True, capture_output=True, text=True).stdout

    def releases(self):
        out = self.run('api', f'repos/{self.repo}/releases?per_page=100', '--paginate', '--jq', '.[]|{tag:.tag_name,date:.published_at}')
        return [json.loads(l) for l in out.splitlines() if l.strip()]

    def assets(self, tag):
        return self.run('release', 'view', tag, '-R', self.repo, '--json', 'assets', '--jq', '.assets[].name').split('\n')[:-1]

    def download(self, tag, name, folder):
        self.run('release', 'download', tag, '-R', self.repo, '-p', name, '-D', folder, '--clobber')
        return os.path.join(folder, name)

    def upload(self, tag, path):
        self.run('release', 'upload', tag, path, '-R', self.repo, '--clobber')

    def create(self, tag, target):
        self.run('release', 'create', tag, '-R', self.repo, '--prerelease', '--latest=false', '--target', target, '--title', 'Older versions',
                 '--notes', 'Earlier builds of Fortuan. The app itself reads them: Help > Check for Updates > Revert to older version. '
                            'To install Fortuan, take the release marked Latest.')

    def drop_asset(self, tag, name):
        self.run('release', 'delete-asset', tag, name, '-R', self.repo, '--yes')

    def drop_release(self, tag):
        self.run('release', 'delete', tag, '-R', self.repo, '--yes', '--cleanup-tag')


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def own_notes(notes, version, before):
    """The lines about this version: newer than the version kept before it (or only its own, when none is kept)."""
    r = []
    for l in notes.split('\n'):
        m = re.match(r'v(\d+(?:\.\d+)+) ', l)
        if m and num(m[1]) <= num(version) and (num(m[1]) > num(before) if before else num(m[1]) == num(version)):
            r.append(l)
    return '\n'.join(r)


def merged(kept, new, keep):
    """The list with the new entries in it: newest first, the newest build of each version, at most `keep`."""
    best = {}
    for e in kept + new:
        if e['version'] not in best or best[e['version']]['build'] < e['build']:
            best[e['version']] = e
    return sorted(best.values(), key=lambda e: num(e['version']), reverse=True)[:keep]


def keep_older(gh, repo, new_tag, target, keep):  # repo: the name the download addresses carry
    rel = gh.releases()
    old = [r for r in rel if r['tag'] != new_tag and re.fullmatch(r'fortuan-\d+(\.\d+)+-build\d+', r['tag'])]
    have = any(r['tag'] == TAG for r in rel)
    base = f'https://github.com/{repo}/releases/download/{TAG}'
    ok = True
    with tempfile.TemporaryDirectory() as tmp:
        names = set(gh.assets(TAG)) if have else set()
        kept = []
        if INDEX in names:
            with open(gh.download(TAG, INDEX, tmp), encoding='utf-8') as f:
                kept = json.load(f)['versions']
        moved, added = [], []
        for r in sorted(old, key=lambda r: num(r['tag'].split('-')[1])):  # oldest first: each one's changes start after the one before
            try:
                version, build = r['tag'].split('-')[1], int(r['tag'].rsplit('build', 1)[1])
                if num(version) >= FIRST and MANIFEST in gh.assets(r['tag']):
                    with open(gh.download(r['tag'], MANIFEST, tmp), encoding='utf-8') as f:
                        m = json.load(f)
                    entry = {'version': version, 'build': build, 'date': (r['date'] or '')[:10]}
                    if not have:
                        gh.create(TAG, target)
                        have = True
                    for name, block in ((MAC, m), (WIN, m['win'])):
                        path = gh.download(r['tag'], name, tmp)
                        if sha(path) != block['sha256']:
                            raise ValueError(f'{name} differs from its manifest')
                        named = name.replace('Fortuan-Native-', f'Fortuan-Native-{version}-build{build}-')
                        os.replace(path, os.path.join(tmp, named))
                        gh.upload(TAG, os.path.join(tmp, named))
                        os.remove(os.path.join(tmp, named))
                        e = {'url': f'{base}/{named}', 'size': block['size'], 'sha256': block['sha256']}
                        if name == MAC:
                            entry.update(e)
                            entry['macx64'] = e
                        else:
                            entry['win'] = e
                    lower = [e['version'] for e in kept + added if num(e['version']) < num(version)]
                    entry['notes'] = own_notes(m['notes'], version, max(lower, key=num) if lower else None)
                    added.append(entry)
                moved.append(r['tag'])
            except Exception as e:  # it stays on the page; the next build tries again
                ok = False
                print(f'::warning title=Older versions::{r["tag"]} was not moved: {getattr(e, "stderr", None) or e}')
        if added:
            versions = merged(kept, added, keep)
            path = os.path.join(tmp, INDEX)
            with open(path, 'w', encoding='utf-8') as f:
                json.dump({'versions': versions}, f, ensure_ascii=False, indent=1)
            gh.upload(TAG, path)
            used = {e[k]['url'].rsplit('/', 1)[1] if k else e['url'].rsplit('/', 1)[1] for e in versions for k in ('', 'win')}
            for name in gh.assets(TAG):
                if name != INDEX and name not in used:
                    gh.drop_asset(TAG, name)
        for tag in moved:  # only now: the list that names the moved files is up
            gh.drop_release(tag)
    print(f'moved {len(added)}, deleted {len(moved)} releases')
    return ok


if __name__ == '__main__':
    a = argparse.ArgumentParser()
    a.add_argument('--repo', required=True)
    a.add_argument('--link-repo', help='the name in the download addresses, when it is not --repo')
    a.add_argument('--new', required=True)
    a.add_argument('--target', default=os.environ.get('GITHUB_SHA', 'main'))
    a.add_argument('--keep', type=int, default=30)
    a = a.parse_args()
    keep_older(Gh(a.repo), a.link_repo or a.repo, a.new, a.target, a.keep)
