#!/usr/bin/env python3
"""Filament, Resonant Matter and Lattice as effects (native/engine/core/dev_fila.h, dev_latt.h), rendered by albus: they ring at their
Note, follow another track's notes, leave the dry sound in stereo and ring out to their end. The devices carry the two marks the app
gives every new one ("kv": 1, "sd": 1); a Filament without them is checked in fila_fx_check.py. "Song key" is written into the
note by the scene (native/model/scene.h bodyKey) and checked by the app's devices_test. Standard library only.
  python3 tools/native-lab/body_fx_check.py build/albus [outdir]
"""
import array, cmath, json, math, os, struct, subprocess, sys

ALBUS = sys.argv[1] if len(sys.argv) > 1 else 'build/albus'
OUT = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'out/body-fx')
SR = 48000
MARKS = {'kv': 1, 'sd': 1, 'mode': 'Effect', 'exc': 'Audio', 'ksrc': 'Fixed', 'ksrcT': ''}
FILA = {**MARKS, 'body': 'String', 'bodyr': 'None', 'bright': 60, 'knote': 'C3', 'len': 'Real', 'loss': 4, 'mix': 100, 'noise': -90, 'pick': 20,
        'strike': 23, 'symp': -90, 'syset': 'Fifths', 'glide': 0, 'tune': 0, 'fine': 0, 'lv': 0, 'pwid': 50, 'stiff': 0, 'nonlin': 0}
RMAT = {**MARKS, 'shape': 'Tube', 'modes': 16, 'size': 1, 'mat': 50, 'damp': 4, 'bright': 45, 'strike': 36, 'pick': 50, 'knote': 'C3', 'mix': 100,
        'noise': -90, 'glide': 0, 'tune': 0, 'fine': 0, 'lv': 0, 'pwid': 50, 'inh': 0, 'bloom': 0, 'mute': 0}
LATT = {**MARKS, 'grid': '12x12', 'gshape': 'Square', 'edge': 'Fixed', 'rtype': 'Snare wires', 'hifi': 'Off', 'tens': 50, 'stiff': 0, 'loss': 3,
        'hiloss': 40, 'rattle': 0, 'gap': 30, 'px': 70, 'py': 60, 'pwid': 50, 'knote': 'C4', 'mix': 100, 'gain': 0}
KINDS = {'fila': FILA, 'rmat': RMAT, 'latt': LATT}

def clicks(sec, every=0):   # two noise clicks a second (or one at the start), the right channel turned over and quieter
    n = int(SR * sec); x = array.array('f', bytes(8 * n)); seed = 3
    for t in range(0, n, int(every * SR)) if every else [0]:
        for k in range(min(480, n - t)):
            seed = (seed * 1103515245 + 12345) & 0x7fffffff
            s = 0.7 * (seed / 0x3fffffff - 1) * math.exp(-k / 90); x[2 * (t + k)] = s; x[2 * (t + k) + 1] = -0.4 * s if k % 2 else 0.5 * s
    return x

def render(name, kind, p, x, notes=None):
    f = os.path.join(OUT, name.replace(' ', '_')); b = x.tobytes(); n = len(x) // 2
    with open(f + '.in.wav', 'wb') as w:
        w.write(b'RIFF' + struct.pack('<I', 36 + len(b)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(b)) + b)
    nodes = [{'id': 'a', 'kind': 'audio', 'vol': 1, 'pan': 0, 'fx': [{'id': 'f', 'type': kind, 'p': p}] if p else [],
              'aclips': [{'file': f + '.in.wav', 'at': 0, 'off': 0, 'dur': n / SR, 'gain': 1}]}]
    ins = [{'from': 'a'}]
    if notes:   # a track that is played and not heard
        nodes.append({'id': 'k', 'kind': 'midi', 'vol': 1, 'pan': 0, 'fx': [], 'inst': {'preset': 'fm6'}, 'clips': [{'s': 0, 'l': 64, 'notes': notes}]})
    s = {'sr': SR, 'quantum': 128, 'bpm': 120, 'frames': n, 'master': 1, 'masterFx': [], 'inputs': {'@master': ins}, 'nodes': nodes}
    json.dump(s, open(f + '.json', 'w'))
    r = subprocess.run([ALBUS, f + '.json', f + '.wav'], capture_output=True, text=True)
    if r.returncode: sys.exit('albus: ' + r.stderr[-300:])
    d = open(f + '.wav', 'rb').read(); a = array.array('f'); a.frombytes(d[d.index(b'data') + 8:][:8 * n]); return a

def level(a, t0, t1):
    s = [a[2 * i] ** 2 + a[2 * i + 1] ** 2 for i in range(int(t0 * SR), int(t1 * SR))]; return 10 * math.log10(sum(s) / len(s) / 2 + 1e-20)

def at_note(a, t0, hz):   # how far the strongest tone beside this note's lies under it, half an octave to either side
    n = 16384; i0 = int(t0 * SR); w = [0.5 - 0.5 * math.cos(2 * math.pi * i / n) for i in range(n)]
    def mag(f): return abs(sum(w[i] * (a[2 * (i0 + i)] + a[2 * (i0 + i) + 1]) * cmath.exp(-2j * math.pi * f * i / SR) for i in range(0, n, 4)))
    here = max(mag(hz * 2 ** (c / 1200)) for c in (-20, -10, 0, 10, 20)); others = max(mag(hz * 2 ** (c / 12)) for c in (-6, -5, -4, -3, 3, 4, 5, 6))
    return 20 * math.log10(here / max(others, 1e-12))

HZ = lambda m: 440 * 2 ** ((m - 69) / 12)
NOTE = {'fila': {'C3': 60, 'A2': 57}, 'rmat': {'C3': 60, 'A2': 57}, 'latt': {'C4': 60, 'A3': 57}}   # the engines' own names for these notes

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True); bad = 0
    def check(ok, text):
        global bad
        bad += not ok; print('ok  ' if ok else 'FAIL', text)
    for kind, P in KINDS.items():
        x = clicks(2, 0.5)
        for name, midi in NOTE[kind].items():
            d = at_note(render('%s %s' % (kind, name), kind, {**P, 'knote': name}, x), 0.7, HZ(midi)); check(d > 12, '%s rings at its Note %s: %.0f dB over the tones beside it' % (kind, name, d))
        notes = [{'p': 64, 's': 0, 'l': 2, 'v': 0.8}, {'p': 55, 's': 2, 'l': 2, 'v': 0.8}]
        a = render(kind + ' follows', kind, {**P, 'ksrc': 'MIDI track', 'ksrcT': 'k'}, clicks(2, 0.25), notes)
        d, e = at_note(a, 0.55, HZ(64)), at_note(a, 1.6, HZ(55)); check(d > 10 and e > 10, '%s follows another track, E then G: %.0f and %.0f dB' % (kind, d, e))
        a, b = render(kind + ' dry', kind, None, x), render(kind + ' mix 0', kind, {**P, 'mix': 0}, x)
        er = max(abs(u - v) for u, v in zip(a, b)); check(er < 1e-6, '%s at Mix 0 is the sound itself, left and right (%.1e)' % (kind, er))
        long = {'fila': {'loss': 12}, 'rmat': {'damp': 12}, 'latt': {'loss': 9}}[kind]
        a = render(kind + ' rings out', kind, {**P, **long}, clicks(6)); u, v = level(a, 2.6, 2.9), level(a, 3.4, 3.7)
        check(v > -90 and u - v < 15, '%s rings on after 3 s of silence: %.0f dB at 2.7 s, %.0f dB at 3.5 s' % (kind, u, v))
        if kind != 'latt':
            a = render(kind + ' noise', kind, {**P, 'noise': -10, **{'fila': {'loss': 0.5}, 'rmat': {'damp': 0.5}}[kind]}, clicks(5)); u, v = level(a, 0.2, 0.4), level(a, 4.5, 4.9)
            check(u > -60 and v < -100, '%s: its Noise stops with the sound: %.0f dB, then %.0f dB' % (kind, u, v))
        check(all(map(math.isfinite, a)), kind + ': every sample is a number')
    print('PASS' if not bad else 'FAIL: %d' % bad); sys.exit(1 if bad else 0)
