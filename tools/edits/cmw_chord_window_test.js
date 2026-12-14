// for: task CMW
// NODE_PATH=/tmp/pw/node_modules node tools/edits/cmw_chord_window_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
// The big Chord memory window: Push-like 8 x 8 pads, plain-word settings, no help text, solid background. Driven with the real mouse.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),LIVE:()=>LIVE,CMB:()=>CMB};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('http://localhost:9/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('http://localhost:9/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  await pg.evaluate(() => { const T = window.__T, S = T.S(); if (!S.tracks.some(t => t.kind === 'inst')) S.tracks.push(T.mk('inst', 'saw')); selectTrack(S.tracks.find(t => t.kind === 'inst').id); T.UI().cmb = null; T.UI().win && delete T.UI().win.cmbWin; cmbOpen(true) });
  await pg.waitForTimeout(400);
  const shot = async n => { if (!shots) return; const r = await pg.evaluate(() => { const e = document.getElementById('cmbWin').getBoundingClientRect(); return { x: e.x - 4, y: e.y - 4, width: e.width + 8, height: e.height + 8 } }); await pg.screenshot({ path: shots + '/cmw-' + n + '.png', clip: r }) };
  const st = () => pg.evaluate(() => { const T = window.__T, c = T.UI().cmb, s = c.ps[c.p], W = document.getElementById('cmbWin'); return { rows: s.cfg.rows, fit: s.cfg.fit, sel: T.CMB().sel, ch: s.ch.slice(0, 24).map(x => x ? x.r + x.q : '-'), nS: W.querySelectorAll('.cmbS').length, nN: W.querySelectorAll('.cmbN').length, live: [...T.LIVE().keys()].filter(k => String(k).startsWith('cmb:')) } });
  const ok = {}, o = await pg.evaluate(() => { const W = document.getElementById('cmbWin'), bg = getComputedStyle(W).backgroundColor, m = bg.match(/[\d.]+/g); return { solid: m.length === 3 || +m[3] === 1, bg, noText: !W.querySelector('.cmbH') && !/On the Push:|top rows are these chords/.test(W.textContent), words: W.querySelector('.cmbW').innerText.replace(/\s+/g, ' ').length } });
  ok.solid = o.solid; ok.noHelpText = o.noText; let s = await st(); ok.grid = s.nS === 16 && s.nN === 48;
  await shot('1-open');
  // pick pad 3, make it sad, on D
  await pg.click('#cmbWin .cmbS[data-i="2"]'); await pg.click('#cmbWin [data-w="q"][data-v="maj"]'); await pg.waitForTimeout(60); s = await st(); ok.mood = s.sel === 2 && s.ch[2] === '9maj';
  await pg.click('#cmbWin [data-w="root"][data-v="2"]'); await pg.waitForTimeout(100); s = await st(); ok.root = s.ch[2] === '2maj'; ok.previewStops = s.live.length === 0;
  // an empty pad gets a chord from one click on a note
  await pg.click('#cmbWin .cmbPow'); await pg.click('#cmbWin [data-cg="fit"] [data-v="strum"]'); s = await st(); ok.fit = s.fit === 'strum';
  // drag the grip: 3 chord rows
  const g = await pg.evaluate(() => { const r = document.querySelector('#cmbWin .cmbDv').getBoundingClientRect(); return { x: r.x + r.width / 2, y: r.y + 3 } });
  await pg.mouse.move(g.x, g.y); await pg.mouse.down(); await pg.mouse.move(g.x, g.y + 20, { steps: 3 }); await pg.mouse.move(g.x, g.y + 46, { steps: 3 }); await pg.mouse.up(); await pg.waitForTimeout(80);
  s = await st(); ok.split = s.rows === 3 && s.nS === 24 && s.nN === 40;
  await pg.click('#cmbWin .cmbS[data-i="18"]'); await pg.click('#cmbWin [data-w="root"][data-v="5"]'); await pg.waitForTimeout(600); s = await st(); ok.emptyAdd = s.ch[18] === '5maj';
  // a note pad sounds while held
  const n = await pg.evaluate(() => { const r = document.querySelector('#cmbWin .cmbN').getBoundingClientRect(); return { x: r.x + 10, y: r.y + 10 } });
  await pg.mouse.move(n.x, n.y); await pg.mouse.down(); await pg.waitForTimeout(150); s = await st(); ok.noteOn = s.live.some(k => k.startsWith('cmb:w:')); await pg.mouse.up(); await pg.waitForTimeout(80); s = await st(); ok.noteOff = s.live.length === 0;
  await pg.click('#cmbWin summary'); await pg.waitForTimeout(100); await shot('2-more');
  ok.advKept = await pg.evaluate(() => { document.querySelector('#cmbWin .cmbS[data-i="0"]').dispatchEvent(new PointerEvent('pointerdown', { bubbles: true })); dispatchEvent(new PointerEvent('pointerup')); return document.querySelector('#cmbWin details').open });
  // closed = nothing painted
  ok.closedIdle = await pg.evaluate(async () => { const W = document.getElementById('cmbWin'); W.querySelector('.fwc').click(); await new Promise(r => setTimeout(r, 50)); const h = W.querySelector('.cmbW').innerHTML; const c = window.__T.UI().cmb; c.ps[c.p].cfg.rows = 2; cmbRefresh(); return W.hidden && W.querySelector('.cmbW').innerHTML === h });
  ok.noErrors = !errs.length; if (errs.length) console.log(errs.slice(0, 5));
  const bad = Object.keys(ok).filter(k => !ok[k]); console.log(JSON.stringify(ok), o.bg); console.log(bad.length ? 'FAIL ' + bad.join(',') : 'PASS'); await b.close(); process.exit(bad.length ? 1 : 0);
})();
