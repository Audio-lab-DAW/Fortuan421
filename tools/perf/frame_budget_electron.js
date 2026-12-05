#!/usr/bin/env node
/* Task PX (performance lead): tools/perf/frame_budget.py's measurement in the real desktop app (Electron with desktop/main.js),
   with 421Brain playing when an engine is given. Same in-page half (px_measure.js), same JSON shape, so
   `python3 tools/perf/frame_budget.py --check-json FILE` checks it against the budget.

     xvfb-run -a node tools/perf/frame_budget_electron.js [--size 4k|gate|both] [--secs 10] [--bars 16] [--engine build/alengine] [--json FILE] [--uncapped]
     On a Mac (real GPU, the user's kind of machine): node tools/perf/frame_budget_electron.js --size 4k --engine desktop/bin/alengine

   --engine: the native engine binary (AL_ENGINE; on Linux it plays to its null device, AL_ENGINE_TEST=1). With it the switch is turned on,
   so the numbers show what the page still does while 421Brain plays (lane PW: live web worklet processors and web engine load should be 0).
   Needs: Electron in desktop/node_modules (npm ci in desktop), Node Playwright (NODE_PATH=tools/release-gate/.deps/node_modules or a global one). */
const path = require('path'), fs = require('fs'), os = require('os');
const ROOT = path.resolve(__dirname, '..', '..'), DIR = path.join(ROOT, 'desktop');
const A = process.argv.slice(2), opt = (k, d) => { const i = A.indexOf('--' + k); return i < 0 ? d : (A[i + 1] && !A[i + 1].startsWith('--') ? A[i + 1] : true); };
const SIZES = { '4k': { w: 3840, h: 2160, dsf: 1, zoom: 1.5, label: "3840x2160, zoom 1.5 (the user's screen)" }, gate: { w: 2194, h: 1139, dsf: 1.75, zoom: 1, label: '2194x1139 at 1.75x (the release gate)' } };
const secs = +opt('secs', 10), bars = +opt('bars', 16), beat = +opt('beat', 16), eng = opt('engine', ''), out = opt('json', path.join(__dirname, 'out', 'frame_budget_electron.json'));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const { _electron } = require('playwright');

async function measure(size) {
  const s = SIZES[size], ud = fs.mkdtempSync(path.join(os.tmpdir(), 'alpx-'));
  /* the page the shell loads: this working copy's index.html (as sync-app.js would put it) */
  fs.mkdirSync(path.join(DIR, 'app'), { recursive: true }); fs.copyFileSync(path.join(ROOT, 'index.html'), path.join(DIR, 'app', 'index.html'));
  try { fs.copyFileSync(path.join(ROOT, 'native', 'bridge', 'engine-bridge.js'), path.join(DIR, 'app', 'engine-bridge.js')); } catch (e) {}
  const exe = process.env.ELECTRON || require(path.join(DIR, 'node_modules', 'electron'));
  const args = ['--no-sandbox', '--force-device-scale-factor=' + s.dsf].concat(opt('uncapped', false) ? ['--disable-frame-rate-limit', '--disable-gpu-vsync'] : [], [DIR]);
  const env = Object.assign({ ...process.env, XDG_CONFIG_HOME: ud, HOME: process.platform === 'darwin' ? process.env.HOME : ud }, eng ? { AL_ENGINE: path.resolve(String(eng)), AL_ENGINE_TEST: process.platform === 'linux' ? '1' : (process.env.AL_ENGINE_TEST || '') } : {});
  const app = await _electron.launch({ executablePath: exe, args, env }); const res = { errors: [] };
  try {
    const page = await app.firstWindow(); page.on('pageerror', (e) => res.errors.push(String(e).slice(0, 300)));
    await app.context().addInitScript(require(path.join(ROOT, 'tools', 'test-songs', 'alsong.js')).initScript());
    await app.evaluate(({ BrowserWindow }, a) => { const w = BrowserWindow.getAllWindows()[0]; w.unmaximize(); w.setFullScreen(false); w.setContentSize(a[0], a[1]); }, [s.w, s.h]);
    await page.reload();
    await page.waitForFunction(() => window.AudioLab && window.AudioLab.version && window.audiolabHost && window.audiolabHost.ready && window.audiolabHost.ready(), null, { timeout: 180000 });
    await page.evaluate(() => AudioLab.run('openDemoFractals()')); await sleep(9000);
    await page.evaluate((c) => { AudioLab.run(c); }, fs.readFileSync(path.join(__dirname, 'px_measure.js'), 'utf8'));
    if (eng) { await page.evaluate(() => AudioLab.run('ensureCtx()')); await page.evaluate(() => window.nbToggle()); for (let i = 0; i < 80 && !(await page.evaluate(() => AudioLab.run('NBE.on&&NBE.info?1:0'))); i++) await sleep(250); }
    const st = await page.evaluate((o) => window.__PX.setup(o), { zoom: s.zoom, full: !opt('auto-mode', false), mixer: true, devices: true, bars, beat });
    st.bench = await page.evaluate(() => window.__PX.bench()); st.size = size; st.label = s.label + ', Electron'; res.setup = st;
    let cdp = null; try { cdp = await page.context().newCDPSession(page); await cdp.send('Performance.enable'); } catch (e) { cdp = null; }
    const metrics = async () => { if (!cdp) return null; try { const m = {}; for (const x of (await cdp.send('Performance.getMetrics')).metrics) m[x.name] = x.value; return m; } catch (e) { return null; } };
    const phase = async (sec) => { const m0 = await metrics(), t0 = await page.evaluate(() => window.__PX.now()); await sleep(sec * 1000); const t1 = await page.evaluate(() => window.__PX.now()), m1 = await metrics();
      const o = await page.evaluate((a) => window.__PX.collect(a[0], a[1]), [t0, t1]), n = Math.max(1, o.frames || 1), r = (v) => Math.round(v * 1000) / 1000;
      if (m0 && m1) { const d = (k) => (m1[k] || 0) - (m0[k] || 0); o.chromium = { script: r(d('ScriptDuration') * 1000 / n), style: r(d('RecalcStyleDuration') * 1000 / n), layout: r(d('LayoutDuration') * 1000 / n), task: r(d('TaskDuration') * 1000 / n), styleCount: r(d('RecalcStyleCount') / n), layoutCount: r(d('LayoutCount') / n), mainThreadBusy: r(d('TaskDuration') / Math.max(.001, (t1 - t0) / 1000)) }; }
      return [o, t0, t1]; };
    const started = await page.evaluate((b) => window.__PX.play(b), beat); await sleep(2500);
    let t0, t1; [res.playing, t0, t1] = await phase(secs); res.playing.started = started;
    try { const mt = await page.evaluate(() => window.audiolabDesktop && window.audiolabDesktop.metrics ? window.audiolabDesktop.metrics() : null); if (mt && mt.procs) res.playing.processes = mt.procs.map((p) => ({ type: p.type, name: p.name, cpu: Math.round(p.cpu) })); } catch (e) {}
    if (eng) try { res.playing.engineStatus = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status')); } catch (e) {}
    res.report = await page.evaluate((a) => window.__PX.report(a[0], a[1]), [t0, t1]);
    await page.evaluate(() => window.__PX.stop()); await sleep(4500);
    process.stderr.write(size + ': played, now idle\n'); [res.idle] = await phase(Math.max(3, secs / 2));
  } finally { const pid = app.process().pid; await Promise.race([app.close().catch(() => {}), sleep(4000)]); try { process.kill(pid, 'SIGKILL'); } catch (e) { /* gone */ } }
  return res;
}
(async () => {
  const sz = opt('size', 'both'), list = sz === 'both' ? ['4k', 'gate'] : [sz], R = { tool: 'tools/perf/frame_budget_electron.js', when: new Date().toISOString().slice(0, 16).replace('T', ' ') + ' UTC', secs, sizes: {} };
  for (const k of list) { const o = await measure(k); R.sizes[k] = o; R.version = o.setup && o.setup.version;
    for (const ph of ['playing', 'idle']) { const p = o[ph] || {}; if (p.error) { console.log(k + ' ' + ph + ': ' + p.error); continue; }
      console.log('== ' + k + ' ' + ph.toUpperCase() + ' (Electron' + (o.setup.brain ? ', 421Thalamus plays' : ', web engine') + '): ' + p.fps + ' fps · page work ' + p.pageWork + ' ms a frame (scripts ' + p.scripts.avg + ' + style/layout/paint ' + p.stylePaint.avg + ') = ' + p.pageWorkPerSec + ' ms a second');
      console.log('   areas: ' + Object.entries(p.areas).sort((a, b) => b[1] - a[1]).map(([n, v]) => n + ' ' + v).join(' · '));
      console.log('   other: ' + Object.entries(p.other || {}).slice(0, 8).map(([n, v]) => n + ' ' + v).join(' · '));
      console.log('   page: ' + p.elements + ' elements · ' + p.canvases + ' canvases · web engine ' + JSON.stringify(p.webEngine) + (p.processes ? ' · processes ' + p.processes.map((x) => x.type + ' ' + x.cpu + '%').join(' ') : '')); }
    if (o.errors.length) console.log('   PAGE ERRORS: ' + o.errors.slice(0, 3).join(' | ')); }
  fs.mkdirSync(path.dirname(out), { recursive: true }); fs.writeFileSync(out, JSON.stringify(R, null, 1)); console.log('JSON: ' + path.relative(ROOT, out)); process.exit(0);
})().catch((e) => { console.error('frame_budget_electron: ' + (e && e.stack || e)); process.exit(2); });
