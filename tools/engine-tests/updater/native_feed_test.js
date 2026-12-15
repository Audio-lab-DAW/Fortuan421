// for: task NB
// task NB H25 step 1: the Native Test app's update feed (desktop/native-update.js) against a local server (AL_UPDATE_BASE).
//   node tools/engine-tests/updater/native_feed_test.js
'use strict';
const http = require('http'), path = require('path'), assert = require('assert');
let routes = {}, slow = new Set();
const srv = http.createServer((q, r) => {
  const p = q.url.split('?')[0].replace(/^\//, '');
  if (slow.has(p)) return;   // never answers
  if (!(p in routes)) { r.writeHead(404); return r.end('no'); }
  if (routes[p] === 500) { r.writeHead(500); return r.end('err'); }
  r.writeHead(200, { 'content-type': 'application/json' }); r.end(typeof routes[p] === 'string' ? routes[p] : JSON.stringify(routes[p]));
});
const man = (o) => Object.assign({ kind: 'native-test', version: '0.450', page: '0.450', engine: 'alengine 0.22', engineVersion: '0.22', protocol: 1, shell: '0.450.0',
  tag: 'native-app-30', build: 30, file: 'AudioLab-Pro-Native-Test-0.450-arm64.zip', size: 1234, sha256: 'a'.repeat(64), url: 'https://github.com/x/y/releases/download/native-app-30/z.zip', notes: 'n', complete: true }, o);
const rel = (n, assets, extra) => Object.assign({ tag_name: 'native-app-' + n, draft: false, prerelease: true, assets: assets.map((a) => ({ name: a, browser_download_url: 'x' })) }, extra);
let pass = 0, fail = 0;
async function t(name, fn) { try { await fn(); pass++; console.log('ok   ' + name); } catch (e) { fail++; console.log('FAIL ' + name + ': ' + e.message); } }

srv.listen(0, '127.0.0.1', async () => {
  process.env.AL_UPDATE_BASE = 'http://127.0.0.1:' + srv.address().port + '/';
  const NU = require(path.join(__dirname, '..', '..', '..', 'desktop', 'native-update.js'));
  const inst = { page: '0.444', engineVersion: '0.21', protocol: 1, shell: '0.444.0' };
  await t('newest native-app with manifest is offered', async () => {
    routes = { 'releases.json': [rel(29, ['a.zip', NU.MANIFEST]), rel(30, ['b.zip', NU.MANIFEST]), rel(31, ['c.zip'], { draft: true }), { tag_name: 'desktop-v0.4', assets: [] }], 'native-app-30/native-test-manifest.json': man() };
    const f = await NU.feed(); assert.strictEqual(f.status, 'ok'); assert.strictEqual(f.build.tag, 'native-app-30'); assert.strictEqual(f.build.engineVersion, '0.22');
  });
  await t('zip up, manifest not yet: still being published', async () => {
    routes = { 'releases.json': [rel(30, ['b.zip', NU.MANIFEST]), rel(32, ['c.zip'])], 'native-app-30/native-test-manifest.json': man() };
    const f = await NU.feed(); assert.strictEqual(f.status, 'publishing'); assert.strictEqual(f.tag, 'native-app-32');
  });
  await t('half-written manifest (no complete, bad sha): still being published', async () => {
    routes = { 'releases.json': [rel(30, [NU.MANIFEST])], 'native-app-30/native-test-manifest.json': man({ complete: false }) };
    assert.strictEqual((await NU.feed()).status, 'publishing');
    routes['native-app-30/native-test-manifest.json'] = man({ sha256: 'xyz' }); assert.strictEqual((await NU.feed()).status, 'publishing');
    routes['native-app-30/native-test-manifest.json'] = '{"kind":"native-te'; assert.strictEqual((await NU.feed()).status, 'publishing');
  });
  await t('another kind of manifest (the Developer Release) is never offered', async () => {
    routes = { 'releases.json': [rel(30, [NU.MANIFEST])], 'native-app-30/native-test-manifest.json': man({ kind: 'developer' }) };
    assert.strictEqual((await NU.feed()).status, 'publishing');
  });
  await t('releases list unreadable: raw fallback', async () => {
    routes = { 'releases.json': 500, 'native-feed/native-test.json': man({ tag: 'native-app-33' }) };
    const f = await NU.feed(); assert.strictEqual(f.status, 'ok'); assert.strictEqual(f.via, 'raw'); assert.strictEqual(f.build.tag, 'native-app-33');
  });
  await t('nothing reachable: error, not a hang', async () => {
    routes = { 'releases.json': 500 }; const f = await NU.feed(); assert.strictEqual(f.status, 'error');
  });
  await t('no native build at all: none', async () => { routes = { 'releases.json': [{ tag_name: 'v1', assets: [] }] }; assert.strictEqual((await NU.feed()).status, 'none'); });
  await t('decide: new engine -> FULL, page-only also mentioned', async () => {
    const d = NU.decide(inst, man(), { version: '0.446', needsProtocol: 1 });
    assert.strictEqual(d.kind, 'full'); assert.ok(/^FULL UPDATE: new 421Thalamus engine 0\.22/.test(d.label)); assert.strictEqual(d.pageOnly, false);   // task FUP: never a page-only choice next to a full build
  });
  await t('decide: same engine and shell, newer page -> PAGE', async () => {
    const d = NU.decide(inst, man({ engineVersion: '0.21', shell: '0.444.0', page: '0.444' }), { version: '0.446', needsProtocol: 1 });
    assert.strictEqual(d.kind, 'page'); assert.ok(/^PAGE UPDATE: only the page changes/.test(d.label));
  });
  await t('decide: newer page needs a newer protocol -> only FULL', async () => {
    const d = NU.decide(inst, man({ protocol: 2, engineVersion: '0.30' }), { version: '0.446', needsProtocol: 2 });
    assert.strictEqual(d.kind, 'full'); assert.strictEqual(d.pageOnly, false); assert.ok(/only with the full update/.test(d.sub));
    const d3 = NU.decide(inst, man(), { version: '0.446', minShell: '0.445.0' }); assert.strictEqual(d3.kind, 'full'); assert.strictEqual(d3.pageOnly, false);
    const d2 = NU.decide(inst, null, { version: '0.446', needsProtocol: 2 }); assert.strictEqual(d2.kind, 'none'); assert.ok(/still being published/.test(d2.sub));
  });
  await t('decide: nothing new -> none', async () => { assert.strictEqual(NU.decide(inst, man({ engineVersion: '0.21', shell: '0.444.0', page: '0.444' }), null).kind, 'none');
    // task FUP: same engine and shell but a build with a newer page is a full update too
    assert.strictEqual(NU.decide(inst, man({ engineVersion: '0.21', shell: '0.444.0', page: '0.450' }), null).kind, 'full'); });
  await t('three lines: page, engine with protocol, shell', async () => {
    const L = NU.lines(inst, man(), null); assert.deepStrictEqual(L.map((x) => x[0]), ['Page (index.html)', 'Engine (421Thalamus)', 'App shell']); assert.strictEqual(L[1][1], '0.21, protocol 1'); assert.strictEqual(L[1][2], '0.22, protocol 1');
  });
  // task NB N3 W7: the Windows app reads only the manifest's 'win' entry
  const W = { platform: 'win32-x64', file: 'AudioLab-Pro-Native-Test-Setup-0.450.exe', size: 999, sha256: 'b'.repeat(64), url: 'https://github.com/x/y/releases/download/native-app-30/s.exe' };
  await t('Windows: the win entry is offered (file, size, sha256, url of the installer); the Mac ignores it', async () => {
    routes = { 'releases.json': [rel(30, ['b.zip', 's.exe', NU.MANIFEST])], 'native-app-30/native-test-manifest.json': man({ win: W }) };
    const fm = await NU.feed(); assert.strictEqual(fm.build.size, 1234); assert.ok(/zip$/.test(fm.build.file));
    process.env.AL_NU_PLATFORM = 'win32';
    try { const f = await NU.feed(); assert.strictEqual(f.status, 'ok'); assert.strictEqual(f.build.size, 999); assert.strictEqual(f.build.sha256, 'b'.repeat(64)); assert.ok(/Setup-0\.450\.exe$/.test(f.build.file)); assert.strictEqual(f.build.engineVersion, '0.22'); }
    finally { delete process.env.AL_NU_PLATFORM; }
  });
  await t('Windows: a newest release without a Windows build is skipped; a half-made win entry is still being published', async () => {
    routes = { 'releases.json': [rel(30, ['b.zip', 's.exe', NU.MANIFEST]), rel(31, ['c.zip', NU.MANIFEST])], 'native-app-30/native-test-manifest.json': man({ win: W }), 'native-app-31/native-test-manifest.json': man({ tag: 'native-app-31', engineVersion: '0.23' }) };
    process.env.AL_NU_PLATFORM = 'win32';
    try {
      const f = await NU.feed(); assert.strictEqual(f.status, 'ok'); assert.strictEqual(f.build.tag, 'native-app-30');
      routes['releases.json'] = [rel(30, ['b.zip', 's.exe', NU.MANIFEST]), rel(31, ['c.zip', 'x-Setup.exe', NU.MANIFEST])];
      assert.strictEqual((await NU.feed()).status, 'publishing');
      routes['native-app-31/native-test-manifest.json'] = man({ tag: 'native-app-31', win: Object.assign({}, W, { sha256: 'zz' }) });
      assert.strictEqual((await NU.feed()).status, 'publishing');
      routes = { 'releases.json': [rel(31, ['c.zip', NU.MANIFEST])], 'native-app-31/native-test-manifest.json': man() };
      assert.strictEqual((await NU.feed()).status, 'none');
      routes = { 'releases.json': 500, 'native-feed/native-test.json': man({ win: W }) };
      const r = await NU.feed(); assert.strictEqual(r.via, 'raw'); assert.strictEqual(r.build.size, 999);
    } finally { delete process.env.AL_NU_PLATFORM; }
  });
  await t('15 s limit on every request (here a server that never answers)', async () => {
    routes = { 'native-feed/native-test.json': man() }; slow = new Set(['releases.json']);
    const t0 = Date.now(); const f = await NU.feed(); const dt = Date.now() - t0;
    assert.ok(dt >= NU.LIMIT_MS - 100 && dt < NU.LIMIT_MS + 3000, 'took ' + dt); assert.strictEqual(f.status, 'ok'); slow = new Set();
  });
  console.log((fail ? 'FAILED ' : 'all passed ') + pass + '/' + (pass + fail)); srv.close(); process.exit(fail ? 1 : 0);
});
