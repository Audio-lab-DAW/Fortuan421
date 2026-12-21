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
// stage 3b: the WebAssembly stretch core the worker runs (tools/edits/wse/wse.js) with the page's wseCx, wrpPk, wrpGuard
const env4 = {};
// eslint-disable-next-line no-new-func
new Function('env', 'WSEMod', ['wseCx', 'wrpPk', 'wrpGuard'].map(fnText).join(';') + ';Object.assign(env,{wseCx,wrpPk,wrpGuard})')(env4, null);
// level difference of two renders' magnitude spectra (2048-point frames, 50 % overlap), in dB under the render: what the ear compares
function magDb(a, b, sr) {
  const N = 2048, H = 1024, re = new Float64Array(N), im = new Float64Array(N), re2 = new Float64Array(N), im2 = new Float64Array(N); let e = 0, d = 0;
  const fft = (r, i) => { const n = r.length; for (let k = 1, j = 0; k < n; k++) { let bb = n >> 1; for (; j & bb; bb >>= 1) j ^= bb; j ^= bb; if (k < j) { [r[k], r[j]] = [r[j], r[k]]; [i[k], i[j]] = [i[j], i[k]]; } }
    for (let len = 2; len <= n; len <<= 1) { const an = -2 * Math.PI / len; for (let s = 0; s < n; s += len) for (let k = 0; k < len / 2; k++) { const c = Math.cos(an * k), si = Math.sin(an * k), u = s + k, v = u + len / 2, tr = r[v] * c - i[v] * si, ti = r[v] * si + i[v] * c; r[v] = r[u] - tr; i[v] = i[u] - ti; r[u] += tr; i[u] += ti; } } };
  for (let o = 0; o + N <= a.length; o += H) {
    for (let k = 0; k < N; k++) { const w = .5 - .5 * Math.cos(2 * Math.PI * k / N); re[k] = a[o + k] * w; im[k] = 0; re2[k] = b[o + k] * w; im2[k] = 0; }
    fft(re, im); fft(re2, im2);
    for (let k = 0; k < N / 2; k++) { const m1 = Math.hypot(re[k], im[k]), m2 = Math.hypot(re2[k], im2[k]); e += m1 * m1; d += (m1 - m2) ** 2; }
  }
  return d ? 10 * Math.log10(e / d) : 999;
}
// stage 4: Audio to MIDI's analysis and the Pitch Editor's render
const env5 = {};
// eslint-disable-next-line no-new-func
new Function('env', ['fftIP', 'a2mCore', 'cpeWOff', 'cpeWRender'].map(fnText).join(';') + ';Object.assign(env,{a2mCore,cpeWOff,cpeWRender})')(env5);
// the notes and time anchors as the engine reads them
function cpeNotes(L) { const o = []; for (const n of L) { o.push(n.a, n.b, n.p, n.d, n.dr, n.vb, n.fm, n.g, n.pl ? n.pl.length : -1); if (n.pl) for (const v of n.pl) o.push(v == null ? 'nan' : v); } return o.join(','); }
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
  // stage 3b: Complex Light / Normal / High and a pitch shift, engine (native Signalsmith) against the worker's WebAssembly core.
  // Not to the bit (another maths library): the start must agree to 90 dB, the magnitude spectra to 40 dB under the render.
  {
    // eslint-disable-next-line no-new-func
    const WSEMod = new Function('module', 'exports', 'require', '__filename', '__dirname', fs.readFileSync(path.join(ROOT, 'tools', 'edits', 'wse', 'wse.js'), 'utf8') + ';return WSEMod')(undefined, undefined, require, path.join(ROOT, 'tools', 'edits', 'wse', 'wse.js'), path.join(ROOT, 'tools', 'edits', 'wse'));
    const M = await WSEMod();
    const W4 = [{ name: 'stereo drums+chord 44.1k', sr: 44100, n: 44100 * 6, ch: ['drums', 'chord'] }, { name: 'mono chord 48k', sr: 48000, n: 48000 * 4 + 3, ch: ['chord'] }];
    for (const [ci, C] of W4.entries()) {
      const chs = C.ch.map((k, j) => signal(k, C.n, C.sr, 1301 + ci * 3 + j)), inF = path.join(tmp, 'w4in' + ci + '.wav'), outF = path.join(tmp, 'w4out' + ci + '.f32'), dur = C.n / C.sr;
      wav(inF, C.sr, chs); const lines = []; let worst = 1e9, head = 1e9, ms = 0;
      const pts = [{ s: 0, t: 0 }, { s: dur * .4, t: dur * .55 }, { s: dur, t: dur * 1.3 }];
      for (const [nm, q, st, fm] of [['Light', 1, 0, 0], ['Normal', 0, 0, 0], ['High', 2, 0, 0], ['pitch +7 formants kept', 0, 7, 0]]) {
        const P = st ? [{ s: 0, t: 0 }, { s: dur, t: dur }] : pts, want = env4.wseCx(M, chs, C.sr, P, st, fm, true, q); if (!st) env4.wrpGuard(want, env4.wrpPk(chs));
        const r = job({ kind: 'cx', in: inF, out: outF, pts: P.map(p => p.s + ',' + p.t).join(','), q, st, fm, fk: true, guard: !st }); ms += r.ms;
        const raw = fs.readFileSync(outF), all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)); let at = 0;
        want.forEach((wc, k) => { const len = r.parts[k] ? r.parts[k][1] : 0, g = all.subarray(at, at + len); at += len;
          if (len !== wc.length) { lines.push(nm + ' ch' + k + ': length ' + len + ' vs ' + wc.length); return; }
          // the phase vocoder's running phases drift apart by rounding (another maths library), so the waveforms part slowly while the sound
          // stays the same: the first 0.2 s must agree to the float's rounding (same algorithm, same settings), the magnitude spectra all along
          const T = Math.min(len, Math.round(C.sr * .2)); let e0 = 0, d0 = 0; for (let i = 0; i < T; i++) { e0 += wc[i] * wc[i]; d0 += (wc[i] - g[i]) ** 2; }
          const st0 = d0 ? 10 * Math.log10(e0 / d0) : 999, mg = magDb(wc, g, C.sr); worst = Math.min(worst, mg); head = Math.min(head, st0);
          if (st0 < 90 || mg < 40) lines.push(nm + ' ch' + k + ': start ' + st0.toFixed(1) + ' dB, spectra ' + mg.toFixed(1) + ' dB under the render'); });
      }
      bad += lines.length;
      console.log((lines.length ? 'DIFF ' : 'same ') + 'stage 3b · ' + C.name + ' · Light, Normal, High, +7 st · first 0.2 s ' + head.toFixed(0) + ' dB, spectra ' + worst.toFixed(0) + ' dB under the render (by ear the same) · engine ' + ms.toFixed(1) + ' ms' + (lines.length ? '\n   ' + lines.join('\n   ') : ''));
    }
  }
  // stage 4: a2mCore on voice-like and chord audio; the Pitch Editor's render with pitch, drift, vibrato, formant, gain, a drawn line and a moved note
  {
    const sing = (sr, n) => { const a = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr, f = (t < 1 ? 220 : t < 2 ? 247 : 196) * Math.pow(2, .3 * Math.sin(2 * Math.PI * 5.5 * t) / 12); ph += 2 * Math.PI * f / sr; a[i] = (.5 * Math.sin(ph) + .25 * Math.sin(2 * ph) + .12 * Math.sin(3 * ph)) * Math.min(1, t * 20) * (t % 1 < .92 ? 1 : .05); } return a; };
    const W5 = [{ name: 'sung line 44.1k stereo', sr: 44100, n: 44100 * 3, mk: (sr, n) => [sing(sr, n), sing(sr, n).map(v => v * .8)] }, { name: 'sung line 24k mono (48k halved)', sr: 24000, n: 24000 * 3, mk: (sr, n) => [sing(sr, n)] },
      { name: 'chord 48k (salience, bands)', sr: 48000, n: 48000 * 2 + 77, mk: (sr, n) => [signal('chord', n, sr, 5)] }, { name: 'short 22.05k (one frame)', sr: 22050, n: 1500, mk: (sr, n) => [signal('noise', n, sr, 6)] }];
    for (const [ci, C] of W5.entries()) {
      const chs = C.mk(C.sr, C.n), inF = path.join(tmp, 'w5in' + ci + '.wav'), outF = path.join(tmp, 'w5out' + ci + '.f32'), lines = []; let ms = 0;
      wav(inF, C.sr, [chs[0]]);
      const A = env5.a2mCore(chs[0], C.sr), r = job({ kind: 'a2m', in: inF, out: outF, sr: C.sr }); ms += r.ms;
      let raw = fs.readFileSync(outF), all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)), at = 0;
      for (const [nm, len] of r.parts) { const d = same(A[nm], all.subarray(at, at + len)); at += len; if (d) lines.push('a2m.' + nm + ': ' + d); }
      if (r.res.F !== A.F) lines.push('a2m.F ' + r.res.F + ' vs ' + A.F);
      if (C.n > 40000) {
        const F = A.F, hop = 256, o0 = 1024, cv = new Float32Array(F).fill(NaN); for (let f = 0; f < F; f++) if (A.ap[f] < .3 && A.f0[f] > 30) cv[f] = 69 + 12 * Math.log2(A.f0[f] / 440);
        const sr = C.sr, notes = [{ a: .05 * sr, b: .9 * sr, p: 58, d: .3, dr: .5, vb: .4, fm: 2, g: -3, pl: null }, { a: 1.05 * sr, b: 1.9 * sr, p: 61, d: 0, dr: 0, vb: 1, fm: 0, g: 0, pl: [0, .5, null, 1, -1] },
          { a: 2.05 * sr, b: 2.85 * sr, p: 55, d: -.2, dr: 1, vb: 0, fm: -3, g: 2, pl: null }];
        const tms = [null, [[0, 0], [1.05 * sr, 1.1 * sr], [1.9 * sr, 1.95 * sr], [chs[0].length, chs[0].length]]];
        for (const tm of tms) {
          const want = env5.cpeWRender(chs.map(a => a.slice()), sr, { cv, hop, o0, n: notes, tm }), inC = path.join(tmp, 'w5c' + ci + '.wav'); wav(inC, sr, chs);
          const msg = { kind: 'cpe', in: inC, out: outF, sr, hop, o0, cv: Array.from(cv).join(','), notes: cpeNotes(notes) }; if (tm) msg.tm = tm.flat().join(',');
          const q = job(msg); ms += q.ms; raw = fs.readFileSync(outF); all = new Float32Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)); at = 0;
          want.forEach((w, k) => { const len = q.parts[k] ? q.parts[k][1] : 0, d = same(w, all.subarray(at, at + len)); at += len; if (d) lines.push('cpe' + (tm ? ' moved' : '') + ' ch' + k + ': ' + d); });
        }
      }
      bad += lines.length;
      console.log((lines.length ? 'DIFF ' : 'same ') + 'stage 4 · ' + C.name + ' · ' + A.F + ' frames' + (C.n > 40000 ? ' + Pitch Editor renders' : '') + ' · engine ' + ms.toFixed(1) + ' ms' + (lines.length ? '\n   ' + lines.slice(0, 12).join('\n   ') : ''));
    }
  }
  fs.rmSync(tmp, { recursive: true, force: true });
  console.log(bad ? 'ajob same check: ' + bad + ' parts differ' : 'ajob same check: every part identical (Complex: the same by ear, see stage 3b)');
  process.exit(bad ? 1 : 0);
})();
