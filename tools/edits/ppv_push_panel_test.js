// for: task PPV
// NODE_PATH=/tmp/pw/node_modules node tools/edits/ppv_push_panel_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),PR:()=>PR,prpS:()=>prpS(),P1M:()=>P1M,P1W:()=>P1W,LIVE:()=>LIVE};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 900 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error' && /Push/.test(m.text())) errs.push(m.text().slice(0, 300)) });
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
  await pg.waitForTimeout(150);
  R.opensOnConnect = await shown();
  R.noTitleBar = await pg.evaluate(() => { const h = document.querySelector('#p1pWin>.fwh'), w = document.getElementById('p1pWin'); return getComputedStyle(h.querySelector('.fwt')).display === 'none' && h.getBoundingClientRect().bottom <= w.getBoundingClientRect().top + 1 });
  await pg.evaluate(() => p1pHide()); await pg.waitForTimeout(80);
  await rep(); await pg.waitForTimeout(150); R.repeatNoPopup = !(await shown()); await rep(); await pg.waitForTimeout(100);
  await pg.evaluate(() => p1pOpen('arp')); await pg.waitForTimeout(100);
  await rep(); await pg.waitForTimeout(150); await rep(); await pg.waitForTimeout(150); R.repeatNoHide = await shown();
  // Scales stays on when its view is left; only Scales in its view turns it off
  const sc = () => pg.evaluate(() => { __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]) });
  await sc(); await pg.waitForTimeout(80); R.scalesView = await pg.evaluate(() => [__d.p1.scales, !!__d.p1.scOn].join());
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 50, 127]); __pf.msg(__d, [0xB0, 50, 0]) }); await pg.waitForTimeout(80);
  R.noteKeepsScales = await pg.evaluate(() => [__d.p1.scales, !!__d.p1.scOn].join());
  await sc(); await pg.waitForTimeout(80); R.scalesBackToView = await pg.evaluate(() => [__d.p1.scales, !!__d.p1.scOn].join());
  // task P1S: played pads light up on the scale piano, live
  const lit = () => pg.evaluate(() => { const c = document.querySelector('#p1pWin .p1pScr canvas'); if (!c || !c.width) return -1; const D = c.getContext('2d').getImageData(0, 0, c.width, c.height).data; let n = 0; for (let i = 0; i < D.length; i += 4) if (D[i + 1] > 200 && D[i + 2] < 160 && (D[i] < 120 || D[i] > 230)) n++; return n });
  const l0 = await lit(); await pg.evaluate(() => { __pf.msg(__d, [0x90, 52, 100]); __pf.msg(__d, [0x90, 54, 100]) }); await pg.waitForTimeout(150); const l1 = await lit(); if (shots) await pg.screenshot({ path: shots + '/ppv-played.png', clip: await pg.evaluate(() => { const r = document.querySelector('#p1pWin .p1pScr').getBoundingClientRect(); return { x: r.x - 4, y: r.y - 4, width: r.width + 8, height: r.height + 8 } }) });
  await pg.evaluate(() => { __pf.msg(__d, [0x80, 52, 0]); __pf.msg(__d, [0x80, 54, 0]) }); await pg.waitForTimeout(150); R.playedOnScale = [l0, l1 > l0 + 50, await lit() === l0];
  await rep(); await pg.waitForTimeout(80);
  R.scalesToRepeat = await pg.evaluate(() => [__d.p1.scales, PRP.on, PRP.pg, !!__d.p1.scOn].join());
  await sc(); await pg.waitForTimeout(80); await sc(); await pg.waitForTimeout(80);
  R.scalesOff = await pg.evaluate(() => [__d.p1.scales, !!__d.p1.scOn].join());
  // task PCH: chords inside Scales on the 9th knob (CC 79), Shift + knob = inversion; pads play the chord, release frees every note
  R.chords = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), o = {}; const was = PRP.on; if (PRP.on) prpOnOff(__d, false);
    __d.p1.scales = true; p1Paint(__d); __pf.msg(__d, [0xB0, 79, 5]); await w(80);
    const UI = __T.UI(); o.type = UI.p1ch.ch; o.line = (__d.p1.disp[3] || '').slice(51).trim(); o.screen = __d.p1.disp.slice(); o.flash = !!(__T.P1W().fx && __T.P1W().fx.dig);
    __d.p1.scales = false; p1Paint(__d); const pad = 36 + 2 * 8 + 1; __pf.msg(__d, [0x90, pad, 100]); await w(50);
    o.notes = [...__T.LIVE().values()].map(L => L.p).sort((a, b) => a - b).join(); __pf.msg(__d, [0x80, pad, 0]); await w(50); o.freed = __T.LIVE().size;
    __d.p1.scales = true; __pf.msg(__d, [0xB0, 49, 127]); o.shiftView = __d.p1.disp.slice(2).map(x => x.slice(51)); __pf.msg(__d, [0x90, 8, 127]); await w(60); await w(80); const blue = () => { const c = document.querySelector('#p1pWin .p1pScr canvas'); if (!c || !c.width) return -1; const D = c.getContext('2d').getImageData(0, 0, c.width, c.height).data; let n = 0; for (let i = 0; i < D.length; i += 4) if (D[i] < 110 && D[i + 1] > 170 && D[i + 2] > 200) n++; return n }; o.shiftTouch = [__d.p1.disp.slice(2).map(x => x.slice(51)), !!__d.p1.pchV, blue()]; __pf.msg(__d, [0x90, 8, 0]); await w(20); __pf.msg(__d, [0xB0, 79, 5]); __pf.msg(__d, [0xB0, 49, 0]); o.inv = UI.p1ch.inv; o.afterShift = __d.p1.disp.slice(2).map(x => x.slice(51));
    __d.p1.scales = false; __pf.msg(__d, [0x90, pad, 100]); await w(50); o.invNotes = [...__T.LIVE().values()].map(L => L.p).sort((a, b) => a - b).join(); __pf.msg(__d, [0x80, pad, 0]); await w(30);
    __d.p1.scales = true; __pf.msg(__d, [0xB0, 49, 127]); for (let i = 0; i < 6; i++) __pf.msg(__d, [0xB0, 79, 5]); __pf.msg(__d, [0xB0, 49, 0]); o.auto = [UI.p1ch.inv, (__d.p1.disp[3] || '').slice(51).trim()]; __pf.msg(__d, [0x90, 8, 127]); await w(40); o.touch = __d.p1.disp.map(x => x.slice(51)); __pf.msg(__d, [0x90, 8, 0]); await w(20); __d.p1.scales = false;
    const play = async q => { __pf.msg(__d, [0x90, q, 100]); await w(40); const n = [...__T.LIVE().values()].map(L => L.p).sort((a, b) => a - b); __pf.msg(__d, [0x80, q, 0]); await w(30); return n };
    const c1 = await play(pad), c2 = await play(pad + 3), c3 = await play(pad + 1); o.autoChords = [c1, c2, c3].map(x => x.join(' ')).join(' | '); o.autoTight = Math.max(...c2, ...c3) - Math.min(...c2, ...c3) <= 12;
    // task PST: Strum on the arpeggiator page (8th knob), spreads the Scales chords on the pads
    prpOnOff(__d, true); for (let i = 0; i < 4; i++) __pf.msg(__d, [0xB0, 78, 10]); await w(60); o.strum = [__T.prpS().strum, (__d.p1.disp[0] || '').slice(60).trim(), (__d.p1.disp[1] || '').slice(60).trim(), !!(__T.P1W().fx && __T.P1W().fx.dig)]; prpOnOff(__d, false);
    __pf.msg(__d, [0x90, pad, 100]); const n0 = __T.LIVE().size; await w(130); o.strumSpread = [n0, __T.LIVE().size]; __pf.msg(__d, [0x80, pad, 0]); await w(30);
    prpOnOff(__d, true); for (let i = 0; i < 8; i++) __pf.msg(__d, [0xB0, 78, 127 - 9]); prpOnOff(__d, false); o.strumOff = __T.prpS().strum;
    __d.p1.scales = true; for (let i = 0; i < 12; i++) __pf.msg(__d, [0xB0, 79, 127 - 4]); o.off = UI.p1ch.ch === ""; UI.p1ch.inv = 0; o.vol = __T.S().master;
    __d.p1.scales = false; p1Paint(__d); if (was) prpOnOff(__d, true); return o });
  await pg.evaluate(() => p1pOpen('arp')); await pg.waitForTimeout(100);
  if (!(await pg.evaluate(() => PRP.on))) { await rep(); await pg.waitForTimeout(150) }
  // two-way: Push rate button -> panel; panel -> Push
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 40, 127]); __pf.msg(__d, [0xB0, 40, 0]) }); await pg.waitForTimeout(60);
  R.pushRate = await pg.evaluate(() => document.querySelector('#p1pWin .p1pRates .p1pk[aria-checked=true]').textContent.slice(0, 4));
  await pg.click('#p1pWin .p1pRates .p1pk[data-v="4"]'); await pg.click('#p1pWin .p1pLc[data-i="2"]>b:nth-child(2)'); await pg.click('#p1pWin .p1pLc[data-i="0"]>b:nth-child(2)'); await pg.click('#p1pWin .p1pLc[data-i="0"]>b:nth-child(2)');
  { const bx = await pg.locator('#p1pWin .p1pLc[data-i="3"]').boundingBox(); await pg.mouse.move(bx.x + bx.width / 2, bx.y + 30); await pg.mouse.down(); await pg.mouse.move(bx.x + bx.width / 2, bx.y - 10, { steps: 5 }); await pg.mouse.up() }
  R.lcd = await pg.evaluate(() => [...document.querySelectorAll('#p1pWin .p1pLcd .p1pLc')].slice(0, 7).map(c => c.children[1].textContent).join('|'));
  R.appToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 26));
  R.repeatGlow = await pg.evaluate(() => { const k = document.querySelector('#p1pWin .p1pk[data-a=arp]'); return [k.classList.contains('lit'), !!k._an, getComputedStyle(k).getPropertyValue('--led').trim()] });
  if (shots) await pg.screenshot({ path: shots + '/ppv-preview.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.evaluate(() => { window.__led = []; const s = __d.out.send; __d.out.send = a => { if (a[0] === 0x90 && [36, 38, 40].includes(a[1])) __led.push(a[1] + ':' + a[2]); return s.call(__d.out, a) }; __pf.msg(__d, [0x90, 36, 100]); __pf.msg(__d, [0x90, 38, 100]); __pf.msg(__d, [0x90, 40, 100]) });
  await pg.waitForTimeout(1300);
  R.arpFlash = await pg.evaluate(() => { const c = {}; for (const x of __led) c[x] = (c[x] || 0) + 1; return c });
  // PST 2: Strum on in a normal style (not Chord): each step strums all held notes, strum ms apart
  R.strumArp = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), L = __T.LIVE(), t = [], s0 = L.set; for (const n of [36, 38, 40]) __pf.msg(__d, [0x90, n, 100]); await w(700); L.set = function (k, v) { if (String(k).startsWith('prp:')) t.push([performance.now(), v.p]); return s0.call(this, k, v) };
    prpSet('smode', 'both'); prpSet('strum', 40); await w(700); L.set = s0; prpSet('strum', 0); prpSet('smode', 'arp');
    const gaps = t.slice(1).map((x, i) => Math.round(x[0] - t[i][0])); return { strum: 40, notes: t.length, gaps: gaps.slice(0, 8).join(','), style: __T.prpS().style } });
  R.chordArp = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), UI = __T.UI(); UI.p1ch = { ch: 'triad', inv: 0, vo: 'close' }; for (const n of [36, 38, 40, 52]) __pf.msg(__d, [0x80, n, 0]); await w(50);
    __pf.msg(__d, [0x90, 44, 100]); await w(50); const n = PRP.held.size; __pf.msg(__d, [0x80, 44, 0]); await w(50); const o = [PRP.on, n, PRP.held.size]; UI.p1ch.ch = ''; return o });
  // PST 4: 9th knob on the Repeat page = Arp / Arp+Strum / Strum; Strum mode: a held pad strums its chord once, release cuts it; from Off the Strum knob restores the last mode
  R.strumMode = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), UI = __T.UI(), L = __T.LIVE(), p1n = () => [...L.keys()].filter(k => String(k).startsWith('p1:')).length; UI.p1ch = { ch: 'triad', inv: 0, vo: 'close' };
    const o = { modes: [pstMode()] }; __pf.msg(__d, [0xB0, 79, 3]); o.modes.push(pstMode()); __pf.msg(__d, [0xB0, 79, 3]); o.modes.push(pstMode()); o.screen = __d.p1.disp[3].slice(51); o.top = __d.p1.disp[0].slice(67);
    __pf.msg(__d, [0x90, 44, 100]); await w(30); o.at30 = p1n(); await w(260); o.at290 = p1n(); __pf.msg(__d, [0x80, 44, 0]); await w(30); o.after = p1n();
    __pf.msg(__d, [0x90, 44, 100]); await w(40); __pf.msg(__d, [0x80, 44, 0]); await w(300); o.cut = p1n();
    __pf.msg(__d, [0xB0, 79, 125]); __pf.msg(__d, [0xB0, 79, 125]); o.modes.push(pstMode()); o.off = __d.p1.disp[1].slice(-12).includes('Off');
    __pf.msg(__d, [0xB0, 78, 2]); o.back = [pstMode(), __T.prpS().strum]; for (let i = 0; i < 3; i++) __pf.msg(__d, [0xB0, 78, 126]); o.knobOff = [pstMode(), __d.p1.disp[1].trim().slice(-8)]; prpSet('strum', 0); prpSet('smode', 'arp'); UI.p1ch.ch = ''; return o });
  // PST 5: Arp + Strum at a slow strum: each strum plays through all held notes before the next starts (no restarts)
  R.strumSlow = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), L = __T.LIVE(), t = [], s0 = L.set; const st0 = __T.prpS().style, oc0 = __T.prpS().oct; prpSet('style', 'up'); prpSet('oct', 1); prpSet('smode', 'both'); prpSet('strum', 200);
    for (const n of [36, 38, 40]) __pf.msg(__d, [0x90, n, 100]); await w(700); L.set = function (k, v) { if (String(k).startsWith('prp:')) t.push([Math.round(performance.now()), v.p]); return s0.call(this, k, v) };
    await w(1600); for (const n of [36, 38, 40]) __pf.msg(__d, [0x80, n, 0]); L.set = s0; prpSet('strum', 0); prpSet('smode', 'arp'); prpSet('style', st0); prpSet('oct', oc0);
    const gaps = t.slice(1).map((x, i) => x[0] - t[i][0]); return { pitches: t.map(x => x[1]).join(','), gaps: gaps.join(','), bpm: __T.S().bpm, rate: __T.prpS().rate, minGap: Math.min(...gaps), max: __T.prpS().strum } });
  // PPV 15: Low pad brightness, a held chord pad: the arpeggio flashes walk through all three green pads at full shade (21), never another pad;
  // two pads pressed and let go together end at their own light (no pad stuck bright)
  R.chordFlash = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), UI = __T.UI(); UI.p1 = UI.p1 || {}; UI.p1.lv = UI.p1.lv || {}; UI.p1.lv.pad = 0; UI.p1ch = { ch: 'triad', inv: 0, vo: 'close' }; const sv = __T.prpS(); prpSet('style', 'up'); prpSet('oct', 1);
    const hot = new Set(), s = __d.out.send; __d.out.send = a => { if ((a[0] & 0xf0) === 0x90 && a[1] >= 36 && a[1] <= 99 && a[2] === 21) if (performance.now() - window.__t0 < 1190) hot.add(a[1]); return s.call(__d.out, a) };
    window.__t0 = performance.now(); __pf.msg(__d, [0x90, 44, 100]); await w(1200); __pf.msg(__d, [0x80, 44, 0]); await w(100); __d.out.send = s; UI.p1ch.ch = ''; prpSet('style', sv.style); prpSet('oct', sv.oct); return [...hot].sort().join(',') });
  // PPV 16: the same with the Scales page open
  R.chordFlashSc = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), UI = __T.UI(); UI.p1 = UI.p1 || {}; UI.p1.lv = UI.p1.lv || {}; UI.p1.lv.pad = 0; UI.p1ch = { ch: 'triad', inv: 0, vo: 'close' }; const sv = __T.prpS(); prpSet('style', 'up'); prpSet('oct', 1);
    __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]); await w(60); const scOn = [__d.p1.scales, PRP.on]; const hot = new Set(), s = __d.out.send; __d.out.send = a => { if ((a[0] & 0xf0) === 0x90 && a[1] >= 36 && a[1] <= 99 && a[2] === 21) if (performance.now() - window.__t0 < 1190) hot.add(a[1]); return s.call(__d.out, a) };
    window.__t0 = performance.now(); __pf.msg(__d, [0x90, 44, 100]); await w(1200); __pf.msg(__d, [0x80, 44, 0]); await w(100); __d.out.send = s; UI.p1ch.ch = ''; prpSet('style', sv.style); prpSet('oct', sv.oct); __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]); await w(60); return scOn.join('/') + ' ' + [...hot].sort().join(',') + ' ' + [__d.p1.scales, PRP.on].join('/') });
  R.twoPads = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), last = {}, s = __d.out.send; __d.out.send = a => { if ((a[0] & 0xf0) === 0x90) last[a[1]] = a[2]; return s.call(__d.out, a) };
    __pf.msg(__d, [0x90, 45, 100]); __pf.msg(__d, [0x90, 47, 100]); await w(500); __pf.msg(__d, [0x80, 45, 0]); __pf.msg(__d, [0x80, 47, 0]); await w(400); __d.out.send = s; delete __T.UI().p1.lv.pad; return [last[45], last[47], __d.p1.led.get(45), __d.p1.led.get(47)].join(',') });
  R.shift = await pg.evaluate(() => { __pf.msg(__d, [0xB0, 49, 127]); const a = __d.p1.b.shift; __pf.msg(__d, [0xB0, 49, 0]); return [a, __d.p1.b.shift] });
  // PPV 13: one held pad, 2 octaves: the flash walks to the pad of the higher note, copies of the held note never flash
  R.arpWalk = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)); for (const n of [36, 38, 40]) __pf.msg(__d, [0x80, n, 0]); await w(100);
    const was = __T.prpS().oct; __pf.msg(__d, [0x90, 52, 100]); const seen = []; const s = __d.out.send; __d.out.send = a => { if (a[0] === 0x90 && a[2] === 21) seen.push(a[1]); return s.call(__d.out, a) };
    await w(1300); __d.out.send = s; __pf.msg(__d, [0x80, 52, 0]); await w(60); const P = [...new Set(seen)]; return { oct: was, pads: P.join(','), together: seen.length } });
  R.live = await pg.evaluate(() => [PRP.cnt > 2, [...document.querySelectorAll('#p1pWin .p1pPads i')].filter(i => i.dataset.c === '#f5c84c' || i.dataset.c === '#3ecf8e').length]);
  if (shots) await pg.screenshot({ path: shots + '/ppv-arp.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.evaluate(() => { __pf.msg(__d, [0x80, 36, 0]); __pf.msg(__d, [0x80, 38, 0]); __pf.msg(__d, [0x80, 40, 0]) });
  // round 5: 16 styles; a pad click in the panel = a Push pad; dragging a step makes a Custom arpeggiator; the selected rate waves dim-bright; pin
  R.styles = await pg.evaluate(() => PRP.STY.length);
  R.padClick = await pg.evaluate(async () => { const n0 = PRP.held.size; const el = document.querySelectorAll('#p1pWin .p1pPads i')[56]; const r = el.getBoundingClientRect(); return [n0, r.x + r.width / 2, r.y + r.height / 2] });
  await pg.mouse.move(R.padClick[1], R.padClick[2]); await pg.mouse.down(); await pg.waitForTimeout(80); R.padHeld = await pg.evaluate(() => PRP.held.size); await pg.mouse.up(); await pg.waitForTimeout(50); R.padReleased = await pg.evaluate(() => PRP.held.size);
  { const bx = await pg.locator('#p1pWin .p1pScr canvas').boundingBox(); await pg.mouse.move(bx.x + bx.width * 0.03, bx.y + bx.height * 0.5); await pg.mouse.down(); await pg.mouse.move(bx.x + bx.width * 0.2, bx.y + 12, { steps: 6 }); await pg.mouse.up() }
  R.custom = await pg.evaluate(() => [__T.prpS().style, (__T.UI().p1arp.cust || []).slice(0, 4).join(','), __d.p1.disp[1].slice(0, 8)]);
  R.rateWave = await pg.evaluate(() => { const P1M = __T.P1M(); const n = 43 - (__T.prpS().rate | 0); const w = P1M.use() ? P1M.wv.find(x => x.num === n) : null; return P1M.use() ? (w ? w.lv.join('/') : 'none') : 'own:' + !!P1P.rIv });
  R.pin = await pg.evaluate(async () => { const w = document.getElementById('p1pWin'); w.querySelector('.p1pPin').click(); await new Promise(r => setTimeout(r, 150)); const a = [w.classList.contains('p1pPinned'), getComputedStyle(w.querySelector('.fwc')).display, w.querySelector('.p1pPads').offsetParent === null, w.clientHeight]; w.querySelector('.p1pPin').click(); await new Promise(r => setTimeout(r, 150)); a.push(w.clientHeight); return a });
  // light layer sits on the buttons (no offset by a title bar)
  R.lightAligned = await pg.evaluate(() => { const L = document.querySelector('#p1pWin .p1p>.lspL'); if (!L) return 'no layer'; const p = L.getBoundingClientRect(), q = document.querySelector('#p1pWin .p1p').getBoundingClientRect(); return Math.abs(p.top - q.top) < 3 });
  // scales tab, root from the panel
  await pg.click('#p1pWin [data-g=tab] button[data-v=sc]'); await pg.click('#p1pWin .p1pKb [data-v="9"]');
  R.rootToPush = await pg.evaluate(() => __d.p1.disp[1].slice(0, 10));
  R.keyOutline = await pg.evaluate(() => { const k = document.querySelector('#p1pWin .p1pKb .on'); return k && k.dataset.v + ':' + getComputedStyle(k).outlineStyle });
  await pg.selectOption('#p1pWin .p1pT[data-t=sc] select[data-s=root]', '2'); await pg.waitForTimeout(150);
  R.rootSelect = await pg.evaluate(() => [document.querySelector('#p1pWin .p1pKb .on').dataset.v, document.querySelector('#p1pWin .p1pKey select').value].join());
  await pg.evaluate(() => { __pf.msg(__d, [0xB0, 55, 127]); __pf.msg(__d, [0xB0, 55, 0]) }); await pg.waitForTimeout(200);
  R.octFlash = await pg.evaluate(async () => { const P1W = __T.P1W(); const g = () => { const L = []; for (let y = 7; y >= 0; y--) { let r = ''; for (let x = 0; x < 8; x++) { const v = P1W.sh.get(36 + y * 8 + x); r += v == null ? '.' : v === 0 ? ' ' : '#' } L.push(r) } return L };
    await new Promise(r => setTimeout(r, 400)); const U = __T.UI(); U.p1 = U.p1 || {}; U.p1.lv = Object.assign({}, U.p1.lv, { pad: 0 }); const sv = []; const s0 = __d.out.send; __d.out.send = a => { if (a[0] === 0x90) sv.push(a[2]); return s0.call(__d.out, a) };
    __pf.msg(__d, [0xB0, 54, 127]); __pf.msg(__d, [0xB0, 54, 0]); await new Promise(r => setTimeout(r, 200)); __d.out.send = s0; delete U.p1.lv.pad; window.__lowSent = [...new Set(sv)].join(); const a = g(), cols = [...new Set([...P1W.sh.values()].filter(v => v))];
    await new Promise(r => setTimeout(r, 600)); return { lowPadsSent: window.__lowSent, oct: document.querySelector('#p1pWin [data-k=octc]').textContent, grid: a, cols, after: P1W.sh.size, panelLit: [...document.querySelectorAll('#p1pWin .p1pPads i')].length } });
  if (shots) await pg.screenshot({ path: shots + '/ppv-octflash.png' }).catch(() => {});
    R.link = await pg.evaluate(async () => { const P1W = __T.P1W(), w = ms => new Promise(r => setTimeout(r, ms)), B = document.querySelector('#p1pWin'), o = {};
    const vis = sel => { const e = B.querySelector(sel); return !!e && !e.hidden };
    if (!__d.p1.scales) { __pf.msg(__d, [0xB0, 58, 127]); __pf.msg(__d, [0xB0, 58, 0]) } await w(200);
    o.scalesMirror = [vis('.p1pMir'), vis('.p1pLcd'), [...B.querySelectorAll('.p1pMir>div:first-child b')].map(b => b.textContent.trim()).join('|'), __T.UI().p1pTab];
    if (window.__shots) {}
    const r0 = __T.PR().root; for (let i = 0; i < 12; i++) __pf.msg(__d, [0xB0, 71, 5]); await w(120); o.rootFlash = [__T.PR().root !== r0, [...new Set([...P1W.sh.values()])].join(), P1W.sh.size];
    await w(500);
    __pf.msg(__d, [0xB0, 50, 127]); __pf.msg(__d, [0xB0, 50, 0]); await w(200); o.noteLeavesScales = [__d.p1.scales, vis('.p1pMir')];
    B.querySelector('[data-g=tab] [data-v=sc]').click(); await w(200); o.tabToPush = __d.p1.scales;
    B.querySelector('[data-g=tab] [data-v=arp]').click(); await w(200); o.tabBack = [__d.p1.scales, PRP.on, vis('.p1pLcd')];
    const pw = B.querySelector('.p1pPw[data-p=arp]'), was = PRP.on; pw.click(); await w(200); o.powerToggles = [was, PRP.on]; pw.click(); await w(200);
    return o });
  R.octCounter = await pg.evaluate(() => [document.querySelector('#p1pWin [data-k=octc]').textContent, document.querySelectorAll('#p1pWin [data-k=octd] u').length, [...document.querySelectorAll('#p1pWin [data-k=octd] u')].findIndex(u => u.classList.contains('on'))].join());
  R.power = await pg.evaluate(() => [...document.querySelectorAll('#p1pWin .p1pPw')].map(x => x.dataset.p + (x.classList.contains('on') ? ':on' : ':off')).join());
  await pg.click('#p1pWin [data-g=tab] button[data-v=sc]'); await pg.waitForTimeout(250); if (shots) await pg.screenshot({ path: shots + '/ppv-scales.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) });
  await pg.click('#p1pWin .p1pk[data-a=accent]'); R.accent = await pg.evaluate(() => !!__d.p1.accent);
  await pg.click('#p1pWin .p1pk[data-a=arp]'); if (await pg.evaluate(() => PRP.on)) await pg.click('#p1pWin .p1pk[data-a=arp]'); R.arpOffStaysOpen = await pg.evaluate(() => !PRP.on && !document.getElementById('p1pWin').hidden);
  // the window keeps its shape: smaller = everything smaller, never bigger than the full size
  R.fit = await pg.evaluate(async () => { const w = document.getElementById('p1pWin'), B = w.querySelector('.p1p'), r0 = [w.clientWidth, w.clientHeight]; w.style.width = '480px'; await new Promise(r => setTimeout(r, 120)); const r1 = [w.clientWidth, w.clientHeight, B.style.transform]; w.style.width = '1800px'; await new Promise(r => setTimeout(r, 120)); return { full: r0, small: r1, big: [w.clientWidth, w.clientHeight], ratio: +(r0[0] / r0[1]).toFixed(3) + ' / ' + (r1[0] / r1[1]).toFixed(3), scroll: w.querySelector('.fwb').scrollHeight <= w.querySelector('.fwb').clientHeight + 2 } });
  if (shots) { await pg.evaluate(async () => { document.getElementById('p1pWin').style.width = '600px'; await new Promise(r => setTimeout(r, 150)) }); await pg.screenshot({ path: shots + '/ppv-small.png', clip: await pg.evaluate(() => { const r = document.getElementById('p1pWin').getBoundingClientRect(); return { x: r.x - 2, y: r.y - 38, width: r.width + 4, height: r.height + 40 } }) }) }
  await pg.click('#p1pWin>.fwh .fwc'); R.closed = await pg.evaluate(() => document.getElementById('p1pWin').hidden);
  console.log(JSON.stringify(R), 'errors', errs.slice(0, 3));
  await b.close();
})();
