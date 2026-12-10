// for: task P1P
// NODE_PATH=/tmp/pw/node_modules node tools/edits/p1p_push_panel_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),PR:()=>PR};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = {};
  R.btnBefore = await pg.evaluate(() => { const g = document.getElementById('p1pG'); return g ? (g.hidden ? 'hidden' : 'shown') : 'none' });
  await pg.evaluate(() => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d); window.__d = d; window.__pf = pf;
    const T = window.__T, S = T.S(); let t = S.tracks.find(x => x.kind === 'inst'); if (!t) { t = T.mk('inst', 'saw'); S.tracks.push(t) } selectTrack(t.id); S.bpm = 120;
  });
  await pg.waitForTimeout(100);
  R.btnAfter = await pg.evaluate(() => { const g = document.getElementById('p1pG'); const m = document.querySelector('#tr .mgrp:not(#p1pG)'); return (g && !g.hidden ? 'shown' : 'hidden') + (g && g.nextElementSibling === m ? ', left of the Mixer group' : ', NOT next to mixer') });
  // Repeat on the Push opens the panel by itself
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 56, 127]); __pf.msg(__d, [0xB0, 56, 0]) });
  await pg.waitForTimeout(150);
  R.autoOpen = await pg.evaluate(() => { const w = document.getElementById('p1pWin'); return !!w && !w.hidden && document.querySelector('#p1pWin [data-a=arp]').classList.contains('on') });
  // Push -> app: rate button + knob; app -> Push: click 1/8 and Octave 3
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 40, 127]); __pf.msg(__d, [0xB0, 40, 0]); __pf.msg(__d, [0xB0, 75, 10]) });
  await pg.waitForTimeout(60);
  R.pushToApp = await pg.evaluate(() => [document.querySelector('#p1pWin .seg[data-g=rate] button.on').textContent, document.querySelector('#p1pWin output[data-o=swing]').textContent]);
  await pg.click('#p1pWin .seg[data-g=rate] button[data-v="2"]'); await pg.click('#p1pWin .seg[data-g=oct] button[data-v="3"]');
  R.appToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 30));
  // hold a chord and look
  await pg.evaluate(() => { __pf.msg(__d, [0x90, 36, 100]); __pf.msg(__d, [0x90, 38, 100]); __pf.msg(__d, [0x90, 40, 100]) });
  await pg.waitForTimeout(700);
  R.live = await pg.evaluate(() => [document.querySelector('#p1pWin [data-k=ns]').textContent, document.querySelectorAll('#p1pWin .p1pSt i.a').length, [...document.querySelectorAll('#p1pWin .p1pPads i')].filter(i => i.dataset.c === '#f5c84c' || i.dataset.c === '#3ecf8e').length]);
  if (shots) await pg.locator('#p1pWin').screenshot({ path: shots + '/push-panel-arp.png' });
  if (shots) await pg.screenshot({ path: shots + '/push-panel-full.png' });
  await pg.evaluate(() => { __pf.msg(__d, [0x80, 36, 0]); __pf.msg(__d, [0x80, 38, 0]); __pf.msg(__d, [0x80, 40, 0]) });
  // Scales on the Push: highlighted, root change from the Push knob shows in the panel
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]); __pf.msg(__d, [0xB0, 71, 3]) });
  await pg.waitForTimeout(80);
  R.scales = await pg.evaluate(() => [document.querySelector('#p1pWin [data-a=scales]').classList.contains('on'), document.querySelector('#p1pWin .p1pc[data-c=sc]').classList.contains('hi'), document.querySelector('#p1pWin .seg[data-g=root] button.on').textContent, __d.p1.disp[1].slice(0, 10)]);
  await pg.click('#p1pWin .seg[data-g=root] button[data-v="9"]');
  R.rootToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 10));
  await pg.click('#p1pWin [data-a=accent]'); R.accent = await pg.evaluate(() => !!__d.p1.accent);
  if (shots) await pg.locator('#p1pWin').screenshot({ path: shots + '/push-panel-scales.png' });
  await pg.click('#p1pWin [data-a=arp]'); R.arpOff = await pg.evaluate(() => !PRP.on);
  await pg.click('#p1pB'); R.closed = await pg.evaluate(() => document.getElementById('p1pWin').hidden && !document.getElementById('p1pB').classList.contains('on'));
  await pg.evaluate(() => __pf.detach(__d)); await pg.waitForTimeout(50);
  R.goneAfterDetach = await pg.evaluate(() => { CTL.devs.delete('push-t'); p1pBtn(); return document.getElementById('p1pG').hidden });
  console.log(JSON.stringify(R, null, 1), 'errors', errs.slice(0, 3));
  await b.close();
})();
