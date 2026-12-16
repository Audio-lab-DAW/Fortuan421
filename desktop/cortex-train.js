// Fortuan: the Cortex Train helper (task CX-L3, docs/cortex-plan.md section 3). Kept in its own file so main.js needs one line.
// - Downloads `cortex-train` on first use: one zip per platform from the release 'cortex-train' (built by
//   .github/workflows/cortex-train.yml, the lab's PyTorch fine-tune frozen with PyInstaller, base models inside), checks its
//   SHA-256, unpacks it to userData/cortex-train/<tag>.
// - Starts one training job at a time as a child process at low priority; streams its JSON lines to the page
//   ('al:crx-train-progress'); pause / resume / stop go to its stdin. The page sends pause when the song plays (Ilja's rule:
//   sound never stutters; nothing trains while playing) and resume when it stops.
// - Jobs write to userData/cortex-train/jobs/<id>/ (snapshot.cortex for "listen now", model.cortex, model.perf.cortex).
'use strict';
const path = require('path');
const fs = require('fs');
const os = require('os');
const crypto = require('crypto');
const cp = require('child_process');

const TAG = 'cortex-train';
const PREFIX = 'cortex-train-';   // unpacked folders: cortex-train-<asset id>
const MINE_RE = /^mine-[a-z0-9-]{1,40}$/;   // task CX-U3: ids of models trained here ("Mine" in the model menus)
let ROOT = '';                                 // userData/cortex-train (set by setup)
const asset = () => 'cortex-train-' + (process.platform === 'darwin' ? 'mac' : process.platform === 'win32' ? 'win' : 'linux') + '-' + process.arch + '.zip';

function setup({ ipcMain, app }) {
  const root = () => path.join(app.getPath('userData'), 'cortex-train');
  ROOT = root();
  const jobsDir = () => path.join(root(), 'jobs');
  const current = () => { try { return JSON.parse(fs.readFileSync(path.join(root(), 'current.json'), 'utf8')); } catch (e) { return null; } };
  const exeOf = (c) => c && path.join(root(), c.tag, 'cortex-train', process.platform === 'win32' ? 'cortex-train.exe' : 'cortex-train');
  const have = () => { const c = current(); try { return !!(c && fs.statSync(exeOf(c)).isFile()); } catch (e) { return false; } };

  /* ---- find and download the newest helper ---- */
  async function latest() {
    // one fixed release 'cortex-train' whose assets each CI build replaces (the app updater only reads native-app-<run> tags)
    let NU; try { NU = require('./native-update'); } catch (e) { NU = require('./app/native-update.js'); }
    const t = await NU.getAny(NU.REPOS.map((r) => 'https://api.github.com/repos/' + r + '/releases/tags/' + TAG), 15000, true);
    const r = JSON.parse(t || '{}');
    const z = (r.assets || []).find((a) => a.name === asset()); const s = (r.assets || []).find((a) => a.name === asset() + '.sha256');
    return z && s ? { tag: PREFIX + String(z.id), zip: z.browser_download_url, size: z.size, sha: s.browser_download_url } : null;
  }
  let dl = null;
  function download(sender) {
    if (dl) return dl;
    dl = (async () => {
      const { net } = require('electron');
      const rel = await latest();
      if (!rel) throw new Error('no Train helper is published for this computer yet');
      const c = current(); if (c && c.tag === rel.tag && have()) return { ok: true, tag: rel.tag };
      fs.mkdirSync(root(), { recursive: true });
      const want = (await (await net.fetch(rel.sha)).text()).trim().split(/\s+/)[0].toLowerCase();
      const zp = path.join(root(), rel.tag + '.zip'), tmp = zp + '.part', h = crypto.createHash('sha256'), out = fs.createWriteStream(tmp);
      const ac = new AbortController(); let stall = setTimeout(() => ac.abort(), 60000);
      try {
        const res = await net.fetch(rel.zip, { signal: ac.signal });
        if (!res.ok) throw new Error('the server answered ' + res.status);
        const rd = res.body.getReader(); let got = 0, last = 0;
        for (;;) {
          const { value, done } = await rd.read(); if (done) break;
          clearTimeout(stall); stall = setTimeout(() => ac.abort(), 60000);
          const b = Buffer.from(value); h.update(b); got += b.length;
          if (!out.write(b)) await new Promise((r) => out.once('drain', r));
          const now = Date.now(); if (now - last > 150) { last = now; try { sender.send('al:crx-train-progress', { t: 'download', got, total: rel.size }); } catch (e) { /* window gone */ } }
        }
        await new Promise((r, j) => out.end((e) => (e ? j(e) : r()))); clearTimeout(stall);
      } catch (e) { clearTimeout(stall); try { out.destroy(); fs.rmSync(tmp, { force: true }); } catch (x) { /* ignore */ } throw new Error(ac.signal.aborted ? 'the download stalled (no data for a minute)' : (e.message || String(e))); }
      if (h.digest('hex') !== want) { fs.rmSync(tmp, { force: true }); throw new Error('the Train helper did not match its checksum, so it was not used'); }
      fs.renameSync(tmp, zp);
      const dir = path.join(root(), rel.tag); fs.rmSync(dir, { recursive: true, force: true }); fs.mkdirSync(dir, { recursive: true });
      await unzip(zp, dir); fs.rmSync(zp, { force: true });
      if (process.platform !== 'win32') { try { fs.chmodSync(exeOf({ tag: rel.tag }), 0o755); } catch (e) { /* ignore */ } }
      fs.writeFileSync(path.join(root(), 'current.json'), JSON.stringify({ tag: rel.tag, at: Date.now() }));
      for (const n of fs.readdirSync(root())) { if (n.startsWith(PREFIX) && n !== rel.tag) fs.rmSync(path.join(root(), n), { recursive: true, force: true }); }
      try { sender.send('al:crx-train-progress', { t: 'download', got: rel.size, total: rel.size, done: true }); } catch (e) { /* ignore */ }
      return { ok: true, tag: rel.tag };
    })().finally(() => { dl = null; });
    return dl;
  }
  function unzip(zp, dir) {
    return new Promise((res, rej) => {
      const p = process.platform === 'win32'
        ? cp.spawn('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command', 'Expand-Archive -LiteralPath $args[0] -DestinationPath $args[1] -Force', zp, dir], { windowsHide: true })
        : process.platform === 'darwin' ? cp.spawn('/usr/bin/ditto', ['-x', '-k', zp, dir]) : cp.spawn('unzip', ['-q', zp, '-d', dir]);
      p.on('error', rej); p.on('exit', (c) => (c === 0 ? res() : rej(new Error('could not unpack the Train helper (' + c + ')'))));
    });
  }

  /* ---- one job at a time ---- */
  let job = null;
  function start(sender, m) {
    if (job) throw new Error('a training job is already running');
    const c = current(); if (!have()) throw new Error('the Train helper is not downloaded yet');
    const id = 'j' + Date.now().toString(36);
    const out = path.join(jobsDir(), id); fs.mkdirSync(out, { recursive: true });
    const inputs = (m.files || []).map(String).filter((f) => /\.wav$/i.test(f) && fs.existsSync(f));
    if (!inputs.length) throw new Error('choose at least one .wav recording');
    const base = path.join(root(), c.tag, 'cortex-train', 'models');
    const args = ['--base', path.join(base, 'base.cortex'), '--perf', path.join(base, 'base.perf.cortex'), '--input', ...inputs, '--out', out,
      '--name', String(m.name || 'My model').slice(0, 60), '--minutes', String(Math.max(1, Math.min(120, +m.minutes || 10))),
      '--size', ['full', 'light'].includes(m.size) ? m.size : 'auto', '--like', String(m.like || 'talk').replace(/\W/g, '')];
    const p = cp.spawn(exeOf(c), args, { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });
    try { os.setPriority(p.pid, os.constants.priority.PRIORITY_BELOW_NORMAL); } catch (e) { /* the helper lowers itself too */ }
    job = { id, p, out, last: null };
    let buf = '';
    const send = (d) => { job && (job.last = d); try { sender.send('al:crx-train-progress', Object.assign({ job: id }, d)); } catch (e) { /* window gone */ } };
    p.stdout.on('data', (b) => { buf += b.toString('utf8'); let i; while ((i = buf.indexOf('\n')) >= 0) { const l = buf.slice(0, i); buf = buf.slice(i + 1); try { send(JSON.parse(l)); } catch (e) { /* not a message */ } } });
    let err = ''; p.stderr.on('data', (b) => { err = (err + b.toString('utf8')).slice(-2000); });
    p.on('exit', (code) => { if (code && code !== 0) send({ t: 'error', msg: 'the Train helper stopped (' + code + ')', tail: err.slice(-400) }); send({ t: 'exit', code }); job = null; });
    p.on('error', (e) => { send({ t: 'error', msg: e.message }); job = null; });
    return { id, out };
  }
  const cmd = (c) => { if (job) { try { job.p.stdin.write(c + '\n'); } catch (e) { /* ignore */ } } return !!job; };

  const H = (ch, fn) => { try { ipcMain.removeHandler(ch); } catch (e) { /* ignore */ } ipcMain.handle(ch, fn); };
  H('al:crx-train-status', () => ({ ok: true, v: 1, have: have(), tag: (current() || {}).tag || '', downloading: !!dl, running: job ? { id: job.id, last: job.last } : null, platform: process.platform, arch: process.arch, asset: asset() }));
  H('al:crx-train-download', (e) => download(e.sender).then((r) => r, (x) => ({ ok: false, err: x.message })));
  H('al:crx-train-start', (e, m) => { try { return Object.assign({ ok: true }, start(e.sender, m || {})); } catch (x) { return { ok: false, err: x.message }; } });
  H('al:crx-train-pause', () => cmd('pause'));
  H('al:crx-train-resume', () => cmd('resume'));
  H('al:crx-train-stop', () => cmd('stop'));
  H('al:crx-train-read', (e, id, which) => {    // the page loads a finished or snapshot model: bytes of a .cortex file
    const f = path.join(jobsDir(), String(id).replace(/[^\w-]/g, ''), ['snapshot', 'model', 'model.perf'].includes(which) ? which + '.cortex' : 'model.cortex');
    const b = fs.readFileSync(f); return new Uint8Array(b.buffer, b.byteOffset, b.length);
  });

  /* ---- task CX-U3: trained models the engine can play ("Mine"). Each version gets its own file name, because the engine keeps
     models by path: mine/<id>-<n>.cortex (+ .perf.cortex), mine/<id>.json names the newest; older versions are removed. ---- */
  const mineDir = () => path.join(root(), 'mine');
  function mineWrite(id, a, pb) {
    if (!MINE_RE.test(String(id))) throw new Error('not a trained model id');
    fs.mkdirSync(mineDir(), { recursive: true });
    const n = Date.now().toString(36), f = path.join(mineDir(), id + '-' + n + '.cortex');
    fs.writeFileSync(f + '.part', a); fs.renameSync(f + '.part', f);
    if (pb && pb.length) fs.writeFileSync(f.replace(/\.cortex$/, '.perf.cortex'), pb);
    const old = mineOf(id); fs.writeFileSync(path.join(mineDir(), id + '.json'), JSON.stringify({ file: path.basename(f), size: a.length, at: Date.now() }));
    if (old) for (const x of [old, old.replace(/\.cortex$/, '.perf.cortex')]) { try { fs.rmSync(x, { force: true }); } catch (e) { /* in use */ } }
    return { ok: true, id, size: a.length };
  }
  H('al:crx-train-keep', (e, jobId, which, id) => {   // a job's snapshot or finished model becomes model <id>
    try {
      const d = path.join(jobsDir(), String(jobId).replace(/[^\w-]/g, ''));
      const a = fs.readFileSync(path.join(d, which === 'snapshot' ? 'snapshot.cortex' : 'model.cortex'));
      let pb = null; try { pb = fs.readFileSync(path.join(d, 'model.perf.cortex')); } catch (x) { /* no performer yet: the engine plays plain curves */ }
      return mineWrite(String(id), a, pb);
    } catch (x) { return { ok: false, err: x.message }; }
  });
  H('al:crx-train-put', (e, id, a, pb) => {   // a project brought its own trained model (saved inside the project): write it once
    try { const o = mineOf(String(id)); if (o) { const st = fs.statSync(o); if (a && st.size === a.length) return { ok: true, id, have: true }; }
      return mineWrite(String(id), Buffer.from(a || []), pb ? Buffer.from(pb) : null); } catch (x) { return { ok: false, err: x.message }; }
  });
  app.on('will-quit', () => { if (job) { try { job.p.kill(); } catch (e) { /* ignore */ } } });
}

// task CX-U3: the newest file of a trained model, or '' (none here)
function mineOf(id) {
  if (!ROOT || !MINE_RE.test(String(id))) return '';
  try { const m = JSON.parse(fs.readFileSync(path.join(ROOT, 'mine', id + '.json'), 'utf8')); const f = path.join(ROOT, 'mine', path.basename(String(m.file || '')));
    return fs.statSync(f).isFile() ? f : ''; } catch (e) { return ''; }
}
// task CX-U3: before the shell writes a scene, trained models ("mine-...") get their absolute path as mafile..mdfile (like task CXS)
function fillScene(scene) {
  if (!ROOT || !scene || !Array.isArray(scene.nodes)) return 0;
  let n = 0;
  const fill = (o) => { if (!o || typeof o !== 'object') return; for (const k of ['ma', 'mb', 'mc', 'md']) { const id = o[k]; if (typeof id === 'string' && MINE_RE.test(id) && !o[k + 'file']) { const f = mineOf(id); if (f) { o[k + 'file'] = f; n++; } } } };
  for (const nd of scene.nodes) {
    if (nd && nd.inst && nd.inst.preset === 'cortex') { nd.inst = Object.assign({}, nd.inst); fill(nd.inst); }
    for (const f of (nd && Array.isArray(nd.fx) ? nd.fx : [])) if (f && f.type === 'cortex' && f.p && typeof f.p === 'object') { f.p = Object.assign({}, f.p); fill(f.p); }
  }
  return n;
}

module.exports = { setup, asset, PREFIX, TAG, fillScene, mineOf };
