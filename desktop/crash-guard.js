'use strict';
/* task CRG (Ilja, 15 Dec 2026): during a normal performance test on the MacBook the window went gray and stopped doing anything, without macOS
   saying "not responding". That is what a lost page process (crash or out of memory) or a lost graphics process looks like: the shell itself
   is fine, so macOS sees nothing wrong, but nobody draws the window any more. The shell had no handler for either.
   Now:
   - every lost page, graphics or helper process, every page hang and every load failure is written to a log file with the reason, the exit
     code and the memory in use at that moment: "<Downloads>/Fortuan performance reports/Fortuan crash log.txt" (next to the reports Ilja
     already sends) and a copy in <userData>/crash-log.txt;
   - a lost page reloads by itself (open songs come back from the restore-session store, task RSV) and then says what happened;
   - a lost graphics process gets the windows redrawn once Chromium has started a new one;
   - a page that hangs for 45 s in a row is restarted the same way (a short freeze in a test never comes near that);
   - more than 3 page losses in 3 minutes stop the automatic reloads (no reload loop) and show a message with the log's place instead. */
const path = require('path');
const fs = require('fs');

const HANG_MS = 45000;
const LOOP_N = 3, LOOP_MS = 180000;

function setup({ app, BrowserWindow, dialog, reportsDir, isMain }) {
  const files = () => {
    const out = [];
    try { out.push(path.join(reportsDir(), 'Fortuan crash log.txt')); } catch (e) { /* ignore */ }
    try { out.push(path.join(app.getPath('userData'), 'crash-log.txt')); } catch (e) { /* ignore */ }
    return out;
  };
  const memLine = () => {
    const p = [];
    try { const m = process.getSystemMemoryInfo(); p.push('system free ' + ((m.free || 0) / 1048576).toFixed(2) + ' of ' + ((m.total || 0) / 1048576).toFixed(1) + ' GB'); } catch (e) { /* ignore */ }
    try {
      const by = {};
      for (const m of app.getAppMetrics()) { const k = m.type + (m.name ? ' ' + m.name : ''); by[k] = (by[k] || 0) + ((m.memory && m.memory.workingSetSize) || 0); }
      p.push(Object.keys(by).map((k) => k + ' ' + Math.round(by[k] / 1024) + ' MB').join(', '));
    } catch (e) { /* ignore */ }
    return p.join(' | ');
  };
  const log = (what) => {
    const line = new Date().toISOString() + '  v' + String(app.getVersion() || '').replace(/\.0$/, '') + '  ' + what + '\n    memory: ' + memLine() + '\n';
    for (const f of files()) {
      try {
        fs.mkdirSync(path.dirname(f), { recursive: true });
        try { if (fs.statSync(f).size > 512 * 1024) fs.writeFileSync(f, fs.readFileSync(f, 'utf8').slice(-256 * 1024)); } catch (x) { /* new file */ }
        fs.appendFileSync(f, line);
      } catch (e) { /* ignore */ }
    }
    try { console.warn('[crash-guard] ' + what); } catch (e) { /* ignore */ }
  };

  const hung = new WeakMap();   // webContents restarted after a hang -> its note (the loss event then reloads it once)
  const recent = [];   // times of page losses, for the loop stop
  const tell = new WeakMap();   // webContents -> text to show once the reloaded page is up
  const winName = (w) => { try { return isMain(w) ? 'main window' : ('window "' + (w.getTitle() || '?') + '"'); } catch (e) { return 'window'; } };

  const showNote = (wc, text, tries = 0) => {
    if (!wc || wc.isDestroyed()) return;
    const js = 'try{if(typeof notify==="function"){notify({text:' + JSON.stringify(text) + ',keep:true});true}else false}catch(e){false}';
    wc.executeJavaScript(js, true).then((ok) => { if (!ok && tries < 40) setTimeout(() => showNote(wc, text, tries + 1), 500); }).catch(() => { if (tries < 40) setTimeout(() => showNote(wc, text, tries + 1), 500); });
  };

  const reloadWin = (w, why) => {
    if (!w || w.isDestroyed()) return;
    const now = Date.now();
    while (recent.length && now - recent[0] > LOOP_MS) recent.shift();
    recent.push(now);
    if (recent.length > LOOP_N) {
      log('NOT reloading ' + winName(w) + ': ' + recent.length + ' page losses in 3 minutes');
      try { dialog.showMessageBox(w, { type: 'error', message: 'Fortuan stopped drawing several times in a row.', detail: 'It was not restarted again, to avoid a loop. Please quit and open Fortuan again, and send this file: ' + files()[0] }); } catch (e) { /* ignore */ }
      return;
    }
    const wc = w.webContents;
    tell.set(wc, why);
    log('reloading ' + winName(w));
    setTimeout(() => { try { if (!w.isDestroyed()) wc.reload(); } catch (e) { log('reload failed: ' + (e && e.message)); } }, 400);
  };

  app.on('web-contents-created', (ev, wc) => {
    wc.on('did-finish-load', () => { const t = tell.get(wc); if (t) { tell.delete(wc); showNote(wc, t); } });
    wc.on('did-fail-load', (e, code, desc, url, mainFrame) => { if (mainFrame && code !== -3) log('page load failed: ' + code + ' ' + desc + ' ' + String(url || '').slice(0, 120)); });
    wc.on('preload-error', (e, p, err) => log('preload error: ' + String((err && err.message) || err).slice(0, 200)));
  });

  app.on('render-process-gone', (ev, wc, d) => {
    const w = wc && !wc.isDestroyed() ? BrowserWindow.fromWebContents(wc) : null;
    const reason = (d && d.reason) || '?';
    log('PAGE PROCESS GONE (' + (w ? winName(w) : 'no window') + '): reason ' + reason + ', exit code ' + (d && d.exitCode));
    if (!w || reason === 'clean-exit') return;
    if (hung.has(wc)) { const t = hung.get(wc); hung.delete(wc); reloadWin(w, t); return; }
    const plain = reason === 'oom' ? 'it ran out of memory' : reason === 'killed' ? 'macOS or Windows stopped it' : reason === 'crashed' ? 'it crashed' : reason;
    reloadWin(w, 'Fortuan restarted its window because the page stopped (' + plain + '). Your open songs were restored; the details are in "Fortuan crash log.txt" in your performance reports folder.');
  });

  app.on('child-process-gone', (ev, d) => {
    const t = (d && d.type) || '?';
    log('HELPER PROCESS GONE: ' + t + (d && d.name ? ' (' + d.name + ')' : '') + ', reason ' + (d && d.reason) + ', exit code ' + (d && d.exitCode));
    if (t === 'GPU' && d.reason !== 'clean-exit') {
      // Chromium starts a new graphics process by itself; make every window draw again once it is there.
      setTimeout(() => { for (const w of BrowserWindow.getAllWindows()) { try { if (!w.isDestroyed()) w.webContents.invalidate(); } catch (e) { /* ignore */ } } }, 1500);
      for (const w of BrowserWindow.getAllWindows()) { try { if (!w.isDestroyed() && isMain(w)) showNote(w.webContents, 'The graphics part of Fortuan stopped (' + d.reason + ') and was restarted. If the window stays gray, use View > Reload; details are in "Fortuan crash log.txt".'); } catch (e) { /* ignore */ } }
    }
  });

  app.on('browser-window-created', (ev, w) => {
    let hangT = null, hangAt = 0;
    w.on('unresponsive', () => {
      if (hangT) return;
      hangAt = Date.now();
      log('page not answering (' + winName(w) + ')');
      hangT = setTimeout(() => {
        hangT = null;
        if (w.isDestroyed()) return;
        log('page still not answering after ' + Math.round((Date.now() - hangAt) / 1000) + ' s (' + winName(w) + '): restarting it');
        const wc = w.webContents;
        hung.set(wc, 'Fortuan restarted its window because the page stopped answering for ' + Math.round(HANG_MS / 1000) + ' s. Your open songs were restored; details are in "Fortuan crash log.txt".');
        try { wc.forcefullyCrashRenderer(); } catch (e) { hung.delete(wc); reloadWin(w, 'Fortuan restarted its window because the page stopped answering.'); }
      }, HANG_MS);
    });
    w.on('responsive', () => {
      if (!hangT) return;
      clearTimeout(hangT); hangT = null;
      log('page answering again after ' + ((Date.now() - hangAt) / 1000).toFixed(1) + ' s (' + winName(w) + ')');
    });
  });

  return { log };
}

module.exports = { setup };
