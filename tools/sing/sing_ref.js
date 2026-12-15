// for: task SNG3
// The page's own answer for the engine's Sing check (native/instruments/tests/sing_check.cpp): a few of sing_eval.js's sung
// melodies as 48 kHz WAVs, and for each the page's tracker frames and the Sing device's events (SNG2's sgdFrame logic: note on
// with octave and loudness velocity, off, retune, Glide slide), run through sngCore exactly as the page runs it.
//   node tools/sing/sing_ref.js OUT_DIR      (then: sing_check OUT_DIR)
'use strict';
const fs = require('fs'), path = require('path'), E = require('./sing_eval.js'), C = E.C;
const out = process.argv[2] || '/tmp/sing-ref';
fs.mkdirSync(out, { recursive: true });
const RESP = { instant: [1, 3, 12], fast: [2, 4, 12], steady: [5, 6, 15] };
const MAJOR = [0, 2, 4, 5, 7, 9, 11];
function snapFn(root, sc) {   // VXC.snap(m, root, sc, prev, .2)
  return (m, prev) => {
    prev = prev == null ? 0 : prev; const base = Math.round(m); let best = m, bd = 99;
    for (let k = base - 7; k <= base + 7; k++) { const pc = (((k - root) % 12) + 12) % 12; if (sc.indexOf(pc) >= 0) { const dd = Math.abs(k - m); if (dd < bd) { bd = dd; best = k; } } }
    if (prev > 0 && best !== prev) { const pc2 = (((prev - root) % 12) + 12) % 12; if (sc.indexOf(pc2) >= 0 && Math.abs(m - prev) < 0.5 + 0.2) return prev; }
    return best;
  };
}
const RUNS = [
  { name: 'mid-vibrato-fast', c: 'mid vibrato', resp: 'fast', gate: -48, rel: 60, range: 'mid', glide: 0, oct: 0, vel: 100 },
  { name: 'low-scoops-instant', c: 'low scoops+legato', resp: 'instant', gate: -48, rel: 60, range: 'low', glide: 100, oct: 1, vel: 60 },
  { name: 'high-noisy-steady', c: 'high sharp+noisy', resp: 'steady', gate: -52, rel: 120, range: 'high', glide: 40, oct: -1, vel: 100 },
  { name: 'mid-clean-key', c: 'mid clean', resp: 'fast', gate: -48, rel: 60, range: 'mid', glide: 0, oct: 0, vel: 100, key: [0, MAJOR] },
];
for (const r of RUNS) {
  const c = E.cases().find(q => q.name === r.c);
  const x = E.synthVoice(c, c.name.length * 7 + c.notes.length), N = x.length;
  // the WAV (16-bit), and the same 16-bit samples for the page's run, so both sides read the same numbers
  const b = Buffer.alloc(44 + N * 2), q = new Float32Array(N);
  b.write('RIFF', 0); b.writeUInt32LE(36 + N * 2, 4); b.write('WAVE', 8); b.write('fmt ', 12); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(48000, 24); b.writeUInt32LE(96000, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(N * 2, 40);
  for (let i = 0; i < N; i++) { const s = Math.max(-32767, Math.min(32767, Math.round(x[i] * 32767))); b.writeInt16LE(s, 44 + 2 * i); q[i] = s / 32768; }
  fs.writeFileSync(path.join(out, r.name + '.wav'), b);
  const rs = RESP[r.resp], so = { on: rs[0], ch: rs[1], rel: Math.max(rs[2], Math.round(r.rel / 4)), gate: r.gate, dev: .62, scoop: 18, dip: 12, back: .75,
    snap: r.key ? snapFn(r.key[0], r.key[1]) : null };
  const R = C.mkRs(48000), T = C.mkTrk(r.range !== 'high'), S = C.mkSeg(so), lines = [], ev = [];
  let fr = 0, cur = null, bend = 0;
  const velOf = db => { const a = r.vel / 100; return Math.max(.05, Math.min(1, .85 * (1 - a) + a * Math.max(.3, Math.min(1, (db + 50) / 40)))); };
  const setBend = (st, force) => { st = Math.max(-48, Math.min(48, st)); if (!force && Math.abs(st - bend) < .02) return; bend = st; ev.push(`E ${fr} 2 0 ${st.toFixed(6)}`); };
  const on = (p, db) => { const qq = Math.max(0, Math.min(127, p + 12 * r.oct)); ev.push(`E ${fr} 0 ${qq} ${velOf(db).toFixed(6)}`); cur = { p, q: qq }; setBend(0, true); };
  const off = () => { if (cur) ev.push(`E ${fr} 1 ${cur.q} 0`); cur = null; };
  const o = y => {
    if (!C.trkPush(T, y)) return; fr++;
    const m = T.voiced ? C.midi(T.f0) : 0;
    lines.push(`F ${fr} ${T.voiced ? 1 : 0} ${m.toFixed(6)} ${T.db.toFixed(4)}`);
    for (const e of C.segFrame(S, { t: fr * .004, m, v: T.voiced, db: T.db, dl: T.voiced ? T.win : 0 })) {
      if (e.k === 'on') on(e.p, e.db); else if (e.k === 'off') off(); else { off(); on(e.p, T.db); }
    }
    if (cur && T.voiced && r.glide > 0) setBend((m - S.tune - cur.p) * (r.glide / 100), false);
  };
  for (let i = 0; i < N; i++) C.rsPush(R, q[i], o);
  let mask = 0; if (r.key) for (const pc of r.key[1]) mask |= 1 << pc;
  const head = `S ${r.resp} ${r.gate} ${r.rel} ${r.range} ${r.glide} ${r.oct} ${r.vel} ${r.key ? 'project' : 'free'} ${mask} ${r.key ? r.key[0] : 0}`;
  fs.writeFileSync(path.join(out, r.name + '.ref'), [head, ...lines, ...ev].join('\n') + '\n');
  console.log(r.name, 'frames', fr, 'events', ev.length);
}
