#!/usr/bin/env python3
# task NB (8 Dec, alengine 1.28; task GEM's Chorus and Bitcrusher manual notes):
# (1) the Chorus' Rate sync follows the song's tempo: sync '1/4' at 120 bpm = free 2 Hz, at 90 bpm = free 1.5 Hz (bit for bit),
#     'free' still reads Rate; (2) the Bitcrusher's Anti-alias runs before the sample-and-hold: a 1 kHz tone with Anti-alias
#     2 kHz keeps its level at Downsample 8 (within 3 dB of Downsample 1; it fell about 10 dB before, the cutoff divided by 8).
# Usage (ci_local's form): nb_chosync_check.py ENGINE ALBUS OUTDIR
import json, math, os, struct, subprocess, sys
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-chosync'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = SR; res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)), flush=True)
def wav_write(path, L):
    data = struct.pack('<%df' % (2 * len(L)), *[v for v in L for _ in (0, 1)])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data)) + data)
def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data': return list(struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]))
        i += 8 + sz + (sz & 1)
    return []
def render(name, src, fx, bpm=120):
    sc = {"sr": SR, "quantum": 128, "bpm": bpm, "frames": N, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [fx]}], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus: ' + r.stderr[-300:]); sys.exit(1)
    return wav_read(w)
saw = os.path.join(OUT, 'saw.wav'); wav_write(saw, [0.3 * (((i * 220 / SR) % 1) * 2 - 1) for i in range(N)])
def cho(rate, sync): return {"type": "chorus", "p": {"mode": "flanger", "rate": rate, "sync": sync, "depth": 80, "delay": 4, "fb": 50, "width": 80, "mix": 100, "shape": "sine"}}
s120, f2 = render('sync120', saw, cho(5, '1/4')), render('free2', saw, cho(2, 'free'))
s90, f15 = render('sync90', saw, cho(5, '1/4'), 90), render('free15', saw, cho(1.5, 'free'), 90)
f5 = render('free5', saw, cho(5, 'free'))
check(all(math.isfinite(v) for v in s120 + s90), "no NaN")
check(s120 == f2, "Chorus sync 1/4 at 120 bpm = free 2 Hz (bit for bit)")
check(s90 == f15, "Chorus sync 1/4 at 90 bpm = free 1.5 Hz (bit for bit)")
check(f5 != f2, "Chorus free reads its Rate (5 Hz differs from 2 Hz)")
tone = os.path.join(OUT, 'tone.wav'); wav_write(tone, [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(N)])
def crush(rate): return {"type": "crush", "p": {"bits": 24, "rate": rate, "aa": 2000, "mix": 100, "out": 0, "shape": "round"}}
def rms(x): x = x[2 * 4800:]; return math.sqrt(sum(v * v for v in x) / len(x))
r1, r8 = rms(render('crush1', tone, crush(1))), rms(render('crush8', tone, crush(8)))
d = round(20 * math.log10(r8 / r1), 2)
check(abs(d) < 3, "Bitcrusher Anti-alias 2 kHz: a 1 kHz tone at Downsample 8 within 3 dB of Downsample 1", d)
print("nb_chosync_check: %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
