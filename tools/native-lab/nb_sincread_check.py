"""task NB (8 Dec 2026, lane N's 'NB still needs SQRD'): the Sampler, Emit and Vector Grain read their sample band-limited
   when a note plays it faster than recorded (dsp/al_sincread.h), so high notes do not fold back.
   A user zone file (npz) of a 20 kHz tone played an octave up would fold back to 8 kHz with the old cubic read: now it is
   at least 40 dB under a 3 kHz tone played the same way; that 3 kHz tone (6 kHz out) keeps its level against a 6 kHz file
   played as recorded (within 1 dB); a semitone up keeps the level too; Grains mode, Emit and Vector Grain play high notes
   with no NaN and sane levels; two renders are byte-identical.
   python3 tools/native-lab/nb_sincread_check.py build/alengine build/albus [outdir]   (in ci_local)"""
import json, math, os, struct, sys, tempfile, subprocess
albus = os.path.abspath(sys.argv[2]); out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
SR, BPM = 48000, 120; res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)[:300]), flush=True)
def wav_write(path, hz, secs=1.0, amp=.5):
    n = int(SR * secs); d = struct.pack("<%df" % n, *[amp * math.sin(2 * math.pi * hz * i / SR) for i in range(n)])
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 1, SR, SR * 4, 4, 32) + b"data" + struct.pack("<I", len(d)) + d)
for k, hz in (("nbsr_20k", 20000), ("nbsr_3k", 3000), ("nbsr_6k", 6000)): wav_write(os.path.join(out, k + ".wav"), hz)
nr = [0]
def render(inst, notes, raw=False):
    nr[0] += 1; p = os.path.join(out, "s%d.json" % nr[0]); w = os.path.join(out, "s%d.wav" % nr[0])
    sc = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": SR * (1 + len(notes)), "master": 1, "masterFx": [],
          "nodes": [{"id": "s", "kind": "midi", "inst": inst, "clips": [{"s": 0, "l": 64, "off": 0, "notes": notes}], "vol": 1, "pan": 0, "fx": []}],
          "inputs": {"@master": [{"from": "s"}]}}
    json.dump(sc, open(p, "w"))
    r = subprocess.run([albus, p, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus failed: " + r.stderr[-800:])
    b = open(w, "rb").read()
    if raw: return b
    i = b.index(b"data"); n = int.from_bytes(b[i + 4:i + 8], "little"); x = struct.unpack("<%df" % (n // 4), b[i + 8:i + 8 + n]); return list(x[0::2])
def rms(L, beat, a=.05, b=.3):   # beat = 2 * i (one note every second)
    x = L[int((beat * 60 / BPM + a) * SR):int((beat * 60 / BPM + b) * SR)]; return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
def db(a, b): return 20 * math.log10(max(a, 1e-12) / max(b, 1e-12))
def freq(L, beat):
    x = L[int((beat * 60 / BPM + .05) * SR):int((beat * 60 / BPM + .3) * SR)]; z = sum(1 for i in range(1, len(x)) if (x[i - 1] < 0) != (x[i] < 0)); return z / 2 / (len(x) / SR)
def zone(f): return {"preset": "sampler", "npz": [{"f": f, "lo": 0, "hi": 127, "root": 60, "vlo": 1, "vhi": 127}]}
one = lambda p: [{"p": p, "s": 0, "l": .8, "v": 1}]
L20 = render(zone("nbsr_20k"), one(72)); L3 = render(zone("nbsr_3k"), one(72)); L6 = render(zone("nbsr_6k"), one(60))
r20, r3, r6 = rms(L20, 0), rms(L3, 0), rms(L6, 0)
check(r3 > 1e-3 and db(r20, r3) < -40, "a 20 kHz file an octave up does not fold back (at least 40 dB under a 3 kHz one)", {"dB": round(db(r20, r3), 1)})
f3 = freq(L3, 0)
check(abs(f3 - 6000) < 6000 * .03 and abs(db(r3, r6)) < 1, "3 kHz an octave up = 6 kHz at the level of a 6 kHz file played as recorded (within 1 dB)", {"freq": round(f3), "dB": round(db(r3, r6), 2)})
L3s = render(zone("nbsr_3k"), one(61)); L3o = render(zone("nbsr_3k"), one(60))
check(abs(db(rms(L3s, 0), rms(L3o, 0))) < .5, "a semitone up keeps the level (within 0.5 dB)", round(db(rms(L3s, 0), rms(L3o, 0)), 2))
check(abs(freq(L3s, 0) - 3000 * 2 ** (1 / 12)) < 60, "a semitone up plays a semitone higher", round(freq(L3s, 0)))
hi = [{"p": p, "s": 2 * i, "l": 1.5, "v": .9} for i, p in enumerate([60, 84, 96])]
for inst, what in (({"preset": "sampler", "mode": "grain", "buf": "@glass"}, "Sampler Grains"), ({"preset": "emit"}, "Emit"), ({"preset": "vgrain"}, "Vector Grain")):
    L = render(inst, hi)
    pk = max(abs(v) for v in L); fin = all(math.isfinite(v) for v in L); lv = [rms(L, 2 * i, .1, .9) for i in range(3)]
    check(fin and 1e-3 < pk < 2 and min(lv) > 1e-5, what + ": high notes (C6, C7) sound, no NaN, sane level", {"peak": round(pk, 3), "rms": [round(v, 5) for v in lv]})
check(render(zone("nbsr_3k"), one(79), True) == render(zone("nbsr_3k"), one(79), True), "two renders are byte-identical")
print("nb_sincread_check: %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
