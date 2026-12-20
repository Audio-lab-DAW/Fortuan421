// AudioLab Pro desktop wrapper (Electron).
// Loads the web app from a private secure scheme so it is cross-origin isolated
// (SharedArrayBuffer on), grants audio-device / MIDI / file permissions, and adds
// menus, window memory, .audiolab file opening and auto-update.
const { app, BrowserWindow, Menu, protocol, session, shell, dialog, ipcMain, systemPreferences, screen, nativeImage, powerSaveBlocker } = require('electron');
const path = require('path');
const fs = require('fs');
let SPLW = null; try { SPLW = require('./spl-window'); } catch (e) { console.warn('splash window', e && e.message); }   // task SPW: start-up splash window
/* The app was called AudioLab Studio before v0.167. Its settings, projects list and downloaded updates stay in the folder with the old name,
   so nothing is lost when the app is installed under the new name. */
if (process.env.AL_TEST_APPDATA) { try { app.setPath('appData', process.env.AL_TEST_APPDATA); } catch (e) {} }   // task MG1: tests only
/* task NB build machine (2 Dec): the packaged app's self-check (AL_NATIVE_SELFCHECK) now runs on the user's own Mac mini. It never uses
   his settings folder (a temporary one unless AL_TEST_APPDATA names one, so it also never meets his running app's single-instance lock),
   opens no window, asks for no permission, does not show in the Dock and never opens the audio device: it writes the file and quits. */
const AL_SELFCHECK = !!process.env.AL_NATIVE_SELFCHECK;
/* task NB hidden checks (6 Dec): on macOS no test, check or self-check run may show a window, take focus or put an icon in the Dock on the
   user's Mac. Hidden when AL_HIDDEN=1, AL_TEST_APPDATA or AL_NATIVE_SELFCHECK is set, or when an UNPACKAGED run is driven by a test
   (Playwright starts Electron with --remote-debugging-port). Windows are made with show false, keep painting (capturePage and screenshots
   work), and show / focus / maximize / full screen do nothing. Linux (xvfb) and Windows runs are unchanged. */
const AL_HIDDEN = process.platform === 'darwin' && (process.env.AL_HIDDEN === '1' || !!process.env.AL_TEST_APPDATA || AL_SELFCHECK ||
  (!app.isPackaged && (app.commandLine.hasSwitch('remote-debugging-port') || process.argv.some(a => /^--remote-debugging-(port|pipe)/.test(a)))));
if (AL_HIDDEN) {
  try { if (app.dock) app.dock.hide(); } catch (e) { /* ignore */ }
  try { app.setActivationPolicy('accessory'); } catch (e) { /* before ready on some versions: done again in whenReady */ }
  const nop = function () {};
  for (const k of ['show', 'showInactive', 'focus', 'moveTop', 'maximize', 'setFullScreen', 'setSimpleFullScreen', 'restore']) { try { BrowserWindow.prototype[k] = nop; } catch (e) { /* ignore */ } }
  try { app.focus = nop; } catch (e) { /* ignore */ }
  app.on('browser-window-created', (e, w) => { try { if (w.isVisible()) w.hide(); } catch (err) { /* ignore */ } });
}
if (AL_SELFCHECK && !process.env.AL_TEST_APPDATA) { try { app.setPath('appData', fs.mkdtempSync(path.join(require('os').tmpdir(), 'al-selfcheck-'))); } catch (e) {} }
/* task RN (5 Dec 2026): the one app "Fortuan 4:2:1 Alpha" (desktop/rn-rename.js). Its name in the Dock and menu bar, its own settings folder
   '<appData>/Fortuan 4-2-1 Alpha', and on its first start a COPY of everything in '<appData>/AudioLab Studio' (never moved or deleted).
   Any other build (the tests' unpackaged app, AudioLab Pro) keeps the old folder. */
let RN = null; try { RN = require('./rn-rename'); } catch (e) { try { RN = require('./app/rn-rename.js'); } catch (e2) { RN = null; } }
const RN_APP = !!(RN && RN.isNewApp(app.getName()));
// the Mac takes its names from Info.plist (CFBundleName stays the file-safe productName: Electron finds its helper apps by it; the Dock and
// Finder show CFBundleDisplayName); Windows and Linux take app.name
if (RN_APP && process.platform !== 'darwin') { try { app.setName(RN.NAME); } catch (e) {} }
try { app.setPath('userData', path.join(app.getPath('appData'), RN_APP ? RN.FILE : 'AudioLab Studio')); } catch (e) {}
let rnCopy = null;
if (RN_APP && !AL_SELFCHECK) { try { rnCopy = RN.copyOld(app.getPath('appData'), app.getPath('userData')); } catch (e) { rnCopy = { copied: false, why: String(e && e.message || e) }; } }
const isNativeApp = () => !!(RN ? RN.isNativeApp(app.getName()) : /native test/i.test(app.getName() || ''));
/* task NB, the names (the user, 30 Nov 07:36): this app's releases are "AudioLab Pro Developer Release <VERSION>"; the native test
   app (productName "AudioLab Pro Native Test", tools/native-lab/make_native_test_pkg.js) is "AudioLab Pro Native Test <VERSION>".
   The Dock and menu bar keep the app's own name; the settings folder above stays the same whatever the name. */
const relName = () => { const n = app.getName() || ''; if (RN_APP) return RN.NAME; return /native/i.test(n) ? n.replace(/^AudioLab Pro/, 'Fortuan Pro') : 'Fortuan Pro Developer Release'; };   // task RN: 'Fortuan 4:2:1 Alpha'
/* task NB H31 b (the user, 2 Dec 04:57): the shown name is Fortuan; productName, bundle id, files and the settings folder keep the old name. */

const SCHEME = 'audiolab';
const HOST = 'app';
const RELEASES = 'https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/latest';
/* task RN: a web link (Releases, the repository page) goes to the new name Fortuan421 once that answers, else to the current name, which
   GitHub redirects after the rename. Checked once per run, 4 s at most. */
let rnWebRepo = null;
async function rnRepoWeb() {
  if (rnWebRepo) return rnWebRepo;
  try { const { net } = require('electron'); const ac = new AbortController(); const tm = setTimeout(() => ac.abort(), 4000);
    const r = await net.fetch('https://api.github.com/repos/Audio-lab-DAW/Fortuan421', { method: 'GET', cache: 'no-store', signal: ac.signal }); clearTimeout(tm);
    if (r.ok) { const j = await r.json().catch(() => null); if (j && /fortuan421/i.test(String(j.full_name || ''))) return (rnWebRepo = 'https://github.com/Audio-lab-DAW/Fortuan421'); }
  } catch (e) { /* not reachable: the current name */ }
  return 'https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha';
}
const rnOpen = (sub) => rnRepoWeb().then((b) => shell.openExternal(b + (sub || ''))).catch(() => shell.openExternal(RELEASES));
const isMac = process.platform === 'darwin';
const nbOs = isMac || process.platform === 'win32';   // task WNS: 421Thalamus's menu items on Windows too (the engine ships there since NB N3 W6)
const isDev = process.argv.includes('--dev');

protocol.registerSchemesAsPrivileged([
  { scheme: SCHEME, privileges: { standard: true, secure: true, supportFetchAPI: true, corsEnabled: true, stream: true } }
]);

// Audio must never be throttled when the window is hidden or covered.
app.commandLine.appendSwitch('autoplay-policy', 'no-user-gesture-required');
app.commandLine.appendSwitch('disable-renderer-backgrounding');
app.commandLine.appendSwitch('disable-background-timer-throttling');
app.commandLine.appendSwitch('disable-backgrounding-occluded-windows');
// Draw on the GPU and hand frames straight to the screen: smoother at 120–240 Hz.
app.commandLine.appendSwitch('enable-gpu-rasterization');
app.commandLine.appendSwitch('enable-zero-copy');
/* task PCU 11 (Ilja 11 Dec 04:22): the graphics renderer can be switched for a test (View menu; saved in <userData>/gpu-renderer.json, used at the
   next start). 'older' turns Skia Graphite off (Chromium's older Ganesh renderer); the 1.091 trace spent much of the GPU thread waiting on Graphite. */
const PCU_GPU_FILE = () => path.join(app.getPath('userData'), 'gpu-renderer.json');
let pcuGpu = 'default';
try { pcuGpu = JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).renderer === 'older' ? 'older' : 'default'; } catch (e) { /* none saved */ }
if (pcuGpu === 'older') app.commandLine.appendSwitch('disable-features', 'SkiaGraphite');
/* task MGL (14 Dec, benchmark B1 fix #2): on a Mac with two graphics chips (Ilja's MacBook Pro: Intel HD 630 + Radeon Pro 560) Chromium stays on
   the built-in chip, which drew 1-14 fps. Electron's force_high_performance_gpu picks the discrete chip; machines with one chip ignore it.
   View > Graphics Card > Built-in (saves battery) turns it off from the next start (saved as "card":"low" in gpu-renderer.json). */
let mglCard = 'fast';
try { mglCard = JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).card === 'low' ? 'low' : 'fast'; } catch (e) { /* none saved */ }
app.commandLine.appendSwitch(mglCard === 'low' ? 'force_low_power_gpu' : 'force_high_performance_gpu');
/* task BMA (14 Dec, B1 1.455 on Ilja's 2017 MacBook Pro: 7.1 million drawn pixels kept the Radeon Pro 555 at 80-118 % in every look, Lightest 9 fps):
   Lightest can draw the window at half resolution on a Retina Mac (1 drawn pixel per point: 4 times fewer pixels to raster and composite, text a little softer).
   Saved as "scale":1 in gpu-renderer.json, used from the next start (Chromium sets the scale once). Mac only: on Windows the same switch shrinks the window. */
let bmaScale = 0;
try { bmaScale = process.platform === 'darwin' && +JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).scale === 1 ? 1 : 0; } catch (e) { /* none saved */ }
if (bmaScale === 1) app.commandLine.appendSwitch('force-device-scale-factor', '1');
/* task RTR (15 Dec, rendering-tricks research, docs/perf/rendering-tricks-research.md #1): on old Intel/AMD Macs the ANGLE backend (Metal, the
   default, or OpenGL) can change drawing speed a lot either way. A test switch: View > Graphics Backend, saved as "angle":"gl" in gpu-renderer.json,
   used from the next start. Mac only; unset = Chromium's default (nothing changes). */
let rtrAngle = '';
try { rtrAngle = process.platform === 'darwin' && JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).angle === 'gl' ? 'gl' : ''; } catch (e) { /* none saved */ }
if (rtrAngle === 'gl') app.commandLine.appendSwitch('use-angle', 'gl');
// task SAR (Ilja, 15 Dec 2026): computer audio recording; macOS 13-14.1 need Chromium's ScreenCaptureKit loopback features (desktop/sar-capture.js)
let SAR = null; try { SAR = require('./sar-capture'); SAR.flags(app); } catch (e) { console.warn('computer audio', e && e.message); }
function rtrAngleSet(mode) {
  let o = {}; try { o = JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')) || {}; } catch (e) { o = {}; }
  if (mode === 'gl') o.angle = 'gl'; else delete o.angle;
  try { fs.mkdirSync(app.getPath('userData'), { recursive: true }); fs.writeFileSync(PCU_GPU_FILE(), JSON.stringify(o)); } catch (e) { return; }
  const r = dialog.showMessageBoxSync({ type: 'question', buttons: ['Restart now', 'Later'], defaultId: 0, message: 'Graphics backend: ' + (mode === 'gl' ? 'OpenGL (test)' : 'the default one (Metal)'), detail: 'It is used from the next start.' });
  if (r === 0) { app.relaunch(); app.quit(); }
}
function bmaScaleSave(v) {
  let o = {}; try { o = JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')) || {}; } catch (e) { o = {}; }
  if (v === 1) o.scale = 1; else delete o.scale;
  try { fs.mkdirSync(app.getPath('userData'), { recursive: true }); fs.writeFileSync(PCU_GPU_FILE(), JSON.stringify(o)); return true; } catch (e) { return false; }
}
ipcMain.handle('al:bma-scale', (e, v) => {
  if (process.platform !== 'darwin') return { ok: false, mac: false, now: 0, saved: 0 };
  if (v === 0 || v === 1) bmaScaleSave(v);
  let saved = 0; try { saved = +JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).scale === 1 ? 1 : 0; } catch (x) { saved = 0; }
  return { ok: true, mac: true, now: bmaScale, saved };
});
ipcMain.handle('al:bma-restart', () => { askQuit(() => { quitOK = true; quitting = true; try { app.relaunch(); } catch (e) { /* no restart */ } hardExitSoon(); app.quit(); }); return true; });   // the usual unsaved-changes question first
function mglCardSet(mode) {
  let o = {}; try { o = JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')) || {}; } catch (e) { o = {}; }
  o.card = mode;
  try { fs.mkdirSync(app.getPath('userData'), { recursive: true }); fs.writeFileSync(PCU_GPU_FILE(), JSON.stringify(o)); } catch (e) { return; }
  const r = dialog.showMessageBoxSync({ type: 'question', buttons: ['Restart now', 'Later'], defaultId: 0, message: 'Graphics card: ' + (mode === 'low' ? 'the built-in one (saves battery)' : 'the fast one (discrete, when the Mac has two)'), detail: 'It is used from the next start.' });
  if (r === 0) { app.relaunch(); app.quit(); }
}
function pcuGpuSet(mode) {
  try { fs.mkdirSync(app.getPath('userData'), { recursive: true }); fs.writeFileSync(PCU_GPU_FILE(), JSON.stringify(Object.assign({ renderer: mode, card: mglCard }, (() => { try { return JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).angle === 'gl'; } catch (x) { return false; } })() ? { angle: 'gl' } : {}, bmaScale === 1 || (() => { try { return +JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')).scale === 1; } catch (x) { return false; } })() ? { scale: 1 } : {}))); } catch (e) { return; }
  const r = dialog.showMessageBoxSync({ type: 'question', buttons: ['Restart now', 'Later'], defaultId: 0, message: 'Graphics renderer: ' + (mode === 'older' ? 'the older one (Ganesh)' : 'the default one (Graphite)'), detail: 'It is used from the next start.' });
  if (r === 0) { app.relaunch(); app.quit(); }
}

let win = null;
/* task MG1: the path to the native AudioLab (desktop/native-migrate.js): the manifest's optional "native" block, the centred window in the page
   (mg* in index.html), the export of projects and settings, the download, the check and the install. Missing module: nothing is offered. */
let NM = null;
try { NM = require('./native-migrate'); } catch (e) { try { NM = require('./app/native-migrate.js'); } catch (e2) { NM = null; } }   // app/: the copy sync-app.js puts there, so a build made before package.json lists the module still has it
let pendingFile = null;   // a .audiolab path waiting for the app to finish loading
let appReady = false;     // the web app's global functions exist

/* ---------- full screen on the Mac without a new desktop (task SFS 3) ----------
   Ilja (16 Dec 2026, asked several times): starting the app in full screen moved them to another desktop. macOS's own full screen ALWAYS makes a
   new Space and slides to it; SFS (PR 727: full screen after the splash) and SFS 2 (PR 747: full screen first, splash as its child) both still used
   it, so the slide only moved in time. Now the Mac app's own full screen (start-up restore, View > Toggle Full Screen, the page's full-screen button)
   is the same-desktop kind (setSimpleFullScreen): it covers the screen, hides the menu bar and Dock, and stays on the current desktop.
   The green window button is still macOS's own full screen (a new desktop); the next start then opens full screen on the current desktop. */
let sfsNormal = null;   // the main window's bounds before it went same-desktop full screen (saveState keeps these)
function macSfsOn(w) { try { return !!(isMac && w && !w.isDestroyed() && w.isSimpleFullScreen()); } catch (e) { return false; } }
function anyFull(w) { try { return !!(w && !w.isDestroyed() && (w.isFullScreen() || macSfsOn(w))); } catch (e) { return false; } }
function macSfsSet(w, on, before) {
  if (!w || w.isDestroyed()) return;
  try {
    if (on) {
      if (w.isFullScreen() || macSfsOn(w)) return;
      const nb = before || (w.isMaximized() && w._alNB) || w.getNormalBounds();   // task TFS: a zoomed window keeps the size it had before the zoom
      w._alSfsN = nb; if (w === win) sfsNormal = nb;
      w.setSimpleFullScreen(true);
    } else {
      if (!macSfsOn(w)) return;
      const nb = w._alSfsN; w.setSimpleFullScreen(false);
      if (nb) { try { w.setBounds(nb); } catch (e) { /* ignore */ } }
      w._alSfsN = null; if (w === win) sfsNormal = null;
    }
  } catch (e) { /* ignore */ }
  try { w.webContents.send('al:fullscreen', anyFull(w)); } catch (e) { /* ignore */ }
}
/* task NFS (Ilja, 20 Dec 2026: "it's still like some sort of weird windowed full screen where it goes over other applications ... make it actually
   full screen"): the same-desktop kind (SFS 3 / TFS) only covered the screen; the other apps' windows stayed on that desktop behind it.
   Full screen on the Mac is now macOS's own full screen everywhere: the window gets its own Space (like the green button, Ctrl+Cmd+F,
   Mission Control shows it as its own desktop, swipe to get back to the other windows). A window still in the old same-desktop mode is let out of it. */
function toggleFull(w) {
  if (!w || w.isDestroyed()) return;
  if (isMac && macSfsOn(w)) { macSfsSet(w, false); return; }
  try { w.setFullScreen(!w.isFullScreen()); } catch (e) { /* ignore */ }
}
/* task TFS (Ilja, 17 Dec 2026: "actual full screen ... without it going to another desktop automatically"): after SFS 3 the green window button,
   Globe+F and macOS's own View > Enter Full Screen were still macOS's full screen, which always makes a new desktop (Space) and slides to it.
   Mac windows are now made with fullscreenable:false, so macOS's own full screen can't start at all, and the green button (which then zooms)
   is turned into the same-desktop full screen: it covers the whole screen, the title bar and window buttons go, the menu bar and Dock hide,
   and it stays on the current desktop. Clicking it again / ⌃⌘F / the page's button / Esc-free leave puts the window back where it was. */
const macWinOpts = () => (isMac ? { fullscreenable: true } : {});   // task NFS: macOS's own full screen again (green button, Globe+F, View > Enter Full Screen)
const NFS_OLD_WIRE = false;   // task NFS: the TFS green-button-to-same-desktop conversion is off
function macFullWire(w) {
  if (!NFS_OLD_WIRE || !isMac || !w) return;
  w._alOwnMax = 0;
  const keep = () => { try { if (!w.isDestroyed() && !w.isMaximized() && !w.isMinimized() && !macSfsOn(w) && !w.isFullScreen()) w._alNB = w.getBounds(); } catch (e) { /* ignore */ } };
  w.on('resize', keep); w.on('move', keep); w.once('ready-to-show', keep);
  w.on('maximize', () => {   // the green button (or a title bar double-click set to Zoom): go same-desktop full screen instead of zooming
    if (Date.now() - (w._alOwnMax || 0) < 2000 || macSfsOn(w)) return;
    const nb = w._alNB;
    setImmediate(() => { try { if (!w.isDestroyed() && !macSfsOn(w)) macSfsSet(w, true, nb); } catch (e) { /* ignore */ } });
  });
}
function ownMaximize(w) { try { w._alOwnMax = Date.now(); w.maximize(); } catch (e) { /* ignore */ } }

/* ---------- window state ---------- */
const stateFile = () => path.join(app.getPath('userData'), 'window-state.json');
function loadState() {
  try { return JSON.parse(fs.readFileSync(stateFile(), 'utf8')); } catch (e) { return {}; }
}
function saveState() {
  if (!win || win.isDestroyed()) return;
  try {
    const sfs = macSfsOn(win);
    const b = (sfs && sfsNormal) ? sfsNormal : win.getNormalBounds();   // task SFS 3: in the Mac's same-desktop full screen the window's own bounds are the whole screen; keep the size it had before
    fs.writeFileSync(stateFile(), JSON.stringify({ ...b, max: win.isMaximized(), full: win.isFullScreen() || sfs, v120: 1 }));
  } catch (e) { /* ignore */ }
}

/* ---------- local scheme with isolation headers ---------- */
const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.json': 'application/json', '.png': 'image/png', '.svg': 'image/svg+xml', '.wasm': 'application/wasm', '.woff2': 'font/woff2' };
/* ---------- the AudioLab program can be newer than this app ----------
   The whole DAW is one file (index.html). The app carries a copy, and can download a newer one into the user-data folder and run that instead,
   so updating never needs a new download-and-replace. A new app is only needed when the manifest says so (minShell). */
const cmpV = (a, b) => { const x = String(a).split('.').map(Number), y = String(b).split('.').map(Number); for (let i = 0; i < 3; i++) { const d = (x[i] || 0) - (y[i] || 0); if (d) return d > 0 ? 1 : -1; } return 0; };
const upDir = () => path.join(app.getPath('userData'), 'app-update');
const upMeta = () => path.join(upDir(), 'meta.json');
const upIndex = () => path.join(upDir(), 'index.html');
let liveIndex = null;                 // the downloaded index.html in use, or null = the copy inside the app
let liveVer = null;                   // version of the program that is running
let upState = {};                     // { version, sha256, ok, bad }
function readMeta() { try { return JSON.parse(fs.readFileSync(upMeta(), 'utf8')); } catch (e) { return {}; } }
function writeMeta(m) { try { fs.mkdirSync(upDir(), { recursive: true }); fs.writeFileSync(upMeta(), JSON.stringify(m)); } catch (e) { /* ignore */ } }
function pickContent() {
  liveIndex = null; liveVer = app.getVersion(); upState = readMeta();
  const m = upState;
  if (m.version && !m.reverted && fs.existsSync(upIndex()) && cmpV(m.version, app.getVersion()) > 0) { liveIndex = upIndex(); liveVer = m.version; }
  else if (m.version && cmpV(m.version, app.getVersion()) <= 0) { try { fs.rmSync(upDir(), { recursive: true, force: true }); } catch (e) { /* ignore */ } upState = {}; }   // the app itself is newer now
}
/* ---------- Load from folder (developer setting, live fix 29 Nov 2026) ----------
   When on, the app serves every file from a folder on disk (a clone of the repository) instead of its own copy or a downloaded update,
   and reloads its windows by itself when index.html in that folder changes. Saved in dev-folder.json in the user-data folder;
   AL_DEV_FOLDER=<path> turns it on for one run without saving. */
const lfFile = () => path.join(app.getPath('userData'), 'dev-folder.json');
let lfCfg = { on: false, dir: '' };
let lfWatch = null, lfTimer = null;
function lfRead() { try { lfCfg = Object.assign({ on: false, dir: '' }, JSON.parse(fs.readFileSync(lfFile(), 'utf8'))); } catch (e) { lfCfg = { on: false, dir: '' }; } if (process.env.AL_DEV_FOLDER) lfCfg = { on: true, dir: path.resolve(process.env.AL_DEV_FOLDER), env: true }; }
function lfSave() { try { fs.writeFileSync(lfFile(), JSON.stringify({ on: !!lfCfg.on, dir: lfCfg.dir || '' })); } catch (e) { /* ignore */ } }
function lfDir() { return lfCfg.on && lfCfg.dir && fs.existsSync(path.join(lfCfg.dir, 'index.html')) ? lfCfg.dir : null; }
function lfReloadAll() { for (const w of BrowserWindow.getAllWindows()) { try { if (!w.isDestroyed()) w.webContents.reloadIgnoringCache(); } catch (e) { /* ignore */ } } }
function lfStartWatch() {
  if (lfWatch) { try { lfWatch.close(); } catch (e) { /* ignore */ } lfWatch = null; }
  const d = lfDir(); if (!d) return;
  try {
    lfWatch = fs.watch(d, (ev, name) => {
      if (name && name !== 'index.html') return;
      clearTimeout(lfTimer);
      lfTimer = setTimeout(() => { if (fs.existsSync(path.join(d, 'index.html'))) lfReloadAll(); }, 300);   // editors write in several steps: wait until it settles
    });
  } catch (e) { lfWatch = null; }
}
const lfStatus = () => ({ on: !!lfCfg.on, dir: lfCfg.dir || '', active: !!lfDir(), env: !!lfCfg.env });
ipcMain.handle('al:dev-folder-get', () => lfStatus());
ipcMain.handle('al:dev-folder-set', async (e, o) => {
  o = o || {};
  if (lfCfg.env) return lfStatus();   // set by AL_DEV_FOLDER for this run
  if (o.choose || (o.on && !lfCfg.dir)) {
    const w = BrowserWindow.fromWebContents(e.sender);
    const r = await dialog.showOpenDialog(w, { title: 'Load Fortuan from folder', message: 'Pick the folder that holds index.html', defaultPath: lfCfg.dir || undefined, properties: ['openDirectory'] });
    if (r.canceled || !r.filePaths[0]) return lfStatus();
    if (!fs.existsSync(path.join(r.filePaths[0], 'index.html'))) { dialog.showMessageBox(w, { type: 'warning', message: 'No index.html in that folder', detail: r.filePaths[0] }); return lfStatus(); }
    lfCfg.dir = r.filePaths[0];
  }
  if ('on' in o) lfCfg.on = !!o.on;
  const was = !!lfWatch; lfSave(); lfStartWatch();
  if (o.reload !== false && (was || lfWatch || 'on' in o || o.choose)) setTimeout(lfReloadAll, 150);   // show the chosen copy at once
  return lfStatus();
});

function registerScheme() {
  const root0 = path.join(__dirname, 'app');
  protocol.handle(SCHEME, async (req) => {
    try {
      const u = new URL(req.url);
      const lfD = lfDir(), root = lfD || root0;   // Load from folder: every file from the chosen folder
      let p = decodeURIComponent(u.pathname);
      if (p === '/' || p === '') p = '/index.html';
      let file = path.normalize(path.join(root, p));
      if (p.startsWith('/app-icons/')) { file = path.normalize(path.join(ICON_DIR, p.slice(11))); if (!file.startsWith(ICON_DIR + path.sep)) return new Response('Forbidden', { status: 403 }); }   // the icon picker's pictures (v0.203)
      else if (!file.startsWith(root)) return new Response('Forbidden', { status: 403 });
      if (p === '/index.html' && liveIndex && !lfD) file = liveIndex;
      const data = await fs.promises.readFile(file);
      return new Response(data, {
        status: 200,
        headers: {
          'Content-Type': MIME[path.extname(file).toLowerCase()] || 'application/octet-stream',
          'Cross-Origin-Opener-Policy': 'same-origin',
          'Cross-Origin-Embedder-Policy': 'require-corp',
          'Cross-Origin-Resource-Policy': 'same-origin',
          'Cache-Control': 'no-store'
        }
      });
    } catch (e) {
      return new Response('Not found', { status: 404 });
    }
  });
}

/* ---------- app icon: G3 Earth and Moon by default (task IC14; J3 Dipole Field from IC4, Ocean Yellow before), any picker icon by choice (v0.203) ----------
   The choice lives in app-icon.json in the user-data folder. macOS: the Dock icon while the app runs (Finder and Launchpad keep the
   bundle icon, which cannot change without breaking the app's signature). Windows: every window and the taskbar, plus the Start menu
   and desktop shortcuts (an .ico written to the user-data folder). */
const ICON_DIR = path.join(__dirname, 'icon-assets', 'picker');
let iconList = null;
function readIcons() {
  if (iconList) return iconList;
  try { iconList = JSON.parse(fs.readFileSync(path.join(ICON_DIR, 'icons.json'), 'utf8')); } catch (e) { iconList = { default: IC4_ICON.def, groups: [] }; }
  return iconList;
}
// IC4_ICON (task IC4, 27 Nov 2026): the default became J3 "Dipole Field". A choice saved before IC4 carries no version; if it is the
// old default (Ocean Yellow) it meant "the default", so it now gives J3. Choices saved from IC4 on carry v: 2 and are kept as they are.
// IC14 (28 Nov 2026): the default is G3 "Earth and Moon" (icons.json default). A user who picked J3 by hand keeps it (saved with v: 2).
// task RN (5 Dec 2026): the default is the Fortuan 4:2:1 icon (docs/brand/fortuan-app-icon.png). A choice saved before RN (v below 3, e.g.
// copied from AudioLab Pro's settings folder) gives the Fortuan icon; choices made from RN on are saved with v: 3 and kept.
const IC4_ICON = { def: 'fortuan' };
function icDef() { return readIcons().default || IC4_ICON.def; }
// IC14: icons the user removed from the picker (round 5) are listed under 'hidden': not shown, but a user who has one chosen keeps it.
function findIcon(id) { const L = readIcons(); for (const g of L.groups || []) for (const ic of g.icons || []) if (ic.id === id) return ic; for (const ic of L.hidden || []) if (ic.id === id) return ic; return null; }
function icHidden(id) { return (readIcons().hidden || []).some((ic) => ic.id === id); }
const iconPrefFile = () => path.join(app.getPath('userData'), 'app-icon.json');
function savedIcon() {
  try { const j = JSON.parse(fs.readFileSync(iconPrefFile(), 'utf8')), id = j.id; if ((+j.v || 0) < 3) return icDef(); if (findIcon(id)) return id; } catch (e) { /* none saved */ }
  return icDef();
}
let curIcon = null;
// The picker pictures are 512 px with the Apple margin (50 px). macOS wants the margin; Windows wants the tile edge to edge.
function iconImage(id, full) {
  const def = id === icDef();
  if (def && isMac) { const im = nativeImage.createFromPath(path.join(__dirname, 'dock-icon.png')); if (!im.isEmpty()) return im; }
  const ic = findIcon(id); if (!ic) return null;
  let im = nativeImage.createFromPath(path.join(ICON_DIR, ic.file));
  if (im.isEmpty()) return null;
  if (full) { const s = im.getSize(), m = Math.round(s.width * 50 / 512); im = im.crop({ x: m, y: m, width: s.width - 2 * m, height: s.height - 2 * m }); }
  return im;
}
// Off the Mac the default's picture is the program's own icon.ico (the W7 shortcut icon, v0.219), not the picker picture.
function defaultIcon() {
  for (const f of [path.join(process.resourcesPath || '', 'icon.ico'), path.join(__dirname, 'build', 'icon.ico')]) {
    try { if (fs.existsSync(f)) { const im = nativeImage.createFromPath(f); if (!im.isEmpty()) return im; } } catch (e) { /* try the next */ }
  }
  // Linux cannot read an .ico: the Dock picture without its Apple margin (100 of 1024 px).
  try { let im = nativeImage.createFromPath(path.join(__dirname, 'dock-icon.png')); if (!im.isEmpty()) { const s = im.getSize(), m = Math.round(s.width * 100 / 1024); return im.crop({ x: m, y: m, width: s.width - 2 * m, height: s.height - 2 * m }); } } catch (e) { /* fall through */ }
  return null;
}
// True on macOS 26 or later (Darwin 25+) when the app bundle holds the compiled Icon Composer icon.
function macBundleIcon() {
  try { return isMac && parseInt(require('os').release(), 10) >= 25 && fs.existsSync(path.join(process.resourcesPath || '', 'Assets.car')); } catch (e) { return false; }
}
function winIcon() { if (isMac || !curIcon || curIcon === icDef()) return null; return icoImage(curIcon) || iconImage(curIcon, true); }
// Windows: a picker choice as a multi-size .ico (its own small pictures at 16, 32 and 48 px, task IC4), so the title bar and the
// taskbar show the small versions drawn for those sizes instead of the 512 px picture shrunk. Written once per icon in user data.
function icoFor(id) {
  try {
    const im = iconImage(id, true); if (!im) return null;
    const f = path.join(app.getPath('userData'), 'app-icon-' + id + '.ico');
    if (!fs.existsSync(f)) fs.writeFileSync(f, makeIco(im, findIcon(id)));
    return f;
  } catch (e) { return null; }
}
function icoImage(id) {
  if (process.platform !== 'win32') return null;
  try { const f = icoFor(id); if (!f) return null; const im = nativeImage.createFromPath(f); return im.isEmpty() ? null : im; } catch (e) { return null; }
}
/* task DIC (14 Dec 2026): after an install or update (new version, or the app moved), touch the .app once so Finder, Launchpad and the Dock read
   its icon and name again instead of a cached older picture of the same bundle id. The Dock icon of the running app is set below anyway. */
function macIconRefresh() {
  if (!isMac || !app.isPackaged) return;
  try {
    const bundle = path.resolve(process.execPath, '..', '..', '..');
    if (!/\.app$/i.test(bundle)) return;
    const f = path.join(app.getPath('userData'), 'icon-refresh.json'), key = app.getVersion() + '|' + bundle;
    let last = ''; try { last = JSON.parse(fs.readFileSync(f, 'utf8')).key; } catch (e) { /* first run */ }
    if (last === key) return;
    const now = new Date(); fs.utimesSync(bundle, now, now);
    /* task ICG (15 Dec 2026): a Dock/Launchpad icon that shows noise or an old picture is the system's icon cache (Icon Services), not the file.
       Register the bundle again and drop this user's icon cache once per version; the agent rebuilds it, the Dock redraws. No password needed. */
    const { execFile } = require('child_process'), lsr = '/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister';
    execFile(lsr, ['-f', bundle], { timeout: 20000 }, () => {
      execFile('/usr/bin/getconf', ['DARWIN_USER_CACHE_DIR'], { timeout: 5000 }, (e, out) => {
        try { const d = String(out || '').trim(); if (!e && d) { fs.rmSync(path.join(d, 'com.apple.iconservices'), { recursive: true, force: true }); fs.rmSync(path.join(d, 'com.apple.iconservices.store'), { recursive: true, force: true }); } } catch (x) { /* a nicety */ }
        execFile('/usr/bin/killall', ['iconservicesagent'], () => execFile('/usr/bin/killall', ['Dock'], () => {}));
      });
    });
    fs.mkdirSync(path.dirname(f), { recursive: true }); fs.writeFileSync(f, JSON.stringify({ key }));
  } catch (e) { /* a nicety */ }
}
function applyIcon(id, startup) {
  curIcon = id;
  try {
    if (isMac) {
      if (!app.dock) return;
      // macOS 26 and later with the Icon Composer icon in the bundle (Assets.car, task IC1): the Dock draws the app's own icon, which is
      // blue in every icon style. A picture set here is a flat bitmap the system may treat on its own, so the default sets none:
      // nothing at the start, and null (back to the bundle icon) when coming back from another icon.
      if (id === icDef() && macBundleIcon()) {
        if (!startup) { try { app.dock.setIcon(null); } catch (e) { const im = iconImage(id, false); if (im) app.dock.setIcon(im); } }
        return;
      }
      const im = iconImage(id, false); if (im) app.dock.setIcon(im);
      return;
    }
    // Windows and Linux: the default is the program's own icon (from icon.ico), so at start nothing needs doing.
    if (startup && id === icDef()) return;
    const im = (id === icDef() && defaultIcon()) || icoImage(id) || iconImage(id, true);
    if (im) for (const w of BrowserWindow.getAllWindows()) { try { w.setIcon(im); } catch (e) { /* ignore */ } }
  } catch (e) { /* the icon is a nicety, never a reason to fail */ }
}
// A PNG-in-ICO file (Windows Vista and later read these): 256, 48, 32 and 16 px. The icon's own small pictures (icons.json 'small',
// task IC4) are used at 16, 32 and 48 px when it has them; otherwise the big picture is shrunk.
function smallPng(ic, n) {
  try { const f = ic && ic.small && ic.small[String(n)]; if (!f) return null; const im = nativeImage.createFromPath(path.join(ICON_DIR, f)); const s = im.getSize(); return !im.isEmpty() && s.width === n ? im.toPNG() : null; } catch (e) { return null; }
}
function makeIco(im, ic) {
  const pngs = [256, 48, 32, 16].map((n) => ({ n, b: smallPng(ic, n) || im.resize({ width: n, height: n, quality: 'best' }).toPNG() }));
  const head = Buffer.alloc(6 + 16 * pngs.length);
  head.writeUInt16LE(0, 0); head.writeUInt16LE(1, 2); head.writeUInt16LE(pngs.length, 4);
  let off = head.length;
  pngs.forEach((p, i) => { const o = 6 + 16 * i; head.writeUInt8(p.n >= 256 ? 0 : p.n, o); head.writeUInt8(p.n >= 256 ? 0 : p.n, o + 1); head.writeUInt8(0, o + 2); head.writeUInt8(0, o + 3); head.writeUInt16LE(1, o + 4); head.writeUInt16LE(32, o + 6); head.writeUInt32LE(p.b.length, o + 8); head.writeUInt32LE(off, o + 12); off += p.b.length; });
  return Buffer.concat([head, ...pngs.map((p) => p.b)]);
}
// Only the shortcuts the installer made for this very program are touched, and only their icon.
function updateShortcuts(id) {
  if (process.platform !== 'win32' || !app.isPackaged) return;
  try {
    const def = id === icDef();
    const ud = app.getPath('userData');
    let ico = process.execPath;
    if (!def) {
      ico = icoFor(id); if (!ico) return;   // a new name per icon, so Windows does not show a cached picture
    }
    for (const f of fs.readdirSync(ud)) if (/^app-icon-.*\.ico$/.test(f) && path.join(ud, f) !== ico) { try { fs.unlinkSync(path.join(ud, f)); } catch (e) { /* ignore */ } }
    const lnk = RN_APP ? RN.FILE + '.lnk' : 'AudioLab Pro.lnk';   // task RN: the installer's shortcuts are 'Fortuan 4-2-1 Alpha'
    const links = [path.join(app.getPath('appData'), 'Microsoft', 'Windows', 'Start Menu', 'Programs', lnk), path.join(app.getPath('desktop'), lnk)];
    for (const l of links) {
      if (!fs.existsSync(l)) continue;
      let sc; try { sc = shell.readShortcutLink(l); } catch (e) { continue; }
      if (!sc || String(sc.target || '').toLowerCase() !== process.execPath.toLowerCase()) continue;
      if (String(sc.icon || '').toLowerCase() === ico.toLowerCase()) continue;
      shell.writeShortcutLink(l, 'update', { icon: ico, iconIndex: 0 });
    }
  } catch (e) { /* shortcuts keep their icon */ }
}
ipcMain.handle('al:app-icons', () => {
  const L = readIcons(), cur = curIcon || savedIcon();
  const groups = (L.groups || []).map((g) => ({ key: g.key, name: g.name, icons: (g.icons || []).map((ic) => ({ id: ic.id, name: ic.name, file: ic.file })) }));
  // IC14: a removed icon still in use is shown on its own, so the picker marks it and the user can go back to it
  if (icHidden(cur)) { const ic = findIcon(cur); groups.push({ key: 'kept', name: 'Your icon', icons: [{ id: ic.id, name: ic.name, file: ic.file }] }); }
  return { default: icDef(), current: cur, base: `${SCHEME}://${HOST}/app-icons/`, platform: process.platform, groups };
});
ipcMain.handle('al:set-app-icon', (e, id) => {
  id = String(id || '');
  if (!findIcon(id)) return { ok: false, current: curIcon || savedIcon() };
  try { fs.writeFileSync(iconPrefFile(), JSON.stringify({ id, v: 3 })); } catch (x) { /* still applied for this run */ }
  applyIcon(id, false);
  setTimeout(() => updateShortcuts(id), 50);
  return { ok: true, current: id };
});

/* ---------- permissions: audio devices, MIDI, files ---------- */
// 'display-capture' (task SAR): computer audio; desktop/sar-capture.js answers only the page's own armed request, every other one is refused
const ALLOWED = new Set(['media', 'audioCapture', 'display-capture', 'speaker-selection', 'midi', 'midiSysex', 'fileSystem', 'clipboard-read', 'clipboard-sanitized-write', 'fullscreen', 'window-management', 'persistent-storage', 'storage-access', 'unlimited-storage']);
function setupPermissions() {
  const ses = session.defaultSession;
  ses.setPermissionRequestHandler((wc, permission, cb) => cb(ALLOWED.has(permission)));
  ses.setPermissionCheckHandler((wc, permission) => ALLOWED.has(permission));
  // Let device APIs (MIDI, HID, serial) through if the app ever asks.
  if (ses.setDevicePermissionHandler) ses.setDevicePermissionHandler(() => true);
}

/* ---------- main window ---------- */
// task WNL (Ilja, 13 Dec: "still not fully full screen, I want windowless"): on Windows the main window has no title bar and no
// menu bar. The page's own top row is the drag area; the minimize/maximize/close buttons float over its right end in the
// page's colours (the window controls overlay; preload.js keeps the row's buttons clear of them and sends the colours and the
// row height). Windows snapping, double-click to maximize and the right-click window menu stay. Full screen hides the buttons
// too, so nothing of the window shows. A tap of Alt opens the app menu. AL_WNL=0 brings the old title bar back.
const WNL = (process.platform === 'win32' && process.env.AL_WNL !== '0') || process.env.AL_WNL === '1';   // AL_WNL=1: the same on Linux (tests)
function wnlBar(o) {
  if (!WNL || !win || win.isDestroyed() || !o) return;
  const zf = (() => { try { return win.webContents.getZoomFactor() || 1; } catch (e) { return 1; } })();
  const ok = (c) => typeof c === 'string' && /^(#[0-9a-f]{3,8}|rgba?\([0-9., %]+\))$/i.test(c.trim());
  const bg = ok(o.bg) && !/rgba\([^)]*,\s*0\)$/.test(o.bg) ? o.bg.trim() : '#0c0e10';
  const h = Math.max(24, Math.min(64, Math.round((+o.h || 27) * zf)));
  try { win.setTitleBarOverlay({ color: bg, symbolColor: ok(o.fg) ? o.fg.trim() : '#ececf1', height: h }); } catch (e) { /* ignore */ }
}
ipcMain.on('al:spl-on', (e) => { e.returnValue = !!(SPLW && (SPLW.on() || SPLW.isHeld()) && win && !win.isDestroyed() && e.sender === win.webContents); });   // task SPW: the page skips its own start splash
ipcMain.on('al:spl-status', (e, t) => { if (SPLW && win && !win.isDestroyed() && e.sender === win.webContents) SPLW.status(t); });   // task SPW: the page's start steps
ipcMain.on('al:spl-done', (e) => { if (SPLW && (SPLW.on() || SPLW.isHeld()) && !AL_HIDDEN && win && !win.isDestroyed() && e.sender === win.webContents) SPLW.done(win); });
ipcMain.on('al:wnl-on', (e) => { e.returnValue = !!(WNL && win && !win.isDestroyed() && e.sender === win.webContents); });
ipcMain.on('al:wnl-bar', (e, o) => { if (win && !win.isDestroyed() && e.sender === win.webContents) wnlBar(o); });
ipcMain.on('al:wnl-menu', (e) => {
  if (!WNL || !win || win.isDestroyed() || e.sender !== win.webContents) return;
  const m = Menu.getApplicationMenu(); if (m) m.popup({ window: win, x: 8, y: 26 });
});
function createWindow() {
  const st = loadState();
  // First start (or a window saved before v0.120): open at about 80% of the screen, centred.
  const wa = screen.getPrimaryDisplay().workAreaSize;
  const fresh = !st.v120;
  // task WFS (Ilja, 15 Dec 2026: the Settings button at the left of the transport bar was cut off on the MacBook Pro): a saved window bigger than
  // the screen (or left over from another display) pushed the page's left edge off the screen. The window is always put back inside the work area it opens on.
  let wx = fresh ? undefined : st.x, wy = fresh ? undefined : st.y, ww = fresh ? Math.round(wa.width * 0.8) : (st.width || Math.round(wa.width * 0.8)), wh = fresh ? Math.round(wa.height * 0.8) : (st.height || Math.round(wa.height * 0.8));
  let wfsCenter = fresh;
  try {
    if (!fresh) {
      const wr = (typeof wx === 'number' && typeof wy === 'number') ? screen.getDisplayMatching({ x: wx, y: wy, width: ww, height: wh }).workArea : screen.getPrimaryDisplay().workArea;
      ww = Math.min(ww, wr.width); wh = Math.min(wh, wr.height);
      if (typeof wx !== 'number' || typeof wy !== 'number' || wx < wr.x || wy < wr.y || wx + ww > wr.x + wr.width || wy + wh > wr.y + wr.height) {
        wx = Math.min(Math.max(typeof wx === 'number' ? wx : wr.x, wr.x), wr.x + wr.width - ww); wy = Math.min(Math.max(typeof wy === 'number' ? wy : wr.y, wr.y), wr.y + wr.height - wh);
      }
    }
  } catch (e) { wfsCenter = true; wx = undefined; wy = undefined; }
  win = new BrowserWindow({
    width: ww,
    height: wh,
    x: wx,
    y: wy,
    center: wfsCenter,
    minWidth: 900,
    minHeight: 560,
    backgroundColor: '#0c0e14',
    title: (!app.isPackaged && !RN_APP) ? 'Fortuan 4:2:1 (' + (app.getVersion() || '').replace(/\.0$/, '') + ') dev' : relName() + ' ' + (app.getVersion() || '').replace(/\.0$/, ''),   // task NB hidden checks: an unpackaged run says 'dev'
    ...(winIcon() ? { icon: winIcon() } : {}),
    show: false,
    paintWhenInitiallyHidden: true,
    autoHideMenuBar: false,
    ...macWinOpts(),   // task TFS: no macOS full screen (new desktop) on the Mac, see macFullWire
    ...(WNL ? { titleBarStyle: 'hidden', titleBarOverlay: { color: '#0c0e10', symbolColor: '#ececf1', height: 27 } } : {}),   // task WNL: no title bar on Windows
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      backgroundThrottling: false,
      spellcheck: false
    }
  });
  macFullWire(win);   // task TFS
  if (st.max) { if (isMac) ownMaximize(win); else win.maximize(); }
  // task NFS: a window saved in full screen opens in macOS's own full screen (its own Space) on the Mac. It goes full screen once it is on screen:
  // after the splash is gone (so the splash never stays behind on the old desktop), or right when shown if there is no splash.
  const nfsStart = !!(isMac && st.full && !AL_HIDDEN);
  if (st.full && !isMac) win.setFullScreen(true);
  const nfsGo = () => { try { if (win && !win.isDestroyed() && !win.isFullScreen()) { if (!win.isVisible()) win.show(); win.setFullScreen(true); } } catch (e) { /* ignore */ } };
  if (nfsStart && SPLW && (SPLW.on() || SPLW.isHeld())) SPLW.afterClose(() => setTimeout(nfsGo, 50));
  win.once('ready-to-show', () => { if (AL_HIDDEN) return; if (SPLW && SPLW.on()) { SPLW.behind(win); } else { win.show(); if (nfsStart) setTimeout(nfsGo, 50); } });   // task SPB: with the splash up, the main window opens under it (not focused) and the page draws behind the card   // task NB hidden checks; task SPW: with the splash window up, the main window shows when the page is ready
  if (SPLW && (SPLW.on() || SPLW.isHeld())) {   // task SPW: say what is loading; show the main window when the page is ready (at the latest after 25 s)
    const w0 = win;
    win.webContents.once('did-start-loading', () => SPLW.status('Loading the interface'));
    win.webContents.once('dom-ready', () => SPLW.status('Loading devices and sounds'));
    setTimeout(() => { if (w0 && !w0.isDestroyed() && !AL_HIDDEN) SPLW.done(w0); }, 25000);
  }
  // task WNS 2 (Ilja, 13 Dec): real full screen on Windows and Linux: the menu bar (File, Edit, View...) hides in full screen,
  // both the window's own (F11, View > Toggle Full Screen) and the page's full-screen button; it comes back on leaving
  for (const ev of ['enter-full-screen', 'leave-full-screen']) win.on(ev, () => { try { if (win && !win.isDestroyed()) win.webContents.send('al:fullscreen', anyFull(win)); } catch (e) { /* ignore */ } });   // task SFS 3: the page's full-screen button follows
  if (WNL) { try { win.setMenuBarVisibility(false); } catch (e) { /* ignore */ } }   // task WNL: never a menu bar; Alt opens the menu
  if (!isMac && !WNL) {
    const fsMenu = (full) => { try { if (win && !win.isDestroyed()) { win.setAutoHideMenuBar(full); win.setMenuBarVisibility(!full); } } catch (e) { /* ignore */ } };
    for (const ev of ['enter-full-screen', 'enter-html-full-screen']) win.on(ev, () => fsMenu(true));
    for (const ev of ['leave-full-screen', 'leave-html-full-screen']) win.on(ev, () => fsMenu(!!(win && !win.isDestroyed() && win.isFullScreen())));
    if (st.full) fsMenu(true);
  }
  win.on('close', (e) => {
    saveState();
    if (quitOK || !appReady) return;
    e.preventDefault();
    askQuit(() => { quitOK = true; if (quitting) app.quit(); else if (win) win.close(); });
  });
  win.on('closed', () => { win = null; appReady = false; if (!quitting) quitOK = false; });

  // Links open in the real browser, never inside the DAW window.
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:/i.test(url)) shell.openExternal(url);
    return { action: 'deny' };
  });
  win.webContents.on('will-navigate', (e, url) => {
    if (!url.startsWith(SCHEME + '://')) { e.preventDefault(); if (/^https?:/i.test(url)) shell.openExternal(url); }
  });

  win.webContents.on('did-finish-load', () => waitForApp());
  win.loadURL(`${SCHEME}://${HOST}/index.html`);
  if (isDev) win.webContents.openDevTools({ mode: 'detach' });
}

// The web app defines its functions in one big script; wait until it is ready.
function waitForApp(tries = 0) {
  if (!win || win.isDestroyed()) return;
  win.webContents.executeJavaScript("!!(window.audiolabHost&&window.audiolabHost.ready())", true)
    .then((ok) => {
      if (ok) { appReady = true; if (SPLW && SPLW.on() && !AL_HIDDEN) { const w1 = win; setTimeout(() => { if (w1 && !w1.isDestroyed() && SPLW.on()) SPLW.done(w1); }, 8000); } if (liveIndex && !lfDir() && !upState.ok) { upState.ok = true; writeMeta(upState); } updVerify(); flushPending(); rnNote(); }   // task SPW: the page says when its start steps are done (al:spl-done); 8 s after ready at most
      else if (tries < 80) { if (tries === 6 && SPLW) SPLW.status('Opening your songs'); setTimeout(() => waitForApp(tries + 1), 250); }
      else revertContent();
    })
    .catch(() => { if (tries < 80) setTimeout(() => waitForApp(tries + 1), 250); else revertContent(); });
}
// A downloaded version that never starts must not lock the user out: go back to the copy inside the app.
function revertContent() {
  if (!liveIndex || lfDir() || upState.ok) return;   // never blame a download for the folder's copy
  const bad = upState.version;
  upState = { version: bad, reverted: true }; writeMeta(upState); liveIndex = null; liveVer = app.getVersion();
  if (win && !win.isDestroyed()) { win.reload(); dialog.showMessageBox(win, { type: 'warning', message: `Version ${bad} did not start`, detail: `Fortuan went back to version ${app.getVersion()}. Nothing was lost. The update will be offered again when a newer one is published.` }); }
}

/* ---------- opening .audiolab files ---------- */
function findAudiolabArg(argv) {
  return argv.find((a) => /\.(421|audiolab|dawproject)$/i.test(a) && fs.existsSync(a));   // task FT-F32d: a DAWproject opens through the import   // task PF: .421 songs and old .audiolab projects
}
// task PF (H37) P0: the page reads the file in ranges through desktop/pf-files.js (al:file-stat, al:file-read); an older page gets base64 as before
let pfFiles = null; try { pfFiles = require('./pf-files'); } catch (e) { console.warn('pf-files', e); }
function openFileInApp(file) {
  try { if (/\.(421|audiolab)$/i.test(String(file))) app.addRecentDocument(file); } catch (_) {}   // task PF P6: Open Recent (macOS) and the jump list (Windows)
  if (!win || win.isDestroyed() || !appReady) { pendingFile = file; return; }
  if (pfFiles) {
    if (/\.dawproject$/i.test(String(file))) pfFiles.grant(file);   // task FT-F32d: read once for the import, not kept
    else if (pfFiles.grantSaved) pfFiles.grantSaved(file); else pfFiles.grant(file);   // P1: kept across restarts, so Save can write the song again
    const w = win;
    w.webContents.executeJavaScript('!!(window.audiolabHost&&window.audiolabHost.openPath&&window.audiolabDesktop&&window.audiolabDesktop.files)', true)
      .then((has) => has ? w.webContents.executeJavaScript(`window.audiolabHost.openPath(${JSON.stringify(file)},${JSON.stringify(path.basename(file))})`, true) : openFileB64(file))
      .catch((e) => dialog.showErrorBox('Could not open project', String(e)));
    if (w.isMinimized()) w.restore();
    w.focus();
    return;
  }
  openFileB64(file);
}
function openFileB64(file) {
  try {
    const b64 = fs.readFileSync(file).toString('base64');
    const name = JSON.stringify(path.basename(file));
    const js = `(async()=>{const b=atob("${b64}"),u=new Uint8Array(b.length);for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);await window.audiolabHost.open(${name},u)})()`;
    win.webContents.executeJavaScript(js, true).catch((e) => dialog.showErrorBox('Could not open project', String(e)));
    if (win.isMinimized()) win.restore();
    win.focus();
  } catch (e) {
    dialog.showErrorBox('Could not open project', String(e));
  }
}
function flushPending() {
  if (pendingFile) { const f = pendingFile; pendingFile = null; openFileInApp(f); }
}
app.on('open-file', (e, file) => { e.preventDefault(); openFileInApp(file); });   // macOS

/* ---------- menu ---------- */
// task RN: the note after the first start's copy of the old settings, shown once (the page's rnCopiedNote; a system dialog for an old page)
function rnNote() {
  try {
    if (!RN_APP || !RN.noteDue(app.getPath('userData')) || !win || win.isDestroyed()) return;
    setTimeout(() => {
      if (!win || win.isDestroyed()) return;
      win.webContents.executeJavaScript(`!!(window.rnCopiedNote&&window.rnCopiedNote(${JSON.stringify(RN.NOTE)}))`, true)
        .then((ok) => { if (!ok) dialog.showMessageBox(win, { type: 'info', message: RN.NOTE + '.', detail: 'Projects, presets, themes, MIDI and Push settings, track controls and the Assistant come along. AudioLab Pro keeps its own copy.' }); RN.noteDone(app.getPath('userData')); })
        .catch(() => {});
    }, 2500);
  } catch (e) { /* a note only */ }
}
ipcMain.handle('al:rn-info', () => ({ app: RN_APP, name: RN_APP ? RN.NAME : relName(), copy: rnCopy, userData: app.getPath('userData') }));
function runInApp(code) {
  if (win && !win.isDestroyed()) win.webContents.executeJavaScript(code, true).catch(() => {});
}
// task MG1: "Install the native AudioLab…" opens the page's centred window; once installed, "Open the native AudioLab"
function mgMenu() {
  let st = null; try { st = NM && NM.status(); } catch (e) { st = null; }
  if (!st || !st.offer) return [];
  if (st.installed && cmpV(st.installed.version, st.offer.version) >= 0) return [{ label: 'Open the native Fortuan', click: () => runInApp("window.audiolabHost&&window.audiolabHost.mgOpen&&window.audiolabHost.mgOpen(true)") }];
  return [{ label: 'Install the native Fortuan…', click: () => runInApp("window.audiolabHost&&window.audiolabHost.mgOpen&&window.audiolabHost.mgOpen(true)") }];
}
function buildMenu() {
  const tpl = [
    ...(isMac ? [{
      label: 'Fortuan',
      submenu: [
        { role: 'about' },
        { label: 'Check for Updates…', click: () => checkUpdates(true) },
        ...mgMenu(),
        { type: 'separator' },
        { role: 'services' },
        { type: 'separator' },
        { role: 'hide' }, { role: 'hideOthers' }, { role: 'unhide' },
        { type: 'separator' },
        { role: 'quit' }
      ]
    }] : []),
    {
      label: 'File',
      submenu: [
        { label: 'Open Song…', accelerator: 'CmdOrCtrl+O', click: () => runInApp('window.audiolabHost&&window.audiolabHost.openDialog()') },
        ...(isMac ? [{ role: 'recentDocuments', submenu: [{ role: 'clearRecentDocuments' }] }] : []),   // task PF P6: Open Recent
        { type: 'separator' },
        // task PF P6: Save, Save As and Save a Copy run the page's own save (the page keeps handling the keys: registerAccelerator false)
        { label: 'Save', accelerator: 'CmdOrCtrl+S', registerAccelerator: false, click: () => runInApp('typeof curP==="function"&&curP()&&writeProject(curP(),false)') },
        { label: 'Save As…', accelerator: 'Shift+CmdOrCtrl+S', registerAccelerator: false, click: () => runInApp('typeof curP==="function"&&curP()&&writeProject(curP(),true)') },
        { label: 'Save a Copy…', click: () => runInApp('typeof pfSaveCopy==="function"&&curP()&&pfSaveCopy(curP())') },
        { type: 'separator' },
        isMac ? { role: 'close' } : { role: 'quit' }
      ]
    },
    { label: 'Edit', submenu: [{ role: 'undo' }, { role: 'redo' }, { type: 'separator' }, { role: 'cut' }, { role: 'copy' }, { role: 'paste' }, { role: 'selectAll' }] },
    {
      label: 'View',
      submenu: [
        { role: 'togglefullscreen' },   // task NFS: macOS's own full screen (own Space) on the Mac, F11 elsewhere
        { label: 'Song Overview', click: () => runInApp("window.AudioLab&&window.AudioLab.run('ovwToggle()')") },
        ...(nbOs ? [isNativeApp()
          ? { label: 'Start 421Thalamus Again', click: () => runInApp('window.nbN2Retry&&window.nbN2Retry()') }   // task NB N2: 421Brain always plays in the Native Test app; this is its Retry
          : { label: 'Play Through 421Thalamus (the native engine, test, on/off)', click: () => runInApp('window.nbToggle&&window.nbToggle()') }] : []),   // task NB, the bridge (N2c)
        ...(nbOs ? [{ label: 'VST3 Plug-ins…', click: () => runInApp('window.nbVstOpen&&window.nbVstOpen()') }] : []),   // task NB, N4 part 2
        ...(nbOs ? [{ label: "Open the Plug-in's Window", click: () => runInApp('window.nbVstWinSel&&window.nbVstWinSel()') }] : []),   // task NB, VST3 part 3
        { type: 'separator' },
        { label: 'Graphics Renderer', submenu: [   // task PCU 11: a test switch, used from the next start
          { label: 'Default (Graphite)', type: 'radio', checked: pcuGpu !== 'older', click: () => pcuGpuSet('default') },
          { label: 'Older (Ganesh)', type: 'radio', checked: pcuGpu === 'older', click: () => pcuGpuSet('older') }] },
        { label: 'Graphics Card', submenu: [   // task MGL: Macs with two chips; used from the next start
          { label: 'Fast (discrete, when there are two)', type: 'radio', checked: mglCard !== 'low', click: () => mglCardSet('fast') },
          { label: 'Built-in (saves battery)', type: 'radio', checked: mglCard === 'low', click: () => mglCardSet('low') }] },
        ...(isMac ? [{ label: 'Graphics Backend', submenu: [   // task RTR: a test switch for old Intel/AMD Macs; used from the next start
          { label: 'Default (Metal)', type: 'radio', checked: rtrAngle !== 'gl', click: () => rtrAngleSet('') },
          { label: 'OpenGL (test)', type: 'radio', checked: rtrAngle === 'gl', click: () => rtrAngleSet('gl') }] }] : []),
        { type: 'separator' },
        { role: 'resetZoom' }, { role: 'zoomIn' }, { role: 'zoomOut' },
        { type: 'separator' },
        { role: 'reload' }, { role: 'forceReload' }, { role: 'toggleDevTools' }
      ]
    },
    isMac ? { label: 'Window', role: 'window', submenu: [   // task TFS: Zoom stays a zoom (the green button is full screen now)
      { role: 'minimize' },
      { label: 'Zoom', click: (mi, bw) => { const w = bw || win; if (!w || w.isDestroyed() || macSfsOn(w)) return; if (w.isMaximized()) w.unmaximize(); else ownMaximize(w); } },
      { type: 'separator' }, { role: 'front' }
    ] } : { role: 'windowMenu' },
    {
      label: 'Help',
      submenu: [
        ...(!isMac ? [{ label: 'Check for Updates…', click: () => checkUpdates(true) }, ...mgMenu()] : []),
        { label: 'Fortuan on GitHub', click: () => rnOpen('') },
        { label: 'Releases', click: () => rnOpen('/releases/latest') }
      ]
    }
  ];
  Menu.setApplicationMenu(Menu.buildFromTemplate(tpl));
}

/* ---------- updates ---------- */
// 1. The program (index.html): downloaded in the background, checked against its fingerprint, used after a restart of the window.
// 2. The app around it (Electron): only when the manifest asks for a newer one. Windows installs it by itself; the Mac app is not signed, so there the download page opens.
const UPD_BASE = process.env.AL_UPDATE_BASE || '';   // tests point this at a local server
/* task RG2: the release channel. The release gate tests a snapshot of main and, when it passes, puts exactly that tested index.html and
   its manifest on the branch 'release' (app-version.json names the file in "index"). This shell reads that branch first, so it gets the
   tested file even while main has moved on. Only when the branch cannot be read (not there yet) does it fall back to main, as shells
   before RG2 do: main's desktop/app-version.json and main's index.html (the gate writes that manifest only when main still has the tested file). */
/* task RN (5 Dec 2026): the repository becomes Audio-lab-DAW/Fortuan421 (the user renames it himself). The new name is tried first, the old
   ones after it (GitHub redirects old names; the new one answers 404 until the rename is done). */
const RN_REPOS = ['Audio-lab-DAW/Fortuan421', 'Audio-lab-DAW/Audio-Lab-Pro-Alpha', 'Audio-lab-DAW/audio-lab-beta'];
const UPD_API = 'https://api.github.com/repos/' + RN_REPOS[0] + '/contents/';
const UPD_RAW = 'https://raw.githubusercontent.com/' + RN_REPOS[0] + '/';
const updTries = (file, ref) => { const t = []; for (const r of RN_REPOS) { t.push(['https://api.github.com/repos/' + r + '/contents/' + file + '?ref=' + ref, { Accept: 'application/vnd.github.raw+json' }]); t.push(['https://raw.githubusercontent.com/' + r + '/' + ref + '/' + file + '?t=' + Date.now(), {}]); } return t; };
const UPD_CHANNELS = [{ ref: 'release', manifest: 'app-version.json' }, { ref: 'main', manifest: 'desktop/app-version.json' }];
let autoUpdater = null;
/* Windows update restart (13 Dec): the per-user NSIS installer (oneClick false) skips "run after finish" when it is started as an update, so the app
   closed and stayed closed. isSilent + isForceRunAfter make the installer run quietly and start the app again; macOS keeps its working call. */
function installNow() { if (process.platform === 'win32') autoUpdater.quitAndInstall(true, true); else autoUpdater.quitAndInstall(); }
let updReady = null;   // a downloaded version waiting for a restart: { version, notes, size }
let updLast = { status: 'never', at: 0 };   // result of the last check, for the page's update window
let updChain = Promise.resolve();   // checks run one after another, never two at once
/* Every request has a time limit. Before v0.172 a request that never answered (after sleep, on a network that drops packets) left the updater
   "busy" for good, and "Check for updates" then did nothing at all until the app was restarted. */
async function updFetch(file, ms, ref) {
  const { net } = require('electron');
  ref = ref || 'main';
  const tries = UPD_BASE ? [[UPD_BASE + (ref === 'main' ? '' : ref + '/') + file, {}]] : updTries(file, ref);
  let err = null;
  for (const [url, headers] of tries) {
    const ac = new AbortController(); let tm = null;
    const limit = new Promise((_, rej) => { tm = setTimeout(() => { try { ac.abort(); } catch (e) { /* ignore */ } rej(Object.assign(new Error('no answer in time'), { timeout: true })); }, ms || 20000); });
    try {
      const got = await Promise.race([limit, (async () => { const r = await net.fetch(url, { headers, cache: 'no-store', signal: ac.signal }); if (!r.ok) throw new Error('HTTP ' + r.status); return Buffer.from(await r.arrayBuffer()); })()]);
      clearTimeout(tm); return got;
    } catch (e) { clearTimeout(tm); err = e; }
  }
  throw err || new Error('download failed');
}
function updWhy(e) {
  try { const { net } = require('electron'); if (net.isOnline && !net.isOnline()) return 'offline'; } catch (x) { /* ignore */ }
  if (e && e.timeout) return 'timeout';
  const s = String(e && e.message || e);
  if (/^HTTP /.test(s)) return 'http';
  if (/manifest|JSON|Unexpected/i.test(s)) return 'bad';
  return 'unreachable';
}
// One check. download=false only looks; download=true also fetches the new version and keeps it ready for a restart. Always answers, never hangs.
/* task UPD: a downloaded page that was not put in use yet (the restart did not happen) is remembered from meta.json, so Check for
   updates offers "Restart now" for it instead of downloading it again and saying "updated" while the old page runs. */
function updRecover() {
  if (updReady) return;
  try {
    const m = readMeta(), cur = liveVer || app.getVersion();
    if (!m.version || m.reverted || cmpV(m.version, cur) <= 0 || !fs.existsSync(upIndex())) return;
    if (require('crypto').createHash('sha256').update(fs.readFileSync(upIndex())).digest('hex') !== m.sha256) return;
    updReady = { version: m.version, notes: m.notes || '', size: m.size || 0 };
  } catch (e) { /* nothing ready */ }
}
async function updDo(download) {
  updRecover();
  const inst = liveVer || app.getVersion();
  const fin = (o) => { updLast = Object.assign({ installed: inst, app: app.getVersion(), at: Date.now() }, o); return updLast; };
  let m, ch = null;
  try {
    let err = null;
    for (const c of UPD_CHANNELS) {   // task RG2: the release branch first, main only when the branch cannot be read
      try { const j = JSON.parse((await updFetch(c.manifest, 15000, c.ref)).toString('utf8')); if (!j || !j.version || !j.sha256) throw new Error('bad manifest'); m = j; ch = c; break; }
      catch (e) { err = e; }
    }
    if (!m) throw err || new Error('bad manifest');
    try { if (NM) NM.seen(m); } catch (x) { /* task MG1: a bad native block never stops the program's own update */ }
  } catch (e) {
    if (updReady) return fin({ status: 'ready', latest: updReady.version, notes: updReady.notes || '', size: updReady.size || 0 });
    return fin({ status: 'error', reason: updWhy(e), error: String(e && e.message || e) });
  }
  const base = { latest: m.version, notes: m.notes || '', size: m.size || 0 };
  if (updReady && updReady.version === m.version) return fin(Object.assign({ status: 'ready' }, base));
  if (cmpV(m.version, inst) <= 0) return fin(Object.assign({ status: 'current' }, base));
  if (m.minShell && cmpV(m.minShell, app.getVersion()) > 0) return fin(Object.assign({ status: 'needs-app', minShell: m.minShell, autoApp: !!autoUpdater }, base));
  if (upState.reverted && upState.version === m.version) return fin(Object.assign({ status: 'reverted' }, base));
  if (!download) return fin(Object.assign({ status: 'available' }, base));
  let data;
  try { data = await updFetch(ch.ref === 'main' ? 'index.html' : String(m.index || 'index.html').replace(/^\/+/, ''), 120000, ch.ref); } catch (e) { return fin(Object.assign({ status: 'error', reason: updWhy(e), error: String(e && e.message || e) }, base)); }
  const sha = require('crypto').createHash('sha256').update(data).digest('hex');
  if (sha !== m.sha256) return fin(Object.assign({ status: 'publishing' }, base));
  try {
    fs.mkdirSync(upDir(), { recursive: true });
    const tmp = upIndex() + '.part'; fs.writeFileSync(tmp, data); fs.renameSync(tmp, upIndex());
    writeMeta({ version: m.version, sha256: sha, at: Date.now(), notes: m.notes || '', size: m.size || data.length });
  } catch (e) { return fin(Object.assign({ status: 'error', reason: 'disk', error: String(e && e.message || e) }, base)); }
  updReady = { version: m.version, notes: m.notes || '', size: m.size || data.length };
  return fin(Object.assign({ status: 'ready' }, base));
}
function updCheck(download) { const p = updChain.then(() => updDo(download)); updChain = p.catch(() => {}); return p; }
function setupUpdater() {
  if (!isMac && app.isPackaged) {
    try { ({ autoUpdater } = require('electron-updater')); autoUpdater.logger = null; autoUpdater.autoDownload = true; autoUpdater.autoInstallOnAppQuit = true;
      autoUpdater.on('update-downloaded', (info) => {
        // v0.207 (task Y): the page's own update window first ("Restart and install" calls al:install-app); a system dialog for older programs
        appUpdateToPage({ version: info.version, stage: 'ready', auto: true }).then((ok) => { if (!ok) appReadyDialog(info); });
      });
      autoUpdater.on('error', () => {});
    } catch (e) { autoUpdater = null; }
  }
  if (!app.isPackaged && !UPD_BASE) return;
  setTimeout(() => checkUpdates(false), 8000);
  setInterval(() => checkUpdates(false), 3600 * 1000);   // once an hour
  setInterval(() => { if (updReady) offerRestart(false); }, 6 * 3600 * 1000);   // a dismissed notice comes back after 6 hours
}
// v0.207 (task Y): a new desktop app is shown in the page's centred update window (audiolabHost.appUpdate); false when the program is older
function appUpdateToPage(o) {
  if (!win || win.isDestroyed() || !appReady) return Promise.resolve(false);
  const arg = JSON.stringify(Object.assign({ app: app.getVersion(), notes: (updLast && updLast.notes) || '' }, o));
  return win.webContents.executeJavaScript(`!!(window.audiolabHost&&window.audiolabHost.appUpdate&&window.audiolabHost.appUpdate(${arg}))`, true).catch(() => false);
}
function appReadyDialog(info) {
        dialog.showMessageBox(win, { type: 'info', buttons: ['Restart and update', 'Later'], defaultId: 0, cancelId: 1, message: `${relName()} ${String(info.version).replace(/\.0$/, '')} is ready`, detail: 'Save your project first, then restart to finish updating.' })
          .then((r) => { if (r.response === 0) { quitOK = true; installNow(); } });
}
let shellAsked = null;
function needNewApp(m, manual) {
  if (!manual && shellAsked === m.version) return;   // ask once per version, not at every check
  shellAsked = m.version;
  if (!manual) {   // v0.207 (task Y): the page's window, a system dialog only for older programs
    if (autoUpdater) autoUpdater.checkForUpdates().catch(() => {});
    appUpdateToPage({ version: m.version, notes: m.notes || '', stage: 'needed', auto: !!autoUpdater }).then((ok) => { if (!ok) { shellAsked = null; needNewAppDialog(m, false, true); } });
    return;
  }
  needNewAppDialog(m, manual, false);
}
function needNewAppDialog(m, manual, checked) {
  shellAsked = m.version;
  if (autoUpdater) { if (!checked) autoUpdater.checkForUpdates().catch(() => {}); if (manual) dialog.showMessageBox(win, { type: 'info', message: `Version ${m.version} needs a newer app`, detail: 'It is being downloaded. You will be asked to restart when it is ready.' }); return; }
  dialog.showMessageBox(win, { type: 'info', buttons: ['Open download page', 'Later'], defaultId: 0, cancelId: 1, message: `Version ${m.version} needs a newer app`, detail: 'This one time, download the new app and replace this one. After that, updates install by themselves again.' })
    .then((r) => { if (r.response === 0) rnOpen('/releases/latest'); });
}
function offerRestart(manual) {
  if (!updReady || !win || win.isDestroyed()) return;
  const v = updReady.version;
  // Preferred: the page's own notice (since v0.207 a centred update window, before that a card at the top right). Older program versions don't have it: then a dialog.
  if (!manual) {
    win.webContents.executeJavaScript(`!!(window.audiolabHost&&window.audiolabHost.updateReady&&window.audiolabHost.updateReady(${JSON.stringify(v)},${JSON.stringify(updReady.notes || '')}))`, true)
      .then((ok) => { if (!ok) offerDialog(); }).catch(() => offerDialog());
    return;
  }
  offerDialog();
}
function offerDialog() {
  if (!updReady || !win || win.isDestroyed()) return;
  const v = updReady.version;
  dialog.showMessageBox(win, { type: 'info', buttons: ['Restart now', 'Later'], defaultId: 0, cancelId: 1, message: `Fortuan ${v} is ready`, detail: (updReady.notes ? updReady.notes + '\n\n' : '') + 'Restarting takes a second and keeps your open projects. With "Later" it is used the next time you start Fortuan.' })
    .then((r) => { if (r.response === 0) applyContent(); });
}
/* task UPD: put the downloaded page in use and restart the window into it, once. Before, a restart that did not happen (or an
   apply with nothing in memory) still let the page say "updated". Now: the version that is going to run is checked first (the file
   is there and newer), the window is reloaded once (also when the page does not answer its "store everything" call within 1.5 s),
   and after the reload the page's own VERSION (window.AudioLab.version; the page's consts live in a block) is compared with the one expected (updApplied, read by al:update-status). */
let updApplied = null, updExpect = null, updReloading = false;
function applyContent() {
  updRecover();
  if (!updReady) return false;
  const want = updReady.version;
  pickContent();
  if (cmpV(liveVer, want) < 0 || !liveIndex) { updApplied = { ok: false, want, got: liveVer, why: 'the downloaded file is missing or did not pass its check' }; updReady = null; return false; }
  updReady = null; updExpect = want;
  if (win && !win.isDestroyed() && !updReloading) {
    updReloading = true; appReady = false;
    const store = win.webContents.executeJavaScript('try{window.audiolabHost&&window.audiolabHost.beforeReload&&window.audiolabHost.beforeReload()}catch(e){}', true).catch(() => {});
    Promise.race([store, new Promise((r) => setTimeout(r, 1500))]).then(() => setTimeout(() => { updReloading = false; if (win && !win.isDestroyed()) win.webContents.reloadIgnoringCache(); }, 300));
  }
  return true;
}
function updVerify() {
  if (!updExpect || !win || win.isDestroyed()) return;
  const want = updExpect; updExpect = null;
  win.webContents.executeJavaScript("String((window.AudioLab&&window.AudioLab.version)||'')", true).then((got) => {
    updApplied = { ok: !!got && cmpV(got, want) >= 0, want, got, at: Date.now() };
    if (updApplied.ok) updLast = { status: 'current', installed: got, app: app.getVersion(), latest: want, at: Date.now() };
  }).catch(() => {});
}
// From the menu, the hourly timer, and program versions older than v0.172 (their button calls this). Newer program versions show their own update window.
async function checkUpdates(manual) {
  if (manual && win && !win.isDestroyed() && appReady) {
    try { if (await win.webContents.executeJavaScript('!!(window.audiolabHost&&window.audiolabHost.updOpen&&(window.audiolabHost.updOpen(),true))', true)) return; } catch (e) { /* older program: dialogs below */ }
  }
  const say = (message, detail, type) => { if (manual && win && !win.isDestroyed()) dialog.showMessageBox(win, { type: type || 'info', message, detail }); };
  const r = await updCheck(true);
  if (r.status === 'ready') offerRestart(manual);
  else if (r.status === 'needs-app') needNewApp({ version: r.latest, notes: r.notes }, manual);
  else if (r.status === 'current') say('Fortuan is up to date.', 'Version ' + r.installed);
  else if (r.status === 'reverted') say(`Version ${r.latest} did not start on this computer`, 'Fortuan stays on version ' + r.installed + ' until a newer one is published.', 'warning');
  else if (r.status === 'publishing') say('The update is still being published.', 'Try again in a few minutes.');
  else say('Could not check for updates.', r.reason === 'offline' ? 'This computer is not connected to the internet.' : r.reason === 'timeout' ? 'GitHub did not answer in time. Try again in a moment.' : 'GitHub could not be reached (' + (r.error || 'unknown reason') + ').', 'warning');
}
ipcMain.handle('al:update-check', (e, o) => updCheck(!!(o && o.download)));
ipcMain.handle('al:update-status', () => { let nat = null; try { nat = NM ? NM.status().offer : null; } catch (e) { nat = null; } return Object.assign({}, updLast, { installed: liveVer || app.getVersion(), app: app.getVersion(), ready: updReady ? updReady.version : null, platform: process.platform, native: nat, applied: updApplied }); });   // task MG1: native = the native build offered here, or null
/* task MAC (8 Dec 2026): Web MIDI on macOS cannot recover from a failed start (Chromium keeps its failed CoreMIDI manager for the
   life of the app, crbug 718140); a fresh start fixes it. The page asks for one restart; --al-midi-retry stops a loop. */
ipcMain.handle('al:midi-relaunch', () => {
  if (process.argv.includes('--al-midi-retry')) return { ok: false, why: 'again' };
  askQuit(() => { quitOK = true; quitting = true; try { app.relaunch({ args: process.argv.slice(1).concat('--al-midi-retry') }); } catch (e) { /* no restart */ } hardExitSoon(); app.quit(); });
  return { ok: true };
});
ipcMain.handle('al:midi-retried', () => process.argv.includes('--al-midi-retry'));
ipcMain.handle('al:install-app', (e, o) => { if (!autoUpdater) return false; const go = () => { quitOK = true; quitting = true; hardExitSoon(); installNow(); }; if (o && o.asked) go(); else askQuit(go); return true; });   // task UPD: asked = the page asked "Save and restart now?" already   // v0.207: "Restart and install" in the page's update window
ipcMain.handle('al:update-app', () => { if (autoUpdater) { autoUpdater.checkForUpdates().catch(() => {}); return 'auto'; } rnOpen('/releases/latest'); return 'page'; });
ipcMain.handle('al:version', () => app.getVersion());
try { if (pfFiles) pfFiles.setup({ ipcMain, app, dialog, BrowserWindow }); } catch (e) { console.warn('pf-files', e); }   // task PF: al:file-stat, al:file-read
// task NB, the names: the page shows "<name> <VERSION>" (index.html, task NB's block); the Mac About panel follows the page's title
ipcMain.handle('al:app-name', () => relName());
const aboutFor = (v) => { try { if (isMac) app.setAboutPanelOptions({ applicationName: RN_APP ? RN.title(v) : relName() + ' ' + v, applicationVersion: v, version: '' }); } catch (e) { /* older Electron */ } };   // task RN: 'Fortuan 4:2:1 (v) Alpha'
app.whenReady().then(() => aboutFor((app.getVersion() || '').replace(/\.0$/, '')));
app.on('web-contents-created', (e, wc) => wc.on('page-title-updated', (ev, t) => { const m = /^(?:AudioLab|Fortuan) Pro.* (\d+\.\d+(?:\.\d+)?)$/.exec(t || '') || /^Fortuan 4:2:1 \((\d+\.\d+(?:\.\d+)?)\) Alpha$/.exec(t || ''); if (m) aboutFor(m[1]); }));
ipcMain.handle('al:program-version', () => liveVer || app.getVersion());
/* task NB H25 (the Native Test app's full updater): the feed of native builds and the three versions (page, engine, shell); the page's update
   window and About read 'al:nu-check'. The Developer Release gets { nativeTest: false } and keeps its own updates. */
try { let NU = null; try { NU = require('./native-update'); } catch (e) { NU = require('./app/native-update.js'); } NU.setup({ ipcMain, app, pageVersion: () => liveVer, name: () => relName(), quit: () => askQuit(() => { quitOK = true; quitting = true; app.quit(); }), quitNow: () => updQuitNow() }); } catch (e) { console.warn('native update', e && e.message); }

/* ---------- DAC hardware volume (macOS Core Audio helper) ---------- */
const { execFile } = require('child_process');
function alvolPath() {
  return app.isPackaged ? path.join(process.resourcesPath, 'bin', 'alvol') : path.join(__dirname, 'bin', 'alvol');
}
function alvol(args) {
  return new Promise((resolve) => {
    if (!isMac || !fs.existsSync(alvolPath())) return resolve({ error: 'unavailable' });
    execFile(alvolPath(), args, { timeout: 6000 }, (err, stdout) => {
      try { resolve(JSON.parse(String(stdout).trim() || '{}')); } catch (e) { resolve({ error: String(err || e) }); }
    });
  });
}
ipcMain.handle('al:dac-list', () => alvol(['list']));
ipcMain.handle('al:dac-get', (e, uid) => alvol(['get', String(uid || 'default')]));
ipcMain.handle('al:dac-set', (e, uid, v) => alvol(['set', String(uid || 'default'), String(Math.max(0, Math.min(1, +v || 0)))]));
ipcMain.handle('al:check-updates', () => checkUpdates(true));
ipcMain.handle('al:apply-update', () => applyContent());
ipcMain.handle('al:update-applied', () => updApplied);   // task UPD
/* every device with its kind, channels, rate and the rates it offers; setting the device's own sample rate (v0.172) */
ipcMain.handle('al:dac-info', () => alvol(['info']));
ipcMain.handle('al:dac-rate', (e, uid, hz) => alvol(['rate', String(uid || 'default'), String(Math.round(+hz || 0))]));

/* ---------- torn-off projects: each one gets a real window of its own ---------- */
const kids = new Map();   // webContents id -> { win, data }
function kidPrefs() {
  return { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, nodeIntegration: false, sandbox: true, backgroundThrottling: false, spellcheck: false };
}
// is the window over the main window's tab bar? (top ~44 px of its content area)
function overTabs(kw) {
  if (!win || win.isDestroyed() || kw.isDestroyed()) return null;
  const cb = win.getContentBounds(), kb = kw.getBounds(), p = screen.getCursorScreenPoint();
  const inX = p.x >= cb.x && p.x <= cb.x + cb.width;
  const nearTop = kb.y <= cb.y + 44 && kb.y >= cb.y - 60;
  return inX && nearTop ? { x: p.x - cb.x } : null;
}
ipcMain.handle('al:display-hz', () => { try { const d = win && !win.isDestroyed() ? screen.getDisplayMatching(win.getBounds()) : screen.getPrimaryDisplay(); return d.displayFrequency || 0; } catch (e) { return 0; } });
ipcMain.handle('al:is-fullscreen', () => anyFull(win));
ipcMain.handle('al:toggle-fullscreen', (e) => { if (!win || win.isDestroyed() || e.sender !== win.webContents) return false; toggleFull(win); return anyFull(win); });   // task SFS 3: the page's full-screen button
/* ---------- app activity (v0.218, task AO): tell every window whether AudioLab is in front, and save power while it is not ----------
   The page cannot see everything itself: which of the app's windows has the focus, hide (Cmd+H) and minimise. Every change is sent to all windows as
   { focused: one of AudioLab's windows has the focus, visible: this window is shown and not minimised, minimized }. The page answers with
   { playing, frozen }: while something plays the computer is kept from suspending the app (powerSaveBlocker, only then); while a window is frozen
   Chromium may throttle it (backgroundThrottling on), and it runs at full speed again the moment it is not frozen. */
function actState(w) {
  let focused = false, visible = true, minimized = false;
  try { const f = BrowserWindow.getFocusedWindow(); focused = !!f && f !== bmkCover; } catch (e) { /* ignore */ }   // task BMK: the cover window is 'another app'
  try { minimized = w.isMinimized(); visible = w.isVisible() && !minimized; } catch (e) { /* ignore */ }
  return { focused, visible, minimized };
}
let actT = null;
function actSend() {
  actT = null;
  for (const w of BrowserWindow.getAllWindows()) { try { if (!w.isDestroyed()) w.webContents.send('al:activity', actState(w)); } catch (e) { /* ignore */ } }
}
// the focus moving from one AudioLab window to another gives a blur and then a focus: wait a moment so the page sees one change
function actSoon() { if (!actT) actT = setTimeout(actSend, 60); }
app.on('browser-window-created', (e, w) => { for (const ev of ['blur', 'focus', 'hide', 'show', 'minimize', 'restore']) w.on(ev, actSoon); });
app.on('did-become-active', actSoon);
app.on('did-resign-active', actSoon);
const actBy = new Map();   // webContents id -> { playing, frozen }
let actPsb = null;
function actPower() {
  let playing = false;
  for (const s of actBy.values()) if (s.playing) playing = true;
  try {
    if (playing && actPsb == null) actPsb = powerSaveBlocker.start('prevent-app-suspension');
    else if (!playing && actPsb != null) { powerSaveBlocker.stop(actPsb); actPsb = null; }
  } catch (e) { /* ignore */ }
}
ipcMain.handle('al:activity-get', (e) => { const w = BrowserWindow.fromWebContents(e.sender); return w ? actState(w) : { focused: true, visible: true, minimized: false }; });
ipcMain.on('al:activity-set', (e, s) => {
  const wc = e.sender, id = wc.id, st = { playing: !!(s && s.playing), frozen: !!(s && s.frozen) };
  if (!actBy.has(id)) wc.once('destroyed', () => { actBy.delete(id); actPower(); });
  actBy.set(id, st);
  try { wc.setBackgroundThrottling(st.frozen); } catch (e2) { /* ignore */ }
  actPower();
});
// processor use of every process of the app, as Electron measures it (for the freeze test and for looking into slowness)
/* task LT H14: the computer, for the performance report in the page (names and numbers only) */
ipcMain.handle('al:sysinfo', () => new Promise((res) => {
  const os = require('os'); const c = os.cpus() || [];
  const o = { cpu: c[0] ? c[0].model : '', cores: c.length, mem: os.totalmem(), arch: process.arch, os: process.platform + ' ' + os.release(), model: '' };
  if (process.platform !== 'darwin') return res(o);
  try { execFile('/usr/sbin/sysctl', ['-n', 'hw.model'], { timeout: 1500 }, (e, out) => { if (!e && out) o.model = String(out).trim(); res(o); }); } catch (e) { res(o); }
}));
/* task BMK (prompt 1f item 3): percentCPUUsage came back as a share of all cores (about 1/10 of the trace on the M4) and every caller of
   getAppMetrics reset its interval. CPU is now measured here from each process's cumulative CPU seconds between two calls: % of ONE core
   (100 = one core fully busy), the same for every caller. cpuOk tells the page the scale is right. */
const bmkCpuLast = new Map();
function bmkCpu(m) {
  const c = m.cpu || {}, now = Date.now() / 1000, cum = typeof c.cumulativeCPUUsage === 'number' ? c.cumulativeCPUUsage : null;
  if (cum == null) return { v: c.percentCPUUsage || 0, ok: false };
  const l = bmkCpuLast.get(m.pid); bmkCpuLast.set(m.pid, { cum, t: now });
  if (!l || now - l.t < 0.2) return { v: l && l.v != null ? l.v : 0, ok: true };
  const v = Math.max(0, (cum - l.cum) / (now - l.t) * 100); bmkCpuLast.get(m.pid).v = v; return { v, ok: true };
}
ipcMain.handle('al:metrics', () => {
  try { const M = app.getAppMetrics(), live = new Set(M.map((m) => m.pid)); let ok = true;
    for (const k of [...bmkCpuLast.keys()]) if (!live.has(k)) bmkCpuLast.delete(k);
    const procs = M.map((m) => { const r = bmkCpu(m); if (!r.ok) ok = false;
      return { pid: m.pid, type: m.type, name: m.name || m.serviceName || '', cpu: r.v, cores: r.v / 100, wakeups: m.cpu ? m.cpu.idleWakeupsPerSecond : 0, mem: m.memory ? m.memory.workingSetSize : 0 /* task PR2: KB */ }; });
    return { power: actPsb != null, cpuOk: ok, procs }; }
  catch (e) { return { power: false, procs: [] }; }
});
/* task PR2 (Ilja, 7 Dec 2026): the performance report, version 2. The graphics card as Chromium sees it, a Chromium trace of the
   recording (the same trace Chrome's Performance panel and ui.perfetto.dev open: every thread, the GPU process, JS samples) and the
   report file, both in Downloads/Fortuan performance reports. Names and numbers only; the trace holds no audio and no file contents. */
const PR2_DIR = () => path.join(app.getPath('downloads'), 'Fortuan performance reports');
const PR2_CATS = ['devtools.timeline', 'disabled-by-default-devtools.timeline', 'disabled-by-default-devtools.timeline.frame', 'disabled-by-default-devtools.timeline.stack',
  'toplevel', 'blink.user_timing', 'blink.console', 'latencyInfo', 'v8.execute', 'disabled-by-default-v8.cpu_profiler', 'gpu', 'viz', 'renderer.scheduler', 'audio', 'webaudio',
  /* task PCU 16: which elements repaint (paint invalidations) and which layers are rasterized, to find what keeps the graphics busy */
  'disabled-by-default-devtools.timeline.invalidationTracking'];   // task BMK: 'cc' dropped (667k events in 34 s pushed the main thread's detail and V8 samples out of the ring)
let pr2Tracing = false;
ipcMain.handle('al:gpuinfo', async () => {
  const o = { status: {}, gpu: null };
  try { o.status = app.getGPUFeatureStatus(); } catch (e) { /* ignore */ }
  try { const g = await app.getGPUInfo('basic'); const d = (g && g.gpuDevice) || []; const a = (g && g.auxAttributes) || {};
    o.gpu = { devices: d.map((x) => ({ vendor: x.vendorId, device: x.deviceId, active: !!x.active, name: x.deviceString || '' })), renderer: a.glRenderer || '', vendor: a.glVendor || '', version: a.glVersion || '', angle: a.displayType || '' }; } catch (e) { /* ignore */ }
  /* task GMC (15 Dec 2026): what the computer really draws with, for the report header. The switches this start was given (ANGLE backend,
     Graphite off, GPU pick), the picks saved in gpu-renderer.json, and from the complete GPU info every field about the ANGLE/GL
     implementation and the Skia backend (Graphite or Ganesh); the complete info can take a moment, so it is capped at 4 s. */
  try { const cl = app.commandLine; o.sw = { useAngle: cl.getSwitchValue('use-angle') || '', disableFeatures: cl.getSwitchValue('disable-features') || '', enableFeatures: cl.getSwitchValue('enable-features') || '',
    highPerf: cl.hasSwitch('force_high_performance_gpu'), lowPower: cl.hasSwitch('force_low_power_gpu'), saved: (() => { try { return JSON.parse(fs.readFileSync(PCU_GPU_FILE(), 'utf8')); } catch (e) { return null; } })() }; } catch (e) { /* ignore */ }
  try { const full = await Promise.race([app.getGPUInfo('complete'), new Promise((r) => setTimeout(() => r(null), 4000))]);
    if (full) { const pick = {}; const walk = (v, p, depth) => { if (depth > 3 || v == null) return; if (typeof v === 'object') { for (const k of Object.keys(v)) walk(v[k], p ? p + '.' + k : k, depth + 1); return; }
      if (/skia|graphite|angle|glImplementation|displayType|passthrough|dawn|metal/i.test(p) && String(v).length < 300 && Object.keys(pick).length < 40) pick[p] = v; };
      walk(full, '', 0); o.full = pick; } else o.full = { timeout: true }; } catch (e) { o.full = { error: String(e && e.message || e) }; }
  return o;
});
/* task HTR: memory the system can hand out now, in KB (macOS: free + inactive + speculative + purgeable pages; elsewhere Electron's free) */
function htrAvailKB() {
  let base = 0; try { const mi = process.getSystemMemoryInfo(); base = (mi && mi.free) || 0; } catch (e) { /* ignore */ }
  if (process.platform !== 'darwin') return Promise.resolve(base);
  return new Promise((res) => { try { execFile('/usr/bin/vm_stat', [], { timeout: 2000 }, (e, out) => {
    if (e || !out) { res(base); return; }
    const ps = +((/page size of (\d+) bytes/.exec(out) || [])[1]) || 16384;
    const pg = (k) => { const m = new RegExp('Pages ' + k + ':\\s+(\\d+)').exec(out); return m ? +m[1] : 0; };
    const kb = Math.round((pg('free') + pg('inactive') + pg('speculative') + pg('purgeable')) * ps / 1024);
    res(Math.max(base, kb)); }); } catch (e) { res(base); } });
}
ipcMain.handle('al:trace-start', async (ev, o) => {
  if (pr2Tracing) return true;
  /* 8 Dec (Ilja: 60 s recordings came back without a trace): a trace that was never stopped (a page reload while recording, a failed stop)
     keeps Chromium tracing, and every later start then failed. Such a trace is now stopped and thrown away first, the buffer is a ring
     (the last seconds are kept when it fills), and a failure comes back as its message for the report. */
  const { contentTracing } = require('electron');
  /* 10 Dec (1.050 report: the trace stopped at 52 s, before the freezes): Chromium reads the mode as record_mode; recording_mode alone was
     ignored, so the buffer filled and kept the START. Both keys now: the ring keeps the last part of the recording. */
  /* task BGR (14 Dec, benchmark repair): the 1.371 benchmark traces held only the last 63-73 s of a 130 s pass (the Mixer and node steps were
     never traced). A benchmark trace ('whole') now leaves out what the passes could not use (V8 samples came back invalid, JS stacks on every
     event, the scheduler's and input latency's own events) and gets a twice as large ring, so the whole pass fits. */
  const BGR_DROP = /invalidationTracking|v8\.cpu_profiler|timeline\.stack|renderer\.scheduler|latencyInfo/;
  const whole = !!(o && o.whole);
  /* task MGW (14 Dec, Ilja's Mac mini ran out of memory in the Heavy looks with a 900 MB trace ring): the ring is only as large as a quarter of
     the memory that is free now (at most 900 MB, at least 150 MB), and below 1.5 GB free no trace is started at all (the report says why). */
  /* task HTR (Ilja 20 Dec: a whole Heavy benchmark with a trace of every look came back with no trace at all, 'only 0.1 GB of memory
     free'): on macOS process.getSystemMemoryInfo().free counts only pages nobody uses, which is always tiny (macOS fills spare memory
     with file cache and gives it back on demand), so every trace was refused on a 16 GB Mac. The check now uses the memory that can
     really be had (free + inactive + speculative + purgeable pages from vm_stat; elsewhere Electron's free already means available),
     the ring is a quarter of that, and only below 600 MB available is no trace started. */
  let ringKB = whole ? 900000 : 400000;
  try { const freeKB = await htrAvailKB();
    if (freeKB && freeKB < 600000) return 'ERR: only ' + (freeKB / 1048576).toFixed(1) + ' GB of memory available (a trace needs at least 0.6 GB)';
    if (freeKB) ringKB = Math.max(150000, Math.min(ringKB, Math.round(freeKB / 4))); } catch (e) { /* ignore */ }
  const opts = { record_mode: 'record-continuously', recording_mode: 'record-continuously', trace_buffer_size_in_kb: ringKB, included_categories: whole ? PR2_CATS.filter((c) => !BGR_DROP.test(c)) : (o && o.lean) ? PR2_CATS.filter((c) => !/invalidationTracking/.test(c)) : PR2_CATS };   // task BMK: lean = the whole pass fits
  try { await contentTracing.startRecording(opts); pr2Tracing = true; return true; }
  catch (e) {
    try { await contentTracing.stopRecording(path.join(app.getPath('temp'), 'fortuan-stale-trace.json')); } catch (x) { /* ignore */ }
    try { await contentTracing.startRecording(opts); pr2Tracing = true; return true; }
    catch (e2) { return 'ERR: ' + String((e2 && e2.message) || e2).slice(0, 160); }
  }
});
ipcMain.handle('al:trace-stop', async (e, name) => {
  if (!pr2Tracing) return '';
  pr2Tracing = false;
  try { const { contentTracing } = require('electron'); fs.mkdirSync(PR2_DIR(), { recursive: true });
    const f = path.join(PR2_DIR(), String(name || 'trace').replace(/[^A-Za-z0-9 ._-]/g, '_').slice(0, 80) + '.perfetto-trace');
    return await contentTracing.stopRecording(f); }
  catch (x) { return 'ERR: ' + String((x && x.message) || x).slice(0, 160); }
});
ipcMain.handle('al:perf-save', async (e, name, text, show) => {
  try { fs.mkdirSync(PR2_DIR(), { recursive: true });
    const f = path.join(PR2_DIR(), String(name || 'report').replace(/[^A-Za-z0-9 ._-]/g, '_').slice(0, 80) + '.txt');
    fs.writeFileSync(f, String(text || ''), 'utf8'); if (show) shell.showItemInFolder(f); return f; }
  catch (x) { return ''; }
});
ipcMain.handle('al:perf-show', (e, f) => { try { if (f && String(f).startsWith(PR2_DIR())) shell.showItemInFolder(String(f)); } catch (x) { /* ignore */ } return true; });

/* task BMK: the benchmark's window steps. cover = another window in front of Fortuan's for ms (Fortuan is behind another window and not in front),
   min = minimise for ms, restore = bring it back. Both end by themselves, so a throttled page cannot leave the window away.
   task BGR (14 Dec, benchmark repair): the cover was only the lower right 45 % (BGR2: now the whole window again but translucent, see below), so the window stays VISIBLE behind it
   (a full-size cover made macOS stop drawing Fortuan, so the step measured 'covered', not 'behind'); it is a child of Fortuan's window, so it
   also shows inside a full-screen space (a plain window opened on another space and took Fortuan's screen away). min leaves full screen first
   (macOS ignores minimise in full screen; the 1.371 runs kept drawing 39-192 fps there), waits until the window really is minimised and puts
   full screen back on restore. Both answer with what really happened: { ok, minimized, visible, focused, full, ms }. */
let bmkCover = null, bmkT = null, bmkFull = false;
const bmkWait = (w, ev, ms) => new Promise((res) => { let done = false; const f = () => { if (!done) { done = true; res(true); } }; try { w.once(ev, f); } catch (e) { res(false); return; } setTimeout(() => { if (!done) { done = true; try { w.removeListener(ev, f); } catch (e) { /* ignore */ } res(false); } }, ms); });
function bmkState(w, t0) { const s = actState(w); let full = false; try { full = w.isFullScreen() || w.isSimpleFullScreen(); } catch (e) { /* ignore */ } return { ok: true, ...s, full, ms: Date.now() - t0 }; }
function bmkBack(w) { clearTimeout(bmkT); bmkT = null; try { if (bmkCover && !bmkCover.isDestroyed()) bmkCover.destroy(); } catch (e) { /* ignore */ } bmkCover = null;
  try { if (w && !w.isDestroyed()) { if (w.isMinimized()) w.restore(); w.show(); w.focus(); if (bmkFull === 'sfs') macSfsSet(w, true); else if (bmkFull && !w.isFullScreen()) w.setFullScreen(true); bmkFull = false; } } catch (e) { /* ignore */ } actSoon(); }
ipcMain.handle('al:bmk-win', async (e, a, ms) => {
  const w = BrowserWindow.fromWebContents(e.sender); if (!w || w.isDestroyed()) return false;
  ms = Math.max(1000, Math.min(60000, +ms || 10000)); const t0 = Date.now();
  if (a === 'restore') { bmkBack(w); await new Promise((r) => setTimeout(r, 120)); return bmkState(w, t0); }
  if (a === 'state') return bmkState(w, t0);
  clearTimeout(bmkT); bmkT = null; try { if (bmkCover && !bmkCover.isDestroyed()) bmkCover.destroy(); } catch (x) { /* ignore */ } bmkCover = null;
  if (a === 'cover') {
    /* task BGR2 (Ilja 14 Dec: the cover should be full screen again): the cover fills Fortuan's whole window, but is translucent (setOpacity), so macOS
       does not count Fortuan as fully covered and keeps drawing it (the opaque full-size cover of 1.371 made it stop); Fortuan stays visible through it. */
    const b = w.getBounds();
    bmkCover = new BrowserWindow({ parent: w, x: b.x, y: b.y, width: b.width, height: b.height, frame: false, show: false, backgroundColor: '#1d2029', skipTaskbar: true, hasShadow: false, focusable: true, fullscreenable: false, webPreferences: { sandbox: true, contextIsolation: true } });
    try { bmkCover.setOpacity(0.72); } catch (x) { /* ignore */ }
    bmkCover.loadURL('data:text/html,' + encodeURIComponent('<body style="margin:0;display:grid;place-items:center;height:100vh;background:#1d2029;color:#c9a55a;font:600 15px -apple-system,Segoe UI,sans-serif;text-align:center;padding:0 20px">Fortuan Benchmark: this window is in front, Fortuan is behind it (still visible) for ' + Math.round(ms / 1000) + ' s</body>'));
    const shown = bmkWait(bmkCover, 'focus', 2500);
    bmkCover.once('ready-to-show', () => { try { bmkCover.show(); bmkCover.focus(); } catch (x) { /* ignore */ } });
    bmkT = setTimeout(() => bmkBack(w), ms); await shown; await new Promise((r) => setTimeout(r, 120)); return bmkState(w, t0);
  }
  if (a === 'min') {
    try { bmkFull = w.isFullScreen(); if (bmkFull) { const left = bmkWait(w, 'leave-full-screen', 3000); w.setFullScreen(false); await left; await new Promise((r) => setTimeout(r, 300)); }
      if (macSfsOn(w)) { macSfsSet(w, false); bmkFull = 'sfs'; } else if (w.isSimpleFullScreen()) w.setSimpleFullScreen(false);
      const gone = bmkWait(w, 'minimize', 2500); w.minimize(); await gone; } catch (x) { return false; }
    bmkT = setTimeout(() => bmkBack(w), ms); await new Promise((r) => setTimeout(r, 120)); return bmkState(w, t0);
  }
  return false;
});
ipcMain.handle('al:tear', (e, d) => {
  const disp = screen.getDisplayNearestPoint(screen.getCursorScreenPoint()).workArea;
  const w = Math.round(disp.width * 0.7), h = Math.round(disp.height * 0.75);
  let x = Number.isFinite(d.x) ? d.x : undefined, y = Number.isFinite(d.y) ? d.y : undefined;
  if (x != null) x = Math.max(disp.x, Math.min(disp.x + disp.width - 200, x));
  if (y != null) y = Math.max(disp.y, Math.min(disp.y + disp.height - 100, y));
  const kw = new BrowserWindow({ width: w, height: h, x, y, minWidth: 700, minHeight: 420, backgroundColor: '#0c0e14', title: (d.name || 'Project') + ' · Fortuan 4:2:1', ...(winIcon() ? { icon: winIcon() } : {}), ...macWinOpts(), ...(AL_HIDDEN ? { show: false } : {}), webPreferences: kidPrefs() });
  macFullWire(kw);   // task TFS: the green button of a torn-off project window is same-desktop full screen too
  const id = kw.webContents.id;
  kids.set(id, { win: kw, data: d });
  kw.webContents.setWindowOpenHandler(({ url }) => { if (/^https?:/i.test(url)) shell.openExternal(url); return { action: 'deny' }; });
  kw.loadURL(`${SCHEME}://${HOST}/index.html#alchild-native`);
  let hovering = false;
  kw.on('move', () => {
    const h = overTabs(kw);
    if (h) { if (!hovering) kw.setOpacity(0.35); hovering = true; win.webContents.send('al:dock-hover', { x: h.x, name: d.name }); }
    else if (hovering) { hovering = false; kw.setOpacity(1); win.webContents.send('al:dock-hover', null); }
  });
  kw.on('moved', () => {   // the drag ended: over the tab bar means "put it back"
    const h = overTabs(kw);
    if (hovering && win) win.webContents.send('al:dock-hover', null);
    hovering = false; kw.setOpacity(1);
    if (h) kw.webContents.executeJavaScript(`window.audiolabHost&&window.audiolabHost.dockOut&&window.audiolabHost.dockOut(${JSON.stringify(null)})`).catch(() => {});
  });
  kw.on('close', (ev) => {   // closing the window puts the project back in the tabs, so nothing is lost
    const k = kids.get(id);
    if (!k || k.docked || !win || win.isDestroyed()) return;
    ev.preventDefault();
    kw.webContents.executeJavaScript('window.audiolabHost&&window.audiolabHost.dockOut?window.audiolabHost.dockOut(null):null')
      .catch(() => { k.docked = true; kw.close(); });
    setTimeout(() => { if (!kw.isDestroyed()) { k.docked = true; kw.close(); } }, 6000);
  });
  kw.on('closed', () => kids.delete(id));
  return true;
});
ipcMain.handle('al:child-data', (e) => { const k = kids.get(e.sender.id); return k ? k.data : null; });
ipcMain.handle('al:dock', (e, d) => {
  const k = kids.get(e.sender.id);
  if (d && win && !win.isDestroyed()) { win.webContents.send('al:dock', d); win.show(); win.focus(); }
  if (k) { k.docked = true; setTimeout(() => { if (!k.win.isDestroyed()) k.win.close(); }, 30); }
  return true;
});
ipcMain.on('al:to-main', (e, m) => { if (win && !win.isDestroyed()) win.webContents.send('al:from-child', m); });
async function dockAll() {   // before quitting: every torn-off project comes home first
  const list = [...kids.values()].filter(k => !k.docked && !k.win.isDestroyed());
  await Promise.all(list.map(k => Promise.race([
    k.win.webContents.executeJavaScript('window.audiolabHost&&window.audiolabHost.dockOut?window.audiolabHost.dockOut(null):null').catch(() => {}),
    new Promise(r => setTimeout(r, 4000))
  ])));
  await new Promise(r => setTimeout(r, 300));
}

/* ---------- quit: ask the app to save first ---------- */
let quitOK = false, quitting = false, asking = false, askedAt = 0, askGo = null;
// task NB (the user's report of 30 Nov: the app did not quit, only Force Quit ended it): the page could keep the quit
// waiting for ever (a page too busy to answer, or a save question that was covered or replaced by another one), and
// while it waited every further Quit was ignored. Now: a page that does not answer within 1.5 s is not waited for,
// and Quit asked again while the save question is open quits at once (the projects are already in AudioLab's own
// storage: quitCheck stores them first). Once quitting is decided, the app ends within 3 s whatever holds it.
const pageAnswers = (ms) => new Promise((res) => {
  const t = setTimeout(() => res(false), ms);
  win.webContents.executeJavaScript('1', true).then(() => { clearTimeout(t); res(true); }, () => { clearTimeout(t); res(false); });
});
/* task UPD: quit for an update the page already asked about ("Save and restart now?"): no second question, the docked windows come home
   first (their places are kept), and the app ends within 3 s whatever holds it, so the swap script can put the new app in place */
function updQuitNow() {
  quitOK = true; quitting = true; rsvFlush(); hardExitSoon();
  Promise.race([dockAll().catch(() => {}), new Promise((r) => setTimeout(r, 1500))]).then(() => app.quit());
}
// task RSV: the tabs the page just stored (localStorage) reach the disk before the app ends
function rsvFlush() { try { if (win && !win.isDestroyed()) win.webContents.session.flushStorageData(); } catch (e) { /* ignore */ } }
function hardExitSoon() { const t = setTimeout(() => { try { app.exit(0); } catch (e) { process.exit(0); } }, 3000); if (t.unref) t.unref(); }
function askQuit(go) {
  if (asking) { if (Date.now() - askedAt > 800 && askGo) { const g = askGo; askGo = null; asking = false; g(); } return; }   // Quit again: quit now
  if (!win || win.isDestroyed()) { go(); return; }
  asking = true; askedAt = Date.now(); let fired = false;
  const once = (fn) => (...a) => { if (fired) return; fired = true; askGo = null; asking = false; fn(...a); };
  const goOnce = once(go), noOnce = once(() => { quitting = false; });
  askGo = goOnce;
  win.show(); win.focus();
  dockAll().then(() => pageAnswers(1500)).then((alive) => {
    if (!alive) { try { win.destroy(); } catch (e) { /* gone */ } return true; }   // the page does not answer: do not wait for it (nor for its unload)
    return win.webContents.executeJavaScript('window.audiolabHost&&window.audiolabHost.quitCheck?window.audiolabHost.quitCheck():true', true);
  }).then((ok) => { if (ok) { rsvFlush(); goOnce(); } else noOnce(); }).catch(() => { rsvFlush(); goOnce(); });
}
app.on('before-quit', (e) => {
  if (quitOK || !win || win.isDestroyed() || !appReady) { quitOK = true; hardExitSoon(); return; }
  e.preventDefault(); quitting = true;
  askQuit(() => { quitOK = true; app.quit(); });
});

/* ---------- lifecycle ---------- */
const gotLock = app.requestSingleInstanceLock();
if (!gotLock) {
  app.quit();
} else {
  app.on('second-instance', (e, argv) => {
    const f = findAudiolabArg(argv);
    if (win) { if (win.isMinimized()) win.restore(); win.focus(); }
    if (f) openFileInApp(f);
  });

  app.whenReady().then(async () => {
    if (AL_HIDDEN) { try { app.setActivationPolicy('accessory'); if (app.dock) app.dock.hide(); } catch (e) { /* ignore */ } }   // task NB hidden checks
    if (AL_SELFCHECK) {   // task NB build machine: headless, see the top of this file
      try { if (process.platform === 'darwin' && app.dock) app.dock.hide(); } catch (e) { /* ignore */ }
      try { require('./native-engine').setup({ ipcMain, app }); } catch (e) { console.warn('native engine', e); app.exit(1); }
      return;
    }
    try { require('./crash-guard').setup({ app, BrowserWindow, dialog, reportsDir: PR2_DIR, isMain: (w) => w === win }); } catch (e) { console.warn('crash guard', e); }  // task CRG: log + recover a lost page / graphics process (desktop/crash-guard.js)
    pickContent();
    lfRead(); lfStartWatch();
    registerScheme();
    setupPermissions();
    buildMenu();
    const f = findAudiolabArg(process.argv.slice(1));
    if (f) pendingFile = f;
    // macOS only reveals audio-device names after microphone permission; ask once, quietly.
    if (isMac) { try { if (systemPreferences.getMediaAccessStatus('microphone') === 'not-determined') systemPreferences.askForMediaAccess('microphone'); } catch (e) { /* ignore */ } }
    // The chosen icon (J3 Dipole Field unless another was picked, task IC4) in the Dock, also when macOS cached an older one from a previous version.
    macIconRefresh();
    applyIcon(savedIcon(), true);
    if (curIcon !== icDef()) setTimeout(() => updateShortcuts(curIcon), 4000);   // an app update puts the installer's shortcuts back
    const splTest = process.env.AL_SPLWIN !== '1' && (app.commandLine.hasSwitch('remote-debugging-port') || process.argv.some(a => /^--remote-debugging-(port|pipe)/.test(a)));   // task SPW: a run driven by a test (Playwright) gets no splash window, so its first window stays the main one (AL_SPLWIN=1 tests the splash)
    if (SPLW && !AL_HIDDEN && !splTest) { const splVer = String(liveVer || app.getVersion() || '').replace(/\.0$/, ''); SPLW.open(BrowserWindow, splVer); }   // task SFS 3: no more holding the splash for a macOS full-screen Space (the start stays on the current desktop)   // task SPW: the splash window first, before the main window loads
    createWindow();
    setupUpdater();
    try { require('./voice-ai').setup({ ipcMain, app }); } catch (e) { console.warn('AI voices', e); }  // task Z2: AI voices (desktop/voice-ai.js)
    try { let CT; try { CT = require('./cortex-train'); } catch (e) { CT = require('./app/cortex-train.js'); } CT.setup({ ipcMain, app }); } catch (e) { console.warn('Cortex Train helper', e); }  // task CX-L3: Cortex Train helper (desktop/cortex-train.js)
    try { let CM; try { CM = require('./cortex-models'); } catch (e) { CM = require('./app/cortex-models.js'); } CM.setup({ ipcMain, app }); } catch (e) { console.warn('Cortex model store', e); }  // task CXS: Cortex model download store (desktop/cortex-models.js)
    try { require('./native-engine').setup({ ipcMain, app }); } catch (e) { console.warn('native engine', e); }  // task NB-N2b: idle until the page asks (desktop/native-engine.js)
    try { require('./lt-midi').setup({ ipcMain, app, BrowserWindow, session, scheme: SCHEME }); } catch (e) { console.warn('fast MIDI notes', e); }  // task LT-3a: notes past the page's main thread (desktop/lt-midi.js)
    try { if (SAR) SAR.setup({ ipcMain, app, session, desktopCapturer: require('electron').desktopCapturer, systemPreferences, shell, relaunch: () => askQuit(() => { quitOK = true; quitting = true; try { app.relaunch(); } catch (e) { /* no restart */ } hardExitSoon(); app.quit(); }) }); } catch (e) { console.warn('computer audio', e && e.message); }  // task SAR: record what the computer plays (desktop/sar-capture.js)
    try { require('./lt-rec').setup({ ipcMain, app }); } catch (e) { console.warn('takes on disk', e); }  // task LT H22 R1: web engine takes written to disk while they record (desktop/lt-rec.js)
    try { require('./ft-osc').setup({ ipcMain }); } catch (e) { console.warn('OSC', e && e.message); }  // task FT-F39b: OSC remote control, idle until the page turns it on (desktop/ft-osc.js)
    try { require('./as-assistant').setup({ ipcMain, app, BrowserWindow, mainWin: () => win }); } catch (e) { console.warn('assistant', e && e.message); }  // task AS: the Assistant on the Claude API, key in the macOS Keychain (desktop/as-assistant.js)
    try { if (NM) NM.setup({ app, ipcMain, shell, getWin: () => win, dockAll, rebuildMenu: buildMenu, quitNow: () => { quitOK = true; quitting = true; app.quit(); } }); } catch (e) { console.warn('native migrate', e); }  // task MG1
    app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) createWindow(); });
  });

  // task NB: the native test app ends when its last window closes, on the Mac too (the engine must not stay behind)
  const isNativeTest = isNativeApp();   // task RN: also the new Fortuan 4:2:1 Alpha
  app.on('window-all-closed', () => { if (!isMac || isNativeTest) app.quit(); });
}
