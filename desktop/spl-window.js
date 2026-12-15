'use strict';
/* task SPW (Ilja, 15 Dec 2026): the start-up splash window, like Cubase and Pro Tools. A small borderless window with the
   axolotl picture opens at once; one line says what is loading while the main window loads hidden. When the page is ready
   the main window appears and the splash fades out. Off with AL_SPLWIN=0. Not shown in hidden test runs. */
const path = require('path');
let spl = null, fading = false, afterCb = null;
const W = 1180, H = 740;
function on() { return !!spl && !spl.isDestroyed(); }
function open(BrowserWindow, version) {
  if (process.env.AL_SPLWIN === '0' || on()) return false;
  try {
    spl = new BrowserWindow({
      // task SPW 3: a see-through window a bit larger than the 960x600 card, so the card can grow 1.22 times when it fades
      width: W, height: H, center: true, frame: false, resizable: false, maximizable: false, minimizable: false,
      fullscreenable: false, show: false, transparent: true, backgroundColor: '#00000000', hasShadow: false, title: 'Fortuan',
      webPreferences: { sandbox: true, contextIsolation: true, nodeIntegration: false, spellcheck: false }
    });
    spl.once('ready-to-show', () => { if (on()) spl.show(); });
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
  if (!on() || fading) { if (!mainWin.isVisible()) mainWin.show(); return; }
  fading = true;
  try { spl.setAlwaysOnTop(true); } catch (e) { /* ignore */ }
  try { if (!mainWin.isVisible()) mainWin.show(); } catch (e) { /* ignore */ }
  try { spl.moveTop(); } catch (e) { /* ignore */ }
  const end = () => { fading = false; try { if (on()) spl.close(); } catch (e) { /* ignore */ } };
  try { spl.webContents.executeJavaScript('window.splOut&&splOut()', true).catch(() => {}); } catch (e) { /* ignore */ }
  setTimeout(end, 950);
}
// task SFS (Ilja, 15 Dec 2026): on the Mac the main window goes full screen only after the splash is gone, so the splash never sits on the old desktop and drags the user to another Space
function afterClose(cb) { afterCb = cb; }
module.exports = { open, status, done, on, afterClose };
