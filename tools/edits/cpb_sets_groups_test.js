// for: task CPB
// NODE_PATH=/tmp/pw/node_modules node tools/edits/cpb_sets_groups_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// The hold-Note chord sets page in groups: group pads on top, the open group's sets, full names on the display, try-the-chords row,
// knobs 1/2, Favourites = pinned + recent, Octave scroll, the old page with UI.cmbBrL='grid'.
const { chromium } = require('playwright'); const fs = require('fs');
const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),LIVE:()=>LIVE,br:d=>cmbBrOn(d)};const PRP={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error' && /chord|Push/i.test(m.text())) errs.push(m.text().slice(0, 300)) });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = await pg.evaluate(async () => {
    const w = ms => new Promise(r => setTimeout(r, ms)), T = window.__T, S = T.S(), UI = T.UI();
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const out = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    let t1 = S.tracks.find(x => x.kind === 'inst'); if (!t1) { t1 = T.mk('inst', 'saw'); S.tracks.push(t1) } selectTrack(t1.id); await w(100);
    const msg = a => d.prof.msg(d, a); UI.cmb = null; delete UI.cmbBrL; const c = cmbCfg(); c.ct = t1.id; c.mt = t1.id;
    const pad = (j, on) => { const n = 36 + (7 - (j >> 3)) * 8 + (j & 7); msg([on ? 0x90 : 0x80, n, on ? 100 : 0]) };
    const lines = () => d.p1.disp.map(x => x.replace(/\x7F/g, '>').replace(/[\x00-\x1f]/g, '#'));
    const leds = () => { const L = {}; for (const a of out) if ((a[0] & 0xF0) === 0x90 && a[0] === 0x90) L[a[1]] = a[2]; return L };
    const r = {}; msg([0xB0, 50, 127]); await w(450); r.open = T.br(d); r.shot0 = lines();
    r.groupsLine = /Favs/.test(d.p1.disp[0]) && /Pop/.test(d.p1.disp[0]) && /Score/.test(d.p1.disp[0]);
    out.length = 0; d.p1.led.clear(); cmbRefresh(d); let L = leds();
    r.topLit = [0, 1, 2, 3, 4, 5, 6, 7].filter(x => L[92 + x] > 0).length;
    pad(3, true); pad(3, false); await w(50); r.shotSoul = lines(); r.soulNames = /Neo-soul/.test(d.p1.disp[1]) && /Jazz/.test(d.p1.disp[1]);
    r.notLoadedByGroup = cmbMeta(cmbCfg().p).g !== 1;
    pad(8, true); pad(8, false); await w(50); r.loaded = cmbMeta(cmbCfg().p).name; r.arrow = d.p1.disp[1].includes('\x7F');
    r.line3 = lines()[3]; r.chordsLine = /Cm9/.test(d.p1.disp[3]);
    pad(56, true); await w(30); r.tryPlays = [...T.LIVE().keys()].some(k => String(k).startsWith('cmb:c#')); pad(56, false); await w(30);
    r.tryStops = ![...T.LIVE().keys()].some(k => String(k).startsWith('cmb:c#'));
    msg([0xB0, 72, 2]); r.k2 = cmbMeta(cmbCfg().p).name; r.k2same = cmbMeta(cmbCfg().p).g === 1;
    msg([0xB0, 71, 2]); r.k1 = cmbMeta(cmbCfg().p).name; r.k1g = cmbMeta(cmbCfg().p).g;
    pad(0, true); pad(0, false); await w(30); r.shotFav = lines(); r.favHasRecent = /Neo-soul/.test(d.p1.disp[1] + d.p1.disp[2]) || /Neo-soul/.test(lines().join(''));
    r.shift = 0; msg([0xB0, 49, 127]); pad(16, true); pad(16, false); msg([0xB0, 49, 0]);
    r.pins = Object.keys(cmbCfg().bp || {}).length + cmbCfg().ps.filter(s => s.pin).length;
    // panel pad text
    msg([0xB0, 50, 0]); await w(60); r.closed = !T.br(d);
    UI.cmbBrL = 'grid'; msg([0xB0, 50, 127]); await w(450); r.gridLine = lines()[3]; r.gridOld = /Knob 1 Group/.test(d.p1.disp[3]); msg([0xB0, 50, 0]); await w(60); delete UI.cmbBrL;
    return r;
  });
  console.log(JSON.stringify(R, null, 1)); console.log('errors', errs); await b.close();
  const T = [['page open', R.open], ['group names on line 1', R.groupsLine], ['8 group pads lit', R.topLit === 8], ['soul group shows full names', R.soulNames],
    ['tapping a group loads nothing', R.notLoadedByGroup], ['set pad loads', R.loaded === 'Neo-soul' && R.arrow], ['chords on line 4', R.chordsLine],
    ['bottom row plays and stops', R.tryPlays && R.tryStops], ['knob 2 inside group', R.k2same && R.k2 !== 'Neo-soul'], ['knob 1 next group', R.k1g === 2],
    ['favourites shows recent', R.favHasRecent], ['closes', R.closed], ['grid page still there', R.gridOld], ['no errors', !errs.length]];
  let fail = 0; for (const [t, ok] of T) { console.log(ok ? 'PASS' : 'FAIL', t); if (!ok) fail++ }
  process.exit(fail ? 1 : 0);
})();
