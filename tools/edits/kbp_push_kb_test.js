// for: task KBP
// NODE_PATH=/tmp/pw/node_modules node tools/edits/kbp_push_kb_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const KBP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),LIVE};const KBP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = {};
  await pg.evaluate(() => { const UI = __T.UI(); UI.kbMode = 'qwerty'; UI.kbPiano = true; UI.kbHidden = false; kbSync(); kbDraw() });
  await pg.waitForTimeout(200);
  R.before = await pg.evaluate(() => { const b = document.querySelector('#kbov [data-km=push]'); return [__T.UI().kbMode, b ? b.hidden : 'none'] });
  await pg.evaluate(() => {
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() { } } };
    CTL.devs.set(d.id, d); pf.attach(d); window.__d = d; window.__pf = pf;
    const S = __T.S(); let t = S.tracks.find(x => x.kind === 'inst'); if (!t) { t = __T.mk('inst', 'saw'); S.tracks.push(t) } selectTrack(t.id); p1Paint(d);
  });
  await pg.waitForTimeout(300);
  R.after = await pg.evaluate(() => { const b = document.querySelector('#kbov [data-km=push]'); return [__T.UI().kbMode, b.hidden, b.nextElementSibling && b.nextElementSibling.dataset.km, b.classList.contains('on')] });
  R.litCells = await pg.evaluate(() => [...document.querySelectorAll('#kbov .kbpg i')].filter(i => i.classList.contains('lit')).length);
  await pg.evaluate(() => { __pf.msg(__d, [0x90, 36, 100]); __pf.msg(__d, [0x90, 40, 100]); __pf.msg(__d, [0x90, 43, 100]) });
  await pg.waitForTimeout(120);
  R.notes = await pg.evaluate(() => document.querySelector('#kbov .kbpn').textContent + ' | ' + document.querySelector('#kbov .kbpm').textContent);
  if (shots) await pg.locator('#kbov').screenshot({ path: shots + '/kb-push-note.png' });
  await pg.evaluate(() => { __pf.msg(__d, [0x80, 36, 0]); __pf.msg(__d, [0x80, 40, 0]); __pf.msg(__d, [0x80, 43, 0]) });
  // mouse on a mini pad plays
  const cell = pg.locator('#kbov .kbpg i').nth(56); await cell.hover(); await pg.mouse.down(); await pg.waitForTimeout(80);
  R.mouse = await pg.evaluate(() => [...__T.LIVE.keys()].filter(k => String(k).startsWith('p1')).join(',')); await pg.mouse.up(); await pg.waitForTimeout(50);
  R.mouseUp = await pg.evaluate(() => [...__T.LIVE.keys()].filter(k => String(k).startsWith('p1')).length);
  // session mode mirrors too
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 51, 127]); __pf.msg(__d, [0xB0, 51, 0]) }); await pg.waitForTimeout(120);
  R.session = await pg.evaluate(() => document.querySelector('#kbov .kbpm').textContent);
  if (shots) await pg.locator('#kbov').screenshot({ path: shots + '/kb-push-session.png' });
  await pg.evaluate(() => { __pf.detach(__d); CTL.devs.delete('push-t'); kbpAuto() }); await pg.waitForTimeout(100);
  R.gone = await pg.evaluate(() => [__T.UI().kbMode, document.querySelector('#kbov [data-km=push]').hidden]);
  console.log(JSON.stringify(R), 'errors', errs.slice(0, 3));
  await b.close();
})();
