"""The slide on the pads (note.nex.pt, node "slide") and the glide in steps of the key (inst "gkey") in 421Thalamus.

    python3 tools/native-lab/np_padslide_check.py build/albus [old-albus]

For every instrument of the app and the dial native/app/devices/main_dials.inc gives it: a finger that stays in the middle of its
pad, and a note without a slide, sound bit for bit like before; the bottom and the top of the pad differ while the note is held;
a second, plain note under it is untouched; sliding makes no click louder than turning the dial would. For the instruments with a
Glide: with "gkey" off nothing changes, on the pitch stands on notes of the key on its way. old-albus: a build from before; every
instrument's fresh sound must be the same file."""
import json, math, os, re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
albus, old = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None
out, SR, BPM = tempfile.mkdtemp(), 48000, 120
FPB = SR * 60 // BPM
fails = 0
def check(ok, what):
    global fails
    fails += not ok
    print(("ok   " if ok else "FAIL ") + what, flush=True)

def render(name, inst, notes, extra={}, beats=4.5, exe=albus, song={}):
    node = {"id": "t", "kind": "midi", "inst": inst, "clips": [{"s": 0, "l": 4, "off": 0, "notes": notes}], "vol": .5, "pan": 0, "fx": [], **extra}
    sc = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": int(beats * FPB), "master": .8, "masterFx": [], "nodes": [node], "inputs": {"@master": [{"from": "t"}]}, **song}
    sp, w = f"{out}/{name}.json", f"{out}/{name}.wav"
    json.dump(sc, open(sp, "w"))
    r = subprocess.run([exe, sp, w], capture_output=True, text=True)
    if r.returncode: raise RuntimeError(name + ": " + (r.stderr or r.stdout)[-300:])
    b = open(w, "rb").read()
    i, ch, data = 12, 2, b""
    while i < len(b):
        cid, n = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"fmt ": ch = struct.unpack("<H", b[i + 10:i + 12])[0]
        if cid == b"data": data = b[i + 8:i + 8 + n]
        i += 8 + n + (n & 1)
    os.remove(w)
    return np.frombuffer(data, dtype="<f4").reshape(-1, ch).astype(np.float64)

def note(p, s=0, l=3, pt=None): return {"p": p, "s": s, "l": l, "v": .8, **({"nex": {"pt": pt}} if pt else {})}
def bands(x):   # the level in third-octave bands, dB
    S = np.abs(np.fft.rfft(x[:, 0] * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return np.array([10 * math.log10(S[(f >= a) & (f < a * 2 ** (1 / 3))].sum() + 1e-7) for a in 40 * 2 ** (np.arange(27) / 3)])

cat = {d["type"]: d for d in json.load(open(f"{ROOT}/native/app/devices/catalog.json"))["inst"]}
pre = json.load(open(f"{ROOT}/native/app/devices/inst_presets.json"))
slide = dict(re.findall(r'inst\("(\w+)", "\w+", "\w+", "(\w+)"\)', open(f"{ROOT}/native/app/devices/main_dials.inc").read()))

def one(t):
    r = []
    inst = {**pre.get(t, {}).get("new", {}), "preset": t}
    s = next(p["s"] for p in cat[t]["p"] if p["k"] == slide[t])
    sl = {"slide": {"k": slide[t], "a": 1, "lo": s[0], "hi": s[1], **({"log": True} if len(s) > 4 and s[4] else {})}}
    plain = render(t + "-plain", inst, [note(57)])
    r.append((np.array_equal(plain, render(t + "-node", inst, [note(57)], sl)), "a dial to slide, nobody slides: the same to the bit"))
    if old: r.append((np.array_equal(plain, render(t + "-old", inst, [note(57)], exe=old)), "the same to the bit as the engine before"))
    mid = render(t + "-mid", inst, [note(57, pt=[[0, .5], [1, .5]])], sl)
    alone = render(t + "-lane", inst, [note(57, pt=[[0, .5], [1, .5]])])
    r.append((np.array_equal(mid, alone), "a finger in the middle: the dial as it is, to the bit"))
    held = slice(0, 3 * FPB)   # (a drum is over before a hand would move)
    lo, hi = (render(t + k, inst, [note(57, pt=[[0, v], [1, v]])], sl) for k, v in (("-lo", 0), ("-hi", 1)))
    d = float(np.sqrt(np.mean((bands(lo[held]) - bands(hi[held])) ** 2)))
    r.append((d > .5, f"bottom and top of the pad differ, {d:.1f} dB"))
    # the finger lands in the middle and moves while the note is held
    mv = render(t + "-move", inst, [note(57, pt=[[0, .5], [.01, .5], [.05, 1], [.5, 1], [.6, 0], [1, 0]])], sl)
    d = float(np.sqrt(np.mean((bands(mv[held]) - bands(mid[held])) ** 2)))
    r.append((d > .15, f"moving on a held note is heard, {d:.1f} dB"))
    top = max(float(np.abs(np.diff(x[held], axis=0)).max()) for x in [lo, mid, hi] + [render(f"{t}-at{v}", inst, [note(57, pt=[[0, v], [1, v]])], sl) for v in (.1, .2, .3, .4, .6, .7, .8, .9)])
    step = float(np.abs(np.diff(mv[held], axis=0)).max())
    r.append((np.isfinite(mv).all() and step < top * 1.6 + 1e-3, f"moving makes no click ({step:.3f}, standing {top:.3f})"))
    return t, r

# ---- the glide: from C up an octave, both keys held in turn; the key is C major
GLIDE = {"acid": dict(slide=.3, res=0, env=0, cut=3000), "sbass": dict(gl=.6, gm="a", drv=0), "venom": dict(gl=.6, mono=1), "rmat": dict(glide=600, voices=1), "fila": dict(glide=600, voices=1),
         "mlth": dict(glide=600, vmode="Mono"), "topo": dict(glide=600, vmode="Mono"), "acen": dict(glide=600, mono=1, shot=0, mode="Hover"), "quasar": dict(glide=600, voices=1), "cortex": dict(glide=500, voices=1),
         "bfly": dict(glide=.8, play="mono"), "thrt": dict(glide=.8, play="mono"), "vxsyn": dict(glide=400)}
MAJOR = sum(1 << k for k in (0, 2, 4, 5, 7, 9, 11))
def pitches(x):   # a note number every 10 ms, None where nothing repeats
    x = x[:, 0]; w = int(.03 * SR); a0, a1 = SR // 1100, SR // 55; o = []
    for c in range(0, len(x) - w - a1 - 2, SR // 100):
        s = x[c:c + w + a1 + 1]
        n = 1 << (len(s) + w).bit_length()
        r = np.fft.irfft(np.fft.rfft(s, n) * np.conj(np.fft.rfft(s[:w], n)), n)[:a1 + 1]
        e = np.concatenate([[0], np.cumsum(s * s)]); e = e[w:w + a1 + 1] - e[:a1 + 1]
        q = r / np.sqrt(np.maximum(e * e[0], 1e-18)); top = q[a0:].max()
        if top < .9: o.append(None); continue
        k = next(i for i in range(a0, a1) if q[i] > top * .97 and q[i] >= q[i - 1] and q[i] >= q[i + 1]) if any(q[i] > top * .97 and q[i] >= q[i - 1] and q[i] >= q[i + 1] for i in range(a0, a1)) else None
        if k is None: o.append(None); continue
        d = q[k - 1] - 2 * q[k] + q[k + 1]; k += .5 * (q[k - 1] - q[k + 1]) / d if d else 0
        o.append(69 + 12 * math.log2(SR / k / 440))
    return o
def offkey(ps):   # how much of the way is more than a quarter tone's half away from every note of the key
    v = [p for p in ps if p is not None]
    return (sum(all(abs((p - k + 6) % 12 - 6) > .3 for k in (0, 2, 4, 5, 7, 9, 11)) for p in v) / len(v) if v else 0), len(v)

def two(t):
    r = []
    inst = {**pre.get(t, {}).get("new", {}), "preset": t, **GLIDE[t]}
    notes = [note(48, 0, 1.05), note(60, 1, 2.5)]
    free = render(t + "-free", inst, notes)
    r.append((np.array_equal(free, render(t + "-off", {**inst, "kp": MAJOR, "kr": 0}, notes)), "in key switched off: the same to the bit"))
    on = render(t + "-key", {**inst, "gkey": 1, "kp": MAJOR, "kr": 0}, notes)
    way = slice(FPB, 2 * FPB)
    a, na = offkey(pitches(free[way])); b, nb = offkey(pitches(on[way]))
    r.append((np.isfinite(on).all() and not np.array_equal(free, on), "in key: it sounds different"))
    if na > 25 and a > .15: r.append((b < a * .55, f"between the notes of the key {a * 100:.0f} % of the way before, {b * 100:.0f} % in key"))
    else: r.append((True, f"(no pitch to read from it: {na} readings, {a * 100:.0f} %)"))
    step = float(np.abs(np.diff(on[way], axis=0)).max()); was = float(np.abs(np.diff(free[way], axis=0)).max())
    r.append((step < was * 1.6 + 1e-3, f"the steps make no click ({step:.3f}, the slide {was:.3f})"))
    return t, r

want = [t for t in slide if t != "grid" and (len(sys.argv) < 4 or t in sys.argv[3:])]
with ThreadPoolExecutor(os.cpu_count()) as ex:
    for t, r in ex.map(one, want):
        for ok, what in r: check(ok, f"{t} ({slide[t]}): {what}")
    for t, r in ex.map(two, [t for t in GLIDE if len(sys.argv) < 4 or t in sys.argv[3:]]):
        for ok, what in r: check(ok, f"{t} glide: {what}")
print("%d failed" % fails)
sys.exit(1 if fails else 0)
