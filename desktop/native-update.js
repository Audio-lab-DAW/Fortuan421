// AudioLab Pro Native Test: the full updater's feed (task NB, H25 step 1, 1 Dec 2026; the user's yes 12:39 Brussels).
// "Check for updates" in the Native Test app swapped only the page (index.html); the native engine and the shell stayed as installed.
// This module finds the newest Native Test build and says, in plain words, what kind of update is on offer:
//   FULL UPDATE: a new native engine and/or app shell (with its page) -> the app reinstalls itself and restarts (step 3 installs it);
//   PAGE UPDATE: only the page changes (the shell's existing updater, main.js updDo, does that);
//   nothing new.
// The feed: every native pre-release 'native-app-<run>' carries the asset native-test-manifest.json (tools/native-lab/native_manifest.js,
// .github/workflows/native-app.yml); the branch 'native-feed' holds the newest one as native-test.json (the raw fallback). A release
// whose manifest is missing or incomplete reads "still being published", never an error. Every request has a 15 s time limit.
// Only Native Test builds are offered (kind 'native-test'), never the Developer Release's installer. Node built-ins and fetch only.
// Tests: AL_UPDATE_BASE=http://127.0.0.1:<port>/ serves releases.json, <tag>/native-test-manifest.json and native-feed/native-test.json.
'use strict';

/* task RN (5 Dec 2026): the repository is being renamed to Audio-lab-DAW/Fortuan421 by the user. The updater reads the new name first
   and falls back to the old ones (GitHub redirects old names, but a missing new name answers 404 until the rename is done). */
const REPOS = ['Audio-lab-DAW/Fortuan421', 'Audio-lab-DAW/Audio-Lab-Pro-Alpha', 'Audio-lab-DAW/audio-lab-beta'];
const REPO = REPOS[0];
const apiOf = (r) => 'https://api.github.com/repos/' + r + '/releases?per_page=30';
const rawOf = (r) => 'https://raw.githubusercontent.com/' + r + '/native-feed/' + FEED.raw;
const API = apiOf(REPO);
// the first of the names that answers (a 404 or an error tries the next); returns the text or null; throws the last error
async function getAny(urls, ms, json) {
  let err = null;
  for (const u of urls) { try { const t = await get(u, ms, json); if (t != null) return t; } catch (e) { err = e; if (e && e.timeout) break; } }
  if (err) throw err;
  return null;
}
const MANIFEST = 'native-test-manifest.json';
/* task RN (5 Dec 2026): the app "Fortuan 4:2:1 Alpha" has its own feed: the asset 'fortuan-manifest.json' (kind 'fortuan-alpha') on the same
   'native-app-<run>' releases and 'fortuan.json' on the native-feed branch. Native Test apps installed before task RN read only the old names,
   which new builds no longer publish, so they are offered no more full updates (their page says "Fortuan 4:2:1 Alpha replaces this app"). */
const FEEDS = { old: { manifest: MANIFEST, kind: 'native-test', raw: 'native-test.json' }, rn: { manifest: 'fortuan-manifest.json', kind: 'fortuan-alpha', raw: 'fortuan.json' } };
let FEED = FEEDS.old;
const useFeed = (rn) => { FEED = rn ? FEEDS.rn : FEEDS.old; return FEED; };
const LIMIT_MS = 15000;
const HEX64 = /^[0-9a-f]{64}$/;

const cmpV = (a, b) => { const x = String(a || '').split('.').map((n) => parseInt(n, 10) || 0), y = String(b || '').split('.').map((n) => parseInt(n, 10) || 0); for (let i = 0; i < Math.max(x.length, y.length, 3); i++) { const d = (x[i] || 0) - (y[i] || 0); if (d) return d > 0 ? 1 : -1; } return 0; };
const base = () => process.env.AL_UPDATE_BASE || '';
/* task NB N3 W7 (4 Dec): the Windows Native Test app updates from the same feed. The manifest's field 'win' ({ platform, file, size,
   sha256, url }: the Setup.exe of the same build, added by the publish job) is the only part a Windows app reads; the Mac app ignores it.
   A release whose Windows job failed (no 'win', no Setup.exe) is skipped on Windows and the newest one that has it is offered.
   A full update on Windows downloads the installer, checks its size and sha256, and after the user's click and the app's quit runs it
   silently (per user, no admin prompt), then the installer starts the new app. No 'Go back' on Windows (the installer replaces the app
   in place). Tests: AL_NU_PLATFORM=win32. */
const isWin = () => (process.env.AL_NU_PLATFORM || process.platform) === 'win32';
/* task PCV (13 Dec 2026, Ilja tests on a 2017 Intel MacBook Pro): an Intel Mac app reads only the manifest's 'macx64' field (the x64 zip
   of the same build, added by the publish job), exactly like Windows reads 'win'; it is never offered the Apple Silicon zip.
   Tests: AL_NU_PLATFORM=darwin AL_NU_ARCH=x64. */
const isMacX64 = () => !isWin() && (process.env.AL_NU_PLATFORM || process.platform) === 'darwin' && (process.env.AL_NU_ARCH || process.arch) === 'x64';
const altKey = () => (isWin() ? 'win' : isMacX64() ? 'macx64' : '');
function forPlat(m) {
  const k = altKey();
  if (!k || !m || typeof m !== 'object') return m;
  const w = m[k];
  if (!w || typeof w !== 'object') return null;
  return Object.assign({}, m, { platform: String(w.platform || (k === 'win' ? 'win32-x64' : 'darwin-x64')), file: w.file, size: w.size, sha256: w.sha256, url: w.url });
}
const hasWinSetup = (rel) => (rel.assets || []).some((x) => x && /Setup.*\.exe$/i.test(x.name || ''));

async function get(url, ms, json) {
  const ac = new AbortController(); let tm = null;
  const limit = new Promise((_, rej) => { tm = setTimeout(() => { try { ac.abort(); } catch (e) { /* ignore */ } rej(Object.assign(new Error('no answer in time'), { timeout: true })); }, ms || LIMIT_MS); });
  try {
    const r = await Promise.race([limit, fetch(url, { headers: json ? { Accept: 'application/vnd.github+json' } : {}, cache: 'no-store', signal: ac.signal })]);
    if (r.status === 404) return null;
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const t = await Promise.race([limit, r.text()]);
    return t;
  } finally { clearTimeout(tm); }
}

// a manifest the app can act on, or why not ('publishing')
function valid(m) {
  if (!m || typeof m !== 'object' || m.kind !== FEED.kind) return false;
  if (!m.complete || !m.version || !m.engineVersion || !(+m.protocol > 0) || !m.shell || !m.url || !(+m.size > 0)) return false;
  if (!HEX64.test(String(m.sha256 || '').toLowerCase())) return false;
  try { const u = new URL(m.url); if (u.protocol !== 'https:' && !(base() && /^(127\.0\.0\.1|localhost)$/.test(u.hostname))) return false; } catch (e) { return false; }
  return true;
}
function clean(m, tag) {
  return { version: String(m.version), page: String(m.page || m.version), engine: String(m.engine || 'alengine ' + m.engineVersion), engineVersion: String(m.engineVersion),
    protocol: +m.protocol, shell: String(m.shell), tag: String(m.tag || tag || ''), build: +m.build || 0, file: String(m.file || ''), size: +m.size,
    sha256: String(m.sha256).toLowerCase(), url: String(m.url), notes: String(m.notes || '').slice(0, 400), released: String(m.released || '') };
}

// The newest Native Test build: { status: 'ok', build } | { status: 'publishing', tag } | { status: 'error', reason }
async function feed() {
  const B = base();
  let list = null, err = null;
  try { const t = B ? await get(B + 'releases.json', LIMIT_MS, true) : await getAny(REPOS.map(apiOf), LIMIT_MS, true); list = t ? JSON.parse(t) : null; } catch (e) { err = e; }
  if (Array.isArray(list)) {
    const rels = list.filter((r) => r && !r.draft && /^native-app-\d+$/.test(r.tag_name || ''))
      .sort((a, b) => (+b.tag_name.slice(11)) - (+a.tag_name.slice(11)));
    if (!rels.length) return { status: 'none' };
    // the Mac looks only at the newest release (as always); Windows skips up to four finished releases that have no Windows build
    for (let i = 0; i < (altKey() ? Math.min(5, rels.length) : 1); i++) {
      const rel = rels[i], first = i === 0;
      const a = (rel.assets || []).find((x) => x && x.name === FEED.manifest);
      if (!a) { if (first) return { status: 'publishing', tag: rel.tag_name }; continue; }
      try {
        const t = await get(B ? B + rel.tag_name + '/' + FEED.manifest : a.browser_download_url, LIMIT_MS, false);
        const raw = t ? JSON.parse(t) : null, m = forPlat(raw);
        if (valid(m)) return { status: 'ok', build: clean(m, rel.tag_name), via: 'releases' };
        // Windows: a finished manifest without a Windows build (that run's windows job failed): look at the release before it
        if (isWin() && raw && raw.kind === FEED.kind && raw.complete && !raw.win && !hasWinSetup(rel)) continue;
        if (isMacX64() && raw && raw.kind === FEED.kind && raw.complete && !raw.macx64) continue;   // task PCV: no Intel build in that release
        if (first) return { status: 'publishing', tag: rel.tag_name };
      } catch (e) { if (e && e.timeout) return { status: 'error', reason: 'timeout' }; if (first) return { status: 'publishing', tag: rel.tag_name }; }
    }
    return altKey() ? { status: 'none' } : { status: 'publishing', tag: rels[0].tag_name };
  }
  // the raw fallback (the releases list could not be read: rate limit, a proxy, GitHub down)
  try {
    const t = B ? await get(B + 'native-feed/' + FEED.raw, LIMIT_MS, false) : await getAny(REPOS.map((r) => rawOf(r) + '?t=' + Date.now()), LIMIT_MS, false);
    const raw = t ? JSON.parse(t) : null, m = forPlat(raw);
    if (m && valid(m)) return { status: 'ok', build: clean(m), via: 'raw' };
    if (raw && isWin() && raw.kind === FEED.kind && raw.complete && !raw.win) return { status: 'none' };
    if (raw && isMacX64() && raw.kind === FEED.kind && raw.complete && !raw.macx64) return { status: 'none' };
    if (raw) return { status: 'publishing', tag: String(raw.tag || '') };
    return { status: 'error', reason: err && err.timeout ? 'timeout' : 'unreachable' };
  } catch (e) { return { status: 'error', reason: (e && e.timeout) || (err && err.timeout) ? 'timeout' : 'unreachable' }; }
}

// What kind of update is it? installed = { page, engineVersion, protocol, shell }; build = the feed's build; page = the newest page
// the page updater offers ({ version, needsProtocol }) or null. Returns { kind: 'full' | 'page' | 'none', full, pageOnly, label, sub }.
function decide(installed, build, page) {
  const I = installed || {};
  // a full build is worth installing only when it brings a newer engine or app shell (a newer page alone comes with the page updater)
  // task FUP (Ilja, 15 Dec 2026): every update is the whole app, so a build with a newer page also counts
  const fullAny = !!build && (cmpV(build.engineVersion, I.engineVersion) > 0 || cmpV(build.shell, I.shell) > 0 || cmpV(build.page, I.page) > 0);
  // a newer page that needs a newer engine protocol than the installed one is offered only as part of a full update
  const pageNeedsEngine = !!page && ((+page.needsProtocol || 0) > (+I.protocol || 0) || (!!page.minShell && cmpV(page.minShell, I.shell) > 0));
  const pageOnly = !!page && cmpV(page.version, I.page) > 0 && !pageNeedsEngine && !fullAny;
  const kind = fullAny ? 'full' : pageOnly ? 'page' : 'none';
  let label = '', sub = '';
  if (kind === 'full') {
    label = 'FULL UPDATE: new 421Thalamus engine ' + build.engineVersion + ' + new app + new page; the app restarts and reinstalls itself';
    if (pageOnly) sub = 'A page-only update (' + page.version + ') is also there: it is smaller but does not bring the new engine.';
    else if (pageNeedsEngine) sub = 'The newer page (' + page.version + ') needs a newer engine or app than this one, so it comes only with the full update.';
  } else if (kind === 'page') label = 'PAGE UPDATE: only the page changes; your engine and app stay as they are';
  else if (pageNeedsEngine && !build) sub = 'A newer page needs a newer engine; the full update for it is still being published.';
  return { kind, full: fullAny, pageOnly, pageNeedsEngine, label, sub };
}

// the three lines of the update window and About: [label, installed, offered]
function lines(installed, build, page) {
  const I = installed || {};
  return [
    ['Page (index.html)', I.page || '?', build ? build.page : page ? page.version : ''],
    ['Engine (421Thalamus)', (I.engineVersion ? I.engineVersion : '?') + (I.protocol ? ', protocol ' + I.protocol : ''), build ? build.engineVersion + ', protocol ' + build.protocol : ''],
    ['App shell', I.shell || '?', build ? build.shell : ''],
  ];
}

// the engine inside this app: Resources/bin/alengine-version.json, written when the app is packaged (make_native_test_pkg.js)
function engineInstalled() {
  const fs = require('fs'), path = require('path');
  for (const d of [process.env.AL_NU_SELF && path.join(process.env.AL_NU_SELF, 'Contents', 'Resources', 'bin'), process.resourcesPath && path.join(process.resourcesPath, 'bin'), path.join(__dirname, 'bin'), path.join(__dirname, '..', 'bin')]) {
    if (!d) continue;
    try { const j = JSON.parse(fs.readFileSync(path.join(d, 'alengine-version.json'), 'utf8')); if (j && j.engineVersion) return { engineVersion: String(j.engineVersion), protocol: +j.protocol || 0 }; } catch (e) { /* next */ }
  }
  return { engineVersion: '', protocol: 0 };
}

// ---------- H25 step 3 (1 Dec 2026): install a full update, keep the previous app, go back ----------
// The new build is downloaded into '<userData>/native-update', its size and sha256 checked against the manifest, unpacked (ditto on the
// Mac, unzip elsewhere) and checked again (an app named 'Native Test' that holds the engine the manifest names). Nothing is replaced while
// this app runs: a small script waits until this app has quit (the usual "save your changes?" question first), then renames this app to
// '<name> (previous).app', puts the new one in its place (or puts the old one back if that fails), removes the quarantine mark from the
// copy it wrote itself, and opens the new app. So the two never run at once. 'Go back' swaps the two the same way.
// Tests (Linux): AL_UPDATE_BASE, AL_NU_SELF (the 'own bundle' folder), AL_NU_DIR (work folder), AL_NU_FREE (free bytes), AL_NU_NOLAUNCH=1.
const fs = require('fs'), path = require('path'), crypto = require('crypto'), cp = require('child_process');
let job = null, H = null, lastInstall = null;
const env = (k) => process.env[k] || '';
function nuDir() { return env('AL_NU_DIR') || path.join(H.app.getPath('userData'), 'native-update'); }
function ownBundle() {
  if (env('AL_NU_SELF')) return env('AL_NU_SELF');
  if (isWin()) return H && H.app && H.app.isPackaged ? path.dirname(process.execPath) : '';   // task NB W7: the installed app's folder
  const m = /^(.*?\.app)(\/|$)/.exec(process.execPath); return m ? m[1] : ''; }
function prevOf(own) { return path.join(path.dirname(own), path.basename(own).replace(/\.app$/i, '') + ' (previous).app'); }
function freeBytes(dir) { if (env('AL_NU_FREE')) return +env('AL_NU_FREE'); try { const s = fs.statfsSync(dir); return s.bavail * s.bsize; } catch (e) { return Infinity; } }
const err = (why, msg) => Object.assign(new Error(msg), { why });
function run(cmd, args) { return new Promise((res, rej) => cp.execFile(cmd, args, { timeout: 300000, maxBuffer: 8 << 20 }, (e, so, se) => (e ? rej(Object.assign(e, { out: String(se || so || '') })) : res(String(so || ''))))); }
function findApp(dir, depth) {
  let L = []; try { L = fs.readdirSync(dir, { withFileTypes: true }); } catch (e) { return null; }
  const hit = L.find((d) => d.isDirectory() && /\.app$/i.test(d.name));
  if (hit) return path.join(dir, hit.name);
  if ((depth || 0) < 2) for (const d of L) if (d.isDirectory() && !d.name.startsWith('.') && d.name !== '__MACOSX') { const r = findApp(path.join(dir, d.name), (depth || 0) + 1); if (r) return r; }
  return null;
}
function bundleEngine(app) {
  for (const f of [['Contents', 'Resources', 'bin'], ['Contents', 'Resources', 'app', 'bin'], ['bin']]) {
    try { const j = JSON.parse(fs.readFileSync(path.join(app, ...f, 'alengine-version.json'), 'utf8')); if (j && j.engineVersion) return String(j.engineVersion); } catch (e) { /* next */ }
  }
  return '';
}
async function download(b, file, signal, prog) {
  const doFetch = (() => { try { const { net } = require('electron'); if (net && net.fetch && !env('AL_UPDATE_BASE')) return net.fetch.bind(net); } catch (e) { /* plain node (tests) */ } return fetch; })();
  if (fs.existsSync(file) && fs.statSync(file).size === b.size && (await shaFile(file)) === b.sha256) { prog({ stage: 'download', got: b.size, size: b.size }); return file; }
  const r = await doFetch(b.url, { cache: 'no-store', signal });
  if (!r.ok) throw err('http', 'the server answered HTTP ' + r.status);
  const h = crypto.createHash('sha256'), part = file + '.part', out = fs.createWriteStream(part);
  let got = 0, stall = null, t0 = 0; const reader = r.body.getReader();
  const kick = () => { clearTimeout(stall); stall = setTimeout(() => { try { reader.cancel(); } catch (e) { /* ignore */ } }, 60000); };
  try {
    kick();
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      kick(); got += value.length;
      if (got > b.size) throw err('size', 'the download is larger than the manifest says');
      h.update(value);
      if (!out.write(Buffer.from(value.buffer, value.byteOffset, value.byteLength))) await new Promise((res) => out.once('drain', res));
      if (Date.now() - t0 > 150) { t0 = Date.now(); prog({ stage: 'download', got, size: b.size }); }
    }
  } catch (e) { clearTimeout(stall); await new Promise((res) => out.end(res)); fs.rmSync(part, { force: true }); throw signal.aborted ? err('cancelled', 'cancelled') : e; }
  clearTimeout(stall); await new Promise((res) => out.end(res));
  if (signal.aborted) { fs.rmSync(part, { force: true }); throw err('cancelled', 'cancelled'); }
  prog({ stage: 'download', got, size: b.size });
  if (got !== b.size) { fs.rmSync(part, { force: true }); throw err('size', 'the download stopped at ' + got + ' of ' + b.size + ' bytes'); }
  const sha = h.digest('hex');
  if (sha !== b.sha256) { fs.rmSync(part, { force: true }); throw err('checksum', 'the checksum does not match (got ' + sha.slice(0, 12) + '…, the manifest says ' + b.sha256.slice(0, 12) + '…); nothing was installed'); }
  fs.renameSync(part, file);
  return file;
}
function shaFile(f) { return new Promise((res) => { const h = crypto.createHash('sha256'); fs.createReadStream(f).on('data', (d) => h.update(d)).on('end', () => res(h.digest('hex'))).on('error', () => res('')); }); }
async function unpack(file, work) {
  const to = path.join(work, 'unpacked'); fs.rmSync(to, { recursive: true, force: true }); fs.mkdirSync(to, { recursive: true });
  if (/\.dmg$/i.test(file)) {
    const mnt = path.join(work, 'mnt'); fs.mkdirSync(mnt, { recursive: true });
    await run('/usr/bin/hdiutil', ['attach', '-nobrowse', '-readonly', '-noautoopen', '-mountpoint', mnt, file]);
    try { const a = findApp(mnt); if (!a) return null; const d = path.join(to, path.basename(a)); await run('/usr/bin/ditto', [a, d]); return d; }
    finally { try { await run('/usr/bin/hdiutil', ['detach', mnt, '-force']); } catch (e) { /* ignore */ } }
  }
  if (process.platform === 'darwin') await run('/usr/bin/ditto', ['-x', '-k', file, to]); else await run('unzip', ['-q', '-o', file, '-d', to]);
  return findApp(to);
}
// the script that runs after this app has quit: swap 'own' and 'next' (next may be the previous app: Go back), keep the other as previous
function swapScript(own, next, keepAs, log) {
  const q = (s) => "'" + String(s).replace(/'/g, "'\\''") + "'";
  return ['#!/bin/sh', 'PID=' + process.pid, 'OWN=' + q(own), 'NEXT=' + q(next), 'KEEP=' + q(keepAs), 'LOG=' + q(log),
    'n=0; while kill -0 "$PID" 2>/dev/null; do sleep 0.3; n=$((n+1)); [ $n -gt 6000 ] && exit 1; done',   // waits until the app has quit (30 min at most)
    'sleep 0.5', 'TMP="$OWN.swap.$$"',
    // task UPD: only one swap at a time (a second Update click used to start a second script that undid the first); a lock left by a
    // script that died is taken over after 35 minutes; with nothing to put in place the app is not touched
    'LOCK="$(dirname "$LOG")/swap.lock"', 'if ! mkdir "$LOCK" 2>/dev/null; then if [ -n "$(find "$LOCK" -maxdepth 0 -mmin +35 2>/dev/null)" ]; then rm -rf "$LOCK"; mkdir "$LOCK" 2>/dev/null || exit 0; else exit 0; fi; fi',
    'trap \'rmdir "$LOCK" 2>/dev/null\' EXIT',
    // task UPV: a swap that fails opens this (unchanged) app again, so the user sees why instead of an app that just closed
    'fail() { echo "fail: $1" > "$LOG"; ' + (env('AL_NU_NOLAUNCH') ? '' : '[ -d "$OWN" ] && [ -x /usr/bin/open ] && /usr/bin/open -n "$OWN"; ') + 'exit 1; }',
    '[ -d "$NEXT" ] || fail "nothing to install"',
    'if [ "$NEXT" = "$KEEP" ]; then mv "$OWN" "$TMP" || fail "macOS did not let the app be moved (own busy)"; if mv "$KEEP" "$OWN"; then mv "$TMP" "$KEEP"; else mv "$TMP" "$OWN"; fail "put back"; fi',
    'else rm -rf "$KEEP"; mv "$OWN" "$KEEP" || fail "macOS did not let the app be moved (own busy)"; if mv "$NEXT" "$OWN"; then :; else mv "$KEEP" "$OWN"; fail "put back"; fi; fi',
    '[ -x /usr/bin/xattr ] && /usr/bin/xattr -dr com.apple.quarantine "$OWN" 2>/dev/null',
    'echo "ok" > "$LOG"',
    env('AL_NU_NOLAUNCH') ? 'exit 0' : '[ -x /usr/bin/open ] && /usr/bin/open -n "$OWN"', ''].join('\n');
}
// task NB W7: Windows: after this app has quit, run the checked installer silently (per user, no admin prompt); it starts the new app
function winScript(setup, log) {
  const q = (s) => "'" + String(s).replace(/'/g, "''") + "'";
  return ['$ErrorActionPreference = "Continue"', '$Setup = ' + q(setup), '$Log = ' + q(log), '$Lock = Join-Path (Split-Path $Log) "swap.lock"',
    // waits until the app has quit (30 min at most)
    'try { Wait-Process -Id ' + process.pid + ' -Timeout 1800 -ErrorAction Stop } catch { if (Get-Process -Id ' + process.pid + ' -ErrorAction SilentlyContinue) { exit 1 } }',
    'Start-Sleep -Milliseconds 800',
    // only one install at a time; a lock left by a script that died is taken over after 35 minutes
    'if ((Test-Path $Lock) -and ((Get-Item $Lock).LastWriteTime -lt (Get-Date).AddMinutes(-35))) { Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue }',
    'try { New-Item -ItemType Directory -Path $Lock -ErrorAction Stop | Out-Null } catch { exit 0 }',
    'try {',
    '  if (-not (Test-Path -LiteralPath $Setup)) { Set-Content -Path $Log -Value "fail: nothing to install" -Encoding ASCII; exit 1 }',
    '  $p = Start-Process -FilePath $Setup -ArgumentList @(' + (env('AL_NU_NOLAUNCH') ? '"/S", "--updated"' : '"/S", "--updated", "--force-run"') + ') -Wait -PassThru',
    '  if ($p.ExitCode -eq 0) { Set-Content -Path $Log -Value "ok" -Encoding ASCII } else { Set-Content -Path $Log -Value ("fail: the installer stopped with code " + $p.ExitCode) -Encoding ASCII' + (env('AL_NU_NOLAUNCH') ? '' : '; if (Test-Path -LiteralPath ' + q(process.execPath) + ') { Start-Process -FilePath ' + q(process.execPath) + ' }') + ' }',   // task UPV: reopen the unchanged app
    '} finally { Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue }', ''].join('\r\n');
}
function startSwap(own, next, keepAs, kind, b) {
  const dir = nuDir(), log = path.join(dir, 'swap.log'), win = isWin(), sh = path.join(dir, win ? 'swap.ps1' : 'swap.sh');
  fs.mkdirSync(dir, { recursive: true }); fs.rmSync(log, { force: true });
  fs.writeFileSync(sh, win ? winScript(next, log) : swapScript(own, next, keepAs, log), { mode: 0o755 });
  fs.writeFileSync(path.join(dir, 'state.json'), JSON.stringify({ kind, from: { shell: H.app.getVersion(), engine: engineInstalled().engineVersion }, to: b || null, own, at: Date.now(), pid: process.pid }));
  const p = win ? cp.spawn(env('AL_NU_PS') || 'powershell.exe', ['-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-WindowStyle', 'Hidden', '-File', sh], { detached: true, stdio: 'ignore', windowsHide: true })
    : cp.spawn('/bin/sh', [sh], { detached: true, stdio: 'ignore' }); p.unref();
  const r = { script: sh, log, done: false }; p.on('exit', () => { r.done = true; }); p.on('error', () => { r.done = true; });
  return r;
}
// Install the offered full build: { tag, sha256, busy } -> events 'al:nu-ev' { stage, got, size } and the answer
// { ok, stage: 'restart', target, previous } or { ok:false, why: busy|playing|none|space|http|size|checksum|bundle|engine|same|cancelled|install, error }
/* task UPD (the user, 4 Dec 02:43: "it says it's updated, but then it isn't"): install({ prepare: true }) downloads, checks and unpacks
   the new app next to this one and stops there ({ ok, stage: 'ready' }); restart() then puts it in place and quits at once, without a
   second save question (the page asked "Save and restart now?" first; before, the quit's own question sat hidden under the update
   window, so nothing happened, and a second click started a second swap). A prepared build is remembered (prepared.json beside it)
   and used again instead of a new download; the swap is started once per prepared build, however often Update is clicked. */
let prepared = null, swapped = null;
function swapOnce(own, next, keepAs, kind, to) { if (!swapped || swapped.next !== next || swapped.done) swapped = Object.assign(startSwap(own, next, keepAs, kind, to), { next }); return swapped; }
const prepFile = () => path.join(nuDir(), 'prepared.json');
function readPrepared(b) {
  try {
    const p = prepared || JSON.parse(fs.readFileSync(prepFile(), 'utf8'));
    if (!p || !b || p.tag !== b.tag || p.sha256 !== b.sha256 || p.own !== ownBundle() || !fs.existsSync(p.next)) return null;
    const eng = bundleEngine(p.next); if (eng && eng !== b.engineVersion) return null;
    prepared = p; return p;
  } catch (e) { return null; }
}
function restart(o) {
  if (job) return { ok: false, why: 'busy', error: 'an update is still being prepared' };
  if (o && o.busy) return { ok: false, why: 'playing', error: 'Stop playback, recording or the export first, then update.' };
  const b = last && last.offered, p = b ? readPrepared(b) : prepared;
  if (!p) return { ok: false, why: 'none', error: 'the new app is not downloaded yet; click Update again' };
  swapOnce(p.own, p.next, prevOf(p.own), 'full', p.to);
  const q = H.quitNow || H.quit;
  if (q) setTimeout(() => { try { q(); } catch (e) { /* ignore */ } }, env('AL_NU_QUIT_MS') ? +env('AL_NU_QUIT_MS') : 300);
  return { ok: true, stage: 'restart', target: p.own, previous: isWin() ? '' : prevOf(p.own), script: swapped.script };
}
async function install(o, send) {
  if (job) return { ok: false, why: 'busy', error: 'an update is already being prepared' };
  if (o && o.busy) return { ok: false, why: 'playing', error: 'Stop playback, recording or the export first, then update.' };
  const b = last && last.offered;
  if (!b || (o && o.sha256 && o.sha256 !== b.sha256) || (o && o.tag && o.tag !== b.tag)) return { ok: false, why: 'none', error: 'no full update is on offer now; check for updates again' };
  const own = ownBundle();
  if (!own) return { ok: false, why: 'same', error: 'this app is not an installed .app, so it cannot replace itself' };
  const ready = readPrepared(b);
  if (ready) {   // task UPD: downloaded and checked before: no second download, no second swap
    try { send({ type: 'progress', stage: 'download', got: b.size, size: b.size }); } catch (e) { /* window gone */ }
    if (o && o.prepare) return { ok: true, stage: 'ready', target: own, previous: prevOf(own), reused: true };
    return restartOld();
  }
  const ac = new AbortController(); job = { stage: 'download', abort: () => ac.abort() };
  const prog = (x) => { try { send(Object.assign({ type: 'progress' }, x)); } catch (e) { /* window gone */ } };
  const dir = nuDir(), work = path.join(dir, 'work');
  try {
    fs.mkdirSync(dir, { recursive: true });
    const need = b.size * 3 + 50e6, free = Math.min(freeBytes(dir), freeBytes(path.dirname(own)));
    if (free < need) throw err('space', 'not enough free disk space: the update needs about ' + Math.ceil(need / 1048576) + ' MB, ' + Math.floor(free / 1048576) + ' MB are free');
    const file = path.join(dir, (b.file || path.basename(new URL(b.url).pathname) || 'native-test.zip').replace(/[^\w.+-]/g, '_'));
    await download(b, file, ac.signal, prog);
    if (isWin()) {   // task NB W7: the checked installer itself is what gets run after the quit (nothing to unpack)
      if (!/(native.?test|fortuan).*setup.*\.exe$/i.test(path.basename(file))) throw err('bundle', 'the download is "' + path.basename(file) + '", not a Native Test installer; nothing was installed');
      prepared = { tag: b.tag, sha256: b.sha256, own, next: file, win: true, to: { version: b.version, engineVersion: b.engineVersion, shell: b.shell, tag: b.tag }, at: Date.now() };
      try { fs.writeFileSync(prepFile(), JSON.stringify(prepared)); } catch (e) { /* kept in memory */ }
      job = null;
      if (o && o.prepare) { prog({ stage: 'ready' }); return { ok: true, stage: 'ready', target: own, previous: '' }; }
      prog({ stage: 'restart' });
      return restartOld();
    }
    job.stage = 'unpack'; prog({ stage: 'unpack' });
    const app = await unpack(file, work);
    if (ac.signal.aborted) throw err('cancelled', 'cancelled');
    if (!app) throw err('bundle', 'no app inside the download');
    if (!/native test|fortuan/i.test(path.basename(app))) throw err('bundle', 'the download holds "' + path.basename(app) + '", not a Native Test app; nothing was installed');
    const eng = bundleEngine(app);
    if (eng && eng !== b.engineVersion) throw err('engine', 'the download holds engine ' + eng + ', the manifest says ' + b.engineVersion + '; nothing was installed');
    // next to this app (same disk, so the swap is a rename)
    const next = own + '.next'; fs.rmSync(next, { recursive: true, force: true });
    if (process.platform === 'darwin') await run('/usr/bin/ditto', [app, next]); else { try { fs.renameSync(app, next); } catch (x) { fs.cpSync(app, next, { recursive: true, verbatimSymlinks: true }); } }
    fs.rmSync(work, { recursive: true, force: true });
    prepared = { tag: b.tag, sha256: b.sha256, own, next, to: { version: b.version, engineVersion: b.engineVersion, shell: b.shell, tag: b.tag }, at: Date.now() };
    try { fs.writeFileSync(prepFile(), JSON.stringify(prepared)); } catch (e) { /* kept in memory */ }
    job = null;
    if (o && o.prepare) { prog({ stage: 'ready' }); return { ok: true, stage: 'ready', target: own, previous: prevOf(own) }; }
    prog({ stage: 'restart' });
    return restartOld();
  } catch (e) {
    job = null; try { fs.rmSync(work, { recursive: true, force: true }); } catch (x) { /* ignore */ }
    const r = { ok: false, why: e.why || (ac.signal.aborted ? 'cancelled' : 'install'), error: String(e.message || e) + (e.out ? ' (' + e.out.trim().slice(0, 200) + ')' : '') };
    prog({ stage: 'failed', why: r.why, error: r.error });
    return r;
  }
}
function restartOld() {
  const p = prepared; if (!p) return { ok: false, why: 'none', error: 'nothing prepared' };
  swapOnce(p.own, p.next, prevOf(p.own), 'full', p.to);
  if (H.quit) setTimeout(() => { try { H.quit(); } catch (e) { /* ignore */ } }, env('AL_NU_QUIT_MS') ? +env('AL_NU_QUIT_MS') : 600);
  return { ok: true, stage: 'restart', target: p.own, previous: isWin() ? '' : prevOf(p.own), script: swapped.script };
}
// Go back to the previous app (kept next to this one for one version)
function previous() { if (isWin()) return null; const own = ownBundle(); if (!own) return null; const p = prevOf(own); return fs.existsSync(p) ? { path: p, engine: bundleEngine(p) } : null; }
function rollback(o) {
  if (job) return { ok: false, why: 'busy' };
  if (o && o.busy) return { ok: false, why: 'playing', error: 'Stop playback, recording or the export first.' };
  const own = ownBundle(), p = previous();
  if (!own || !p) return { ok: false, why: 'none', error: 'no previous app is kept next to this one' };
  const sw = swapOnce(own, p.path, p.path, 'back', null), q = (o && o.asked && H.quitNow) || H.quit;   // task UPD: asked = the page asked "Save and restart now?" already
  if (q) setTimeout(() => { try { q(); } catch (e) { /* ignore */ } }, env('AL_NU_QUIT_MS') ? +env('AL_NU_QUIT_MS') : 600);
  return { ok: true, stage: 'restart', target: own, script: sw.script };
}
// after a restart: what the last swap did (shown once in the update window)
function readLast() {
  try { const dir = nuDir(), st = JSON.parse(fs.readFileSync(path.join(dir, 'state.json'), 'utf8')); let log = ''; try { log = fs.readFileSync(path.join(dir, 'swap.log'), 'utf8').trim(); } catch (e) { /* not run */ }
    let result = log || 'waiting';
    // task UPD: never "updated" unless the new app is the one running; a swap that never ran (this is a new start, no log) says so
    if (st.pid && st.pid !== process.pid) {
      if (!log) result = 'fail: the new app was not put in place';
      else if (log === 'ok' && st.kind === 'full' && st.to && st.to.shell && cmpV(H.app.getVersion(), st.to.shell) < 0) result = 'fail: the new app did not start (this is still ' + String(H.app.getVersion()).replace(/\.0$/, '') + ')';
      if (log === 'ok' && st.kind === 'full') { try { fs.rmSync(prepFile(), { force: true }); } catch (e) { /* ignore */ } prepared = null; }
    }
    lastInstall = { kind: st.kind, from: st.from, to: st.to, at: st.at, result }; } catch (e) { lastInstall = null; }
  return lastInstall;
}
// task FUP2 (15 Dec 2026): since 14 Dec the shown name is just 'Fortuan' (rn-rename.js NAME), so the name test must accept it too; without it every shell built after that took no full update at all (page updates only)
const isNewName = (name) => /^\s*Fortuan\s*$|Fortuan 4[-:]2[-:]1 Alpha/i.test(String(name || ''));
const isNativeTest = (name) => /Native Test/.test(String(name || '')) || isNewName(name);   // task RN: and the new app

// main.js: setup({ ipcMain, app, pageVersion: () => liveVer, name: () => relName() }). Only the Native Test app looks at the feed; the
// Developer Release answers { nativeTest: false } and keeps its own page and installer updates.
let last = null;
function setup(h) {
  H = h;
  try { useFeed(isNewName(h.name ? h.name() : '')); } catch (e) { /* the old feed */ }   // task RN
  /* task UPD2 b: the size of the installed app (the Updates window shows it quietly), walked once and kept */
  let appSz = 0, appSzJob = null;
  const walkSize = async (dir) => { let t = 0; for (const x of await fs.promises.readdir(dir, { withFileTypes: true })) { const p = path.join(dir, x.name); try { if (x.isDirectory()) t += await walkSize(p); else if (x.isFile()) t += (await fs.promises.stat(p)).size; } catch (er) { /* ignore */ } } return t; };
  const appBytes = async () => { if (appSz) return appSz; try { const own = ownBundle(); if (!own) return 0; appSzJob = appSzJob || walkSize(own).then((t) => { appSz = t; return t; }); return await Promise.race([appSzJob, new Promise((r) => setTimeout(() => r(0), 4000))]); } catch (er) { return 0; } };
  h.ipcMain.handle('al:nu-check', async (e, o) => {
    const eng = engineInstalled();
    const installed = { page: String((h.pageVersion && h.pageVersion()) || h.app.getVersion()).replace(/\.0$/, ''), engineVersion: (o && o.engineVersion) || eng.engineVersion,
      protocol: +((o && o.protocol) || eng.protocol) || 0, shell: h.app.getVersion() };
    if (!isNativeTest(h.name ? h.name() : '')) return { nativeTest: false, installed, lines: lines(installed, null, null) };
    if (o && o.cached && last && Date.now() - last.at < 60000) return last;
    const f = await feed();
    const page = o && o.page && o.page.version ? { version: String(o.page.version), needsProtocol: +o.page.needsProtocol || 0, minShell: String(o.page.minShell || '') } : null;
    const build = f.status === 'ok' ? f.build : null;
    const d = decide(installed, build, page);
    let prev = null, li = null; try { prev = previous(); li = readLast(); } catch (x) { /* ignore */ }
    last = { nativeTest: true, at: Date.now(), installed, feed: f, offered: build, decision: d, lines: lines(installed, build, page), canInstall: !!ownBundle(), previous: prev, lastInstall: li, appSize: await appBytes() };
    return last;
  });
  const ok = () => isNativeTest(h.name ? h.name() : '');
  h.ipcMain.handle('al:nu-install', (e, o) => (ok() ? install(o || {}, (x) => e.sender.send('al:nu-ev', x)) : { ok: false, why: 'none', error: 'only the Native Test app installs native builds' }));
  h.ipcMain.handle('al:nu-cancel', () => { if (job && job.stage === 'download') { job.abort(); return true; } return false; });
  h.ipcMain.handle('al:nu-rollback', (e, o) => (ok() ? rollback(o || {}) : { ok: false, why: 'none' }));
  h.ipcMain.handle('al:nu-restart', (e, o) => (ok() ? restart(o || {}) : { ok: false, why: 'none', error: 'only the Native Test app installs native builds' }));   // task UPD
}

module.exports = { FEEDS, useFeed, REPOS, apiOf, rawOf, getAny, feed, decide, lines, valid, cmpV, engineInstalled, setup, MANIFEST, LIMIT_MS, _t: { install, restart, rollback, previous, readLast, swapScript, winScript, prevOf, setLast: (x) => { last = x; }, setH: (x) => { H = x; }, reset: () => { prepared = null; swapped = null; job = null; } } };
