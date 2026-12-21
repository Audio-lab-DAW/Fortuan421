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
// stage 2: hits, listening, key, loudness map cells
const env2 = {};
{
  const mj = HTML.match(/FTA_MAJ=\[[^\]]*\]/)[0], mi = HTML.match(/FTA_MIN=\[[^\]]*\]/)[0];
  const ma = HTML.indexOf('const mn=new Float32Array(n),mx=new Float32Array(n)'), mb = HTML.indexOf('if(a>pk[q])pk[q]=a}', ma);
  if (ma < 0 || mb < 0) throw new Error('no map cell loop in mapAnalyze');
  const loop = HTML.slice(ma, mb + 'if(a>pk[q])pk[q]=a}'.length);
  // eslint-disable-next-line no-new-func
  new Function('env', 'const SBX_NB=20,' + mj + ',' + mi + ';' + ['wrpOnsets', 'wrpDrum', 'fftIP', 'sbxFeat', 'sbxChroma', 'ftsbChroma', 'kBiquads', 'kFilter'].map(fnText).join(';') +
    ';function mapCells(L,R,KL,KR,off,spq,n,k1,k2){const cc=null;' + loop + ';return{mn,mx,lo,md,hi,ms,pk,cn}}' +
    ';Object.assign(env,{wrpOnsets,wrpDrum,sbxFeat,sbxChroma,ftsbChroma,kBiquads,kFilter,mapCells})')(env2);
}
// stage 3: the warp worker's renders
const env3 = {};
// eslint-disable-next-line no-new-func
new Function('env', ['warpRender', 'wrpBeats', 'wrpPitch', 'wrpOnsets'].map(fnText).join(';') + ';Object.assign(env,{warpRender,wrpBeats,wrpPitch,wrpOnsets})')(env3);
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
    else if (kind === 'chord') a[i] = .3 * (Math.sin(2 * Math.PI * 261.63 * t) + Math.sin(2 * Math.PI * 329.63 * t) + Math.sin(2 * Math.PI * 392 * t) + .5 * Math.sin(2 * Math.PI * 130.81 * t)) + (r() - .5) * .02;
    else if (kind === 'note') a[i] = .6 * Math.sin(2 * Math.PI * 440 * t) * (1 - Math.exp(-t * 30));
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
  // stage 2: every case again, through the hits, listen and map jobs
  const eq = (a, b) => Object.is(a, b) || (typeof a === 'number' && typeof b === 'string' && Object.is(a, Number(b)));
  const deep = (a, b, p, out) => {
    if (a === null || b === null || typeof a !== 'object' || typeof b !== 'object') { if (!eq(a, b)) out.push(p + ': ' + a + ' vs ' + b); return; }
    const ka = Object.keys(a), kb = Object.keys(b); if (ka.length !== kb.length) out.push(p + ': keys ' + ka + ' vs ' + kb);
    for (const k of ka) deep(a[k], b[k], p + '.' + k, out);
  };
  const job = (o) => { const r = JSON.parse(cp.execFileSync(BIN, [JSON.stringify(o)]).toString()); return r; };
  const C2 = CASES.concat([
    { name: 'stereo drums 44.1k 35 s (longer than the 30 s window)', sr: 44100, n: 44100 * 35, ch: ['drums', 'sweep'] },
    { name: 'mono sweep 22.05k', sr: 22050, n: 22050 * 12, ch: ['sweep'] },
    { name: 'stereo chord 48k (a key)', sr: 48000, n: 48000 * 9, ch: ['chord', 'chord'] },
    { name: 'mono note 44.1k (one clear note)', sr: 44100, n: 44100 * 4, ch: ['note'] },
  ]);
  for (const [ci, C] of C2.entries()) {
    const chs = C.ch.map((k, j) => signal(k, C.n, C.sr, 977 + ci * 5 + j)), inF = path.join(tmp, 's2in' + ci + '.wav'), outF = path.join(tmp, 's2out' + ci + '.f32');
    wav(inF, C.sr, chs);
    const buf = { numberOfChannels: chs.length, length: C.n, sampleRate: C.sr, duration: C.n / C.sr, getChannelData: k => chs[k] };
    const lines = []; let parts = 0;
    // hits
    const x1 = chs.length > 1 ? chs[1] : chs[0], ons = env2.wrpOnsets(chs[0], x1, C.sr), dr = env2.wrpDrum(chs[0], x1, C.sr, ons);
    const h = job({ kind: 'hits', in: inF, out: outF }); deep({ ons, dr }, h.res, 'hits', lines); parts++;
    // listening: only the first 30 s go to the engine, with the whole length
    const cut = Math.min(C.n, C.sr * 30), inC = path.join(tmp, 's2cut' + ci + '.wav'); wav(inC, C.sr, chs.map(c => c.subarray(0, cut)));
    let F = null, ch = null, k = null; try { F = env2.sbxFeat(buf) } catch (x) { F = 'throw' } try { ch = env2.sbxChroma(buf) } catch (x) { ch = 'throw' } try { k = env2.ftsbChroma(buf) } catch (x) { k = 'throw' }
    const l = job({ kind: 'listen', in: inC, out: outF, len: C.n }); deep({ feat: F, chroma: ch, key: k }, l.res, 'listen', lines); parts += 3;
    // map cells at 11025-style settings on this audio
    const sr = C.sr, bpm = 123, spq = sr * 60 / bpm / 4, off = Math.round(spq * 1.37) + .25, n = Math.max(1, Math.floor((C.n - off) / spq) - 1), k1 = 1 - Math.exp(-6.2832 * 200 / sr), k2 = 1 - Math.exp(-6.2832 * 2000 / sr);
    const L = chs[0], R = chs.length > 1 ? chs[1] : chs[0], KL = env2.kFilter(L, sr), KR = chs.length > 1 ? env2.kFilter(R, sr) : KL, want = env2.mapCells(L, R, KL, KR, off, spq, n, k1, k2);
    const [A, B] = env2.kBiquads(sr), mo = { kind: 'map', in: inF, out: outF, off, spq, n, k1, k2 }; A.forEach((v, i) => { mo['a' + i] = v }); B.forEach((v, i) => { mo['b' + i] = v });
    const mr = job(mo), raw = fs.readFileSync(outF), all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)); let at = 0;
    for (const [nm, len] of mr.parts) { const d = same(want[nm], all.subarray(at, at + len)); at += len; parts++; if (d) lines.push('map.' + nm + ': ' + d); }
    bad += lines.length;
    console.log((lines.length ? 'DIFF ' : 'same ') + 'stage 2 · ' + C.name + ' · ' + parts + ' results · ' + ons.length + ' hits, key ' + JSON.stringify(k) + ', words ' + (F && F.br != null ? [F.br, F.pu, F.tn].join('/') : 'none') + ' · engine ' + h.ms + ' + ' + l.ms + ' + ' + mr.ms + ' ms' + (lines.length ? '\n   ' + lines.slice(0, 12).join('\n   ') : ''));
  }
  // stage 3: warp renders in every mode and setting, on drums (hits), a chord (tones) and noise+sweep
  const W3 = [
    { name: 'stereo drums+sweep 44.1k', sr: 44100, n: 44100 * 6 + 5, ch: ['drums', 'sweep'] },
    { name: 'mono chord 48k', sr: 48000, n: 48000 * 5, ch: ['chord'] },
    { name: 'stereo noise+chord 96k', sr: 96000, n: 96000 * 3 + 1, ch: ['noise', 'chord'] },
  ];
  const MODES = [
    ['smooth', '', null], ['smooth 46 ms', '', { g: 46 }], ['texture', '', { tex: 1, g: 60, f: .25 }], ['tones', '', { ton: 1 }], ['tones 2x', '', { ton: 1, gs: 2 }],
    ['beats, own hits', 'beats', null], ['beats 1/8 grid', 'beats', { grid: 1 }], ['beats loop off', 'beats', { bl: 'o' }], ['beats back+forth, env 50', 'beats', { bl: 'b', be: 50 }],
    ['re-pitch', 'pitch', null],
  ];
  for (const [ci, C] of W3.entries()) {
    const chs = C.ch.map((k, j) => signal(k, C.n, C.sr, 1201 + ci * 3 + j)), inF = path.join(tmp, 'w3in' + ci + '.wav'), outF = path.join(tmp, 'w3out' + ci + '.f32'), dur = C.n / C.sr;
    wav(inF, C.sr, chs);
    for (const pts of [[{ s: 0, t: 0 }, { s: dur * .4, t: dur * .5 }, { s: dur * .7, t: dur * .72 }, { s: dur, t: dur * 1.25 }], [{ s: 0, t: 0 }, { s: dur, t: dur * .8 }]]) {
      const lines = []; let ms = 0;
      for (const [nm, mode, o0] of MODES) {
        let o = o0 ? Object.assign({}, o0) : null; if (o && o.grid) { delete o.grid; o.ons = []; for (let x = .25; x < dur; x += .25) o.ons.push(x); }
        const want = mode === 'beats' ? env3.wrpBeats(chs, C.sr, pts, o && o.ons || env3.wrpOnsets(chs[0], chs[1] || chs[0], C.sr), o) : mode === 'pitch' ? env3.wrpPitch(chs, C.sr, pts) : env3.warpRender(chs, C.sr, pts, o);
        const msg = { kind: 'warp', in: inF, out: outF, mode, pts: pts.map(p => p.s + ',' + p.t).join(',') };
        if (o) for (const k of Object.keys(o)) msg[k] = k === 'ons' ? o.ons.join(',') : o[k] === 1 && (k === 'ton' || k === 'tex') ? true : o[k];
        const r = job(msg); ms += r.ms; const raw = fs.readFileSync(outF), all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)); let at = 0;
        want.forEach((wc, k) => { const nm2 = r.parts[k] && r.parts[k][0], len = r.parts[k] ? r.parts[k][1] : 0, d = same(wc, all.subarray(at, at + len)); at += len; if (d || nm2 !== 'O' + k) lines.push(nm + ' ch' + k + ': ' + (d || 'part ' + nm2)); });
      }
      bad += lines.length;
      console.log((lines.length ? 'DIFF ' : 'same ') + 'stage 3 · ' + C.name + ' · ' + (pts.length - 1) + ' segments · ' + MODES.length + ' modes · engine ' + ms.toFixed(1) + ' ms' + (lines.length ? '\n   ' + lines.slice(0, 12).join('\n   ') : ''));
    }
  }
  fs.rmSync(tmp, { recursive: true, force: true });
  console.log(bad ? 'ajob same check: ' + bad + ' parts differ' : 'ajob same check: every part identical');
  process.exit(bad ? 1 : 0);
})();
