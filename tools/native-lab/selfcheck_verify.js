// task NB: reads what a packaged app wrote with AL_NATIVE_SELFCHECK=<file> (desktop/native-engine.js) and fails unless
// the engine, the bridge and the feeder all load from the packaged app, and the settings folder is '<appData>/AudioLab Studio'.
//   node tools/native-lab/selfcheck_verify.js selfcheck.json
'use strict';
const a = JSON.parse(require('fs').readFileSync(process.argv[2], 'utf8'));
console.log(JSON.stringify(a, null, 2));
const bad = [];
for (const k of ['engine', 'bridge', 'feeder', 'packaged']) if (!a[k]) bad.push(k + ' is false');
// task RN (5 Dec 2026): the app 'Fortuan 4:2:1 Alpha' keeps its settings in '<appData>/Fortuan 4-2-1 Alpha' (copied once from AudioLab Studio)
// 14 Dec 2026: the shown name is just 'Fortuan' (desktop/rn-rename.js NAME); the folder keeps the file-safe name
const rnDir = /^fortuan( 4[-:]2[-:]1 alpha)?$/i.test(String(a.name || '').trim()) ? /[\\/]Fortuan 4-2-1 Alpha$/ : /[\\/]AudioLab Studio$/;
if (!rnDir.test(a.userData || '')) bad.push('the settings folder moved: ' + a.userData);
if (bad.length) { console.error('the packaged app cannot run the native engine: ' + bad.join('; ')); process.exit(1); }
console.log('the packaged app loads the engine, the bridge (' + a.bridgeFrom + ') and the feeder; settings in ' + a.userData);
