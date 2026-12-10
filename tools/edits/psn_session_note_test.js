// for: task PSN
// NODE_PATH=/tmp/pw/node_modules node tools/edits/psn_session_note_test.js index.html
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const psnSes=', 'window.__T={UI:()=>UI};const psnSes=');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const p1m of [true, false]) {
    const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    const R = await pg.evaluate(async (p1m) => {
      const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; window.__T.UI().p1m = p1m ? null : { off: true };
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
      CTL.devs.set(d.id, d); pf.attach(d);
      const wait = ms => new Promise(r => setTimeout(r, ms)), press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
      const seen = n => [...new Set(out.filter(a => (a[0] & 0xF0) === 0xB0 && a[1] === n).map(a => a[2]))];
      const last = n => { const m = out.filter(a => (a[0] & 0xF0) === 0xB0 && a[1] === n); return m.length ? m[m.length - 1][2] : 'none' };
      const R = {}; await wait(300);
      out.length = 0; await wait(1200); R.note = { ses: !!d.p1.ses, s51: seen(51), l51: last(51), s50: seen(50), l50: last(50) };
      press(51); await wait(100); out.length = 0; await wait(1200); R.session = { ses: !!d.p1.ses, s51: seen(51), s50: seen(50), l50: last(50) };
      press(51); await wait(100); out.length = 0; await wait(1200); R.again = { ses: !!d.p1.ses, s51: seen(51), l51: last(51), s50: seen(50), l50: last(50) };
      press(51); press(50); await wait(100); out.length = 0; await wait(1200); R.noteBtn = { ses: !!d.p1.ses, s51: seen(51), l51: last(51) };
      return R;
    }, p1m);
    console.log(p1m ? 'editor mapping on' : 'editor mapping off', JSON.stringify(R)); if (errs.length) console.log(errs);
    await pg.close();
  }
  await b.close();
})();
