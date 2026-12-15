// task SAR (Ilja, 15 Dec 2026): record what this computer plays (YouTube in a browser, a music app, any sound) straight into an audio track.
//
// Nothing to install: the operating system's own capture, reached through Chromium's getDisplayMedia.
//   Windows 10/11   WASAPI loopback of the default output (Electron's audio: 'loopback'). No permission.
//   macOS 14.2+     Core Audio process tap (Chromium's default since Electron 39). Permission: "Screen & System Audio Recording".
//   macOS 13-14.1   ScreenCaptureKit audio (the Chromium features turned on in flags() below). Permission: "Screen Recording".
//   macOS 12 and older cannot loop back without a driver; status() says so and the page tells the user plainly.
//   Linux           PulseAudio/PipeWire monitor where Chromium finds one (tests only).
// The page asks status() first, then arm() right before navigator.mediaDevices.getDisplayMedia(): only an armed request is answered
// (a screen source plus loopback audio); any other getDisplayMedia request is refused. The page stops the video track at once and keeps
// the audio. The usage string NSAudioCaptureUsageDescription is in the Mac app's Info.plist (tools/native-lab/make_native_test_pkg.js).
'use strict';
const os = require('os');

const FEATURES = ['MacLoopbackAudioForScreenShare', 'MacSckSystemAudioLoopbackOverride'];

// before app ready: macOS 13.0-14.1 need these for ScreenCaptureKit system audio; 14.2+ uses the Core Audio tap by default
function flags(app) {
  if (process.platform !== 'darwin' || process.env.AL_SAR === '0') return;
  try {
    const cl = app.commandLine, cur = cl.getSwitchValue('enable-features') || '';
    const all = Array.from(new Set(cur.split(',').filter(Boolean).concat(FEATURES)));
    cl.appendSwitch('enable-features', all.join(','));
  } catch (e) { /* the switch is only a help for macOS 13 */ }
}

function macVersion() {
  // Darwin 22 = macOS 13, 23 = 14, 24 = 15, 25 = 26; process.getSystemVersion() gives the real number where Electron has it
  try { if (typeof process.getSystemVersion === 'function') { const v = process.getSystemVersion(); if (v) return v; } } catch (e) { /* older Electron */ }
  const d = parseInt(String(os.release()).split('.')[0], 10) || 0;
  return d >= 25 ? String(d + 1) : d >= 20 ? String(d - 9) : '10.' + Math.max(0, d - 4);
}
const vnum = v => { const p = String(v || '0').split('.').map(x => parseInt(x, 10) || 0); return p[0] + (p[1] || 0) / 100; };

function status(systemPreferences) {
  const o = { ok: true, platform: process.platform, os: '', how: '', perm: 'granted', why: '' };
  if (process.platform === 'darwin') {
    o.os = macVersion(); const v = vnum(o.os);
    try { o.perm = systemPreferences.getMediaAccessStatus('screen') || 'unknown'; } catch (e) { o.perm = 'unknown'; }
    if (v < 13) { o.ok = false; o.how = 'none'; o.why = 'old-mac'; }
    else o.how = v >= 14.02 ? 'coreaudio-tap' : 'screencapturekit';
  } else if (process.platform === 'win32') { o.os = os.release(); o.how = 'wasapi-loopback'; }
  else { o.os = os.release(); o.how = 'pulse-monitor'; }
  return o;
}

function setup({ ipcMain, session, desktopCapturer, systemPreferences, shell, app, relaunch }) {
  let armedUntil = 0;
  const ses = session.defaultSession;
  if (ses && ses.setDisplayMediaRequestHandler) {
    ses.setDisplayMediaRequestHandler((req, cb) => {
      if (Date.now() > armedUntil) { cb({}); return; }   // only the page's own computer-audio request is answered
      armedUntil = 0;
      desktopCapturer.getSources({ types: ['screen'], thumbnailSize: { width: 0, height: 0 } }).then(src => {
        if (!src || !src.length) { cb({}); return; }
        cb({ video: src[0], audio: process.env.AL_SAR_MUTE === '1' ? 'loopbackWithMute' : 'loopback' });
      }).catch(() => cb({}));
    }, { useSystemPicker: false });
  }
  ipcMain.handle('al:sar-status', () => status(systemPreferences));
  ipcMain.handle('al:sar-arm', () => { armedUntil = Date.now() + 8000; return true; });
  ipcMain.handle('al:sar-settings', () => {
    if (process.platform === 'darwin') return shell.openExternal('x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture').then(() => true, () => false);
    if (process.platform === 'win32') return shell.openExternal('ms-settings:sound').then(() => true, () => false);
    return false;
  });
  ipcMain.handle('al:sar-relaunch', () => { try { if (relaunch) relaunch(); else { app.relaunch(); app.quit(); } return true; } catch (e) { return false; } });
}

module.exports = { flags, setup, status, macVersion };
