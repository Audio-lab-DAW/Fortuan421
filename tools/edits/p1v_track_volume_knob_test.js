// for: task P1V
// NODE_PATH=<playwright node_modules> node tools/edits/p1v_track_volume_knob_test.js index.html
// knob right of Tempo (CC 15) = selected track volume, Shift = master; rightmost top knob (CC 79) = 9th parameter, shown in the last cell
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1A={', 'window.__T={mk:(k,p)=>mkTrack(k,p),S:()=>S,sel:id=>selectTrack(id),CT:()=>CT,P1B:()=>P1B,par:d=>p1bParams(d),b:d=>p1b(d),pos:()=>pos};const P1A={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(5000);
  const r = await pg.evaluate(async () => {
    CTL.sysex = true; const pf = CTL.profs.find(p => p.id === 'push1');
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() {} } };
    const T = window.__T, S = T.S(), CT = T.CT(), M = T.P1B().MASTER;
    for (const n of ['Kick', 'Bass']) { const t = T.mk('inst', 'saw'); t.name = n; S.tracks.push(t) }
    changed(true); const A = S.tracks[S.tracks.length - 2], B = S.tracks[S.tracks.length - 1]; T.sel(A.id);
    CTL.devs.set(d.id, d); pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms)), ms = () => CT.get('ms').get();
    const G = c => c === 127 ? '>' : c < 32 ? '#' : String.fromCharCode(c);
    const scr = () => d.p1.disp.map(l => [...l].map(ch => G(ch.charCodeAt(0))).join('').replace(/(.{17})/g, '$1|'));
    const cc = (n, v, k) => { for (let i = 0; i < k; i++) pf.msg(d, [0xB0, n, v]) };
    await wait(300); const o = { em: T.b(d).em }; const a0 = A.vol, b0 = B.vol, m0 = ms();
    // track volume on CC 15
    pf.msg(d, [0x90, 9, 127]); cc(15, 120, 6); await wait(80); o.volA = scr();
    o.aDown = A.vol < a0; o.bSame = B.vol === b0; o.mSame = ms() === m0;
    T.sel(B.id); await wait(80); cc(15, 120, 4); o.bDown = B.vol < b0;
    pf.msg(d, [0xB0, 49, 127]); await wait(50); o.shiftScr = scr()[0]; const a1 = A.vol, b1 = B.vol; cc(15, 120, 5); o.masterDown = ms() < m0; o.tracksSame = A.vol === a1 && B.vol === b1; pf.msg(d, [0xB0, 49, 0]);
    pf.msg(d, [0x90, 9, 0]); await wait(50);
    // 9th parameter on CC 79
    const P = T.par(d); o.devParams = P.i >= 0 ? P.devs[P.i].ids.length : 'no device'; const id9 = P.i >= 0 ? P.devs[P.i].ids[P.bank * 8 + 8] : null; o.id9 = id9;
    const v9 = id9 && CT.get(id9).get(); o.before = scr(); const m1 = ms();
    pf.msg(d, [0x90, 8, 127]); cc(M, 5, 6); await wait(80); o.ninth = scr(); o.ninthMoved = id9 ? CT.get(id9).get() !== v9 : null; o.masterUntouched = ms() === m1;
    pf.msg(d, [0x90, 8, 0]); await wait(50); o.after = scr();
    // song position on the Tempo knob (CC 14): one beat per click, at once; Shift = tempo
    window.pos = 0; const p0 = window.__T.pos(); pf.msg(d, [0x90, 10, 127]); cc(14, 1, 3); o.posAfter3 = window.__T.pos() - p0; o.posScr = scr()[0] + ' / ' + scr()[1];
    cc(14, 127, 1); o.posBack1 = window.__T.pos() - p0; const bpm = S.bpm; pf.msg(d, [0xB0, 49, 127]); cc(14, 1, 2); o.tempoUp = S.bpm - bpm; o.posSame = window.__T.pos() - p0; o.tempoScr = scr()[0]; pf.msg(d, [0xB0, 49, 0]); pf.msg(d, [0x90, 10, 0]);
    // volume mode: 9th knob = 9th track
    for (let k = 0; k < 8; k++) { const t = T.mk('inst', 'saw'); t.name = 'T' + k; S.tracks.push(t) } changed(true);
    pf.msg(d, [0xB0, 114, 127]); pf.msg(d, [0xB0, 114, 0]); await wait(50); const t9 = S.tracks[T.b(d).tb + 8], tv = t9.vol;
    cc(M, 120, 4); await wait(50); o.volMode9 = [t9.name, t9.vol < tv, scr()];
    return o;
  });
  console.log(JSON.stringify(r, null, 1)); console.log('errors', errs.slice(0, 5)); await b.close();
})();
