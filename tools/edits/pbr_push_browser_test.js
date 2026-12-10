// for: task PBR
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pbr_push_browser_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PBR={', 'window.__T={P1M,UI:()=>UI,S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),p1b,ib:()=>ib};const PBR={');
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
      const knob = (e, v) => pf.msg(d, [0xB0, 71 + e, v]);
      const R = {}, B = () => d.p1.br;
      press(110); if (!B()) press(110);
      R.L0 = lines(); await wait(100); R.appOpen = !document.querySelector('#ib').hidden; R.appSel = T.ib().sel;
      press(47); await wait(100); R.down = [B().i, T.ib().sel];
      knob(3, 3); await wait(100); R.fast = [B().i, T.ib().sel];
      knob(0, 1); knob(0, 1); knob(0, 1); knob(0, 1); await wait(100); R.grpStep = lines()[1];
      pf.msg(d, [0x90, 0, 127]); press(47); R.holdGrp = lines(); pf.msg(d, [0x80, 0, 0]);
      // to the Synths group, first item; then presets
      press(44); press(44); press(44); press(44); press(44); press(44); await wait(100);
      R.synth = [B().i, T.ib().sel];
      pf.msg(d, [0x90, 4, 127]); press(47); press(47); R.holdPre = lines(); pf.msg(d, [0x80, 4, 0]);
      knob(5, 2); await wait(150); R.pre = [JSON.stringify(B().pr), (document.querySelector('#dsbPre .on') || {}).textContent];
      // app -> Push: click another row in the app
      const rows = [...document.querySelectorAll('#dsbRows .dsbr')]; if (rows[2]) rows[2].click(); await wait(50); R.fromApp = [rows[2] && rows[2].dataset.k, T.ib().sel, lines()[1].slice(17, 34)];
      if (rows[0]) rows[0].click(); await wait(50); knob(5, 2); await wait(150);
      const n0 = S.tracks.length, prK = T.ib().sel, pushPre = lines().join('|'), appPre = (document.querySelector('#dsbPre .on') || {}).textContent; out.length = 0;
      press(48); const nt = S.tracks[S.tracks.length - 1];
      R.preBoth = [pushPre, appPre]; R.added = [S.tracks.length - n0, nt.inst && nt.inst.preset, nt.inst && nt.inst.ipk, prK, !B(), document.querySelector('#ib').hidden];
      await wait(300); R.flash = out.filter(a => a[0] === 0xF0 && a[4] === 4).length;
      const t = S.tracks.find(x => x.id === T.sel()), f0 = t.fx.length; press(52); await wait(100); R.fxL = lines(); R.fxApp = [T.ib().mode, T.ib().sel]; press(48); R.fxAdded = [t.fx.length - f0, t.fx.map(f => f.type + ':' + (f.p.pre || '')).join(',')];
      press(53); R.trkL = lines()[1]; const n1 = S.tracks.length; press(48); R.audio = S.tracks[S.tracks.length - 1].kind + ' ' + (S.tracks.length - n1);
      press(111); await wait(100); press(114); R.volClose = !B() && T.p1b(d).em === 'vol' && document.querySelector('#ib').hidden;
      return R;
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r, null, 1), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
