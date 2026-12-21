// for: task CMH
// NODE_PATH=$(npm root -g) node tools/edits/cmh/cmh_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// Chord Match next-chord hints: every rule against its expected answer, the marks on the Push and in both windows, the off switch;
// and the window's note pads show the colour the Push pad has, pad for pad, under several chords.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),CMB:()=>CMB,nm:c=>cmbName(c),mkc:(r,q)=>cmbMk(r,q),next:(c,K)=>cmbNextSteps(c,K),strip:()=>cmbStrip()};const PRP={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const o = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), T = window.__T, S = T.S(), UI = T.UI(), o = {}, NN = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const sent = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(m) { sent.push([...m]) } } }; CTL.devs.set(d.id, d); pf.attach(d);
    while (S.tracks.filter(x => x.kind === 'inst').length < 2) S.tracks.push(T.mk('inst', 'saw')); selectTrack(S.tracks.find(t => t.kind === 'inst').id); await w(150);
    // 1. the rules: chord (root, type) in a key -> the roots that follow, likeliest first
    const C = { r: 0, sn: 'major' }, Am = { r: 9, sn: 'minor' }, nx = (r, q, K) => { const X = T.next(T.mkc(r, q), K); return (X.same ? '=' : '') + X.pcs.map(v => NN[v]).join(' ') };
    const want = [[0, 'maj', C, 'F G A'], [2, 'min', C, 'G F'], [4, 'min', C, 'A F'], [5, 'maj', C, 'C G'], [7, 'maj', C, 'C A'], [7, '7', C, 'C A'], [9, 'min', C, 'F D G'], [11, 'dim', C, 'C'],
      [4, '7', C, 'A'], [9, '7', C, 'D'], [2, '7', C, 'G'], [0, '7', C, 'F'], [10, 'maj', C, 'F C'], [8, 'maj', C, 'A# C'], [5, 'min', C, 'C'], [7, 'sus4', C, '=C A'], [3, 'dim7', C, 'E'], [1, 'maj', C, 'C'],
      [9, 'min', Am, 'F G D'], [11, 'dim', Am, 'E'], [0, 'maj', Am, 'F G'], [2, 'min', Am, 'E A'], [4, 'min', Am, 'A F'], [4, '7', Am, 'A F'], [5, 'maj', Am, 'G C'], [7, 'maj', Am, 'C A'], [7, '7', Am, 'C'], [8, 'dim', Am, 'A']];
    o.rulesBad = want.map(([r, q, K, e]) => [NN[r] + ' ' + q + ' in ' + NN[K.r] + ' ' + K.sn, nx(r, q, K), e]).filter(x => x[1] !== x[2]); o.rules = !o.rulesBad.length;
    // 2. the marks: Pop in C (C G Am F Dm Em Gsus4 Bdim / Cmaj7 G7 Am7 Fmaj7 Dm7 Em7 G7sus4 Bm7b5)
    UI.cmb = null; UI.cmbHint = true; const c = cmbCfg(); c.on = true; cmbOpen(); await w(300); const W = document.getElementById('p1pWin');
    const H = () => [...cmbHints()].sort((a, b) => a[1] - b[1]).map(([j]) => T.nm(T.strip().ch[j])).join(' ');
    o.none = H() === '' && !W.querySelector('.p1pPads>i[data-hn]');
    const play = async n => { pf.msg(d, [0x90, n, 100]); await w(40); pf.msg(d, [0x80, n, 0]); await w(120) };
    await play(92); o.afterC = H(); await play(93); o.afterG = H(); await play(94); o.afterAm = H(); await play(98); o.afterGsus = H(); await play(85); o.afterG7 = H(); await play(99); o.afterBdim = H();
    o.marks = o.afterC === 'F G Am' && o.afterG === 'C Am' && o.afterAm === 'F Dm G' && o.afterGsus === 'G C Am' && o.afterG7 === 'Cmaj7 Am7' && o.afterBdim === 'C';
    await play(92); sent.length = 0; d.p1.led.clear(); cmbPads(d); const pulse = sent.filter(m => m[0] === 0x9a).map(m => m[1]).sort().join();
    { const v = n => d.p1.led.get(n), base = n => p1Col(cmbChHex(T.strip(), n - 92)); o.pushPulse = pulse === '' && [93, 94, 95].every(n => { const b = base(n), g = b - ((b - 4) % 4); return v(n) === g + 2 || v(n) === g + 3 }) && v(96) === base(96) + 1;
      const seen = new Set(); for (let k = 0; k < 12; k++) { await w(70); seen.add(v(93)) } o.hintSteps = seen.size >= 2 } o.panelMarks = [...W.querySelectorAll('.p1pPads>i[data-hn]')].map(e => e.dataset.cn + e.dataset.hn).join() === 'G2,Am2,F1';
    // 3. colours: the window's note pad shows the colour of the Push pad, for every note pad, under four chords
    const bad = []; for (const n of [92, 93, 94, 95]) { await play(n); cmbPads(d); const hc = p1Col(cmbHarmHex()); for (let y = 0; y < 6; y++) for (let x = 0; x < 8; x++) { const led = d.p1.led.get(36 + y * 8 + x), scr = cmbPC(d, x, y), m = /#[0-9a-f]{6}/i.exec(scr), p = cmbMel(x, y), lv = p.root ? 0 : p.ct ? 1 : 2; if (!m || p1Col(m[0]) !== hc || led !== hc + 2 || !scr.includes([' 26%', ' 14%', ' 7%'][lv])) bad.push([n, x, y, led, scr]) } o['hue' + n] = hc }
    { const s = T.strip(); for (let i = 0; i < 16; i++) { const L = d.p1.led.get(36 + (7 - (i >> 3)) * 8 + (i & 7)), cc = p1Col(cmbChHex(s, i)); if (i !== T.CMB().cur && !cmbHints().has(i) && L !== cc + 1) bad.push(['chord', i, L, cc]) } }
    o.coloursBad = bad.slice(0, 4); o.colours = !bad.length && new Set([o.hue92, o.hue93, o.hue94, o.hue95]).size >= 3;
    // 3b. Pads brightness Low / Medium (task P1G) must not squeeze Chord Match's shades: what goes out on the wire
    { const wire = new Map(), send0 = d.out.send; d.out.send = m => { if (m[0] === 0x90) wire.set(m[1], m[2]) };
      const keep = UI.p1; o.levels = true; UI.cmbHint = false;
      for (const lv of [0, 1]) { UI.p1 = Object.assign({}, keep || {}, { lv: { pad: lv } }); await play(92); d.p1.led.clear(); wire.clear(); cmbPads(d);
        const hc = p1Col(cmbChHex(T.strip(), 0)); if (!(wire.get(92) === hc && wire.get(93) % 4 === 2 && wire.get(36) % 4 === 3)) o.levels = false }
      UI.p1 = keep; d.out.send = send0 }
    // 3c. a built-in preset (job colours kept as pad looks on all 4 rows): with 1+7 only row 1 is lit as chords, one step under full
    { const wire = new Map(), send0 = d.out.send; d.out.send = m => { if (m[0] === 0x90) wire.set(m[1], m[2]) }; const keep = UI.p1;
      UI.p1 = Object.assign({}, keep || {}, { lv: { pad: 0 } }); const c = cmbCfg(); cmbLoad(c.ps.length + 3, d); cmbOwn().cfg.rows = 1; T.CMB().cur = -1; d.p1.led.clear(); wire.clear(); cmbPads(d);
      let ok = true; for (let x = 0; x < 8; x++) { if (wire.get(92 + x) % 4 !== 2) ok = false; for (let y = 0; y < 7; y++) if (wire.get(36 + y * 8 + x) % 4 !== 3) ok = false }
      o.splitRows = ok; UI.p1 = keep; d.out.send = send0; cmbLoad(0, d) }
    // 4. the off switch
    await play(92); UI.cmbHint = false; d.p1.led.clear(); sent.length = 0; cmbPads(d); cmbRefresh(); await w(150); o.off = H() === '' && !sent.some(m => m[0] === 0x9a) && !W.querySelector('.p1pPads>i[data-hn]'); UI.cmbHint = true;
    cmbOpen(true); await w(300); const B = document.getElementById('cmbWin'); o.bigWin = [...B.querySelectorAll('.cmbPads>i[data-hn]')].map(e => e.textContent + e.dataset.hn).join() === 'G2,Am2,F1';
    return o });
  const bad = Object.keys(o).filter(k => typeof o[k] === 'boolean' && !o[k]); if (errs.length) bad.push('errors');
  console.log(JSON.stringify(o), errs.slice(0, 3)); console.log(bad.length ? 'FAIL ' + bad.join(',') : 'PASS');
  if (process.argv[3]) { await pg.evaluate(async () => { const pf = CTL.profs.find(p => p.id === 'push1'), d = CTL.devs.get('push-t'); pf.msg(d, [0x90, 93, 100]); await new Promise(r => setTimeout(r, 60)); pf.msg(d, [0x80, 93, 0]); await new Promise(r => setTimeout(r, 400)) }); await (await pg.$('#cmbWin')).screenshot({ path: process.argv[3] }) }
  await b.close(); process.exit(bad.length ? 1 : 0);
})();
