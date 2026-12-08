// for: task MAC
const { chromium } = require('/tmp/pw/node_modules/playwright-core');
const fs = require('fs'); const html = fs.readFileSync(process.argv[2], 'utf8');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome' });
  for (const mode of ['fail-first', 'fail-again', 'mcu', 'iac']) {
    const ctx = await b.newContext({ userAgent: 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 Chrome/140 Safari/537.36' }); const pg = await ctx.newPage();
    const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.addInitScript((mode) => {
      const mk = (id, name, dir) => ({ id, name, manufacturer: 'X', state: 'connected', type: dir, onmidimessage: null, send() {}, open() { return Promise.resolve() }, close() { return Promise.resolve() } });
      window.__rl = 0; Object.defineProperty(Navigator.prototype, 'platform', { get: () => 'MacIntel' });
      window.__D = { midiRelaunch: () => { window.__rl++; return Promise.resolve({ ok: true }) }, midiRetried: () => Promise.resolve(mode === 'fail-again') };
      navigator.requestMIDIAccess = () => mode.startsWith('fail') ? Promise.reject(new DOMException('Platform dependent initialization failed.', 'InvalidStateError')) : mode === 'iac' ? Promise.resolve({ inputs: new Map([['i1', Object.assign(mk('i1', 'Ableton Push to Cubase', 'input'), { manufacturer: 'Apple Inc.' })]]), outputs: new Map([['o1', Object.assign(mk('o1', 'Ableton Push to Cubase', 'output'), { manufacturer: 'Apple Inc.' })]]), onstatechange: null }) :
        Promise.resolve({ inputs: new Map([['i1', mk('i1', 'X-Touch', 'input')], ['i2', mk('i2', 'nanoKEY2 KEYBOARD', 'input')]]), outputs: new Map([['o1', mk('o1', 'X-Touch', 'output')]]), onstatechange: null });
    }, mode);
    await pg.goto('https://app.test/index.html'); await pg.waitForTimeout(4000);
    await pg.evaluate(() => { window.audiolabDesktop = window.__D; MACM.start() });
    await pg.waitForTimeout(2500);
    const r = await pg.evaluate(() => ({ rl: window.__rl, err: CTL.err, tries: MACM.tries, auto: MACM.n.auto, devs: [...CTL.devs.values()].map(d => d.name + '=' + (d.prof && d.prof.id)), cards: [...document.querySelectorAll('.ovn')].map(e => e.textContent.slice(0, 120)) }));
    console.log(mode, JSON.stringify(r), 'errors', errs.slice(0, 3));
    await ctx.close();
  }
  await b.close();
})();
