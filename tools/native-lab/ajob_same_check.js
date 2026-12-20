// task CPP: the page's own analysis functions (taken from index.html as they are) against 421Thalamus's job ports (alajob),
// on the same audio, every float compared bit for bit. Usage: node tools/native-lab/ajob_same_check.js [path to alajob]
// Exit code 0 = every part of every case identical.
'use strict';
const fs = require('fs'), path = require('path'), os = require('os'), cp = require('child_process');
const ROOT = path.join(__dirname, '..', '..'), HTML = fs.readFileSync(path.join(ROOT, 'index.html'), 'utf8');
const BIN = process.argv[2] || process.env.ALAJOB || path.join(ROOT, 'native', 'build', 'alajob');
// a top-level function's whole text, by matching braces (strings and regexes in these functions hold no braces)
function fnText(name) {
  const i = HTML.indexOf('\nfunction ' + name + '('); if (i < 0) throw new Error('no function ' + name);
  let k = HTML.indexOf('{', i), d = 0;
  for (; k < HTML.length; k++) { const c = HTML[k]; if (c === '{') d++; else if (c === '}' && --d === 0) break; }
  return HTML.slice(i + 1, k + 1);
}
function constText(name) { const m = HTML.match(new RegExp('const DSW_COL=[^;]*;')); if (!m) throw new Error('no ' + name); return m[0]; }
const env = {};
// eslint-disable-next-line no-new-func
new Function('env', constText('DSW_FC') + ';let dirty=false;const CLC={clear(){}};' + fnText('peaks') + ';' + fnText('dsBandJob') + ';env.peaks=peaks;env.dsBandJob=dsBandJob;')(env);
function wav(file, sr, chs) {
  const n = chs[0].length, c = chs.length, b = Buffer.alloc(44 + n * c * 4);
  b.write('RIFF', 0); b.writeUInt32LE(36 + n * c * 4, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(3, 20); b.writeUInt16LE(c, 22);
  b.writeUInt32LE(sr, 24); b.writeUInt32LE(sr * c * 4, 28); b.writeUInt16LE(c * 4, 32); b.writeUInt16LE(32, 34); b.write('data', 36); b.writeUInt32LE(n * c * 4, 40);
  for (let i = 0; i < n; i++) for (let k = 0; k < c; k++) b.writeFloatLE(chs[k][i], 44 + (i * c + k) * 4);
  fs.writeFileSync(file, b);
}
function rnd(seed) { let s = seed >>> 0; return () => { s = (s * 1664525 + 1013904223) >>> 0; return s / 4294967296; }; }
function signal(kind, n, sr, seed) {
  const r = rnd(seed), a = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    const t = i / sr;
    if (kind === 'noise') a[i] = (r() * 2 - 1) * .7;
    else if (kind === 'sweep') a[i] = .8 * Math.sin(2 * Math.PI * (30 * t + 900 * t * t));
    else if (kind === 'drums') { const bt = t % .5, e = Math.exp(-bt * 18); a[i] = e * (Math.sin(2 * Math.PI * (55 + 120 * Math.exp(-bt * 40)) * bt) + (r() - .5) * (bt > .25 ? .9 : .1)); }
    else if (kind === 'quiet') a[i] = (r() - .5) * 1e-4;
    else a[i] = 0;
  }
  return a;
}
const CASES = [
  { name: 'stereo noise+sweep 48k', sr: 48000, n: 48000 * 7 + 13, ch: ['noise', 'sweep'] },
  { name: 'mono drums 44.1k', sr: 44100, n: 44100 * 5 + 1, ch: ['drums'] },
  { name: 'stereo drums+quiet 96k', sr: 96000, n: 96000 * 3 + 7, ch: ['drums', 'quiet'] },
  { name: 'short stereo (fewer frames than bins)', sr: 48000, n: 1500, ch: ['noise', 'drums'] },
  { name: 'silence stereo', sr: 48000, n: 48000, ch: ['zero', 'zero'] },
];
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'ajob-')); let bad = 0;
const same = (a, b) => { if (!a || !b || a.length !== b.length) return 'length ' + (a && a.length) + ' vs ' + (b && b.length); const x = new Uint32Array(a.buffer, a.byteOffset, a.length), y = new Uint32Array(b.buffer, b.byteOffset, b.length); let d = 0, first = -1; for (let i = 0; i < x.length; i++) if (x[i] !== y[i]) { d++; if (first < 0) first = i; } return d ? d + ' differ (first at ' + first + ': ' + a[first] + ' vs ' + b[first] + ')' : ''; };
(async () => {
  for (const [ci, C] of CASES.entries()) {
    const chs = C.ch.map((k, j) => signal(k, C.n, C.sr, 421 + ci * 7 + j)), inF = path.join(tmp, 'in' + ci + '.wav'), outF = path.join(tmp, 'out' + ci + '.f32');
    wav(inF, C.sr, chs);
    const buf = { numberOfChannels: chs.length, length: C.n, sampleRate: C.sr, getChannelData: k => chs[k] };
    const P = env.peaks(buf), N = P.length / 2, e = {};
    env.dsBandJob(buf, N, e); while (!e.ok) await new Promise(r => setTimeout(r, 5));
    const t0 = Date.now(), res = JSON.parse(cp.execFileSync(BIN, [JSON.stringify({ kind: 'wave', in: inF, out: outF, peaks: true, bands: true, n: N })]).toString());
    const raw = fs.readFileSync(outF), all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)), got = {}; let at = 0;
    for (const [nm, len] of res.parts) { got[nm] = all.subarray(at, at + len); at += len; }
    const want = { P, BM: e.mono, RM: e.rmono }; P.ch.forEach((c, k) => { want['C' + k] = c; }); e.ch.forEach((c, k) => { want['B' + k] = c; }); e.rch.forEach((c, k) => { want['R' + k] = c; });
    const lines = [];
    for (const nm of Object.keys(want)) { const d = same(want[nm], got[nm]); if (d) { bad++; lines.push(nm + ': ' + d); } }
    console.log((lines.length ? 'DIFF ' : 'same ') + C.name + ' · ' + Object.keys(want).length + ' parts · engine ' + res.ms + ' ms (' + (Date.now() - t0) + ' ms with start)' + (lines.length ? '\n   ' + lines.join('\n   ') : ''));
  }
  fs.rmSync(tmp, { recursive: true, force: true });
  console.log(bad ? 'ajob same check: ' + bad + ' parts differ' : 'ajob same check: every part identical');
  process.exit(bad ? 1 : 0);
})();
