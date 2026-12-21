// task NB H25 step 1 (1 Dec 2026): the feed of the Native Test app's full updater. Writes the small manifest that the Mac build
// workflow publishes next to each native pre-release (asset 'native-test-manifest.json') and on the branch 'native-feed'
// (file native-test.json, the raw fallback). The app (desktop/native-update.js) reads it to say what a FULL update brings.
//   node tools/native-lab/native_manifest.js <zip> <tag> <run number> [out file]
// Fields: kind, version (= the page's VERSION), page, engine ("alengine X"), engineVersion, protocol, shell, tag, build, file,
// size, sha256, url, notes, released, complete:true (written last; a manifest without it is "still being published").
// task NB N3 W7 (4 Dec): node native_manifest.js --win <manifest> <Setup.exe> adds the Windows installer as the field 'win'
// ({ platform: 'win32-x64', file, size, sha256, url }) to a manifest written above; no existing field changes (the Mac app ignores
// 'win', a Windows app reads only 'win'). Run by the publish job when that run's windows job made an installer.
'use strict';
const fs = require('fs'), path = require('path'), crypto = require('crypto');
const ROOT = path.join(__dirname, '..', '..');
// task PCV (13 Dec 2026): node native_manifest.js --macx64 <manifest> <x64 zip> adds the Intel Mac zip as the field 'macx64'
// ({ platform: 'darwin-x64', file, size, sha256, url }); an Intel Mac app reads only that field (desktop/native-update.js forPlat).
if (process.argv[2] === '--macx64') {
  const [mf, zip] = process.argv.slice(3);
  if (!mf || !zip) { console.error('usage: native_manifest.js --macx64 <manifest> <x64 zip>'); process.exit(2); }
  const m = JSON.parse(fs.readFileSync(mf, 'utf8'));
  if (!/^(native-test|fortuan-alpha)$/.test(m.kind) || !m.complete || !m.tag) { console.error('not a complete manifest: ' + mf); process.exit(1); }
  const b = fs.readFileSync(zip), f = path.basename(zip);
  if (!/(x64|Intel)[^/]*\.zip$/i.test(f)) { console.error('not an x64 zip: ' + f); process.exit(1); }
  const repo = process.env.GITHUB_REPOSITORY || 'Audio-lab-DAW/Fortuan421';
  m.macx64 = { platform: 'darwin-x64', file: f, size: b.length, sha256: crypto.createHash('sha256').update(b).digest('hex'),
    url: 'https://github.com/' + repo + '/releases/download/' + m.tag + '/' + encodeURIComponent(f) };
  delete m.complete; m.complete = true;
  fs.writeFileSync(mf, JSON.stringify(m, null, 1) + '\n');
  console.log('manifest ' + mf + ': macx64 ' + f + ', ' + b.length + ' bytes');
  process.exit(0);
}
if (process.argv[2] === '--win') {
  const [mf, exe] = process.argv.slice(3);
  if (!mf || !exe) { console.error('usage: native_manifest.js --win <manifest> <Setup.exe>'); process.exit(2); }
  const m = JSON.parse(fs.readFileSync(mf, 'utf8'));
  if (!/^(native-test|fortuan-alpha)$/.test(m.kind) || !m.complete || !m.tag) { console.error('not a complete native-test manifest: ' + mf); process.exit(1); }
  const b = fs.readFileSync(exe), f = path.basename(exe);
  if (!/(Native-Test|Fortuan).*Setup.*\.exe$/i.test(f)) { console.error('not a Native Test or Fortuan installer: ' + f); process.exit(1); }
  const repo = process.env.GITHUB_REPOSITORY || 'Audio-lab-DAW/Audio-Lab-Pro-Alpha';
  m.win = { platform: 'win32-x64', file: f, size: b.length, sha256: crypto.createHash('sha256').update(b).digest('hex'),
    url: 'https://github.com/' + repo + '/releases/download/' + m.tag + '/' + encodeURIComponent(f) };
  delete m.complete; m.complete = true;   // stays the last field
  fs.writeFileSync(mf, JSON.stringify(m, null, 1) + '\n');
  console.log('manifest ' + mf + ': win ' + f + ', ' + b.length + ' bytes');
  process.exit(0);
}
const [zip, tag, run, out] = process.argv.slice(2);
if (!zip || !tag) { console.error('usage: native_manifest.js <zip> <tag> <run> [out]'); process.exit(2); }
const page = (/const VERSION='([\d.]+)'/.exec(fs.readFileSync(path.join(ROOT, 'index.html'), 'utf8')) || [])[1];
const src = fs.readFileSync(path.join(ROOT, 'native', 'engine', 'thalamus', 'parts', 'commands.inc')   // task NUI1: the ready line's home since the library split, 'utf8');
const ready = /\\"ev\\":\\"ready\\",\\"engine\\":\\"alengine ([\d.]+)\\".*?\\"protocol\\":(\d+)/.exec(src);
if (!page || !ready) { console.error('page VERSION or engine ready line not found'); process.exit(1); }
const pkg = JSON.parse(fs.readFileSync(path.join(ROOT, 'desktop', 'package.json'), 'utf8'));
const buf = fs.readFileSync(zip);
const repo = process.env.GITHUB_REPOSITORY || 'Audio-lab-DAW/Audio-Lab-Pro-Alpha';
const file = path.basename(zip);
const m = {
  // task RN: the app 'Fortuan 4:2:1 Alpha' publishes kind 'fortuan-alpha' as fortuan-manifest.json (native-update.js FEEDS.rn)
  kind: /fortuan 4[-:]2[-:]1 alpha/i.test(String(pkg.productName)) ? 'fortuan-alpha' : 'native-test', name: String(pkg.rnDisplayName || pkg.productName || 'AudioLab Pro Native Test'),
  version: page, page, engine: 'alengine ' + ready[1], engineVersion: ready[1], protocol: +ready[2], shell: String(pkg.version || page),
  tag, build: +run || 0, platform: 'darwin-arm64', file, size: buf.length, sha256: crypto.createHash('sha256').update(buf).digest('hex'),
  url: 'https://github.com/' + repo + '/releases/download/' + tag + '/' + encodeURIComponent(file),
  notes: process.env.NB_NOTES || ('421Thalamus ' + ready[1] + ' (the native engine) with page ' + page + '. Unsigned test build: the app reinstalls itself and restarts.'),
  released: new Date().toISOString(), complete: true,
};
const txt = JSON.stringify(m, null, 1) + '\n';
if (out) fs.writeFileSync(out, txt); else process.stdout.write(txt);
if (out) console.log('manifest ' + out + ': ' + m.name + ' ' + page + ', ' + m.engine + ' (protocol ' + m.protocol + '), shell ' + m.shell + ', ' + m.size + ' bytes');
