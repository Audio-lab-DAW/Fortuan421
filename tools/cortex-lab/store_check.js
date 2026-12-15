// for: task CXS
// Checks desktop/cortex-models.js without Electron: a local server plays the release 'cortex-models' (files from
// store_manifest.py); download with checksum, progress, a damaged file refused, offline status from the kept manifest,
// fillScene paths, remove.   node tools/cortex-lab/store_check.js
'use strict';
const http = require('http'), fs = require('fs'), path = require('path'), os = require('os'), cp = require('child_process');
const ROOT = path.join(__dirname, '..', '..');
const CM = require(path.join(ROOT, 'desktop', 'cortex-models.js'));
const dist = fs.mkdtempSync(path.join(os.tmpdir(), 'cxs-dist-')), store = fs.mkdtempSync(path.join(os.tmpdir(), 'cxs-store-'));
cp.execFileSync('python3', [path.join(__dirname, 'store_manifest.py'), dist], { stdio: 'inherit' });
let fails = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) fails++; };
let online = true, damage = '';
const srv = http.createServer((q, r) => {
  if (!online) { r.destroy(); return; }
  const u = q.url;
  if (u === '/rel') { const port = srv.address().port; r.end(JSON.stringify({ assets: fs.readdirSync(dist).map((n) => ({ name: n, browser_download_url: 'http://127.0.0.1:' + port + '/f/' + n })) })); return; }
  if (u.startsWith('/f/')) { const n = u.slice(3); let b = fs.readFileSync(path.join(dist, n)); if (n === damage) { b = Buffer.from(b); b[100] ^= 1; } r.end(b); return; }
  r.statusCode = 404; r.end();
});
srv.listen(0, '127.0.0.1', async () => {
  const prog = [];
  CM.configure({ root: store, fetch: globalThis.fetch, urls: async () => ['http://127.0.0.1:' + srv.address().port + '/rel'], send: (d) => prog.push(d) });
  try {
    let s = await CM.status(true);
    ok(s.online && s.list.length === 5 && s.list.every((m) => !m.have && m.size > 0 && /CC BY 4\.0/.test(m.licence)), 'status lists 5 store models with size and licence, none installed');
    damage = 'brass.perf.cortex';
    let r = await CM.download('brass');
    ok(!r.ok && /checksum/.test(r.err) && !CM.installed('brass') && !fs.existsSync(path.join(store, 'brass.part')), 'a damaged file is refused and nothing is left behind');
    damage = '';
    r = await CM.download('strings');
    ok(r.ok && CM.installed('strings'), 'strings downloads and checks');
    ok(fs.existsSync(path.join(store, 'strings', 'strings.cortex')) && fs.existsSync(path.join(store, 'strings', 'strings.perf.cortex')), 'decoder and performer sit side by side (<id>.cortex, <id>.perf.cortex)');
    ok(prog.some((p) => p.id === 'strings' && p.done), 'progress ends with done');
    const sc = { nodes: [{ id: 't1', inst: { preset: 'cortex', ma: 'strings', mb: 'proxima-beam', mc: 'flute', md: 'none' } }, { id: 't2', inst: { preset: 'cortex', ma: 'strings', mafile: 'own.cortex' } }, { id: 't3', inst: { preset: 'kick', ma: 'strings' } }] };
    const n = CM.fillScene(sc);
    ok(n === 1 && sc.nodes[0].inst.mafile === path.join(store, 'strings', 'strings.cortex') && !sc.nodes[0].inst.mbfile && !sc.nodes[0].inst.mcfile, 'fillScene: installed id gets its absolute path; built-in and missing ids untouched');
    ok(sc.nodes[1].inst.mafile === 'own.cortex' && !sc.nodes[2].inst.mafile, 'fillScene: a project file wins; other instruments untouched');
    online = false; CM.configure({ reset: true });
    s = await CM.status(true);
    ok(!s.online && s.list.length === 5 && s.list.find((m) => m.id === 'strings').have, 'offline: list from the kept manifest, installed model still there');
    r = await CM.download('flute');
    ok(!r.ok && /offline/.test(r.err), 'offline: a new download says offline');
    r = await CM.download('strings');
    ok(r.ok && r.have, 'offline: an installed model needs no network');
    const pk = CM.pick({ id: 'x', files: [{ role: 'full', name: 'x.cortex' }, { role: 'light', name: 'x-light.cortex' }, { role: 'perf', name: 'x.perf.cortex' }] });
    const intel = process.platform === 'darwin' && process.arch === 'x64';
    ok(pk.length === 2 && pk[0].as === 'x.cortex' && pk[0].name === (intel ? 'x-light.cortex' : 'x.cortex') && pk[1].as === 'x.perf.cortex', 'pick: one decoder (Light on Intel Mac) saved as <id>.cortex + performer');
    ok(CM.remove('strings').ok && !CM.installed('strings'), 'remove');
    ok(!CM.remove('../x').ok, 'remove refuses a path');
  } catch (e) { console.error(e); fails++; }
  srv.close(); fs.rmSync(dist, { recursive: true, force: true }); fs.rmSync(store, { recursive: true, force: true });
  console.log(fails ? fails + ' failed' : 'all passed'); process.exit(fails ? 1 : 0);
});
