// for: task PPV
// NODE_PATH=/tmp/pw/node_modules node tools/edits/ppv_push_panel_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),PR:()=>PR};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.addInitScript(() => { window.LSP_DPR = 1 });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = {};
  await pg.evaluate(() => {
    const out = []; const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d); window.__d = d; window.__pf = pf;
    const T = window.__T, S = T.S(); let t = S.tracks.find(x => x.kind === 'inst'); if (!t) { t = T.mk('inst', 'saw'); S.tracks.push(t) } selectTrack(t.id); S.bpm = 120;
  });
  await pg.waitForTimeout(100);
  const rep = () => pg.evaluate(() => { __pf.msg(__d, [0xB0, 56, 127]); __pf.msg(__d, [0xB0, 56, 0]) });
  const shown = () => pg.evaluate(() => { const w = document.getElementById('p1pWin'); return !!w && !w.hidden });
  await rep(); await pg.waitForTimeout(150);
  R.repeatOpens = await shown();
  R.noTitleBar = await pg.evaluate(() => { const h = document.querySelector('#p1pWin>.fwh'), w = document.getElementById('p1pWin'); return getComputedStyle(h.querySelector('.fwt')).display === 'none' && h.getBoundingClientRect().bottom <= w.getBoundingClientRect().top + 1 });
  await rep(); await pg.waitForTimeout(150);
  R.repeatAgainHides = !(await shown());
  // opened by Scales, Repeat on then off: hides
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]) }); await pg.waitForTimeout(100);
  R.scalesOpens = await shown();
  await rep(); await pg.waitForTimeout(80); await rep(); await pg.waitForTimeout(120);
  R.repeatHidesAfterScales = !(await shown());
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]) }); await pg.waitForTimeout(60);
  await rep(); await pg.waitForTimeout(150);
  // two-way: Push rate button -> panel; panel -> Push
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 40, 127]); __pf.msg(__d, [0xB0, 40, 0]) }); await pg.waitForTimeout(60);
  R.pushRate = await pg.evaluate(() => document.querySelector('#p1pWin .p1pRates .p1pk[aria-pressed=true]').textContent.slice(0, 4));
  await pg.click('#p1pWin .p1pRates .p1pk[data-v="4"]'); await pg.click('#p1pWin .p1pOc button[data-v="2"]'); await pg.click('#p1pWin .p1pSty button[data-v="updown"]');
  R.appToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 26));
  R.repeatGlow = await pg.evaluate(() => { const k = document.querySelector('#p1pWin .p1pk[data-a=arp]'); return [k.classList.contains('lit'), !!k._an, getComputedStyle(k).getPropertyValue('--led').trim()] });
  if (shots) await pg.screenshot({ path: shots + '/ppv-preview.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.evaluate(() => { __pf.msg(__d, [0x90, 36, 100]); __pf.msg(__d, [0x90, 38, 100]); __pf.msg(__d, [0x90, 40, 100]) });
  await pg.waitForTimeout(1300);
  R.live = await pg.evaluate(() => [PRP.cnt > 2, [...document.querySelectorAll('#p1pWin .p1pPads i')].filter(i => i.dataset.c === '#f5c84c' || i.dataset.c === '#3ecf8e').length]);
  if (shots) await pg.screenshot({ path: shots + '/ppv-arp.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.evaluate(() => { __pf.msg(__d, [0x80, 36, 0]); __pf.msg(__d, [0x80, 38, 0]); __pf.msg(__d, [0x80, 40, 0]) });
  // light layer sits on the buttons (no offset by a title bar)
  R.lightAligned = await pg.evaluate(() => { const L = document.querySelector('#p1pWin .p1p>.lspL'); if (!L) return 'no layer'; const p = L.getBoundingClientRect(), q = document.querySelector('#p1pWin .p1p').getBoundingClientRect(); return Math.abs(p.top - q.top) < 3 });
  // scales tab, root from the panel
  await pg.click('#p1pWin [data-g=tab] button[data-v=sc]'); await pg.click('#p1pWin .p1pKb button[data-v="9"]');
  R.rootToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 10));
  if (shots) await pg.screenshot({ path: shots + '/ppv-scales.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.click('#p1pWin .p1pk[data-a=accent]'); R.accent = await pg.evaluate(() => !!__d.p1.accent);
  await pg.click('#p1pWin .p1pk[data-a=arp]'); R.arpOffStaysOpen = await pg.evaluate(() => !PRP.on && !document.getElementById('p1pWin').hidden);
  await pg.click('#p1pWin>.fwh .fwc'); R.closed = await pg.evaluate(() => document.getElementById('p1pWin').hidden);
  console.log(JSON.stringify(R), 'errors', errs.slice(0, 3));
  await b.close();
})();
