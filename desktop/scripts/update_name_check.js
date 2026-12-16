// task FUA (Ilja, 16 Dec 2026, 22:07: "We can't have users have to manually reinstall the app over and over again").
// Shells built on 14-15 Dec (up to 1.533) never offered a full update: the app's shown name became just "Fortuan" (desktop/rn-rename.js
// NAME) while the updater only accepted "Native Test" / "Fortuan 4:2:1 Alpha", so nativeUpdateCheck answered nativeTest:false and
// such an app could only get out by a manual install. This check runs in the release gate (check a) and in the native build, so a
// renamed app can never ship with an updater that does not recognise it again:
//   1. desktop/native-update.js, set up with the app's real names (NAME and FILE), answers nativeTest:true and offers a full update
//      for a build with a newer shell;
//   2. the page's own name test (nbN2Nt in index.html) accepts the same names.
//   node desktop/scripts/update_name_check.js [index.html]      exit 0 when both hold
'use strict';
const fs = require('fs'), path = require('path');
const ROOT = path.join(__dirname, '..', '..');
const RN = require(path.join(ROOT, 'desktop', 'rn-rename.js'));
process.env.AL_UPDATE_BASE = process.env.AL_UPDATE_BASE || 'http://127.0.0.1:9/';   // no network: the feed fails fast, the name test still runs
const NU = require(path.join(ROOT, 'desktop', 'native-update.js'));
const fail = [];
(async () => {
  for (const name of [RN.NAME, RN.FILE]) {
    const handlers = {};
    const ipcMain = { handle: (k, f) => { handlers[k] = f; } };
    const app = { getVersion: () => '1.0.0', getName: () => name, getPath: () => require('os').tmpdir(), isPackaged: true };
    NU.setup({ ipcMain, app, pageVersion: () => '1.0', name: () => name, quit: () => {}, quitNow: () => {} });
    let r = null; try { r = await handlers['al:nu-check'](null, { page: null }); } catch (e) { fail.push(name + ': al:nu-check threw ' + e.message); continue; }
    if (!r || r.nativeTest !== true) fail.push('the updater does not see the app "' + name + '" as itself (nativeTest ' + (r && r.nativeTest) + '): it would never offer a full update');
  }
  const d = NU.decide({ page: '1.0', engineVersion: '1.0', protocol: 1, shell: '1.0.0' }, { page: '1.0', engineVersion: '1.0', protocol: 1, shell: '1.1.0', version: '1.0' }, null);
  if (!d || d.kind !== 'full') fail.push('a build with a newer app shell is not offered as a full update (' + (d && d.kind) + ')');
  const html = fs.readFileSync(process.argv[2] || path.join(ROOT, 'index.html'), 'utf8');
  const m = /function nbN2Nt\(\)\{[^\n]*?\.nt=(\/[^\n]*?\/i?)\.test\(NBN\.name\)/.exec(html);
  if (!m) fail.push('nbN2Nt not found in index.html');
  else { const re = eval(m[1]); for (const name of [RN.NAME, RN.FILE]) if (!re.test(name)) fail.push('the page (nbN2Nt) does not see "' + name + '" as the native app'); }
  if (fail.length) { console.log('update name check FAILED:\n- ' + fail.join('\n- ')); process.exit(1); }
  console.log('update name check: ok (' + RN.NAME + ', ' + RN.FILE + ')');
  process.exit(0);
})();
