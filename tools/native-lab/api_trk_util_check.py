#!/usr/bin/env python3
"""Task API-110 engine side: the page now sends a track's Trim, Width and Phase as a 'util' device after the track's devices
   ({"type":"util","p":{"gain":dB,"width":0..400,"phl":bool,"phr":bool}}). This renders one instrument track with albus (the same
   scene_load and devices as alengine) and checks: a util at 0 dB equals no util; util -6 dB = the engine's own n.trim -6
   and 0.501 x the plain sound; Phase gives minus the plain sound; Width 0 gives L == R.
   python3 tools/native-lab/api_trk_util_check.py path/to/albus [workdir]"""
import json, os, struct, subprocess, sys
albus = sys.argv[1]; W = sys.argv[2] if len(sys.argv) > 2 else '/tmp/api-trk-util'
os.makedirs(W, exist_ok=True)
def wav(p):
    b = open(p, 'rb').read(); i = 12; fmt = None; data = None
    while i < len(b) - 8:
        cid, sz = b[i:i + 4], struct.unpack('<I', b[i + 4:i + 8])[0]
        if cid == b'fmt ': fmt = struct.unpack('<HHIIHH', b[i + 8:i + 24])
        if cid == b'data': data = b[i + 8:i + 8 + sz]
        i += 8 + sz + (sz & 1)
    tag, ch, sr, _, _, bits = fmt
    if tag in (3, 65534) and bits == 32: s = struct.unpack('<%df' % (len(data) // 4), data)
    elif bits == 16: s = [x / 32768 for x in struct.unpack('<%dh' % (len(data) // 2), data)]
    elif bits == 24: s = [int.from_bytes(data[k:k + 3], 'little', signed=True) / 8388608 for k in range(0, len(data), 3)]
    else: s = [x / 2147483648 for x in struct.unpack('<%di' % (len(data) // 4), data)]
    return s[0::ch], s[1::ch] if ch > 1 else s[0::ch]
def render(fx=None, extra=None):
    n = {"id": "a", "kind": "midi", "inst": {"preset": "psyb"}, "fx": fx or [], "vol": 0.8, "pan": 0.4,
         "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 40, "s": 0, "l": 0.5, "v": 0.9}, {"p": 47, "s": 1, "l": 0.5, "v": 0.7}]}]}
    n.update(extra or {})
    sc = {"sr": 48000, "frames": 48000, "quantum": 128, "master": 0.8, "bpm": 120, "nodes": [n], "inputs": {"@master": [{"from": "a"}]}}
    p = os.path.join(W, 'scene.json'); o = os.path.join(W, 'out.wav'); json.dump(sc, open(p, 'w'))
    if os.path.exists(o): os.remove(o)
    r = subprocess.run([albus, p, o], capture_output=True, text=True)
    if r.returncode or not os.path.exists(o): print('FAIL albus: ' + (r.stderr or r.stdout).strip()[-300:]); sys.exit(1)
    return wav(o)
bad = [0]
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ('   ' + str(d) if d != '' else '')); bad[0] += not c
U = lambda **k: [{"type": "util", "id": "apiTrka", "p": dict({"gain": 0, "width": 100, "phl": False, "phr": False}, **k)}]
L0, R0 = render(); pk = max(max(map(abs, L0)), max(map(abs, R0)))
ok(pk > 0.01, 'the plain track makes sound', round(pk, 4))
diff = lambda A, B: max(max(abs(a - b) for a, b in zip(A[0], B[0])), max(abs(a - b) for a, b in zip(A[1], B[1])))
ok(diff(render(U()), (L0, R0)) < 1e-6, 'a util at 0 dB, width 100, no phase = no util', diff(render(U()), (L0, R0)))
T = render(U(gain=-6)); E = render(extra={"trim": -6})
ok(diff(T, E) < 1e-6, "util -6 dB = the engine's own n.trim -6", diff(T, E))
g = 10 ** (-6 / 20); ok(diff(T, ([x * g for x in L0], [x * g for x in R0])) < 1e-4, 'util -6 dB = 0.501 x the plain sound')
P = render(U(phl=True, phr=True)); ok(diff(P, ([-x for x in L0], [-x for x in R0])) < 1e-6, 'Phase: minus the plain sound')
M = render(U(width=0), {"pan": 0}); ok(max(abs(a - b) for a, b in zip(*M)) < 1e-6 and max(map(abs, M[0])) > 0.005, 'Width 0 (Mono): left = right (pan centred), still sound')
print('%d failed' % bad[0]); sys.exit(1 if bad[0] else 0)
