// for: task PMX3b
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pmx3_pan_mixer_test.js index.html   (Pan & Send opens/closes the Mixer, glows, follows X)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1600, height: 1000 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms)), press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
    const vis = () => { const w = document.getElementById('mixWin'); return !!w && !w.hidden };
    const sent = n => out.filter(a => a[0] === 0xB0 && a[1] === n).map(a => a[2]);
    await wait(300); const R = {};
    press(3); await wait(400); R.tapNoMixer = !vis();
    press(115); await wait(400); R.panOpens = vis();
    out.length = 0; await wait(2000); R.glow = [...new Set(sent(115))].sort((a, b) => a - b).join();
    press(115); await wait(400); R.panCloses = !vis();
    press(115); await wait(500); R.reopen = vis();
    const x = document.querySelector('#mixWin .fwc'); x && x.click(); await wait(500); R.xCloses = !vis();
    out.length = 0; await wait(800); R.afterX = [...new Set(sent(115))].join(); R.btnAfterX = d.p1.btn.get(115);
    openMixer(); await wait(500); out.length = 0; await wait(1800); R.appOpenGlow = [...new Set(sent(115))].sort((a, b) => a - b).join();
    document.querySelector('#mixWin .fwc').click(); await wait(400); R.appCloseRestores = d.p1.btn.get(115);
    return R;
  });
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs.slice(0, 3)));
  await b.close();
})();
