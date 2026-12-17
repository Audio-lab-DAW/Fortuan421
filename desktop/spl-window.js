'use strict';
/* task SPW (Ilja, 15 Dec 2026): the start-up splash window, like Cubase and Pro Tools. A small borderless window with the
   axolotl picture opens at once; one line says what is loading while the main window loads hidden. When the page is ready
   the main window appears and the splash fades out. Off with AL_SPLWIN=0. Not shown in hidden test runs. */
const path = require('path');
let spl = null, fading = false, afterCb = null, held = null, doneEarly = false, shownAt = 0;
const HOLD_AFTER = 1000;   // Ilja, 15 Dec 2026: after the real loading is done the splash stays 1 s more, then dives
let holdTimer = null;
const MIN_SHOW = 2000;   // Ilja, 15 Dec 2026: the splash stays visible at least 2 s, so it can be seen and screenshotted
const W = 944, H = 708;   // task SPD (Ilja, 17 Dec 2026): card a little bigger (768x576, was 672x504) and room for the 1.22x dive, so the card is no longer cut off at the top and bottom while it leaves   // Ilja, 15 Dec 2026: 30% smaller (was 1040x660, card 960x600 now drawn at 70%); never more than 80% of the screen
function on() { return !!spl && !spl.isDestroyed(); }
// task SFS 2 (Ilja, 15 Dec 2026): on the Mac with a full-screen window the splash must open AFTER the main window is full screen and as its child,
// so it appears in that full-screen Space and the user is never moved between desktops. hold() reserves the splash; open() is called later.
function hold(version) { if (process.env.AL_SPLWIN === '0') return false; held = { version: version || '' }; doneEarly = false; return true; }
function isHeld() { return !!held; }
function openHeld(BrowserWindow, parent) { const h = held; held = null; if (!h || doneEarly) return false; return open(BrowserWindow, h.version, parent); }
function open(BrowserWindow, version, parent) {
  if (process.env.AL_SPLWIN === '0' || on()) return false;
  try {
    // task SPC (Ilja, 15 Dec 2026: the splash looked cut off on the Intel Mac): the see-through window is never bigger than the screen it opens on
    // (macOS squeezes a larger frameless window, which cropped the card); the card scales down to whatever size the window really has
    let w = W, h = H;
    try { const { screen } = require('electron'); const b = (parent && !parent.isDestroyed() ? screen.getDisplayMatching(parent.getBounds()) : screen.getPrimaryDisplay()).bounds; w = Math.min(W, Math.max(436, Math.floor(b.width * 0.8))); h = Math.min(H, Math.max(327, Math.floor(b.height * 0.8))); } catch (e) { /* ignore */ }
    spl = new BrowserWindow({
      // task SPW 3: a see-through window a bit larger than the 960x600 card, so the card can grow 1.22 times when it fades
      width: w, height: h, useContentSize: true, center: true, ...(parent && !parent.isDestroyed() ? { parent } : {}), frame: false, resizable: false, maximizable: false, minimizable: false,
      fullscreenable: false, show: false, transparent: true, backgroundColor: '#00000000', hasShadow: false, title: 'Fortuan',
      webPreferences: { sandbox: true, contextIsolation: true, nodeIntegration: false, spellcheck: false }
    });
    spl.once('ready-to-show', () => {
      if (!on()) return;
      spl.show(); shownAt = Date.now();
      try { spl.setAlwaysOnTop(true); } catch (e) { /* ignore */ }   // task SPB: the main window opens under the splash card, so the splash stays on top
      // task SPZ: the splash never takes a click or a key (clicks fall through to the app under it), Esc closes it (Ilja, 15 Dec 2026: no auto-close timer)
      try { spl.setIgnoreMouseEvents(true); } catch (e) { /* ignore */ }
    });
    spl.webContents.on('before-input-event', (ev, inp) => { if (inp.type === 'keyDown' && inp.key === 'Escape') { try { spl.close(); } catch (e) { /* ignore */ } } });
    spl.on('closed', () => { spl = null; const cb = afterCb; afterCb = null; if (cb) { try { cb(); } catch (e) { /* ignore */ } } });   // task SFS: the hook runs when the splash is gone
    spl.loadFile(path.join(__dirname, 'spl', 'splash.html'), { query: { v: version || '' } });
    return true;
  } catch (e) { console.warn('splash window', e); spl = null; return false; }
}
function status(text) {
  if (!on() || fading) return;
  try { spl.webContents.executeJavaScript('window.splSet&&splSet(' + JSON.stringify(String(text).slice(0, 80)) + ')', true).catch(() => {}); } catch (e) { /* ignore */ }
}
// task SPW 3 (Ilja, 15 Dec 2026: fade 2 on the real splash, no hand-over to the page): show the main window under the splash,
// then the splash card itself dives in (grows 1.22 times while it fades, about 0.8 s) and the window closes.
function done(mainWin) {
  if (!mainWin || mainWin.isDestroyed()) return;
  if (on() && !fading) { const left = shownAt ? MIN_SHOW - (Date.now() - shownAt) : MIN_SHOW; if (left > 0) { setTimeout(() => done(mainWin), left + 20); return; } }
  if (held) { doneEarly = true; held = null; }
  if (on() && !fading && !mainWin.__splHeld) { mainWin.__splHeld = true; holdTimer = setTimeout(() => { holdTimer = null; done(mainWin); }, HOLD_AFTER); return; }   // one setTimeout, no loop
  if (holdTimer) return;
  if (!on() || fading) { if (!mainWin.isVisible()) mainWin.show(); return; }
  fading = true;
  try { spl.setAlwaysOnTop(true); } catch (e) { /* ignore */ }
  try { if (!mainWin.isVisible()) mainWin.show(); } catch (e) { /* ignore */ }
  try { spl.moveTop(); } catch (e) { /* ignore */ }
  const end = () => { fading = false; try { if (on()) spl.close(); } catch (e) { /* ignore */ } };
  try { spl.webContents.executeJavaScript('window.splOut&&splOut()', true).catch(() => {}); } catch (e) { /* ignore */ }
  setTimeout(end, 950);
}
// task SPB (Ilja, 15 Dec 2026): the DAW loads and is drawn behind the splash. The main window is shown (not focused) under the see-through splash as soon as
// it has something to paint; the splash card stays up until the page is ready, then dives away and reveals the finished app.
function behind(mainWin) {
  if (!on() || fading || !mainWin || mainWin.isDestroyed() || mainWin.isVisible()) return false;
  try { spl.setAlwaysOnTop(true); } catch (e) { /* ignore */ }
  try { mainWin.showInactive(); } catch (e) { return false; }
  try { spl.moveTop(); } catch (e) { /* ignore */ }
  return true;
}
// task SFS (Ilja, 15 Dec 2026): on the Mac the main window goes full screen only after the splash is gone, so the splash never sits on the old desktop and drags the user to another Space
function afterClose(cb) { afterCb = cb; }
module.exports = { open, status, done, on, afterClose, hold, isHeld, openHeld, behind };
