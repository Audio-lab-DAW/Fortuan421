// for: task CMA
// NODE_PATH=$(npm root -g) node tools/edits/cma/cma_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// Chord Match and the Push's play functions: Accent = full velocity on chord and note pads, Repeat (arpeggiator) takes the notes,
// pad pressure reaches the played track, Octave moves the note pads, a sustain pedal holds the notes, Delete clears a chord.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),CMB:()=>CMB,strip:()=>cmbStrip(),mel:(x,y)=>cmbMel(x,y),PRZ:()=>PRZ,PRP:()=>PRP,LIVE:()=>LIVE,ccLive:(k,v)=>ccLive(k,v),own:()=>cmbOwn(),arpOff:d=>prpOnOff(d,false)};const PRP={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const o = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), T = window.__T, S = T.S(), UI = T.UI(), o = {}, LIVE = T.LIVE();
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() {} } }; CTL.devs.set(d.id, d); pf.attach(d);
    while (S.tracks.filter(x => x.kind === 'inst').length < 2) S.tracks.push(T.mk('inst', 'saw')); selectTrack(S.tracks.find(t => t.kind === 'inst').id); await w(150);
    UI.cmb = null; UI.cmbHint = false; const c = cmbCfg(); c.on = true; cmbOpen(); await w(300);
    const vel = k => { const L = LIVE.get(k); return L ? Math.round(L.v * 127) : null };
    const cc = (n, v) => pf.msg(d, [0xB0, n, v]);
    // 1. Accent off: soft hits stay soft; Accent on: chord pad and note pad at 127
    pf.msg(d, [0x90, 92, 40]); pf.msg(d, [0x90, 36, 40]); await w(30); o.softChord = vel('cmb:c#0'); o.softNote = vel('cmb:m:36');
    pf.msg(d, [0x80, 92, 0]); pf.msg(d, [0x80, 36, 0]); await w(30);
    cc(57, 127); cc(57, 0); o.accentOn = !!d.p1.accent;
    pf.msg(d, [0x90, 92, 40]); pf.msg(d, [0x90, 36, 40]); await w(30); o.accChord = vel('cmb:c#0'); o.accNote = vel('cmb:m:36');
    pf.msg(d, [0x80, 92, 0]); pf.msg(d, [0x80, 36, 0]); await w(30); cc(57, 127); cc(57, 0);
    o.accent = o.softChord < 127 && o.softNote < 127 && o.accentOn && o.accChord === 127 && o.accNote === 127 && !d.p1.accent;
    // 2. pad pressure on a held note pad reaches that pad's track
    { const P = T.PRZ(); P.k.clear(); pf.msg(d, [0x90, 37, 90]); await w(20); pf.msg(d, [0xA0, 37, 110]); const tid = LIVE.get('cmb:m:37').hs[0].t.id, M = P.k.get(tid);
      o.pressure = !!(M && Math.abs(M.get('pad37') - 110 / 127) < 1e-6); pf.msg(d, [0x80, 37, 0]); await w(20); o.pressureDrop = !(M && M.has('pad37')) }
    // 3. Octave up moves the note pads up 12
    { const m0 = T.mel(0, 0).m; cc(55, 127); cc(55, 0); await w(30); const m1 = T.mel(0, 0).m; cc(54, 127); cc(54, 0); await w(30); o.octave = m1 === m0 + 12 && T.mel(0, 0).m === m0 }
    // 4. Repeat: the arpeggiator holds Chord Match's notes and lets them go on release
    { const R = T.PRP(); cc(R.CC, 127); cc(R.CC, 0); await w(30); o.arpOn = !!R.on; pf.msg(d, [0x90, 92, 100]); await w(30); const held = [...R.held.keys()].filter(k => k.startsWith('cmb:c#')).length;
      pf.msg(d, [0x80, 92, 0]); await w(30); const after = [...R.held.keys()].filter(k => k.startsWith('cmb:')).length; o.arpHeld = held; o.arp = o.arpOn && held >= 3 && after === 0 && !LIVE.has('cmb:c#0');
      cc(R.CC, 127); cc(R.CC, 0); await w(30); if (R.on) T.arpOff(d) }
    // 5. sustain pedal (CC64 from a keyboard): the note keeps sounding until the pedal comes up
    { T.ccLive('64', 1); pf.msg(d, [0x90, 38, 90]); await w(20); pf.msg(d, [0x80, 38, 0]); await w(20); const kept = LIVE.has('cmb:m:38'); T.ccLive('64', 0); await w(20); o.sustain = kept && !LIVE.has('cmb:m:38') }
    // 6. Delete + chord pad clears it; Shift + pad stores (Push buttons Delete 118, Shift 49)
    { cc(118, 127); pf.msg(d, [0x90, 99, 100]); pf.msg(d, [0x80, 99, 0]); cc(118, 0); await w(30); o.del = !T.own().ch[7] }
    return o });
  const bad = Object.keys(o).filter(k => typeof o[k] === 'boolean' && !o[k]); if (errs.length) bad.push('errors');
  console.log(JSON.stringify(o), errs.slice(0, 3)); console.log(bad.length ? 'FAIL ' + bad.join(',') : 'PASS');
  await b.close(); process.exit(bad.length ? 1 : 0);
})();
