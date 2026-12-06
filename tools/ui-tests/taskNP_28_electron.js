// for: task NP 28
/* Task NP 28 (lane V): the wiring in the real desktop app (desktop/main.js, preload.js, lt-midi.js): the page's {npMidiPort:true}
   port reaches the listening window through the preload and the shell ('al:np-port'), each setting is acknowledged with the inputs,
   an injected key (AL_LT_TEST=1) is reported back on the port and goes to the shell's 'al:native-live' (counted in the main process),
   a learned note is not, and lane J's own fast path still works beside it (no page errors).
     node desktop/scripts/sync-app.js; xvfb-run -a node tools/ui-tests/taskNP_28_electron.js [desktop dir] */
const { _electron } = require('playwright');
const path = require('path'), os = require('os'), fs = require('fs');
const DIR = path.resolve(process.argv[2] || path.join(__dirname, '..', '..', 'desktop'));
const fail = []; const ok = (c, m, i) => { console.log((c ? 'ok   ' : 'FAIL ') + m + (i !== undefined ? ' ' + JSON.stringify(i).slice(0, 300) : '')); if (!c) fail.push(m); };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
(async () => {
  const ud = fs.mkdtempSync(path.join(os.tmpdir(), 'alnp28-'));
  const exe = process.env.ELECTRON || require(path.join(DIR, 'node_modules', 'electron'));
  const app = await _electron.launch({ executablePath: exe, args: ['--no-sandbox', '--autoplay-policy=no-user-gesture-required', DIR], env: { ...process.env, XDG_CONFIG_HOME: ud, AL_LT_TEST: '1' } });
  const page = await app.firstWindow(); const errs = [];
  page.on('pageerror', (e) => errs.push(String(e).slice(0, 300)));
  await page.waitForFunction(() => window.AudioLab && window.AudioLab.version, null, { timeout: 90000 }); await sleep(3000);
  const LTM = path.join(DIR, 'lt-midi.js'); const inject = (b) => app.evaluate((x, [f, b]) => process.mainModule.require(f).inject(b), [LTM, b]);
  ok(await page.evaluate(() => window.audiolabNpMidi === true), 'the shell offers the engine port (preload)');
  /* count what reaches the shell's 'al:native-live' (the engine is not running here: the shell's own handler ignores it) */
  await app.evaluate(({ ipcMain }) => { global.__npLive = []; ipcMain.on('al:native-live', (e, o) => global.__npLive.push(o)); });
  await page.evaluate(() => { const mc = new MessageChannel(); window.__NP = { got: [], port: mc.port1 }; mc.port1.onmessage = (e) => __NP.got.push(e.data); window.postMessage({ npMidiPort: true }, '*', [mc.port2]);
    mc.port1.postMessage({ cfg: { ports: [], blk: [70], learn: false, tracks: ['tk1'], v: 1 } }); });
  await sleep(2500);
  const acks = await page.evaluate(() => __NP.got.filter((d) => d.ack != null));
  ok(acks.length >= 1 && acks[0].ack === 1 && Array.isArray(acks[0].ins), 'the listening window acknowledges the setting with its inputs', acks);
  ok((await app.evaluate(({ BrowserWindow }) => BrowserWindow.getAllWindows().some((w) => /lt-midi/.test(w.webContents.getURL())))), 'the listening window was made for the engine port alone');
  await inject([0x90, 72, 100]); await sleep(300); await inject([0x80, 72, 0]); await sleep(300);
  const live = await app.evaluate(() => global.__npLive);
  ok(live.length === 2 && live[0].n === 'tk1' && live[0].t === 'on' && live[0].p === 48 && live[1].t === 'off', "the key and key-up reach the shell's 'al:native-live'", live);
  ok((await page.evaluate(() => __NP.got.filter((d) => d.np).length)) === 1, 'the page is told the key was sent');
  await inject([0x90, 70, 100]); await sleep(300); await inject([0x80, 70, 0]); await sleep(300);
  ok((await app.evaluate(() => global.__npLive.length)) === 2, 'a learned note is not sent');
  await page.evaluate(() => __NP.port.postMessage({ cfg: { ports: [], blk: [], learn: false, tracks: [], v: 2 } })); await sleep(300);
  await inject([0x90, 60, 100]); await sleep(300);
  ok((await app.evaluate(() => global.__npLive.length)) === 2, 'no tracks named: nothing is sent');
  await sleep(500);
  ok(errs.length === 0, 'no page errors', errs);
  const gone = await app.evaluate(async ({ BrowserWindow }) => { const m = BrowserWindow.getAllWindows().find((w) => /index\.html/.test(w.webContents.getURL())); m.destroy(); await new Promise((r) => setTimeout(r, 500)); return BrowserWindow.getAllWindows().length; }).catch(() => 0);
  ok(gone === 0, 'closing the app window leaves no hidden window behind', gone);
  try { await app.evaluate(({ app }) => app.exit(0)); } catch (e) { /* gone */ }
  console.log(fail.length ? 'FAILED ' + fail.length : 'all passed'); process.exit(fail.length ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(2); });
