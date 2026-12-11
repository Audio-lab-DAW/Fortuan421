// for: task PRK
// NODE_PATH=/tmp/pw/node_modules node tools/edits/prk_live_keys_test.js index.html [shot-dir]
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRK={', 'window.__T={S:()=>S,mk:(k,p)=>mkTrack(k,p),PRK:()=>PRK,py:p=>py(p),KW:()=>KEYW,PR:()=>PR};const PRK={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  await pg.evaluate(() => { const T = __T, S = T.S(); const t = T.mk('inst', 'saw'); t.arm = true; S.tracks.push(t); const c = { id: 'prkc', name: 'Test', start: 0, len: 8, off: 0, notes: [] }; t.clips.push(c); selectTrack(t.id); openPR(t, c) });
  await pg.waitForTimeout(600);
  const key = p => pg.evaluate(p => { const cv = document.querySelector('#pr canvas'); const g = cv.getContext('2d'), r = cv.width / cv.clientWidth; const y = __T.py(p) + __T.PR().rh / 2; const d = g.getImageData(Math.round(__T.KW() * .8 * r), Math.round(y * r), 1, 1).data; return [d[0], d[1], d[2]].join() }, p);
  const R = {};
  R.before = await key(60);
  await pg.evaluate(() => { noteOn(60, .8, 'k:a'); noteOn(64, .8, 'k:b'); noteOn(67, .8, 'k:c') }); await pg.waitForTimeout(200);
  R.chord = [await key(60), await key(64), await key(67)]; R.sig = await pg.evaluate(() => __T.PRK().sig);
  if (shots) await pg.screenshot({ path: shots + '/prk-chord.png', clip: await pg.evaluate(() => { const r = document.querySelector('#pr canvas').getBoundingClientRect(); return { x: r.x, y: r.y, width: 260, height: Math.min(r.height, 420) } }) });
  await pg.evaluate(() => { noteOff('k:a'); noteOff('k:b'); noteOff('k:c') }); await pg.waitForTimeout(200);
  R.after = await key(60);
  R.ok = R.chord.every(x => x === '62,207,142') && R.after === R.before && R.sig === '60,64,67';
  console.log(JSON.stringify(R), 'errors', JSON.stringify(errs)); await b.close(); process.exit(R.ok && !errs.length ? 0 : 1)
})();
