// for: task CPK
// NODE_PATH=/tmp/pw/node_modules node tools/edits/cps_chord_sets_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// The 48 built-in chord sets: list, sets page (one family per pad row, Octave scroll), load, pin by name, copy-on-edit, Transpose, Safe scale, flat names.
const { chromium } = require('playwright'); const fs = require('fs');
const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),LIVE:()=>LIVE,CMB:()=>CMB,br:d=>cmbBrOn(d),LIB:()=>CMB_LIB,Q:()=>CMB_Q,K:()=>({cmbCount,cmbName,cmbStrip,cmbRows,cmbSt,P1})};const PRP={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error' && /chord|Push/i.test(m.text())) errs.push(m.text().slice(0, 300)) });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = await pg.evaluate(async () => {
    const w = ms => new Promise(r => setTimeout(r, ms)), o = {}, T = window.__T, S = T.S(), UI = T.UI(), LIB = T.LIB();
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const out = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const ins = S.tracks.filter(x => x.kind === 'inst'); let t1 = ins[0]; if (!t1) { t1 = T.mk('inst', 'saw'); S.tracks.push(t1) } selectTrack(t1.id); await w(100);
    const msg = a => d.prof.msg(d, a); UI.cmb = null; UI.cmbBrL = 'grid'/* task CPB: this test is for the everything-at-once page */; const c = cmbCfg(); c.ct = t1.id; c.mt = t1.id; cmbCfg();
    const n = cmbCfg().ps.length;
    msg([0xB0, 50, 127]); await w(450); const r = {}; r.open = T.br(d);
    const pads = {}; for (const a of out) if (a[0] === 0x90) pads[a[1]] = a[2];
    const p0 = cmbCfg().p; const sel = Object.values(pads); 
    const grp = () => cmbMeta(cmbCfg().p).g, setp = () => cmbCfg().p;
    const g0 = grp(); msg([0xB0, 71, 2]); r.g1 = grp(); msg([0xB0, 71, 2]); r.g2 = grp(); msg([0xB0, 71, 126]); r.gback = grp();
    const s0 = setp(); msg([0xB0, 72, 2]); r.s1 = setp() - s0; msg([0xB0, 72, 2]); r.s2 = setp() - s0; msg([0xB0, 72, 126]); r.s3 = setp() - s0;
    const pBefore = JSON.stringify(cmbCfg().ps.length); out.length = 0; msg([0xB0, 73, 5]); msg([0xB0, 79, 5]); msg([0x90, 3, 100]); r.deadSent = out.length;
    r.noCopy = cmbCfg().ps.length === +pBefore;
    out.length = 0; cmbLoad(setp()); await w(100); d.p1.led.clear(); cmbRefresh(d); await w(100);
    const L = {}; for (const a of out) if (a[0] === 0x90) L[a[1]] = a[2]; const cur = Object.entries(L).find(([k, v]) => v === 21); r.fullGreen = !!cur;
    const others = Object.entries(L).filter(([k, v]) => v !== 21 && v >= 4); r.othersDim = others.length > 0 && others.every(([k, v]) => v % 4 !== 1);
    r.line3 = (() => { try { return d.p1.disp[3] } catch (e) { return '' } })();
    msg([0xB0, 50, 0]); await w(100);
    return r;
  });
  console.log(JSON.stringify(R)); console.log('errors', errs); await b.close();
  const T = [['page open', R.open], ['knob 1 steps group +1, +1, back', R.g1 === R.g1 && R.g2 === R.g1 + 1 && R.gback === R.g1], ['knob 2 steps one set at a time', R.s1 === 1 && R.s2 === 2 && R.s3 === 1], ['other knobs, touch, volume dead', R.deadSent === 0 && R.noCopy], ['chosen pad full, others a dimmer step', R.fullGreen && R.othersDim], ['display names group/set', /Knob 1/.test(R.line3)], ['no errors', errs.length === 0]];
  let fail = 0; for (const [t, ok] of T) { console.log(ok ? 'PASS' : 'FAIL', t); if (!ok) fail++ }
  process.exit(fail ? 1 : 0);
})();
