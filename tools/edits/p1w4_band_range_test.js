// for: task P1W4
// node tools/edits/p1w4_band_range_test.js index.html : octave down past the bottom (dark low pads), and the 3-line wave band
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1W={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),trk:()=>p1Track(),LIVE:()=>LIVE};const P1W={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const r = await pg.evaluate(async () => {
    const pf = CTL.profs.find(p => p.id === 'push1'); const shown = {}; const log = []; const t0 = performance.now();
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { if ((a[0] & 0xF0) === 0x90 && a[1] >= 36 && a[1] < 100) { shown[a[1]] = a[2]; log.push([performance.now() - t0, a[1], a[2]]) } } } };
    CTL.devs.set(d.id, d); const T = window.__T; if (!T.trk().length) { const t = T.mk('inst', 'saw'); t.arm = true; T.S().tracks.push(t) }
    pf.attach(d); const wait = ms => new Promise(r => setTimeout(r, ms)); const press = cc => { pf.msg(d, [0xB0, cc, 127]); pf.msg(d, [0xB0, cc, 0]) };
    const res = { octs: [] };
    for (let i = 0; i < 8; i++) { press(54); await wait(60) } await wait(500);
    res.octs.push(T.UI().p1.oct); res.darkBottom = [36, 37, 38, 44].map(n => shown[n] || 0); res.litTop = shown[99];
    pf.msg(d, [0x90, 36, 100]); res.noteFromDarkPad = [...T.LIVE().keys()].filter(k => String(k).startsWith('p1:')).length; pf.msg(d, [0x80, 36, 0]);
    for (let i = 0; i < 4; i++) { press(55); await wait(400) } res.octs.push(T.UI().p1.oct);
    // band: snapshot of overlay per frame during one wave
    log.length = 0; const s = performance.now() - t0; press(55); await wait(400);
    const real = {}; for (let n = 36; n < 100; n++) real[n] = d.p1.led.get(n) || 0;
    const cur = Object.assign({}, real); const frames = [];
    let k = 0; const byT = log.filter(a => a[0] - s < 255).sort((a, b) => a[0] - b[0]);
    for (let t = 14; t < 260; t += 14) { while (k < byT.length && byT[k][0] - s <= t) { cur[byT[k][1]] = byT[k][2]; k++ }
      const lines = {}; for (let n = 36; n < 100; n++) if (cur[n] !== real[n]) { const x = (n - 36) % 8, y = (n - 36) >> 3; (lines[x + y] = lines[x + y] || new Set()).add(cur[n]) }
      frames.push(Object.keys(lines).map(l => l + ':' + [...lines[l]].join('/')).join(' ')) }
    res.frames = frames; res.bad = Object.keys(real).filter(n => (shown[n] || 0) !== real[n]).length;
    return res;
  });
  console.log(JSON.stringify(r, null, 1), errs.slice(0, 3)); await b.close();
})();
