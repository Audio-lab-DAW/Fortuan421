#!/usr/bin/env python3
"""Task ASG2 (alengine 1.43): the Transient Shaper ('trans') and the Resonance Suppressor ('reson') take lane K's sidechain key (f.p.sc).
   python3 tools/native-lab/asg2_key_check.py path/to/albus [path/to/old_albus] [workdir]
   1. No key = unchanged: with an older albus given, the same scenes without f.p.sc render byte for byte the same as before.
   2. A key changes the sound and only through the detector: the bass under a kick key gets quieter around the kick's hits
      (Transient Shaper, negative Attack) and quieter overall (Resonance Suppressor keyed by the kick).
   3. A key naming a missing track plays as no key (lenient load is the app's; albus is strict, so that case is not run here)."""
import os, subprocess, sys, json, struct, math
albus = sys.argv[1]; old = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('/tmp/asg2') else None
W = sys.argv[-1] if len(sys.argv) > 2 and sys.argv[-1].startswith('/tmp/asg2') else '/tmp/asg2-key'
os.makedirs(W, exist_ok=True)
res = []
def check(ok, what, extra=''):
    res.append(bool(ok)); print(('ok   ' if ok else 'FAIL ') + what + ('  ' + str(extra) if extra != '' else ''), flush=True)
def wav(p):
    b = open(p, 'rb').read(); i = b.index(b'data') + 8; fmt = b.index(b'fmt ') + 8
    ch, = struct.unpack('<H', b[fmt + 2:fmt + 4]); bits, = struct.unpack('<H', b[fmt + 14:fmt + 16]); af, = struct.unpack('<H', b[fmt:fmt + 2])
    d = b[i:]
    if af == 3 or bits == 32: x = struct.unpack('<%df' % (len(d) // 4), d[:len(d) // 4 * 4])
    else: x = [v / 32768 for v in struct.unpack('<%dh' % (len(d) // 2), d[:len(d) // 2 * 2])]
    return x[0::ch]
def scene(fx):
    kick = {"id": "k", "kind": "midi", "inst": {"preset": "kick"}, "fx": [], "vol": 0.8, "pan": 0,
            "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 36, "s": b, "l": 0.25, "v": 1} for b in range(4)]}]}
    bass = {"id": "b", "kind": "midi", "inst": {"preset": "pad"}, "fx": fx, "vol": 0.8, "pan": 0,
            "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 45, "s": 0, "l": 4, "v": 0.9}]}]}
    return {"sr": 48000, "frames": 96000, "quantum": 512, "master": 0.8, "bpm": 120, "nodes": [kick, bass],
            "inputs": {"@master": [{"from": "b"}]}}
def render(exe, fx, name):
    p = os.path.join(W, name + '.json'); o = os.path.join(W, name + '.wav'); json.dump(scene(fx), open(p, 'w'))
    if os.path.exists(o): os.remove(o)
    r = subprocess.run([exe, p, o], capture_output=True, text=True)
    if r.returncode != 0 or not os.path.exists(o): print((r.stderr or r.stdout)[-400:]); return None
    return o
TR = {"attack": -80, "sustain": 0, "speed": 1, "sens": 50, "atime": 12, "rtime": 140, "look": 2, "mix": 100, "out": 0}
RS = {"depth": 80, "sel": 1, "sharp": 8, "lo": 80, "hi": 12000, "att": 10, "rel": 120, "max": 18, "mode": "hard"}
cases = {'trans': {"type": "trans", "id": "t1", "on": True, "p": TR}, 'reson': {"type": "reson", "id": "r1", "on": True, "p": RS}}
for nm, f in cases.items():
    a = render(albus, [f], nm + '-nokey')
    check(a is not None, nm + ': renders without a key')
    if old:
        b = render(old, [f], nm + '-nokey-old')
        check(a and b and open(a, 'rb').read() == open(b, 'rb').read(), nm + ': no key = byte for byte as before (old albus)')
    fk = json.loads(json.dumps(f)); fk["p"]["sc"] = {"src": "k", "tap": "fx"}
    k = render(albus, [fk], nm + '-key')
    check(k is not None, nm + ': renders with a kick key')
    if a and k:
        x, y = wav(a), wav(k)
        def rms(v, i0, i1): return math.sqrt(sum(t * t for t in v[i0:i1]) / max(1, i1 - i0))
        if nm == 'trans':
            d = min(20 * math.log10((sum(rms(y, h * 24000 + j * 96, h * 24000 + j * 96 + 192) for h in range(1, 4)) + 1e-12) /
                                     (sum(rms(x, h * 24000 + j * 96, h * 24000 + j * 96 + 192) for h in range(1, 4)) + 1e-12)) for j in range(60))
            check(d <= -3, 'trans: the kick key ducks the bass around each hit (deepest 4 ms, dB)', round(d, 2))
            late = 20 * math.log10(rms(y, 36000, 46000) / rms(x, 36000, 46000))
            check(abs(late) <= 1, 'trans: between the hits the bass is as before (dB)', round(late, 2))
        else:
            d = 20 * math.log10(rms(y, 24000, 96000) / rms(x, 24000, 96000))
            check(abs(d) > .05, 'reson: the kick key changes the bass against no key (dB)', round(d, 3))
            z = render(albus, [], 'dry')
            if z:
                v = wav(z); e = 20 * math.log10(rms(y, 24000, 96000) / rms(v, 24000, 96000))
                check(e < -.3, 'reson: keyed by the kick, the bass is quieter than with no device (it only takes away, dB)', round(e, 2))
print('asg2_key_check: %s %d/%d' % ('PASS' if all(res) else 'FAIL', sum(res), len(res)))
sys.exit(0 if all(res) else 1)
