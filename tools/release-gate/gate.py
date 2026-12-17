#!/usr/bin/env python3
"""AudioLab release gate (task HF1, parallel since task RG2). Decides whether a snapshot of main may go to installed apps.

  python3 tools/release-gate/gate.py [--rev SHA] [--only a,b,c,cf,d,e] [--scen a,b] [--shard 1/8] [--out DIR]
                                     [--ref VERSION] [--promote] [--push] [--quick] [--skip-ui] [--secs 60] [--here]

It tests one snapshot (--rev, default origin/main) in a fresh git worktree (out/new), never your working copy (unless --here):
  a  lint.js: no top-level function name defined twice, no element id written twice
  b  every UI test in tools/ui-tests (a failure is run again on the reference build with the reference's own copy of the test:
     failing there too = old, not a regression; passing there = run once more on the new build, passing then = flaky).
     Tests for a release that is not in the snapshot are skipped (the '# for:' rule, docs/release-gate.md).
  c  the start-up smoke test in the real desktop app (smoke_electron.js), every MIDI scenario (or --scen)
  cf frame times of the idle app against the reference build
  d  every main window opened and closed; the update window with 40 long lines keeps Update and Later in view
  e  the Fractals levels and every export line of export_same.py against the reference (audio-changes.json allows named lines)
--only runs some of the steps and --shard k/n one part of the UI tests: GitHub runs the parts in parallel
(.github/workflows/release-gate.yml) and promote.py merges the part results and decides. Without --only every step runs here and,
with --promote, promote.py is called at the end.
The reference build is the one installed apps get now: the 'release' branch's app-version.json (its commit), else
desktop/app-version.json on main, or --ref. Result: OUT/result.json (and gate.log); exit 0 only when every step run passed."""
import sys, os, json, subprocess, shutil, time, re, argparse

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
ap = argparse.ArgumentParser()
ap.add_argument('--rev', default='origin/main', help='the snapshot to test (a commit of main)')
ap.add_argument('--only', default='a,b,c,cf,d,e', help='steps to run: a,b,c,cf,d,e,g (g: the light gate\'s save and reopen and export, light_checks.py)')
ap.add_argument('--warn', default='', help='task GT1: steps (letters, as in --only) whose failure is only a warning, never a block (nightly run)')
ap.add_argument('--scen', help='smoke scenarios for step c (default: all)')
ap.add_argument('--shard', default='1/1', help='k/n: run every n-th UI test starting at k')
ap.add_argument('--out', default=os.path.join(HERE, 'out'))
ap.add_argument('--label', default='', help='name of this part (for the merged result)')
ap.add_argument('--ref'); ap.add_argument('--promote', action='store_true'); ap.add_argument('--push', action='store_true')
ap.add_argument('--quick', action='store_true', help='smoke scenarios at 20 s, no UI tests (for trying the gate, never promotes)')
ap.add_argument('--skip-ui', action='store_true'); ap.add_argument('--secs', type=int, default=60)
ap.add_argument('--freeze', action='store_true', help='gone since task RG2 (the gate tests a snapshot); accepted and ignored')
ap.add_argument('--here', action='store_true', help='test the working copy as it is (never promotes)')
ap.add_argument('--native', help='task MG1: a native block (JSON) to check and put into the release manifest with this promotion')
ap.add_argument('--native-only', action='store_true', help='task MG1: only check the --native block and, with --promote, offer it; the program version stays')
A = ap.parse_args()
OUT = os.path.abspath(A.out)
os.makedirs(OUT, exist_ok=True)
LOG = open(os.path.join(OUT, 'gate.log'), 'a', encoding='utf-8')
def say(*a):
    m = ' '.join(str(x) for x in a); print(m, flush=True); LOG.write(m + '\n'); LOG.flush()
def sh(cmd, cwd=REPO, timeout=None, env=None, check=False):
    r = subprocess.run(cmd, cwd=cwd, shell=isinstance(cmd, str), capture_output=True, text=True, timeout=timeout, env=env)
    if check and r.returncode: raise SystemExit('command failed: %s\n%s%s' % (cmd, r.stdout[-2000:], r.stderr[-2000:]))
    return r
WARN = set(x.strip() for x in A.warn.split(',') if x.strip())
ONLY = set(x.strip() for x in A.only.split(',') if x.strip())
if A.quick or A.skip_ui: ONLY.discard('b')
RES = {'started': time.strftime('%Y-%m-%d %H:%M:%S'), 'label': A.label or A.only, 'only': sorted(ONLY), 'steps': {}, 'fail': []}
def step(name, ok, detail):
    RES['steps'][name] = {'ok': bool(ok), 'detail': detail}
    say(('PASS ' if ok else 'FAIL ') + name + (': ' + detail if isinstance(detail, str) and detail else ''))
    if not ok: (RES.setdefault('warn', []) if name.split()[0] in WARN else RES['fail']).append(name)
if A.freeze: say('note: --freeze is gone (task RG2): the gate tests a snapshot and nothing waits for it')

# ---------- the trees: the snapshot and the reference (the build installed apps have) ----------
def worktree(path, rev):
    if os.path.isdir(path): sh(['git', 'worktree', 'remove', '--force', path]); shutil.rmtree(path, ignore_errors=True)
    sh(['git', 'worktree', 'prune']); sh(['git', 'worktree', 'add', '--detach', path, rev], check=True)
    return path
sh(['git', 'fetch', '-q', 'origin', 'main'], timeout=300)
sh(['git', 'fetch', '-q', 'origin', '+refs/heads/release:refs/remotes/origin/release'], timeout=300)   # may not exist yet
def release_manifest():
    r = sh(['git', 'show', 'origin/release:app-version.json'])
    try: return json.loads(r.stdout) if r.returncode == 0 else None
    except Exception: return None

if A.native_only:
    if not A.native: raise SystemExit('--native-only needs --native BLOCK.json')
    r = sh(['python3', os.path.join(HERE, 'native_block.py'), 'check', os.path.abspath(A.native), '--download'], timeout=3600); say(r.stdout.strip())
    step('f native build', r.returncode == 0, (r.stdout.strip().splitlines() or [r.stderr[-300:]])[-1])
    if r.returncode == 0 and A.promote and not A.here:
        r = sh(['python3', os.path.join(HERE, 'promote.py'), '--native-only', os.path.abspath(A.native)] + (['--push'] if A.push else [])); say(r.stdout.strip(), r.stderr.strip()[-500:])
        RES['promotedNative'] = r.returncode == 0
    RES['passed'] = not RES['fail']; json.dump(RES, open(os.path.join(OUT, 'result.json'), 'w'), indent=1); sys.exit(0 if RES['passed'] else 1)

NEW = REPO if A.here else worktree(os.path.join(OUT, 'new'), A.rev)
VER = re.search(r"const VERSION='([\d.]+)'", open(os.path.join(NEW, 'index.html'), encoding='utf-8').read()).group(1)
import hashlib
IDX_SHA = hashlib.sha256(open(os.path.join(NEW, 'index.html'), 'rb').read()).hexdigest()
lg = sh(['git', 'log', '--format=%H %s', 'origin/main']).stdout.splitlines()
def release_commit(v): return next((l.split()[0] for l in lg if l.split(' ', 1)[1].startswith('v%s:' % v)), None)
rel = release_manifest()
if A.ref: REFV, refc = A.ref, release_commit(A.ref)
elif rel and rel.get('commit'): REFV, refc = rel['version'], rel['commit']
else:
    REFV = json.load(open(os.path.join(NEW, 'desktop', 'app-version.json')))['version']; refc = release_commit(REFV)
if not refc and ONLY & {'b', 'cf', 'e'}: raise SystemExit('no release commit for the reference v%s' % REFV)
refc = refc or ''
ALLSCEN_ = 'real,none,keyboard,push1,push1-loop,push1-loop-on,iac-push,iac-push-short,loopback,loopback-maps,macnames,mackie-loop,mackie-loop-on,noise'
need_ref = bool(ONLY & {'b', 'cf', 'e'})
REF = worktree(os.path.join(OUT, 'ref'), refc) if need_ref else None
RES.update(scen=(A.scen or ALLSCEN_).split(',') if 'c' in ONLY else [], shard=A.shard if 'b' in ONLY else None, version=VER, indexSha=IDX_SHA, ref=REFV, refCommit=refc, commit=sh(['git', 'rev-parse', 'HEAD'], cwd=NEW).stdout.strip())
say('release gate [%s]: v%s (%s) against the installed build v%s (%s)' % (RES['label'], VER, RES['commit'][:10], REFV, refc[:10]))

# the desktop app for the smoke test: Electron from desktop/node_modules (or ELECTRON), the app files of each tree
def electron_of(d):
    r = sh(['node', '-e', "process.stdout.write(require(process.argv[1]))", os.path.join(d, 'node_modules', 'electron')])
    last = (r.stdout.strip().splitlines() or [''])[-1].strip()   # Electron 45 may print "Downloading Electron binary..." first
    return last if r.returncode == 0 and last and os.path.exists(last) else ''
ELECTRON = os.environ.get('ELECTRON') or ''
if ONLY & {'b', 'c', 'cf', 'd'} and not ELECTRON:
    for d in (os.path.join(NEW, 'desktop'), os.path.join(REPO, 'desktop')):
        ELECTRON = electron_of(d)
        if ELECTRON: break
    if not ELECTRON:
        say('installing Electron for the smoke test'); sh('npm install --no-save electron@45', cwd=os.path.join(NEW, 'desktop'), timeout=900)
        ELECTRON = electron_of(os.path.join(NEW, 'desktop'))
for T in (NEW, REF):
    if T: os.makedirs(os.path.join(T, 'desktop', 'app'), exist_ok=True); shutil.copy(os.path.join(T, 'index.html'), os.path.join(T, 'desktop', 'app', 'index.html'))
ENV = dict(os.environ, ELECTRON=ELECTRON)
XV = ['xvfb-run', '-a', '-s', '-screen 0 4000x2200x24'] if shutil.which('xvfb-run') and sys.platform.startswith('linux') else []

# ---------- a) lint ----------
if 'a' in ONLY:
    r = sh(['node', os.path.join(HERE, 'lint.js'), os.path.join(NEW, 'index.html')])
    step('a lint', r.returncode == 0, r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr[-300:])
    if r.returncode: say(r.stdout)
    # task FUA: the updater must recognise the app by its real name (a rename once left 14-15 Dec apps unable to full-update)
    r = sh(['node', os.path.join(NEW, 'desktop', 'scripts', 'update_name_check.js'), os.path.join(NEW, 'index.html')])
    step('a update name', r.returncode == 0, (r.stdout.strip().splitlines() or [r.stderr[-300:]])[-1])
    if r.returncode: say(r.stdout)
    # task ICN (17 Dec): the Mac icons must decode to the logo at every size, with 16/32 px as is32/il32 (PNG icp4/icp5 draw as noise in small rows)
    ic = os.path.join(NEW, 'tools', 'mac-icon', 'icns_check.py')
    if os.path.exists(ic):
        b = os.path.join(NEW, 'desktop', 'build')
        r = sh(['python3', '-I', ic, os.path.join(b, 'icon.icns'), os.path.join(NEW, 'desktop', 'dock-icon.png'), '--any-art', os.path.join(b, 'doc.icns')])
        step('a Mac icon', r.returncode == 0, (r.stdout.strip().splitlines() or [r.stderr[-300:]])[-1])
        if r.returncode: say(r.stdout)

# ---------- c, cf, d) the start-up smoke test, frame times and the windows ----------
ALLSCEN = ALLSCEN_   # every scenario of smoke_electron.js
SCEN = A.scen or ALLSCEN
secs = 20 if A.quick else A.secs
def smoke(tree, scen, secs, extra=(), tag=''):
    js = os.path.join(OUT, 'smoke-%s%s.json' % (os.path.basename(tree), tag))
    r = sh(XV + ['node', os.path.join(HERE, 'smoke_electron.js'), '--desktop', os.path.join(tree, 'desktop'), '--secs', str(secs), '--scen', scen, '--json', js] + list(extra), env=ENV, timeout=3600)
    try: data = json.load(open(js))
    except Exception: data = []
    return r, data
if 'c' in ONLY:
    r, data = smoke(NEW, SCEN, secs, tag='-' + re.sub(r'\W+', '_', A.label or 'c'))
    say(r.stdout.strip())
    bad = [d['scen'] for d in data if not d.get('clean')]
    n = len(SCEN.split(','))
    step('c start-up smoke test (%s; %d s idle, mouse over the window%s)' % (SCEN if A.scen else '%d scenarios' % n, secs, ', ' + sys.platform if not XV else ''), len(data) == n and not bad,
         'every scenario clean' if not bad and data else 'not clean: ' + ', '.join(bad or ['harness failed: ' + r.stderr[-300:]]))
if 'cf' in ONLY:
    def frames(tree):   # the idle app, twice each (the noise of a shared machine)
        out = []
        for i in range(2):
            _, d = smoke(tree, 'none', 20, ['--wander', '0'], '-ft%d' % i)
            if d and d[0].get('frames') and d[0]['frames'].get('n'): out.append(d[0]['frames'])
        return out
    fn, fr = frames(NEW), frames(REF)
    if fn and fr:
        p50n, p50r = min(f['p50'] for f in fn), min(f['p50'] for f in fr); p95n, p95r = min(f['p95'] for f in fn), min(f['p95'] for f in fr)
        ok = p50n <= p50r * 1.25 + 2 and p95n <= p95r * 1.5 + 10
        step('c frame times (idle, Fractals open)', ok, 'p50 %.1f ms (reference %.1f), p95 %.1f ms (reference %.1f)' % (p50n, p50r, p95n, p95r))
    else: step('c frame times (idle, Fractals open)', False, 'no frame times measured')
if 'd' in ONLY:
    r, data = smoke(NEW, 'none', 10, ['--wander', '0', '--windows', '1'], '-win')
    w = data[0].get('wins') if data else None
    step('d windows open and close, the update window with long notes', bool(w) and not w['fail'] and data[0].get('clean'),
         (('%d checks ok' % len(w['ok'])) + ('; ' + ' | '.join(w['fail'])[:600] if w['fail'] else '')) if w else 'harness failed: ' + (data[0].get('crash', '') if data else r.stderr[-300:]))

# ---------- e) the Fractals levels and the exports ----------
if 'e' in ONLY:
    def export(tree):
        r = sh(['python3', os.path.join(tree, 'tools', 'engine-tests', 'export_same.py'), os.path.join(tree, 'index.html')], cwd=tree, timeout=1800)
        return [l for l in r.stdout.splitlines() if re.match(r'^(Fractals|\S.{0,14}\s+-?[\d.]+ dB)', l)], r
    # every build renders twice: a line that differs between two renders of the same build is not repeatable, so it cannot be compared;
    # it is listed, not judged. Every repeatable line must be bit-identical to the reference (R4).
    en, en2, rn, rn2 = export(NEW), export(NEW), export(REF), export(REF)
    allow = {}
    try: allow = json.load(open(os.path.join(NEW, 'tools', 'release-gate', 'audio-changes.json')))
    except Exception: pass
    key = lambda l: re.sub(r'\s+-?[\d.]+ dB.*$', '', l).strip() + ('' if 'master' not in l else ' ' + re.sub(r'^.*\((.*)\)\s*$', r'\1', l))
    km = lambda L: {key(l): l for l in L}
    n1, n2, r1, r2 = km(en[0]), km(en2[0]), km(rn[0]), km(rn2[0])
    unstable = sorted(k for k in set(n1) | set(r1) if n1.get(k) != n2.get(k) or r1.get(k) != r2.get(k))
    diff = ['%s: %s -> %s' % (k, r1[k].split(None, 1)[-1].strip(), l.split(None, 1)[-1].strip()) for k, l in n1.items() if k in r1 and r1[k] != l and k not in allow and k not in unstable]
    same = [k for k in n1 if k in r1 and k not in unstable]
    fx = [l for l in en[0] if l.startswith('Fractals') and 'master put back' not in l]
    # the pinned numbers were measured on the 2-core cloud machine; another CPU (a GitHub runner) may round one sample differently.
    # There the Fractals lines must equal the reference build's on the same machine and stay within 0.001 dB of the pinned levels.
    # 13 Dec (task RG): new pins since v0.996 (task TGV, group volume is relative): the Fractals "Kick & Bass" group's 0.8 (-1.94 dB) moved into
    # its tracks, and this check renders a track alone (without its group), so both lines are 1.938 dB lower; the builds since are identical.
    pinned = any('-20.40067 dB  81120f31e32c' in l for l in fx) and any('-38.67261 dB  0ee153a55ec1' in l for l in fx)
    lvl = lambda l: float(re.search(r'(-?[\d.]+) dB', l).group(1))
    rfx = {key(l): l for l in rn[0] if l.startswith('Fractals') and 'master put back' not in l}
    near = len(fx) == 2 and all((rfx.get(key(l)) == l or key(l) in allow) for l in fx) and all(abs(lvl(l) - (-20.40067 if 'Kick' in l else -38.67261)) < 0.001 for l in fx)
    fixed = (pinned or near) and not any(k.startswith('Fractals') for k in unstable)
    RES['exportUnstable'] = unstable
    step('e Fractals levels and exports', bool(en[0]) and fixed and not diff,
         (('Kick -20.40067 dB, Bass -38.67261 dB, same checksums' if pinned else 'Fractals Kick and Bass equal to v%s on this machine (%s)' % (REFV, ' | '.join(fx))) + '; %d repeatable export lines bit-identical to v%s%s' % (len(same), REFV, '; not repeatable from run to run on either build, so not compared: ' + ', '.join(unstable) if unstable else '')) if bool(en[0]) and fixed and not diff
         else 'changed: ' + ('; '.join(diff) if diff else ' | '.join(fx) + ' (reference: ' + ' | '.join(rfx.values()) + ')' or en[1].stderr[-300:]))

# ---------- g) task GT1, the light gate: save and reopen, export without silence with byte-identical repeats ----------
if 'g' in ONLY:
    r = sh(['python3', os.path.join(HERE, 'light_checks.py'), os.path.join(NEW, 'index.html')], timeout=1500); say(r.stdout.strip())
    for l in r.stdout.splitlines():
        m = re.match(r'^(PASS|FAIL) (.*?): (.*)$', l)
        if m: step(m.group(2), m.group(1) == 'PASS', m.group(3))
    if not any(l[:4] in ('PASS', 'FAIL') for l in r.stdout.splitlines()): step('g light checks', False, 'harness failed: ' + r.stderr[-300:])

# ---------- f) task MG1: a native block that goes along with this promotion ----------
if A.native and 'e' in ONLY:
    r = sh(['python3', os.path.join(HERE, 'native_block.py'), 'check', os.path.abspath(A.native), '--download'], timeout=3600); say(r.stdout.strip())
    step('f native build', r.returncode == 0, (r.stdout.strip().splitlines() or [r.stderr[-300:]])[-1])

# ---------- b) every UI test (or one shard of them) ----------
HELPERS = {'taskAH_fake.js', 'aivoice_server.js', 'taskAL_synth.js', 'taskD3_census.js', 'taskD3_probe.js'}
try: SKIP = json.load(open(os.path.join(HERE, 'ui-skip.json')))
except Exception: SKIP = {}
def run_test(tree, name, out):
    f = os.path.join(tree, 'tools', 'ui-tests', name); os.makedirs(out, exist_ok=True)
    head = open(f, encoding='utf-8', errors='replace').read(3000)
    first = tree if re.search(r'\[repo dir\]|repo dir', head) else os.path.join(tree, 'index.html')
    if name.endswith('.js'): cmd = XV + ['node', f, os.path.join(tree, 'desktop')]
    else: cmd = ['python3', f, first, out]
    t0 = time.time()
    try: r = sh(cmd, cwd=out, timeout=900, env=ENV); rc, txt = r.returncode, (r.stdout + r.stderr)
    except subprocess.TimeoutExpired: rc, txt = 124, 'timed out after 900 s'
    fl = [l for l in txt.splitlines() if re.search(r'\bFAIL', l)]
    return rc, round(time.time() - t0), fl[:5], txt[-1500:]
# Which release a test is for (task RG2). A test that names its task ('# for: task XT-DL4', or '// for:' in .js, in its first 60 lines;
# or 'for: v0.320') runs only when the snapshot has that release: a commit that changed index.html and names the task in its subject
# (or VERSION >= the one named). A test without that line, added after the reference build, is taken to be for the task in its file
# name (taskXT_DL4.py -> XT-DL4). Older tests without a task always run.
REL_SUBJ = sh(['git', 'log', '--format=%s', 'HEAD', '--', 'index.html'], cwd=NEW).stdout if 'b' in ONLY else ''
vt = lambda v: tuple(int(x) for x in v.split('.'))
def released(code):
    m = re.match(r'^v?(\d+\.\d+)$', code)
    if m: return vt(VER) >= vt(m.group(1))
    return re.search(r'(?<![\w-])' + re.escape(code) + r'(?!\w)', REL_SUBJ, re.I) is not None
def for_of(tree, name, ref_time):
    head = open(os.path.join(tree, 'tools', 'ui-tests', name), encoding='utf-8', errors='replace').read().splitlines()[:60]
    for l in head:
        m = re.match(r'^\s*(?:#|//|/\*|\*)\s*for:\s*(?:task\s+)?([\w.-]+)', l)
        if m: return m.group(1).rstrip('.-'), 'its for: line'
    stem = re.sub(r'(_electron)?\.(py|js)$', '', name)
    m = re.match(r'^task([A-Z][A-Za-z0-9]*)(?:_([A-Za-z0-9]+))?', stem)
    if m and added(name) > ref_time: return m.group(1) + ('-' + m.group(2) if m.group(2) else ''), 'its file name'
    return None, None
def added(n): return int((sh(['git', 'log', '--diff-filter=A', '--format=%ct', '--', 'tools/ui-tests/' + n], cwd=NEW).stdout.split() or ['0'])[-1])
if 'b' in ONLY:
    k, nsh = (int(x) for x in A.shard.split('/'))
    tests = sorted(n for n in os.listdir(os.path.join(NEW, 'tools', 'ui-tests')) if (n.endswith('.py') or n.endswith('_electron.js')) and n not in HELPERS)
    mine = [n for i, n in enumerate(tests) if i % nsh == k - 1]
    res, regress, old, flaky = {}, [], [], []
    built = int(sh(['git', 'log', '-1', '--format=%ct', '--', 'index.html'], cwd=NEW).stdout.strip() or 0)
    ref_time = int(sh(['git', 'log', '-1', '--format=%ct', refc]).stdout.strip() or 0)
    for n in mine:
        if n in SKIP: res[n] = {'skip': SKIP[n]}; say('     skip %s: %s' % (n, SKIP[n])); continue
        code, why = for_of(NEW, n, ref_time)
        if code and not released(code): res[n] = {'skip': 'for %s (from %s), not released in this snapshot' % (code, why)}; say('     skip %s: %s' % (n, res[n]['skip'])); continue
        if not code and built and added(n) > built: res[n] = {'skip': 'added after this build'}; say('     skip %s: added after this build (for a later release)' % n); continue
        rc, secs_, fl, tail = run_test(NEW, n, os.path.join(OUT, 'ui', n))
        res[n] = {'rc': rc, 's': secs_, 'fail': fl}
        if rc == 0 and not fl: say('     ok   %s (%d s)' % (n, secs_)); continue
        if os.path.exists(os.path.join(REF, 'tools', 'ui-tests', n)):
            rc2, s2, fl2, _ = run_test(REF, n, os.path.join(OUT, 'ui-ref', n)); res[n]['ref'] = {'rc': rc2, 'fail': fl2}
            if rc2 != 0 or fl2: old.append(n); say('     old  %s: fails on v%s too (%s)' % (n, REFV, (fl or [tail.strip().splitlines()[-1] if tail.strip() else 'exit %d' % rc])[0][:160])); continue
        rc3, s3, fl3, _ = run_test(NEW, n, os.path.join(OUT, 'ui-again', n))   # passes on the reference: once more on the new build
        if rc3 == 0 and not fl3: flaky.append(n); res[n]['again'] = 'passed'; say('     flaky %s: failed once, passed again (%s)' % (n, ' | '.join(fl)[:160])); continue
        regress.append(n); res[n]['tail'] = tail; say('     FAIL %s (exit %d): %s' % (n, rc, ' | '.join(fl)[:400] or tail[-400:]))
    RES['ui'] = res
    step('b UI tests%s (%d run, %d skipped)' % (' %s' % A.shard if nsh > 1 else '', len([x for x in res.values() if 'rc' in x]), len([x for x in res.values() if 'skip' in x])), not regress,
         ('no regression' + ('; %d also fail on v%s: %s' % (len(old), REFV, ', '.join(old)) if old else '') + ('; failed once and passed when run again: ' + ', '.join(flaky) if flaky else '')) if not regress else 'regressions: ' + ', '.join(regress))

# ---------- the result of this part ----------
RES['passed'] = not RES['fail']; RES['warnings'] = RES.get('warn', []); RES['finished'] = time.strftime('%Y-%m-%d %H:%M:%S')
RES['full'] = ONLY >= {'a', 'b', 'c', 'cf', 'd', 'e'} and False and not A.quick and not A.skip_ui and not A.scen and not A.here
json.dump(RES, open(os.path.join(OUT, 'result.json'), 'w'), indent=1)
say('')
say(('PART PASSED' if RES['passed'] else 'PART FAILED: ' + ', '.join(RES['fail'])) + ' [%s, v%s]' % (RES['label'], VER))
if RES['full'] and A.promote:
    r = subprocess.run(['python3', os.path.join(HERE, 'promote.py'), '--results', OUT] + (['--push'] if A.push else []) + (['--native', os.path.abspath(A.native)] if A.native else []), cwd=REPO)
    sys.exit(r.returncode)
sys.exit(0 if RES['passed'] else 1)
