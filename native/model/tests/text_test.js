// Task NUI stage 2 (T1): the model's JSON text must be byte-equal to the page's JSON.stringify(JSON.parse(text)).
// Usage: node native/model/tests/text_test.js ALMODEL [--numbers N] [--seed S]
// Cases: N random doubles (bit patterns incl. denormals, powers of ten near 1e-7 and 1e21, integers up to 2^53) written
// in several forms; key-order, string-escape and lone-surrogate cases; the three reference songs, the pieces of
// desktop/native/pf-thumb/test/big50.421 and the JSON of tools/test-songs/Fractals_remake.audiolab.
'use strict';
const fs = require('fs'), path = require('path'), os = require('os'), zlib = require('zlib'), cp = require('child_process');
const args = process.argv.slice(2);
const bin = args[0];
const opt = (n, d) => { const i = args.indexOf(n); return i >= 0 ? +args[i + 1] : d; };
const N = opt('--numbers', 1000000);
let seed = opt('--seed', 1) >>> 0;
const rnd = () => { seed = (seed + 0x6D2B79F5) >>> 0; let t = seed; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const root = path.resolve(__dirname, '../../..');
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'almodel-text-'));

// ---- numbers
const dv = new DataView(new ArrayBuffer(8));
function randomDouble(i) {
  const r = rnd();
  if (i % 7 === 0) { dv.setUint32(0, (rnd() * 4294967296) >>> 0); dv.setUint32(4, (rnd() * 4294967296) >>> 0); const x = dv.getFloat64(0); return Number.isFinite(x) ? x : r; }
  if (i % 7 === 1) { dv.setUint32(0, ((rnd() * 0x100000) >>> 0) | (rnd() < 0.5 ? 0x80000000 : 0)); dv.setUint32(4, (rnd() * 4294967296) >>> 0); return dv.getFloat64(0); }   // denormals
  if (i % 7 === 2) { const e = [-8, -7, -6, 20, 21, 22][(rnd() * 6) | 0]; let x = Math.pow(10, e) * (1 + (rnd() - 0.5) * 1e-15 * ((rnd() * 4) | 0)); return rnd() < 0.5 ? -x : x; }
  if (i % 7 === 3) return Math.floor(rnd() * 9007199254740992) * (rnd() < 0.5 ? -1 : 1);
  if (i % 7 === 4) return Math.round(rnd() * 1e6) / [1, 10, 100, 1000, 1e4][(rnd() * 5) | 0];
  if (i % 7 === 5) return Math.pow(2, Math.floor(rnd() * 2000) - 1074) * (rnd() < 0.5 ? -1 : 1);   // powers of two: lopsided intervals
  return (rnd() - 0.5) * Math.pow(10, Math.floor(rnd() * 60) - 30);
}
function form(x) {
  const r = rnd();
  if (r < 0.5) return String(x);
  if (r < 0.75) return x.toExponential(19);
  if (r < 0.9) return x.toPrecision(17 + ((rnd() * 5) | 0));
  return x.toExponential((rnd() * 8) | 0).replace('e+', 'E');
}
const parts = [];
for (let i = 0; i < N; i++) parts.push(form(randomDouble(i)));
for (const x of [0, -0, 1e21, 1e-7, 1e-6, 123e-20, 1e20, 5e-324, 1.7976931348623157e308, 2.2250738585072014e-308, 0.1, 0.000001, 1234.5e-12, 9007199254740993, 1e300 * 10 / 10])
  parts.push(String(x));
parts.push('-0', '1E400', '-1e-400', '0.0', '1.0e0', '100e-2');
const cases = [['numbers', '[' + parts.join(',') + ']']];

// ---- keys, strings
cases.push(['keys', '[{"b":1,"10":2,"2":3,"01":5},{"a":1,"a":2,"b":3},{"4294967294":1,"4294967295":2,"1":3,"-1":4,"1.5":5},{"9":1,"x":{"0":1,"y":2}},{"10":1,"9":2,"b":0,"10":3}]']);
cases.push(['strings', '["\\u0000\\u001f\\u007f\\b\\f\\n\\r\\t\\"\\\\\\/","\\ud800","\\udc00x","\\ud83d\\ude00","\\ud83d\\ud83d","é€😀","\\u2028\\u2029",' +
  '"\\uD800\\uDBFF\\uDFFF","\\uDBFF"]']);

// ---- songs
for (const n of ['fractals', 'psytrance', 'shrine'])
  cases.push(['ref-' + n, zlib.gunzipSync(fs.readFileSync(path.join(root, 'tools/native-lab/ref/doc', n + '.json.gz'))).toString('utf8')]);
{
  const b = zlib.gunzipSync(fs.readFileSync(path.join(root, 'tools/test-songs/Fractals_remake.audiolab')));
  const len = b.readUInt32LE(12);
  cases.push(['audiolab', b.slice(16, 16 + len).toString('utf8')]);
}
{
  // a minimal ZIP reader: the central directory, then each entry (stored or deflate)
  const z = fs.readFileSync(path.join(root, 'desktop/native/pf-thumb/test/big50.421'));
  let eocd = z.length - 22; while (z.readUInt32LE(eocd) !== 0x06054b50) eocd--;
  let n = z.readUInt16LE(eocd + 10), off = z.readUInt32LE(eocd + 16), count = 0;
  for (let i = 0; i < n; i++) {
    const method = z.readUInt16LE(off + 10), csize = z.readUInt32LE(off + 20), nl = z.readUInt16LE(off + 28), xl = z.readUInt16LE(off + 30), cl = z.readUInt16LE(off + 32), lho = z.readUInt32LE(off + 42);
    const name = z.slice(off + 46, off + 46 + nl).toString('utf8');
    off += 46 + nl + xl + cl;
    const ds = lho + 30 + z.readUInt16LE(lho + 26) + z.readUInt16LE(lho + 28);
    const raw = z.slice(ds, ds + csize);
    const data = method === 8 ? zlib.inflateRawSync(raw) : raw;
    if (!/\.json$|^obj\//.test(name)) continue;
    cases.push(['big50 ' + name, data.toString('utf8')]); count++;
  }
}

// ---- run
const argv = [];
cases.forEach(([name, text], i) => { fs.writeFileSync(path.join(tmp, i + '.in'), text); argv.push(path.join(tmp, i + '.in'), path.join(tmp, i + '.out')); });
const t0 = Date.now();
cp.execFileSync(bin, ['text', ...argv], { stdio: 'inherit' });
const ms = Date.now() - t0;
let bad = 0, bytes = 0;
cases.forEach(([name, text], i) => {
  const want = Buffer.from(JSON.stringify(JSON.parse(text)), 'utf8');
  const got = fs.readFileSync(path.join(tmp, i + '.out'));
  bytes += want.length;
  if (!want.equals(got)) {
    bad++;
    let k = 0; while (k < want.length && want[k] === got[k]) k++;
    console.log('DIFF ' + name + ' at byte ' + k + ':\n  want ' + want.slice(Math.max(0, k - 40), k + 40).toString() + '\n  got  ' + got.slice(Math.max(0, k - 40), k + 40).toString());
  }
});
fs.rmSync(tmp, { recursive: true, force: true });
console.log(`${cases.length} texts, ${N} random numbers, ${(bytes / 1e6).toFixed(1)} MB, almodel ${ms} ms`);
console.log(bad ? `FAIL ${bad} texts differ` : 'PASS every text byte-equal to JSON.stringify');
process.exit(bad ? 1 : 0);
