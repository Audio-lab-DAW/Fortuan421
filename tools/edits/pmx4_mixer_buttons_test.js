// for: task PMX4
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pmx4_mixer_buttons_test.js index.html
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PMX={', 'window.__T={S:()=>S,p1b,p1bRow,retNew,RETN,openMixer:()=>openMixer(),p1Btns:d=>p1Btns(d),CT,mk:(k,p)=>mkTrack(k,p)};const PMX={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1600, height: 1000 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const wait = ms => new Promise(r => setTimeout(r, ms)), press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
    const vis = () => { const w = document.getElementById('mixWin'); return !!w && !w.hidden };
    const sent = n => [...new Set(out.filter(a => a[0] === 0xB0 && a[1] === n).map(a => a[2]))].sort((a, b) => a - b).join();
    const T = window.__T, CT = T.CT, S = T.S(), p1b = T.p1b, p1bRow = T.p1bRow, openMixer = T.openMixer, p1Btns = T.p1Btns; const em = () => p1b(d).em; const R = {};
    // a return track with a send so sends mode has something
    while (S.tracks.filter(t => t.kind === 'inst').length < 3) S.tracks.unshift(T.mk('inst', 'saw')); changed(true); while (T.RETN().length < 2) T.retNew();
    await wait(300); R.returns = S.tracks.filter(t => t.kind === 'return').length;
    press(115); await wait(300); R.panClosedNothing = !vis();
    out.length = 0; p1Btns(d); await wait(100); R.panDarkClosed = d.p1.btn.get(115);
    press(114); await wait(500); R.volOpens = [vis(), em(), !!d.p1.pmxA];
    out.length = 0; await wait(1800); R.volGlow = sent(114); R.panSteady = sent(115);
    { const s0 = d.out.send; d.out.send = a => { if (a[0] === 0xB0 && a[1] === 115 && a[2] === 0) R.zeroStack = [document.getElementById('mixWin') && document.getElementById('mixWin').hidden, !!PMX.tp.tm, PMX.tp.d === d, performance.now() | 0].join() + (new Error().stack || '').split('\n').slice(2, 7).join(' | ').slice(0, 900); return s0(a) } }
    press(115); await wait(200); R.toPan = em(); R.tPan = performance.now() | 0;
    out.length = 0; await wait(1800); R.panGlow = sent(115); R.panSeq = out.filter(a => a[0] === 0xB0 && a[1] === 115).map(a => a[2]).join(''); R.volSteady = sent(114);
    pf.msg(d, [0xB0, 71, 5]); await wait(100);
    press(115); await wait(300); R.toSends = [em(), p1b(d).sret ? 1 : 0, d.p1.disp[3].slice(0, 12)];
    { const t = p1bRow(d).find(x => x.kind !== 'return'), r = S.tracks.find(x => x.kind === 'return'); R.sndIds = [t && t.kind, CT.has('mx:' + t.id + ':s:' + r.id), [...CT.keys()].filter(k => /^mx:.*:s:/.test(k)).length]; const v0 = (t.sends || {})[r && r.id] || 0; const ci = p1bRow(d).indexOf(t); pf.msg(d, [0xB0, 71 + ci, 20]); await wait(150); R.sendKnob = [v0, +(((t.sends || {})[r && r.id]) || 0).toFixed(3)] }
    for (let i = 0; i < R.returns; i++) { press(115); await wait(150) } R.backToPan = em();
    press(114); await wait(200); R.volBack = [em(), vis()];
    press(114); await wait(500); R.volCloses = !vis();
    out.length = 0; await wait(2000); R.volClosedSteady = sent(114); R.panClosedSteady = sent(115);
    out.length = 0; await wait(400); p1Btns(d); await wait(100); R.panDarkAfter = d.p1.btn.get(115);
    openMixer(); await wait(600); R.appOpen = [em(), !!d.p1.pmxA]; out.length = 0; await wait(1800); R.appGlow = sent(114);
    document.querySelector('#mixWin .fwc').click(); await wait(500); R.appClose = [vis(), !!d.p1.pmxA, d.p1.btn.get(115)];
    press(3); await wait(300); R.tapNoMixer = !vis();
    return R;
  });
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs.slice(0, 3)));
  await b.close();
})();
