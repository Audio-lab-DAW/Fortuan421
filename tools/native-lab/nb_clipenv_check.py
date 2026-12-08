#!/usr/bin/env python3
"""task NB (8 Dec, alengine 1.25, task API's 'NB needs' of 7 Dec): clip envelopes (vol, pan, cut, res) on audio and MIDI clips,
   fades on MIDI clips, as the web engine's clipChain. No "env" = bit for bit as before.
   python3 tools/native-lab/nb_clipenv_check.py build/alengine build/albus workdir"""
import json, os, struct, subprocess, sys
import numpy as np
albus = sys.argv[2]; W = sys.argv[3] if len(sys.argv) > 3 else '/tmp/nb-clipenv'
os.makedirs(W, exist_ok=True)
SR = 48000; FPB = SR // 2   # 120 bpm

def read_wav(p):
    b = open(p, "rb").read(); i, fmt, data = 12, None, None
    while i + 8 <= len(b):
        cid, n = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"fmt ": fmt = struct.unpack("<HHIIHH", b[i + 8:i + 24])
        if cid == b"data": data = b[i + 8:i + 8 + n]
        i += 8 + n + (n & 1)
    tag, ch, sr, _, _, bits = fmt
    a = np.frombuffer(data, "<f4" if tag == 3 or (tag == 0xFFFE and bits == 32) else "<i2").astype(np.float64)
    if tag == 1: a = a / 32768.0
    return a.reshape(-1, ch)

def write_wav(p, x):   # stereo float
    x = np.asarray(x, dtype='<f4'); d = x.tobytes()
    h = b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVE' + b'fmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(d))
    open(p, 'wb').write(h + d)

t = np.arange(SR * 3) / SR; s = 0.5 * np.sin(2 * np.pi * 1000 * t)
clip = os.path.join(W, 'tone.wav'); write_wav(clip, np.stack([s, s], 1))

def render(name, node, frames=SR * 3):
    sc = {"sr": SR, "frames": frames, "quantum": 128, "master": 1.0, "bpm": 120, "nodes": [node], "inputs": {"@master": [{"from": node["id"]}]}}
    p = os.path.join(W, name + '.json'); json.dump(sc, open(p, 'w')); out = os.path.join(W, name + '.wav')
    if os.path.exists(out): os.remove(out)
    q = subprocess.run([albus, p, out], capture_output=True, text=True)
    if q.returncode != 0: raise SystemExit('FAIL albus refused ' + name + ': ' + (q.stderr or q.stdout).strip()[-200:])
    return read_wav(out)

def aud(name, env=None):
    c = {"file": clip, "at": 0, "off": 0, "dur": 2.0, "gain": 1}
    if env is not None: c["env"] = env
    return render(name, {"id": "a", "kind": "audio", "vol": 1.0, "pan": 0, "fx": [], "aclips": [c]})

def mid(name, clips):
    return render(name, {"id": "m", "kind": "midi", "inst": {"preset": "psyb"}, "fx": [], "vol": 1.0, "pan": 0, "clips": clips}, SR * 5)

def notes(n=8): return [{"p": 40, "s": i * 0.5, "l": 0.4, "v": 0.9} for i in range(n)]

bad = False
def ok(cond, msg):
    global bad
    print(('ok   ' if cond else 'FAIL ') + msg); bad |= not cond
rms = lambda x: float(np.sqrt(np.mean(x ** 2)) + 1e-30)
db = lambda a, b: 20 * np.log10(rms(a) / rms(b))

a0 = aud('a0'); ae = aud('ae', {})
ok(rms(a0) > 0.1 and np.max(np.abs(a0 - ae)) == 0, 'an audio clip with an empty "env" equals one without, bit for bit')
av = aud('av', {"vol": [[0, 0.75, 0], [4, 0, 0]]})   # beats 0..4 = the clip's 2 s
w = lambda x, a, b: x[int(a * SR):int(b * SR)]
g_mid = rms(w(av, 0.98, 1.02)) / rms(w(a0, 0.98, 1.02))
ok(rms(w(av, 0, 0.02)) / rms(w(a0, 0, 0.02)) > 0.95, 'volume envelope: full at the start')
ok(abs(g_mid - 0.25) < 0.02, 'volume envelope: half way (drawn 0.375) plays x0.25, (v/0.75)^2 (got %.3f)' % g_mid)
ok(rms(w(av, 1.98, 2.0)) < 0.01 * rms(w(a0, 1.98, 2.0)) + 1e-6, 'volume envelope: silent at its end')
ap = aud('ap', {"pan": [[0, 0, 0]]})
ok(rms(ap[:, 1]) < 1e-6 and abs(rms(ap[:, 0]) / rms(a0[:, 0]) - 2) < 0.02, 'pan envelope hard left: right silent, left = L + R (Web Audio stereo panner)')
apc = aud('apc', {"pan": [[0, 0.5, 0]]})
ok(np.max(np.abs(apc - a0)) < 1e-6, 'pan envelope in the middle changes nothing')
ac = aud('ac', {"cut": [[0, 0, 0]]})
ok(db(w(ac, 0.5, 1.5), w(a0, 0.5, 1.5)) < -40, 'cut envelope at 0 (30 Hz): a 1 kHz tone down %.0f dB' % db(w(ac, 0.5, 1.5), w(a0, 0.5, 1.5)))
ac1 = aud('ac1', {"cut": [[0, 1, 0]]})
ok(abs(db(w(ac1, 0.5, 1.5), w(a0, 0.5, 1.5))) < 0.5, 'cut envelope at 1 (20 kHz): the tone passes (%.2f dB)' % db(w(ac1, 0.5, 1.5), w(a0, 0.5, 1.5)))
ar = aud('ar', {"cut": [[0, 0.5, 0]], "res": [[0, 1, 0]]})   # cutoff ~775 Hz; resonance peak near it
ar0 = aud('ar0', {"cut": [[0, 0.5, 0]]})
ok(np.all(np.isfinite(ar)) and rms(ar) > rms(ar0), 'resonance envelope raises the level near the cutoff')

m0 = mid('m0', [{"s": 0, "l": 4, "off": 0, "notes": notes()}])
me = mid('me', [{"s": 0, "l": 4, "off": 0, "notes": notes(), "env": {}}])
ok(rms(m0) > 1e-3 and np.max(np.abs(m0 - me)) == 0, 'a MIDI clip with an empty "env" equals one without, bit for bit')
mv = mid('mv', [{"s": 0, "l": 4, "off": 0, "notes": notes(), "env": {"vol": [[0, 0, 0]]}}, {"s": 4, "l": 4, "off": 0, "notes": notes()}])
m2 = mid('m2', [{"s": 0, "l": 4, "off": 0, "notes": notes()}, {"s": 4, "l": 4, "off": 0, "notes": notes()}])
ok(rms(w(mv, 0, 1.9)) < 1e-6, 'a MIDI clip with its volume envelope at 0 is silent')
ok(np.max(np.abs(w(mv, 2.0, 4.0) - w(m2, 2.0, 4.0))) < 1e-6 * max(1, rms(m2)) + 1e-7, 'the next clip without an envelope plays as before (the tail hold stops at its start)')
mf = mid('mf', [{"s": 0, "l": 4, "off": 0, "notes": notes(), "fi": 2, "ki": 1}])
ok(rms(w(mf, 0, 0.2)) < 0.4 * rms(w(m0, 0, 0.2)) and abs(db(w(mf, 1.2, 1.9), w(m0, 1.2, 1.9))) < 0.1, 'a MIDI clip fade in: quiet at the start, full after it')
mo = mid('mo', [{"s": 0, "l": 4, "off": 0, "notes": notes(), "fo": 1, "gain": -6}])
ok(abs(db(w(mo, 0.2, 1.4), w(m0, 0.2, 1.4)) + 6) < 0.1 and rms(w(mo, 2.0, 2.5)) < 1e-6, 'a MIDI clip fade out with gain -6 dB: -6 dB before it, silent after the clip')
mg = mid('mg', [{"s": 0, "l": 4, "off": 0, "notes": notes(), "gain": -6}])
ok(np.max(np.abs(mg - m0)) == 0, 'a MIDI clip gain without a fade changes nothing (the web engine applies it with fades only)')
print('nb_clipenv_check: ' + ('FAIL' if bad else 'ok'))
sys.exit(1 if bad else 0)
