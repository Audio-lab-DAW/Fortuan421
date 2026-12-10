// for: task P1W5
// node tools/edits/p1w5_more_cues_test.js index.html : accent off rows sweep, device/browse ripple, repeat helper; every pad restored
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1W={', 'window.__T={S:()=>S,mk:(k,p)=>mkTrack(k,p),trk:()=>p1Track(),LIVE:()=>LIVE};const P1W={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const r = await pg.evaluate(async () => {
    const pf = CTL.profs.find(p => p.id === 'push1'); const shown = {}; const log = []; const t0 = performance.now();
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { if ((a[0] & 0xF0) === 0x90 && a[1] >= 36 && a[1] < 100) { shown[a[1]] = a[2]; log.push([performance.now() - t0, a[1], a[2]]) } } } };
    CTL.devs.set(d.id, d); const T = window.__T; if (!T.trk().length) { const t = T.mk('inst', 'saw'); t.arm = true; T.S().tracks.push(t) }
    pf.attach(d); const wait = ms => new Promise(r => setTimeout(r, ms));
    const run = async (name, go, key) => { await wait(300); log.length = 0; go(); const s = performance.now() - t0; await wait(1500);
      const real = {}; for (let n = 36; n < 100; n++) real[n] = d.p1.led.get(n) || 0; const cur = Object.assign({}, real), fr = []; let k = 0; const L = log.filter(a => a[0] - s < 1400);
      for (let t = 50; t < 1400; t += 50) { while (k < L.length && L[k][0] - s <= t) { cur[L[k][1]] = L[k][2]; k++ } const g = {}; for (let n = 36; n < 100; n++) if (cur[n] !== real[n]) { const x = (n - 36) % 8, y = (n - 36) >> 3, kk = key(x, y); (g[kk] = g[kk] || new Set()).add(cur[n]) } fr.push(Object.keys(g).map(l => l + ':' + [...g[l]].join('/')).join(' ')) }
      return { fr, bad: Object.keys(real).filter(n => (shown[n] || 0) !== real[n]).length } };
    const press = cc => () => { pf.msg(d, [0xB0, cc, 127]); pf.msg(d, [0xB0, cc, 0]) };
    const res = {};
    await run('accOn', press(57), (x, y) => 'all');
    res.accOff = await run('accOff', press(57), (x, y) => 'row' + y);
    res.device = await run('dev', press(110), (x, y) => 'r' + Math.round(Math.hypot(x - 3.5, y - 3.5) * 2) / 2);
    res.browse = await run('br', press(111), (x, y) => 'r' + Math.round(Math.hypot(x - 3.5, y - 3.5) * 2) / 2);
    if (d.p1.br) { press(111)(); }
    res.scOff = await run('scOn', press(58), () => 'x'); res.scOff = await run('scOff', press(58), (x, y) => 'row' + y);
    res.rep = await run('rep', press(56), () => 'all'); res.repOffBtn = await run('repoffB', press(56), (x, y) => 'row' + y);
    res.helper = await run('rep', () => window.p1Cue(d, 'rep'), () => 'all'); res.repoff = await run('repoff', () => window.p1Cue(d, 'repoff'), (x, y) => 'row' + y);
    return res;
  });
  console.log(JSON.stringify(r, null, 1), errs.slice(0, 3)); await b.close();
})();
