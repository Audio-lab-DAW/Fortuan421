// Task NUI stage 2 (T4): a .421 written by almodel, read the way the page's pfUnpack reads it (node's zlib and crypto,
// pieces checked by SHA-256, the song assembled in root.k order), must give JSON.stringify of the source song.
// Usage: node native/model/tests/pf_read_check.js ALMODEL SONG.json|SONG.audiolab ...
'use strict';
const fs = require('fs'), path = require('path'), os = require('os'), zlib = require('zlib'), crypto = require('crypto'), cp = require('child_process');
const [bin, ...songs] = process.argv.slice(2);
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'almodel-pf-'));
function unzip(z) {
  let e = z.length - 22; while (z.readUInt32LE(e) !== 0x06054b50) e--;
  const n = z.readUInt16LE(e + 10); let off = z.readUInt32LE(e + 16); const out = new Map();
  for (let i = 0; i < n; i++) {
    const method = z.readUInt16LE(off + 10), crc = z.readUInt32LE(off + 16), cs = z.readUInt32LE(off + 20), nl = z.readUInt16LE(off + 28), xl = z.readUInt16LE(off + 30), cl = z.readUInt16LE(off + 32), lho = z.readUInt32LE(off + 42);
    const name = z.slice(off + 46, off + 46 + nl).toString(); off += 46 + nl + xl + cl;
    const ds = lho + 30 + z.readUInt16LE(lho + 26) + z.readUInt16LE(lho + 28), raw = z.slice(ds, ds + cs);
    const d = method === 8 ? zlib.inflateRawSync(raw) : raw;
    if ((zlib.crc32 ? zlib.crc32(d) : crc) >>> 0 !== crc >>> 0) throw new Error('crc ' + name);
    out.set(name, d);
  }
  return out;
}
let bad = 0;
for (const s of songs) {
  let src;
  if (/\.json$/.test(s)) src = JSON.parse(fs.readFileSync(s, 'utf8'));
  else { const b = zlib.gunzipSync(fs.readFileSync(s)); src = JSON.parse(b.slice(16, 16 + b.readUInt32LE(12)).toString()).project; }
  const out = path.join(tmp, path.basename(s) + '.421');
  cp.execFileSync(bin, ['save', s, out]);
  const E = unzip(fs.readFileSync(out));
  const order = [...E.keys()];
  const M = JSON.parse(E.get('manifest.json')), R = M.root;
  const piece = h => { const t = E.get('obj/' + h).toString('utf8'); if (crypto.createHash('sha256').update(t).digest('hex') !== h) throw new Error('hash ' + h); return JSON.parse(t); };
  const meta = piece(R.m), tracks = R.t.map(piece), S0 = {};
  const ks = Array.isArray(R.k) && R.k.includes('tracks') ? R.k : [...Object.keys(meta), 'tracks'];
  for (const k of ks) { if (k === 'tracks') S0.tracks = tracks; else if (k in meta) S0[k] = meta[k]; }
  for (const k in meta) if (!(k in S0)) S0[k] = meta[k];
  const ok = JSON.stringify(S0) === JSON.stringify(src) && E.get('mimetype').toString() === 'application/x-fortuan-song' && order[0] === 'mimetype' && order[order.length - 1] === 'manifest.json' && M.format === 'fortuan-song';
  console.log((ok ? 'ok ' : 'FAIL ') + s + ': ' + order.length + ' entries, ' + R.t.length + ' tracks');
  if (!ok) bad++;
}
fs.rmSync(tmp, { recursive: true, force: true });
console.log(bad ? 'FAIL' : 'PASS the page-style reader gets the same song back');
process.exit(bad ? 1 : 0);
