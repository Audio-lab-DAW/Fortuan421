"""Songs from before 24 Dec 2026 keep their look-ahead: a Compressor, OTT, Multiband Dynamics or Transient Shaper without `look` in
the song waits as it always did (6, 6, 6.2 and 2 ms); a new one is saved with `look` 0 and answers at once.

    python3 tools/native-lab/nb_oldlook_check.py build/albus [outdir] [albus of an older version]

With an older albus (joint-1854 at e36c6286 or before) the sound is compared with that engine's too, sample for sample.
"""
import json, os, subprocess, sys, tempfile
import numpy as np

albus = sys.argv[1]
out = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
older = sys.argv[3] if len(sys.argv) > 3 else None
bad = 0
def check(ok, what, extra=None):
    global bad; bad += not ok
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)), flush=True)

def hits(sr):   # hard hits of noise over a quiet tone: what a look-ahead changes most
    n = np.arange(sr * 2); r = np.random.default_rng(5).standard_normal(len(n)); x = .05 * np.sin(2 * np.pi * 110 * n / sr)
    return (x + .7 * np.clip(r, -1, 1) * np.exp(-(n % (sr // 4)) / (sr * .03))).astype("<f4")
def render(exe, fx, sr, name):
    wav, p = os.path.join(out, "hits%d.wav" % sr), os.path.join(out, name + ".json")
    json.dump({"sr": sr, "frames": sr * 2, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "inputs": {"@master": [{"from": "a"}]},
               "nodes": [{"id": "a", "kind": "audio", "in": os.path.basename(wav), "vol": 1, "pan": 0, "fx": [fx]}]}, open(p, "w"))
    subprocess.run([exe, p, p + ".wav"], check=True, capture_output=True)
    d = open(p + ".wav", "rb").read(); return d[d.index(b"data") + 8:]

for sr in (48000, 44100):
    d = np.stack([hits(sr)] * 2, 1).tobytes()
    open(os.path.join(out, "hits%d.wav" % sr), "wb").write(b"RIFF" + (36 + len(d)).to_bytes(4, "little") + b"WAVEfmt " + b"\x10\0\0\0\x03\0\x02\0"
        + sr.to_bytes(4, "little") + (sr * 8).to_bytes(4, "little") + b"\x08\0\x20\0data" + len(d).to_bytes(4, "little") + d)
    for t, ms, p in (("comp", 6, {}), ("comp", 6, {"threshold": -30, "ratio": 10, "attack": 2, "mix": 70}), ("ott", 6, {}), ("mband", 6.2, {"r1": 6, "r2": 6, "r3": 6}),
                     ("mband", 6.2, {"mode": "ms"}), ("trans", 2, {"attack": 60, "sustain": -10})):
        dev = lambda **k: {"type": t, "id": "d", "p": dict(p, **k)}
        a, b, c = render(albus, dev(), sr, "none"), render(albus, dev(look=ms), sr, "said"), render(albus, dev(look=0), sr, "new")
        name = "%s %s at %d Hz: " % (t, json.dumps(p), sr)
        check(a == b, name + "without the setting it looks ahead %g ms" % ms)
        check(a != c, name + "a new one (0 ms) does not")
        if older: check(a == render(older, dev(), sr, "older"), name + "the same samples as the older engine")
print("%s" % ("PASS" if not bad else "%d FAILED" % bad)); sys.exit(bool(bad))
