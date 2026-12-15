// for: task SNG1
// Measures Sing to notes: the old path (YIN worklet al-vc + ftvcFrame, from index.html) against the new one (sngCore: the Cortex Live
// tracker + live note finder + the take decoder), on synthetic sung melodies with known notes (and, when given, NSynth vocal notes
// strung into melodies: node tools/sing/sing_eval.js [nsynth_dir]).
//   node tools/sing/sing_eval.js            -> the table; exit 1 when the new path scores below the old one
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm');
const ROOT = path.join(__dirname, '..', '..');
const SR = 48000;

// ---------- the code under test ----------
function grabFn(src, name) {
  const i = src.indexOf('function ' + name + '(');
  if (i < 0) throw new Error('missing ' + name);
  let j = src.indexOf('{', i), d = 0;
  for (let k = j; k < src.length; k++) { const c = src[k]; if (c === '{') d++; else if (c === '}') { d--; if (!d) return src.slice(i, k + 1); } }
  throw new Error('unbalanced ' + name);
}
const IDX = fs.readFileSync(path.join(ROOT, 'index.html'), 'utf8');
const vxCore = vm.runInNewContext('(' + grabFn(IDX, 'vxCore') + ')')();
let coreSrc;
try { coreSrc = grabFn(IDX, 'sngCore'); } catch (e) { coreSrc = grabFn(fs.readFileSync(path.join(ROOT, 'tools/edits/sng1/sng_core.js'), 'utf8'), 'sngCore'); }
const C = vm.runInNewContext('(' + coreSrc + ')')();

// ---------- old path: al-vc worklet + ftvcFrame (balanced, free key, gate -48, release 80, min 60 ms) ----------
function runOld(x, voice) {
  const ctxObj = { sampleRate: SR, currentTime: 0, Proc: null };
  const wlSrc = grabFn(IDX, 'ftvcWLF');
  const sandbox = { sampleRate: SR, currentTime: 0, vxCore: () => vxCore, Math, Float32Array, Float64Array,
    AudioWorkletProcessor: class { constructor() { this.port = { postMessage: m => sandbox.__out.push(m), onmessage: null }; } },
    registerProcessor: (n, c) => { ctxObj.Proc = c; }, __out: [] };
  vm.runInNewContext('(' + wlSrc.replace('const V=vxCore();', 'const V=vxCore();') + ')()', sandbox);
  const P = new ctxObj.Proc();
  const rng = { low: [60, 330], mid: [80, 700], high: [130, 1100] }[voice];
  P.c.fmin = rng[0]; P.c.fmax = rng[1]; P.setup();
  // ftvcFrame state machine, copied from index.html with its note-on/off replaced by recorders
  const fsrc = grabFn(IDX, 'ftvcFrame');
  const notes = [], live = [];
  const FTVC = { trace: [], cur: null, cand: null, unv: 0, RESP: { fast: [20, 20, 60], balanced: [40, 30, 80], steady: [70, 50, 120] } };
  const cfg = { mode: 'notes', resp: 'balanced', gate: -48, relMs: 80, minMs: 60 };
  let fireT = 0;
  const env = {
    FTVC, Math, play: { on: false }, ctx: { currentTime: 0 },
    ftvcCfg: () => cfg, ftvcDrum: () => {}, ftvcGrow: () => {}, ftvcSave: () => {}, ftvcPaint: () => {}, toast: () => {},
    ftvcTarget: (m, prev) => { let t = Math.round(m); if (prev != null && Math.abs(m - prev) < .72) t = prev; return t; },
    ftvcNoteOn: (p, db, tf) => { FTVC.cur = { p, tf }; notes.push({ p, t0: tf, t1: null }); live.push({ p, t: tf, ft: fireT }); },
    ftvcNoteOff: (tf) => { if (!FTVC.cur) return; const n = notes[notes.length - 1]; n.t1 = tf; FTVC.cur = null; },
  };
  vm.runInNewContext(fsrc + ';this.ftvcFrame=ftvcFrame', env);
  const B = 128;
  for (let i = 0; i < x.length; i += B) {
    sandbox.currentTime = i / SR; sandbox.__out.length = 0;
    vm.runInNewContext('0', sandbox);
    P.process([[x.subarray(i, Math.min(x.length, i + B))]]);
    for (const m of sandbox.__out) { fireT = m.t; env.ctx.currentTime = m.t; env.ftvcFrame(m); }
  }
  if (FTVC.cur) notes[notes.length - 1].t1 = x.length / SR;
  // the min-length rule of ftvcClose (recording)
  return { notes: notes.filter(n => n.t1 - n.t0 >= cfg.minMs / 1000), live };
}

// ---------- new path ----------
const RESP = { fast: [3, 4, 12], balanced: [5, 6, 15], steady: [10, 10, 25] };
function segOpts(resp) { const r = RESP[resp]; return { on: r[0], ch: r[1], rel: r[2], gate: -48, dev: 0.62, scoop: 18, dip: 12, back: 0.75 }; }
function frames(x, low) {
  const R = C.mkRs(SR), T = C.mkTrk(low), F = [];
  let i = 0;
  const out = y => { if (C.trkPush(T, y)) F.push({ t: (i + 1 - R.delay) / SR, m: T.voiced ? C.midi(T.f0) : 0, v: T.voiced, db: T.db, dl: T.voiced ? T.win : 0, per: T.per }); };
  for (i = 0; i < x.length; i++) C.rsPush(R, x[i], out);
  return F;
}
function runNew(x, voice, resp = 'balanced') {
  const F = frames(x, voice !== 'high');
  const S = C.mkSeg(segOpts(resp)), notes = [], live = [];
  for (const f of F) for (const e of C.segFrame(S, f)) {
    if (e.k === 'on') { notes.push({ p: e.p, t0: e.t, t1: null, ms: [] }); live.push({ p: e.p, t: e.t, ft: e.ft }); }
    else if (e.k === 'off') { const n = notes[notes.length - 1]; if (n && n.t1 == null) { n.t1 = e.t; n.p = e.pw; } }
    else if (e.k === 'tune') { const n = notes[notes.length - 1]; n.p = e.p; }
  }
  for (const e of C.segEnd(S, x.length / SR)) { const n = notes[notes.length - 1]; if (n && n.t1 == null) n.t1 = e.t; }
  const liveNotes = notes.filter(n => n.t1 - n.t0 >= 0.06);
  const takeNotes = C.take(F, { gate: -48, back: 0.75, minS: 0.06, dip: 10 });
  return { notes: liveNotes, take: takeNotes, live, F };
}

// ---------- test signals ----------
function rngf(seed) { let s = seed >>> 0; return () => { s = (s * 1664525 + 1013904223) >>> 0; return s / 4294967296; }; }
// a sung voice: band-limited glottal pulses (harmonics falling 12 dB/oct), three vowel formants, vibrato, scoops, jitter, breath, room noise
const VOWELS = { a: [[730, 90], [1090, 110], [2440, 170]], o: [[570, 80], [840, 100], [2410, 170]], i: [[300, 60], [2290, 140], [3010, 200]], u: [[300, 60], [870, 90], [2240, 170]], e: [[530, 80], [1840, 120], [2480, 170]] };
function formant(f, F) { let g = 1; for (const [fc, bw] of F) { const d = (f - fc) / (bw / 2); g += 3.5 / (1 + d * d); } return g; }
function synthVoice(spec, seed) {
  const r = rngf(seed), N = Math.ceil(spec.len * SR), x = new Float32Array(N);
  let ph = 0, lastF = 0;
  for (let i = 0; i < N; i++) x[i] = (r() * 2 - 1) * spec.noise;     // room noise
  for (const n of spec.notes) {
    const i0 = Math.round(n.t0 * SR), i1 = Math.round(n.t1 * SR), F = VOWELS[n.vowel || 'a'];
    const tgt = 440 * Math.pow(2, (n.p + (spec.detune || 0) / 100 - 69) / 12);
    const vibD = spec.vib || 0, vibR = 5 + r() * 1.5, att = n.legato ? 0.004 : 0.03, rel = 0.05;
    if (n.cons) for (let i = Math.max(0, i0 - 0.04 * SR); i < i0; i++) x[i] += (r() * 2 - 1) * 0.05;   // a consonant before the vowel
    const amp = n.amp || 0.25;
    let jit = 0;
    for (let i = i0; i < i1 + rel * SR && i < N; i++) {
      const t = (i - i0) / SR, tl = (i1 - i0) / SR;
      let cents = 0;
      if (n.scoop) cents -= n.scoop * Math.max(0, 1 - t / 0.07);
      if (n.legato && lastF > 0 && t < 0.04) cents += 1200 * Math.log2(lastF / tgt) * (1 - t / 0.04);
      cents += vibD * Math.sin(TWO * vibR * t) * Math.min(1, Math.max(0, (t - 0.25) / 0.3));
      if (i % 480 === 0) jit = (r() - 0.5) * 12;
      const f = tgt * Math.pow(2, (cents + jit) / 1200);
      ph += f / SR; if (ph >= 1) ph -= 1;
      let s = 0;
      for (let h = 1; h * f < 7000; h++) s += Math.sin(TWO * h * ph) / (h * h) * formant(h * f, F) * 0.35;
      s += (r() * 2 - 1) * 0.04 * (spec.breath || 1);
      const env = Math.min(1, t / att) * (t > tl ? Math.max(0, 1 - (t - tl) / rel) : 1) * (1 + 0.04 * Math.sin(TWO * 3 * t));
      x[i] += s * amp * env;
    }
    lastF = n.legato ? tgt : 0;
    if (!n.legatoNext) lastF = 0; else lastF = tgt;
  }
  return x;
}
const TWO = 2 * Math.PI;
function melody(seed, voice, opt = {}) {
  const r = rngf(seed), base = { low: 45, mid: 57, high: 66 }[voice], bpm = 90 + r() * 50, beat = 60 / bpm;
  const notes = []; let t = 0.4, p = base + Math.floor(r() * 8);
  const durs = [0.5, 0.5, 1, 1, 1, 2, 0.75, 1.5];
  for (let k = 0; k < 14; k++) {
    const d = durs[Math.floor(r() * durs.length)] * beat;
    const jump = r() < 0.1 ? 12 * (r() < .5 ? -1 : 1) : (r() < 0.2 ? 0 : Math.round((r() - 0.5) * 7));
    p = Math.max(base - 3, Math.min(base + 16, p + jump));
    const legato = opt.legato && k > 0 && r() < 0.5 && notes[notes.length - 1].p !== p;
    const gap = legato ? 0 : (0.03 + r() * 0.12);
    if (legato && notes.length) notes[notes.length - 1].legatoNext = true;
    notes.push({ p, t0: t, t1: t + d - gap, vowel: 'aoieu'[Math.floor(r() * 5)], scoop: opt.scoop && r() < 0.5 ? 60 + r() * 120 : 0, cons: r() < 0.4, legato, amp: 0.12 + r() * 0.2 });
    t += d;
  }
  return { notes, len: t + 0.5 };
}
function cases() {
  const L = [];
  let seed = 11;
  for (const voice of ['low', 'mid', 'high']) {
    L.push({ name: voice + ' clean', voice, ...melody(seed++, voice), vib: 0, noise: 0.0005 });
    L.push({ name: voice + ' vibrato', voice, ...melody(seed++, voice), vib: 45, noise: 0.0005 });
    L.push({ name: voice + ' scoops+legato', voice, ...melody(seed++, voice, { scoop: 1, legato: 1 }), vib: 25, noise: 0.001 });
    L.push({ name: voice + ' sharp+noisy', voice, ...melody(seed++, voice, { scoop: 1 }), vib: 35, detune: 35, noise: 0.004, breath: 2.5 });
  }
  return L;
}

// ---------- NSynth vocal notes strung into melodies (real voices) ----------
function readWav(f) { const b = fs.readFileSync(f); let o = 12, fmt = null; while (o < b.length) { const id = b.toString('ascii', o, o + 4), n = b.readUInt32LE(o + 4); if (id === 'fmt ') fmt = { sr: b.readUInt32LE(o + 12) }; if (id === 'data') { const N = n / 2, x = new Float32Array(N); for (let i = 0; i < N; i++) x[i] = b.readInt16LE(o + 8 + 2 * i) / 32768; return { sr: fmt.sr, x }; } o += 8 + n + (n & 1); } }
function up3(x) { const y = new Float32Array(x.length * 3); for (let i = 0; i < x.length; i++) { const a = x[i], b = i + 1 < x.length ? x[i + 1] : 0; y[3 * i] = a; y[3 * i + 1] = a + (b - a) / 3; y[3 * i + 2] = a + 2 * (b - a) / 3; } return y; }
function nsynthCases(dir) {
  const meta = JSON.parse(fs.readFileSync(path.join(dir, 'notes.json'), 'utf8')).filter(m => m.family === 'voice' && m.source === 'acoustic');   // NSynth's synthetic voices are often not at their labelled pitch
  const L = [], r = rngf(5);
  for (let c = 0; c < 4; c++) {
    const notes = []; let t = 0.3; const parts = [];
    for (let k = 0; k < 10; k++) {
      const m = meta[Math.floor(r() * meta.length)], w = readWav(path.join(dir, m.file)), x = up3(w.x);
      // the first part of the note (NSynth notes hold 3 s, then release)
      const d = 0.25 + r() * 0.6, n = Math.round(d * SR), seg = x.subarray(0, n), pk = seg.reduce((a, v) => Math.max(a, Math.abs(v)), 1e-6);
      parts.push({ i0: Math.round(t * SR), seg, g: 0.3 / pk });
      let a0 = 0; while (a0 < seg.length && Math.abs(seg[a0]) < pk * 0.1) a0++;   // where the voice starts in the file
      notes.push({ p: m.midi, t0: t + a0 / SR, t1: t + d });
      t += d + 0.05 + r() * 0.1;
    }
    const x = new Float32Array(Math.ceil((t + 0.4) * SR)), rr = rngf(c + 3);
    for (let i = 0; i < x.length; i++) x[i] = (rr() * 2 - 1) * 0.001;
    for (const p of parts) { const fade = 480; for (let i = 0; i < p.seg.length; i++) { const e = Math.min(1, (p.seg.length - i) / fade); x[p.i0 + i] += p.seg[i] * p.g * e; } }
    const lo = Math.min(...notes.map(n => n.p));
    L.push({ name: 'NSynth voice ' + (c + 1), voice: lo < 52 ? 'low' : lo > 62 ? 'high' : 'mid', notes, x });
  }
  return L;
}

// ---------- scoring (note level, as mir_eval: onset within 50 ms, same note) ----------
function score(ref, est) {
  const used = new Set(); let hit = 0, pitchWrong = 0, oct = 0; const onErr = [];
  for (const g of ref) {
    let bi = -1, bd = 1e9;
    est.forEach((e, i) => { if (used.has(i)) return; const d = Math.abs(e.t0 - g.t0); if (d <= 0.05 && e.p === g.p && d < bd) { bd = d; bi = i; } });
    if (bi >= 0) { used.add(bi); hit++; onErr.push(est[bi].t0 - g.t0); continue; }
    const near = est.find(e => Math.abs(e.t0 - g.t0) <= 0.05);
    if (near) { pitchWrong++; if (Math.abs(near.p - g.p) === 12) oct++; }
  }
  const P = est.length ? hit / est.length : 0, R = ref.length ? hit / ref.length : 0;
  onErr.sort((a, b) => a - b);
  return { f: P + R ? 2 * P * R / (P + R) : 0, P, R, extra: est.length - hit, pitchWrong, oct, onMed: onErr.length ? onErr[onErr.length >> 1] * 1000 : 0 };
}
function liveDelay(ref, live) {
  // when the instrument first sounds the right note, after the voice started (ms)
  const d = [];
  for (const g of ref) { const e = live.find(l => l.p === g.p && l.ft >= g.t0 - 0.02 && l.ft <= g.t1); if (e) d.push((e.ft - g.t0) * 1000); }
  d.sort((a, b) => a - b); return d.length ? d[d.length >> 1] : NaN;
}

function main() {
  let all = cases().map(c => ({ ...c, x: synthVoice(c, c.name.length * 7 + c.notes.length) }));
  const nd = process.argv[2];
  if (nd && fs.existsSync(path.join(nd, 'notes.json'))) all = all.concat(nsynthCases(nd));
  const rows = [], sum = { old: [], live: [], take: [] };
  for (const c of all) {
    const o = runOld(c.x, c.voice), n = runNew(c.x, c.voice);
    const so = score(c.notes, o.notes), sl = score(c.notes, n.notes), st = score(c.notes, n.take);
    sum.old.push(so); sum.live.push(sl); sum.take.push(st);
    rows.push([c.name, so.f, sl.f, st.f, liveDelay(c.notes, o.live), liveDelay(c.notes, n.live), so.extra, sl.extra, st.extra, so.oct + '/' + sl.oct + '/' + st.oct]);
  }
  const f = v => typeof v === 'number' ? (Number.isNaN(v) ? '-' : v < 1.0001 && v >= 0 && v % 1 ? (v * 100).toFixed(0) + '%' : v.toFixed(0)) : v;
  console.log('| Test | Old F | New live F | New take F | Old delay ms | New delay ms | Old extra | Live extra | Take extra | Octave errs old/live/take |');
  console.log('|---|---|---|---|---|---|---|---|---|---|');
  for (const r of rows) console.log('| ' + r.map(f).join(' | ') + ' |');
  const mean = a => a.reduce((s, x) => s + x.f, 0) / a.length;
  const M = { old: mean(sum.old), live: mean(sum.live), take: mean(sum.take) };
  const dO = rows.map(r => r[4]).filter(v => !Number.isNaN(v)), dN = rows.map(r => r[5]).filter(v => !Number.isNaN(v));
  const md = a => a.sort((x, y) => x - y)[a.length >> 1];
  console.log(`\nMean note F: old ${(M.old * 100).toFixed(1)}%, new live ${(M.live * 100).toFixed(1)}%, new take ${(M.take * 100).toFixed(1)}%. Median delay to the right note: old ${md(dO).toFixed(0)} ms, new ${md(dN).toFixed(0)} ms.`);
  if (M.live < M.old || M.take < M.old) { console.log('FAIL: the new path scores below the old one'); process.exit(1); }
}
if (require.main === module) main();
module.exports = { runOld, runNew, synthVoice, cases, score, frames, C, nsynthCases };
