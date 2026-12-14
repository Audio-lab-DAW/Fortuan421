// for: task PMX7
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pmx7_no_auto_test.js index.html
const { chromium } = require('playwright-core');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PMX={', 'window.__T={p1b,openMixer:()=>openMixer(),sel:()=>selT,S:()=>S};const PMX={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1600, height: 1000 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('http://localhost:9/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('http://localhost:9/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms)), vis = () => { const w = document.getElementById('mixWin'); return !!w && !w.hidden }, T = window.__T, R = {};
    await wait(500); const sel0 = T.sel(); const w = document.getElementById('mixWin');
    T.openMixer(); await wait(800); R.appOpen = [vis(), !!d.p1.pmxA];
    pf.msg(d, [0x90, 36, 100]); pf.msg(d, [0x80, 36, 0]); R.padNotKept = T.sel() === sel0;
    document.querySelector('#mixWin .fwc').click(); await wait(500); R.appClose = [vis(), !!d.p1.pmxA, T.sel() === sel0];
    pf.msg(d, [0xB0, 114, 127]); pf.msg(d, [0xB0, 114, 0]); await wait(800); R.volOpen = [vis(), !!d.p1.pmxA];
    pf.msg(d, [0xB0, 114, 127]); pf.msg(d, [0xB0, 114, 0]); await wait(800); R.volClose = [vis(), !!d.p1.pmxA];
    T.openMixer(); await wait(600); R.appOpen2 = [vis(), !!d.p1.pmxA];
    return R;
  });
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs.slice(0, 3)));
  await b.close();
})();
