/* task PF (H37) P0: the page reads song files in ranges through the main process (no base64 through executeJavaScript).
   Only paths the main process granted itself can be read (a file the user double-clicked, dropped on the icon, passed on the
   command line or picked in a dialog of the main process); the page can never name an arbitrary path. Spec: docs/project-file-v2-spec.md. */
const fs = require('fs'), path = require('path');
const MAXREAD = 16 * 1024 * 1024;
const granted = new Set();
const fhs = new Map();   // path -> {fh, t}: a few open handles, closed after 30 s without reads
const norm = (p) => path.resolve(String(p || ''));
function grant(p) { if (p) granted.add(norm(p)); }
function isGranted(p) { return granted.has(norm(p)); }
async function handle(p) {
  let h = fhs.get(p);
  if (!h) { h = { fh: await fs.promises.open(p, 'r'), t: 0 }; fhs.set(p, h); }
  h.t = Date.now(); return h.fh;
}
setInterval(() => { const now = Date.now(); for (const [p, h] of fhs) if (now - h.t > 30000) { fhs.delete(p); h.fh.close().catch(() => {}); } }, 10000).unref();
async function stat(p) {
  p = norm(p); if (!granted.has(p)) throw new Error('This file was not opened by the user.');
  const s = await fs.promises.stat(p); return { size: s.size, mtime: s.mtimeMs, name: path.basename(p) };
}
async function read(p, off, len) {
  p = norm(p); if (!granted.has(p)) throw new Error('This file was not opened by the user.');
  off = Math.max(0, Math.floor(+off || 0)); len = Math.max(0, Math.min(MAXREAD, Math.floor(+len || 0)));
  const buf = Buffer.alloc(len); if (!len) return new Uint8Array(0);
  const { bytesRead } = await (await handle(p)).read(buf, 0, len, off);
  return new Uint8Array(buf.buffer, buf.byteOffset, bytesRead);
}
/* ---------- task PF P1: saving (spec 7.1 with the Opus review 2 to 5) ----------
   The page streams the new file in 4 MB chunks. Main writes it to a temp file in the same folder (.~<name>.<8 hex>.nosync: Dropbox skips
   names that start with .~ and iCloud Drive never uploads names that end in .nosync), flushes it, reads it back and checks every part's
   CRC, copies the previous save into "<song> backups" (last 3; or the app's folder), then renames the temp over the song (atomic on one
   volume; Windows retries for 3 s while antivirus or a sync client holds the file). A failure at any step leaves the old file as it was.
   PF_FAIL_AT=<begin|write|sync|verify|backup|rename> ends the process at that step (the crash tests). */
const crypto = require('crypto'), zlib = require('zlib');
const pfThumb = require('./pf-thumb');   // task PF P7
let paths = { userData: '' }, grantsFile = '';
const saves = new Map();   // token -> {target, tmp, fh, n}
const failAt = (step) => { if (process.env.PF_FAIL_AT === step) { try { process.stderr.write('PF_FAIL_AT ' + step + '\n'); } catch (e) {} process.exit(70); } };
const isTmp = (n) => /^\.~.+\.[0-9a-f]{8}\.nosync$/.test(n) || /^\..+\.421\.[0-9a-f]{8}\.tmp$/.test(n);
function saveGrants() { if (!grantsFile) return; try { fs.writeFileSync(grantsFile, JSON.stringify([...granted].slice(-300))); } catch (e) {} }
function loadGrants() { if (!grantsFile) return; try { for (const p of JSON.parse(fs.readFileSync(grantsFile, 'utf8'))) if (typeof p === 'string' && isSong(p)) granted.add(norm(p)); } catch (e) {} }
function grantKeep(p) { grant(p); saveGrants(); return norm(p); }
async function sweep(dir, ageMs) {   // stray temp files this app made, older than a day (or ageMs)
  let n = 0; try { for (const f of await fs.promises.readdir(dir)) { if (!isTmp(f)) continue; const p = path.join(dir, f), s = await fs.promises.stat(p); if (Date.now() - s.mtimeMs >= (ageMs == null ? 86400000 : ageMs)) { await fs.promises.unlink(p); n++; } } } catch (e) {} return n;
}
async function saveBegin(target) {
  target = norm(target); if (!granted.has(target) || !/\.421$/i.test(target)) throw new Error('This file was not chosen by the user.');
  const dir = path.dirname(target); sweep(dir);
  const tmp = path.join(dir, '.~' + path.basename(target) + '.' + crypto.randomBytes(4).toString('hex') + '.nosync');
  const fh = await fs.promises.open(tmp, 'wx'); const t = crypto.randomBytes(8).toString('hex'); saves.set(t, { target, tmp, fh, n: 0 }); failAt('begin'); return t;
}
async function saveWrite(t, u) { const s = saves.get(t); if (!s) throw new Error('No save in progress.'); const b = Buffer.from(u.buffer || u, u.byteOffset || 0, u.byteLength); await s.fh.write(b, 0, b.length, s.n); s.n += b.length; if (s.n > 4 * 1024 * 1024) failAt('write'); return s.n; }
async function saveAbort(t) { const s = saves.get(t); if (!s) return; saves.delete(t); try { await s.fh.close(); } catch (e) {} try { await fs.promises.unlink(s.tmp); } catch (e) {} }
/* the check of a written file: end record, table, every part's local header and CRC (stored parts in 4 MB pieces, deflated ones inflated with a cap) */
async function verifyZip(p) {
  const fh = await fs.promises.open(p, 'r');
  try {
    const size = (await fh.stat()).size, rd = async (o, n) => { const b = Buffer.alloc(n); const { bytesRead } = await fh.read(b, 0, n, o); if (bytesRead < n) throw new Error('cut off'); return b; };
    const tl = Math.min(size, 65557 + 20), t = await rd(size - tl, tl); let at = -1;
    for (let i = t.length - 22; i >= 0; i--) if (t.readUInt32LE(i) === 0x06054b50) { at = i; break; }
    if (at < 0) throw new Error('no end record');
    let n = t.readUInt16LE(at + 10), cs = t.readUInt32LE(at + 12), co = t.readUInt32LE(at + 16);
    if (at >= 20 && t.readUInt32LE(at - 20) === 0x07064b50) { const zo = Number(t.readBigUInt64LE(at - 12)), r = await rd(zo, 56); n = Number(r.readBigUInt64LE(32)); cs = Number(r.readBigUInt64LE(40)); co = Number(r.readBigUInt64LE(48)); }
    const c = await rd(co, cs); let q = 0, names = [];
    for (let k = 0; k < n; k++) {
      if (c.readUInt32LE(q) !== 0x02014b50) throw new Error('table damaged');
      const method = c.readUInt16LE(q + 10), crc = c.readUInt32LE(q + 16), nl = c.readUInt16LE(q + 28), xl = c.readUInt16LE(q + 30), cl = c.readUInt16LE(q + 32);
      let csz = c.readUInt32LE(q + 20), usz = c.readUInt32LE(q + 24), off = c.readUInt32LE(q + 42); const name = c.toString('utf8', q + 46, q + 46 + nl);
      if (xl) { const x = c.subarray(q + 46 + nl, q + 46 + nl + xl); for (let i = 0; i + 4 <= x.length;) { const id = x.readUInt16LE(i), m = x.readUInt16LE(i + 2); if (id === 1) { let j = i + 4; if (usz === 0xFFFFFFFF) { usz = Number(x.readBigUInt64LE(j)); j += 8; } if (csz === 0xFFFFFFFF) { csz = Number(x.readBigUInt64LE(j)); j += 8; } if (off === 0xFFFFFFFF) { off = Number(x.readBigUInt64LE(j)); } } i += 4 + m; } }
      q += 46 + nl + xl + cl;
      const h = await rd(off, 30); if (h.readUInt32LE(0) !== 0x04034b50) throw new Error('part header damaged: ' + name);
      const ds = off + 30 + h.readUInt16LE(26) + h.readUInt16LE(28);
      let got = 0;
      if (method === 0) { for (let o = 0; o < csz; o += 4 << 20) got = zlib.crc32(await rd(ds + o, Math.min(4 << 20, csz - o)), got); }
      else if (method === 8) { got = zlib.crc32(zlib.inflateRawSync(await rd(ds, csz), { maxOutputLength: Math.max(1, usz) })); }
      else throw new Error('unknown compression: ' + name);
      if ((got >>> 0) !== (crc >>> 0)) throw new Error('checksum does not match: ' + name);
      names.push(name);
    }
    if (names[0] !== 'mimetype' || !names.includes('manifest.json')) throw new Error('not a song file');
    return { size, parts: n };
  } finally { await fh.close(); }
}
const stamp = (d) => d.toISOString().slice(0, 19).replace('T', ' ').replace(/:/g, '-');
async function backupOld(target, inApp, fileId) {
  try { await fs.promises.access(target); } catch (e) { return null; }
  const base = path.basename(target).replace(/\.421$/i, ''), dir = inApp && paths.userData ? path.join(paths.userData, 'backups', String(fileId || base).replace(/[^\w.-]/g, '_')) : path.join(path.dirname(target), base + ' backups');
  await fs.promises.mkdir(dir, { recursive: true });
  const st = await fs.promises.stat(target), out = path.join(dir, base + ' ' + stamp(new Date(st.mtimeMs)) + '.421');
  await fs.promises.copyFile(target, out, fs.constants.COPYFILE_FICLONE);
  const L = (await fs.promises.readdir(dir)).filter((f) => f.startsWith(base + ' ') && /\.421$/i.test(f)).sort();
  for (const f of L.slice(0, Math.max(0, L.length - 3))) { try { await fs.promises.unlink(path.join(dir, f)); } catch (e) {} }
  return out;
}
async function renameRetry(a, b) {
  const t0 = Date.now();
  for (;;) { try { await fs.promises.rename(a, b); return; } catch (e) { if (!/EPERM|EBUSY|EACCES/.test(e.code || '') || Date.now() - t0 > 3000) throw e; await new Promise((r) => setTimeout(r, 100)); } }
}
async function saveCommit(t, o) {
  const s = saves.get(t); if (!s) throw new Error('No save in progress.'); saves.delete(t); o = o || {};
  try {
    failAt('sync'); await s.fh.sync(); await s.fh.close(); s.fh = null;
    failAt('verify'); const v = await verifyZip(s.tmp);
    let fileId = ''; try { fileId = String(o.fileId || ''); } catch (e) {}
    failAt('backup'); const backup = await backupOld(s.target, !!o.backupsInApp, fileId);
    failAt('rename'); forget(s.target); await renameRetry(s.tmp, s.target);
    try { const d = await fs.promises.open(path.dirname(s.target), 'r'); try { await d.sync(); } catch (e) {} await d.close(); } catch (e) { /* Windows cannot open a folder */ }
    // task PF P7: the picture outside the app (the song's Finder icon where no Quick Look extension shows it; "<song>.png" when asked). Never fails the save.
    let pics = null; if (o.pics && typeof o.pics === 'object') { const j = pfThumb.afterSave(s.target, { finderIcon: String(o.pics.finderIcon || 'auto'), pngNext: !!o.pics.pngNext }).catch((e) => ({ error: e.message })); if (o.pics.wait) pics = await j; }
    return { ok: true, size: v.size, parts: v.parts, backup, pics };
  } catch (e) {
    if (s.fh) { try { await s.fh.close(); } catch (_) {} }
    try { await fs.promises.unlink(s.tmp); } catch (_) {}
    throw new Error(/ENOSPC/.test(e.code || '') ? 'The disk is full.' : /EPERM|EBUSY|EACCES/.test(e.code || '') ? 'The file is locked or read-only.' : 'Could not save (' + (e.message || e) + ').');
  }
}
/* an old .audiolab opened by path: its first Save goes to Name.421 next to it, asking nothing, unless that name is taken */
async function sibling(p) {
  p = norm(p); if (!granted.has(p) || !/\.audiolab$/i.test(p)) return null;
  const q = p.replace(/\.audiolab$/i, '.421'); try { await fs.promises.access(q); return null; } catch (e) { return grantKeep(q); }
}
/* task PF P3: the backups of a song (next to it and in the app's folder), granted for reading so "Open a backup..." can open them */
async function backupsList(target, fileId) {
  target = norm(target); if (!granted.has(target) || !/\.421$/i.test(target)) return [];
  const base = path.basename(target).replace(/\.421$/i, ''), dirs = [path.join(path.dirname(target), base + ' backups')], out = [];
  if (paths.userData) dirs.push(path.join(paths.userData, 'backups', String(fileId || base).replace(/[^\w.-]/g, '_')));
  for (const d of dirs) {
    let L = []; try { L = await fs.promises.readdir(d); } catch (e) { continue; }
    for (const f of L) {
      if (!f.startsWith(base + ' ') || !/\.421$/i.test(f)) continue; const p = path.join(d, f);
      try { const s = await fs.promises.stat(p); if (!s.isFile()) continue; const m = /(\d{4})-(\d\d)-(\d\d) (\d\d)-(\d\d)-(\d\d)\.421$/i.exec(f);
        grant(p); out.push({ path: p, name: f, size: s.size, mtime: s.mtimeMs, t: m ? Date.UTC(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +m[6]) : s.mtimeMs }); } catch (e) {}
    }
  }
  return out.sort((a, b) => b.t - a.t).slice(0, 12);
}
/* ---------- task PF P5b: linked samples (spec 12, Opus review 20) ----------
   A song may link sample files instead of keeping them inside. The page can read such a file only when it is inside the song's folder (the song
   itself granted), or when the user picked it (Locate...), it was found in a folder he picked (Search a folder...) or he agreed in this process's
   own question (Allow). Only audio file names; a song file can never make the app read anything else. */
const AUDIO_EXT = /\.(wav|wave|aif|aiff|aifc|flac|mp3|m4a|ogg|oga|opus)$/i;
const linkOk = new Set(); let linksFile = '';
function saveLinks() { if (!linksFile) return; try { fs.writeFileSync(linksFile, JSON.stringify([...linkOk].slice(-5000))); } catch (e) {} }
function loadLinks() { if (!linksFile) return; try { for (const p of JSON.parse(fs.readFileSync(linksFile, 'utf8'))) if (typeof p === 'string' && AUDIO_EXT.test(p)) linkOk.add(norm(p)); } catch (e) {} }
function linkGrant(p) { p = norm(p); if (AUDIO_EXT.test(p)) { linkOk.add(p); return p; } return null; }
function underDir(p, dir) { const r = path.relative(dir, p); return !!r && !r.startsWith('..') && !path.isAbsolute(r); }
function linkAllowed(song, p) {
  if (!p || typeof p !== 'string') return false; p = norm(p); if (!AUDIO_EXT.test(p)) return false; if (linkOk.has(p)) return true;
  if (!song) return false; song = norm(song); return granted.has(song) && underDir(p, path.dirname(song));
}
async function linkStat(song, p) {
  if (!AUDIO_EXT.test(String(p || ''))) return null; if (!linkAllowed(song, p)) return { denied: true };
  try { const s = await fs.promises.stat(norm(p)); return s.isFile() ? { size: s.size, mtime: s.mtimeMs, path: norm(p) } : null; } catch (e) { return null; }
}
async function linkRead(song, p, off, len) {
  if (!linkAllowed(song, p)) throw new Error('This sample was not allowed by the user.'); p = norm(p);
  off = Math.max(0, Math.floor(+off || 0)); len = Math.max(0, Math.min(MAXREAD, Math.floor(+len || 0))); if (!len) return new Uint8Array(0);
  const buf = Buffer.alloc(len); const { bytesRead } = await (await handle(p)).read(buf, 0, len, off); return new Uint8Array(buf.buffer, buf.byteOffset, bytesRead);
}
/* the folder search: files with a wanted name and size, at most 200,000 entries, 12 levels and 20 s; the matches are allowed */
async function searchIn(dir, want, o) {
  o = o || {}; const W = new Map(); for (const w of (Array.isArray(want) ? want : []).slice(0, 5000)) { if (!w || typeof w.name !== 'string') continue; const k = w.name.toLowerCase(); if (!W.has(k)) W.set(k, new Set()); W.get(k).add(+w.size || 0); }
  const out = [], t0 = Date.now(), maxN = o.max || 200000; let n = 0;
  const walk = async (d, depth) => {
    if (depth > 12 || n > maxN || Date.now() - t0 > (o.ms || 20000)) return; let L = []; try { L = await fs.promises.readdir(d, { withFileTypes: true }); } catch (e) { return; }
    for (const e of L) { if (++n > maxN) return; if (e.name[0] === '.') continue; const p = path.join(d, e.name);
      if (e.isDirectory()) await walk(p, depth + 1);
      else if (e.isFile() && W.has(e.name.toLowerCase()) && AUDIO_EXT.test(e.name)) { try { const s = await fs.promises.stat(p); if (W.get(e.name.toLowerCase()).has(s.size)) { linkGrant(p); out.push({ name: e.name, size: s.size, path: norm(p) }); if (out.length >= 2000) return; } } catch (x) {} } }
  };
  await walk(norm(dir), 0); if (out.length) saveLinks(); return out;
}
function setupLinks({ ipcMain, app, dialog, BrowserWindow }) {
  try { if (app) { linksFile = path.join(app.getPath('userData'), 'pf-links.json'); loadLinks(); } } catch (e) {}
  const winOf = (e) => (BrowserWindow && BrowserWindow.fromWebContents(e.sender)) || undefined;
  ipcMain.handle('al:link-stat', (e, song, p) => linkStat(song, p));
  ipcMain.handle('al:link-read', (e, song, p, off, len) => linkRead(song, p, off, len));
  ipcMain.handle('al:link-locate', async (e, name) => {
    const r = await dialog.showOpenDialog(winOf(e), { title: 'Locate ' + String(name || 'the sample').slice(0, 120), properties: ['openFile'], filters: [{ name: 'Audio', extensions: ['wav', 'aif', 'aiff', 'flac', 'mp3', 'm4a', 'ogg'] }] });
    if (r.canceled || !r.filePaths || !r.filePaths[0]) return null; const p = linkGrant(r.filePaths[0]); if (!p) return null; saveLinks(); return { path: p };
  });
  ipcMain.handle('al:link-search', async (e, want) => {
    const r = await dialog.showOpenDialog(winOf(e), { title: 'Search a folder for the missing samples', properties: ['openDirectory'] });
    if (r.canceled || !r.filePaths || !r.filePaths[0]) return null; return searchIn(r.filePaths[0], want);
  });
  ipcMain.handle('al:link-ask', async (e, song, ps) => {
    const L = (Array.isArray(ps) ? ps : []).filter((p) => typeof p === 'string' && AUDIO_EXT.test(p)).map(norm).filter((p) => !linkOk.has(p)).slice(0, 500); if (!L.length) return 0;
    const r = await dialog.showMessageBox(winOf(e), { type: 'question', buttons: ['Allow', 'Not now'], defaultId: 0, cancelId: 1, message: 'Let Fortuan read ' + L.length + ' sample file' + (L.length > 1 ? 's' : '') + ' outside the song’s folder?',
      detail: 'The song “' + path.basename(String(song || '')) + '” links:\n' + L.slice(0, 8).join('\n') + (L.length > 8 ? '\nand ' + (L.length - 8) + ' more' : '') + '\n\nOnly these audio files are read.' });
    if (r.response !== 0) return 0; for (const p of L) linkGrant(p); saveLinks(); return L.length;
  });
}
function forget(p) { const h = fhs.get(norm(p)); if (h) { fhs.delete(norm(p)); h.fh.close().catch(() => {}); } }
function setup({ ipcMain, app, dialog, BrowserWindow }) {
  ipcMain.handle('al:file-stat', (e, p) => stat(p));
  ipcMain.handle('al:file-read', (e, p, off, len) => read(p, off, len));
  try { if (app) { paths.userData = app.getPath('userData'); grantsFile = path.join(paths.userData, 'pf-granted.json'); loadGrants(); } } catch (e) {}
  const winOf = (e) => (BrowserWindow && BrowserWindow.fromWebContents(e.sender)) || undefined;
  ipcMain.handle('al:save-dialog', async (e, name, near) => {
    const def = near && granted.has(norm(near)) ? path.join(path.dirname(norm(near)), String(name || 'Untitled.421')) : String(name || 'Untitled.421');
    const r = await dialog.showSaveDialog(winOf(e), { title: 'Save song', defaultPath: def, filters: [{ name: 'Fortuan song', extensions: ['421'] }] });
    if (r.canceled || !r.filePath) return null; let p = r.filePath; if (!/\.421$/i.test(p)) p += '.421'; return grantKeep(p);
  });
  ipcMain.handle('al:open-dialog', async (e) => {
    const r = await dialog.showOpenDialog(winOf(e), { title: 'Open song', properties: ['openFile'], filters: [{ name: 'Fortuan songs', extensions: ['421', 'audiolab'] }, { name: 'DAWproject', extensions: ['dawproject'] }] });   // task FT-F32d
    if (r.canceled || !r.filePaths || !r.filePaths[0]) return null; const p = grantKeep(r.filePaths[0]); try { app.addRecentDocument(p); } catch (_) {} return p;
  });
  ipcMain.handle('al:save-begin', (e, p) => saveBegin(p));
  ipcMain.handle('al:save-write', (e, t, u) => saveWrite(t, u));
  ipcMain.handle('al:save-commit', (e, t, o) => saveCommit(t, o));
  ipcMain.handle('al:save-abort', (e, t) => saveAbort(t));
  ipcMain.handle('al:save-sibling', (e, p) => sibling(p));
  ipcMain.handle('al:backups-list', (e, p, id) => backupsList(p, id));
  setupLinks({ ipcMain, app, dialog, BrowserWindow });   // task PF P5b: linked samples
  ipcMain.handle('al:add-recent', (e, p) => { try { if (granted.has(norm(p))) app.addRecentDocument(norm(p)); } catch (_) {} return true; });
}
const isSong = (a) => /\.(421|audiolab)$/i.test(String(a || ''));
function grantSaved(p) { grantKeep(p); }
module.exports = { setup, linkAllowed, linkStat, linkRead, linkGrant, searchIn, grant, grantSaved, isGranted, stat, read, forget, isSong, saveBegin, saveWrite, saveCommit, saveAbort, verifyZip, sweep, sibling, backupsList, _paths: paths };
