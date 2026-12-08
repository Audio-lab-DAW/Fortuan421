const { chromium } = require('/tmp/pw/node_modules/playwright-core');
const fs = require('fs');
const html = fs.readFileSync(process.argv[2], 'utf8');
(async () => {
  const b = await chromium.launch({ executablePath: '/usr/bin/google-chrome', args: ['--autoplay-policy=no-user-gesture-required'] });
  for (const mode of ['fail', 'ok']) {
    const ctx = await b.newContext(); const pg = await ctx.newPage();
    const errs = []; pg.on('pageerror', e => errs.push(String(e)));
    await pg.route('https://app.test/**', r => r.request().url().endsWith('/index.html') ? r.fulfill({ body: html, contentType: 'text/html' }) : r.fulfill({ status: 404, body: '' }));
    await pg.addInitScript((mode) => {
      const mk = (id, name, dir) => ({ id, name, manufacturer: 'Ableton', state: 'connected', type: dir, onmidimessage: null, sent: [], send(a) { this.sent.push([...a]) }, open() { return Promise.resolve() }, close() { return Promise.resolve() } });
      window.__fake = { inputs: new Map([['i1', mk('i1', 'Ableton Push Live Port', 'input')], ['i2', mk('i2', 'Ableton Push User Port', 'input')]]), outputs: new Map([['o1', mk('o1', 'Ableton Push Live Port', 'output')], ['o2', mk('o2', 'Ableton Push User Port', 'output')]]), onstatechange: null };
      window.__calls = 0;
      navigator.requestMIDIAccess = (o) => { window.__calls++; return mode === 'fail' ? Promise.reject(new DOMException('Platform dependent initialization failed.', 'InvalidStateError')) : Promise.resolve(window.__fake) };
    }, mode);
    await pg.goto('https://app.test/index.html');
    await pg.waitForTimeout(4000);
    const r1 = await pg.evaluate(() => { MACM.start(); return 1 });
    await pg.waitForTimeout(500);
    const a = await pg.evaluate(() => ({ err: CTL.err, acc: !!CTL.acc, tries: MACM.tries, fail: MACM.n.fail, calls: window.__calls, devs: [...CTL.devs.values()].map(d => d.name + '=' + (d.prof && d.prof.id)) }));
    console.log(mode, 'after start', JSON.stringify(a));
    await pg.waitForTimeout(3500);
    const c = await pg.evaluate(() => { try { MACM.page(); } catch (e) {} return { fail: MACM.n.fail, tries: MACM.tries, auto: MACM.n.auto, devs: [...CTL.devs.values()].map(d => d.name + '=' + (d.prof && d.prof.id)), page: CTL.host ? (CTL.host.innerText || '').slice(0, 400) : null } });
    console.log(mode, 'later', JSON.stringify(c));
    console.log(mode, 'page errors', errs.slice(0, 5));
    await ctx.close();
  }
  await b.close();
})();
