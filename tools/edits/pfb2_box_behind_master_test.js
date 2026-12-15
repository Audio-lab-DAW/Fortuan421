// for: task PFB2
// NODE_PATH=<node_modules with playwright-core> node tools/edits/pfb2_box_behind_master_test.js index.html
const { chromium } = require('playwright-core');
const MODE = process.argv[3] || 'pmx'; const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PMX={', 'window.__T={openMixer:()=>openMixer(),S:()=>S,mk:(k,p)=>mkTrack(k,p),selectTrack};const PMX={');
(async () => {
  const b = await chromium.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome' }); const all = []; let bad = 0;
  for (const [w, h] of [[1600, 1000], [1280, 720], [1000, 800]]) {
    const pg = await b.newPage({ viewport: { width: w, height: h } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('http://localhost:9/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.goto('http://localhost:9/index.html'); await pg.waitForTimeout(3500);
    const R = await pg.evaluate(async (mode) => {
      const wait = ms => new Promise(r => setTimeout(r, ms)), T = window.__T, out = {};
      const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
      const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() {} } }; CTL.devs.set(d.id, d); pf.attach(d);
      try { if (typeof wsClose === 'function') wsClose() } catch (e) { } while (T.S().tracks.length < 14) T.S().tracks.push(T.mk('inst', 'saw')); changed(true); await wait(300);
      T.openMixer(); await wait(800); if (mode === 'pmx') { pf.msg(d, [0xB0, 114, 127]); pf.msg(d, [0xB0, 114, 0]) } await wait(900);
      const ms = document.querySelector('#mixWin .mxs'), M = ms.querySelector('.mx.master'), strips = [...ms.querySelectorAll('.mx:not(.master)')];
      // last strip: scroll to the end so it sits under the master, then select it
      out.strips = strips.length; ms.scrollLeft = 0; const last = strips[strips.length - 1];
      T.selectTrack(T.S().tracks[T.S().tracks.length - 1].id); await wait(600);
      const tgt = T.S().tracks[T.S().tracks.length - 1], el = ms.querySelector('.mx[data-id="' + tgt.id + '"]'); if (el) ms.scrollLeft += el.getBoundingClientRect().left - (M.getBoundingClientRect().left + 10); await wait(300);
      const boxes = [...document.querySelectorAll('#mixWin pfb-b.on')];
      out.boxes = boxes.length; out.z = boxes.map(x => getComputedStyle(x).zIndex);
      out.masterZ = getComputedStyle(M).zIndex;
      // box vs its strip height, per box
      out.heights = boxes.map(x => { const r = x.getBoundingClientRect(), p = (x.parentElement.matches('.mx') ? x.parentElement : null); return p ? [Math.round(r.height), Math.round(p.getBoundingClientRect().height)] : [Math.round(r.height), null] });
      // is any box point over the master hit by the box?
      const mr = M.getBoundingClientRect(); let over = 0;
      for (const x of boxes) { const r = x.getBoundingClientRect(); for (const [px, py] of [[r.left + 2, r.top + r.height / 2], [r.right - 2, r.top + r.height / 2], [r.left + r.width / 2, r.top + 2]]) { if (px > mr.left && px < mr.right && py > mr.top && py < mr.bottom) { const els = document.elementsFromPoint(px, py); const bi = els.findIndex(e => e.matches && e.matches('pfb-b')), mi = els.findIndex(e => e === M || M.contains(e)); if (bi >= 0 && (mi < 0 || bi < mi)) over++ } } }
      out.overMaster = over; out.scrollPad = getComputedStyle(ms).scrollPaddingRight;
      out.mode = mode; return out;
    }, MODE);
    console.log(w + 'x' + h, JSON.stringify(R), 'errors', JSON.stringify(errs.slice(0, 2)));
    if (R.z.some(z => +z >= +R.masterZ) || !R.boxes || errs.length) bad++; await pg.close();
  }
  await b.close(); process.exit(bad ? 1 : 0);
})();
