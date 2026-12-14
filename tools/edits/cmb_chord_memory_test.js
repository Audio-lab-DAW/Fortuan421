// for: task CMB
// NODE_PATH=/tmp/pw/node_modules node tools/edits/cmb_chord_memory_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),PR:()=>PR,LIVE:()=>LIVE,CMB:()=>CMB,notes:c=>cmbNotes(c)};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error' && /chord|Push/i.test(m.text())) errs.push(m.text().slice(0, 300)) });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = await pg.evaluate(async () => {
    const w = ms => new Promise(r => setTimeout(r, ms)), o = {}, T = window.__T, S = T.S(), UI = T.UI();
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const out = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const ins = S.tracks.filter(x => x.kind === 'inst'); let t1 = ins[0], t2 = ins[1];
    if (!t1) { t1 = T.mk('inst', 'saw'); S.tracks.push(t1) } if (!t2) { t2 = T.mk('inst', 'saw'); S.tracks.push(t2) } selectTrack(t1.id); await w(100);
    const live = () => [...T.LIVE().entries()].map(([k, L]) => [k, L.p + 24, L.hs.map(h => h.t.id).join('+')]);
    const msg = a => d.prof.msg(d, a);
    UI.cmb = { on: false, p: 0, ps: [{ name: 'Verse', ch: [{ r: 9, q: 'min', o: 4, inv: 0 }, { r: 5, q: 'maj', o: 4, inv: 'a' }, { r: 0, q: 'maj', o: 4, inv: 'a' }, { r: 7, q: '7', o: 4, inv: 'a' }, null, null, null, null] }], ct: t1.id, mt: t2.id, fit: 'chord' };
    o.btnMoved = !document.getElementById('cmbB');
    // Shift + Note: strip on
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]); await w(50);
    o.on = UI.cmb.on; o.line3 = d.p1.disp[3]; o.line2 = d.p1.disp[2];
    o.topLeds = [92, 93, 94, 95, 96].map(n => d.p1.led.get(n));
    // hold chord 1 (Am): chord notes on the chord track
    msg([0x90, 92, 100]); await w(30); o.chord1 = live(); o.holdDisp = d.p1.disp.slice(0, 2);
    // melody pads: bottom row = A C E A C E ... on the melody track
    msg([0x90, 36, 100]); msg([0x90, 37, 100]); msg([0x90, 38, 100]); await w(30);
    o.mel = live().filter(x => x[0].startsWith('cmb:m:')).map(x => [x[1] % 12, x[2] === t2.id]);
    msg([0x80, 36, 0]); msg([0x80, 37, 0]); msg([0x80, 38, 0]); msg([0x80, 92, 0]); await w(30); o.freed = T.LIVE().size;
    // knob 1 while holding chord 2 (F) turns its root up: F#
    msg([0x90, 93, 100]); for (let i = 0; i < 3; i++) msg([0xB0, 71, 1]); await w(30); o.knobRoot = UI.cmb.ps[0].ch[1].r; o.retrig = live().filter(x => x[0].startsWith('cmb:c')).map(x => x[1] % 12).sort((a, b) => a - b).join();
    msg([0x80, 93, 0]); await w(20);
    // empty pad + knob = new chord
    msg([0x90, 97, 100]); msg([0xB0, 72, 3]); msg([0x80, 97, 0]); o.made = UI.cmb.ps[0].ch[5];
    // Delete + pad clears it (no clip delete afterwards)
    msg([0xB0, 118, 127]); msg([0x90, 97, 100]); msg([0x80, 97, 0]); msg([0xB0, 118, 0]); o.cleared = UI.cmb.ps[0].ch[5];
    // the melody follows the chord held last: after chord 4 (G7), the bottom row starts on G
    msg([0x90, 95, 100]); msg([0x80, 95, 0]); msg([0x90, 36, 100]); o.melG = live().filter(x => x[0].startsWith('cmb:m:')).map(x => x[1] % 12); msg([0x80, 36, 0]);
    // auto voice leading keeps C close to the chord before
    o.vl = [T.notes({ r: 0, q: 'maj', o: 4, inv: 0 }).join(), (() => { T.CMB().lastV = [64, 67, 71]; return T.notes({ r: 0, q: 'maj', o: 4, inv: 'a' }).join() })()];
    // Shift + empty pad stores the chord played last (two keyboard notes)
    t1.arm = true; noteOn(40, .8, 'kq1'); noteOn(44, .8, 'kq2'); noteOn(47, .8, 'kq3'); noteOff('kq1'); noteOff('kq2'); noteOff('kq3');
    msg([0xB0, 49, 127]); msg([0x90, 98, 100]); msg([0x80, 98, 0]); msg([0xB0, 49, 0]); o.stored = UI.cmb.ps[0].ch[6]; t1.arm = false;
    // window
    cmbOpen(true); await w(80); const W = document.getElementById('cmbWin'); o.win = !!W && !W.hidden; o.slots = [...W.querySelectorAll('.cmbS b')].map(x => x.textContent).join(' ');
    o.scalesYield = (() => { d.p1.scales = true; p1Paint(d); const r = d.p1.disp[3]; d.p1.scales = false; p1Paint(d); return !/Am/.test(r) })();
    // Shift + Note again: off, pads back to the note grid
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]); await w(30); o.off = !UI.cmb.on; o.offLine3 = d.p1.disp[3];
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]);
    return o
  });
  if (shots) { const r = await pg.evaluate(() => { const e = document.getElementById('cmbWin').getBoundingClientRect(); return { x: e.x, y: e.y - 2, width: e.width, height: e.height + 4 } }); await pg.screenshot({ path: shots + '/cmb-window.png', clip: r }) }
  console.log(JSON.stringify(R, null, 1)); console.log('errors', errs);
  await b.close();
})();
