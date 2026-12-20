// for: task CPS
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
    const { cmbCount, cmbName, cmbStrip, cmbRows, P1 } = T.K(), msg = a => d.prof.msg(d, a), pcs = c => new Set(T.Q().find(q => q[0] === c.q)[3].map(i => (c.r + i) % 12));
    UI.cmb = null; UI.cmbBrL = 'grid'/* task CPB: this test is for the everything-at-once page */; const c = cmbCfg(); c.ct = t1.id; c.mt = t1.id;
    c.ps.push({ name: 'Minor vibe', pin: false, ch: [{ r: 9, q: 'min', o: 4, inv: 0 }, ...Array(31).fill(null)] }); cmbCfg(); const n = c.ps.length, NB = () => cmbCfg().ps.length;
    // 1. 48 sets after the user's
    o.n48 = cmbCount() - n === 80 && LIB.length === 80 /* task DUO: 10 families */; o.namesOk = LIB.every((L, k) => cmbMeta(n + k).name === L[0] && cmbMeta(n + k).g === (k >> 3)); o.builtinFlag = cmbSet(n).bi === true && !cmbSet(0).bi;
    o.families = new Set(LIB.map((L, k) => k >> 3)).size === 10;
    // 2. the sets page: hold Note
    msg([0xB0, 50, 127]); await w(450); o.pageOpen = T.br(d);
    let O = cmbOrder(); const row = r => O.slice(r * 8, r * 8 + 8);
    o.famRows = [1, 2, 3, 4, 5, 6].every(r => row(r).every((i, x) => i === n + (r - 1) * 8 + x)); o.userRow = row(0).filter(i => i != null && i < n).length === n;
    o.padsLit = (() => { let ok = 0; for (let j = 8; j < 56; j++)ok += d.p1.led.get(36 + (7 - (j >> 3)) * 8 + (j & 7)) > 0 ? 1 : 0; return ok })();
    const first = () => cmbBrO(d)[0];
    msg([0xB0, P1.CC.oct_dn, 127]); msg([0xB0, P1.CC.oct_dn, 0]); await w(20); o.off1 = [T.CMB().br.get(d).off, first()]; // one row down: first built-in family on top
    msg([0xB0, P1.CC.oct_dn, 127]); msg([0xB0, P1.CC.oct_dn, 0]); msg([0xB0, P1.CC.oct_dn, 127]); msg([0xB0, P1.CC.oct_dn, 127]); msg([0xB0, P1.CC.oct_dn, 127]); await w(20); o.offMax = T.CMB().br.get(d).off; // clamps
    msg([0xB0, P1.CC.oct_up, 127]); msg([0xB0, P1.CC.oct_up, 127]); msg([0xB0, P1.CC.oct_up, 127]); msg([0xB0, P1.CC.oct_up, 127]); msg([0xB0, P1.CC.oct_up, 127]); msg([0xB0, P1.CC.oct_up, 127]); await w(20); o.off0 = T.CMB().br.get(d).off;
    // 3. tap a pad of a built-in (family 1, 3rd set = row 2, x 2)
    const pad = (r, x) => 36 + (7 - r) * 8 + x;
    o.preTap = [T.br(d), T.CMB().br.get(d) && T.CMB().br.get(d).off, cmbOrder()[18], cmbCount()]; msg([0x90, pad(2, 2), 100]); msg([0x80, pad(2, 2), 0]); o.t0 = [UI.cmb.p, UI.cmb.on]; await w(30); o.loadedP = UI.cmb.p; o.loadedName = cmbStrip().name; o.expect = LIB[8 + 2][0]; o.chordsOn = UI.cmb.on; o.stillBuiltin = !!cmbStrip().bi;
    // 4. Shift + pad pins by name; unpinned stays out of ps
    const tgt = LIB[16 + 1][0]; msg([0xB0, 49, 127]); msg([0x90, pad(3, 1), 100]); msg([0x80, pad(3, 1), 0]); msg([0xB0, 49, 0]); await w(20);
    o.bp = JSON.stringify(UI.cmb.bp); o.pinByName = UI.cmb.bp && UI.cmb.bp[tgt] === 1; o.pinMeta = cmbMeta(n + 17).pin; o.psLen = UI.cmb.ps.length; o.noBuiltinSaved = !UI.cmb.ps.some(s => s.bi || LIB.some(L => L[0] === s.name)); o.jsonClean = !LIB.some(L => JSON.stringify(UI.cmb.ps).includes('"' + L[0] + '"'));
    o.pinFirst = cmbOrder()[0] === n + 17 || cmbOrder().slice(0, 3).includes(n + 17);
    msg([0xB0, 50, 0]); await w(40); o.pageClosed = !T.br(d);
    // 5. edit a chord: knob turn makes 'My <name>'
    const nm = cmbStrip().name, r0 = cmbStrip().ch[0].r, libRef = JSON.stringify(cmbLibSet(10).ch), ps0 = UI.cmb.ps.length;
    msg([0x90, 92, 100]); await w(20); msg([0xB0, 71, 1]); msg([0xB0, 71, 1]); msg([0xB0, 71, 1]); msg([0x80, 92, 0]); await w(30);
    o.copyMade = UI.cmb.ps.length === ps0 + 1 && UI.cmb.ps[ps0].name === 'My ' + nm; o.copyChanged = UI.cmb.ps[ps0] && UI.cmb.ps[ps0].ch[0].r !== r0; o.builtinUntouched = JSON.stringify(cmbLibSet(10).ch) === libRef && cmbLibSet(10).ch[0].r === r0 && cmbCfg().p === ps0; o.copyNotBi = !!UI.cmb.ps[ps0] && !UI.cmb.ps[ps0].bi; 
    // panel select
    cmbLoad(NB() + 20, d); const nm2 = cmbStrip().name, q0 = cmbStrip().ch[0].q; p1pOpen(); p1pSet(d, 'tab', 'cm'); p1pPaint(); await w(200);
    const sel = document.querySelector('#p1pWin .p1pT[data-t="cm"] select[data-k="q"]'); o.hasSel = !!sel;
    if (sel) { sel.value = q0 === 'maj7' ? 'min' : 'maj7'; sel.dispatchEvent(new Event('change', { bubbles: true })); await w(60) }
    o.copy2 = UI.cmb.ps.length === ps0 + 2 && UI.cmb.ps[ps0 + 1].name === 'My ' + nm2 && UI.cmb.ps[ps0 + 1].ch[0].q !== q0 && cmbLibSet(20).ch[0].q === q0;
    // 6. Transpose +1
    cmbLoad(NB() + 3, d); const s3 = cmbLibSet(3), before = s3.ch.map(x => x && x.r), kr0 = s3.cfg.kr, ps1 = UI.cmb.ps.length;
    const tb = document.querySelector('#p1pWin [data-a="trU"]'); o.hasTr = !!tb; if (tb) tb.click(); else cmbTrans(1); await w(40);
    const cp = UI.cmb.ps[ps1]; o.trCopy = !!cp && cp.name === 'My ' + s3.name; o.trRoots = !!cp && cp.ch.every((x, i) => (x == null) === (before[i] == null) && (!x || x.r === (before[i] + 1) % 12)); o.trKr = !!cp && cp.cfg.kr === (kr0 + 1) % 12; o.trLibSame = cmbLibSet(3).cfg.kr === kr0 && cmbLibSet(3).ch.every((x, i) => !x || x.r === before[i]);
    // 7. Safe scale: no pad a semitone above a chord note
    o.safe = {}; let safeBad = 0, changed = 0, tested = 0;
    for (const k of [8, 9, 0, 11]) { // Neo-soul, Jazz ii-V-I, Pop four, Ambient lydian
      const s = cmbLibSet(k), keep = s.cfg.fit; cmbLoad(NB() + k, d); s.cfg.fit = 'safe'; const R = cmbRows(), name = s.name; let bad = 0, ch = 0, cnt = 0;
      for (let i = 0; i < R * 8; i++) { const cc = s.ch[i]; if (!cc) continue; T.CMB().cur = i; const pc = pcs(cc);
        for (let y = 0; y < 8 - R; y++)for (let x = 0; x < 8; x++) { const m = cmbMel(x, y); if (!m) continue; cnt++; if (!pc.has(m.m % 12) && pc.has((m.m + 11) % 12)) bad++; s.cfg.fit = 'scale'; const m2 = cmbMel(x, y); s.cfg.fit = 'safe'; if (m2 && m2.m !== m.m) ch++ } }
      s.cfg.fit = keep; o.safe[name] = [cnt, bad, ch]; safeBad += bad; changed += ch; tested += cnt }
    o.safeBad = safeBad; o.safeChanged = changed > 0; o.safeTested = tested;
    // 7b. new / move / delete of your own sets keep a built-in set that is in use
    cmbLoad(NB() + 5, d); const inUse = cmbStrip().name; cmbNew(); o.keepNew = cmbStrip().name === inUse; cmbMove(0, 1); o.keepMove = cmbStrip().name === inUse; confirm = () => true; cmbDel(cmbCfg().ps.length - 1); o.keepDel = cmbStrip().name === inUse && cmbCfg().p >= cmbCfg().ps.length;
    // 8. flat names
    const eb = LIB.findIndex(L => /^Eb /.test(L[1])); cmbLoad(NB() + eb, d); o.ebSet = LIB[eb][0]; o.ebName = cmbName({ r: 3, q: 'maj' }); o.ebNameM = cmbName({ r: 10, q: 'min' });
    const sh = LIB.findIndex(L => /^A major/.test(L[1])); cmbLoad(NB() + sh, d); o.sharpName = cmbName({ r: 1, q: 'min' }); o.sharpSet = LIB[sh][0];
    const fs_ = LIB.findIndex(L => /^F /.test(L[1])); cmbLoad(NB() + fs_, d); o.fName = cmbName({ r: 10, q: 'maj' });
    return o
  });
  console.log(JSON.stringify(R)); console.log('errors', errs); await b.close();
  const eq = (a, b) => JSON.stringify(a) === JSON.stringify(b);
  const T = [['80 sets after user sets', R.n48 && R.namesOk && R.builtinFlag && R.families], ['hold-Note page: user sets row 0, one family per pad row 1-6', R.pageOpen && R.famRows && R.userRow && R.padsLit === 48],
    ['Octave down scrolls the page one row (first built-in on top), clamps, up returns', R.off1[0] === 1 && R.off1[1] != null && R.offMax >= 2 && R.offMax <= 5 && R.off0 === 0],
    ['tap a pad loads the built-in (p >= ps.length, chords on)', R.loadedP >= R.psLen && R.loadedName === R.expect && R.chordsOn && R.stillBuiltin],
    ['Shift+pad pins by name (UI.cmb.bp)', R.pinByName && R.pinMeta && R.pinFirst], ['unpinned/pinned built-ins never in UI.cmb.ps, JSON clean', R.psLen === 2 && R.noBuiltinSaved && R.jsonClean && R.pageClosed],
    ['knob turn makes My <name> copy, built-in untouched', R.copyMade && R.copyChanged && R.builtinUntouched && R.copyNotBi], ['panel select makes a copy too', R.hasSel && R.copy2],
    ['Transpose +1 shifts roots and kr on a copy', R.trCopy && R.trRoots && R.trKr && R.trLibSame], ['Safe scale: no pad a semitone above a chord note (and it does change notes)', R.safeBad === 0 && R.safeChanged && R.safeTested > 300],
    ['new/move/delete of own sets keep the built-in in use', R.keepNew && R.keepMove && R.keepDel], ['flat names: Eb shows Eb/Bbm, A major shows C#m, F shows Bb', R.ebName === 'Eb' && R.ebNameM === 'Bbm' && R.sharpName === 'C#m' && R.fName === 'Bb'], ['no console errors', errs.length === 0]];
  let fail = 0; for (const [t, ok] of T) { const v = Array.isArray(ok) ? true : ok; console.log(v ? 'PASS' : 'FAIL', t); if (!v) fail++ }
  console.log(fail ? 'FAILED ' + fail : 'ALL PASS'); process.exit(fail ? 1 : 0);
})();
