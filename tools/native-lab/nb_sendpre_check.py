#!/usr/bin/env python3
"""task NB (8 Dec, alengine 1.24, task API-110's 'NB needs'): pre-fader sends. A send with "pre":true takes the track's sound
   after its devices and utility, before the fader and the pan; a post send (no "pre") is unchanged.
   python3 tools/native-lab/nb_sendpre_check.py build/alengine build/albus workdir"""
import json, os, struct, subprocess, sys
import numpy as np
albus = sys.argv[2]; W = sys.argv[3] if len(sys.argv) > 3 else '/tmp/nb-sendpre'
os.makedirs(W, exist_ok=True)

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

def render(name, vol, pan, send, pre, util=False):
    a = {"id": "a", "kind": "midi", "inst": {"preset": "psyb"}, "fx": [], "vol": vol, "pan": pan,
         "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 40, "s": 0, "l": 0.5, "v": 0.9}]}]}
    if util: a["trim"] = -6.0
    c = {"from": "a", "send": send}
    if pre is not None: c["pre"] = pre
    sc = {"sr": 48000, "frames": 24000, "quantum": 128, "master": 1.0, "bpm": 120,
          "nodes": [a, {"id": "r", "kind": "return", "vol": 1.0, "pan": 0, "fx": []}],
          "inputs": {"@master": [{"from": "r"}], "r": [c]}}
    p = os.path.join(W, name + '.json'); json.dump(sc, open(p, 'w')); out = os.path.join(W, name + '.wav')
    if os.path.exists(out): os.remove(out)
    q = subprocess.run([albus, p, out], capture_output=True, text=True)
    if q.returncode != 0: raise SystemExit('FAIL albus refused ' + name + ': ' + (q.stderr or q.stdout).strip()[-200:])
    return read_wav(out)

bad = False
def ok(cond, msg):
    global bad
    print(('ok   ' if cond else 'FAIL ') + msg); bad |= not cond

rms = lambda x: float(np.sqrt(np.mean(x ** 2)) + 1e-30)
post1 = render('post1', 1.0, 0, 0.5, None); pre1 = render('pre1', 1.0, 0, 0.5, True)
ok(rms(post1) > 1e-3, 'the post send carries sound (rms %.4f)' % rms(post1))
post0 = render('post0', 0.0, 0, 0.5, None); pre0 = render('pre0', 0.0, 0, 0.5, True)
ok(rms(post0) < 1e-7, 'a post send with the fader at 0 is silent (rms %.2e)' % rms(post0))
ok(rms(pre0) > 1e-3 and np.max(np.abs(pre0 - pre1)) < 1e-6, 'a pre send ignores the fader: fader 0 == fader 1 (max diff %.2e)' % np.max(np.abs(pre0 - pre1)))
prq = render('prq', 0.25, 0, 0.5, True)
ok(np.max(np.abs(prq - pre1)) < 1e-6, 'a pre send at fader 0.25 == fader 1')
pol = render('pol', 1.0, -1.0, 0.5, None); prl = render('prl', 1.0, -1.0, 0.5, True)
ok(rms(pol[:, 1]) < 1e-6 * max(1, rms(pol[:, 0])) and rms(pol[:, 0]) > 1e-3, 'a post send follows the pan (hard left: right channel %.2e)' % rms(pol[:, 1]))
ok(np.max(np.abs(prl - pre1)) < 1e-6 and rms(prl[:, 1]) > 1e-3, 'a pre send ignores the pan (hard left: right %.4f)' % rms(prl[:, 1]))
pst = render('pst', 1.0, 0, 0.0, True)
ok(rms(pst) < 1e-7, 'a pre send at level 0 (a muted track: the page sends 0) is silent')
put = render('put', 0.0, 0, 0.5, True, util=True)
g = rms(put) / rms(pre1)
ok(abs(g - 10 ** (-6 / 20)) < 0.01, 'a pre send is after the track utility: trim -6 dB gives x%.3f' % g)
pf = render('pfalse', 1.0, 0, 0.5, False)
ok(np.max(np.abs(pf - post1)) == 0, '"pre":false equals no "pre" bit for bit')
print('nb_sendpre_check: ' + ('FAIL' if bad else 'ok'))
sys.exit(1 if bad else 0)
