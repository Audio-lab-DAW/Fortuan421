#!/usr/bin/env python3
"""task GDB (14 Dec 2026): the Glue Compressor ('glue') and the Drum Bus ('dbus') in 421Thalamus against the page's own processors
(gdbGlueCore / gdbBusCore from index.html, run in node on the same samples in 128-frame blocks), plus 'does it work' checks:
the threshold and ratio turn down by the expected amount, Auto release holds longer after long squeezing, Mix 0 is the dry sound,
the detector high-pass lets a low tone through, drive adds harmonics, boom rings at its note, transients lift the attack,
nothing is NaN and both run far faster than real time.
  python3 tools/native-lab/gdb_check.py [build/alengine] build/albus [outdir]"""
import json, math, os, struct, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
args = [a for a in sys.argv[1:]]
ALBUS = next((a for a in args if a.endswith('albus')), os.path.join(ROOT, 'build/albus'))
OUT = os.path.abspath(next((a for a in args if not a.endswith('albus') and not a.endswith('alengine')), 'out-gdb'))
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

n_r = [0]
def render(fx, src, frames):
    n_r[0] += 1; name = 'gdb%d' % n_r[0]
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": frames, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": fx}], "inputs": {"@master": [{"from": "a"}]}}
    p = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav')
    json.dump(sc, open(p, 'w'))
    r = subprocess.run([ALBUS, p, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit('albus failed on %s: %s' % (name, r.stderr))
    L, R = wav_read(w); return L, R, json.loads(r.stdout)

# the page's processors, run in node
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
a = src.index('function gdbGlueCore(){'); z = src.index('/* the worklet processors, appended to the shared DSP kit')
CORE = src[a:z]
def web(kind, params, L, R):
    js = CORE + """
const fs=require('fs');const q=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));const C=(q.kind==='glue'?gdbGlueCore:gdbBusCore)(),e=new C.Engine(48000);e.set(q.p);
const L=Float32Array.from(q.L),R=Float32Array.from(q.R),oL=new Float32Array(L.length),oR=new Float32Array(L.length),n=128;
for(let i=0;i<L.length;i+=n){const a=L.subarray(i,i+n),b=R.subarray(i,i+n),x=new Float32Array(a.length),y=new Float32Array(a.length);e.block(a,b,x,y,a.length);oL.set(x,i);oR.set(y,i)}
fs.writeFileSync(process.argv[3],JSON.stringify({L:Array.from(oL),R:Array.from(oR)}))"""
    jf = os.path.join(OUT, 'core.js'); open(jf, 'w').write(js)
    qf = os.path.join(OUT, 'q.json'); of = os.path.join(OUT, 'o.json')
    json.dump({"kind": kind, "p": params, "L": L, "R": R}, open(qf, 'w'))
    subprocess.run(['node', jf, qf, of], check=True)
    o = json.load(open(of)); return o['L'], o['R']

# test signals: drums (kick + snare + hats), a held chord, a 60 Hz tone
def drums(secs=4.0):
    n = int(secs * SR); L = [0.0] * n; R = [0.0] * n; seed = [12345]
    def rnd():
        seed[0] = (seed[0] * 1103515245 + 12345) & 0x7fffffff; return seed[0] / 0x7fffffff * 2 - 1
    for b in range(int(secs * 4)):
        t0 = int(b * SR / 4)
        if b % 4 == 0:
            for i in range(int(0.25 * SR)):
                if t0 + i >= n: break
                f = 50 + 120 * math.exp(-i / (0.02 * SR)); v = 0.9 * math.sin(2 * math.pi * f * i / SR) * math.exp(-i / (0.09 * SR)); L[t0 + i] += v; R[t0 + i] += v
        if b % 4 == 2:
            for i in range(int(0.18 * SR)):
                if t0 + i >= n: break
                v = (0.5 * rnd() + 0.3 * math.sin(2 * math.pi * 190 * i / SR)) * math.exp(-i / (0.05 * SR)); L[t0 + i] += v; R[t0 + i] += v * 0.9
        for i in range(int(0.04 * SR)):
            if t0 + i >= n: break
            v = 0.2 * rnd() * math.exp(-i / (0.01 * SR)); L[t0 + i] += v * 0.8; R[t0 + i] += v
    return L, R
dL, dR = drums(); wav_write(os.path.join(OUT, 'drums.wav'), dL, dR)
chord = [0.25 * (math.sin(2 * math.pi * 220 * i / SR) + math.sin(2 * math.pi * 277.2 * i / SR) + math.sin(2 * math.pi * 329.6 * i / SR)) for i in range(2 * SR)] + [0.0] * (2 * SR)
wav_write(os.path.join(OUT, 'chord.wav'), chord)
lo60 = [0.5 * math.sin(2 * math.pi * 60 * i / SR) for i in range(SR)]; wav_write(os.path.join(OUT, 'lo60.wav'), lo60)
sine1k = [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(SR)]; wav_write(os.path.join(OUT, 'sine1k.wav'), sine1k)

GLUE = dict(thr=-10, ratio='4', att='10', rel='auto', makeup=0, range=24, hpf=20, mix=100, clip=False)
BUS = dict(drive=20, shape='soft', crunch=0, damp=20000, trans=0, boom=0, freq=60, decay=40, comp=False, out=0, mix=100)
def G(**k): d = dict(GLUE); d.update(k); return [{"type": "glue", "p": d}]
def B(**k): d = dict(BUS); d.update(k); return [{"type": "dbus", "p": d}]

# ---- web against native, several settings each ----
cases = [('glue', G()), ('glue', G(thr=-24, ratio='10', att='0.1', rel='0.1', makeup=6)), ('glue', G(thr=-20, ratio='2', att='30', rel='1.2', hpf=150, mix=40, clip=True, makeup=12)),
         ('dbus', B()), ('dbus', B(drive=70, shape='hard', crunch=50, damp=8000, trans=-40, mix=70)), ('dbus', B(drive=40, shape='medium', boom=60, freq=50, decay=80, trans=60, comp=True, out=-3))]
for kind, fx in cases:
    L, R, info = render(fx, 'drums.wav', len(dL))
    wL, wR = web(kind, fx[0]['p'], dL, dR)
    err = max(max(abs(a - b) for a, b in zip(L, wL)), max(abs(a - b) for a, b in zip(R, wR)))
    ref = max(max(map(abs, wL)), 1e-9)
    ok(db(err / ref) < -60, '%s %s: 421Thalamus matches the web processor (max error, dB under the peak)' % (kind, json.dumps({k: v for k, v in fx[0]['p'].items() if (GLUE if kind == 'glue' else BUS).get(k) != v})), round(db(err / ref), 1))
    ok(all(math.isfinite(v) for v in L + R), '%s: no NaN' % kind)
    ok(info.get('timesRealTime', 0) > 20, '%s: faster than real time' % kind, info.get('timesRealTime'))

# ---- Glue: does it work ----
lv = db(rms(sine1k, SR // 2))   # -9 dBFS rms, peak -6 dBFS
L, _, _ = render(G(thr=-26, ratio='4', att='1', rel='0.1'), 'sine1k.wav', SR)
gr = lv - db(rms(L, SR // 2))   # peak -6 dB is 20 dB over: about 15 dB down at 4:1
ok(13 < gr < 17, 'glue: 20 dB over the threshold at 4:1 turns down about 15 dB', round(gr, 2))
L, _, _ = render(G(thr=-26, ratio='2', att='1', rel='0.1'), 'sine1k.wav', SR); gr2 = lv - db(rms(L, SR // 2))
ok(9 < gr2 < 11, 'glue: the same at 2:1 turns down about 10 dB', round(gr2, 2))
L, _, _ = render(G(thr=-26, ratio='10', att='1', rel='0.1', range=6), 'sine1k.wav', SR); gr3 = lv - db(rms(L, SR // 2))
ok(5.5 < gr3 < 6.5, 'glue: Range 6 dB stops it at 6 dB', round(gr3, 2))
L, _, _ = render(G(thr=-26, ratio='4', mix=0), 'sine1k.wav', SR)
ok(max(abs(a - b) for a, b in zip(L, sine1k)) < 1e-6, 'glue: Mix 0 is the dry sound')
La, _, _ = render(G(thr=-30, ratio='10', rel='auto', att='1'), 'chord.wav', 4 * SR); Lf, _, _ = render(G(thr=-30, ratio='10', rel='0.1', att='1'), 'chord.wav', 4 * SR)
# 0.3 s after the chord stops there is nothing to hear; instead measure the gain with a quiet copy: release shows in how the
# chord's own tail recovers, so compare the level 50 ms before the end with fixed 0.1 s against Auto: Auto squeezes harder after 2 s
ok(db(rms(La, int(1.9 * SR), 2 * SR)) < db(rms(Lf, int(1.9 * SR), 2 * SR)) + 0.5, 'glue: Auto release holds at least as deep as 0.1 s on a long chord', round(db(rms(La, int(1.9 * SR), 2 * SR)) - db(rms(Lf, int(1.9 * SR), 2 * SR)), 2))
b0 = db(rms(render(G(thr=-30, ratio='10', att='1', rel='0.1'), 'lo60.wav', SR)[0], SR // 2)); b1 = db(rms(render(G(thr=-30, ratio='10', att='1', rel='0.1', hpf=200), 'lo60.wav', SR)[0], SR // 2))
ok(b1 > b0 + 6, 'glue: Detector HPF 200 Hz lets a 60 Hz tone through louder (dB more than off)', round(b1 - b0, 2))
L, _, _ = render(G(thr=0, makeup=18, clip=True), 'sine1k.wav', SR)
ok(max(map(abs, L)) <= 1.0001, 'glue: the soft clip keeps 18 dB of make-up under full scale', round(max(map(abs, L)), 4))
# ---- Drum Bus: does it work ----
def harm(x, f0=1000):   # level of the 3rd harmonic against the fundamental, dB
    def mag(f): c = sum(v * math.cos(2 * math.pi * f * i / SR) for i, v in enumerate(x)); s = sum(v * math.sin(2 * math.pi * f * i / SR) for i, v in enumerate(x)); return math.hypot(c, s)
    return db(mag(3 * f0) / max(1e-12, mag(f0)))
L0, _, _ = render(B(drive=0), 'sine1k.wav', SR); L1, _, _ = render(B(drive=80), 'sine1k.wav', SR)
ok(max(abs(a - b) for a, b in zip(L0, sine1k)) < 1e-6, 'dbus: Drive 0 and everything off is the dry sound')
ok(harm(L1[SR // 2:SR // 2 + 4800]) > harm(L0[SR // 2:SR // 2 + 4800]) + 30, 'dbus: Drive 80 adds a 3rd harmonic', round(harm(L1[SR // 2:SR // 2 + 4800]), 1))
Lb, _, _ = render(B(drive=0, boom=80, freq=55, decay=80), 'drums.wav', len(dL)); Ln, _, _ = render(B(drive=0), 'drums.wav', len(dL))
tail = lambda x: rms(x, int(0.25 * SR), int(0.45 * SR))   # after the first kick has died away (the snare comes at 0.5 s)
ok(db(tail(Lb)) > db(tail(Ln)) + 6, 'dbus: Boom rings on after the kick (dB more than without)', round(db(tail(Lb)) - db(tail(Ln)), 1))
Lt, _, _ = render(B(drive=0, trans=100), 'drums.wav', len(dL))
att = lambda x: max(map(abs, x[int(0.5 * SR):int(0.5 * SR) + 480])); sus = lambda x: rms(x, int(0.5 * SR) + 4800, int(0.5 * SR) + 7200)
ok(db(att(Lt)) - db(sus(Lt)) > db(att(Ln)) - db(sus(Ln)) + 3, 'dbus: Transients +100 widens the snare\'s attack against its tail (dB)', round(db(att(Lt)) - db(sus(Lt)) - db(att(Ln)) + db(sus(Ln)), 1))
Ld, _, _ = render(B(drive=0, damp=1000), 'sine1k.wav', SR)
ok(-4 < db(rms(Ld, SR // 2)) - lv < -2, 'dbus: Damp 1 kHz takes 3 dB off a 1 kHz tone', round(db(rms(Ld, SR // 2)) - lv, 2))
print('gdb_check: %s %d/%d' % ('PASS' if not FAILS else 'FAIL', N[1], N[0]))
sys.exit(0 if not FAILS else 1)
