"""task NB slice pads (FT-F23n's 'NB needs'): the Drum kit's 'smp' pads (Slice... > To pads) play in 421Brain: each pad plays its
   own file "f" from s to e seconds (here one file, four tones in a row), Decay pulls the end in, Tune moves the pitch, Pan and
   Level work, the slice ends with no click, a pad without a file stays silent, no NaN.
   python3 tools/native-lab/nb_slicepad_check.py build/alengine build/albus [outdir]   (in ci_local)"""
import json, math, os, struct, sys, tempfile, subprocess
albus = os.path.abspath(sys.argv[2]); out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
SR = 48000; res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)[:300]), flush=True)
HZ = [220, 330, 440, 550]; SEG = .25
def wav_write(path):
    n = int(SR * SEG); d = []
    for hz in HZ: d += [.5 * math.sin(2 * math.pi * hz * i / SR) for i in range(n)]
    b = struct.pack("<%df" % len(d), *d)
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(b)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 1, SR, SR * 4, 4, 32) + b"data" + struct.pack("<I", len(b)) + b)
def wav_lr(path):
    b = open(path, "rb").read(); i = b.index(b"data"); n = int.from_bytes(b[i + 4:i + 8], "little"); x = struct.unpack("<%df" % (n // 4), b[i + 8:i + 8 + n])
    return list(x[0::2]), list(x[1::2])
wav_write(os.path.join(out, "nbpad_loop.wav"))
def pad(k, **o):
    p = {"type": "smp", "name": "Slice", "tune": 0, "dec": 1, "tone": .5, "lvl": .8, "pan": 0, "mute": False, "buf": "loop", "s": k * SEG, "e": (k + 1) * SEG, "f": "nbpad_loop"}
    p.update(o); return p
pads = [pad(0), pad(1), pad(2), pad(3), pad(0, dec=.4), pad(0, tune=12), pad(1, pan=-1), pad(2, lvl=.2), dict(pad(3), f=None), {"type": "off"}]
pads[8].pop("f")
# notes: one per pad, every half beat at 120 bpm (0.25 s apart would touch; use 0.5 s)
ps = list(range(36, 36 + len(pads)))
sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": int(SR * (len(ps) * .5 + .5)), "master": 1, "masterFx": [],
      "nodes": [{"id": "d", "kind": "midi", "inst": {"preset": "drums", "gain": 1, "pads": pads},
                 "clips": [{"s": 0, "l": 64, "off": 0, "notes": [{"p": p, "s": i, "l": .1, "v": 1} for i, p in enumerate(ps)]}], "vol": 1, "pan": 0, "fx": []}],
      "inputs": {"@master": [{"from": "d"}]}}
p = os.path.join(out, "pads.json"); w = os.path.join(out, "pads.wav"); json.dump(sc, open(p, "w"))
r = subprocess.run([albus, p, w], capture_output=True, text=True)
if r.returncode: raise SystemExit("albus failed: " + r.stderr[-800:])
L, R = wav_lr(w)
def seg(i, a, b, ch=None): x = ch if ch is not None else L; return x[int((i * .5 + a) * SR):int((i * .5 + b) * SR)]
def freq(x): return sum(1 for k in range(1, len(x)) if (x[k - 1] < 0) != (x[k] < 0)) / 2 / (len(x) / SR)
def pk(x): return max([abs(v) for v in x] or [0])
fs = [round(freq(seg(i, .03, .2))) for i in range(4)]
check(all(abs(f - h) < h * .03 for f, h in zip(fs, HZ)), "pads 1 to 4 each play their own slice (s to e of the one file)", {"got": fs, "want": HZ})
check(pk(seg(0, .1, .2)) > .1 and pk(seg(0, .26, .45)) < 1e-4, "a slice plays whole and stops at its end e", {"mid": pk(seg(0, .1, .2)), "after": pk(seg(0, .26, .45))})
check(pk(seg(4, .05, .09)) > .1 and pk(seg(4, .11, .45)) < 1e-4, "Decay 0.4 ends the slice at 40 %", {"in": pk(seg(4, .05, .09)), "after": pk(seg(4, .11, .45))})
f5 = round(freq(seg(5, .01, .11)))
check(abs(f5 - 440) < 440 * .03 and pk(seg(5, .13, .45)) < 1e-4, "Tune +12 plays an octave up and half as long", {"freq": f5})
check(pk(seg(6, .05, .2, L)) > .1 and pk(seg(6, .05, .2, R)) < 1e-3, "Pan hard left: right channel silent", {"L": pk(seg(6, .05, .2, L)), "R": pk(seg(6, .05, .2, R))})
r7 = pk(seg(7, .05, .2)) / max(1e-9, pk(seg(2, .05, .2)))
check(.2 < r7 < .3, "Level 0.2 is a quarter of Level 0.8", round(r7, 3))
check(pk(seg(8, 0, .45)) < 1e-6 and pk(seg(9, 0, .45)) < 1e-6, "a 'smp' pad without its file and an empty pad stay silent")
e0 = int(.25 * SR); tailjump = max(abs(L[k] - L[k - 1]) for k in range(e0 - 400, e0 + 50))
check(tailjump < .02, "the 6 ms fade out: no click at the slice's end", round(tailjump, 4))
onj = max(abs(L[k] - L[k - 1]) for k in range(int(.5 * SR) - 5, int(.5 * SR) + 40))
check(onj < .05, "the 2 ms fade in: no click at the start (slice 2 starts mid-wave)", round(onj, 4))
check(all(math.isfinite(v) for v in L + R) and 1e-3 < pk(L) < 2, "no NaN, sane level", pk(L))
print("nb_slicepad_check: %s %d/%d" % ("PASS" if all(res) else "FAIL", sum(res), len(res))); sys.exit(0 if all(res) else 1)
