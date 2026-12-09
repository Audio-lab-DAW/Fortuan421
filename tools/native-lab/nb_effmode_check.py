#!/usr/bin/env python3
# task NB (9 Dec, alengine 1.33; task PHY2's NB needs): Effect mode on an audio track. A listening instrument (Resonant Matter,
# mode 'Effect') on a track that has audio clips or an input buffer hears the track's own sound (mono) through input(); before,
# only a monitored live input reached it. A 30 ms noise burst on the track: the Bar rings after it (from the clip and from the
# buffer, the same sound); the same instrument with a silent clip stays quiet; mode 'Instrument' with the burst and no notes
# stays silent (it does not listen); no NaN.
# Usage (ci_local's form): nb_effmode_check.py ENGINE ALBUS OUTDIR
import json, math, os, random, struct, subprocess, sys
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-effmode'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = SR * 2; res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)), flush=True)
def wav_write(path, L):
    data = struct.pack('<%df' % (2 * len(L)), *[v for v in L for _ in (0, 1)])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data)) + data)
def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data': x = struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]); return list(x[0::2])
        i += 8 + sz + (sz & 1)
    return []
rnd = random.Random(7); B = int(.03 * SR)
burst = os.path.join(OUT, 'burst.wav'); wav_write(burst, [(0.5 * (rnd.random() * 2 - 1) if i < B else 0.0) for i in range(N)])
quiet = os.path.join(OUT, 'quiet.wav'); wav_write(quiet, [0.0] * N)
def render(name, node):
    base = {"id": "a", "kind": "audio", "vol": 1, "pan": 0, "fx": []}; base.update(node)
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": N, "master": 1, "masterFx": [], "nodes": [base], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus %s: %s' % (name, r.stderr[-300:])); sys.exit(1)
    return wav_read(w)
def rms(L, a, b): x = L[int(a * SR):int(b * SR)]; return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
db = lambda v: round(20 * math.log10(max(v, 1e-12)), 1)
eff = {"preset": "rmat", "mode": "Effect", "shape": "Bar", "knote": 48, "mix": 100}
clip = lambda f: [{"file": f, "at": 0, "off": 0, "dur": N / SR, "gain": 1}]
a = render('clip', {"inst": eff, "aclips": clip(burst)})
b = render('buf', {"inst": eff, "in": burst})
q = render('quiet', {"inst": eff, "aclips": clip(quiet)})
i = render('instmode', {"inst": dict(eff, mode="Instrument"), "aclips": clip(burst)})
check(all(math.isfinite(v) for v in a + b + q + i), "no NaN")
check(db(rms(a, .1, .5)) > -50, "Effect mode, audio clip: the Bar rings after the burst (0.1 to 0.5 s)", db(rms(a, .1, .5)))
check(db(rms(a, .1, .5)) - db(rms(q, .1, .5)) > 20, "the ring comes from the track's sound: a silent clip is 20 dB quieter or more", [db(rms(q, .1, .5))])
check(abs(db(rms(b, .1, .5)) - db(rms(a, .1, .5))) < 1, "Effect mode, input buffer: the same as from the clip (within 1 dB)", db(rms(b, .1, .5)))
check(db(rms(i, 0, 2)) < -100, "mode Instrument with no notes does not listen: silent", db(rms(i, 0, 2)))
print("nb_effmode_check: %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
