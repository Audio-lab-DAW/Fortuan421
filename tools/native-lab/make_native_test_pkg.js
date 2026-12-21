// task NB: turns desktop/package.json into the native app's (used by .github/workflows/native-app.yml and by the
// packaged-app check on Linux). Since task RN (5 Dec 2026) it is THE app "Fortuan 4:2:1 Alpha": bundle id com.fortuan.421,
// productName "Fortuan 4-2-1 Alpha", settings in '<appData>/Fortuan 4-2-1 Alpha' (desktop/main.js copies the old
// '<appData>/AudioLab Studio' there once). The earlier "AudioLab Pro Native Test" and com.audiolab.nativetest are superseded.
//   node tools/native-lab/make_native_test_pkg.js            (in the repo root; writes desktop/package.json)
'use strict';
const fs = require('fs'), path = require('path');
const ROOT = path.join(__dirname, '..', '..'), D = path.join(ROOT, 'desktop');
/* task RN (5 Dec 2026, the user: "yes rename"): this is THE app now, "Fortuan 4:2:1 Alpha" (desktop/rn-rename.js). The file-safe name
   "Fortuan 4-2-1 Alpha" is the productName (the .app, the .exe, the shortcuts, the settings folder: a ':' is a path separator in Finder
   and not allowed in Windows file names); the Dock, the menu bar, the installer and About show "Fortuan 4:2:1 Alpha". A new bundle id
   com.fortuan.421 and a new update feed (fortuan-manifest.json). The old names above are superseded. */
const RN = require(path.join(D, 'rn-rename.js'));
const NAME = process.env.AL_NATIVE_NAME || RN.FILE, SHOWN = process.env.AL_NATIVE_NAME || RN.NAME;
const ver = (/const VERSION='([\d.]+)'/.exec(fs.readFileSync(path.join(ROOT, 'index.html'), 'utf8')) || [])[1];
if (!ver) throw new Error('VERSION not found in index.html');
const pj = path.join(D, 'package.json'), p = JSON.parse(fs.readFileSync(pj, 'utf8')), b = p.build;
p.productName = b.productName = NAME; b.appId = RN.BUNDLE_ID; p.rnDisplayName = SHOWN;
p.description = b.copyright = SHOWN;
// CFBundleName must stay the productName: Electron finds its helper apps by it ('<CFBundleName> Helper.app'; build 79 stopped at start with
// another name). The Dock and Finder take CFBundleDisplayName (also written as InfoPlist.strings by afterPack.js).
b.mac.extendInfo = Object.assign({}, b.mac.extendInfo, { CFBundleDisplayName: SHOWN, LSHasLocalizedDisplayName: true,
  NSMicrophoneUsageDescription: SHOWN + ' needs audio input access to record and to list your audio output devices.',
  NSAudioCaptureUsageDescription: SHOWN + ' records the sound this computer plays (YouTube, music apps) when you choose Computer audio as a track\'s input.' });   // task SAR: macOS 14.2+ Core Audio tap
b.files = Array.from(new Set((b.files || []).concat(['rn-rename.js'])));
// Ilja 15 Dec 2026: readable file names 'Fortuan-Apple-Silicon-<version>-Axolotl.zip' (release name from index.html RELEASE_NAME); Intel Macs 'Apple-Intel', Windows 'Windows-Setup'
const RELN = ((/const RELEASE_NAME='([^']*)'/.exec(fs.readFileSync(path.join(ROOT, 'index.html'), 'utf8')) || [])[1] || '').replace(/[^\w]+/g, '-');
const FN = 'Fortuan', TAIL = '-' + ver + (RELN ? '-' + RELN : '');
const file = FN + '-Apple-' + (process.env.AL_MAC_ARCH === 'x64' ? 'Intel' : 'Silicon') + TAIL + '.${ext}';   // e.g. AudioLab-Pro-Native-Test-0.387-arm64.zip
const eng = { from: 'bin/alengine', to: 'bin/alengine' };
b.mac.extraResources = (b.mac.extraResources || []).filter(x => fs.existsSync(path.join(D, typeof x === 'string' ? x : x.from)));
// task NB H25: the engine's version and protocol beside it, so the update window and About can say which engine this app carries
const src = fs.readFileSync(path.join(ROOT, 'native', 'engine', 'thalamus', 'parts', 'commands.inc')   // task NUI1: the ready line's home since the library split, 'utf8');
const rd = /\\"ev\\":\\"ready\\",\\"engine\\":\\"alengine ([\d.]+)\\".*?\\"protocol\\":(\d+)/.exec(src);
if (!rd) throw new Error('engine ready line not found in native/engine/thalamus/parts/commands.inc');
fs.mkdirSync(path.join(D, 'bin'), { recursive: true });
fs.writeFileSync(path.join(D, 'bin', 'alengine-version.json'), JSON.stringify({ engine: 'alengine ' + rd[1], engineVersion: rd[1], protocol: +rd[2] }) + '\n');
const engV = { from: 'bin/alengine-version.json', to: 'bin/alengine-version.json' };
// task RN: the Fortuan icon next to 421Brain, so the plug-in host (alengine's plug-in windows) shows it (plug_ui_mac.mm)
const rnIcon = { from: 'icon-assets/fortuan-icon.png', to: 'bin/fortuan-icon.png' };
b.mac.extraResources.push(eng, engV, rnIcon);
// task RN: a zip for the in-app updater and a DMG to install by hand (background and volume icon from tools/icon-lab/fortuan/ship.py)
// task PCV (13 Dec 2026): AL_MAC_ARCH=x64 makes the Intel Mac app (GitHub's Intel Mac, job mac-intel): x64 targets and the x64 onnxruntime kept
const MARCH = process.env.AL_MAC_ARCH === 'x64' ? 'x64' : 'arm64';
b.mac.target = [{ target: 'zip', arch: [MARCH] }, { target: 'dmg', arch: [MARCH] }]; b.mac.artifactName = file;
if (MARCH === 'x64') b.mac.files = (b.mac.files || []).map(x => x === '!node_modules/onnxruntime-node/bin/napi-v6/darwin/x64/**' ? '!node_modules/onnxruntime-node/bin/napi-v6/darwin/arm64/**' : x).filter(x => !/darwin\/arm64\/libonnxruntime/.test(x));
b.dmg = { title: NAME, icon: 'build/icon.icns', background: 'build/background.png', window: { width: 540, height: 380 }, iconSize: 96,
  contents: [{ x: 140, y: 170, type: 'file' }, { x: 400, y: 170, type: 'link', path: '/Applications' }], writeUpdateInfo: false, artifactName: file };
b.linux = Object.assign({}, b.linux, { target: ['dir'], extraResources: [eng, engV], artifactName: file, executableName: 'audiolab-native-test' });
// task NB N3 W6 part 1: the Windows Native Test installer (NSIS, a normal full installer per user; built for information on
// GitHub's Windows machine in native-ci.yml, not published yet). Its own appId keeps it apart from the Developer Release.
const engW = { from: 'bin/alengine.exe', to: 'bin/alengine.exe' };
if (b.win) {
  b.win = Object.assign({}, b.win, { target: [{ target: 'nsis', arch: ['x64'] }], artifactName: FN + '-Windows-Setup' + TAIL + '.${ext}',
    extraResources: (b.win.extraResources || []).filter(x => fs.existsSync(path.join(D, typeof x === 'string' ? x : x.from))).concat([engW, engV]) });
  b.nsis = Object.assign({}, b.nsis, { artifactName: FN + '-Windows-Setup' + TAIL + '.${ext}', shortcutName: NAME, uninstallDisplayName: SHOWN });   // task RN: Start menu and desktop shortcuts 'Fortuan 4-2-1 Alpha'
}
b.publish = null;
fs.writeFileSync(pj, JSON.stringify(p, null, 2) + '\n');
console.log(SHOWN + ' (' + NAME + ', ' + b.appId + ') ' + ver + ': ' + file);
