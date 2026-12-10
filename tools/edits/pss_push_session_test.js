// for: task PSS
// NODE_PATH=/tmp/pw/node_modules node tools/edits/pss_push_session_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PSS={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),F8B:()=>FTL8B,play:()=>play,row:d=>p1bRow(d),geo:t=>{const r=arr.getBoundingClientRect(),z=ZOOM||1,i=S.tracks.indexOf(t);layoutRows();return{x:r.left+(X0+60)*z,y:r.top+(AY+TRY[i]-V.y+10)*z}}};const PSS={');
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
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; window.__out = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { __out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d); window.__d = d; window.__pf = pf;
    while (S.tracks.filter(t => t.kind === 'inst').length < 2) S.tracks.push(__T.mk('inst', 'saw'));
    const T = S.tracks.filter(t => t.kind === 'inst'); selectTrack(T[0].id);
    const ses = ftF8Ses(true); ses.sc.push({ id: 'sA', n: 'Intro' }, { id: 'sB', n: 'Drop' });
    ftF8Put(T[0].id, 'sA', { id: 'cA', start: 0, len: 4, name: 'Riff', color: '#e8743b', notes: [{ p: 60, s: 0, l: 1, v: .8 }] });
    ftF8Put(T[1].id, 'sA', { id: 'cB', start: 0, len: 4, name: 'Bass', color: '#4cc9f0', notes: [{ p: 36, s: 0, l: 1, v: .8 }] });
    ftF8Put(T[0].id, 'sB', { id: 'cC', start: 0, len: 8, name: 'Lead', color: '#b583ff', notes: [{ p: 64, s: 0, l: 1, v: .8 }] });
    ftF8Done(); window.__T0 = T[0]; window.__T1 = T[1];
  });
  await pg.waitForTimeout(300);
  R.mode = await pg.evaluate(() => __T.UI().kbMode);
  // Session on the Push
  await pg.evaluate(() => { __out.length = 0; __pf.msg(__d, [0xB0, 51, 127]); __pf.msg(__d, [0xB0, 51, 0]) }); await pg.waitForTimeout(200);
  R.padsSent = await pg.evaluate(() => { const S = __T.S(), row = __T.row(__d), x = row.indexOf(__T0); return [x, __d.p1.led.get(36 + 7 * 8 + x), __d.p1.btn.get(43), __d.p1.btn.get(42), __d.p1.disp[3]] });
  R.view = await pg.evaluate(() => [...document.querySelectorAll('#kbov .pssv .cl.f')].map(c => c.textContent).join(','));
  // launch the Riff from the Push pad
  await pg.evaluate(() => { const x = __T.row(__d).indexOf(__T0); __pf.msg(__d, [0x90, 36 + 7 * 8 + x, 100]); __pf.msg(__d, [0x80, 36 + 7 * 8 + x, 0]) }); await pg.waitForTimeout(400);
  R.launched = await pg.evaluate(() => [__T.F8B().st.size, ftF8bState(__T0.id, 'sA'), __T.play().on]);
  await pg.waitForTimeout(300);
  R.viewState = await pg.evaluate(() => [...document.querySelectorAll('#kbov .pssv .cl.pl,#kbov .pssv .cl.qd')].map(c => c.textContent + ':' + c.className).join(','));
  R.pulse = await pg.evaluate(() => __out.some(a => a[0] === 0x98 || a[0] === 0x9D));
  if (shots) await pg.locator('#kbov').screenshot({ path: shots + '/kb-push-session-clips.png' });
  // scene button launches scene B
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 42, 127]); __pf.msg(__d, [0xB0, 42, 0]) }); await pg.waitForTimeout(100);
  R.sceneB = await pg.evaluate(() => ftF8bState(__T0.id, 'sB'));
  await pg.evaluate(() => { try { stop() } catch (e) { } });
  // drag the Bass clip out onto the arrangement
  const n0 = await pg.evaluate(() => __T1.clips.length);
  const cell = pg.locator('#kbov .pssv .cl.f', { hasText: 'Bass' }); const bb = await cell.boundingBox();
  const ar = await pg.evaluate(() => __T.geo(__T1));
  await pg.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2); await pg.mouse.down(); await pg.mouse.move(bb.x + 40, bb.y - 40, { steps: 4 }); await pg.mouse.move(ar.x, ar.y, { steps: 8 });
  R.ghost = await pg.evaluate(() => { const g = document.querySelector('.pssG'); return g ? g.className : 'none' });
  await pg.mouse.up(); await pg.waitForTimeout(100);
  R.placed = await pg.evaluate((n0) => { const c = __T1.clips.slice(n0)[0]; return c ? [__T1.clips.length - n0, c.start, c.len] : [0] }, n0);
  console.log(JSON.stringify(R), 'errors', errs.slice(0, 3));
  await b.close();
})();
