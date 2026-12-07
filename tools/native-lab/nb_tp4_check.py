#!/usr/bin/env python3
# task NB (7 Dec, alengine 1.19; lane N's SQ4 'Native (NB) still needs SQTP'): the Limiter's style "True peak 4x" ('tp4') in 421Thalamus.
# Renders a hot signal (inter-sample peaks above the ceiling) through albus with style tp4 and compares it with SQTP itself, taken from
# index.html and run in node on the same input: same samples (within float rounding), the BS.1770 true peak of the output at or under the
# ceiling, a quiet signal passes untouched (delayed by look-ahead + 18), and the style 'clean' still differs (the branch is taken).
# Usage (ci_local's form): nb_tp4_check.py ENGINE ALBUS OUTDIR
import json, math, os, re, struct, subprocess, sys
root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-tp4'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = SR
def wav_write(path, L, R):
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
f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
# fs/4 sine at 45 degrees: samples at 0.707 of the true peak (inter-sample overs), plus a low tone and a burst
hot_l = [f32(1.4 * math.sin(math.pi / 2 * i + math.pi / 4) * (0.6 + 0.4 * math.sin(2 * math.pi * 3 * i / SR)) + 0.3 * math.sin(2 * math.pi * 110 * i / SR)) for i in range(N)]
hot_r = [f32(1.2 * math.sin(2 * math.pi * 997 * i / SR) + (0.8 if (i // 2400) % 5 == 0 else 0) * math.sin(2 * math.pi * 5000 * i / SR)) for i in range(N)]
quiet = [f32(0.25 * math.sin(2 * math.pi * 440 * i / SR)) for i in range(N)]
wav_write(os.path.join(OUT, 'hot.wav'), hot_l, hot_r); wav_write(os.path.join(OUT, 'quiet.wav'), quiet, quiet)
P = {"style": "tp4", "gain": 0, "out": 0, "ceil": -1, "look": 2, "rel": 120, "tp": True}
def render(name, src, p):
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": N, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [{"type": "limit", "p": p}]}], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus: ' + r.stderr[:300]); sys.exit(1)
    return wav_read(w)
html = open(os.path.join(root, 'index.html'), encoding='utf-8').read()
m = re.search(r'const SQTP_SRC=`(.*?)`;', html, re.S)
if not m: print('FAIL SQTP_SRC not found in index.html'); sys.exit(1)
open(os.path.join(OUT, 'sqtp.js'), 'w').write(m.group(1) + '''
const fs=require('fs'),inp=JSON.parse(fs.readFileSync(process.argv[2])),p=inp.p,t=new SQTP(48000),n=inp.L.length,oL=new Float32Array(n),oR=new Float32Array(n);
const L=Float32Array.from(inp.L),R=Float32Array.from(inp.R);
for(let i=0;i<n;i+=128){const m=Math.min(128,n-i);t.run(L.subarray(i,i+m),R.subarray(i,i+m),oL.subarray(i,i+m),oR.subarray(i,i+m),m,p)}
fs.writeFileSync(process.argv[3],JSON.stringify({L:Array.from(oL),R:Array.from(oR),lat:t.lat()}));''')
def ref(L, R, p):
    a = os.path.join(OUT, 'in.json'); b = os.path.join(OUT, 'ref.json'); json.dump({"L": L, "R": R, "p": p}, open(a, 'w'))
    r = subprocess.run(['node', os.path.join(OUT, 'sqtp.js'), a, b], capture_output=True, text=True)
    if r.returncode: print('FAIL node: ' + r.stderr[:300]); sys.exit(1)
    return json.load(open(b))
fails = []; 
def check(name, ok, val):
    print(('PASS ' if ok else 'FAIL ') + name + ' ' + str(val))
    if not ok: fails.append(name)
H = [0.001708984375,0.010986328125,-0.0196533203125,0.033203125,-0.0594482421875,0.1373291015625,0.97216796875,-0.102294921875,0.047607421875,-0.026611328125,0.014892578125,-0.00830078125,-0.0291748046875,0.029296875,-0.0517578125,0.089111328125,-0.16650390625,0.465087890625,0.77978515625,-0.2003173828125,0.1015625,-0.0582275390625,0.0330810546875,-0.0189208984375,-0.0189208984375,0.0330810546875,-0.0582275390625,0.1015625,-0.2003173828125,0.77978515625,0.465087890625,-0.16650390625,0.089111328125,-0.0517578125,0.029296875,-0.0291748046875,-0.00830078125,0.014892578125,-0.026611328125,0.047607421875,-0.102294921875,0.97216796875,0.1373291015625,-0.0594482421875,0.033203125,-0.0196533203125,0.010986328125,0.001708984375]
def tpeak(x, a=2000):
    m = max(abs(v) for v in x[a:])
    for i in range(max(a, 12), len(x)):
        for p in range(0, 48, 12):
            s = abs(sum(H[p + k] * x[i - k] for k in range(12)))
            if s > m: m = s
    return m
L, R = render('tp4_hot', 'hot.wav', P); rf = ref(hot_l, hot_r, P)
d = max(max(abs(a - b) for a, b in zip(L, rf['L'])), max(abs(a - b) for a, b in zip(R, rf['R'])))
check('tp4_matches_SQTP_max_abs_diff', d < 1e-5, d)
ce = 10 ** (-1 / 20); tp = max(tpeak(L), tpeak(R))
check('tp4_true_peak_at_or_under_-1dBTP', tp <= ce * 1.0012, round(20 * math.log10(tp), 3))
check('tp4_limits_the_hot_signal_dB', 20 * math.log10(max(abs(v) for v in L[2000:])) < -0.9, round(20 * math.log10(max(abs(v) for v in L[2000:])), 3))
Lq, Rq = render('tp4_quiet', 'quiet.wav', P); lat = rf['lat']
dq = max(abs(Lq[i] - quiet[i - lat]) for i in range(lat + 100, N))
check('tp4_quiet_passes_untouched_delayed_%d' % lat, dq < 1e-6, dq)
Lc, _ = render('clean_hot', 'hot.wav', dict(P, style='clean'))
dc = max(abs(a - b) for a, b in zip(Lc, L))
check('clean_style_still_its_own', dc > 1e-3, dc)
if fails: sys.exit(1)
print('nb_tp4_check: PASS 5/5 (the Limiter\'s True peak 4x in 421Thalamus = SQTP)')
