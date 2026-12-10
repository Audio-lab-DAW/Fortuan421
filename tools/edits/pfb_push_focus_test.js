// for: task PFB
// NODE_PATH=$(npm root -g) node tools/edits/pfb_push_focus_test.js index.html [shot.png]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PBR={', 'window.__T={S:()=>S,sel:()=>selT,mk:(k,p)=>mkTrack(k,p),p1b,selectTrack,groupTracks,grpOf,V:()=>V};const PBR={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1600, height: 1000 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  const r = await pg.evaluate(async () => {
    const T = window.__T, S = T.S(), wait = ms => new Promise(r => setTimeout(r, ms)), R = {};
    try { if (typeof wsClose === 'function') wsClose() } catch (e) { }
    while (S.tracks.length < 10) S.tracks.push(T.mk('inst', 'saw'));
    T.groupTracks([S.tracks[1], S.tracks[2]]); changed(true); await wait(200);
    const G = S.tracks.find(t => t.kind === 'group'); R.boxNoPush = !!document.querySelector('#pfbL>i.on');
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() { } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const press = n => { pf.msg(d, [0xB0, n, 127]); pf.msg(d, [0xB0, n, 0]) };
    const m1 = S.tracks[S.tracks.indexOf(G) + 1]; T.selectTrack(m1.id); await wait(300);
    const boxes = () => [...document.querySelectorAll('#pfbL>i.on')].map(e => e.style.transform + ' ' + e.style.width + 'x' + e.style.height);
    R.boxDev = boxes();
    press(53); await wait(100); const n0 = S.tracks.length; press(48); await wait(300);
    const nt = S.tracks.find(t => t.id === T.sel());
    R.audioIn = [S.tracks.length - n0, nt.kind, T.grpOf(nt) === G, S.tracks.indexOf(nt) === S.tracks.indexOf(m1) + 1];
    // an instrument with the group itself selected: goes at the end of the group
    T.selectTrack(G.id); await wait(100); press(53); await wait(100); press(47); await wait(100); press(48); await wait(300);
    const n2 = S.tracks.find(t => t.id === T.sel()), mem = S.tracks.filter(t => T.grpOf(t) === G);
    R.instIn = [n2.kind, T.grpOf(n2) === G, mem[mem.length - 1] === n2, mem.length];
    // outside a group: no group
    const out = S.tracks[S.tracks.length - 1]; T.selectTrack(out.id); press(53); await wait(100); press(48); await wait(300);
    const n3 = S.tracks.find(t => t.id === T.sel()); R.outside = !T.grpOf(n3);
    // browser open: the app's browser gets a box
    press(110); if (!d.p1.br) press(110); await wait(300); R.boxBrowser = boxes(); press(110); await wait(200);
    press(114); await wait(300); R.boxVol = boxes();
    CTL.devs.delete(d.id); await wait(1200); R.boxGone = boxes().length;
    return R;
  });
  console.log(JSON.stringify(r, null, 1), 'errors', errs.slice(0, 3));
  await b.close();
})();
