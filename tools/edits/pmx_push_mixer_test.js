// for: task PMX
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pmx_push_mixer_test.js index.html   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PMX={', 'window.__T={UI:()=>UI,S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),p1b,NODES:()=>NODES,setAn:(l,r)=>{anL=l;anR=r},openMixer:()=>openMixer(),p1w:()=>[P1W.n,P1W.fx&&P1W.fx.k]};const PMX={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const R = await pg.evaluate(async () => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const T = window.__T, S = T.S(), wait = ms => new Promise(r => setTimeout(r, ms));
    while (S.tracks.length < 10) S.tracks.push(T.mk('inst', 'saw')); changed(true); await wait(300);
    const fake = v => ({ fftSize: 8, getFloatTimeDomainData(b) { b.fill(0); b[3] = v } });
    const N = T.NODES(), lv = [1, .5, .25, .1, .03, .01, .002, 0];
    S.tracks.slice(0, 8).forEach((t, i) => { const n = N.get(t.id) || {}; n.aL = fake(lv[i]); n.aR = fake(lv[i] / 2); N.set(t.id, n) });
    T.setAn(fake(.3), fake(.2));
    const lines = () => d.p1.disp.map(x => String(x).replace(/\x7f/g, '>').replace(/[\x00-\x1f]/g, c => ({ '\x05': '#', '\x03': '+', '\x06': '.' })[c] || '?'));
    const grid = () => [7, 6, 5, 4, 3, 2, 1, 0].map(y => [0, 1, 2, 3, 4, 5, 6, 7].map(x => String(d.p1.led.get(36 + y * 8 + x) ?? '.').padStart(2)).join(' '));
    const btn = n => d.p1.btn.get(n);
    const press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
    const R = {};
    R.before = d.p1.pmxA | 0;
    try{T.openMixer()}catch(e){R.omErr=String(e.stack).slice(0,600)} await wait(300); R.mixState=[!!document.getElementById('mixWin'), document.getElementById('mixWin')&&document.getElementById('mixWin').hidden, CTL.devs.size, d.p1.scales, !!d.p1.br, T.UI().ctlStop];
    const w = document.getElementById('mixWin'), bt = document.getElementById('p1mxB');
    await wait(500); R.on = [d.p1.pmxA | 0, w.classList.contains('p1mxOn'), !!bt && !bt.hidden, bt && bt.classList.contains('on'), document.querySelectorAll('#pfbL>i.on').length];
    R.grid = grid(); R.scene = [36, 37, 38, 39, 40, 41, 42, 43].map(btn); R.stop = btn(29);
    R.lines = lines();
    { const last = n => { const m = out.filter(a => a[0] === 0xB0 && a[1] === n); return m.length ? m[m.length - 1][2] : 'none' }; R.sentNoClip = { master: last(28), stop: last(29), shift: last(49), vol: last(114) } }
    T.setAn(fake(1), fake(.2)); await wait(120); { const last = n => { const m = out.filter(a => a[0] === 0xB0 && a[1] === n); return m.length ? m[m.length - 1][2] : 'none' }; R.sentClip = { master: last(28), stop: last(29) } }
    T.setAn(fake(.3), fake(.2)); await wait(1700); { const last = n => { const m = out.filter(a => a[0] === 0xB0 && a[1] === n); return m.length ? m[m.length - 1][2] : 'none' }; R.sentAfter = { master: last(28), stop: last(29) } }
    // master clips -> Stop red
    T.setAn(fake(1), fake(.2)); await wait(120); R.stopClip = btn(29);
    // parameter line: turn knob 1 (track 1 volume)
    const t0 = S.tracks[0], v0 = t0.vol; pf.msg(d, [0xB0, 71, 10]); await wait(120);
    R.knob = [v0, t0.vol]; R.line = [[48, 49], [50, 51], [52, 53], [54, 55], [56, 57], [58, 59], [60, 61], [62, 63], [110, 111], [112, 113], [114, 115]].map(r => btn(r[0]));
    await wait(1400); R.lineOff = [48, 56, 114].map(btn);
    // steady state: sends per second
    out.length = 0; await wait(1000); R.sendsPerSec = out.length;
    // pad press selects that column's track
    pf.msg(d, [0x90, 36 + 3, 100]); pf.msg(d, [0x80, 36 + 3, 0]); R.padSel = T.sel() === S.tracks[3].id;
    // bank by one track
    press(45); await wait(60); R.bank = T.p1b(d).tb; press(44);
    // toggle off -> leaves, setting remembered
    if(!bt) return R; R.btHere=[!!document.getElementById('p1mxB'), w.isConnected, !!document.getElementById('mixWin')]; bt.click(); await wait(100); R.off = [d.p1.pmxA | 0, T.UI().p1mx, w.classList.contains('p1mxOn'), bt.classList.contains('on'), lines()[3]];
    bt.click(); await wait(100); R.onAgain = d.p1.pmxA | 0;
    // Session leaves, Volume comes back
    press(51); await wait(60); R.ses = [d.p1.pmxA | 0, !!d.p1.ses]; press(114); await wait(60); R.volBack = d.p1.pmxA | 0; press(51);
    // Device leaves into Device mode (not its browser)
    press(110); await wait(60); R.dev = [d.p1.pmxA | 0, T.p1b(d).em, !!d.p1.br]; press(114); await wait(60);
    // closing the Mixer leaves
    w.querySelector('.fwc').click(); await wait(100); R.closed = [d.p1.pmxA | 0, R.closedEm = T.p1b(d).em]; R.gridAfter = grid().slice(0, 2);
    T.openMixer(); await wait(100); R.reopen = [d.p1.pmxA | 0, !!d.p1.pmxOut, !!d.p1.scales, !!d.p1.br, w.hidden, PMX.mo, T.UI().p1mx];
    // PMX2: Tap Tempo closes / opens the Mixer with pad cues; Shift + Tap taps tempo; Tap glows while open
    const cues = []; const _c = window.p1Cue; window.P1W && (P1W.cue = (dd, k) => { cues.push(k); return _c(dd, k) });
    const bpm0 = S.bpm; out.length = 0;
    press(3); await wait(20); cues.push(T.p1w()); await wait(130); R.tapClose = [!!w.hidden, S.bpm === bpm0, d.p1.pmxA | 0];
    await wait(400); R.tapDim = d.p1.btn.get(3);
    press(3); await wait(20); cues.push(T.p1w()); await wait(130); R.tapOpen = [!w.hidden, d.p1.pmxA | 0];
    const tv = []; for (let i = 0; i < 40; i++) { tv.push(d.p1.btn.get(3)); await wait(50) } R.tapGlow = [...new Set(tv)];
    R.cues = cues;
    R.cuePads = out.filter(a => a[0] === 0x90 && a[1] >= 36).length;
    pf.msg(d, [0xB0, 49, 127]); press(3); await wait(30); press(3); pf.msg(d, [0xB0, 49, 0]); R.shiftTap = [!w.hidden, T.p1b(d).tap.length];
    w.hidden = true; await wait(20); R.appClose = T.p1w();
    return R;
  });
  console.log(JSON.stringify(R, null, 1)); console.log('errors', errs.filter(e => !/Failed to load|404/.test(e)));
  await b.close();
})();
