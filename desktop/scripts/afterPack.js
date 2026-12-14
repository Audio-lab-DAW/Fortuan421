// Ad-hoc sign the Mac app so macOS shows the normal "Open Anyway" prompt
// instead of "is damaged and can't be opened" (no Apple Developer account needed).
const { execFileSync } = require('child_process');
const path = require('path');
exports.default = async function (context) {
  // task PF P7 (H37): the Explorer thumbnail DLL of .421 songs (built into bin/ by the workflow; optional, the installer registers it when present)
  if (context.electronPlatformName === 'win32') {
    const fs = require('fs'), dll = path.join(__dirname, '..', 'bin', 'pf-thumb.dll');
    if (fs.existsSync(dll)) { // named per version: Explorer's thumbnail process may still hold the previous one while an update installs
      const nm = 'pf-thumb-' + context.packager.appInfo.version + '.dll'; fs.copyFileSync(dll, path.join(context.appOutDir, 'resources', nm)); console.log('  • ' + nm + ' added (Explorer thumbnails of .421 songs)'); }
    else console.log('  • pf-thumb.dll not built: Explorer shows the plain song icon');
    return;
  }
  if (context.electronPlatformName !== 'darwin') return;
  const app = path.join(context.appOutDir, context.packager.appInfo.productFilename + '.app');
  // The macOS 26 icon (task IC1): Assets.car (compiled from icon-assets/mac-icon/AppIcon.icon by scripts/build-mac-icon.sh) beside the
  // old icon.icns, and both named in Info.plist. A release build (CI) must not go out without it; a local build may.
  const fs = require('fs');
  const res = path.join(app, 'Contents', 'Resources'), plist = path.join(app, 'Contents', 'Info.plist');
  const key = (k) => { try { return execFileSync('/usr/libexec/PlistBuddy', ['-c', 'Print :' + k, plist], { encoding: 'utf8' }).trim(); } catch (e) { return ''; } };
  const car = fs.existsSync(path.join(res, 'Assets.car')), icns = fs.existsSync(path.join(res, 'icon.icns'));
  console.log('  • icon: CFBundleIconName=' + key('CFBundleIconName') + ' CFBundleIconFile=' + key('CFBundleIconFile') + ' Assets.car ' + (car ? 'present' : 'MISSING') + ' icon.icns ' + (icns ? 'present' : 'MISSING'));
  // task RI: the round Dock icon needs NO Assets.car (main.js sets the round dock-icon.png only without one); FORTUAN_GLASS_ICON=1 brings it back.
  const glass = process.env.FORTUAN_GLASS_ICON === '1';
  if (process.env.CI && !(icns && /^icon(\.icns)?$/.test(key('CFBundleIconFile')) && (glass ? (car && key('CFBundleIconName') === 'AppIcon') : !car))) {
    throw new Error(glass ? 'Mac icon incomplete: FORTUAN_GLASS_ICON=1 needs Resources/Assets.car + CFBundleIconName=AppIcon and Resources/icon.icns + CFBundleIconFile'
      : 'Mac icon: Resources/icon.icns + CFBundleIconFile needed, and no Assets.car (task RI: it would hide the round Dock icon)');
  }
  // task DIC (14 Dec 2026): a fresh install must never show another icon: the packaged icon.icns is byte for byte the repo's build/icon.icns
  // (not Electron's atom), and the Dock name is set. A CI build stops here otherwise.
  if (process.env.CI) {
    const same = icns && fs.readFileSync(path.join(res, 'icon.icns')).equals(fs.readFileSync(path.join(__dirname, '..', 'build', 'icon.icns')));
    if (!same) throw new Error('Mac icon: Resources/icon.icns is not build/icon.icns (it would show Electron\'s default icon)');
    if (!key('CFBundleDisplayName')) throw new Error('Mac name: CFBundleDisplayName missing');
  }
  // task PF P7 (H37): the Quick Look extensions (Finder thumbnail and space-bar preview of .421 songs), when scripts/build-mac-thumb.sh built them.
  // Optional: without them Finder shows the document icon, and the app can set each song's own icon after a Save (desktop/pf-thumb.js).
  const exts = ['FortuanThumb.appex', 'FortuanPreview.appex'].filter((n) => fs.existsSync(path.join(__dirname, '..', 'bin', n)));
  const plug = path.join(app, 'Contents', 'PlugIns'), ent = path.join(__dirname, '..', 'native', 'pf-thumb', 'mac', 'ext.entitlements');
  for (const n of exts) { fs.mkdirSync(plug, { recursive: true }); fs.rmSync(path.join(plug, n), { recursive: true, force: true }); execFileSync('ditto', [path.join(__dirname, '..', 'bin', n), path.join(plug, n)]); }
  console.log('  • Quick Look extensions: ' + (exts.length ? exts.join(', ') : 'none built'));
  // task RN: the name the Dock and Finder show, "Fortuan 4:2:1 Alpha" (a ':' cannot be in the .app's file name, which stays file-safe)
  const shown = key('CFBundleDisplayName');
  if (shown && shown !== context.packager.appInfo.productFilename) {
    for (const l of fs.readdirSync(res).filter((n) => /\.lproj$/.test(n)).concat(['en.lproj'])) {
      try { fs.mkdirSync(path.join(res, l), { recursive: true }); fs.writeFileSync(path.join(res, l, 'InfoPlist.strings'), 'CFBundleDisplayName = "' + shown + '";\n'); /* never CFBundleName: Electron finds its helpers by it */ } catch (e) { /* that language keeps the file name */ }
    }
    console.log('  • shown name: ' + shown);
  }
  console.log('  • ad-hoc signing', app);
  execFileSync('codesign', ['--force', '--deep', '--sign', '-', app], { stdio: 'inherit' });
  if (exts.length) {   // --deep signs them without the sandbox entitlement Quick Look needs: sign them again with it, then seal the app around them
    for (const n of exts) execFileSync('codesign', ['--force', '--sign', '-', '--entitlements', ent, path.join(plug, n)], { stdio: 'inherit' });
    execFileSync('codesign', ['--force', '--sign', '-', app], { stdio: 'inherit' });
  }
  execFileSync('codesign', ['--verify', '--deep', '--strict', app], { stdio: 'inherit' });
};
