// for: task P1W2
// node tools/edits/p1w2_audio_track_test.js index.html : audio track selected, fast octave presses, checks every pad ends on its real colour
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1W={', 'window.__T={P1M,mk:(k,p)=>mkTrack(k,p),UI:()=>UI,trk:()=>p1Track(),S:()=>S,sel:(id)=>selectTrack(id)};const P1W={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error') errs.push(m.text()) });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const r = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1');
    const shown = {}; const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]); if ((a[0] & 0xF0) === 0x90) shown[a[1]] = a[2] } } };
    CTL.devs.set(d.id, d); const T = window.__T; const S = T.S();
    const kinds = S.tracks.map(t => t.kind); let au = S.tracks.find(t => t.kind === 'audio'); if (!au) { au = T.mk('audio'); S.tracks.push(au) }
    S.tracks.forEach(t => t.arm = false); T.sel(au.id);
    pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms));
    const press = cc => { pf.msg(d, [0xB0, cc, 127]); pf.msg(d, [0xB0, cc, 0]) };
    const check = async (lbl) => { await wait(700); const led = {}; for (let n = 36; n < 100; n++)led[n] = d.p1.led.get(n) || 0;
      const bad = []; for (let n = 36; n < 100; n++) if ((shown[n] || 0) !== led[n]) bad.push(n + ':' + shown[n] + '/' + led[n]); return lbl + ' bad=' + bad.length + ' ' + bad.slice(0, 6).join(' ') };
    const res = [kinds.join(','), 'p1Track=' + T.trk().length, 'oct=' + (T.UI().p1 || {}).oct];
    for (let i = 0; i < 5; i++) { press(55); await wait(80) } res.push(await check('5x up fast'));
    res.push('oct=' + T.UI().p1.oct);
    for (let i = 0; i < 6; i++) { press(54); await wait(120) } res.push(await check('6x down'));
    press(58); res.push(await check('scales on')); press(58);
    press(57); res.push(await check('accent')); press(57);
    return res;
  });
  console.log(r.join('\n'), errs.slice(0, 5));
  await b.close();
})();
