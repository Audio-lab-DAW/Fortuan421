// for: task PIB
// NODE_PATH=<playwright node_modules> node tools/edits/pib_push_select_bar_test.js index.html
// Prints what the Push really receives (last line write per line) in device mode and in the browser, and the mirror's inverse cells.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1A={', 'window.__T={mk:(k,p)=>mkTrack(k,p),S:()=>S,sel:id=>selectTrack(id),ui:()=>UI};const P1A={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(5000);
  const r = await pg.evaluate(async () => {
    CTL.sysex = true; const out = []; const pf = CTL.profs.find(p => p.id === 'push1');
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    const T = window.__T, S = T.S();
    for (const n of ['Kick drum long name', 'Bassline', 'Strings']) { const t = T.mk('inst', 'saw'); t.name = n; S.tracks.push(t) }
    changed(true); T.sel(S.tracks[1].id);
    CTL.devs.set(d.id, d); pf.attach(d);
    const G = c => c === 127 ? '►' : c === 5 ? '█' : c === 3 ? '▌' : c === 6 ? '·' : c < 32 ? '¿' : String.fromCharCode(c);
    const sent = () => { const L = ['', '', '', '']; for (const a of out) if (a[0] === 0xF0 && a[3] === 0x15 && a[4] >= 0x18 && a[4] <= 0x1B) L[a[4] - 0x18] = a.slice(8, 76).map(G).join(''); else if (a[0] === 0xF0 && a[3] === 0x15 && a[4] >= 0x1C && a[4] <= 0x1F) L[a[4] - 0x1C] = ''; return L };
    const wait = ms => new Promise(r => setTimeout(r, ms)); const res = {};
    await wait(300); res.dev = sent();
    pf.msg(d, [0xB0, 111, 127]); pf.msg(d, [0xB0, 111, 0]); await wait(200); res.browse = sent(); pf.msg(d, [0xB0, 111, 127]); pf.msg(d, [0xB0, 111, 0]); await wait(200);
    pf.msg(d, [0x90, 10, 127]); await wait(50); res.tempo = sent(); pf.msg(d, [0x90, 10, 0]); await wait(50);
    T.ui().p1bar = false; PIB_HOOKS.repaint(); await wait(100); res.arrowSetting = sent(); delete T.ui().p1bar; PIB_HOOKS.repaint(); await wait(100);
    pf.msg(d, [0xB0, 111, 127]); pf.msg(d, [0xB0, 111, 0]); await wait(200);
    let mir = null; try { if (typeof p1pOpen === 'function') p1pOpen(); await wait(400); const M = document.querySelector('.p1pMir'); if (M) { p1pMirPaint(M.parentElement, d); mir = M.querySelectorAll('s.pib').length + ' inverse cells of ' + M.querySelectorAll('s').length + ', line 1: ' + [...M.querySelectorAll('s')].slice(68, 136).map(x => x.classList.contains('pib') ? '#' : '.').join('') } else mir = 'no mirror' } catch (e) { mir = 'err ' + e }
    res.mirrorInverseCells = [String(mir)];
    return res;
  });
  for (const k in r) { console.log('== ' + k); for (const l of r[k]) console.log('[' + l + ']') }
  console.log('errors', errs.slice(0, 5));
  await b.close();
})();
