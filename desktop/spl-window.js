'use strict';
/* task SPW (Ilja, 15 Dec 2026): the start-up splash window, like Cubase and Pro Tools. A small borderless window with the
   axolotl picture opens at once; one line says what is loading while the main window loads hidden. When the page is ready
   the main window appears and the splash fades out. Off with AL_SPLWIN=0. Not shown in hidden test runs. */
const path = require('path');
let spl = null, fading = false;
function on() { return !!spl && !spl.isDestroyed(); }
function open(BrowserWindow, version) {
  if (process.env.AL_SPLWIN === '0' || on()) return false;
  try {
    spl = new BrowserWindow({
      width: 960, height: 600, center: true, frame: false, resizable: false, maximizable: false, minimizable: false,
      fullscreenable: false, show: false, backgroundColor: '#05090c', roundedCorners: true, hasShadow: true, title: 'Fortuan',
      webPreferences: { sandbox: true, contextIsolation: true, nodeIntegration: false, spellcheck: false }
    });
    spl.once('ready-to-show', () => { if (on()) spl.show(); });
    spl.on('closed', () => { spl = null; });
    spl.loadFile(path.join(__dirname, 'spl', 'splash.html'), { query: { v: version || '' } });
    return true;
  } catch (e) { console.warn('splash window', e); spl = null; return false; }
}
function status(text) {
  if (!on() || fading) return;
  try { spl.webContents.executeJavaScript('window.splSet&&splSet(' + JSON.stringify(String(text).slice(0, 80)) + ')', true).catch(() => {}); } catch (e) { /* ignore */ }
}
// show the main window, then fade the splash out above it (about 0.35 s) and close it. task SPW 2: first the page puts the same
// card where the splash window is (spwHand), so the splash seems to stay; the card then leaves with the fade picked in the page.
function done(mainWin) {
  if (!mainWin || mainWin.isDestroyed()) return;
  if (!on() || fading) { if (!mainWin.isVisible()) mainWin.show(); return; }
  fading = true;
  let js = '';
  try {
    const sb = spl.getBounds(), cb = mainWin.getContentBounds(), zf = mainWin.webContents.getZoomFactor() || 1;
    js = 'window.spwHand?spwHand(' + [sb.x - cb.x, sb.y - cb.y, sb.width, sb.height, zf].join(',') + '):false';
  } catch (e) { js = ''; }
  const go = () => {
    try { if (!mainWin.isDestroyed() && !mainWin.isVisible()) mainWin.show(); } catch (e) { /* ignore */ }
    try { spl.setAlwaysOnTop(true); } catch (e) { /* ignore */ }
    let k = 0;
    const t = setInterval(() => {
      k++;
      if (!on() || k >= 12) { clearInterval(t); fading = false; try { if (on()) spl.close(); } catch (e) { /* ignore */ } return; }
      try { spl.setOpacity(1 - k / 12); } catch (e) { /* ignore */ }
    }, 30);
  };
  if (!js) { go(); return; }
  mainWin.webContents.executeJavaScript(js, true).then(() => setTimeout(go, 60)).catch(go);
}
module.exports = { open, status, done, on };
