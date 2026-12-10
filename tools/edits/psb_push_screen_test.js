// for: task PSB
// NODE_PATH=<playwright node_modules> node tools/edits/psb_push_screen_test.js index.html   (prints the 4 screen lines per mode; ► = 127, █ ▌ · = bar glyphs 5, 3, 6)
const { chromium } = require('playwright');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8').replace('const P1A={', 'window.__T={mk:(k,p)=>mkTrack(k,p),S:()=>S,sel:id=>selectTrack(id)};const P1A={');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  const pg = await b.newPage(); const errs = []; pg.on('pageerror', e => errs.push(String(e)));
  await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
  await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(5000);
  const r = await pg.evaluate(async () => {
    CTL.sysex = true; const out = []; const pf = CTL.profs.find(p => p.id === 'push1');
    const d = { id: 'push-t', name: 'Ableton Push Live Port', prof: pf, out: { send(a) { out.push([...a]) } } };
    const T = window.__T, S = T.S();
    for (const n of ['Kick drum long name', 'Bass', 'Strings']) { const t = T.mk('inst', 'saw'); t.name = n; S.tracks.push(t) }
    changed(true); T.sel(S.tracks[1].id);
    CTL.devs.set(d.id, d); pf.attach(d);
    const G = c => c === 127 ? '►' : c === 5 ? '█' : c === 3 ? '▌' : c === 6 ? '·' : c === 4 ? '▐' : c < 32 ? '¿' : String.fromCharCode(c);
    const scr = () => d.p1.disp.map(l => [...l].map(ch => G(ch.charCodeAt(0))).join('').replace(/(.{17})/g, '$1|'));
    const wait = ms => new Promise(r => setTimeout(r, ms)); const res = {};
    await wait(300); res.dev = scr();
    pf.msg(d, [0xB0, 114, 127]); pf.msg(d, [0xB0, 114, 0]); await wait(100); res.vol = scr();
    pf.msg(d, [0x90, 0, 127]); for (let i = 0; i < 6; i++) pf.msg(d, [0xB0, 71, 120]); await wait(100); res.volTouch = scr();
    pf.msg(d, [0x90, 0, 0]); await wait(100);
    pf.msg(d, [0xB0, 115, 127]); pf.msg(d, [0xB0, 115, 0]); pf.msg(d, [0xB0, 72, 20]); pf.msg(d, [0xB0, 72, 20]); await wait(100); res.pan = scr();
    pf.msg(d, [0x90, 10, 127]); await wait(50); res.tempo = scr(); pf.msg(d, [0x90, 10, 0]);
    pf.msg(d, [0x90, 8, 127]); await wait(50); res.master = scr(); pf.msg(d, [0x90, 8, 0]);
    pf.msg(d, [0xB0, 51, 127]); pf.msg(d, [0xB0, 51, 0]); await wait(100); res.session = scr();
    return res;
  });
  for (const k in r) { console.log('== ' + k); for (const l of r[k]) console.log('[' + l + ']') }
  console.log('errors', errs.slice(0, 5));
  await b.close();
})();
