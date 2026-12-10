// for: task PHB
// NODE_PATH=/tmp/pw/node_modules node tools/edits/phb_pad_press_test.js index.html
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const psnSes=', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),sel:id=>selectTrack(id)};const psnSes=');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const T = window.__T, S = T.S(), out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d); const wait = ms => new Promise(r => setTimeout(r, ms));
    const t = T.mk('inst', 'saw'); S.tracks.push(t); T.sel(t.id); await wait(300);
    const R = {};
    for (const lv of [0, 1, 2]) {
      T.UI().p1 = Object.assign({}, T.UI().p1, { lv: { pad: lv } }); for (const n of d.p1.led.keys()) d.p1.led.delete(n); pf.attach(d); await wait(200);
      const n = 36 + 1; out.length = 0; for (let k = 36; k < 100; k++) d.p1.led.delete(k); try { FT_HOOKS.push1Paint() } catch (e) {} await wait(100);
      const idle = out.filter(a => a[0] === 0x90 && a[1] === n).map(a => a[2]).pop();
      out.length = 0; pf.msg(d, [0x90, n, 100]); await wait(80); const hot = out.filter(a => a[0] === 0x90 && a[1] === n).map(a => a[2]).pop();
      pf.msg(d, [0x80, n, 0]); await wait(80); const back = out.filter(a => a[0] === 0x90 && a[1] === n).map(a => a[2]).pop();
      R['lv' + lv] = { idle, pressed: hot, released: back };
    }
    return R;
  });
  console.log(JSON.stringify(R)); console.log('errors', errs);
  await b.close();
})();
