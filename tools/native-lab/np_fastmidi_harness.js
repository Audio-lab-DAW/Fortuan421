/* Task NP 28 (lane V): desktop/lt-midi.js's listening window run in node with a stand-in electron and Web MIDI (no Electron needed).
   node tools/native-lab/np_fastmidi_harness.js [desktop dir]  -> prints one JSON line: the steps, what went to 'al:native-live' at each,
   what the page's engine port and lane J's port got. Used by np_fastmidi_check.py, which plays the sent messages on the engine. */
'use strict';
const path = require('path'), Module = require('module'), { MessageChannel } = require('worker_threads');
const DIR = path.resolve(process.argv[2] || path.join(__dirname, '..', '..', 'desktop'));
const sent = [], on = new Map();
const ipcRenderer = { send: (ch, o) => sent.push([ch, o]), on: (ch, f) => on.set(ch, f), postMessage() {} };
const _load = Module._load;
Module._load = function (req) { if (req === 'electron') return { ipcRenderer }; return _load.apply(this, arguments); };
process.type = 'renderer';
const inputs = new Map();
const mkIn = (name) => { const i = { name, state: 'connected', onmidimessage: null }; inputs.set(name, i); return i; };
const acc = { inputs, onstatechange: null };
Object.defineProperty(globalThis, 'navigator', { value: { requestMIDIAccess: () => Promise.resolve(acc) }, configurable: true });
require(path.join(DIR, 'lt-midi.js'));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
(async () => {
  const keys = mkIn('NP Keys'), other = mkIn('Other Pads');
  const page = new MessageChannel(), got = [];
  page.port1.on('message', (d) => got.push(d));
  const lt = new MessageChannel(), ltGot = [];
  lt.port1.on('message', (d) => ltGot.push(d));
  on.get('al:lt-port')({ ports: [lt.port2] }, 7);   // lane J's page port (its worklet end) stays as it was
  lt.port1.postMessage({ ports: ['NP Keys'] });
  on.get('al:np-port')({ ports: [page.port2] }, 7);
  page.port1.postMessage({ cfg: { ports: ['NP Keys'], blk: [70], learn: false, tracks: ['pad'], v: 1 } });
  await sleep(80);
  const steps = [];
  const midi = async (inp, b, wait) => { const n0 = sent.length; inp.onmidimessage({ data: new Uint8Array(b), timeStamp: 1 }); await sleep(wait || 5); steps.push({ m: b, port: inp.name, live: sent.slice(n0).map((x) => x[1]), ch: [...new Set(sent.slice(n0).map((x) => x[0]))] }); };
  await midi(keys, [0x90, 72, 100]);              // 0: a key
  await midi(keys, [0x80, 72, 0]);                // 1: its key-up
  await midi(keys, [0xB0, 64, 127]);              // 2: pedal down
  await midi(keys, [0x90, 67, 90]);               // 3: a key
  await midi(keys, [0x80, 67, 0]);                // 4: key-up held by the pedal
  await midi(keys, [0xB0, 64, 0]);                // 5: pedal up: the held key-up now
  await midi(keys, [0x90, 70, 100]);              // 6: a learned note: not sent
  await midi(keys, [0x80, 70, 0]);                // 7
  await midi(other, [0x90, 60, 100]);             // 8: a port the page does not name
  await midi(keys, [0xB0, 1, 50]);                // 9: a controller: not sent (the page's path)
  await midi(keys, [0x90, 20, 1]);                // 10: below the page's range: clamped to 0, velocity floor .01
  await midi(keys, [0x90, 20, 0]);                // 11: note on with velocity 0 = key-up
  page.port1.postMessage({ cfg: { ports: ['NP Keys'], blk: [], learn: false, tracks: ['pad', 'acid'], v: 2 } }); await sleep(40);
  await midi(keys, [0x90, 60, 64]);               // 12: two armed tracks
  page.port1.postMessage({ cfg: { ports: ['NP Keys'], blk: [], learn: false, tracks: [], v: 3 } }); await sleep(40);
  await midi(keys, [0x80, 60, 0]);                // 13: tracks gone (the engine went): the held key still ends on both
  await midi(keys, [0x90, 62, 100]);              // 14: nothing armed: not sent
  page.port1.postMessage({ cfg: { ports: ['NP Keys'], blk: [], learn: true, tracks: ['pad'], v: 4 } }); await sleep(40);
  await midi(keys, [0x90, 64, 100]);              // 15: MIDI learn: not sent
  page.port1.postMessage({ cfg: { ports: ['NP Keys'], blk: [], learn: false, tracks: ['pad'], v: 5 } }); await sleep(40);
  // 16: a flood (a loop): lane J's guard leaves the port out, the engine too
  { const n0 = sent.length; for (let i = 0; i < 700; i++) keys.onmidimessage({ data: new Uint8Array([0x90, 50, 10]), timeStamp: 1 }); await sleep(10); steps.push({ flood: sent.slice(n0).filter((x) => x[1].t === 'on').length }); }
  const acks = got.filter((d) => d.ack != null).map((d) => d.ack), ins = (got.find((d) => d.ins) || {}).ins;
  console.log(JSON.stringify({ steps, acks, ins, pageNotes: got.filter((d) => d.np).length, ltNotes: ltGot.filter((d) => d.m).length }));
  process.exit(0);
})().catch((e) => { console.error(e); process.exit(2); });
