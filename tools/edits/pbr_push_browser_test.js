// for: task PBR
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pbr_push_browser_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PBR={', 'window.__T={P1M,UI:()=>UI,S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),p1b,ib:()=>ib,selectTrack};const PBR={');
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
      // lights while the device browser is open: Device pulses, other buttons dark; after closing: back
      press(110); if (!B()) press(110); out.length = 0; await wait(900); const cc = n => out.filter(a => (a[0] & 0xF0) === 0xB0 && a[1] === n).map(a => a[2]);
      R.devPulse = [...new Set(cc(110))]; R.playDark = cc(85).slice(-1)[0]; R.sceneDark = cc(36).slice(-1)[0]; R.selLit = cc(48).slice(-1)[0]; R.arrowLit = cc(47).slice(-1)[0]; const pads = {}; for (const [i, v] of d.p1.brP || []) pads[36 + i] = v; R.padPic = [7,6,5,4,3,2,1,0].map(y => [0,1,2,3,4,5,6,7].map(x => String(pads[36 + y * 8 + x] ?? '.').padStart(2)).join(' '));
      { const i0 = B().i; pf.msg(d, [0x90, 36 + 4 * 8 + 3, 100]); pf.msg(d, [0x80, 36 + 4 * 8 + 3, 0]); R.padPick = [i0, B().i, T.ib().sel]; pf.msg(d, [0x90, 36 + 6 * 8 + 0, 100]); R.padGrp = lines()[1].slice(0, 17) + '|' + lines()[2].slice(0, 17) }
      { /* endless pad scroll: the bottom pad of the device column scrolls one row; wave frames; end stop; title case + held arrow */
        R.title0 = lines()[0]; pf.msg(d, [0x90, 2, 127]); R.titleHeld = JSON.stringify(d.p1.disp[0]); pf.msg(d, [0x80, 2, 0]); R.titleAfter = lines()[0];
        const col = () => B().pl[1], seen = []; let fr = 0;
        for (let i = 0; i < 40; i++) { const L = col(), wo = L.wo; out.length = 0; pf.msg(d, [0x90, 36 + 3, 100]); pf.msg(d, [0x80, 36 + 3, 0]); await wait(120); fr += out.filter(a => a[0] === 0x90 && (a[1] - 36) % 8 === 3).length; const M = col(); seen.push([wo, M.wo, M.cur, M.n].join('/')); if (M.wo === wo) break }
        R.scroll = seen.join(' '); R.waveFrames = fr; await wait(500);
        const L = col(); out.length = 0; pf.msg(d, [0x90, 36 + 7 * 8 + 3, 100]); await wait(150); const M = col(); R.scrollUp = [L.wo, M.wo, M.cur - M.wo]; await wait(400) }
      out.length = 0; press(47); R.padMoves = out.filter(a => a[0] === 0x90).length;
      out.length = 0; press(110); await wait(600); R.closedDev = [...new Set(cc(110))]; R.playBack = cc(85).slice(-1)[0]; R.padsBack = out.filter(a => a[0] === 0x90 && a[1] >= 36).length;
      // Browse: presets of the current device
      const vt = S.tracks.find(x => x.inst && x.inst.preset === 'venom'); T.selectTrack(vt.id); await wait(50);
      press(111); R.preL = lines(); const t2 = S.tracks.find(x => x.id === T.sel()), D = t2.inst ? t2.inst.ipk : null; press(47); press(47); R.preL2 = lines()[0];
      out.length = 0; await wait(400); R.browsePulse = [...new Set(cc(111))]; R.pv = [!!PBR.pv, B() && B().kind, out.filter(a => a[1] === 111).length];
      await wait(150); R.live = t2.inst.ipk; R.pan = [!!document.getElementById('pbrPan'), (document.querySelector('#pbrPan .on') || {}).textContent];
      out.length = 0; pf.msg(d, [0x90, 44, 100]); pf.msg(d, [0x80, 44, 0]); R.padPlays = out.filter(a => a[0] === 0x90 && a[1] === 44).length;
      press(48); R.preApplied = [D, t2.inst && t2.inst.ipk, !B(), !document.getElementById('pbrPan')];
      const D2 = t2.inst.ipk; press(111); press(47); await wait(150); const mid = t2.inst.ipk; press(114); R.cancel = [D2, mid, t2.inst.ipk];
      out.length = 0; pf.msg(d, [0xB0, 49, 127]); pf.msg(d, [0xB0, 49, 0]); R.browseLit = cc(111).slice(-1)[0];
      press(111); press(26); R.trackCloses = !B();
      press(111); await wait(100); press(114); R.volClose = !B() && T.p1b(d).em === 'vol' && document.querySelector('#ib').hidden;
      return R;
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r, null, 1), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
