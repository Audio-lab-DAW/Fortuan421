// for: task SPW
/* task SPW (Ilja, 15 Dec 2026): the start-up splash window. Starts the real desktop app with AL_SPLWIN=1 and checks: a small
   960x600 splash window shows first while the main window is hidden, the main window shows once the page is ready, the splash
   then closes, and the page's own start splash is gone.
     xvfb-run -a -s "-screen 0 1920x1200x24" node tools/ui-tests/taskSPW_electron.js   (needs desktop/app/index.html) */
const { _electron } = require('playwright');
const fs = require('fs'), os = require('os'), path = require('path');
(async () => {
  const ud = fs.mkdtempSync(path.join(os.tmpdir(), 'spw-'));
  let exe; try { exe = require(path.join(__dirname, '..', '..', 'desktop', 'node_modules', 'electron')); } catch (e) { exe = undefined; }
  const app = await _electron.launch({ ...(exe ? { executablePath: exe } : {}), args: [path.join(__dirname, '..', '..', 'desktop'), '--user-data-dir=' + ud, '--no-sandbox'], env: { ...process.env, AL_SPLWIN: '1' } });
  const wins = () => app.evaluate(({ BrowserWindow }) => BrowserWindow.getAllWindows().map((w) => ({ v: w.isVisible(), w: w.getBounds().width })));
  let sawSplashAlone = false, mainShown = false;
  for (let i = 0; i < 60 && !mainShown; i++) {
    const st = await wins();
    if (st.some((w) => w.w === 960 && w.v) && st.some((w) => w.w !== 960 && !w.v)) sawSplashAlone = true;
    if (st.length === 1 && st[0].v && st[0].w !== 960) mainShown = true;
    await new Promise((r) => setTimeout(r, 250));
  }
  const m = app.windows().find((p) => p.url().includes('index.html'));
  const hand = m ? await m.evaluate(() => typeof window.spwHand === 'function') : false;
  const pageSplash = m ? await m.evaluate(() => !!document.querySelector('#splash.ld')) : true;
  await app.close();
  const ok = sawSplashAlone && mainShown && !pageSplash && hand;
  console.log(ok ? 'ok' : 'FAIL', JSON.stringify({ sawSplashAlone, mainShown, pageSplash, hand }));
  process.exit(ok ? 0 : 1);
})().catch((e) => { console.error(e); process.exit(1); });
