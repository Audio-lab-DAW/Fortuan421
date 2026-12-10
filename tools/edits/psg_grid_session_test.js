// for: task PSG
// NODE_PATH=/tmp/pw/node_modules node tools/edits/psg_grid_session_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PSG={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),F8B:()=>FTL8B,play:()=>play,row:()=>lpRow()};const PSG={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = {};
  if (!(await pg.evaluate(() => !!window.__T))) { console.log('page errors', errs); await b.close(); return }
  await pg.evaluate(() => {
    const UI = __T.UI(), S = __T.S(); UI.kbMode = 'piano'; UI.kbPiano = true; UI.kbHidden = false; kbSync();
    const pf = CTL.profs.find(p => p.id === 'grid'); CTL.sysex = true; window.__out = [];
    const d = { id: 'lp-t', name: 'Launchpad Mini MK3 LPMiniMK3 MIDI', prof: pf, out: { send(a) { __out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d); window.__d = d; window.__pf = pf;
    while (S.tracks.filter(t => t.kind === 'inst').length < 2) S.tracks.push(__T.mk('inst', 'saw'));
    const T = S.tracks.filter(t => t.kind === 'inst'); selectTrack(T[0].id);
    const ses = ftF8Ses(true); ses.sc.push({ id: 'sA', n: 'Intro' }, { id: 'sB', n: 'Drop' });
    ftF8Put(T[0].id, 'sA', { id: 'cA', start: 0, len: 4, name: 'Riff', color: '#e8743b', notes: [{ p: 60, s: 0, l: 1, v: .8 }] });
    ftF8Put(T[1].id, 'sA', { id: 'cB', start: 0, len: 4, name: 'Bass', color: '#4cc9f0', notes: [{ p: 36, s: 0, l: 1, v: .8 }] });
    ftF8Put(T[0].id, 'sB', { id: 'cC', start: 0, len: 8, name: 'Lead', color: '#b583ff', notes: [{ p: 64, s: 0, l: 1, v: .8 }] });
    ftF8Done(); window.__T0 = T[0]; window.__T1 = T[1];
  });
  await pg.waitForTimeout(400);
  R.mode = await pg.evaluate(() => [__T.UI().kbMode, (document.querySelector('#kbov .seg.kbm [data-km="push"]') || {}).textContent]);
  // the Launchpad's grid shows the clips: top row = scene A, column of T0
  R.pads = await pg.evaluate(() => { const M = __d.g.M, x = __T.row().indexOf(__T0); return [x, __d.g.out.get('n' + lpNote(M, x, 0)), __d.g.out.get('n' + lpNote(M, x, 2)), __d.g.out.get('c' + (89))] });
  R.view = await pg.evaluate(() => [...document.querySelectorAll('#kbov .pssv .cl.f')].map(c => c.textContent).join(','));
  // launch the Riff from the Launchpad pad
  await pg.evaluate(() => { const M = __d.g.M, n = lpNote(M, __T.row().indexOf(__T0), 0); __pf.msg(__d, [0x90, n, 100]); __pf.msg(__d, [0x90, n, 0]) }); await pg.waitForTimeout(500);
  R.launched = await pg.evaluate(() => [__T.F8B().st.size, ftF8bState(__T0.id, 'sA'), __T.play().on]);
  await pg.waitForTimeout(300);
  R.pulse = await pg.evaluate(() => __out.some(a => a[0] === 0x92 || a[0] === 0x91));
  R.viewState = await pg.evaluate(() => [...document.querySelectorAll('#kbov .pssv .cl.pl,#kbov .pssv .cl.qd')].map(c => c.textContent).join(','));
  // scene button 2 launches scene B
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 79, 127]) }); await pg.waitForTimeout(100);
  R.sceneB = await pg.evaluate(() => ftF8bState(__T0.id, 'sB'));
  if (shots) await pg.locator('#kbov').screenshot({ path: shots + '/kb-launchpad-session.png' });
  await pg.evaluate(() => { try { stop() } catch (e) { } });
  // Keys mode: the mini view mirrors the grid's lights; a mini pad plays
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, __d.g.M.top.keys, 127]) }); await pg.waitForTimeout(300);
  R.keys = await pg.evaluate(() => [__d.g.mode, document.querySelector('#kbov .kbpu').classList.contains('ses'), document.querySelectorAll('#kbov .kbpg i.lit').length, document.querySelector('#kbov .kbpm').textContent]);
  const pad = await pg.locator('#kbov .kbpg i').nth(56).boundingBox(); await pg.mouse.move(pad.x + pad.width / 2, pad.y + pad.height / 2); await pg.mouse.down(); await pg.waitForTimeout(150);
  R.played = await pg.evaluate(() => [document.querySelector('#kbov .kbpn').textContent, [...__d.g.held].length]);
  if (shots) await pg.locator('#kbov').screenshot({ path: shots + '/kb-launchpad-keys.png' });
  await pg.mouse.up(); await pg.waitForTimeout(100); R.released = await pg.evaluate(() => [...__d.g.held].length);
  // unplug: back to the mode before
  await pg.evaluate(() => { __pf.detach(__d, true); __d.prof = null; CTL.devs.delete(__d.id) }); await pg.waitForTimeout(200);
  R.after = await pg.evaluate(() => __T.UI().kbMode);
  console.log(JSON.stringify(R), 'errors', errs.slice(0, 3));
  await b.close();
})();
