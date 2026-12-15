// Fortuan: the Cortex model download store (task CXS, docs/cortex-plan.md section 3, docs/cortex-models-store.md).
// - The real-instrument models (NSynth v2: strings, brass, flute, reed, voice, each with its performer) are NOT built into
//   421Thalamus. They sit as assets on ONE fixed release 'cortex-models' (published by .github/workflows/cortex-models.yml from
//   tools/cortex-lab/models/v2 with a small manifest 'cortex-models.json': id, name, licence, files with size and SHA-256).
// - A model downloads on first use (the page asks when a Cortex track picks it) into userData/cortex-models/<id>/:
//   <id>.cortex (the Light twin on an Intel Mac, as the engine does for built-ins) and <id>.perf.cortex next to it, so the engine
//   finds the performer by its own rule (/dir/x.cortex -> /dir/x.perf.cortex). Every file is checked against its SHA-256 before
//   it is used; a file that does not match is thrown away.
// - Offline-safe: the last manifest is kept on disk, installed models play from disk without any network, and a failed
//   download leaves nothing half-written (.part files, renamed only when whole and checked).
// - fillScene(scene): before the shell writes a scene for the engine, every Cortex model id that is installed here gets its
//   absolute path as "mafile".."mdfile" (scene_load hands absolute paths on as "mapath".."mdpath").
'use strict';
const path = require('path');
const fs = require('fs');
const crypto = require('crypto');

const TAG = 'cortex-models';
const MANIFEST = 'cortex-models.json';
const KEYS = ['ma', 'mb', 'mc', 'md'];
const ID_RE = /^[a-z0-9][a-z0-9-]{0,47}$/;
const NETERR = /fetch failed|ERR_INTERNET|ERR_NAME|ERR_NETWORK|ERR_CONNECTION|ENOTFOUND|ECONN|EAI_AGAIN|socket|network/i;

let ROOT = '';            // userData/cortex-models (set by setup, or by tests)
let fetchImpl = null;     // electron's net.fetch in the app; global fetch in tests
let listUrls = null;      // async () => [release JSON urls]; tests replace it
const light = () => process.platform === 'darwin' && process.arch === 'x64' && process.env.AL_CRX_FULL !== '1';

const rd = (f) => { try { return JSON.parse(fs.readFileSync(f, 'utf8')); } catch (e) { return null; } };
const metaOf = (id) => rd(path.join(ROOT, id, 'meta.json'));
const fileOf = (id) => path.join(ROOT, id, id + '.cortex');
function installed(id) {
  if (!ROOT || !ID_RE.test(String(id))) return false;
  const m = metaOf(id); if (!m) return false;
  try { return fs.statSync(fileOf(id)).isFile(); } catch (e) { return false; }
}

/* ---- the manifest: fresh from the release when online, else the copy kept on disk ---- */
function cached() { return rd(path.join(ROOT, 'manifest.json')); }
async function fetchJson(url, ms) {
  const ac = new AbortController(); const t = setTimeout(() => ac.abort(), ms || 15000);
  try { const r = await fetchImpl(url, { signal: ac.signal, headers: { Accept: 'application/json' } }); if (!r.ok) throw new Error('the server answered ' + r.status); return await r.json(); }
  finally { clearTimeout(t); }
}
let mfP = null, mfAt = 0;
function manifest(force) {
  if (mfP && (!force || Date.now() - mfAt < 60000)) return mfP;   // one question a minute at most
  mfAt = Date.now();
  mfP = (async () => {
    let err = '';
    for (const u of await listUrls()) {
      try {
        const rel = await fetchJson(u);
        const assets = new Map((rel.assets || []).map((a) => [a.name, a.browser_download_url]));
        if (!assets.has(MANIFEST)) { err = 'the model list is not published yet'; continue; }
        const m = await fetchJson(assets.get(MANIFEST));
        if (!m || !Array.isArray(m.models)) { err = 'the model list is damaged'; continue; }
        for (const md of m.models) for (const f of md.files || []) f.url = assets.get(f.name) || '';
        m.at = Date.now();
        fs.mkdirSync(ROOT, { recursive: true });
        const p = path.join(ROOT, 'manifest.json'); fs.writeFileSync(p + '.part', JSON.stringify(m)); fs.renameSync(p + '.part', p);
        return { m, online: true };
      } catch (e) { err = e.name === 'AbortError' || NETERR.test(String(e && (e.message + ' ' + (e.cause && e.cause.code || '')))) ? 'offline' : (e.message || String(e)); }
    }
    const c = cached();
    if (c) return { m: c, online: false, err };
    throw new Error(err || 'the model list could not be read');
  })();
  mfP.catch(() => { mfP = null; });   // a failure is asked again next time
  return mfP;
}

/* which files this computer needs of one model: the decoder (full, or Light on an Intel Mac) and the performer */
function pick(md) {
  const F = md.files || [];
  const want = light() && F.some((f) => f.role === 'light') ? 'light' : 'full';
  return F.filter((f) => f.role === want || f.role === 'perf').map((f) => Object.assign({}, f, { as: f.role === 'perf' ? md.id + '.perf.cortex' : md.id + '.cortex' }));
}

/* ---- one download per model at a time; progress to every window that asked ---- */
const jobs = new Map();   // id -> Promise
const prog = new Map();   // id -> {got, total}
let send = () => {};
function download(id) {
  id = String(id || '');
  if (!ID_RE.test(id)) return Promise.resolve({ ok: false, err: 'not a model id' });
  if (jobs.has(id)) return jobs.get(id);
  const p = (async () => {
    const { m, online } = await manifest(true);
    const md = (m.models || []).find((x) => x.id === id);
    if (!md) throw new Error('this model is not in the store');
    const files = pick(md);
    if (!files.length) throw new Error('the store lists no files for this model');
    const cur = metaOf(id);
    if (cur && cur.sha === files.map((f) => f.sha256).join(',') && installed(id)) return { ok: true, id, have: true };
    if (!online) throw new Error('you are offline; it downloads when you are online again');
    const dir = path.join(ROOT, id), tmp = path.join(ROOT, id + '.part');
    fs.rmSync(tmp, { recursive: true, force: true }); fs.mkdirSync(tmp, { recursive: true });
    const total = files.reduce((a, f) => a + (+f.size || 0), 0); let done = 0, last = 0;
    prog.set(id, { got: 0, total });
    try {
      for (const f of files) {
        if (!f.url) throw new Error('a file of this model is missing on the server');
        const h = crypto.createHash('sha256'), out = fs.createWriteStream(path.join(tmp, f.as));
        const ac = new AbortController(); let stall = setTimeout(() => ac.abort(), 60000);
        try {
          const res = await fetchImpl(f.url, { signal: ac.signal });
          if (!res.ok) throw new Error('the server answered ' + res.status);
          const r = res.body.getReader(); let got = 0;
          for (;;) {
            const { value, done: end } = await r.read(); if (end) break;
            clearTimeout(stall); stall = setTimeout(() => ac.abort(), 60000);
            const b = Buffer.from(value); h.update(b); got += b.length;
            if (!out.write(b)) await new Promise((ok) => out.once('drain', ok));
            const now = Date.now(); if (now - last > 150) { last = now; prog.set(id, { got: done + got, total }); send({ id, got: done + got, total }); }
          }
          await new Promise((ok, no) => out.end((e) => (e ? no(e) : ok()))); clearTimeout(stall);
          done += got;
        } catch (e) { clearTimeout(stall); out.destroy(); throw new Error(ac.signal.aborted ? 'the download stalled (no data for a minute)' : NETERR.test(String(e && (e.message + ' ' + (e.cause && e.cause.code || ''))))
          ? 'you are offline; it downloads when you are online again' : (e.message || String(e))); }
        if (h.digest('hex') !== String(f.sha256).toLowerCase()) throw new Error(f.name + ' did not match its checksum, so it was not used');
      }
      fs.writeFileSync(path.join(tmp, 'meta.json'), JSON.stringify({ id, name: md.name, licence: md.licence || '', sha: files.map((f) => f.sha256).join(','), light: files.some((f) => f.role === 'light'), at: Date.now() }));
      fs.rmSync(dir, { recursive: true, force: true }); fs.renameSync(tmp, dir);
    } catch (e) { fs.rmSync(tmp, { recursive: true, force: true }); throw e; }
    send({ id, got: total, total, done: true });
    return { ok: true, id };
  })().then((r) => r, (e) => { send({ id, err: e.message }); return { ok: false, id, err: e.message }; })
    .finally(() => { jobs.delete(id); prog.delete(id); });
  jobs.set(id, p);
  return p;
}

/* what the page shows: every model of the store (from the last manifest, or the installed ones when none is known yet) */
async function status(fresh) {
  let m = null, online = false, err = '';
  try { const r = await manifest(!!fresh); m = r.m; online = r.online; err = r.err || ''; } catch (e) { err = e.message; m = cached(); }
  const list = [], seen = new Set();
  for (const md of (m && m.models) || []) {
    if (!ID_RE.test(String(md.id))) continue; seen.add(md.id);
    const mt = metaOf(md.id), files = pick(md), have = installed(md.id);
    list.push({ id: md.id, name: md.name, g: md.g || 'Real instruments', note: md.note || '', licence: md.licence || '', size: files.reduce((a, f) => a + (+f.size || 0), 0),
      have, update: have && !!mt && mt.sha !== files.map((f) => f.sha256).join(','), busy: jobs.has(md.id), prog: prog.get(md.id) || null });
  }
  try { for (const id of fs.readdirSync(ROOT)) if (!seen.has(id) && installed(id)) { const mt = metaOf(id); list.push({ id, name: mt.name || id, g: 'Real instruments', licence: mt.licence || '', have: true, size: 0 }); } } catch (e) { /* no folder yet */ }
  return { ok: true, v: 1, online, err, list, light: light() };
}

function remove(id) {
  id = String(id || ''); if (!ID_RE.test(id) || jobs.has(id)) return { ok: false };
  fs.rmSync(path.join(ROOT, id), { recursive: true, force: true }); return { ok: true };
}

/* before a scene goes to the engine: installed store models get their files' absolute paths (a file the project already names wins) */
function fillScene(scene) {
  if (!ROOT || !scene || !Array.isArray(scene.nodes)) return 0;
  let n = 0;
  const fill = (o) => {
    if (!o || typeof o !== 'object') return;
    for (const k of KEYS) { const id = o[k]; if (typeof id === 'string' && id !== 'none' && !o[k + 'file'] && installed(id)) { o[k + 'file'] = fileOf(id); n++; } }
  };
  for (const nd of scene.nodes) {
    if (nd && nd.inst && nd.inst.preset === 'cortex') { nd.inst = Object.assign({}, nd.inst); fill(nd.inst); }
    for (const f of (nd && Array.isArray(nd.fx) ? nd.fx : [])) if (f && f.type === 'cortex' && f.p && typeof f.p === 'object') { f.p = Object.assign({}, f.p); fill(f.p); }
  }
  return n;
}

function configure(o) {
  if (o.root) ROOT = o.root;
  if (o.fetch) fetchImpl = o.fetch;
  if (o.urls) listUrls = o.urls;
  if (o.send) send = o.send;
  if (o.reset) { mfP = null; mfAt = 0; }   // tests: forget the manifest asked within the last minute
}

function setup({ ipcMain, app }) {
  ROOT = path.join(app.getPath('userData'), 'cortex-models');
  try { fetchImpl = require('electron').net.fetch; } catch (e) { fetchImpl = globalThis.fetch; }
  listUrls = async () => { let NU; try { NU = require('./native-update'); } catch (e) { NU = require('./app/native-update.js'); } return NU.REPOS.map((r) => 'https://api.github.com/repos/' + r + '/releases/tags/' + TAG); };
  const senders = new Set();
  send = (d) => { for (const s of senders) { try { if (s.isDestroyed()) senders.delete(s); else s.send('al:crx-models-progress', d); } catch (e) { senders.delete(s); } } };
  const H = (ch, fn) => { try { ipcMain.removeHandler(ch); } catch (e) { /* ignore */ } ipcMain.handle(ch, fn); };
  H('al:crx-models-status', (e, fresh) => { senders.add(e.sender); return status(fresh).catch((x) => ({ ok: false, err: x.message, list: [] })); });
  H('al:crx-models-get', (e, id) => { senders.add(e.sender); return download(id); });
  H('al:crx-models-remove', (e, id) => remove(id));
}

module.exports = { setup, configure, fillScene, download, status, remove, installed, pick, TAG, MANIFEST };
