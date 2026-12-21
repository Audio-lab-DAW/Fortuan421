// The native engine in the desktop shell (task NB-N2b). The shell's side of the bridge between the interface and
// the native AudioLab Engine (`alengine`, native/engine/). Nothing here runs until the page asks: the app keeps
// playing through the web engine exactly as before until a setting turns native output on (that hook in
// index.html is stage N2c).
//
// What the page gets (through preload.js, window.audiolabDesktop.nativeEngine):
//   available()            { mac, engine, bridge }: is there an engine to start
//   start()                starts the helper; events come back through on(cb) as { ev, ... }
//   cmd(name, options)     devices, formats, open, close, volume, mute, status, clock; plugins, plugstate, pluglist (VST3, task NB N4), editor (its window, 0.9)
//   sound(options)         opens the way for sound ({ pageRate, prefillMs, highMs, clock: 'exact' | 'follow' }); pageRate
//                          must be the device's rate (task NB-R2). A 'rate' event with soundPaused: true means the
//                          device changed rate: make the AudioContext again at event.value and call sound() again
//   stop()                 stops the helper
//   project(scene, bufs)   task NB (the bridge, N2c): the engine plays the project itself. scene: the mixer scene the
//                          page builds from the project (native/engine/mix/scene_load.h); bufs: the audio clips' sounds
//                          not sent before, [{ key, sr, ch: [Float32Array, ...] }], written once as <key>.wav next to
//                          scene.json in a temporary folder. Then cmd('play', { beat, inMs }), cmd('stop'),
//                          cmd('loop', { on, a, b }) drive it.
//   bounce(scene, bufs, o)  task NB, export (alengine 0.11): the engine renders a fresh copy of the project offline;
//                          o = { from, to (beats), tail (s), rate, auto (the lanes' JSON) }. Answers { ok, rate, frames,
//                          L, R (Float32Array), skipped, renderMs, ... }; progress comes as 'bounce' events { done };
//                          cmd('bouncecancel') stops it.
//   record(o)              task NB, recording (alengine 0.12): o = { on: true, tracks: [{ id, ch: [0, 1] | [0] }], name (the
//                          page's input) } arms; { on: false } answers { ok, takes: [{ id, beat, rate, frames, L, R }] }.
//                          alengine 0.16 (R1): takes stay on disk in <userData>/Recordings/<time>/ (a WAV and a sidecar
//                          each); recList() lists the takes a crash left open, recLoad(wav) reads one back (and marks it
//                          put back), recForget(wav) marks it seen. Sessions older than 7 days are removed at start.
// Events besides the engine's own: 'restarted' { ok, attempt } after a crash, 'gave-up' when the page should
// play through the web engine again, 'engine-hung' { missed } when the watchdog killed an engine that stopped
// answering (a 'restarted' follows), 'feeder-restarted' { ok, why, needPort: true } when the sound feeder was
// started again: the page then gives a new port (tap.reconnect(), native/bridge/page-tap.js).
// The sound itself does not go through these calls: the page moves one end of a MessageChannel into its
// AudioWorklet (native/bridge/page-tap.js) and the other end here. Since task NB-R3 (review RN5 A8) this process
// does not touch the sound: it hands that port to a small utilityProcess, the feeder (desktop/native-feeder.js),
// which writes the 128-frame blocks straight into the engine's local socket with a bounded queue. So a main
// process busy with menus, other handlers or the updater cannot starve the engine. A watchdog pings the feeder
// and the engine once a second while the engine is wanted and starts either again after 3 missed answers.
// Without utilityProcess (plain Node, or AL_FEED_IN_MAIN=1 for a comparison) the blocks go through this process
// as in NB-N2b.
'use strict';
const path = require('path');
const fs = require('fs');

const isFile = p => { try { return fs.statSync(p).isFile(); } catch (e) { return false; } };

function enginePath(app) {
  const c = [];
  if (process.env.AL_ENGINE) c.push(process.env.AL_ENGINE);
  const x = process.platform === 'win32' ? '.exe' : '';   // task NB N3 W6 part 1: alengine.exe on Windows
  if (app && app.isPackaged) c.push(path.join(process.resourcesPath, 'bin', 'alengine' + x));
  c.push(path.join(__dirname, 'bin', 'alengine' + x));
  c.push(path.join(__dirname, '..', 'native', 'build', 'alengine' + x));
  return c.find(isFile) || null;
}
// task NB, 30 Nov (native-app-9 said "the bridge is not in this build"): the bridge must be inside the packaged app.
// desktop/scripts/sync-app.js copies native/bridge/engine-bridge.js into desktop/app/, which every desktop build packs
// ("app/**/*" in build.files), so the regular desktop build has it too. The repo path stays for running from the repo.
const BRIDGE_PATHS = ['./app/engine-bridge.js', './engine-bridge', '../native/bridge/engine-bridge'];
let bridgeFrom = null;
function loadBridge() {
  for (const p of BRIDGE_PATHS) { try { const B = require(p).EngineBridge; if (typeof B === 'function') { bridgeFrom = p; return B; } } catch (e) { /* next */ } }
  return null;
}
// what 'al:native-available' answers; the packaged-app check (AL_NATIVE_SELFCHECK, native-app.yml) reads the same
function availability(app, UP) {
  const exe = enginePath(app);
  return { mac: process.platform === 'darwin', engine: !!exe, bridge: !!loadBridge(), feeder: !!UP && isFile(FEEDER), bridgeFrom, enginePath: exe, packaged: !!(app && app.isPackaged),
    userData: (() => { try { return app.getPath('userData'); } catch (e) { return null; } })(), name: (() => { try { return app.getName(); } catch (e) { return null; } })() };
}

const FEEDER = path.join(__dirname, 'native-feeder.js');
// Electron's utilityProcess, or null in plain Node (tests) and when AL_FEED_IN_MAIN=1 asks for the old path
function findUtility(given) {
  if (process.env.AL_FEED_IN_MAIN === '1') return null;
  if (given !== undefined) return given;
  try { const u = require('electron').utilityProcess; return u && typeof u.fork === 'function' ? u : null; } catch (e) { return null; }
}
// the Mac, or any machine when a test asks for it (the engine runs on the null device off the Mac, task NB-R2)
// task NB N3 W6 part 1: Windows too (only the Windows Native Test build carries alengine.exe; any other Windows build says
// 'the engine is not in this build' as before); Linux stays for the checks only
const osOk = () => process.platform === 'darwin' || process.platform === 'win32' || process.env.AL_ENGINE_TEST === '1';

const EVENTS = ['volume', 'rate', 'buffer', 'exclusive', 'devices', 'default-output', 'format', 'sound-connected', 'sound-disconnected', 'stopped', 'restarted', 'gave-up', 'editor', 'pluglatency', 'bounce', 'meters', 'rec', 'key', 'vxk', 'xsg', 'plug'];   // plug: task VRC (alengine 1.55), a plug-in's gesture / restart / preset (the device panel reads its values again)   // xsg: task NP 21 (alengine 0.69), user and script devices' read-outs   // vxk: task NP 13b (alengine 0.61), the Mouth Kit's hits and input level   // key: task NB N1, a key pressed in a plug-in window   // rec: alengine 0.16, a recording's peak blocks and problems   // task NB 0.9: a plug-in window closed, a plug-in's latency changed
const COMMANDS = new Set(['input', 'devices', 'formats', 'open', 'close', 'volume', 'mute', 'status', 'clock', 'play', 'stop', 'loop', 'plugins', 'plugstate', 'pluglist', 'plugrenew', 'plugparams', 'plugset', 'plugvals', 'plugpreset', 'editor', 'params', 'pmap', 'pv', 'ph', 'pgraph', 'pvsub', 'auto', 'bouncecancel', 'twobuf', 'played', 'tap', 'clips', 'caps', 'vxk', 'listen', 'where', 'click', 'eqspec', 'vxin', 'retro', 'cin']);   // cin: task NP 29 (alengine 1.14), the count-in's clicks for the next play   // retro: task NP 26 (alengine 0.98), the Capture panel's sound buffer (on, peaks; the file only through al:native-retro)   // vxin: task NP 25 (alengine 0.89), 'monitor' with mode "add" (the Voice's Live)   // click: task PW 5 (alengine 0.76), the metronome's click in the engine   // plugparams/plugset/plugvals/plugpreset: task VRC (alengine 1.55), VST3 parameters and presets on the device panel
//   // where: task NP 22 (alengine 0.73), the song's second heard now (MIDI clock and time code)   // listen: task NP 15b (alengine 0.62), the listening stage (Mono, Side, Swap, Dim) on what the project plays   // caps: task NP 13 (alengine 0.57), what the engine can do   // vxk: task NP 13b, a Mouth Kit track's gate, teaching and examples   // clips: task NB launch (alengine 0.56), a launched track's clips without a reload   // tap: task NB FX run 47, an analysis device's Reset   // played: task NB H29, the played-track rule   // twobuf: task NB H26, the two paths   // auto: the project's automation lanes (task NB, 30 Nov)   // params: live knobs into the playing project (task NB, 30 Nov)
// task NB, N4: VST3 scan, states, loaded instances
const LONG = { plugins: 300000, plugstate: 20000, editor: 20000, plugrenew: 20000 };   // editor: a big plug-in's window can take seconds to open   // the scan opens every bundle in a child process: up to minutes

// task NB, the bridge: where the project goes for the engine (one folder per run of the app) and the WAV writer
const os = require('os');
const PROJ_DIR = path.join(os.tmpdir(), 'audiolab-native-' + process.pid);
function wavFloat(file, sr, chans) {
  const nc = Math.max(1, Math.min(2, chans.length)), n = chans[0] ? chans[0].length : 0, data = Buffer.alloc(n * nc * 4), h = Buffer.alloc(44);
  for (let i = 0; i < n; i++) for (let c = 0; c < nc; c++) data.writeFloatLE(chans[c][i] || 0, (i * nc + c) * 4);
  h.write('RIFF', 0); h.writeUInt32LE(36 + data.length, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(3, 20); h.writeUInt16LE(nc, 22);
  h.writeUInt32LE(sr, 24); h.writeUInt32LE(sr * nc * 4, 28); h.writeUInt16LE(nc * 4, 32); h.writeUInt16LE(32, 34); h.write('data', 36); h.writeUInt32LE(data.length, 40);
  const tmp = file + '.part'; fs.writeFileSync(tmp, Buffer.concat([h, data])); fs.renameSync(tmp, file);
}
const safeKey = k => String(k).replace(/[^A-Za-z0-9_.-]/g, '_').slice(0, 80);
function writeProject(scene, bufs, written, name) {
  fs.mkdirSync(PROJ_DIR, { recursive: true });
  for (const b of Array.isArray(bufs) ? bufs : []) {
    if (!b || !b.key || !Array.isArray(b.ch) || !b.ch.length) continue;
    const k = safeKey(b.key), f = path.join(PROJ_DIR, k + '.wav');
    if (written.has(k) && fs.existsSync(f)) continue;
    const ch = b.ch.map(c => c instanceof Float32Array ? c : new Float32Array(c));
    wavFloat(f, Math.round(+b.sr || 48000), ch); written.add(k);
  }
  // clip files by key only: the page never names a path on this computer
  for (const n of (scene && scene.nodes) || []) for (const c of n.aclips || []) c.file = safeKey(c.key || c.file || '') + '.wav';
  // task NI: the Sampler's own sample, written above with the clips' files (bufs), by key only as they are
  for (const n of (scene && scene.nodes) || []) if (n.inst && typeof n.inst.sfile === 'string') n.inst = Object.assign({}, n.inst, { sfile: safeKey(n.inst.sfile) + '.wav' });
  // task CXS: Cortex models from the download store play from their files in app storage (absolute paths as mafile..mdfile)
  try { let CM; try { CM = require('./cortex-models'); } catch (e) { CM = require('./app/cortex-models.js'); } CM.fillScene(scene); } catch (e) { /* no store: built-in models only */ }
  // task CX-U3: models trained on this computer (ids mine-...) play from userData/cortex-train/mine
  try { let CT; try { CT = require('./cortex-train'); } catch (e) { CT = require('./app/cortex-train.js'); } CT.fillScene(scene); } catch (e) { /* no Train helper module */ }
  const p = path.join(PROJ_DIR, name || 'scene.json'), tmp = p + '.part';
  fs.writeFileSync(tmp, JSON.stringify(scene)); fs.renameSync(tmp, p);
  return p;
}

// task NB, export: the engine's 32-bit float stereo WAV back as two channels (its own header: data at byte 44)
function readBounce(file, whole) {   // whole: a recording (alengine 0.16): the file's length counts, its sizes may be unwritten after a crash
  const b = fs.readFileSync(file);
  if (b.length < 44 || b.toString('ascii', 0, 4) !== 'RIFF' || b.toString('ascii', 36, 40) !== 'data') throw new Error('not the engine\'s WAV');
  const n = Math.floor((whole ? b.length - 44 : Math.min(b.readUInt32LE(40), b.length - 44)) / 8), L = new Float32Array(n), R = new Float32Array(n);
  const al = (b.byteOffset + 44) % 4 === 0 ? b : Buffer.from(b), all = new Float32Array(al.buffer, al.byteOffset + 44, n * 2);
  for (let i = 0; i < n; i++) { L[i] = all[2 * i]; R[i] = all[2 * i + 1]; }
  return { L, R };
}

// task NB-R4b (review C6, RN6 1.4): the engine refuses a device volume louder than the device has been unless the
// command says confirm. Only the person at the Mac may give that: the page arrives through an update channel that is
// not signed, so the shell drops a confirm the page sends and asks in its own dialog, then sends confirm itself.
/* task NB N1 part 2 (the user, 3 Dec 22:55: plug-in windows "Inside the app, mixer style"): the page draws the frame and
   sends its hole in CSS px of the page (x, y from the page's top-left, page: true); the engine wants screen points with a
   top-left origin. Content bounds are Electron's (screen points of the page's area); zoom is webContents' zoom factor.
   task VF: the page sends page px (the viewport's CSS px, the page's own UI zoom already in them), so this one factor is the
   only conversion; the size answered (points) goes back to page px as cssW / cssH with the same factor (nbCss). */
function nbPageToScreen(r, cb, zoom) {
  const z = Number.isFinite(+zoom) && +zoom > 0 ? +zoom : 1;
  if (!r || !cb) return null;
  const n = k => Number.isFinite(+r[k]) ? +r[k] : NaN;
  const o = { x: Math.round((cb.x + n('x') * z) * 2) / 2, y: Math.round((cb.y + n('y') * z) * 2) / 2, w: Math.round(n('w') * z), h: Math.round(n('h') * z) };
  return [o.x, o.y, o.w, o.h].every(Number.isFinite) ? o : null;
}

function findDialog(given) {
  if (given !== undefined) return given;
  try { const d = require('electron').dialog; return d && typeof d.showMessageBox === 'function' ? d : null; } catch (e) { return null; }
}
async function askRaise(dialog, from, to, name) {
  if (!dialog) return false;
  const pc = x => Math.round(x * 1000) / 10 + ' %';
  try {
    const a = await dialog.showMessageBox({ type: 'warning', buttons: ['Make it louder', 'Keep it'], defaultId: 1, cancelId: 1, noLink: true,
      message: 'Raise ' + (name || 'the device') + "'s own volume from " + pc(from) + ' to ' + pc(to) + '?',
      detail: 'This is the volume of the DAC itself, before your amplifier, speakers or headphones. It is louder than this device has been, so Fortuan asks first.' });
    return !!a && a.response === 0;
  } catch (e) { return false; }
}

function setup({ ipcMain, app, utilityProcess, dialog }) {
  const DLG = findDialog(dialog);
  let eng = null, owner = null, port = null, starting = null;
  const UP = findUtility(utilityProcess);
  let feeder = null, feederId = 0, dog = null, engMissed = 0, engPinging = false; const feederRestarts = [];
  // crash recovery (research RN1, point 10): if the engine stops without being asked, start it again with the
  // last device and sound settings, at most 3 times a minute; then tell the page to go back to the web engine.
  let wanted = false, lastOpen = null, lastSound = null, lastProject = null; const restarts = [];
  const written = new Set();   // task NB: the audio clips already written for the engine
  const tap = { blocks: 0, frames: 0, firstAt: 0, lastAt: 0, worstGapMs: 0, notFloat: 0 };
  // task NB evport (docs/perf/later.md row 28): the meters go to the page on its own MessagePort, straight into the page's world
  // (no IPC hop through the preload and no contextBridge copy per event); every other event and any page without a port keep al:native-ev
  let evPort = null;   // { p: MessagePortMain, wc: the page that sent it }
  const tell = (ev, d) => {
    try {
      if (!owner || owner.isDestroyed()) return;
      if (ev === 'meters' && evPort && evPort.wc === owner) { try { evPort.p.postMessage(Object.assign({ ev }, d || {})); return; } catch (x) { evPort = null; } }
      owner.send('al:native-ev', Object.assign({ ev }, d || {}));
    } catch (e) { /* window gone */ }
  };
  ipcMain.on('al:nb-evport', e => {
    const p = e.ports && e.ports[0]; if (!p) return;
    if (evPort) try { evPort.p.close(); } catch (x) { /* gone */ }
    const me = { p, wc: e.sender }; evPort = me;
    p.on('close', () => { if (evPort === me) evPort = null; });
    // a reloaded page sends a new port (it replaces this one); a closed far end ends it
    p.start();
  });
  // task NB N1 part 2: the in-app plug-in panels follow the app's window (moved, resized) and hide with it (background, minimised)
  const nbFrames = new Map();   // key -> { o: the page's last frame command, w: its BrowserWindow }
  const nbCss = (r, wc) => {   // the plug-in's size in the page's CSS px (the engine answers screen points)
    try { const z = (wc && !wc.isDestroyed() && wc.getZoomFactor()) || 1; if (r && r.width > 0 && r.height > 0) { r.cssW = r.width / z; r.cssH = r.height / z; } } catch (e) { /* ignore */ }
    return r;
  };
  const nbFrameSend = (key, f) => {
    if (!eng || !f || !f.w || f.w.isDestroyed()) return Promise.resolve({ ok: false, error: 'the engine is not running' });
    let cb = null, z = 1;
    try { cb = f.w.getContentBounds(); z = f.w.webContents.getZoomFactor(); } catch (e) { /* gone */ }
    const s = nbPageToScreen(f.o, cb, z);
    if (!s) return Promise.resolve({ ok: false, error: 'the frame needs x, y, w and h as numbers' });
    if (process.platform === 'win32') {   // task NB N3 W4 part 2: 421Brain places windows in the screen's physical pixels on Windows
      try { const p = require('electron').screen.dipToScreenPoint({ x: s.x, y: s.y }); if (p && Number.isFinite(p.x) && Number.isFinite(p.y)) { s.x = p.x; s.y = p.y; } } catch (e) { /* keep DIPs */ }
    }
    return eng.send(Object.assign({ cmd: 'editor', action: 'frame', key, show: f.o.show !== false }, s)).then(r => nbCss(r, f.w.webContents));
  };
  let nbAppT = null;
  const nbAppNow = () => {
    let shown = false;
    try {
      const { BrowserWindow } = require('electron');
      const fw = BrowserWindow.getFocusedWindow();
      const any = [...nbFrames.values()].some(f => f.w && !f.w.isDestroyed() && f.w.isVisible() && !f.w.isMinimized());
      shown = !!fw && any;
    } catch (e) { /* ignore */ }
    return shown;
  };
  const nbAppSend = shown => {
    eng.send({ cmd: 'editor', action: 'app', shown }).catch(() => {});
    if (shown) for (const [k, f] of nbFrames) nbFrameSend(k, f).catch(() => {});
  };
  const nbAppSoon = () => {   // one 'app' line after the focus settles (a blur then a focus between the app's own windows)
    // task VSB (Ilja, 17 Dec 2026: "when I come from another desktop ... the VST appears black again for like half a second"): the app
    // back in front shows the plug-ins at once; only hiding waits the 60 ms (a blur that a focus follows changes nothing)
    if (eng && nbFrames.size && nbAppNow()) { if (nbAppT) { clearTimeout(nbAppT); nbAppT = null; } nbAppSend(true); return; }
    if (nbAppT) return;
    nbAppT = setTimeout(() => {
      nbAppT = null;
      if (!eng || !nbFrames.size) return;
      nbAppSend(nbAppNow());
    }, 60);
  };
  const nbWatched = new WeakSet();
  const nbWatch = w => {
    if (!w || nbWatched.has(w)) return; nbWatched.add(w);
    const follow = () => { for (const [k, f] of nbFrames) if (f.w === w) nbFrameSend(k, f).catch(() => {}); };
    for (const ev of ['move', 'resize', 'enter-full-screen', 'leave-full-screen']) w.on(ev, follow);
    for (const ev of ['blur', 'focus', 'hide', 'show', 'minimize', 'restore']) w.on(ev, nbAppSoon);
  };
  try { app.on('did-become-active', nbAppSoon); app.on('did-resign-active', nbAppSoon); } catch (e) { /* not the Mac */ }
  const closePort = () => {
    if (port === 'feeder') { port = null; if (feeder) try { feeder.proc.postMessage({ type: 'disconnect' }); } catch (e) { /* gone */ } return; }
    if (port) { try { port.close(); } catch (e) { /* ignore */ } port = null; }
  };

  async function start(sender) {
    owner = sender;
    if (eng) return { ok: true, already: true, pid: eng.pid };
    if (starting) return starting;
    const exe = enginePath(app), Bridge = loadBridge();
    if (!osOk() || !exe || !Bridge) return { ok: false, error: !osOk() ? 'the native engine runs on a Mac or Windows only' : !exe ? 'the engine is not in this build' : 'the bridge is not in this build' };
    starting = (async () => {
      const e = new Bridge(exe);
      for (const n of EVENTS) e.on(n, m => { if (n === 'editor' && m && m.open === false) nbFrames.delete(String(m.key || '')); if (n === 'editor' && m && m.inApp) nbCss(m, owner); tell(n, m); });   // task NB N1 part 2: a closed panel stops following
      e.on('stopped', m => { if (eng === e) { eng = null; if (wanted) recover(m); else closePort(); } });
      try { const r = await e.start(); eng = e; engMissed = 0; e.canPing = !!(r && r.ping); return Object.assign({ ok: true, feeder: !!UP }, r); }   // task OVS: alengine 1.49 answers 'ping' at once
      catch (x) { return { ok: false, error: String(x && x.message || x) }; }
      finally { starting = null; }
    })();
    return starting;
  }

  async function recover(m) {
    const now = Date.now();
    while (restarts.length && now - restarts[0] > 60000) restarts.shift();
    if (restarts.length >= 3) { wanted = false; stopDog(); closePort(); killFeeder(); tell('gave-up', { reason: 'the engine stopped 3 times in a minute', code: m && m.code }); return; }
    restarts.push(now);
    const r = await start(owner);
    let ok = !!r.ok;
    if (ok && lastOpen) ok = !!(await eng.send(Object.assign({}, lastOpen, { cmd: 'open' }))).ok;
    if (ok && lastProject) ok = !!(await eng.send({ cmd: 'project', path: lastProject })).ok;   // task NB: the project again (the page sends play)
    if (ok && lastSound) ok = !!(await openSound(lastSound)).ok;   // refused if the device came back at another rate: then gave-up below
    tell('restarted', { ok, attempt: restarts.length, code: m && m.code });
    if (!ok) { wanted = false; stopDog(); closePort(); killFeeder(); tell('gave-up', { reason: 'the engine could not be started again' }); }
  }

  // ---- the feeder (task NB-R3) ----
  function feederStart() {
    const proc = UP.fork(FEEDER, [], { serviceName: 'Fortuan sound feeder', stdio: 'ignore' });
    const F = { proc, waiters: new Map(), connectWait: null, missed: 0, stats: null, closed: 0 };
    proc.on('message', m => {
      if (!m) return;
      if (m.type === 'pong') { F.stats = m.stats; const w = F.waiters.get(m.id); if (w) { F.waiters.delete(m.id); w(m.stats); } }
      else if (m.type === 'connected') { const w = F.connectWait; F.connectWait = null; if (w) w(m); }
      else if (m.type === 'closed') F.closed++;
    });
    proc.on('exit', code => {
      for (const w of F.waiters.values()) w(null); F.waiters.clear();
      if (F.connectWait) { F.connectWait({ ok: false, error: 'the feeder stopped' }); F.connectWait = null; }
      if (feeder === F) { feeder = null; if (wanted && !F.killed) restartFeeder('the feeder stopped (code ' + code + ')'); }
    });
    feeder = F;
    return F;
  }
  function pingFeeder(F, ms) {
    return new Promise(res => {
      const id = ++feederId; F.waiters.set(id, res);
      setTimeout(() => { if (F.waiters.delete(id)) res(null); }, ms);
      try { F.proc.postMessage({ type: 'ping', id }); } catch (e) { F.waiters.delete(id); res(null); }
    });
  }
  function feederConnect(F, p, so) {
    return new Promise(res => {
      F.connectWait = res;
      setTimeout(() => { if (F.connectWait === res) { F.connectWait = null; res({ ok: false, error: 'the feeder did not answer' }); } }, 5000);
      F.proc.postMessage({ type: 'connect', path: p, rate: so.pageRate, queueMs: so.queueMs });
    });
  }
  function killFeeder() {
    const F = feeder; feeder = null;
    if (!F) return;
    F.killed = true; const pid = F.proc.pid;
    try { F.proc.kill(); } catch (e) { /* gone */ }
    // a hung (or stopped) process may not act on the polite signal
    if (pid) { const t = setTimeout(() => { try { process.kill(pid, 0); process.kill(pid, 'SIGKILL'); } catch (e) { /* gone */ } }, 500); if (t.unref) t.unref(); }
  }
  async function restartFeeder(why) {
    killFeeder();
    const now = Date.now();
    while (feederRestarts.length && now - feederRestarts[0] > 60000) feederRestarts.shift();
    if (feederRestarts.length >= 3) { wanted = false; closePort(); stopDog(); killFeeder(); tell('gave-up', { reason: 'the sound feeder stopped 3 times in a minute' }); return; }
    feederRestarts.push(now);
    feederStart();
    let ok = true;
    if (eng && lastSound) ok = !!(await openSound(lastSound)).ok;
    tell('feeder-restarted', { ok, why, attempt: feederRestarts.length, needPort: true });
  }
  // opens the engine's sound socket and connects the feeder (or this process) to it
  async function openSound(so) {
    if (!UP) return eng.startSound(so);
    const r = await eng.startSound(so, { connect: false });
    if (!r.ok) return r;
    const F = feeder || feederStart();
    const c = await feederConnect(F, r.path, so);
    if (!c.ok) return { ok: false, error: 'the sound feeder could not connect: ' + c.error };
    const o = Object.assign({}, r, { feeder: true, queueFrames: c.queueFrames }); delete o.path;
    return o;
  }
  // the watchdog: once a second while the engine is wanted
  function startDog() {
    if (dog) return;
    dog = setInterval(async () => {
      const F = feeder;
      if (F && (lastSound || port === 'feeder')) {
        const st = await pingFeeder(F, 900);
        if (feeder === F) { if (st) F.missed = 0; else if (++F.missed >= 3) restartFeeder('no answer for 3 s'); }
      }
      if (eng && !engPinging) {
        const e = eng; engPinging = true;
        // task OVS (14 Dec 2026, bench B1 on Ilja's Intel MacBook): 'status' waits behind every command (a project load takes seconds
        // on a slow Mac) and the device lock, so a busy engine that still played was killed after 3 s and, three times a minute,
        // given up for the session. alengine 1.49 answers 'ping' from its line reader at once: kill only an engine that is really
        // hung, its device callback stuck for over 3 s ("stuck", twice in a row) or no ping answer for 6 s (the process frozen).
        const r = await e.send({ cmd: e.canPing ? 'ping' : 'status' }, 900);
        engPinging = false;
        if (eng === e) {
          const lost = r && r.error === 'no answer', stuck = !!(r && r.stuck);
          if (e.canPing) {
            if (lost || stuck) engMissed++; else engMissed = 0;
            if ((stuck && engMissed >= 2) || engMissed >= 6) { const n = engMissed; engMissed = 0; tell('engine-hung', { missed: n, stuck, inCbMs: r && r.inCbMs, cmd: r && r.cmd }); try { e.proc.kill('SIGKILL'); } catch (x) { /* gone */ } }
          } else if (lost) {
            if (++engMissed >= 3) { engMissed = 0; tell('engine-hung', { missed: 3 }); try { e.proc.kill('SIGKILL'); } catch (x) { /* gone */ } }
          } else engMissed = 0;
        }
      }
    }, 1000);
    if (dog.unref) dog.unref();
  }
  function stopDog() { if (dog) { clearInterval(dog); dog = null; } }

  ipcMain.handle('al:native-available', () => { const a = availability(app, UP); return { mac: a.mac, engine: a.engine, bridge: a.bridge, feeder: a.feeder }; });
  // task NB: AL_NATIVE_SELFCHECK=<file> writes what the packaged app can load and quits (native-app.yml fails the build on a false)
  if (process.env.AL_NATIVE_SELFCHECK && app) {
    try { fs.writeFileSync(process.env.AL_NATIVE_SELFCHECK, JSON.stringify(availability(app, UP), null, 2)); } catch (e) { console.error('native selfcheck', e); }
    setTimeout(() => { try { app.exit(0); } catch (e) { process.exit(0); } }, 200);
  }
  ipcMain.handle('al:native-start', async e => { const r = await start(e.sender); if (r.ok) { wanted = true; startDog(); } return r; });
  // task NB, live notes: keys, bend and controllers straight to the engine's input, fire and forget (lowest delay)
  ipcMain.on('al:native-live', (e, o) => {
    if (!eng || typeof eng.post !== 'function' || !o || typeof o !== 'object') return;
    const t = String(o.t || ''); if (!/^(on|off|cc|bend|press|panic)$/.test(t)) return;
    eng.post({ cmd: 'live', n: String(o.n || '').slice(0, 47), t, p: +o.p || 0, v: Number.isFinite(+o.v) ? +o.v : 0 });
  });
  // task VE3 (the value engine, alengine 1.42): values by handle straight to the engine's parameter table, fire and forget, as
  // live notes. { gen, e: [h, base, raw, ...] } (raw null = through the handle's scale map) becomes the engine's 'pv' line (numbers
  // with spaces between them, no JSON for the engine to read); { gen, h, on } becomes 'ph' (the hand holds a parameter). The
  // handles come from 'pmap', an ordinary answered command (al:native-cmd).
  // task VE7 (alengine 1.45): { gen, x: [x, v, ...] } on the same channel is 'px'; the graph itself ('pgraph') is an answered command.
  ipcMain.on('al:native-pv', (e, o) => {
    if (!eng || typeof eng.post !== 'function' || !o || typeof o !== 'object') return;
    const gen = Math.floor(+o.gen); if (!(gen >= 0)) return;
    if (o.e && typeof o.e.length === 'number') {
      const a = o.e, n = Math.min(a.length - a.length % 3, 3 * 4096); let t = '';
      for (let i = 0; i < n; i += 3) {
        const h = Math.floor(+a[i]), b = +a[i + 1], r = a[i + 2] == null ? NaN : +a[i + 2];
        if (!(h >= 0) || h > 65535 || !Number.isFinite(b)) continue;
        t += (t ? ' ' : '') + h + ' ' + b + ' ' + (Number.isFinite(r) ? r : '-');
      }
      if (t) eng.post({ cmd: 'pv', gen, e: t });
    } else if (o.x && typeof o.x.length === 'number') {   // task VE7 (alengine 1.45): external sources' numbers { gen, x: [x, v, ...] } become the engine's 'px' line
      const a = o.x, n = Math.min(a.length - a.length % 2, 2 * 4096); let t = '';
      for (let i = 0; i < n; i += 2) {
        const x = Math.floor(+a[i]), v = +a[i + 1];
        if (!(x >= 0) || x > 4095 || !Number.isFinite(v)) continue;
        t += (t ? ' ' : '') + x + ' ' + v;
      }
      if (t) eng.post({ cmd: 'px', gen, e: t });
    } else if (o.h != null) {
      const h = Math.floor(+o.h); if (h >= 0 && h <= 65535) eng.post({ cmd: 'ph', gen, h, on: o.on ? 1 : 0 });
    }
  });
  // task NP 23 (alengine 0.77): live MPE, a channel's note with its own bend (semitones) and pressure, fire and forget
  ipcMain.on('al:native-mpe', (e, o) => {
    if (!eng || typeof eng.post !== 'function' || !o || typeof o !== 'object') return;
    const t = String(o.t || ''); if (!/^(on|off|bend|press)$/.test(t)) return;
    const c = Math.max(0, Math.min(15, Math.round(+o.c || 0)));
    eng.post({ cmd: 'mpe', n: String(o.n || '').slice(0, 47), t, c, p: +o.p || 0, v: Number.isFinite(+o.v) ? +o.v : 0 });
  });
  ipcMain.handle('al:native-cmd', async (e, name, o) => {
    if (!COMMANDS.has(name)) return { ok: false, error: 'unknown command' };
    if (!eng) return { ok: false, error: 'the engine is not running' };
    const oo = Object.assign({}, o && typeof o === 'object' ? o : {});
    delete oo.req; delete oo.confirm;   // task NB-R4b: the bridge numbers requests; only the shell's own dialog confirms a louder volume
    if (name === 'editor' && oo.action === 'frame' && oo.page) {   // task NB N1 part 2: the page's hole, in page px
      let w = null; try { w = require('electron').BrowserWindow.fromWebContents(e.sender); } catch (x) { /* ignore */ }
      const key = String(oo.key || ''); const f = { o: oo, w };
      nbFrames.set(key, f); nbWatch(w);
      return nbFrameSend(key, f);
    }
    if (name === 'editor' && oo.action === 'size' && oo.page) {   // task VF: the frame's corner grip, in page px: the plug-in's view size in points
      let z = 1; try { z = e.sender.getZoomFactor() || 1; } catch (x) { /* ignore */ }
      const w = Math.round(+oo.w * z), h = Math.round(+oo.h * z);
      if (!Number.isFinite(w) || !Number.isFinite(h)) return { ok: false, error: 'the size needs w and h as numbers' };
      return eng.send({ cmd: 'editor', action: 'size', key: String(oo.key || ''), w, h }).then(r => nbCss(r, e.sender));
    }
    if (name === 'editor' && oo.action === 'close') nbFrames.delete(String(oo.key || ''));
    if (name === 'retro') { delete oo.out; delete oo.n; }   // task NP 26: only the shell names a file (al:native-retro)
    let r = await eng.send(Object.assign({}, oo, { cmd: name }), LONG[name]);
    if (name === 'editor' && r && r.inApp) nbCss(r, e.sender);
    if (name === 'volume' && r.needsConfirm && eng) {
      const st = await eng.send({ cmd: 'status' });
      if (await askRaise(DLG, r.value, +oo.value, st && st.device)) r = eng ? await eng.send(Object.assign({}, oo, { cmd: 'volume', confirm: true })) : r;
      else r = Object.assign({}, r, { declined: true });
    }
    if (name === 'open' && r.ok) lastOpen = Object.assign({}, o, r.uid ? { uid: r.uid } : {});
    if (name === 'close') lastOpen = null;
    if (name === 'status') {
      if (UP) { const F = feeder, st = F ? (await pingFeeder(F, 500)) || F.stats : null; r.tap = Object.assign({ path: 'feeder', feederPid: F ? F.proc.pid : 0, feederRestarts: feederRestarts.length }, st || {}); }
      else r.tap = Object.assign({ path: 'main' }, tap, { fedFrames: eng.fed });
    }
    return r;
  });
  ipcMain.handle('al:native-sound', async (e, o) => {
    if (!eng) return { ok: false, error: 'the engine is not running' };
    Object.assign(tap, { blocks: 0, frames: 0, firstAt: 0, lastAt: 0, worstGapMs: 0, notFloat: 0 });
    o = o || {};
    // task NB-R2: pageRate (the page's AudioContext rate) is required; the engine refuses a rate that is not the device's
    const so = { prefillMs: +o.prefillMs || 40, highMs: +o.highMs || 120, clock: o.clock === 'follow' ? 'follow' : 'exact', limitPpm: Math.min(20000, Math.max(100, +o.limitPpm || 2000)), pageRate: +o.pageRate || 0, queueMs: Math.min(2000, Math.max(20, +o.queueMs || 250)) };
    const r = await openSound(so); if (r.ok) lastSound = so;
    return r;
  });
  // task NB, the bridge: the project for the engine to play
  ipcMain.handle('al:native-project', async (e, scene, bufs) => {
    if (!eng) return { ok: false, error: 'the engine is not running' };
    if (!scene || typeof scene !== 'object' || !Array.isArray(scene.nodes)) return { ok: false, error: 'not a scene' };
    let p; try { p = writeProject(scene, bufs, written); } catch (x) { return { ok: false, error: 'could not write the project for the engine: ' + (x && x.message || x) }; }
    const r = await eng.send({ cmd: 'project', path: p }, 30000);
    if (r.ok) lastProject = p;
    return r;
  });
  // task CPP (alengine 1.65): a job of the page's maths run by the engine (waveform analysis first). src = { key, sr, ch }: the
  // audio by its key; ch (the channels) only when this shell has not written that key yet (then it is written once, as for the
  // project, and the project send later finds it). The answer's parts come back as Float32Arrays by name.
  // task CPP stage 2 (alengine 1.66): hits, listen, map. src.tmp: audio that belongs to no project buffer (a sample being listened to,
  // a loudness map piece), written to a temporary file and removed after the job
  const JOB_KINDS = new Set(['wave', 'hits', 'listen', 'map', 'warp', 'cx', 'a2m', 'cpe']);   // task CPP stage 3 (alengine 1.67): warp; 3b (1.68): cx; 4 (1.69): a2m, cpe let jobN = 0;
  ipcMain.handle('al:native-job', async (e, kind, src, o) => {
    if (!eng) return { ok: false, error: 'the engine is not running' };
    kind = String(kind || ''); if (!JOB_KINDS.has(kind)) return { ok: false, error: 'unknown job' };
    src = src && typeof src === 'object' ? src : {}; o = o && typeof o === 'object' ? o : {};
    const tmp = !!src.tmp, k = tmp ? 'tmp' : safeKey(String(src.key || '')); if (!k) return { ok: false, error: 'the audio key is missing' };
    const n = ++jobN, f = tmp ? path.join(os.tmpdir(), 'fortuan-job-' + process.pid + '-' + n + '.wav') : path.join(PROJ_DIR, k + '.wav');
    try {
      fs.mkdirSync(PROJ_DIR, { recursive: true });
      if (tmp || !(written.has(k) && fs.existsSync(f))) {
        if (!Array.isArray(src.ch) || !src.ch.length) return { ok: false, error: 'unknown audio', need: true };
        wavFloat(f, Math.round(+src.sr || 48000), src.ch.map(c => c instanceof Float32Array ? c : new Float32Array(c))); if (!tmp) written.add(k);
      }
    } catch (x) { return { ok: false, error: 'could not write the audio for the engine: ' + (x && x.message || x) }; }
    const out = path.join(PROJ_DIR, 'job-' + process.pid + '-' + n + '.f32'), msg = { cmd: 'ajob', kind, in: f, out };
    // the job's own settings: short plain names, numbers and switches only
    for (const [nm, v] of Object.entries(o)) {
      if (!/^[a-z][a-z0-9]{0,5}$/.test(nm) || nm === 'in' || nm === 'out' || nm === 'cmd' || nm === 'kind' || nm === 'req') continue;
      if (typeof v === 'boolean') msg[nm] = v; else if (typeof v === 'string' && /^[-\w.,+ ]*$/.test(v.slice(0, 64)) && v.length < 32e6) msg[nm] = v;
      else if (Number.isFinite(+v) && v !== null && v !== '') msg[nm] = +v;
    }
    const r = await eng.send(msg, 600000);
    try {
      if (!r || !r.ok) return r || { ok: false, error: 'no answer' };
      const parts = {};
      if ((r.parts || []).length) {
        const b = fs.readFileSync(out), all = new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); let at = 0;
        for (const [nm, len] of r.parts) { parts[nm] = all.slice(at, at + len); at += len; }
      }
      return { ok: true, kind, ms: r.ms, frames: r.frames, ch: r.ch, sr: r.sr, parts, res: r.res };
    } catch (x) { return { ok: false, error: 'could not read the job back: ' + (x && x.message || x) }; }
    finally { try { fs.unlinkSync(out); } catch (x) { /* gone */ } if (tmp) try { fs.unlinkSync(f); } catch (x) { /* gone */ } }
  });
  // task NB, export: the page's scene (written fresh, the playing project stays), rendered offline by the engine
  ipcMain.handle('al:native-bounce', async (e, scene, bufs, o) => {
    if (!eng) return { ok: false, error: 'the engine is not running' };
    if (!scene || typeof scene !== 'object' || !Array.isArray(scene.nodes)) return { ok: false, error: 'not a scene' };
    o = o && typeof o === 'object' ? o : {};
    let p; try { p = writeProject(scene, bufs, written, 'bounce.json'); } catch (x) { return { ok: false, error: 'could not write the project for the engine: ' + (x && x.message || x) }; }
    const out = path.join(PROJ_DIR, 'bounce-' + Date.now() + '.wav');
    const msg = { cmd: 'bounce', scene: p, out, from: Math.max(0, +o.from || 0), to: +o.to || 0, tail: Math.max(0, Math.min(60, +o.tail || 0)) };
    if (+o.rate > 0) msg.rate = Math.round(+o.rate);
    if (typeof o.auto === 'string') msg.auto = o.auto;
    // task VE7 (alengine 1.45): the export's own parameter table, values and modulation graph (the same value law as live)
    if (typeof o.pmap === 'string') { msg.pmap = o.pmap; if (+o.pgen >= 0) msg.pgen = Math.floor(+o.pgen); }
    if (typeof o.pv === 'string') msg.pv = o.pv;
    if (typeof o.pgraph === 'string') msg.pgraph = o.pgraph;
    const r = await eng.send(msg, 1800000);
    if (!r.ok) return r;
    try { const ch = readBounce(r.path); const a = Object.assign({}, r, ch); delete a.path; return a; }
    catch (x) { return { ok: false, error: 'could not read the export back: ' + (x && x.message || x) }; }
    finally { try { fs.unlinkSync(r.path); } catch (x) { /* gone */ } }
  });
  // task NP 26 (alengine 0.98): the last sec seconds of the engine's sound buffer, read back as two channels (the file is the
  // shell's, in the project folder, and goes at once)
  ipcMain.handle('al:native-retro', async (e, o) => {
    if (!eng) return { ok: false, error: 'the engine is not running' };
    o = o && typeof o === 'object' ? o : {};
    const sec = Math.max(0, Math.min(600, +o.sec || 0)); if (!(sec > 0)) return { ok: false, error: 'sec: the seconds to keep' };
    try { fs.mkdirSync(PROJ_DIR, { recursive: true }); } catch (x) { /* there */ }
    const out = path.join(PROJ_DIR, 'retro-' + Date.now() + '.wav');
    const st = await eng.send({ cmd: 'retro' }); if (!st || !st.ok) return st || { ok: false, error: 'no answer' };
    const r = await eng.send({ cmd: 'retro', out, n: Math.round(sec * (+st.rate || 48000)) }, 30000);
    if (!r || !r.ok) { try { fs.unlinkSync(out); } catch (x) { /* none */ } return r || { ok: false, error: 'no answer' }; }
    try { const ch = readBounce(r.path); return { ok: true, rate: +r.fileRate || +st.rate || 48000, frames: ch.L.length, L: ch.L, R: ch.R }; }
    catch (x) { return { ok: false, error: 'could not read the sound buffer back: ' + (x && x.message || x) }; }
    finally { try { fs.unlinkSync(r.path); } catch (x) { /* gone */ } }
  });
  // task NB, recording (alengine 0.12): armed audio tracks record through the engine's input. on: arm (opens the input:
  // the one named like the page's chosen input, else the default); off: the takes, read back and removed
  // alengine 0.16 (R1): the takes are kept in the settings folder's Recordings, one folder per recording
  const REC_ROOT = (() => { try { return path.join(app.getPath('userData'), 'Recordings'); } catch (x) { return path.join(PROJ_DIR, 'Recordings'); } })();
  let recDir = null;
  const sideOf = w => w.replace(/\.wav$/i, '.json');
  const readSide = f => { try { return JSON.parse(fs.readFileSync(f, 'utf8')); } catch (x) { return null; } };
  const writeSide = (f, j) => { try { fs.writeFileSync(f, JSON.stringify(j) + '\n'); } catch (x) { /* read-only */ } };
  const inRoot = w => { const r = path.resolve(String(w || '')); return r.startsWith(path.resolve(REC_ROOT) + path.sep) && /\.wav$/i.test(r) ? r : null; };
  // the sidecars of one folder (or every folder) that a crash left open
  function recOpenTakes(dirs) {
    const out = [];
    for (const d of dirs) {
      let fl = []; try { fl = fs.readdirSync(d); } catch (x) { continue; }
      for (const f of fl) {
        if (!f.endsWith('.json')) continue;
        const j = readSide(path.join(d, f)); if (!j || !j.open || j.recovered) continue;
        const w = path.join(d, f.replace(/\.json$/, '.wav')); let sz = 0; try { sz = fs.statSync(w).size; } catch (x) { continue; }
        const frames = Math.floor(Math.max(0, sz - 44) / 8); if (frames < 2400) continue;
        out.push({ wav: w, id: String(j.id || ''), name: String(j.name || ''), project: String(j.project || ''), beat: +j.beat || 0, rate: +j.rate || 48000, frames, time: +j.time || 0 });
      }
    }
    return out;
  }
  try {   // tidy: recordings older than 7 days go
    for (const d of fs.readdirSync(REC_ROOT)) { const p = path.join(REC_ROOT, d); try { if (Date.now() - fs.statSync(p).mtimeMs > 7 * 864e5) fs.rmSync(p, { recursive: true, force: true }); } catch (x) { /* busy */ } }
  } catch (x) { /* none yet */ }
  ipcMain.handle('al:native-rec-list', async () => {
    let ds = []; try { ds = fs.readdirSync(REC_ROOT).map(d => path.join(REC_ROOT, d)).filter(d => d !== recDir); } catch (x) { /* none */ }
    return { ok: true, takes: recOpenTakes(ds) };
  });
  ipcMain.handle('al:native-rec-load', async (e, w) => {
    const f = inRoot(w); if (!f) return { ok: false, error: 'not a recording' };
    try { const ch = readBounce(f, true); const sf = sideOf(f), j = readSide(sf) || {}; j.recovered = true; j.open = false; writeSide(sf, j); return { ok: true, L: ch.L, R: ch.R, rate: +j.rate || 48000 }; }
    catch (x) { return { ok: false, error: String(x && x.message || x) }; }
  });
  ipcMain.handle('al:native-rec-forget', async (e, w) => { const f = inRoot(w); if (!f) return { ok: false }; const sf = sideOf(f), j = readSide(sf); if (j) { j.recovered = true; writeSide(sf, j); } return { ok: true }; });
  ipcMain.handle('al:native-record', async (e, o) => {
    o = o && typeof o === 'object' ? o : {};
    if (!o.on) {
      const r = eng ? await eng.send({ cmd: 'record', off: true }, 20000) : { ok: false, error: 'the engine is not running' };
      const d = recDir; recDir = null;
      let list = r.ok ? (r.takes || []).map(t => ({ id: String(t.id), beat: +t.beat, rate: +t.rate, frames: +t.frames, wav: t.path })) : [];
      if (!r.ok && d) list = recOpenTakes([d]);   // the engine crashed or hung: its takes are on disk
      if (!r.ok && !list.length) return r;
      const takes = [];
      for (const t of list) {
        try { const ch = readBounce(t.wav, !r.ok); takes.push({ id: t.id, beat: t.beat, rate: t.rate, frames: ch.L.length, L: ch.L, R: ch.R, file: t.wav }); if (!r.ok) { const sf = sideOf(t.wav), j = readSide(sf); if (j) { j.open = false; j.recovered = true; writeSide(sf, j); } } }
        catch (x) { takes.push({ id: t.id, error: 'could not read the take back: ' + (x && x.message || x) }); }
      }
      return { ok: true, takes, overruns: r.overruns || 0, drop: r.drop || 0, disk: r.disk || 0, stall: r.stall || 0, input: r.input || 0, fromDisk: !r.ok };
    }
    if (!eng) return { ok: false, error: 'the engine is not running' };
    const tracks = (Array.isArray(o.tracks) ? o.tracks : []).slice(0, 64).map(t => ({ id: String(t && t.id || ''), name: String(t && t.name || '').slice(0, 80), ch: (Array.isArray(t && t.ch) ? t.ch : [0, 1]).slice(0, 2).map(c => Math.max(0, Math.min(63, Math.floor(+c || 0)))) }));
    if (!tracks.length) return { ok: false, error: 'no armed audio track' };
    const st = new Date(), z = n => String(n).padStart(2, '0');
    const dir = path.join(REC_ROOT, st.getFullYear() + '-' + z(st.getMonth() + 1) + '-' + z(st.getDate()) + ' ' + z(st.getHours()) + '.' + z(st.getMinutes()) + '.' + z(st.getSeconds()) + '-' + process.pid);
    try { fs.mkdirSync(dir, { recursive: true }); } catch (x) { return { ok: false, error: 'no folder for the takes: ' + (x && x.message || x) }; }
    recDir = dir;
    const msg = { cmd: 'record', dir, project: String(o.project || '').slice(0, 120), tracks: JSON.stringify(tracks) };
    const want = String(o.name || '').trim().toLowerCase();
    if (want) {   // the page's input is a browser device: the engine's device of the same name
      const d = await eng.send({ cmd: 'devices' });
      const hit = (d && d.devices || []).find(x => x.inChannels > 0 && x.name && (want.includes(x.name.toLowerCase()) || x.name.toLowerCase().includes(want)));
      if (hit && hit.uid) msg.uid = hit.uid;
    }
    const r = await eng.send(msg, 10000);
    if (!r || !r.ok) { recDir = null; try { fs.rmdirSync(dir); } catch (x) { /* not empty */ } }
    return r;
  });
  // alengine 0.17 (task NB, the user's H22 pick R3): input monitoring per track through the engine. o = { tracks:
  // [{ id, ch: [0, 1] | [0], mode: 'in' | 'auto', armed }], name (the page's input, matched by name like record's) }
  ipcMain.handle('al:native-monitor', async (e, o) => {
    o = o && typeof o === 'object' ? o : {};
    if (!eng) return { ok: false, error: 'the engine is not running' };
    const tracks = (Array.isArray(o.tracks) ? o.tracks : []).slice(0, 64).map(t => ({ id: String(t && t.id || '').slice(0, 47), mode: t && t.mode === 'auto' ? 'auto' : 'in', armed: !!(t && t.armed), ch: (Array.isArray(t && t.ch) ? t.ch : [0, 1]).slice(0, 2).map(c => Math.max(0, Math.min(63, Math.floor(+c || 0)))) })).filter(t => t.id);
    const msg = { cmd: 'monitor', tracks: JSON.stringify(tracks) };
    const want = String(o.name || '').trim().toLowerCase();
    if (want && tracks.length) {
      const d = await eng.send({ cmd: 'devices' });
      const hit = (d && d.devices || []).find(x => x.inChannels > 0 && x.name && (want.includes(x.name.toLowerCase()) || x.name.toLowerCase().includes(want)));
      if (hit && hit.uid) msg.uid = hit.uid;
    }
    return eng.send(msg, 10000);
  });
  ipcMain.handle('al:native-silence', async () => { closePort(); lastSound = null; if (eng) { eng.stopSound(); return eng.silence(); } return { ok: true }; });
  ipcMain.handle('al:native-stop', async () => { wanted = false; stopDog(); lastOpen = lastSound = lastProject = null; closePort(); killFeeder(); const e = eng; eng = null; if (e) await e.stop(); return { ok: true }; });
  // the far end of the page's worklet port
  ipcMain.on('al:native-port', e => {
    const p = e.ports && e.ports[0];
    if (!p) return;
    if (UP) {   // task NB-R3: the port goes on to the feeder (which drops its old port itself, keeping the socket); no block passes through this process
      const F = feeder || feederStart();
      try { F.proc.postMessage({ type: 'port' }, [p]); port = 'feeder'; } catch (x) { try { p.close(); } catch (y) { /* gone */ } }
      return;
    }
    closePort();
    port = p;
    port.on('message', m => {
      const d = m.data; let f;
      if (d instanceof Float32Array) f = d;
      else if (d instanceof ArrayBuffer) f = new Float32Array(d);
      else if (ArrayBuffer.isView(d)) f = new Float32Array(d.buffer, d.byteOffset, Math.floor(d.byteLength / 4));
      else { tap.notFloat++; return; }
      const now = Date.now();
      if (!tap.firstAt) tap.firstAt = now; else if (now - tap.lastAt > tap.worstGapMs) tap.worstGapMs = now - tap.lastAt;
      tap.lastAt = now; tap.blocks++; tap.frames += f.length / 2;
      if (eng) eng.feed(f);
    });
    port.on('close', () => { port = null; });
    port.start();
  });
  // Quitting (task NB, the user's report of 30 Nov: the test app did not quit): the engine is told to quit and the
  // shell waits for it at most 800 ms, then kills it (also a hung or crashed engine); the timers of EngineBridge.stop
  // would never run once this process has exited, so the waiting happens here, before it exits.
  let quitDone = false;
  app.on('will-quit', ev => {
    wanted = false; stopDog(); closePort(); killFeeder();
    const e = eng; eng = null;
    const p = e && e.proc;
    if (quitDone || !p) return;
    ev.preventDefault(); quitDone = true;
    let gone = false; p.once('exit', () => { gone = true; });
    let fin = false; const finish = () => { if (fin) return; fin = true; if (!gone) { try { p.kill('SIGKILL'); } catch (x) { /* gone */ } } setImmediate(() => app.quit()); };
    const t = setTimeout(finish, 800);
    try { e.stopSound(); p.stdin.write(JSON.stringify({ cmd: 'quit', req: 0 }) + '\n'); p.stdin.end(); } catch (x) { /* pipe gone */ }
    p.once('exit', () => { clearTimeout(t); finish(); });
  });
  return { enginePid: () => (eng && eng.proc ? eng.proc.pid : 0) };
}

module.exports = { setup, enginePath, writeProject, readBounce, PROJ_DIR, nbPageToScreen };   // writeProject, PROJ_DIR: task NB (tools/native-lab/nb_scene_check.py)
