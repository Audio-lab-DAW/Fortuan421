// for: task SNG1
// Writes one of sing_eval.js's synthetic sung melodies as a 48 kHz mono WAV (a fake microphone for the UI test) and its notes as JSON.
//   node tools/sing/make_wav.js OUT.wav [case name] [lead-in seconds]
'use strict';
const fs = require('fs'), E = require('./sing_eval.js');
const out = process.argv[2], name = process.argv[3] || 'mid scoops+legato', lead = +(process.argv[4] || 0);
const c = E.cases().find(q => q.name === name);
const x = E.synthVoice(c, c.name.length * 7 + c.notes.length), n0 = Math.round(lead * 48000), N = x.length + n0;
const b = Buffer.alloc(44 + N * 2);
b.write('RIFF', 0); b.writeUInt32LE(36 + N * 2, 4); b.write('WAVE', 8); b.write('fmt ', 12); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
b.writeUInt32LE(48000, 24); b.writeUInt32LE(96000, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(N * 2, 40);
for (let i = 0; i < x.length; i++) b.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(x[i] * 32767))), 44 + 2 * (i + n0));
fs.writeFileSync(out, b);
fs.writeFileSync(out.replace(/\.wav$/, '.json'), JSON.stringify(c.notes.map(n => ({ p: n.p, t0: n.t0 + lead, t1: n.t1 + lead }))));
