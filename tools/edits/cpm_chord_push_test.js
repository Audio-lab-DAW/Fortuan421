// for: task CPM
// NODE_PATH=/tmp/pw/node_modules node tools/edits/cpm_chord_push_test.js index.html [shot-dir]   (needs playwright and /usr/bin/google-chrome)
// Chords in the Push panel: split pads, chord sets + hold-Note page, pad looks, the Chords tab. Simulated Push 1.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),LIVE:()=>LIVE,CMB:()=>CMB,br:d=>cmbBrOn(d),dopen:()=>cmbdOpen(),dclose:()=>cmbdClose()};const PRP={');
const shots = process.argv[3] || '';
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e))); pg.on('console', m => { if (m.type() === 'error' && /chord|Push/i.test(m.text())) errs.push(m.text().slice(0, 300)) });
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const R = await pg.evaluate(async () => {
    const w = ms => new Promise(r => setTimeout(r, ms)), o = {}, T = window.__T, S = T.S(), UI = T.UI();
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true; const out = [];
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    CTL.devs.set(d.id, d); pf.attach(d);
    const ins = S.tracks.filter(x => x.kind === 'inst'); let t1 = ins[0], t2 = ins[1];
    if (!t1) { t1 = T.mk('inst', 'saw'); S.tracks.push(t1) } if (!t2) { t2 = T.mk('inst', 'saw'); S.tracks.push(t2) } selectTrack(t1.id); await w(100);
    const live = p => [...T.LIVE().entries()].filter(([k]) => k.startsWith(p)).map(([k, L]) => (L.p + 24));
    const msg = a => d.prof.msg(d, a), pc = a => a.map(m => m % 12).sort((x, y) => x - y).join();
    UI.cmb = null; const c = cmbCfg(); c.ct = t1.id; c.mt = t2.id; o.def = [c.ps[0].name, c.ps[0].cfg.rows, c.ps[0].pin];
    c.ps.push({ name: 'Minor vibe', pin: false, ch: [{ r: 9, q: 'min', o: 4, inv: 0 }, ...Array(31).fill(null)] }); cmbCfg();
    o.oldSetCfg = c.ps[1].cfg.rows; c.ps[1].cfg.rows = 1;
    o.btnGone = !document.getElementById('cmbB');
    // Shift + Note: chords on; split 2 + 6
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]); await w(50);
    o.on = UI.cmb.on; o.line3 = d.p1.disp[3];
    o.rowLeds = { top: d.p1.led.get(92), row2: d.p1.led.get(84), notes6: d.p1.led.get(76) };
    // row 2 chord 1 (Cmaj7) = pad 84
    msg([0x90, 84, 100]); await w(20); o.cmaj7 = pc(live('cmb:c')); msg([0x80, 84, 0]);
    // bottom pads follow it
    msg([0x90, 36, 100]); msg([0x90, 37, 100]); msg([0x90, 38, 100]); msg([0x90, 39, 100]); await w(20); o.notes = pc(live('cmb:m:')); for (const n of [36, 37, 38, 39]) msg([0x80, n, 0]);
    o.freed = T.LIVE().size;
    // strum bottom: 4 notes spread in time
    UI.cmb.ps[0].cfg.fit = 'strum'; UI.cmb.ps[0].cfg.ms = 30; msg([0x90, 36, 100]); await w(5); o.strum0 = live('cmb:m:').length; await w(120); o.strumAll = live('cmb:m:').length; msg([0x80, 36, 0]); await w(20); o.strumOff = live('cmb:m:').length;
    UI.cmb.ps[0].cfg.fit = 'chord';
    // chord strum on top
    UI.cmb.ps[0].cfg.cs = 40; msg([0x90, 92, 100]); await w(5); o.cs0 = live('cmb:c').length; await w(150); o.csAll = live('cmb:c').length; msg([0x80, 92, 0]); UI.cmb.ps[0].cfg.cs = 0;
    // split 4 + 4: pad 68 (y 4) is now a chord pad
    UI.cmb.ps[0].cfg.rows = 4; d.p1.led.clear(); cmbRefresh(d); msg([0x90, 68, 100]); await w(10); o.split4 = T.CMB().hold.get(d); msg([0x80, 68, 0]); UI.cmb.ps[0].cfg.rows = 2; d.p1.led.clear(); cmbRefresh(d);
    // pad look: breathe medium on pad 92 = the Push's pulse channel (0-based 8)
    UI.cmb.ps[0].pc = { 92: { c: '#ff4d4d', fx: 'br2' }, 93: { fx: 'rainbow' } }; out.length = 0; T.CMB().cur = -1; /* task CPS: the chord played last stays white over its pad colour, so no effect on it */ d.p1.led.clear(); cmbRefresh(d); await w(30);
    o.pulse = out.some(a => a[0] === 0x98 && a[1] === 92); o.rbTimer = !!T.CMB().rbT;
    const rb1 = d.p1.led.get(93); await w(1300); o.rbMoved = d.p1.led.get(93) !== rb1;
    // hold Note: chord sets page; tap the 2nd pinned/unpinned set's pad
    msg([0xB0, 50, 127]); await w(400); o.br = T.br(d); o.brLine = d.p1.disp[3].trim(); o.brLine0 = d.p1.disp[0].trim();
    msg([0x90, 93, 100]); msg([0x80, 93, 0]); o.loaded = UI.cmb.p;
    msg([0xB0, 49, 127]); msg([0x90, 93, 100]); msg([0x80, 93, 0]); msg([0xB0, 49, 0]); o.pinned = UI.cmb.ps[1].pin;
    msg([0xB0, 50, 0]); await w(30); o.brClosed = !T.br(d); o.afterLoadLine3 = d.p1.disp[3];
    o.quickTap = (() => { msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); return !T.br(d) })();
    UI.cmb.p = 0; cmbRefresh();
    // the panel: Chords tab
    p1pOpen(); p1pSet(d, 'tab', 'cm'); p1pPaint(); await w(120);
    const W = document.getElementById('p1pWin'), tab = W.querySelector('.p1pT[data-t="cm"]');
    o.tabShown = !!tab && !tab.hidden; o.tabRows = tab ? tab.querySelectorAll('.p1pR').length : 0;
    o.padNames = [...W.querySelectorAll('.p1pPads>i[data-cn]')].slice(0, 4).map(x => x.dataset.cn);
    o.padFx = W.querySelectorAll('.p1pPads>i[data-fx]').length;
    o.setH = Math.round(W.querySelector('.p1pc[data-c="set"]').getBoundingClientRect().height);
    // click split 3 + 5 in the tab
    tab.querySelector('[data-cg="rows"] button[data-v="3"]').click(); await w(30); o.rowsClick = UI.cmb.ps[0].cfg.rows;
    tab.querySelector('[data-cg="rows"] button[data-v="2"]').click();
    // panel pad press (row 1, col 2 = G) selects chord 2
    const pads = W.querySelectorAll('.p1pPads>i'); d.prof.msg(d, [0x90, 93, 100]); d.prof.msg(d, [0x80, 93, 0]); await w(60); o.sel = T.CMB().sel; o.tabChord = tab.querySelector('.p1pR span').parentNode.parentNode.querySelectorAll('.p1pR')[2].querySelector('span').textContent;
    // Sets button in the panel: the sets page on the panel pads; drag set 1 onto pad 3 (after the pinned ones) = moves + unpins
    UI.cmb.ps[1].pin = false; cmbRefresh(); tab.querySelector('[data-a="sets"]').click(); await w(60); p1pPaint(); await w(30);
    o.panelSets = T.br(d); o.panelSetNames = [...W.querySelectorAll('.p1pPads>i[data-cn]')].slice(0, 3).map(x => x.dataset.cn);
    const P = W.querySelectorAll('.p1pPads>i'), r0 = P[0].getBoundingClientRect(), r2 = P[2].getBoundingClientRect();
    const ev = (t, el, x, y, sh) => el.dispatchEvent(new PointerEvent(t, { bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, shiftKey: !!sh, pointerId: 1 }));
    o.firstBefore = UI.cmb.ps[cmbOrder()[0]].name; /* task CPS: the order also holds null padding and the built-in sets (index >= ps.length); the user's sets come first */
    ev('pointerdown', P[0], r0.x + 5, r0.y + 5); ev('pointermove', window, r2.x + 5, r2.y + 5); ev('pointerup', window, r2.x + 5, r2.y + 5); await w(30);
    o.afterDrag = cmbOrder().filter(i => i != null && i < UI.cmb.ps.length).map(i => UI.cmb.ps[i].name + (UI.cmb.ps[i].pin ? '*' : ''));
    // click on pad 0 = load that set
    const P2 = W.querySelectorAll('.p1pPads>i'); ev('pointerdown', P2[0], r0.x + 5, r0.y + 5); ev('pointerup', window, r0.x + 5, r0.y + 5); await w(30); o.clickLoad = UI.cmb.ps[UI.cmb.p].name;
    tab.querySelector('[data-a="sets"]') && W.querySelector('.p1pT[data-t="cm"] [data-a="sets"]').click(); await w(30); o.panelSetsOff = !T.br(d);
    // Settings > Record and MIDI > Chord sets
    try { SFB.open ? SFB.open() : openSettings(); } catch (e) { openSettings() } await w(200); try { SFB.show('record', 'chords') } catch (e) { o.sfbErr = String(e) } await w(150);
    const cs = document.getElementById('cmbSets'); o.setsCard = !!cs && cs.offsetHeight > 0; o.setsRows = cs ? cs.querySelectorAll('.cmbSR').length : 0;
    if (cs) { cs.querySelector('[data-cs="new"]').click(); await w(30); o.setsAfterNew = UI.cmb.ps.length }
    try { closeSet() } catch (e) { document.getElementById('set').hidden = true }
    // the drawer: Chords mode
    T.dopen(); await w(400); const D = document.getElementById('cmbd'); o.drawer = !!D && !D.hidden; o.drawerItems = D ? D.querySelectorAll('.cmbdI').length : 0; o.drawerGrid = D ? D.querySelectorAll('.cmbdC').length : 0;
    const ib = document.querySelector('#ibxBar [data-cmbm]'); o.ibxChordsBtn = !!ib;
    T.dclose(); await w(250);
    // the big window still works
    cmbOpen(true); await w(80); const BW = document.getElementById('cmbWin'); o.bigWin = !!BW && !BW.hidden && BW.querySelectorAll('.cmbS').length;
    BW.hidden = true;
    // off
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]); await w(30); o.off = !UI.cmb.on;
    msg([0xB0, 49, 127]); msg([0xB0, 50, 127]); msg([0xB0, 50, 0]); msg([0xB0, 49, 0]); await w(30);
    return o
  });
  if (shots) { const r = await pg.evaluate(() => { const e = document.getElementById('p1pWin').getBoundingClientRect(); return { x: e.x, y: e.y, width: e.width, height: e.height } }); await pg.screenshot({ path: shots + '/cpm-panel.png', clip: r }); await pg.evaluate(() => { window.__T.dopen() }); await pg.waitForTimeout(500); await pg.screenshot({ path: shots + '/cpm-drawer.png' }) }
  console.log(JSON.stringify(R, null, 1)); console.log('errors', errs);
  await b.close();
})();
