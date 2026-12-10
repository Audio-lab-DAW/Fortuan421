// for: task PBR
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pbr_push_browser_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PBR={', 'window.__T={P1M,UI:()=>UI,S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),p1b};const PBR={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const p1m of [true, false]) {
    const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    const r = await pg.evaluate(async (p1m) => {
      const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
      CTL.devs.set(d.id, d); pf.attach(d);
      const T = window.__T, UI = T.UI(), S = T.S(); UI.p1m = p1m ? null : { off: true };
      if (!S.tracks.length) { const t = T.mk('inst', 'saw'); S.tracks.push(t) }
      const wait = ms => new Promise(r => setTimeout(r, ms));
      const lines = () => d.p1.disp.map(x => String(x).replace(/\x7f/g, '>'));
      const press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
      const R = {};
      press(110); R.em = window.__T.p1b(d).em; R.afterDev1 = !!d.p1.br; if (!d.p1.br) press(110);
      R.open = !!d.p1.br; R.L0 = lines();
      press(47); press(47); R.L1 = lines();
      pf.msg(d, [0xB0, 71, 5]); R.knob = d.p1.br && d.p1.br.i;
      press(45); R.grp = lines()[0];
      pf.msg(d, [0x90, 0, 127]); R.touchKeeps = lines()[0] === R.grp;
      // go to the first instrument and add it
      pf.msg(d, [0xB0, 71, 128 - 60]); const n0 = S.tracks.length; out.length = 0;
      press(48); R.closed = !d.p1.br; R.added = S.tracks.length - n0; R.newSel = S.tracks[S.tracks.length - 1].id === T.sel();
      await wait(80); R.sx1 = out.filter(a => a[0] === 0xF0 && a[4] === 4).length;
      const lv = []; for (let k = 0; k < 8; k++) { await wait(100); const s = out.filter(a => a[0] === 0xF0 && a[4] === 4 && a[7] === 0).slice(-1)[0]; lv.push(s ? s[9] * 16 + s[10] : null) }
      R.fade = lv; R.flashDone = !PBR.fl.size; R.padsBack = out.filter(a => a[0] === 0x90 && a[1] >= 36).length;
      // Add Effect: list of effects, add one to the selected track
      press(52); R.fxL = lines(); const t = S.tracks.find(x => x.id === T.sel()), f0 = t.fx.length; press(48); R.fxAdded = t.fx.length - f0;
      // Add Track: audio first
      press(53); R.trkL = lines()[0]; const n1 = S.tracks.length; press(48); R.audio = S.tracks[S.tracks.length - 1].kind + ' ' + (S.tracks.length - n1);
      // another mode button closes and works
      press(111); R.browse = !!d.p1.br; press(114); R.volClose = !d.p1.br && window.__T.p1b(d).em === 'vol';
      return R;
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r, null, 1), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
