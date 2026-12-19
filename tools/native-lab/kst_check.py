#!/usr/bin/env python3
"""task KST (19 Dec 2026): Keystone ('kstone'), the key-aware spectral reverb, in 421Thalamus against the page's own processor
(kstCore from index.html, run in node on the same samples in 128-frame blocks, the song's beat as the engine counts it), plus
'does it work' checks: out-of-key notes are turned down and in-key notes kept, the chord timeline switches the kept notes at
the right beat, Listen learns the notes it hears, Freeze holds the tail, Shimmer with a 60 s tail stays bounded, Mix 0 is the
dry sound, the device sleeps after its tail, nothing is NaN and it runs far faster than real time.
  python3 tools/native-lab/kst_check.py [build/albus] [outdir]"""
import json, math, os, struct, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
args = [a for a in sys.argv[1:]]
ALBUS = next((a for a in args if a.endswith('albus')), os.path.join(ROOT, 'build/albus'))
OUT = os.path.abspath(next((a for a in args if not a.endswith('albus') and not a.endswith('alengine')), 'out-kst'))
os.makedirs(OUT, exist_ok=True)
SR = 48000
N = [0, 0]; FAILS = []
def ok(c, m, v=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, v)
    else: FAILS.append(m); print('FAIL ', m, v)

def wav_write(path, L, R=None):
    R = L if R is None else R
    data = struct.pack('<%df' % (2 * len(L)), *[v for p in zip(L, R) for v in p])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data)) + data)
def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data':
            x = struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]); return list(x[0::2]), list(x[1::2])
        i += 8 + sz + (sz & 1)
    return [], []
def rms(x, a=0, b=None):
    s = x[a:b]; return math.sqrt(sum(v * v for v in s) / max(1, len(s)))
def db(v): return 20 * math.log10(max(v, 1e-12))
def tone(x, f, a, b):   # level of frequency f in x[a:b] (Goertzel), linear
    w = 2 * math.pi * f / SR; c = 2 * math.cos(w); s1 = s2 = 0.0
    for v in x[a:b]: s0 = v + c * s1 - s2; s2 = s1; s1 = s0
    return math.sqrt(max(0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) * 2 / (b - a)

n_r = [0]
def render(p, src, frames):
    n_r[0] += 1; name = 'kst%d' % n_r[0]
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": frames, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [{"type": "kstone", "p": p}]}], "inputs": {"@master": [{"from": "a"}]}}
    pj = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav')
    json.dump(sc, open(pj, 'w'))
    r = subprocess.run([ALBUS, pj, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit('albus failed on %s: %s' % (name, r.stderr))
    L, R = wav_read(w); return L, R, json.loads(r.stdout)

# the page's processor, run in node (index.html's block once it is in, else the edit source)
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
if 'function kstCore(){' in src:
    a = src.index('function kstCore(){'); z = src.index('/* ---------- end of the Keystone DSP ---------- */', a); CORE = src[a:z]
else:
    CORE = open(os.path.join(ROOT, 'tools/edits/kst/kst_core.js'), encoding='utf-8').read()
def web(p, L, R):
    js = CORE + """
const fs=require('fs');const q=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));const C=kstCore(),e=new C.Engine(48000);e.set(q.p);
const L=Float32Array.from(q.L),R=Float32Array.from(q.R),oL=new Float32Array(L.length),oR=new Float32Array(L.length),n=128,bps=120/60/48000;
for(let i=0;i<L.length;i+=n){const a=L.subarray(i,i+n),b=R.subarray(i,i+n),x=new Float32Array(a.length),y=new Float32Array(a.length);e.block(a,b,x,y,a.length,i*bps,bps,true);oL.set(x,i);oR.set(y,i)}
fs.writeFileSync(process.argv[3],JSON.stringify({L:Array.from(oL),R:Array.from(oR)}))"""
    jf = os.path.join(OUT, 'core.js'); open(jf, 'w').write(js)
    qf = os.path.join(OUT, 'q.json'); of = os.path.join(OUT, 'o.json')
    json.dump({"p": p, "L": L, "R": R}, open(qf, 'w'))
    subprocess.run(['node', jf, qf, of], check=True)
    o = json.load(open(of)); return o['L'], o['R']

# test signals: A4 (in C major) + A#4 (not) for 0.5 s then silence; a held E4 for 3 s; a C-E-G chord with a stray F#
A4, AS4, E4, FS4 = 440.0, 466.1637615, 329.6275569, 369.9944227
def sig(fn, secs): n = int(secs * SR); return [fn(i) for i in range(n)]
pair = sig(lambda i: (0.3 * math.sin(2 * math.pi * A4 * i / SR) + 0.3 * math.sin(2 * math.pi * AS4 * i / SR)) if i < SR // 2 else 0.0, 3.0)
pairR = sig(lambda i: (0.3 * math.sin(2 * math.pi * A4 * i / SR + 1) + 0.25 * math.sin(2 * math.pi * AS4 * i / SR)) if i < SR // 2 else 0.0, 3.0)
wav_write(os.path.join(OUT, 'pair.wav'), pair, pairR)
held = sig(lambda i: 0.3 * math.sin(2 * math.pi * 2 * E4 * i / SR), 3.0); wav_write(os.path.join(OUT, 'held.wav'), held)
chordF = sig(lambda i: 0.15 * (math.sin(2 * math.pi * 261.6255653 * i / SR) + math.sin(2 * math.pi * E4 * i / SR) + math.sin(2 * math.pi * 391.995436 * i / SR)) + (0.06 * math.sin(2 * math.pi * FS4 * i / SR) if i < SR else 0.0), 6.0)
wav_write(os.path.join(OUT, 'chordF.wav'), chordF)
burst = sig(lambda i: 0.3 * math.sin(2 * math.pi * A4 * i / SR) if i < SR // 2 else 0.0, 5.0); wav_write(os.path.join(OUT, 'burst.wav'), burst)

CMAJ, FSMAJ = 2741, (1 << 6) | (1 << 10) | (1 << 1)
BASE = dict(size=55, decay=4, pdly=20, damp=7000, lo=120, early=25, strength=80, width=30, shimmer=0, duck=0, mix=35, src='song', kp=CMAJ, hold=False, freeze=False)
def K(**k): d = dict(BASE); d.update(k); return d

# ---- web against native ----
cases = [K(), K(mix=100, strength=100, width=10, decay=12, size=90, early=60, pdly=120), K(mix=60, shimmer=70, decay=20, duck=60, damp=3000, lo=300),
         K(mix=100, src='chords', tl=[0, CMAJ, 2, FSMAJ], hold=True), K(mix=100, src='learn'), K(mix=80, freeze=True, shimmer=40)]
for p in cases:
    L, R, info = render(p, 'pair.wav', len(pair))
    wL, wR = web(p, pair, pairR)
    err = max(max(abs(a - b) for a, b in zip(L, wL)), max(abs(a - b) for a, b in zip(R, wR)))
    ref = max(max(map(abs, wL)), 1e-9)
    ok(db(err / ref) < -60, 'kstone %s: 421Thalamus matches the web processor (max error, dB under the peak)' % json.dumps({k: v for k, v in p.items() if BASE.get(k) != v}), round(db(err / ref), 1))
    ok(all(math.isfinite(v) for v in L + R), 'kstone: no NaN')
    ok(info.get('timesRealTime', 0) > 20, 'kstone: faster than real time', info.get('timesRealTime'))

# ---- does it work ----
a, b = int(0.9 * SR), int(1.9 * SR)   # the tail after the tones stopped (0.5 s) and the 85 ms of the FFT
L0, _, _ = render(K(mix=100, early=0, strength=0), 'pair.wav', len(pair)); L1, _, _ = render(K(mix=100, early=0, strength=100), 'pair.wav', len(pair))
cutAs = db(tone(L0, AS4, a, b)) - db(tone(L1, AS4, a, b)); keepA = db(tone(L0, A4, a, b)) - db(tone(L1, A4, a, b))
ok(cutAs > 15, 'Strength 100 in C major turns the tail\'s A#4 down (dB)', round(cutAs, 1))
ok(abs(keepA) < 2, 'and keeps its A4 (dB change)', round(keepA, 2))
Lc, _, _ = render(K(mix=100, early=0, strength=100, src='chords', tl=[0, CMAJ, 2, FSMAJ]), 'held.wav', len(held))   # beat 2 = 1 s at 120 bpm
e0 = db(tone(Lc, 2 * E4, int(0.5 * SR), int(0.95 * SR))); e1 = db(tone(Lc, 2 * E4, int(1.6 * SR), int(2.4 * SR)))
ok(e0 - e1 > 12, 'chord timeline: E5 kept under C major, turned down once F# major starts at beat 2 (dB)', round(e0 - e1, 1))
Ll, _, _ = render(K(mix=100, early=0, strength=100, src='learn'), 'chordF.wav', len(chordF)); Lr, _, _ = render(K(mix=100, early=0, strength=0), 'chordF.wav', len(chordF))
d = (db(tone(Lr, FS4, 4 * SR, 5 * SR)) - db(tone(Ll, FS4, 4 * SR, 5 * SR))) - (db(tone(Lr, E4, 4 * SR, 5 * SR)) - db(tone(Ll, E4, 4 * SR, 5 * SR)))
ok(d > 6, 'Listen: after hearing C-E-G it keeps E4 and turns the stray F#4 down (dB difference)', round(d, 1))
Lf, _, _ = render(K(mix=100, decay=1, freeze=True), 'burst.wav', len(burst)); Ln, _, _ = render(K(mix=100, decay=1), 'burst.wav', len(burst))
ok(db(rms(Lf, 4 * SR, 5 * SR)) > db(rms(Ln, 4 * SR, 5 * SR)) + 30, 'Freeze holds the tail 3.5 s after the input stopped (dB over no freeze)', round(db(rms(Lf, 4 * SR, 5 * SR)) - db(rms(Ln, 4 * SR, 5 * SR)), 1))
Ls, Rs, _ = render(K(mix=100, decay=60, shimmer=100), 'burst.wav', len(burst))
ok(max(map(abs, Ls + Rs)) <= 1.0001 and all(math.isfinite(v) for v in Ls), 'Shimmer 100 with a 60 s tail stays bounded', round(max(map(abs, Ls + Rs)), 3))
ok(tone(Ls, 2 * A4, 2 * SR, 3 * SR) > 4 * tone(Ln, 2 * A4, 2 * SR, 3 * SR) + 1e-6, 'Shimmer puts an octave up (A5) into the tail')
Lm, Rm, _ = render(K(mix=0), 'pair.wav', len(pair))
ok(max(abs(x - y) for x, y in zip(Lm, pair)) < 1e-6, 'Mix 0 is the dry sound')
ok(max(map(abs, Ln[int(4.5 * SR):])) == 0, 'the device sleeps after its tail (exact zeros)')
print('kst_check: %s %d/%d' % ('PASS' if not FAILS else 'FAIL', N[1], N[0]))
sys.exit(0 if not FAILS else 1)
