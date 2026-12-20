// for: task DUO
// NODE_PATH=/tmp/pw/node_modules node tools/edits/duo/duo_test.js index.html   (needs playwright and /usr/bin/google-chrome)
// Chord Match: name, four Push window tabs, full rows on a split change, 80 presets in 10 groups, the grouped picker, note pads by job.
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const PRP={', 'window.__T={UI:()=>UI,S:()=>S,mk:(k,p)=>mkTrack(k,p),CMB:()=>CMB,nm:c=>cmbName(c),mel:(x,y)=>cmbMel(x,y),strip:()=>cmbStrip(),N:()=>CMB_NAME,lib:()=>CMB_LIB.length,G:()=>cmbGrpN()};const PRP={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage({ viewport: { width: 1500, height: 950 } }); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
  await pg.evaluate(() => { for (const s of document.querySelectorAll('#splash,.ws,#ws')) s.remove() });
  const o = await pg.evaluate(async () => { const w = ms => new Promise(r => setTimeout(r, ms)), T = window.__T, S = T.S(), UI = T.UI(), o = {};
    const pf = CTL.profs.find(p => p.id === 'push1'); CTL.sysex = true;
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send() { } } }; CTL.devs.set(d.id, d); pf.attach(d);
    while (S.tracks.filter(x => x.kind === 'inst').length < 2) S.tracks.push(T.mk('inst', 'saw')); selectTrack(S.tracks.find(t => t.kind === 'inst').id); await w(150);
    UI.cmb = null; const c = cmbCfg(); o.name = T.N() === 'Chord Match'; o.lib = T.lib() === 80 && T.G() === 12;
    o.defFull = c.ps[0].ch.every(Boolean);
    c.ps[0].ch.fill(null, 16); c.ps[0].cfg.rows = 2; cmbOpen(); await w(300);
    const W = document.getElementById('p1pWin'); o.tabs = [...W.querySelectorAll('.p1pTabs button')].map(x => x.dataset.v).join() === 'arp,sc,ch,cm';
    W.querySelector('.cmbIn [data-cg="rows"] [data-v="4"]').click(); await w(60); o.full4 = cmbCfg().ps[0].ch.every(Boolean);
    o.rowKeyC = T.nm(cmbCfg().ps[0].ch[16]) === 'Fm6';/* borrowed iv minor 6 of C major (the set's first chord is C) */
    const pat = () => { let r = ''; for (let x = 0; x < 8; x++) { const p = T.mel(x, 0); r += p ? p.deg : '-' } return r };
    pf.msg(d, [0x90, 92, 100]); await w(30); o.patC = pat(); o.lettersC = W.querySelector('.p1pPads>i:nth-child(57)').dataset.cn; pf.msg(d, [0x80, 92, 0]);
    pf.msg(d, [0x90, 94, 100]); await w(30); o.patAm = pat(); o.homeA = T.mel(0, 0).m % 12 === 9 && T.mel(0, 0).root; pf.msg(d, [0x80, 94, 0]); await w(30);
    /* task CMX: chord pads one palette step down, note pads two steps (Ilja 21 Dec: never full) of the followed chord's colour; note pads keep the pad shape */
    const L = n => d.p1.led.get(n) | 0, hc = L(36); o.chordsStep = L(93) % 4 === 2 && hc % 4 === 3 && L(37) === hc && L(38) === hc;
    o.diff = o.patC !== o.patAm && o.patC[0] === '0'; { const el = W.querySelector('.p1pPads>i.cmbNt'); o.square = !!el && !/%/.test(getComputedStyle(el).borderRadius) && getComputedStyle(el).borderRadius === getComputedStyle(W.querySelector('.p1pPads>i:nth-child(1)')).borderRadius; }
    o.trackPickers = !!W.querySelector('.cmbIn .cmbGh select[data-o="ct"]') && !!W.querySelector('.cmbIn .cmbGh select[data-o="mt"]');
    W.querySelector('.cmbIn [data-a="pick"]').click(); await w(60); const P = document.getElementById('cmbPick'); o.pickOpen = !!P && !P.hidden;
    P.querySelector('[data-g="8"]').click(); await w(30); o.moods = P.querySelectorAll('.cpkI').length === 8;
    const q = P.querySelector('input[type=search]'); q.value = 'canon'; q.dispatchEvent(new Event('input', { bubbles: true })); await w(30);
    const it = P.querySelector('.cpkI'); o.search = !!it && /Canon/.test(it.textContent); it.click(); await w(60); o.loaded = T.strip().name === 'Canon' && P.hidden;
    // Chords tab: its power turns Chord Match off
    pchCfg().ch = ''; cmbPchTog(d); await w(30); o.pchOn = pchCfg().ch === 'triad' && !cmbCfg().on; cmbPchTog(d); o.pchOff = pchCfg().ch === '';
    return o });
  const bad = Object.keys(o).filter(k => typeof o[k] === 'boolean' && !o[k]); if (errs.length) bad.push('errors');
  console.log(JSON.stringify(o), errs.slice(0, 3)); console.log(bad.length ? 'FAIL ' + bad.join(',') : 'PASS'); await b.close(); process.exit(bad.length ? 1 : 0);
})();
