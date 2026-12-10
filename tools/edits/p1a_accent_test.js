// for: task P1A
// node tools/edits/p1a_accent_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1A={', 'window.__T={P1M,mk:(k,p)=>mkTrack(k,p),UI:()=>UI,LIVE:()=>LIVE,trk:()=>p1Track(),S:()=>S};const P1A={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const p1m of [true, false]) {
    const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    const r = await pg.evaluate(async (p1m) => {
      const out = []; const pf = CTL.profs.find(p => p.id === 'push1');
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
      CTL.devs.set(d.id, d); pf.attach(d);
      const T = window.__T, P1M = T.P1M, UI = T.UI(); UI.p1m = p1m ? null : { off: true };
      if (!T.trk().length) { const t = T.mk('inst', 'saw'); t.arm = true; T.S().tracks.push(t) }
      const trk = T.trk().map(t => t.name), vels = [];
      const wait = ms => new Promise(r => setTimeout(r, ms));
      const pad = v => { pf.msg(d, [0x90, 44, v]); const L = [...T.LIVE().entries()].find(e => String(e[0]).startsWith('p1')); vels.push(L ? Math.round(L[1].v * 127) : null); pf.msg(d, [0x80, 44, 0]) };
      const accLights = () => out.filter(a => a[0] === 0xB0 && a[1] === 57).map(a => a[2]);
      pad(40);
      out.length = 0; pf.msg(d, [0xB0, 57, 127]); pf.msg(d, [0xB0, 57, 0]); const on1 = !!d.p1.accent;
      await wait(900); const pulse = [...new Set(accLights())];
      pad(30); pad(90);
      pf.msg(d, [0xB0, 57, 127]); pf.msg(d, [0xB0, 57, 0]); const on2 = !!d.p1.accent;
      const offLight = accLights().slice(-1)[0]; out.length = 0; await wait(500); const after = accLights();
      pad(40);
      return { trk, vels, on1, on2, pulse, offLight, after, p1mUse: P1M.use() };
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
