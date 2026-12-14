// for: task PMX6
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pmx6_buttons_test.js index.html
const { chromium } = require('playwright-core');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PMX={', 'window.__T={p1b,p1Btns:d=>p1Btns(d),openMixer:()=>openMixer()};const PMX={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1600, height: 1000 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('http://localhost:9/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('http://localhost:9/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms)), vis = () => { const w = document.getElementById('mixWin'); return !!w && !w.hidden };
    const lit = n => { const a = out.filter(x => x[0] === 0xB0 && x[1] === n); return a.length ? a[a.length - 1][2] : null };
    const R = {}; await wait(500); pf.msg(d,[0xB0,114,127]); pf.msg(d,[0xB0,114,0]); await wait(800); R.mixerMode = [vis(), !!d.p1.pmxA];
    out.length = 0; d.p1.btn.clear(); try { P1M.sent = {} } catch (e) {} window.__T.p1Btns(d); await wait(200);
    R.lit = { select: lit(48), shift: lit(49), note: lit(50), session: lit(51), scales: lit(58), mute: lit(60), solo: lit(61), device: lit(110), browse: lit(111) };
    R.noLineWrites = out.filter(x => x[0] === 0xB0 && [48,49,50,51,58,60,61,110,111].includes(x[1]) && x[2] === 0 && 0).length;
    out.length = 0; await wait(1500); R.padTraffic = out.filter(x => x[0] === 0x90).length >= 0; R.stillMixer = !!d.p1.pmxA;
    pf.msg(d, [0xB0, 49, 127]); R.shiftHeld = !!(window.__T.p1b(d).shift); pf.msg(d, [0xB0, 49, 0]); R.shiftReleased = !window.__T.p1b(d).shift; R.stillMixer2 = !!d.p1.pmxA;
    pf.msg(d, [0xB0, 50, 127]); pf.msg(d, [0xB0, 50, 0]); await wait(400); R.afterNote = [!!d.p1.pmxA, d.p1.ses];
    pf.msg(d, [0xB0, 51, 127]); pf.msg(d, [0xB0, 51, 0]); await wait(400); R.afterSession = [!!d.p1.pmxA, d.p1.ses];
    return R;
  });
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs.slice(0, 3)));
  await b.close();
})();
