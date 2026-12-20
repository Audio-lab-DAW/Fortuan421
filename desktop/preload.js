const { contextBridge, ipcRenderer, webUtils } = require('electron');
contextBridge.exposeInMainWorld('audiolabDesktop', {
  isDesktop: true,
  splStatus: (t) => ipcRenderer.send('al:spl-status', String(t || '').slice(0, 80)), splDone: () => ipcRenderer.send('al:spl-done'),   // task SPW
  splWin: (() => { try { return !!ipcRenderer.sendSync('al:spl-on'); } catch (e) { return false; } })(),   // task SPW: the start-up splash window is up
  platform: process.platform,
  sar: { status: () => ipcRenderer.invoke('al:sar-status'), arm: () => ipcRenderer.invoke('al:sar-arm'), settings: () => ipcRenderer.invoke('al:sar-settings'), relaunch: () => ipcRenderer.invoke('al:sar-relaunch') },   // task SAR: record computer audio (desktop/sar-capture.js)
  version: () => ipcRenderer.invoke('al:version'),
  files: { stat: (p) => ipcRenderer.invoke('al:file-stat', String(p)), read: (p, off, len) => ipcRenderer.invoke('al:file-read', String(p), +off || 0, +len || 0),
    saveDialog: (name, near) => ipcRenderer.invoke('al:save-dialog', String(name || ''), String(near || '')), openDialog: () => ipcRenderer.invoke('al:open-dialog'),
    saveBegin: (p) => ipcRenderer.invoke('al:save-begin', String(p)), saveWrite: (t, u) => ipcRenderer.invoke('al:save-write', String(t), u), saveCommit: (t, o) => ipcRenderer.invoke('al:save-commit', String(t), o || {}),
    saveAbort: (t) => ipcRenderer.invoke('al:save-abort', String(t)), sibling: (p) => ipcRenderer.invoke('al:save-sibling', String(p)), addRecent: (p) => ipcRenderer.invoke('al:add-recent', String(p)), backups: (p, id) => ipcRenderer.invoke('al:backups-list', String(p), String(id || '')),
    linkStat: (song, p) => ipcRenderer.invoke('al:link-stat', String(song || ''), String(p || '')), linkRead: (song, p, off, len) => ipcRenderer.invoke('al:link-read', String(song || ''), String(p || ''), +off || 0, +len || 0),
    linkLocate: (name) => ipcRenderer.invoke('al:link-locate', String(name || '')), linkSearch: (want) => ipcRenderer.invoke('al:link-search', want), linkAsk: (song, ps) => ipcRenderer.invoke('al:link-ask', String(song || ''), ps),
    pathOf: (f) => { try { return webUtils.getPathForFile(f) || ''; } catch (e) { return ''; } } },   // task PF P5b: linked samples   // task PF: read granted song files in ranges
  appName: () => ipcRenderer.invoke('al:app-name'),   // task NB: 'AudioLab Pro Developer Release' or 'AudioLab Pro Native Test'; task RN: 'Fortuan 4:2:1 Alpha'
  rnInfo: () => ipcRenderer.invoke('al:rn-info'),   // task RN: { app, name, copy, userData }; its presence also tells the page this shell is from task RN on
  checkForUpdates: () => ipcRenderer.invoke('al:check-updates'),
  applyUpdate: () => ipcRenderer.invoke('al:apply-update'),
  updateApplied: () => ipcRenderer.invoke('al:update-applied'),   // task UPD: { ok, want, got } after a page update, or null
  programVersion: () => ipcRenderer.invoke('al:program-version'),
  // developer setting "Load from folder": run index.html from a folder on disk and reload when it changes
  devFolder: { get: () => ipcRenderer.invoke('al:dev-folder-get'), set: (o) => ipcRenderer.invoke('al:dev-folder-set', o || {}) },
  // v0.172: the page shows its own update window and asks for plain results (no system dialogs)
  updateCheck: (o) => ipcRenderer.invoke('al:update-check', o || {}),
  updateStatus: () => ipcRenderer.invoke('al:update-status'),
  // task NB H25: the Native Test app's full updater: { nativeTest, installed: {page, engineVersion, protocol, shell}, feed, offered, decision: {kind, label, sub}, lines }
  nativeUpdateCheck: (o) => ipcRenderer.invoke('al:nu-check', o || {}),
  // H25 step 3: install the offered full build ({ tag, sha256, busy }), progress events, cancel the download, go back to the previous app
  nativeUpdateInstall: (o) => ipcRenderer.invoke('al:nu-install', o || {}),
  nativeUpdateCancel: () => ipcRenderer.invoke('al:nu-cancel'),
  nativeUpdateRollback: (o) => ipcRenderer.invoke('al:nu-rollback', o || {}),
  // task UPD: install({ prepare: true }) stops when the new app is ready; restart() puts it in place and quits once, without a second question
  nativeUpdateRestart: (o) => ipcRenderer.invoke('al:nu-restart', o || {}),
  onNativeUpdate: (cb) => { const f = (e, x) => { try { cb(x); } catch (err) { /* ignore */ } }; ipcRenderer.on('al:nu-ev', f); return () => ipcRenderer.removeListener('al:nu-ev', f); },
  updateApp: () => ipcRenderer.invoke('al:update-app'),
  installApp: (o) => ipcRenderer.invoke('al:install-app', o || {}),
  midiRelaunch: () => ipcRenderer.invoke('al:midi-relaunch'),   // task MAC: restart once when MIDI failed to start (macOS)
  midiRetried: () => ipcRenderer.invoke('al:midi-retried'),   // v0.207: Windows, install a downloaded new app now
  // torn-off projects in their own windows
  isFullScreen: () => ipcRenderer.invoke('al:is-fullscreen'),
  toggleFullScreen: () => ipcRenderer.invoke('al:toggle-fullscreen'),   // task SFS 3: the app's own full screen (same desktop on the Mac)
  onFullScreen: (cb) => { const f = (e, on) => { try { cb(!!on); } catch (err) { /* ignore */ } }; ipcRenderer.on('al:fullscreen', f); return () => ipcRenderer.removeListener('al:fullscreen', f); },
  displayHz: () => ipcRenderer.invoke('al:display-hz'),
  tear: (d) => ipcRenderer.invoke('al:tear', d),
  childData: () => ipcRenderer.invoke('al:child-data'),
  dock: (d) => ipcRenderer.invoke('al:dock', d),
  toMain: (m) => ipcRenderer.send('al:to-main', m),
  onDock: (cb) => ipcRenderer.on('al:dock', (e, d) => cb(d)),
  onFromChild: (cb) => ipcRenderer.on('al:from-child', (e, m) => cb(m)),
  onDockHover: (cb) => ipcRenderer.on('al:dock-hover', (e, h) => cb(h)),
  // v0.218: app activity. on(cb): { focused, visible, minimized } whenever the app or this window goes to the front or away; set({ playing, frozen }) lets the app save power
  activity: {
    on: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:activity', f); return () => ipcRenderer.removeListener('al:activity', f); },
    get: () => ipcRenderer.invoke('al:activity-get'),
    set: (s) => ipcRenderer.send('al:activity-set', { playing: !!(s && s.playing), frozen: !!(s && s.frozen) })
  },
  metrics: () => ipcRenderer.invoke('al:metrics'),
  // task BMK: the benchmark run's window steps: win('cover'|'min'|'restore', ms) -> true when done here
  bmk: { win: (a, ms) => ipcRenderer.invoke('al:bmk-win', String(a || ''), +ms || 0) },
  // task LT H14: the computer for the performance report (model, chip, cores, memory)
  sysInfo: () => ipcRenderer.invoke('al:sysinfo'),
  // task BMA: Lightest's half-resolution drawing on a Retina Mac (used from the next start) and the restart for it
  bmaScale: (v) => ipcRenderer.invoke('al:bma-scale', v === 0 || v === 1 ? v : undefined), bmaRestart: () => ipcRenderer.invoke('al:bma-restart'),
  // task PR2: the performance report, version 2: the graphics card, a Chromium trace of the recording, the report file (Downloads/Fortuan performance reports)
  perf: { gpuInfo: () => ipcRenderer.invoke('al:gpuinfo'), traceStart: (o) => ipcRenderer.invoke('al:trace-start', o && typeof o === 'object' ? { lean: !!o.lean, whole: !!o.whole } : undefined), traceStop: (n) => ipcRenderer.invoke('al:trace-stop', String(n || '')),
    save: (n, t, show) => ipcRenderer.invoke('al:perf-save', String(n || ''), String(t || ''), !!show), show: (f) => ipcRenderer.invoke('al:perf-show', String(f || '')) },
  // task MG1: the path to the native AudioLab (desktop/native-migrate.js). status(): { offer, due, laterAt, installed, busy, migrateDir };
  // export*: the page writes every project and setting into the folder the native app reads; install() downloads and checks; finish() installs and opens it.
  nativeMigrate: {
    status: () => ipcRenderer.invoke('al:mg-status'),
    later: () => ipcRenderer.invoke('al:mg-later'),
    prepare: () => ipcRenderer.invoke('al:mg-prepare'),
    exportBegin: (o) => ipcRenderer.invoke('al:mg-export-begin', o || {}),
    exportFile: (rel, data, kind) => ipcRenderer.invoke('al:mg-export-file', String(rel), data, String(kind || '')),
    exportEnd: (m) => ipcRenderer.invoke('al:mg-export-end', m || {}),
    install: () => ipcRenderer.invoke('al:mg-install'),
    finish: () => ipcRenderer.invoke('al:mg-finish'),
    cancel: () => ipcRenderer.invoke('al:mg-cancel'),
    open: () => ipcRenderer.invoke('al:mg-open'),
    reveal: (what) => ipcRenderer.invoke('al:mg-reveal', String(what || '')),
    on: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:mg-ev', f); return () => ipcRenderer.removeListener('al:mg-ev', f); }
  },
  // v0.203: the app icon picker in Settings (Ocean Yellow by default)
  listAppIcons: () => ipcRenderer.invoke('al:app-icons'),
  setAppIcon: (id) => ipcRenderer.invoke('al:set-app-icon', id),
  // task Z2: AI voices (desktop/voice-ai.js); the page checks for this object and asks for a new app when it is missing
  voiceAI: {
    status: () => ipcRenderer.invoke('al:vai-status'),
    download: () => ipcRenderer.invoke('al:vai-download'),
    embed: (x, ep, sh) => ipcRenderer.invoke('al:vai-embed', x, ep, sh),
    convert: (m) => ipcRenderer.invoke('al:vai-convert', m),
    voices: () => ipcRenderer.invoke('al:vai-voices'),
    saveVoice: (v) => ipcRenderer.invoke('al:vai-voice-save', v),
    getVoice: (id) => ipcRenderer.invoke('al:vai-voice-get', id),
    setVoice: (id, p) => ipcRenderer.invoke('al:vai-voice-set', id, p),
    delVoice: (id) => ipcRenderer.invoke('al:vai-voice-del', id),
    free: () => ipcRenderer.invoke('al:vai-free'),
    onProgress: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:vai-progress', f); return () => ipcRenderer.removeListener('al:vai-progress', f); }
  },
  // task CXS: the Cortex model download store (desktop/cortex-models.js): real-instrument models download on first use
  cortexModels: {
    status: (fresh) => ipcRenderer.invoke('al:crx-models-status', !!fresh),
    get: (id) => ipcRenderer.invoke('al:crx-models-get', String(id || '')),
    remove: (id) => ipcRenderer.invoke('al:crx-models-remove', String(id || '')),
    onProgress: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:crx-models-progress', f); return () => ipcRenderer.removeListener('al:crx-models-progress', f); }
  },
  // task CX-L3: the Cortex Train helper (desktop/cortex-train.js); the Train page (CX-U3) pauses it while the song plays
  cortexTrain: {
    status: () => ipcRenderer.invoke('al:crx-train-status'),
    download: () => ipcRenderer.invoke('al:crx-train-download'),
    start: (m) => ipcRenderer.invoke('al:crx-train-start', m),
    pause: () => ipcRenderer.invoke('al:crx-train-pause'),
    resume: () => ipcRenderer.invoke('al:crx-train-resume'),
    stop: () => ipcRenderer.invoke('al:crx-train-stop'),
    read: (id, which) => ipcRenderer.invoke('al:crx-train-read', id, which),
    keep: (job, which, id) => ipcRenderer.invoke('al:crx-train-keep', String(job), String(which), String(id)),   // task CX-U3
    put: (id, a, pb) => ipcRenderer.invoke('al:crx-train-put', String(id), a, pb || null),
    onProgress: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:crx-train-progress', f); return () => ipcRenderer.removeListener('al:crx-train-progress', f); }
  },
  // task NB-N2b: the native engine (desktop/native-engine.js). Idle until the page calls start(). The sound goes
  // through a MessageChannel from the page's AudioWorklet (native/bridge/page-tap.js): the page posts
  // { alNativePort: true } with the port to its own window, and this preload hands it to the shell.
  // Mac and Windows (task WNS); AL_ENGINE_TEST=1: Linux too, for the engine on the null device in tests (task NB-R3)
  nativeEngine: (process.platform === 'darwin' || process.platform === 'win32' || (process.env && process.env.AL_ENGINE_TEST === '1')) ? {   // task WNS (13 Dec): Windows too; without it the Windows app never saw 421Thalamus and stayed silent
    available: () => ipcRenderer.invoke('al:native-available'),
    start: () => ipcRenderer.invoke('al:native-start'),
    stop: () => ipcRenderer.invoke('al:native-stop'),
    cmd: (name, o) => ipcRenderer.invoke('al:native-cmd', String(name), o || {}),
    live: (o) => ipcRenderer.send('al:native-live', o || {}),   // task NB, live notes (fire and forget)
    pv: (o) => ipcRenderer.send('al:native-pv', o || {}),   // task VE3 (alengine 1.42): values by handle { gen, e: [h, base, raw, ...] } or a hold { gen, h, on } (fire and forget); task VE7 (alengine 1.44): or external sources' numbers { gen, x: [x, v, ...] }
    mpe: (o) => ipcRenderer.send('al:native-mpe', o || {}),   // task NP 23 (alengine 0.77): live MPE, one channel's note (fire and forget)
    sound: (o) => ipcRenderer.invoke('al:native-sound', o || {}),
    silence: () => ipcRenderer.invoke('al:native-silence'),
    project: (scene, bufs) => ipcRenderer.invoke('al:native-project', scene, bufs || []),   // task NB, the bridge: the engine plays the project
    bounce: (scene, bufs, o) => ipcRenderer.invoke('al:native-bounce', scene, bufs || [], o || {}),   // task NB, export (alengine 0.11)
    record: (o) => ipcRenderer.invoke('al:native-record', o || {}),   // task NB, recording (alengine 0.12)
    monitor: (o) => ipcRenderer.invoke('al:native-monitor', o || {}),   // task NB, input monitoring (alengine 0.17)
    recList: () => ipcRenderer.invoke('al:native-rec-list'),   // task NB, alengine 0.16 (R1): takes a crash left on disk
    recLoad: (wav) => ipcRenderer.invoke('al:native-rec-load', String(wav || '')),
    recForget: (wav) => ipcRenderer.invoke('al:native-rec-forget', String(wav || '')),
    retro: (o) => ipcRenderer.invoke('al:native-retro', o || {}),
    job: (kind, src, o) => ipcRenderer.invoke('al:native-job', String(kind || ''), src || {}, o || {}),   // task CPP (alengine 1.65): the page's maths as an engine job (waveform analysis first)   // task NP 26 (alengine 0.98): the Capture panel's sound buffer, the last sec seconds
    on: (cb) => { const f = (e, d) => cb(d); ipcRenderer.on('al:native-ev', f); return () => ipcRenderer.removeListener('al:native-ev', f); }
  } : null,
  dac: process.platform === 'darwin' ? {
    list: () => ipcRenderer.invoke('al:dac-list'),
    get: (uid) => ipcRenderer.invoke('al:dac-get', uid),
    set: (uid, v) => ipcRenderer.invoke('al:dac-set', uid, v),
    info: () => ipcRenderer.invoke('al:dac-info'),
    rate: (uid, hz) => ipcRenderer.invoke('al:dac-rate', uid, hz)
  } : null
});
// task NB-N2b: the page's worklet port for the native engine (see nativeEngine above)
window.addEventListener('message', (e) => {
  if (e.data && e.data.alNativePort === true && e.ports && e.ports[0]) ipcRenderer.postMessage('al:native-port', null, [e.ports[0]]);
});
// task LT-3a: fast MIDI notes (desktop/lt-midi.js): the page posts { ltMidiPort: true } with one end of a MessageChannel whose other end is in its AudioWorklet
contextBridge.exposeInMainWorld('audiolabLtMidi', true);
// task NP 28: the same listening window sends the notes for 421Thalamus's tracks straight to the engine; the page names them on its own port
contextBridge.exposeInMainWorld('audiolabNpMidi', true);
window.addEventListener('message', (e) => {
  if (e.data && e.data.npMidiPort === true && e.ports && e.ports[0]) ipcRenderer.postMessage('al:np-port', null, [e.ports[0]]);
});
// task NB evport: the page hands over one end of a MessageChannel; 421Thalamus's meter events come back on it (desktop/native-engine.js)
contextBridge.exposeInMainWorld('audiolabNbEvPort', true);
window.addEventListener('message', (e) => {
  if (e.data && e.data.nbEvPort === true && e.ports && e.ports[0]) ipcRenderer.postMessage('al:nb-evport', null, [e.ports[0]]);
});
// task LT H22 R1: the web engine's takes written to disk while they record (desktop/lt-rec.js)
contextBridge.exposeInMainWorld('audiolabLtRec', {
  open: (o) => ipcRenderer.invoke('al:lt-rec-open', o || {}),
  write: (key, data) => ipcRenderer.invoke('al:lt-rec-write', String(key || ''), data),
  close: (key) => ipcRenderer.invoke('al:lt-rec-close', String(key || '')),
  recList: () => ipcRenderer.invoke('al:lt-rec-list'),
  recLoad: (wav) => ipcRenderer.invoke('al:lt-rec-load', String(wav || '')),
  recForget: (wav) => ipcRenderer.invoke('al:lt-rec-forget', String(wav || ''))
});
window.addEventListener('message', (e) => {
  if (e.data && e.data.ltMidiPort === true && e.ports && e.ports[0]) ipcRenderer.postMessage('al:lt-port', null, [e.ports[0]]);
});
// task AS: the Assistant on the Claude API (desktop/as-assistant.js). The key never comes here: only text, tool calls, token counts and errors.
// claim() hands the calls out once, to the Assistant panel's own code at start-up; later callers (user devices, extensions) get null.
{ let asTaken = false;
  contextBridge.exposeInMainWorld('audiolabAssistant', { claim: () => { if (asTaken) return null; asTaken = true; return {
    status: () => ipcRenderer.invoke('al:as-status'),
    set: (p) => ipcRenderer.invoke('al:as-set', p || {}),
    keyWindow: (prov) => ipcRenderer.invoke('al:as-key-window', prov ? String(prov) : undefined),
    remove: (prov) => ipcRenderer.invoke('al:as-remove', prov ? String(prov) : undefined),
    test: () => ipcRenderer.invoke('al:as-test'),
    unlock: () => ipcRenderer.invoke('al:as-unlock'),
    send: (req) => ipcRenderer.invoke('al:as-send', req || {}),
    stop: (id) => ipcRenderer.invoke('al:as-stop', String(id || '')),
    onChunk: (cb) => { const f = (e, d) => { try { cb(d); } catch (x) { /* ignore */ } }; ipcRenderer.on('al:as-chunk', f); return () => ipcRenderer.removeListener('al:as-chunk', f); }
  }; } });
}
// task FT-F39b (lane I2): OSC remote control (desktop/ft-osc.js): the page codes OSC, the shell moves the bytes over UDP
contextBridge.exposeInMainWorld('audiolabOsc', {
  open: (o) => ipcRenderer.invoke('al:osc-open', o || {}),
  close: () => ipcRenderer.invoke('al:osc-close'),
  send: (h, p, b) => ipcRenderer.send('al:osc-send', { h: String(h || ''), p: +p || 0, b }),
  onIn: (cb) => { const f = (e, x) => { try { cb(x); } catch (err) { /* ignore */ } }; ipcRenderer.on('al:osc-in', f); return () => ipcRenderer.removeListener('al:osc-in', f); }
});
// task WNL (Ilja, 13 Dec): windowless app on Windows. The main window has no title bar; its minimize/maximize/close buttons
// (the window controls overlay) sit over the right end of the page's top row (#ptabs). Here the top row becomes the window's
// drag area (buttons inside it stay clickable), keeps its own buttons clear of the window buttons, and tells the shell the
// row's height and colours so the window buttons match. In full screen the overlay hides and all of this switches off.
// A tap of Alt on its own opens the app menu (File, Edit, View...).
if (process.platform !== 'darwin') window.addEventListener('DOMContentLoaded', () => {
  const wco = navigator.windowControlsOverlay;
  if (!wco) return;
  try { if (!ipcRenderer.sendSync('al:wnl-on')) return; } catch (e) { return; }
  const css = document.createElement('style');
  css.id = 'wnlCss';
  css.textContent = 'html.wnlOn #ptabs{-webkit-app-region:drag}' +
    'html.wnlOn #ptabs button,html.wnlOn #ptabs input,html.wnlOn #ptabs select,html.wnlOn #ptabs a,html.wnlOn #ptabs [tabindex],html.wnlOn #ptabs .cb,html.wnlOn #ptabs #ptl,html.wnlOn #ptabs #ptl *{-webkit-app-region:no-drag}' +
    'html.wnlOn body>:not(#ptabs){-webkit-app-region:no-drag}';   // menus, dialogs and sheets that open over the top row stay clickable
  let last = '', t = 0;
  const zoomOf = () => parseFloat(getComputedStyle(document.documentElement).zoom) || 1;
  const apply = () => {
    t = 0;
    const bar = document.getElementById('ptabs');
    if (!bar) return;
    if (!css.isConnected) document.head.appendChild(css);
    const on = !!wco.visible;
    document.documentElement.classList.toggle('wnlOn', on);
    const z = zoomOf();
    if (on) {
      const r = wco.getTitlebarAreaRect();
      const free = Math.max(0, window.innerWidth - (r.x + r.width));
      bar.style.setProperty('padding-right', Math.round(free / z + 8) + 'px', 'important');
    } else bar.style.removeProperty('padding-right');
    const bg = getComputedStyle(document.body).backgroundColor, fg = getComputedStyle(bar).color;
    const h = Math.round(bar.getBoundingClientRect().height);   // viewport px (CSS zoom included); the shell adds its own page zoom
    const msg = JSON.stringify({ bg, fg, h });
    if (msg !== last) { last = msg; ipcRenderer.send('al:wnl-bar', { bg, fg, h }); }
  };
  const soon = () => { if (!t) t = setTimeout(apply, 120); };
  wco.addEventListener('geometrychange', soon);
  window.addEventListener('resize', soon);
  const mo = new MutationObserver(soon);
  mo.observe(document.documentElement, { attributes: true, attributeFilter: ['class', 'style', 'data-theme'] });
  const watchBody = () => { if (document.body) mo.observe(document.body, { attributes: true, attributeFilter: ['class', 'style', 'data-theme'] }); };
  watchBody();
  apply(); setTimeout(apply, 1500); setTimeout(apply, 5000);   // the page builds its top row and theme while it starts
  // Alt on its own (no other key, no click in between) opens the app menu, like the hidden menu bar did
  let alt = false;
  addEventListener('keydown', (e) => { alt = e.key === 'Alt' && !e.repeat ? true : (e.key === 'Alt' ? alt : false); }, true);
  addEventListener('pointerdown', () => { alt = false; }, true);
  addEventListener('blur', () => { alt = false; });
  addEventListener('keyup', (e) => { if (e.key === 'Alt' && alt && !e.defaultPrevented && wco.visible) ipcRenderer.send('al:wnl-menu'); alt = false; }, true);
});
