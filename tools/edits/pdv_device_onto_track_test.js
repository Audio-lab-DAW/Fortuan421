// for: task PDV
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pdv_device_onto_track_test.js index.html
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PDV={', 'window.__T={S:()=>S,mk:(k,p)=>mkTrack(k,p),sel:()=>selT};const PDV={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() {} } }; CTL.devs.set(d.id, d); pf.attach(d);
    const T = __T, S = T.S(); const a = T.mk('inst', 'saw'), c = T.mk('inst', 'saw'); S.tracks.push(a, c); selectTrack(a.id);
    const w = ms => new Promise(r => setTimeout(r, ms)), press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
    const n0 = S.tracks.length, p0 = a.inst.preset; press(110); if (!d.p1.br) press(110); await w(100);
    for (let i = 0; i < 3; i++) pf.msg(d, [0xB0, 74, 10]); await w(100); press(48); await w(200);
    const o = { tracks: S.tracks.length - n0, before: p0, after: a.inst.preset, sel: T.sel() === a.id };
    press(53); await w(100); press(48); await w(100); o.addTrack = S.tracks.length - n0; return o });
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs)); await b.close();
  process.exit(R.tracks === 0 && R.after !== R.before && R.addTrack === 1 && !errs.length ? 0 : 1)
})();
