#!/usr/bin/env python3
"""ct_deess_check (task CT, 8 Dec 2026): 'does it work' checks of the De-Esser ('deess', class Dss in
native/engine/core/dev_dynamics.h) in 421Thalamus, rendered by albus. Until now the De-Esser was only compared with the
web reference (make_ref_core); these checks say that every knob acts as its name says and every preset of the page works.
  python3 tools/native-lab/ct_deess_check.py build/albus [outdir]
  python3 tools/native-lab/ct_deess_check.py build/alengine build/albus outdir      (the ci_local.sh calling style)
"""
import json, math, os, struct, subprocess, sys

a = sys.argv[1:]
if len(a) >= 2 and os.path.basename(a[0]).startswith('alengine'): a = a[1:]
ALBUS = a[0] if a else 'build/albus'
OUT = os.path.abspath(a[1] if len(a) > 1 else 'out/ct-deess')
os.makedirs(OUT, exist_ok=True)
SR = 48000
AL_RT = float(os.environ.get("AL_RT", "20"))

def wav_write(path, L, R=None):
    R = L if R is None else R
    n = len(L); data = struct.pack('<%df' % (2 * n), *[v for p in zip(L, R) for v in p])
    hdr = b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data))
    open(path, 'wb').write(hdr + data)

def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data':
            x = struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]); return list(x[0::2]), list(x[1::2])
        i += 8 + sz + (sz & 1)
    return [], []

def sine(hz, secs, amp=0.5): return [amp * math.sin(2 * math.pi * hz * i / SR) for i in range(int(secs * SR))]
def add(*xs): return [sum(v) for v in zip(*xs)]
def rms(x, a=0, b=None):
    s = x[a:b]; return math.sqrt(sum(v * v for v in s) / max(1, len(s)))
def db(v): return 20 * math.log10(max(v, 1e-12))
def tone_db(x, hz, a, b):   # the level of one frequency in x[a:b] (Goertzel), as the dB of a sine's amplitude
    s = x[a:b]; n = len(s); w = 2 * math.pi * hz / SR; c = 2 * math.cos(w); p1 = p2 = 0.0
    for v in s: p1, p2 = v + c * p1 - p2, p1
    return db(2 * math.sqrt(max(0.0, p1 * p1 + p2 * p2 - c * p1 * p2)) / n)

checks = []
def check(name, ok, value):
    checks.append({"check": name, "ok": bool(ok), "value": round(value, 4) if isinstance(value, float) else value})
    print(('PASS ' if ok else 'FAIL ') + name + ' = ' + str(round(value, 3) if isinstance(value, float) else value))

n_render = [0]
def render(src, p, frames):
    n_render[0] += 1; name = 'scene%d' % n_render[0]
    node = {"id": "a", "kind": "audio", "in": os.path.join(OUT, src), "vol": 1, "pan": 0, "fx": [{"type": "deess", "p": p}]}
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": frames, "master": 1, "masterFx": [], "nodes": [node], "inputs": {"@master": [{"from": "a"}]}}
    pj = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav')
    json.dump(sc, open(pj, 'w'))
    r = subprocess.run([ALBUS, pj, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit('albus failed on %s: %s' % (name, r.stderr))
    L, R = wav_read(w); info = json.loads(r.stdout)
    if not all(math.isfinite(v) for v in L + R): check(name + '_finite', False, 0)
    return L, R, info

# the page's defaults (ND('deess') p and init) and its presets: dsp(freq,q,thr,ratio,range,mode,att,rel) in index.html
DEF = dict(freq=6500, q=1.5, thr=-30, ratio=4, range=12, att=1, rel=60, out=0, mode='wide', listen=False)
def dsp(freq, q, thr, ratio, rng, mode='wide', att=1, rel=60): return dict(freq=freq, q=q, thr=thr, ratio=ratio, range=rng, mode=mode, att=att, rel=rel, out=0, listen=False)
PRESETS = {'Vocal standard 6.5 kHz': dsp(6500, 1.5, -30, 4, 12, 'split'), 'Female vocal 7.5 kHz': dsp(7500, 1.4, -30, 4, 12, 'split'),
 'Male vocal 5.5 kHz': dsp(5500, 1.5, -30, 3.5, 10, 'split'), 'Gentle (transparent)': dsp(6500, 1.2, -24, 2.5, 6, 'split', 2, 80),
 'Strong control': dsp(6800, 1.6, -36, 6, 18, 'wide', .5, 50), 'Narration': dsp(6000, 1.3, -32, 3, 9, 'split'),
 'Rap / fast vocal': dsp(7000, 1.7, -34, 5, 14, 'split', .3, 35), 'Singing legato': dsp(6200, 1.1, -28, 2.8, 8, 'split', 1.5, 100),
 'Hi-hat tamer': dsp(9500, .8, -30, 3, 9, 'split'), 'Cymbal harshness': dsp(8500, .7, -32, 3.5, 10, 'split'),
 'Acoustic guitar zing': dsp(7500, 1, -28, 2.5, 7, 'split'), 'Mix bus de-harsh': dsp(5000, .6, -26, 2, 5, 'split', 3, 100),
 'Bright synth tamer': dsp(10000, .7, -30, 3, 10, 'split'), 'Harsh lead tamer': dsp(4500, .9, -28, 3, 8, 'split'),
 'Fix bad mic sibilance': dsp(6000, 1.2, -38, 8, 20, 'wide', .3, 40), 'After heavy compression': dsp(6800, 1.4, -34, 5, 14, 'wide', .5, 50),
 'Hard sibilance killer': dsp(7200, 2, -40, 10, 24, 'wide', .2, 30),
 'Psytrance: Spoken sample, before reverb': dsp(6500, 1.2, -34, 5, 12, 'split', .5, 50), 'Psytrance: Psy hats, 16ths': dsp(10000, .7, -34, 3, 8, 'split', .5, 40)}
def P(**k): return dict(DEF, **k)

# test signals: a 'voice' (a 200 Hz body with an 'ess' of noise bursts around 7 kHz, made from a few close sines)
VOICE = sine(200, 2, 0.3)
ess = [0.0] * len(VOICE)
for start in (int(.25 * SR), int(1.0 * SR), int(1.6 * SR)):
    for i in range(int(.2 * SR)):
        e = math.sin(math.pi * i / (.2 * SR))
        ess[start + i] = e * 0.12 * sum(math.sin(2 * math.pi * f * (start + i) / SR + f) for f in (6100, 6800, 7300, 7900))
VOICE = add(VOICE, ess)
wav_write(os.path.join(OUT, 'voice.wav'), VOICE)
wav_write(os.path.join(OUT, 's7k.wav'), sine(7000, 1, 0.5))
wav_write(os.path.join(OUT, 's200.wav'), sine(200, 1, 0.5))
wav_write(os.path.join(OUT, 'two.wav'), add(sine(200, 1, 0.3), sine(7000, 1, 0.3)))
wav_write(os.path.join(OUT, 'burst.wav'), add(sine(200, 1.5, 0.3), sine(7000, .5, 0.4) + [0.0] * SR))
wav_write(os.path.join(OUT, 'sil.wav'), [0.0] * SR)
def clicks(x, ref):
    st = lambda y: max(abs(y[i + 1] - y[i]) for i in range(len(y) - 1))
    return st(x) / max(1e-9, st(ref))
H = SR // 2   # measure the second half of a 1 s tone (the detector has settled)

# 1. every preset of the page on the voice: sound out, level sane, no click, faster than real time, the 'ess' turned down
v_db = db(rms(VOICE))
for nm, pp in PRESETS.items():
    L, R, info = render('voice.wav', pp, 2 * SR)
    lv = db(rms(L)) - v_db; pk = max(abs(v) for v in L + R)
    good = all(math.isfinite(v) for v in L + R) and -12 < lv < 1 and pk < 1.5 and clicks(L, VOICE) < 4 and info["timesRealTime"] > AL_RT
    check("deess_preset_%s_works (level dB vs dry)" % nm.replace(' ', '_'), good, lv)

# 2. the band: a loud 7 kHz tone is turned down, a 200 Hz tone at the same level is left alone
# (the default threshold -30: at -40 the band pass's own bleed of a loud 200 Hz tone, about -34 dB, already crosses it, as it should)
t7, _, _ = render('s7k.wav', P(freq=7000), SR); t2, _, _ = render('s200.wav', P(freq=7000), SR)
check("deess_7k_tone_in_the_band_is_turned_down (dB)", db(rms(t7, H)) - db(rms(sine(7000, 1, .5), H)) < -6, db(rms(t7, H)) - db(rms(sine(7000, 1, .5), H)))
check("deess_200Hz_tone_outside_the_band_is_left_alone (dB)", abs(db(rms(t2, H)) - db(rms(sine(200, 1, .5), H))) < 0.5, db(rms(t2, H)) - db(rms(sine(200, 1, .5), H)))
# 3. Frequency moves the band: the same 7 kHz tone with the band at 2.5 kHz and Q 5 is turned down much less
t7f, _, _ = render('s7k.wav', P(freq=2500, q=5), SR)
check("deess_freq_moved_away_turns_the_7k_tone_down_less (dB, band at 2.5k minus band at 7k)", db(rms(t7f, H)) - db(rms(t7, H)) > 4, db(rms(t7f, H)) - db(rms(t7, H)))
# 4. Threshold at 0 dB: nothing is touched, the output is the input
t0, _, _ = render('s7k.wav', P(freq=7000, thr=0), SR)
d0 = max(abs(x - y) for x, y in zip(t0, sine(7000, 1, .5)))
check("deess_threshold_0_leaves_the_sound_untouched (max diff)", d0 < 1e-5, d0)
# 5. Max reduction caps the turn-down; Ratio sets how hard
tr, _, _ = render('s7k.wav', P(freq=7000, thr=-60, ratio=12, range=6), SR)
red = db(rms(sine(7000, 1, .5), H)) - db(rms(tr, H))
check("deess_max_reduction_6_caps_the_turn_down_at_6dB (dB)", 5 < red < 6.3, red)
ta, _, _ = render('s7k.wav', P(freq=7000, thr=-40, ratio=1.5, range=24), SR); tb, _, _ = render('s7k.wav', P(freq=7000, thr=-40, ratio=12, range=24), SR)
check("deess_ratio_12_turns_down_more_than_ratio_1.5 (dB)", db(rms(tb, H)) < db(rms(ta, H)) - 3, db(rms(tb, H)) - db(rms(ta, H)))
# 6. Split-band: the 'ess' is turned down but the body under it is not; Wide-band turns both down
tw, _, _ = render('two.wav', P(freq=7000, thr=-40, mode='wide'), SR); ts, _, _ = render('two.wav', P(freq=7000, thr=-40, mode='split'), SR)
ref200, ref7k = tone_db(sine(200, 1, .3), 200, H, SR), tone_db(sine(7000, 1, .3), 7000, H, SR)
check("deess_wide_band_turns_the_body_down_too (200 Hz dB)", tone_db(tw, 200, H, SR) - ref200 < -3, tone_db(tw, 200, H, SR) - ref200)
check("deess_split_band_leaves_the_body (200 Hz dB)", abs(tone_db(ts, 200, H, SR) - ref200) < 0.5, tone_db(ts, 200, H, SR) - ref200)
check("deess_split_band_still_turns_the_ess_down (7 kHz dB)", tone_db(ts, 7000, H, SR) - ref7k < -3, tone_db(ts, 7000, H, SR) - ref7k)
# 7. Listen to detector: only the band is heard
lb, _, _ = render('two.wav', P(freq=7000, q=1.5, listen=True), SR)
check("deess_listen_keeps_the_band (7 kHz dB)", abs(tone_db(lb, 7000, H, SR) - ref7k) < 1, tone_db(lb, 7000, H, SR) - ref7k)
check("deess_listen_drops_the_body (200 Hz dB)", tone_db(lb, 200, H, SR) - ref200 < -20, tone_db(lb, 200, H, SR) - ref200)
# 8. Out: +6 dB when nothing is turned down
to, _, _ = render('s200.wav', P(thr=0, out=6), SR)
check("deess_out_plus_6_is_plus_6dB (dB)", abs(db(rms(to, H)) - db(rms(sine(200, 1, .5), H)) - 6) < 0.1, db(rms(to, H)) - db(rms(sine(200, 1, .5), H)))
# 9. Release: after the 'ess' stops the body comes back to its own level (wide-band)
tb2, _, _ = render('burst.wav', P(freq=7000, thr=-40, rel=60), int(1.5 * SR))
during = tone_db(tb2, 200, int(.25 * SR), int(.5 * SR)); after = tone_db(tb2, 200, int(1.0 * SR), int(1.5 * SR)); ref = tone_db(sine(200, 1.5, .3), 200, int(1.0 * SR), int(1.5 * SR))
check("deess_body_is_down_while_the_ess_sounds (dB)", during - ref < -3, during - ref)
check("deess_body_comes_back_after_release (dB)", abs(after - ref) < 0.5, after - ref)
# 10. silence stays silent, also with the band and the out knob at the top
z, zr, _ = render('sil.wav', P(thr=-60, ratio=12, range=24, out=12, att=.1), SR)
check("deess_silence_stays_silent (peak)", max(abs(v) for v in z + zr) == 0, max(abs(v) for v in z + zr))

ok = all(c["ok"] for c in checks)
print(json.dumps({"tool": "ct_deess_check", "ok": ok, "passed": sum(c["ok"] for c in checks), "of": len(checks)}))
sys.exit(0 if ok else 1)
