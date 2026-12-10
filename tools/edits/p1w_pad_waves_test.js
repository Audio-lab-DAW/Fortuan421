// for: task P1W
// node tools/edits/p1w_pad_waves_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// Fake Push 1: presses Octave up/down, Accent and Scales, records every pad message with its time, checks the cue order, length and restore.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1W={', 'window.__T={P1M,mk:(k,p)=>mkTrack(k,p),UI:()=>UI,trk:()=>p1Track(),S:()=>S,LIVE:()=>LIVE};const P1W={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const p1m of [true, false]) {
    const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    const r = await pg.evaluate(async (p1m) => {
      const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); const t0 = performance.now();
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([performance.now() - t0, ...a]) } } };
      CTL.devs.set(d.id, d); const T = window.__T, UI = T.UI(); UI.p1m = p1m ? null : { off: true };
      if (!T.trk().length) { const t = T.mk('inst', 'saw'); t.arm = true; T.S().tracks.push(t) }
      pf.attach(d);
      const wait = ms => new Promise(r => setTimeout(r, ms));
      const press = cc => { pf.msg(d, [0xB0, cc, 127]); pf.msg(d, [0xB0, cc, 0]) };
      const real = () => { const m = {}; for (let n = 36; n < 100; n++)m[n] = d.p1.led.get(n) || 0; return m };
      const res = {};
      const run = async (name, cc, extra) => {
        await wait(400); out.length = 0; const s = performance.now() - t0; press(cc); if (extra) await extra(); await wait(600);
        const pads = out.filter(a => (a[1] & 0xF0) === 0x90 && a[2] >= 36 && a[2] <= 99);
        const R = real(), last = {}; for (const a of pads) last[a[2]] = a[3];
        const wrong = Object.keys(last).filter(n => last[n] !== R[n]).length; // pad colours after the cue
        const firstAt = {}; for (const a of pads) if (firstAt[a[2]] == null) firstAt[a[2]] = Math.round(a[0] - s);
        const end = pads.length ? Math.round(pads[pads.length - 1][0] - s) : 0;
        const touched = Object.keys(firstAt).map(Number);
        let perFrame = 0; { const by = {}; for (const a of pads) { const k = Math.floor((a[0] - s) / 25); by[k] = (by[k] || 0) + 1 } perFrame = Math.max(0, ...Object.values(by)) }
        const maxCol = Math.max(0, ...pads.map(a => a[3]));
        res[name] = { msgs: pads.length, touched: touched.length, end, wrongAfter: wrong, perFrame, bl: firstAt[36], tr: firstAt[99], rows: [0, 1, 2, 3].map(y => firstAt[36 + y * 8] != null) };
      };
      await run('octUp', 55); await run('octDn', 54);
      // a pad pressed during the cue still plays, and its light comes back right
      await run('octUpPlay', 55, async () => { await wait(60); pf.msg(d, [0x90, 44, 100]); res.played = [...T.LIVE().keys()].some(k => String(k).startsWith('p1:')); pf.msg(d, [0x80, 44, 0]) });
      await run('accent', 57); press(57);
      await run('scales', 58);
      // scales button light while on (pulse), then off
      out.length = 0; await wait(900); res.scBtn = [...new Set(out.filter(a => a[1] === 0xB0 && a[2] === 58).map(a => a[3]))];
      press(58); out.length = 0; await wait(500); res.scBtnOff = [...new Set(out.filter(a => a[1] === 0xB0 && a[2] === 58).map(a => a[3]))];
      res.scOn = !!d.p1.scales; res.useP1M = T.P1M.use();
      return res;
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r, null, 0), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
