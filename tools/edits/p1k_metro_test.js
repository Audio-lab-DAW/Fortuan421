// for: task P1K
// node tools/edits/p1k_metro_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// Metronome light: off = dim (1); on = 1 -> 4 -> 127 -> 4 -> 1 once per beat, stopped (free at the BPM) and playing; no bright flash from older code.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1K={', 'window.__T={UI:()=>UI,S:()=>S,play:()=>play,toggle:()=>toggle(),p1All:()=>p1All()};const P1K=window.__P1K={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const p1m of [true, false]) {
    const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    const r = await pg.evaluate(async (p1m) => {
      const log = []; const pf = CTL.profs.find(p => p.id === 'push1');
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { if (a[0] === 0xB0 && a[1] === 9) log.push([performance.now(), a[2]]) } } };
      const T = window.__T, UI = T.UI(), S = T.S(); UI.p1m = p1m ? null : { off: true };
      CTL.devs.set(d.id, d); pf.attach(d);
      const wait = ms => new Promise(r => setTimeout(r, ms));
      S.click = false; S.bpm = 120; T.p1All(); await wait(400); const offVals = [...new Set(log.slice(-3).map(x => x[1]))];
      log.length = 0; S.click = true; await wait(2100);
      const seq = log.map(x => x[1]), peaks = log.filter(x => x[1] === 127).map(x => Math.round(x[0]));
      const gaps = peaks.slice(1).map((t, i) => t - peaks[i]);
      log.length = 0; T.p1All(); await wait(60); const afterRepaint = log.map(x => x[1]);
      S.bpm = 60; log.length = 0; await wait(2100); const peaks60 = log.filter(x => x[1] === 127).map(x => Math.round(x[0])); const gaps60 = peaks60.slice(1).map((t, i) => t - peaks60[i]);
      S.click = false; await wait(200); const offAgain = log.slice(-1)[0][1];
      return { offVals, seq: seq.join(','), gaps, afterRepaint, gaps60, offAgain, msgsPerSec120: seq.length / 2.1 };
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
