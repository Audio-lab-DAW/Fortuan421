// for: task PRP
// NODE_PATH=/tmp/pw/node_modules node tools/edits/prp_push_arp_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={P1M,UI:()=>UI,S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),LIVE,REC,play:()=>play};const PRP={');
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
      let t = S.tracks.find(x => x.kind === 'inst'); if (!t) { t = T.mk('inst', 'saw'); S.tracks.push(t) } selectTrack(t.id);
      const wait = ms => new Promise(r => setTimeout(r, ms));
      const lines = () => d.p1.disp.map(x => String(x).replace(/\x7f/g, '>').replace(/[\x00-\x1f]/g, '#'));
      const press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
      const R = {};
      // count voices started by the arp: spy on LIVE.set with prp keys
      const L = T.LIVE, _set = L.set.bind(L), fired = []; L.set = (k, v) => { if (String(k).startsWith('prp:')) fired.push([performance.now(), v.p]); if (String(k).startsWith('p1:')) fired.push(['direct', v.p]); return _set(k, v) };
      out.length = 0; press(56); R.on = PRP.on; R.L0 = lines();
      R.rep56 = out.filter(a => a[0] === 0xB0 && a[1] === 56).length;
      press(41); R.rate = UI.p1arp && UI.p1arp.rate; // 1/8 = idx 2
      press(39); R.rate16 = UI.p1arp.rate; // 1/16 = idx 4
      S.bpm = 120;
      // hold a chord: pads 36, 38 (note mode, bottom row)
      pf.msg(d, [0x90, 36, 100]); pf.msg(d, [0x90, 38, 100]); pf.msg(d, [0x90, 40, 100]);
      await wait(2050);
      R.direct = fired.filter(f => f[0] === 'direct').length;
      const fr = fired.filter(f => f[0] !== 'direct'); R.n = fr.length; R.pitches = fr.slice(0, 8).map(f => f[1]);
      R.gaps = fr.slice(1).map((f, i) => Math.round(f[0] - fr[i][0])).join(' ');
      R.L1 = lines()[3];
      // knobs: style +3 ticks, octaves +3, gate -10
      pf.msg(d, [0xB0, 71, 3]); pf.msg(d, [0xB0, 73, 3]); pf.msg(d, [0xB0, 74, 118]); R.set = JSON.stringify(UI.p1arp); R.L2 = lines().slice(0, 2);
      const nlog=[];const _no=window.noteOff;window.noteOff=function(k){nlog.push(k);return _no.apply(this,arguments)};pf.msg(d, [0x80, 36, 0]); pf.msg(d, [0x80, 38, 0]); pf.msg(d, [0x80, 40, 0]); R.nlog=nlog.slice();R.heldSt=[...d.p1.held]; await wait(300);
      const n0 = fired.length; await wait(300); R.stopsAfterRelease = fired.length === n0; R.dbg=[PRP.held.size,[...PRP.down],[...PRP.held.keys()],fired.slice(n0).map(f=>f[1])]; R.liveLeft = [...L.keys()].filter(k => String(k).startsWith('prp:')).length;
      // mode button hides the page; Repeat brings it back; Repeat again turns off
      press(114); R.volPage = lines()[0].slice(0, 20); R.stillOn = PRP.on;
      press(56); R.back = lines()[0].slice(0, 20);
      press(56); R.off = !PRP.on; R.offL = lines()[0].slice(0, 30);
      pf.msg(d, [0x90, 36, 100]); await wait(50); R.directWhenOff = fired.filter(f => f[0] === 'direct').length; pf.msg(d, [0x80, 36, 0]);
      return R;
    }, p1m);
    console.log('P1M', p1m, JSON.stringify(r, null, 1), 'errors', errs.slice(0, 3));
    await pg.close();
  }
  await b.close();
})();
