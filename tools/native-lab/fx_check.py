#!/usr/bin/env python3
"""fx_check (task NB, 29 Nov): 'does it work' checks (streamline N5) of the effects written fresh on the shared toolkit:
the Low-pass filter, the Echo delay, the Ducker (its trigger track through the bus graph's key input) and the Utility
(also as the track's own trim, width and phase). Rendered by albus; no references to match. Checks: sound comes out,
the main knobs act as named, nothing is NaN or runs away, faster than real time.
  python3 tools/native-lab/fx_check.py build/albus [outdir]
"""
import json, math, os, struct, subprocess, sys

ALBUS = sys.argv[1] if len(sys.argv) > 1 else 'build/albus'
OUT = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'out/fx')   # task NB: absolute, songs name their clips by full path
os.makedirs(OUT, exist_ok=True)
SR = 48000
AL_RT = float(os.environ.get("AL_RT", "20"))   # the real-time margin; a sanitizer build runs with AL_RT=1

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

def sine(hz, secs, a=0.5): return [a * math.sin(2 * math.pi * hz * i / SR) for i in range(int(secs * SR))]
def rms(x, a=0, b=None):
    s = x[a:b]; return math.sqrt(sum(v * v for v in s) / max(1, len(s)))
def db(v): return 20 * math.log10(max(v, 1e-12))

checks = []
def check(name, ok, value): checks.append({"check": name, "ok": bool(ok), "value": round(value, 4) if isinstance(value, float) else value})

n_render = [0]
def render(nodes, frames, inputs=None, bpm=120, master_fx=None):
    n_render[0] += 1; name = 'scene%d' % n_render[0]
    sc = {"sr": SR, "quantum": 128, "bpm": bpm, "frames": frames, "master": 1, "masterFx": master_fx or [], "nodes": nodes,
          "inputs": inputs or {"@master": [{"from": n["id"]} for n in nodes]}}
    p = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav')
    json.dump(sc, open(p, 'w'))
    r = subprocess.run([ALBUS, p, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit('albus failed on %s: %s' % (name, r.stderr))
    L, R = wav_read(w); info = json.loads(r.stdout)
    fin = all(math.isfinite(v) for v in L + R)
    if not fin: check(name + '_finite', False, 0)
    return L, R, info

def track(i, src, fx, **kw):
    d = {"id": i, "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": fx}; d.update(kw); return d

# test signals
wav_write(os.path.join(OUT, 'sin100.wav'), sine(100, 1)); wav_write(os.path.join(OUT, 'sin8k.wav'), sine(8000, 1))
imp = [0.0] * (SR * 2)
for i in range(480): imp[i] = 0.8 * math.sin(2 * math.pi * 1000 * i / SR)   # a 10 ms burst
wav_write(os.path.join(OUT, "imp.wav"), imp)
loud = [0.9 * math.sin(2 * math.pi * 220 * i / SR) for i in range(SR)] + [0.0] * (SR * 9); wav_write(os.path.join(OUT, 'loud.wav'), loud)
pad = sine(300, 2, 0.3); wav_write(os.path.join(OUT, 'pad.wav'), pad)
kick = [0.0] * (SR * 2)
for b in range(4):                                   # four hits, 0.5 s apart, 60 ms long
    for i in range(int(0.06 * SR)): kick[b * SR // 2 + i] = 0.9 * math.sin(2 * math.pi * 60 * i / SR) * math.exp(-i / (0.02 * SR))
wav_write(os.path.join(OUT, 'kick.wav'), kick)
st_l = sine(440, 1, 0.4); st_r = sine(660, 1, 0.4); wav_write(os.path.join(OUT, 'stereo.wav'), st_l, st_r)

# ---- Low-pass filter ----
F = lambda fr, q=1: [{"type": "filter", "p": {"freq": fr, "q": q}}]
L, _, info = render([track("a", "sin100.wav", F(1000))], SR)
check("filter_passes_100Hz_dB", abs(db(rms(L, SR // 4)) - db(rms(sine(100, 1), SR // 4))) < 1, db(rms(L, SR // 4)) - db(rms(sine(100, 1), SR // 4)))
L, _, _ = render([track("a", "sin8k.wav", F(1000))], SR)
check("filter_cuts_8kHz_at_1kHz_dB", db(rms(L, SR // 4)) - db(rms(sine(8000, 1), SR // 4)) < -30, db(rms(L, SR // 4)) - db(rms(sine(8000, 1), SR // 4)))
L2, _, _ = render([track("a", "sin8k.wav", F(16000))], SR)
check("filter_freq_knob_opens_8kHz_dB", abs(db(rms(L2, SR // 4)) - db(rms(sine(8000, 1), SR // 4))) < 1.5, db(rms(L2, SR // 4)) - db(rms(sine(8000, 1), SR // 4)))
wav_write(os.path.join(OUT, 'sin1k.wav'), sine(1000, 1))
La, _, _ = render([track("a", "sin1k.wav", F(1000, 0))], SR); Lb, _, _ = render([track("a", "sin1k.wav", F(1000, 12))], SR)
check("filter_q_knob_raises_the_peak_dB", db(rms(Lb, SR // 4)) - db(rms(La, SR // 4)) > 8, db(rms(Lb, SR // 4)) - db(rms(La, SR // 4)))
check("filter_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])

# ---- Echo delay ----
D = lambda **p: [{"type": "delay", "p": dict({"time": 0.25, "feedback": 50, "mix": 50, "lowcut": 20, "highcut": 20000, "sync": "free"}, **p)}]
L, R, info = render([track("a", "imp.wav", D())], SR * 2)
def peak_near(x, at, w=200): return max(abs(v) for v in x[max(0, at - w):at + 480 + w])
e1, e2 = peak_near(L, int(0.25 * SR)), peak_near(L, int(0.5 * SR))
check("delay_first_echo_at_time_level", 0.35 < e1 < 0.45, e1)            # 0.8 * mix 50 %
check("delay_feedback_50_second_echo_dB", -8 < db(e2) - db(e1) < -4.5, db(e2) - db(e1))
check("delay_nothing_between_echoes", max(abs(v) for v in L[int(0.1 * SR):int(0.2 * SR)]) < 1e-3, max(abs(v) for v in L[int(0.1 * SR):int(0.2 * SR)]))
L, R, _ = render([track("a", "imp.wav", D(sync="1/8"))], SR * 2, bpm=120)
check("delay_sync_1_8_at_120bpm_is_0.25s", peak_near(L, int(0.25 * SR), 50) > 0.3, peak_near(L, int(0.25 * SR), 50))
L, R, _ = render([track("a", "imp.wav", D(ping=True))], SR * 2)
check("delay_ping_first_echo_left_only", peak_near(L, int(0.25 * SR)) > 0.1 and peak_near(R, int(0.25 * SR)) < 1e-3, peak_near(R, int(0.25 * SR)))
check("delay_ping_second_echo_right", peak_near(R, int(0.5 * SR)) > 0.05 and peak_near(L, int(0.5 * SR)) < 1e-3, peak_near(R, int(0.5 * SR)))
L, R, _ = render([track("a", "imp.wav", D(feedback=0, mix=0))], SR)
check("delay_mix_0_is_dry", max(abs(v) for v in L[600:]) < 1e-6, max(abs(v) for v in L[600:]))
L, R, info = render([track("a", "loud.wav", D(feedback=95, mix=100, time=0.5, lowcut=20, highcut=20000))], SR * 10)
pk = max(abs(v) for v in L + R)
check("delay_feedback_95_no_runaway_peak", pk < 2.5, pk)
check("delay_feedback_95_still_rings_at_9s", rms(L, SR * 9) > 1e-3, rms(L, SR * 9))
check("delay_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])

# ---- Ducker (trigger track 'k', ducked 'p') ----
def duck(**p): return [{"type": "duck", "p": dict({"src": "k", "amt": 100, "th": -30, "gain": 0, "at": 1, "hd": 30, "rl": 150, "cv": 0, "la": 0, "ff": 120, "fo": "all"}, **p)}]
DUCK_IN = {"@master": [{"from": "p"}]}   # the trigger track plays into nothing: only the pad is heard (the key is the trigger's output)
def duck_scene(fx):
    return [track("k", "kick.wav", []), track("p", "pad.wav", fx)]
on_hit = lambda x: rms(x, SR // 2 + 200, SR // 2 + 2400)                  # 4 .. 50 ms after the second hit
between = lambda x: rms(x, int(0.9 * SR), int(0.98 * SR))
L, _, info = render(duck_scene(duck()), SR * 2, inputs=DUCK_IN)
check("duck_amt_100_on_the_hit_dB", db(on_hit(L)) - db(between(L)) < -30, db(on_hit(L)) - db(between(L)))
check("duck_comes_back_between_hits_dB", abs(db(between(L)) - db(rms(pad, int(0.9 * SR), int(0.98 * SR)))) < 0.5, db(between(L)) - db(rms(pad, int(0.9 * SR), int(0.98 * SR))))
L, _, _ = render(duck_scene(duck(amt=50)), SR * 2, inputs=DUCK_IN)
check("duck_amt_50_about_6dB", -8 < db(on_hit(L)) - db(between(L)) < -4.5, db(on_hit(L)) - db(between(L)))
L, _, _ = render(duck_scene(duck(amt=0)), SR * 2, inputs=DUCK_IN)
check("duck_amt_0_untouched_dB", abs(db(on_hit(L)) - db(between(L))) < 0.3, db(on_hit(L)) - db(between(L)))
L, _, _ = render(duck_scene(duck(th=0)), SR * 2, inputs=DUCK_IN)
check("duck_threshold_above_the_kick_no_duck_dB", abs(db(on_hit(L)) - db(between(L))) < 0.5, db(on_hit(L)) - db(between(L)))
Lf, _, _ = render(duck_scene(duck(rl=50, hd=0)), SR * 2, inputs=DUCK_IN); Ls, _, _ = render(duck_scene(duck(rl=600, hd=0)), SR * 2, inputs=DUCK_IN)
mid = lambda x: rms(x, SR // 2 + int(0.15 * SR), SR // 2 + int(0.2 * SR))
check("duck_release_knob_slower_comes_back_later_dB", db(mid(Ls)) < db(mid(Lf)) - 3, db(mid(Ls)) - db(mid(Lf)))
# look-ahead: the pad is held back by la (reported as latency), so the kick track is held back as much and they stay aligned
L, _, _ = render([track("k", "kick.wav", []), track("p", "pad.wav", duck(la=5), vol=0)], SR)
first = next(i for i, v in enumerate(L) if abs(v) > 0.01)
check("duck_lookahead_5ms_compensated_frames", 230 <= first <= 250, first)
L, _, _ = render([track("k", "kick.wav", []), track("p", "pad.wav", duck(ls=True))], SR * 2, inputs=DUCK_IN)
check("duck_hear_the_trigger", rms(L, SR // 2, SR // 2 + 2400) > 0.05, rms(L, SR // 2, SR // 2 + 2400))
L, _, _ = render(duck_scene(duck(fo="high", ff=4000)), SR * 2, inputs=DUCK_IN)
check("duck_listen_to_highs_ignores_a_kick_dB", db(on_hit(L)) - db(between(L)) > -3, db(on_hit(L)) - db(between(L)))
L, _, _ = render(duck_scene(duck(fo="low", ff=120)), SR * 2, inputs=DUCK_IN)
check("duck_listen_to_lows_hears_a_kick_dB", db(on_hit(L)) - db(between(L)) < -20, db(on_hit(L)) - db(between(L)))
check("duck_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])

# ---- Utility ----
U = lambda **p: [{"type": "util", "p": p}]
L, R, info = render([track("a", "stereo.wav", U(gain=6))], SR)
check("util_gain_+6dB", abs(db(rms(L, 1000)) - db(rms(st_l, 1000)) - 6) < 0.1, db(rms(L, 1000)) - db(rms(st_l, 1000)))
L, R, _ = render([track("a", "stereo.wav", U(width=0))], SR)
check("util_width_0_is_mono", max(abs(a - b) for a, b in zip(L[2000:], R[2000:])) < 1e-6, max(abs(a - b) for a, b in zip(L[2000:], R[2000:])))
L, R, _ = render([track("a", "stereo.wav", U(mono=True))], SR)
check("util_mono", max(abs(a - b) for a, b in zip(L[2000:], R[2000:])) < 1e-6, 0.0)
L, R, _ = render([track("a", "stereo.wav", U(phl=True))], SR)
check("util_phase_left_flipped", max(abs(a + b) for a, b in zip(L[2000:], st_l[2000:])) < 1e-6, 0.0)
L, R, _ = render([track("a", "stereo.wav", U(pan=1))], SR)
check("util_pan_right_left_silent", rms(L, 2000) < 1e-6 and abs(db(rms(R, 2000)) - db(rms(st_r, 2000))) < 0.1, rms(L, 2000))
L, R, _ = render([track("a", "stereo.wav", [], trim=-6, width=0, phase=True)], SR)
mid_ref = [-(a + b) / 2 * 10 ** (-6 / 20) for a, b in zip(st_l, st_r)]
check("util_track_trim_width_phase", max(abs(a - b) for a, b in zip(L[2000:], mid_ref[2000:])) < 1e-4, max(abs(a - b) for a, b in zip(L[2000:], mid_ref[2000:])))
check("util_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])

# ---- Echo Tape (task NB H30): the native-only echo through the engine's bus graph; its own checks: build/aletapecheck ----
ET = lambda **p: [{"type": "etape", "p": dict({"mach": "Clean", "mode": "One", "sync": "Free", "time": 250, "rep": 50, "blend": 100, "lowc": 20, "highc": 20000, "warm": 0, "fade": 0, "drag": 0, "spread": 0}, **p)}]
L, R, info = render([track("a", "imp.wav", ET())], SR * 2)
e1, e2 = peak_near(L, int(0.25 * SR)), peak_near(L, int(0.5 * SR))
check("etape_first_echo_at_time", e1 > 0.6, e1)
check("etape_repeats_50_second_echo_dB", -6.3 < db(e2) - db(e1) < -5.7, db(e2) - db(e1))
check("etape_blend_100_no_dry", max(abs(v) for v in L[0:480]) < 1e-3, max(abs(v) for v in L[0:480]))
L, R, _ = render([track("a", "imp.wav", ET(sync="Dotted", note="1/8", rep=0))], SR * 2, bpm=120)
check("etape_dotted_1_8_at_120bpm_is_375ms", peak_near(L, int(0.375 * SR), 50) > 0.6, peak_near(L, int(0.375 * SR), 50))
L, R, _ = render([track("a", "imp.wav", ET(mode="Bounce", time=500, timeR=250, rep=70, spread=100))], SR * 2)
check("etape_bounce_left_then_right", peak_near(L, int(0.5 * SR)) > 0.3 and peak_near(R, int(0.5 * SR)) < 1e-3 and peak_near(R, int(0.75 * SR)) > 0.2, peak_near(R, int(0.75 * SR)))
L1, R1, info = render([track("a", "loud.wav", ET(mach="Worn", mode="Two", rep=115, age=60, drag=70, note="1/8", noteR="1/4", sync="Note"))], SR * 10)
L2, R2, _ = render([track("a", "loud.wav", ET(mach="Worn", mode="Two", rep=115, age=60, drag=70, note="1/8", noteR="1/4", sync="Note"))], SR * 10)
check("etape_repeats_115_bounded", max(abs(v) for v in L1 + R1) < 1.12, max(abs(v) for v in L1 + R1))
check("etape_two_renders_bit_identical", L1 == L2 and R1 == R2, L1 == L2 and R1 == R2)
check("etape_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])

# ---- Pro EQ (task NB run 34: lane L's SND-4 matched filters and Butterworth cuts, ported) ----
def EQ(*bands, **kw):
    p = {"bands": [dict({"on": True, "q": 1, "g": 0, "sl": 12, "pl": "st"}, **b) for b in bands], "out": 0}; p.update(kw)
    return [{"type": "eq", "p": p}]
def gain_db(hz, fx, a=0.25):
    nm = 'eqs%d.wav' % int(hz)
    if not os.path.exists(os.path.join(OUT, nm)): wav_write(os.path.join(OUT, nm), sine(hz, 1, a))
    L, _, inf = render([track("a", nm, fx)], SR)
    return db(rms(L, SR // 2)) - db(rms(sine(hz, 1, a), SR // 2)), inf
g, inf = gain_db(12000, EQ({"t": "peaking", "f": 12000, "g": 6}))
check("eq_bell_12kHz_+6dB_lands_at_+6 (dB)", abs(g - 6) < 0.3, g)
g, _ = gain_db(17000, EQ({"t": "peaking", "f": 17000, "g": 6}))
check("eq_bell_17kHz_+6dB_no_droop (dB)", abs(g - 6) < 0.5, g)
for sl in (12, 24, 48):
    g, _ = gain_db(100, EQ({"t": "highpass", "f": 100, "q": 0.7071, "sl": sl}))
    check("eq_highpass_%ddB_handle_is_-3dB (dB)" % sl, abs(g + 3.01) < 0.3, g)
g24, _ = gain_db(25, EQ({"t": "highpass", "f": 100, "q": 0.7071, "sl": 24}))
g48, _ = gain_db(25, EQ({"t": "highpass", "f": 100, "q": 0.7071, "sl": 48}))
check("eq_highpass_24dB_two_octaves_below_under_-40 (dB)", g24 < -40, g24)
check("eq_highpass_48dB_two_octaves_below_under_-80 (dB)", g48 < -80, g48)
g, _ = gain_db(2000, EQ({"t": "highpass", "f": 100, "q": 0.7071, "sl": 48}))
check("eq_highpass_pass_band_flat_at_2kHz (dB)", abs(g) < 0.1, g)
g, _ = gain_db(50, EQ({"t": "lowshelf", "f": 300, "g": -6}))
check("eq_low_shelf_-6dB_at_50Hz (dB)", abs(g + 6) < 0.5, g)
Lz, _, _ = render([track("a", "pad.wav", EQ({"t": "peaking", "f": 1000, "g": 0}, {"t": "highshelf", "f": 8000, "g": 0}))], 2 * SR)
check("eq_bands_at_0dB_change_nothing (max diff)", max(abs(a - b) for a, b in zip(Lz, pad)) < 1e-7, max(abs(a - b) for a, b in zip(Lz, pad)))
side_l = sine(440, 1, 0.3); side_r = [-v for v in side_l]; wav_write(os.path.join(OUT, 'side.wav'), side_l, side_r)
Ms, Rs, _ = render([track("a", "side.wav", EQ({"t": "peaking", "f": 440, "g": -12, "pl": "m"}))], SR)
check("eq_mid_only_band_leaves_a_side_signal (dB)", abs(db(rms(Ms, SR // 2)) - db(rms(side_l, SR // 2))) < 0.05, db(rms(Ms, SR // 2)) - db(rms(side_l, SR // 2)))
Mm, _, _ = render([track("a", "sin1k.wav", EQ({"t": "peaking", "f": 1000, "g": -12, "pl": "m"}))], SR)
check("eq_mid_only_band_cuts_a_mono_signal (dB)", db(rms(Mm, SR // 2)) - db(rms(sine(1000, 1), SR // 2)) < -11, db(rms(Mm, SR // 2)) - db(rms(sine(1000, 1), SR // 2)))
big = [dict(t="peaking", f=100 * (k + 1), g=(3 if k % 2 else -3)) for k in range(8)] + [dict(t="highpass", f=30, sl=48), dict(t="lowpass", f=18000, sl=48)]
Lb, _, inf = render([track("a", "pad.wav", EQ(*big))], 2 * SR)
check("eq_ten_bands_finite_and_faster_than_real_time (x)", all(math.isfinite(v) for v in Lb) and inf["timesRealTime"] > AL_RT, inf["timesRealTime"])
# task NB FX run 54: lane L's SND-5b linear-phase mode (p.lin): same levels, 2048 frames late inside the device (the page's
# fxLat sends that as the track's delay; albus here gets no delay, so the tone simply starts 2048 frames later), ten bands fast
g, _ = gain_db(1000, EQ({"t": "peaking", "f": 1000, "g": 6}, lin=True))
check("eq_linear_phase_bell_1kHz_+6dB (dB)", abs(g - 6) < 0.3, g)
g, _ = gain_db(100, EQ({"t": "highpass", "f": 100, "q": 0.7071, "sl": 24}, lin=True))
check("eq_linear_phase_highpass_handle_-3dB (dB)", abs(g + 3.01) < 0.4, g)
Ll, _, inf = render([track("a", "pad.wav", EQ(*big, lin=True))], 2 * SR)
lead = max(abs(v) for v in Ll[:128]) if Ll else 1   # a symmetric FIR rings from tap 0: nothing before the 128-frame FIFO
check("eq_linear_phase_ten_bands_finite_nothing_before_frame_128_and_faster_than_real_time (x)", all(math.isfinite(v) for v in Ll) and lead < 1e-6 and max(abs(v) for v in Ll) > 0.01 and inf["timesRealTime"] > AL_RT, inf["timesRealTime"])

# ---- OTT and Multiband Dynamics (task NB FX run 37: lane L's SND-3, native/engine/core/dev_mb.h) ----
OTT_PRE = {"classic": dict(depth=100, time=120, up=70, down=75, lo=0, mid=0, hi=0, out=0), "gentle": dict(depth=30, time=200, up=30, down=35, lo=0, mid=0, hi=0, out=0),
           "air": dict(depth=60, time=90, up=60, down=50, lo=-3, mid=0, hi=4, out=0), "bass": dict(depth=70, time=150, up=20, down=70, lo=2, mid=-1, hi=-2, out=0),
           "smash": dict(depth=100, time=60, up=100, down=100, lo=1, mid=1, hi=2, out=-3)}
def mbp(mode, x1, x2, b):
    q = {"mode": mode, "x1": x1, "x2": x2, "solo": 0}
    for i in range(3):
        v = b[i] if i < len(b) else [0, 1, 20, 200, 0]
        q["t%d" % (i + 1)], q["r%d" % (i + 1)], q["a%d" % (i + 1)], q["l%d" % (i + 1)], q["g%d" % (i + 1)] = v[0], v[1], v[2], v[3], (v[4] if len(v) > 4 else 0)
    return q
MB_PRE = {"glue": mbp('multi', 150, 3000, [[-22, 1.6, 30, 250, 0], [-20, 1.5, 20, 180, 0], [-22, 1.4, 10, 120, 0]]), "trans": mbp('multi', 120, 2800, [[-26, 1.3, 40, 300, 0], [-24, 1.3, 25, 200, 0], [-26, 1.3, 15, 150, 0]]),
          "loud": mbp('multi', 140, 3200, [[-28, 3, 15, 150, 2], [-26, 2.6, 10, 120, 1], [-28, 2.2, 5, 80, 1]]), "de": mbp('multi', 200, 3500, [[-10, 1, 20, 200, 0], [-24, 3, 6, 90, 0], [-14, 1.2, 10, 100, 0]]),
          "wide": mbp('ms', 200, 3000, [[-24, 2, 20, 200, 0], [-26, 2.5, 12, 140, 0]]), "drum": mbp('multi', 120, 3500, [[-22, 2.4, 25, 140, 1], [-22, 2.2, 12, 100, 0], [-24, 2, 4, 70, 1]]),
          "bass": mbp('multi', 100, 900, [[-22, 4, 25, 160, 0], [-16, 2, 20, 160, 0], [-6, 1, 10, 100, 0]]), "vox": mbp('multi', 250, 4500, [[-30, 1.5, 25, 200, 0], [-26, 2.4, 12, 140, 0], [-30, 3.2, 3, 90, 0]]),
          "gtr": mbp('multi', 180, 3500, [[-20, 1.8, 20, 180, 0], [-22, 2, 12, 130, 0], [-22, 2.2, 8, 110, 0]]), "sub": mbp('multi', 80, 800, [[-28, 5, 20, 200, 0], [-6, 1, 20, 160, 0], [-6, 1, 10, 100, 0]]),
          "msw": mbp('ms', 200, 3000, [[-6, 1, 20, 200, 0], [-24, 3.2, 10, 150, -1]]), "pump": mbp('multi', 160, 3000, [[-34, 6, 5, 380, 3], [-20, 1.6, 25, 200, 0], [-20, 1.6, 25, 200, 0]]),
          "squash": mbp('multi', 160, 3200, [[-34, 8, 2, 100, 4], [-34, 8, 2, 80, 4], [-34, 8, 1, 60, 4]]), "expand": mbp('multi', 200, 3000, [[-20, 1, 30, 200, 0], [-20, 1, 30, 200, 0], [-20, 1, 30, 200, 0]])}
import random
rnd = random.Random(7)
# a drum-and-synth-like test loop: kicks, a hat noise, a chord, with quiet tails (2 s, stereo)
mixL = [0.0] * (2 * SR); mixR = [0.0] * (2 * SR)
for b in range(8):
    t0 = b * SR // 4
    for i in range(int(0.08 * SR)):
        k = 0.8 * math.sin(2 * math.pi * 55 * i / SR) * math.exp(-i / (0.03 * SR)); mixL[t0 + i] += k; mixR[t0 + i] += k
    for i in range(int(0.03 * SR)):
        h = 0.2 * (rnd.random() * 2 - 1) * math.exp(-i / (0.008 * SR)); mixL[t0 + SR // 8 + i] += h; mixR[t0 + SR // 8 + i] += 0.7 * h
for i in range(2 * SR):
    env = 0.12 * math.exp(-(i % SR) / (0.4 * SR))
    mixL[i] += env * (math.sin(2 * math.pi * 330 * i / SR) + math.sin(2 * math.pi * 415 * i / SR)); mixR[i] += env * (math.sin(2 * math.pi * 330 * i / SR) + math.sin(2 * math.pi * 494 * i / SR))
wav_write(os.path.join(OUT, 'mix.wav'), mixL, mixR)
def clicks(x, ref):   # the biggest sample-to-sample step against the input's own biggest step (a click shows as a much larger one)
    st = lambda y: max(abs(y[i + 1] - y[i]) for i in range(len(y) - 1))
    return st(x) / max(1e-9, st(ref))
mix_db = db(rms(mixL))
# 24 Dec 2026: they look ahead only when told to. OTT still lets no hit out louder than it came in; in Multiband Dynamics the front of a hit
# passes with the bands' gain until the attack has turned it down, a larger step than the dry sound's (with 'look' 6 it is not there)
for kind, pres, look, most in (("ott", OTT_PRE, 0, 2), ("mband", MB_PRE, 0, 10), ("mband", MB_PRE, 6, 4)):
    for nm, pp in pres.items():
        L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(pp, look=look)}])], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 2.0 and clicks(L, mixL) < most and (kind != "ott" or pk <= max(abs(v) for v in mixL + mixR)) and info["timesRealTime"] > AL_RT
        check("%s_preset_%s_look_%d_works (level dB vs dry)" % (kind, nm, look), good, lv)
# OTT knobs act as named
wav_write(os.path.join(OUT, 'quiet1k.wav'), sine(1000, 2, 10 ** (-50 / 20)))
wav_write(os.path.join(OUT, 'loud1k.wav'), sine(1000, 2, 0.9))
O = lambda **p: [{"type": "ott", "p": dict(OTT_PRE["classic"], **p)}]
q0, _, _ = render([track("a", "quiet1k.wav", O(up=0, down=0))], 2 * SR); q1, _, _ = render([track("a", "quiet1k.wav", O(up=100, down=0))], 2 * SR)
check("ott_up_100_lifts_a_-50dB_tone (dB)", db(rms(q1, SR)) - db(rms(q0, SR)) > 6, db(rms(q1, SR)) - db(rms(q0, SR)))
l0, _, _ = render([track("a", "loud1k.wav", O(up=0, down=0))], 2 * SR); l1, _, _ = render([track("a", "loud1k.wav", O(up=0, down=100))], 2 * SR)
check("ott_down_100_squeezes_a_loud_tone (dB)", db(rms(l1, SR)) - db(rms(l0, SR)) < -3, db(rms(l1, SR)) - db(rms(l0, SR)))
d0, _, _ = render([track("a", "loud1k.wav", O(depth=0))], 2 * SR)
lat = int(math.floor(0.006 * SR + 1e-6))
check("ott_depth_0_is_the_dry_sound_delayed (max diff)", max(abs(a - b) for a, b in zip(d0[lat + 10:], sine(1000, 2, 0.9)[10:])) < 1e-4, max(abs(a - b) for a, b in zip(d0[lat + 10:], sine(1000, 2, 0.9)[10:])))
wav_write(os.path.join(OUT, 'sil.wav'), [0.0] * (2 * SR))
z, _, _ = render([track("a", "sil.wav", O(up=100))], 2 * SR)
check("ott_up_100_never_lifts_silence", max(abs(v) for v in z) == 0, max(abs(v) for v in z))
# Multiband: the bands add back flat, solo, thresholds
FLAT = dict(mbp('multi', 200, 2500, [[0, 1, 20, 200, 0]] * 3), out=0)
M = lambda **p: [{"type": "mband", "p": dict(FLAT, **p)}]
for hz in (60, 700, 6000):
    nm = 'mbs%d.wav' % hz; wav_write(os.path.join(OUT, nm), sine(hz, 1, 0.3))
    L, _, _ = render([track("a", nm, M())], SR)
    check("mband_bands_add_back_flat_at_%dHz (dB)" % hz, abs(db(rms(L, SR // 2)) - db(rms(sine(hz, 1, 0.3), SR // 2))) < 0.2, db(rms(L, SR // 2)) - db(rms(sine(hz, 1, 0.3), SR // 2)))
L, _, _ = render([track("a", "mbs6000.wav", M(solo=1))], SR)
check("mband_listen_band_1_drops_a_6kHz_tone (dB)", db(rms(L, SR // 2)) - db(rms(sine(6000, 1, 0.3), SR // 2)) < -40, db(rms(L, SR // 2)) - db(rms(sine(6000, 1, 0.3), SR // 2)))
La, _, _ = render([track("a", "loud1k.wav", M(t2=-40, r2=8))], 2 * SR); Lb, _, _ = render([track("a", "loud1k.wav", M(t1=-40, r1=8))], 2 * SR)
check("mband_mid_threshold_squeezes_1kHz_low_does_not (dB)", db(rms(La, SR)) - db(rms(Lb, SR)) < -6, db(rms(La, SR)) - db(rms(Lb, SR)))
Ls, _, _ = render([track("a", "side.wav", M(mode="ms", t1=-60, r1=10, t2=0, r2=1))], SR)
check("mband_mid_side_mid_band_leaves_a_side_signal (dB)", abs(db(rms(Ls, SR // 2)) - db(rms(side_l, SR // 2))) < 0.3, db(rms(Ls, SR // 2)) - db(rms(side_l, SR // 2)))
# sidechain: lane K's row (p.sc.src) through the bus graph's key input
SC_IN = {"@master": [{"from": "p"}]}
L0, _, _ = render([track("k", "kick.wav", []), track("p", "pad.wav", M(x1=500, t1=-40, r1=10))], SR * 2, inputs=SC_IN)
L1, _, _ = render([track("k", "kick.wav", []), track("p", "pad.wav", M(x1=500, t1=-40, r1=10, sc={"src": "k"}))], SR * 2, inputs=SC_IN)
check("mband_sidechain_kick_pushes_the_low_band_down_on_the_hit (dB)", db(on_hit(L1)) - db(between(L1)) < -6 and abs(db(on_hit(L0)) - db(between(L0))) < 1, db(on_hit(L1)) - db(between(L1)))
# ---- task NB FX run 38: the Phaser and the Blur, every preset of the app on a drum-and-chord mix ----
PH_ROWS = [("Subtle shimmer",.2,35,20,30),("Gentle",.15,45,30,35),("Notch fade",.05,60,50,40),("Bass thickener",.25,30,10,25),("Vocal shimmer",.6,50,35,35),
 ("Slow sweep",.1,70,45,50),("Classic",.4,60,50,50),("Guitar 70s",.5,65,55,50),("Drum phase",.3,70,60,45),("Hat swirl",1.2,80,55,50),("Fast",2.5,60,40,50),
 ("Rotary-ish",5,40,20,40),("Tremor",6,30,10,35),("Pad swirl",.08,80,60,55),("Deep psy",.15,90,70,55),("Wide wash",.12,85,75,70),("Jet",.2,95,85,60),
 ("Slow motion",.03,100,80,60),("Psychedelic",.07,95,88,65),("Spaceship",.9,100,90,70)]
BL_ROWS = [("Granular dust",.08,60,50,9000,35),("Slow drift",1.2,80,30,4000,45),("Dark smear",.7,80,50,1500,45),("Bass smear",.6,60,50,800,30),("Drum blur",.15,50,40,10000,30),
 ("Shimmer cloud",.4,95,70,14000,50),("Infinite pad",1,85,99,2500,60),("Ambient wash",1.4,95,80,6000,65),("Crystal",.2,90,75,16000,40),("Freeze hold",.8,50,99,5000,70),
 ("Tape haze",.5,70,45,3000,40),("Lo-fi blur",.25,65,60,2200,40),("Whisper",.35,100,20,12000,25),("Vocal bloom",.3,75,55,8000,30),("Stutter 1/16",.1,10,90,12000,50),
 ("Glitch",.04,40,80,16000,45),("Pulse",.06,20,85,9000,40)]
PH_PRE = {r[0]: dict(rate=r[1], depth=r[2], fb=r[3], mix=r[4]) for r in PH_ROWS}
BL_PRE = {r[0]: dict(size=r[1], blur=r[2], hold=r[3], tone=r[4], mix=r[5]) for r in BL_ROWS}
for kind, pres in (("phaser", PH_PRE), ("blur", BL_PRE)):
    for nm, pp in pres.items():
        L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(pp)}])], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > AL_RT
        check("%s_preset_%s_works (level dB vs dry)" % (kind, nm.replace(' ', '_')), good, lv)
# the Phaser's notches: a wet-only sweep moves a 900 Hz tone's level about; depth 0 holds it still
wav_write(os.path.join(OUT, 'n900.wav'), sine(900, 2, 0.3))
def spread(x):
    w = [rms(x, a, a + 2400) for a in range(SR // 4, 2 * SR - 2400, 2400)]; return db(max(w)) - db(max(1e-9, min(w)))
Ps, _, _ = render([track("a", "n900.wav", [{"type": "phaser", "p": dict(rate=2, depth=100, fb=0, mix=100)}])], 2 * SR)
P0, _, _ = render([track("a", "n900.wav", [{"type": "phaser", "p": dict(rate=2, depth=0, fb=0, mix=100)}])], 2 * SR)
check("phaser_sweep_moves_the_notch (level spread dB, depth 100 minus depth 0)", spread(Ps) - spread(P0) > 2 and spread(P0) < 0.5, spread(Ps) - spread(P0))
# the Blur rings on after the input stops; hold 99 % stays bounded for 10 s
Bt, _, _ = render([track("a", "imp.wav", [{"type": "blur", "p": dict(size=.3, blur=70, hold=60, tone=8000, mix=100)}])], 2 * SR)
check("blur_rings_after_a_burst (dB of 0.5-1 s vs the burst)", db(rms(Bt, SR // 2, SR)) > -60, db(rms(Bt, SR // 2, SR)))
Bh, _, _ = render([track("a", "loud.wav", [{"type": "blur", "p": dict(size=.2, blur=50, hold=99, tone=16000, mix=100)}])], 10 * SR)
check("blur_hold_99_on_a_loud_tone_stays_bounded (peak)", max(abs(v) for v in Bh) < 4, max(abs(v) for v in Bh))
# a knob turned while sound plays glides (no click): a set() mid-render through automation

# task NB FX run 39: Filter v2 and the Auto Filter, every preset of the page (tables made from index.html's ND('filter2') and
# ND('afilt'), Hi-Fi on as a new Auto Filter starts). A filter may take most of the energy away (a band pass on the test loop's kick): -40 dB is fine
F2_PRE = {'Ladder low-pass': {'os': '2x', 'model': 'ladder', 'mode': 'lp', 'freq': 1200.0, 'res': 25.0}, 'Warm ladder, driven': {'os': '2x', 'model': 'ladder', 'mode': 'lp', 'freq': 800.0, 'res': 45.0, 'drive': 40.0}, 'Diode acid squelch': {'os': '2x', 'model': 'diode', 'mode': 'lp', 'freq': 600.0, 'res': 80.0, 'drive': 35.0}, 'MS-20 scream': {'os': '2x', 'model': 'ms20', 'mode': 'lp', 'freq': 1500.0, 'res': 90.0, 'drive': 50.0}, 'Clean 24 dB low-pass': {'os': '2x', 'model': 'svf24', 'mode': 'lp', 'freq': 2000.0, 'res': 0.0}, 'Soft 12 dB low-pass': {'os': '2x', 'model': 'svf12', 'mode': 'lp', 'freq': 3000.0, 'res': 15.0}, 'Clean 24 dB high-pass': {'os': '2x', 'model': 'svf24', 'mode': 'hp', 'freq': 150.0, 'res': 0.0}, 'Resonant band-pass': {'os': '2x', 'model': 'svf12', 'mode': 'bp', 'freq': 1200.0, 'res': 55.0}, 'MS-20 band-pass': {'os': '2x', 'model': 'ms20', 'mode': 'bp', 'freq': 900.0, 'res': 70.0, 'drive': 20.0}, 'Notch': {'os': '2x', 'model': 'svf12', 'mode': 'notch', 'freq': 1000.0, 'res': 20.0}, 'Comb tone': {'os': '2x', 'model': 'comb', 'mode': 'lp', 'freq': 220.0, 'res': 85.0}, 'Hollow comb': {'os': '2x', 'model': 'comb', 'mode': 'notch', 'freq': 400.0, 'res': 70.0}, 'Vowel a': {'os': '2x', 'model': 'formant', 'mode': 'lp', 'freq': 1000.0, 'res': 0.0, 'drive': 0.0, 'mix': 100.0, 'vowel': 0.0}, 'Vowel o, driven': {'os': '2x', 'model': 'formant', 'mode': 'lp', 'freq': 1000.0, 'res': 0.0, 'drive': 30.0, 'mix': 100.0, 'vowel': 3.0}}
AF_PRE = {'Slow low-pass sweep': {'q': 'clean', 'type': 'lp24', 'drive': 5.0, 'lamt': 45.0, 'lrate': 0.08, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 900.0, 'res': 2.5}, 'High-pass riser': {'q': 'clean', 'type': 'hp24', 'drive': 0.0, 'lamt': 60.0, 'lrate': 0.05, 'lsync': '4 bars', 'lshape': 'sawtooth', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 200.0, 'res': 3.0}, 'DJ filter low-pass': {'q': 'clean', 'type': 'lp24', 'drive': 0.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1200.0, 'res': 1.8}, 'DJ filter high-pass': {'q': 'clean', 'type': 'hp24', 'drive': 0.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 400.0, 'res': 1.8}, 'Band-pass sweep': {'q': 'clean', 'type': 'bp', 'drive': 0.0, 'lamt': 50.0, 'lrate': 0.3, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1500.0, 'res': 4.0}, 'Underwater': {'q': 'clean', 'type': 'lp24', 'drive': 0.0, 'lamt': 12.0, 'lrate': 0.4, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 420.0, 'res': 1.2}, 'Telephone / radio': {'q': 'clean', 'type': 'bp', 'drive': 15.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1700.0, 'res': 1.1}, 'Opening filter': {'q': 'clean', 'type': 'lp24', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 6000.0, 'res': 2.0}, 'Auto-wah (envelope)': {'q': 'clean', 'type': 'bp', 'drive': 10.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 70.0, 'erel': 90.0, 'mix': 100, 'vowel': 1, 'freq': 700.0, 'res': 5.0}, 'Funk envelope LP': {'q': 'clean', 'type': 'lp24', 'drive': 12.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 85.0, 'erel': 110.0, 'mix': 100, 'vowel': 1, 'freq': 350.0, 'res': 6.0}, 'Pluck opener': {'q': 'clean', 'type': 'lp12', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 100.0, 'erel': 200.0, 'mix': 100, 'vowel': 1, 'freq': 500.0, 'res': 4.0}, 'Envelope closer': {'q': 'clean', 'type': 'lp24', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': -70.0, 'erel': 140.0, 'mix': 100, 'vowel': 1, 'freq': 9000.0, 'res': 2.0}, 'LFO wah': {'q': 'clean', 'type': 'bp', 'drive': 8.0, 'lamt': 55.0, 'lrate': 2.2, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 900.0, 'res': 6.0}, 'Envelope + LFO wobble': {'q': 'clean', 'type': 'lp24', 'drive': 10.0, 'lamt': 35.0, 'lrate': 0.6, 'lsync': 'free', 'lshape': 'sine', 'env': 50.0, 'erel': 150.0, 'mix': 100, 'vowel': 1, 'freq': 600.0, 'res': 5.0}, 'Dubstep wobble 1/4': {'q': 'clean', 'type': 'lp24', 'drive': 15.0, 'lamt': 70.0, 'lrate': 1.0, 'lsync': '1/4', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 500.0, 'res': 6.0}, 'Wobble 1/8': {'q': 'clean', 'type': 'lp24', 'drive': 15.0, 'lamt': 65.0, 'lrate': 1.0, 'lsync': '1/8', 'lshape': 'triangle', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 600.0, 'res': 5.0}, 'Choppy 1/16': {'q': 'clean', 'type': 'lp24', 'drive': 10.0, 'lamt': 80.0, 'lrate': 1.0, 'lsync': '1/16', 'lshape': 'square', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 900.0, 'res': 3.0}, 'Psy lead swirl': {'q': 'clean', 'type': 'bp', 'drive': 10.0, 'lamt': 60.0, 'lrate': 0.45, 'lsync': '1/2', 'lshape': 'sine', 'env': 30.0, 'erel': 100.0, 'mix': 100, 'vowel': 1, 'freq': 1800.0, 'res': 3.5}, 'Acid squelch': {'q': 'clean', 'type': 'lp24', 'drive': 35.0, 'lamt': 25.0, 'lrate': 0.8, 'lsync': 'free', 'lshape': 'sine', 'env': 85.0, 'erel': 120.0, 'mix': 100, 'vowel': 1, 'freq': 450.0, 'res': 12.0}, 'Trance gate sweep': {'q': 'clean', 'type': 'hp24', 'drive': 0.0, 'lamt': 55.0, 'lrate': 1.0, 'lsync': '1/8', 'lshape': 'sawtooth', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 300.0, 'res': 2.5}, 'Rolling bass filter': {'q': 'clean', 'type': 'lp24', 'drive': 25.0, 'lamt': 40.0, 'lrate': 1.0, 'lsync': '1/4', 'lshape': 'sine', 'env': 50.0, 'erel': 80.0, 'mix': 100, 'vowel': 1, 'freq': 320.0, 'res': 6.0}, 'Sawtooth ramp 1/8': {'q': 'clean', 'type': 'lp24', 'drive': 5.0, 'lamt': 70.0, 'lrate': 1.0, 'lsync': '1/8', 'lshape': 'sawtooth', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 700.0, 'res': 3.0}, 'Vowel A→U morph': {'q': 'clean', 'type': 'formant', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.3, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 0.0, 'freq': 800.0, 'res': 4.0}, 'Talking pad (LFO vowels)': {'q': 'clean', 'type': 'formant', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.25, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 2.0, 'freq': 900.0, 'res': 5.0}, 'Talking bass': {'q': 'clean', 'type': 'formant', 'drive': 25.0, 'lamt': 55.0, 'lrate': 0.4, 'lsync': '1/4', 'lshape': 'sine', 'env': 0.0, 'erel': 120, 'mix': 100, 'vowel': 1.0, 'freq': 700.0, 'res': 6.0}, 'Robot vowel': {'q': 'clean', 'type': 'formant', 'drive': 40.0, 'lamt': 0.0, 'lrate': 0.2, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 3.0, 'freq': 600.0, 'res': 8.0}, 'Choir ee': {'q': 'clean', 'type': 'formant', 'drive': 0.0, 'lamt': 10.0, 'lrate': 0.3, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 2.0, 'freq': 900.0, 'res': 3.0}, 'Comb flange': {'q': 'clean', 'type': 'comb', 'drive': 0.0, 'lamt': 40.0, 'lrate': 0.15, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 800.0, 'res': 0.8}, 'Metallic resonance': {'q': 'clean', 'type': 'comb', 'drive': 15.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 260.0, 'res': 0.95}, 'Karplus-ish pluck tone': {'q': 'clean', 'type': 'comb', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 440.0, 'res': 0.9}, 'Negative comb hollow': {'q': 'clean', 'type': 'comb', 'drive': 0.0, 'lamt': 25.0, 'lrate': 0.35, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1200.0, 'res': -0.8}, 'Comb sweep 2 bars': {'q': 'clean', 'type': 'comb', 'drive': 0.0, 'lamt': 70.0, 'lrate': 0.25, 'lsync': '2 bars', 'lshape': 'triangle', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 500.0, 'res': 0.85}, 'Notch sweeper': {'q': 'clean', 'type': 'notch', 'drive': 0.0, 'lamt': 45.0, 'lrate': 0.2, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1500.0, 'res': 3.0}, 'Peak boost sweeper': {'q': 'clean', 'type': 'peak', 'drive': 0.0, 'lamt': 50.0, 'lrate': 0.3, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 1100.0, 'res': 2.4}, 'Lo-fi muffle': {'q': 'clean', 'type': 'lp12', 'drive': 20.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 2800.0, 'res': 0.8}, 'Sub only': {'q': 'clean', 'type': 'lp24', 'drive': 0.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 120.0, 'res': 0.9}, 'Rumble remover': {'q': 'clean', 'type': 'hp24', 'drive': 0.0, 'lamt': 0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0, 'erel': 120, 'mix': 100, 'vowel': 1, 'freq': 35.0, 'res': 0.707}, 'Brightness (HP shelf-ish)': {'q': 'clean', 'type': 'hp12', 'drive': 0.0, 'lamt': 0.0, 'lrate': 0.5, 'lsync': 'free', 'lshape': 'sine', 'env': 0.0, 'erel': 120.0, 'mix': 35.0, 'vowel': 1, 'freq': 3000.0, 'res': 0.7}}
for kind, pres in (("filter2", F2_PRE), ("afilt", AF_PRE)):
    for nm, pp in pres.items():
        L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(pp)}])], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-4 and -40 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > AL_RT
        check("%s_preset_%s_works (level dB vs dry)" % (kind, nm.replace(' ', '_')), good, lv)

# task NB FX run 40: the Hall reverb (lane L's SND-13), every preset of the page (sndHallP defaults + ND('hall')'s overrides)
def HP(**o):
    d = dict(mode='hall',size=1,decay=2.8,pdl=20,damp=7000,lowcut=80,diff=70,mod=35,rate=.6,shim=0,freeze=0,duck=0,width=100,mix=30,out=0); d.update(o); return d
HALL_PRE = {"Warm hall": HP(), "Concert hall": HP(size=1.2, decay=3.2, pdl=25, damp=6000, mix=28), "Cathedral": HP(size=1.8, decay=9, pdl=40, damp=3800, mod=50, mix=34),
 "Small room": HP(size=.55, decay=.7, pdl=5, damp=8000, diff=55, mod=15, mix=22), "Bright plate": HP(mode='plate', size=1, decay=2, pdl=0, damp=12000, diff=85, mod=30, mix=26),
 "Vocal plate": HP(mode='plate', size=.9, decay=1.6, pdl=12, damp=9000, lowcut=180, mix=22), "Snare plate": HP(mode='plate', size=.7, decay=1.1, pdl=0, damp=11000, mix=30),
 "Shimmer pad": HP(size=1.4, decay=7, pdl=30, damp=9000, mod=60, shim=55, mix=40), "Ducked bloom": HP(size=1.3, decay=4.5, pdl=15, duck=70, mix=45),
 "Dark drone": HP(size=1.7, decay=14, damp=2200, lowcut=120, mod=55, mix=45), "Wide and short": HP(size=.8, decay=1.4, width=170, mix=25),
 "Psy lead hall": dict(decay=1.8, pdl=26, size=55, damp=8000, lowcut=400, width=100, mix=18)}
for nm, pp in HALL_PRE.items():
    L, R, info = render([track("a", "mix.wav", [{"type": "hall", "p": dict(pp)}])], 2 * SR)
    lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > AL_RT
    check("hall_preset_%s_works (level dB vs dry)" % nm.replace(' ', '_'), good, lv)
Ht, _, _ = render([track("a", "imp.wav", [{"type": "hall", "p": HP(decay=3, mix=100)}])], 2 * SR)
check("hall_rings_after_a_burst (dB of 0.5-1 s)", db(rms(Ht, SR // 2, SR)) > -60, db(rms(Ht, SR // 2, SR)))

# task NB FX run 40: lane L's SND-14 Diffusion and Duck on the Echo delay
E0, _, _ = render([track("a", "imp.wav", [{"type": "delay", "p": dict(time=.25, feedback=50, mix=100, diff=0)}])], 2 * SR)
E1, _, _ = render([track("a", "imp.wav", [{"type": "delay", "p": dict(time=.25, feedback=50, mix=100, diff=100)}])], 2 * SR)
spread_n = lambda x: (lambda seg: sum(1 for v in seg if abs(v) > 0.1 * max(abs(u) for u in seg)))(x[int(.75 * SR) - 2000:int(.75 * SR) + 4000])
check("echo_diffusion_smears_the_repeats (frames over -20 dB around the 3rd repeat, diff 100 / diff 0)", spread_n(E1) > 2 * spread_n(E0), spread_n(E1) / max(1, spread_n(E0)))
D0, _, _ = render([track("a", "pad.wav", [{"type": "delay", "p": dict(time=.25, feedback=40, mix=100, duck=0)}])], 2 * SR)
D1, _, _ = render([track("a", "pad.wav", [{"type": "delay", "p": dict(time=.25, feedback=40, mix=100, duck=80)}])], 2 * SR)
wetdb = lambda x: db(rms([x[i] - pad[i] for i in range(SR // 2, int(1.5 * SR))]))
check("echo_duck_lowers_the_repeats_under_a_pad (dB)", wetdb(D1) - wetdb(D0) < -6, wetdb(D1) - wetdb(D0))

# task NB FX run 41: lane L's SND-14 on the Timeless delay (Diffusion, Duck, Tape, the Hi-Fi ADAA drive; Hi-Fi reaches the engine as p._sq)
TD = lambda **o: dict(dict(sync='free', time=.25, feedback=45, mix=28, lowcut=180, highcut=4500, drive=35, wow=30, rate=.6, width=60, ping=False), **o)
TD_PRE = {"Warm tape": TD(sync='1/4 dotted'), "Ping-pong 1/8": TD(sync='1/8', feedback=50, mix=30, lowcut=250, highcut=8000, drive=10, wow=5, rate=.8, width=100, ping=True),
 "Dub space": TD(sync='1/4', feedback=78, mix=35, lowcut=300, highcut=2500, drive=55, wow=40, rate=.35, width=80), "Slapback": TD(time=.09, feedback=10, mix=30, lowcut=100, highcut=9000, drive=20, wow=10, rate=1, width=20),
 "Wide shimmer": TD(sync='1/8 dotted', feedback=65, mix=32, lowcut=900, highcut=14000, drive=0, wow=60, rate=3.5, width=100, ping=True)}
for nm, pp in TD_PRE.items():
    for ex, tag in ((dict(_sq='classic'), 'classic'), (dict(_sq='clean', diff=60, tape=50, duck=40), 'hifi_all_new_knobs')):
        L, R, info = render([track("a", "mix.wav", [{"type": "tdelay", "p": dict(pp, **ex)}])], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > AL_RT
        check("tdelay_preset_%s_%s_works (level dB vs dry)" % (nm.replace(' ', '_'), tag), good, lv)
T0, _, _ = render([track("a", "mix.wav", [{"type": "tdelay", "p": TD()}])], 2 * SR)
T0b, _, _ = render([track("a", "mix.wav", [{"type": "tdelay", "p": TD(diff=0, tape=0, duck=0, _sq='classic')}])], 2 * SR)
check("tdelay_new_knobs_at_0_classic_is_the_old_sound (max diff)", max(abs(a - b) for a, b in zip(T0, T0b)) == 0, max(abs(a - b) for a, b in zip(T0, T0b)))
Ti0, _, _ = render([track("a", "imp.wav", [{"type": "tdelay", "p": TD(mix=100, wow=0, drive=0, diff=0)}])], 2 * SR)
Ti1, _, _ = render([track("a", "imp.wav", [{"type": "tdelay", "p": TD(mix=100, wow=0, drive=0, diff=100)}])], 2 * SR)
sp = lambda x: (lambda seg: sum(1 for v in seg if abs(v) > 0.1 * max(1e-9, max(abs(u) for u in seg))))(x[int(.5 * SR) - 2000:int(.5 * SR) + 6000])
check("tdelay_diffusion_smears_the_repeats (frames over -20 dB around the 2nd repeat, 100 / 0)", sp(Ti1) > 2 * sp(Ti0), sp(Ti1) / max(1, sp(Ti0)))
# Tape darkens the repeats: the 8 kHz content of the wet tail drops
wav_write(os.path.join(OUT, 'noiseb.wav'), [0.3 * (rnd.random() * 2 - 1) if i < SR // 10 else 0.0 for i in range(2 * SR)])
def hf(x, a, b): return rms([x[i] - x[i - 1] for i in range(a, b)])
Tt0, _, _ = render([track("a", "noiseb.wav", [{"type": "tdelay", "p": TD(mix=100, wow=0, drive=0, highcut=20000, lowcut=20, feedback=60, tape=0)}])], 2 * SR)
Tt1, _, _ = render([track("a", "noiseb.wav", [{"type": "tdelay", "p": TD(mix=100, wow=0, drive=0, highcut=20000, lowcut=20, feedback=60, tape=100)}])], 2 * SR)
tr = lambda x: db(hf(x, int(.55 * SR), int(1.3 * SR))) - db(rms(x, int(.55 * SR), int(1.3 * SR)))
check("tdelay_tape_darkens_the_repeats (top-end tilt dB, tape 100 minus 0)", tr(Tt1) - tr(Tt0) < -1.5, tr(Tt1) - tr(Tt0))
Td0, _, _ = render([track("a", "pad.wav", [{"type": "tdelay", "p": TD(mix=100, duck=0)}])], 2 * SR)
Td1, _, _ = render([track("a", "pad.wav", [{"type": "tdelay", "p": TD(mix=100, duck=80)}])], 2 * SR)
check("tdelay_duck_lowers_the_repeats_under_a_pad (dB)", wetdb(Td1) - wetdb(Td0) < -6, wetdb(Td1) - wetdb(Td0))
Th, _, _ = render([track("a", "loud.wav", [{"type": "tdelay", "p": TD(mix=100, drive=100, feedback=95, tape=100, _sq='clean')}])], 10 * SR)
check("tdelay_hifi_drive_100_feedback_95_tape_100_stays_bounded (peak)", all(math.isfinite(v) for v in Th) and max(abs(v) for v in Th) < 4, max(abs(v) for v in Th))
Tc, _, _ = render([track("a", "mix.wav", [{"type": "tdelay", "p": TD(_sq='clean', drive=60)}])], 2 * SR)
Tk, _, _ = render([track("a", "mix.wav", [{"type": "tdelay", "p": TD(_sq='classic', drive=60)}])], 2 * SR)
check("tdelay_hifi_switch_changes_the_drive_path (max diff)", max(abs(a - b) for a, b in zip(Tc, Tk)) > 1e-4, max(abs(a - b) for a, b in zip(Tc, Tk)))

# task NB FX run 41: lane L's SND-15 on the Space reverb (Duck, Pre-delay sync, the two forms). Since its rebuild on the
# reverbs' ring (dsp/al_ring.h, docs/reverb-ring.md; its own checks: build/alringcheck) 'classic' is the light form (16
# lines, echoes off two walls) and 'clean' the full one (32 lines); both have the room's first echoes.
RV = lambda **o: dict(dict(decay=2.2, predelay=15, damp=6000, lowcut=120, mix=25), **o)
for tag, ex in (("classic", dict(_sq='classic')), ("hifi", dict(_sq='clean')), ("hifi_duck_sync", dict(_sq='clean', duck=60, psync='1/16'))):
    L, R, info = render([track("a", "mix.wav", [{"type": "reverb", "p": RV(**ex)}])], 2 * SR)
    lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
    # half the usual margin, from the days of the convolution (14 to 25 x real time on a 2-core check machine, task NB FX
    # run 46); the ring runs about 60 x real time, the margin stays where it was
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > AL_RT * .5
    check("reverb_%s_works (level dB vs dry)" % tag, good, lv)
# The two forms are as loud as each other. A 1 kHz burst (imp.wav) hears one narrow band of a reverb, whose level differs by
# 2 dB and more between the forms; one click hears every band.
wav_write(os.path.join(OUT, 'click.wav'), [0.8 if i == 100 else 0.0 for i in range(2 * SR)])
Rc, _, _ = render([track("a", "click.wav", [{"type": "reverb", "p": RV(mix=100, predelay=0, lowcut=20, _sq='classic')}])], 3 * SR)
Rh, _, _ = render([track("a", "click.wav", [{"type": "reverb", "p": RV(mix=100, predelay=0, lowcut=20, _sq='clean')}])], 3 * SR)
tl = db(rms(Rh, SR // 10, 2 * SR)) - db(rms(Rc, SR // 10, 2 * SR))   # the click itself is over long before 0.1 s
check("reverb_hifi_tail_has_the_plain_tails_level (dB, 0.1-2 s)", abs(tl) < 1.5, tl)
wt = lambda x: [x[i] - 0.5 * (imp[i] if i < len(imp) else 0.0) for i in range(len(x))]
first = lambda x, th: next((i for i in range(len(x)) if abs(x[i]) > th), -1)
Rs, _, _ = render([track("a", "imp.wav", [{"type": "reverb", "p": RV(mix=100, predelay=0, lowcut=20, psync='1/8', _sq='clean')}])], 3 * SR, bpm=120)
ws = wt(Rs); on = first(ws[int(.02 * SR):], 0.02) + int(.02 * SR)
check("reverb_predelay_sync_1/8_at_120_starts_250ms_late (ms)", 245 <= on * 1000 / SR <= 275, on * 1000 / SR)
npad = [0.3 * (rnd.random() * 2 - 1) for i in range(2 * SR)]; wav_write(os.path.join(OUT, 'npad.wav'), npad)   # broadband: a random impulse's level at one tone varies
Rd0, _, _ = render([track("a", "npad.wav", [{"type": "reverb", "p": RV(mix=100, duck=0)}])], 2 * SR)
Rd1, _, _ = render([track("a", "npad.wav", [{"type": "reverb", "p": RV(mix=100, duck=80)}])], 2 * SR)
# task NB (5 Dec): since the grid hold (alengine 0.67) a grid device's output, dry included, comes one quantum late (the engine
# compensates it): find the dry's lag on the plain render and subtract the dry there (builds 4 and 5 stopped on this check).
# (The rebuilt reverb is no grid device and has no latency: the lag found is 0. The search stays, it costs nothing.)
rlag = max(range(0, 600), key=lambda s: sum(Rd0[i + s] * npad[i] for i in range(SR // 2, SR // 2 + 4000)))
rwet = lambda x: db(rms([x[i + rlag] - 0.5 * npad[i] for i in range(SR // 2, int(1.5 * SR))]))   # the dry is 1 - mix/200
check("reverb_duck_lowers_the_tail_under_a_pad (dB)", rwet(Rd1) - rwet(Rd0) < -6, rwet(Rd1) - rwet(Rd0))

# task NB FX run 41: Fractal ('crk', dev_crk.h; its own checks: build/alcrkcheck) through the bus graph, three presets of the page
CRK = lambda **o: dict(dict(ns=4, l1=100, l2=100, l3=100, l4=100, l5=100, l6=100, l7=100, l8=100, spd=35, len=45, shp=15, sm=.6, sw=0, rl=0, rt=0, seed=1, mix=100, spr=0, dep=0, pha=0, phr=.3, phf=40, md='p'), **o)
for nm, pp in (("pump4", CRK(md='s', ns=4, spd=15, len=70, shp=45, sm=2)), ("tg16", CRK(ns=8, l1=100, l2=60, l3=100, l4=0, l5=100, l6=60, l7=0, l8=100, spd=35, len=60, shp=20, sm=1)),
               ("phgrowl", CRK(ns=3, l1=100, l2=35, l3=70, spd=72, len=40, shp=5, sm=0, pha=70, phr=.35, phf=65))):
    L, R, info = render([track("a", "mix.wav", [{"type": "crk", "p": pp}])], 2 * SR)
    lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R)
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -30 < lv < 6 and pk < 3.0 and info["timesRealTime"] > AL_RT and max(abs(a - b) for a, b in zip(L, mixL)) > 0.05
    check("crk_preset_%s_works (level dB vs dry)" % nm, good, lv)

# task NB FX run 42: the Bounce Delay and the Vector Delay (dev_dly2.h), every preset of the page on the drum-and-chord mix
BD0 = dict(time=500, sync='1/4', fit='first', shape='faster', bounce=70, taps=10, decay=22, pan=60, fb=0, tone=9000, mix=35)
BD_PRE = {"ball": {}, "bar": dict(sync='1 bar', fit='round', taps=12, bounce=78), "ratchet": dict(bounce=50, taps=6, decay=15), "rise": dict(shape='slower', sync='1/2', fit='round', taps=10, decay=30),
          "ping": dict(pan=100, taps=8, bounce=80, sync='1/8 dotted'), "even": dict(shape='steady', taps=3, sync='1/8', fb=45, decay=35, pan=40), "marble": dict(sync='free', time=140, bounce=82, taps=16, decay=18, tone=6000)}
VD0 = dict(num=6, sc=100, spd=100, mix=35, time=250, sync='1/8 dotted', glide=0, fb=45, damp=True, pitch=0, fine=0, rec=False, rev=False, pan=0, gain=80, cut=7000, q=.7, ft='lp', ax=100, ay=50, ad=35, as_=0, am=0,
           tx='pan', ty='cut', td='time', ts='off', tm='off', psc='free', mot='f', grav=30, mag=0, cen=40, drag=0, flow=50, det=30, dri=30, mass=1, rm=30, chg=50, kick=50, seed=1, em=False, erate='1/4',
           burst=1, life=2, skip=0, fade=50, fsh=0, ea=90, ew=60, ex=0, ey=0, x0=0, x1=1, y0=0, y1=1)
VD0['as'] = VD0.pop('as_')
VD_PRE = {"cloud": {}, "orbit": dict(num=3, sync='1/8', fb=55, ad=15, cen=60, grav=10, ay=35), "wide": dict(num=4, sync='free', time=95, fb=15, mix=40, ad=25, ay=20, spd=60),
          "still": dict(num=8, spd=0, sync='1/4', ad=100, fb=30, ay=40, seed=7), "river": dict(mot='w', num=7, glide=120, sync='1/8', fb=50, ad=20, **{'as': 15}, ts='pitch', flow=60, dri=45),
          "rise": dict(pitch=12, rec=True, fb=62, num=5, sync='1/4', cut=9000, ad=20, mix=40), "fall": dict(pitch=-5, rec=True, fb=60, num=4, sync='1/8 dotted', ad=10),
          "fifth": dict(pitch=7, rec=False, fb=40, num=5, sync='1/8', ad=30), "chime": dict(num=8, ay=50, ty='pitch', psc='major pentatonic', tx='pan', td='time', ad=45, fb=35, sync='1/8', cut=12000),
          "back": dict(rev=True, num=6, sync='1/4', fb=35, ad=20, mix=45), "burst": dict(em=True, erate='1/4', burst=2, life=2, fade=60, num=8, kick=60, ew=120, sync='1/8', fb=40, ad=40, cen=20, grav=0),
          "sprink": dict(em=True, erate='1/8', burst=1, life=1.5, fade=70, fsh=-40, num=10, kick=70, ew=300, sync='1/16', fb=30, ad=60, cen=0, grav=0, drag=20),
          "comb": dict(num=10, sync='free', time=14, fb=78, damp=False, ad=60, am=50, tm='gain', cut=14000, mix=45, spd=40), "chorus": dict(num=8, sync='free', time=22, glide=60, fb=10, ad=25, mix=50, cut=16000, spd=140, ay=0, ty='off')}
for kind, base, pres in (("bdelay", BD0, BD_PRE), ("vdelay", VD0, VD_PRE)):
    for nm, o in pres.items():
        L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(base, **o)}])], 3 * SR)
        lv = db(rms(L[:2 * SR])) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L[:2 * SR], mixL) < 4 and info["timesRealTime"] > AL_RT and wet > 0.01
        check("%s_preset_%s_works (level dB vs dry)" % (kind, nm), good, lv)
# the knobs act as named: a click in, the repeats come out where the taps say; feedback 100 % stays bounded for 10 s
imp = [0.0] * (2 * SR); imp[100] = 0.8; wav_write(os.path.join(OUT, 'imp.wav'), imp)
L, _, _ = render([track("a", "imp.wav", [{"type": "bdelay", "p": dict(BD0, sync='free', time=250, shape='steady', taps=3, decay=0, pan=0, mix=100)}])], 2 * SR)
hits = [100 + k * int(0.25 * SR) for k in (1, 2, 3)]
check("bdelay_steady_250ms_taps_land_on_time (smallest peak)", min(peak_near(L, h - 200, 20) for h in hits) > 0.2 and abs(L[100]) < 0.05, min(peak_near(L, h - 200, 20) for h in hits))
L1, _, _ = render([track("a", "mix.wav", [{"type": "bdelay", "p": dict(BD0, sync='1/16', bounce=95, taps=24, fb=80, decay=0, mix=100)}])], 10 * SR)
check("bdelay_feedback_80_stays_bounded_10s (peak)", max(abs(v) for v in L1) < 4 and all(math.isfinite(v) for v in L1), max(abs(v) for v in L1))
V1, _, _ = render([track("a", "mix.wav", [{"type": "vdelay", "p": dict(VD0, fb=100, num=16, rec=True, pitch=12, damp=False, mix=100)}])], 10 * SR)
check("vdelay_feedback_100_recycle_16_voices_stays_bounded_10s (peak)", max(abs(v) for v in V1) < 4 and all(math.isfinite(v) for v in V1), max(abs(v) for v in V1))
Va, _, _ = render([track("a", "n900.wav", [{"type": "vdelay", "p": dict(VD0, num=1, spd=0, fb=0, mix=100, pitch=0, ft='off', ax=0, ay=0, ad=0)}])], 2 * SR)
Vb, _, _ = render([track("a", "n900.wav", [{"type": "vdelay", "p": dict(VD0, num=1, spd=0, fb=0, mix=100, pitch=12, ft='off', ax=0, ay=0, ad=0)}])], 2 * SR)
def zc(x, a, b): return sum(1 for i in range(a, b) if (x[i - 1] < 0) != (x[i] < 0)) / ((b - a) / SR) / 2
check("vdelay_pitch_12_doubles_a_900Hz_tone (Hz)", abs(zc(Va, SR, 2 * SR) - 900) < 30 and abs(zc(Vb, SR, 2 * SR) - 1800) < 60, zc(Vb, SR, 2 * SR))
Vm, _, _ = render([track("a", "mix.wav", [{"type": "vdelay", "p": dict(VD0, mix=0)}])], 2 * SR)
check("vdelay_mix_0_is_the_dry_sound (max diff)", max(abs(a - b) for a, b in zip(Vm, mixL)) < 1e-5, max(abs(a - b) for a, b in zip(Vm, mixL)))
X1, _, _ = render([track("a", "mix.wav", [{"type": "vdelay", "p": dict(VD0, em=True, erate='1/8', burst=2)}])], 3 * SR)
X2, _, _ = render([track("a", "mix.wav", [{"type": "vdelay", "p": dict(VD0, em=True, erate='1/8', burst=2)}])], 3 * SR)
check("vdelay_emitter_renders_identically_twice (max diff)", max(abs(a - b) for a, b in zip(X1, X2)) == 0, max(abs(a - b) for a, b in zip(X1, X2)))

# task NB FX run 43: Saturate and the Drive (dev_sat.h; its own checks: build/alsatcheck) through the bus graph, Hi-Fi on and off
def SP(**o):
    d = dict(m1='tube', m2='tube', m3='tube', x1=150, x2=2500, d1=20, d2=20, d3=20, l1=0, l2=0, l3=0, bias=0, tone=20000, mix=100, out=0, _sq='clean'); d.update(o); return d
SAT_PRE = {"init": SP(), "tape": SP(m1='tape', m2='tape', m3='tape', d1=25, d2=18, d3=10, tone=12000, mix=70), "psy": SP(m1='soft', m2='diode', m3='fold', d1=15, d2=50, d3=20, l3=-6, bias=20, mix=85),
           "rect": SP(m1='tube', m2='rectify', m3='tube', d1=10, d2=35, d3=10, mix=60, _sq='classic'), "dark": SP(m1='fuzz', m2='fuzz', m3='fuzz', d1=40, d2=40, d3=40, tone=3500)}
DRV_PRE = {"tape_warmth": dict(drive=15, mix=100), "parallel_crunch": dict(drive=65, mix=35, mode='clip'), "destruction": dict(drive=100, mix=100, mode='fold', _sq='clean'), "old_project": dict(drive=30)}
for kind, pres in (("sat", SAT_PRE), ("drive", DRV_PRE)):
    for nm, pp in pres.items():
        L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(pp)}])], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
        # High quality (p._sq 'clean') runs the curves at 4x since 23 Dec 2026 (task SE1): half the speed margin there
        rt = AL_RT * (.5 if pp.get("_sq") == "clean" else 1)
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -24 < lv < 16 and pk < 3.0 and info["timesRealTime"] > rt and wet > 0.01
        check("%s_preset_%s_works (level dB vs dry)" % (kind, nm), good, lv)

# task NB FX run 44: the Convolution reverb (dev_conv.h; its own checks: build/alconvcheck) through the bus graph, True stereo off and on
def CVP(t, dec, pd, sz, dmp, lc, w, mix, ts): return dict(type=t, decay=dec, pdel=pd, size=sz, damp=dmp, lowcut=lc, width=w, mix=mix, out=0, src='gen', irName='', ts=ts)
CONV_PRE = {"small": ("room", .5, 2, 25, 9000, 200, 90, 22), "hall": ("hall", 2.4, 18, 60, 8000, 120, 100, 28), "spring": ("spring", 1.6, 0, 40, 6500, 260, 90, 24), "wash": ("ambient", 14, 80, 100, 4000, 180, 100, 55)}
for nm, a in CONV_PRE.items():
    for ts in (False, True):
        L, R, info = render([track("a", "mix.wav", [{"type": "conv", "p": CVP(*a, ts)}])], 2 * SR)
        rt_floor = AL_RT / (8 if a[1] > 10 else 4 if ts else 2)   # a 15 s impulse (and True stereo's four of them) costs more; the 2 s render also pays its build
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(x - y) for x, y in zip(L, mixL))
        good = all(math.isfinite(v) for v in L + R) and rms(R) > 1e-3 and -12 < lv < 12 and pk < 3.0 and clicks(L, mixL) < 4 and info["timesRealTime"] > rt_floor and wet > 0.01
        check("conv_preset_%s%s_works (level dB vs dry)" % (nm, "_true_stereo" if ts else ""), good, lv)

# task NB FX run 45: the spectral three (dev_stft.h; their own checks: build/alstftcheck) through the bus graph (2048 frames late:
# the page's fxLat sends that to delay compensation, so the engine reports none)
STFT_PRE = {"reson_voc": dict(depth=55, sel=1, sharp=8, lo=150, hi=12000, att=8, rel=120, max=12, mode='hard'),
            "reson_hard": dict(depth=85, sel=1.8, sharp=5, lo=100, hi=14000, att=4, rel=80, max=24, mode='hard'),
            "pshift_up12": dict(pitch=12, formant=0, keep=True, fine=0, mix=100), "pshift_giant": dict(pitch=-7, formant=-6, keep=False, fine=0, mix=100),
            "pcorr_hard": dict(scaleN='chrom', key=0, speed=1, amount=100, keep=False, tune=0, cus=False),
            "pcorr_major": dict(scaleN='major', key=0, speed=50, amount=100, keep=True, tune=0, cus=False)}
for nm, pp in STFT_PRE.items():
    kind = nm.split("_")[0]
    L, R, info = render([track("a", "mix.wav", [{"type": kind, "p": dict(pp)}])], 2 * SR)
    lv = db(rms(L[2048:])) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -20 < lv < 6 and pk < 3.0 and info["timesRealTime"] > AL_RT and wet > 0.01
    check("%s_preset_works (level dB vs dry)" % nm, good, lv)

# task NB FX run 46: the Voice (dev_voice.h; its own checks: build/alvoicecheck) through the bus graph (D = vxLat frames late:
# the page's fxLat sends that to delay compensation, so the engine reports none)
VP0 = dict(ch='none', corr=0, spd=40, pitch=0, fm=0, nv=1, spr=0, det=0, fsp=0, wd=80, dbl=0, mix=100, tune=0, harm='uni', keep=True, key=0, scaleN='chrom', rg='n')
VOICE_PRE = {"hard": dict(corr=100, spd=0), "giant": dict(ch='giant'), "choir": dict(nv=8, spr=45, det=18, fsp=1.2, wd=100, corr=80, spd=40),
             "chord": dict(nv=6, spr=20, det=10, fsp=.5, wd=100, harm='triad', corr=100, spd=15, scaleN='major'), "pophard": dict(corr=100, spd=0, dbl=35, wd=80)}
for nm, ch in VOICE_PRE.items():
    pp = dict(VP0); pp.update(ch)
    L, R, info = render([track("a", "mix.wav", [{"type": "voice", "p": pp}])], 2 * SR)
    lv = db(rms(L[2048:])) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -20 < lv < 6 and pk < 3.0 and info["timesRealTime"] > AL_RT and wet > 0.01
    check("voice_%s_preset_works (level dB vs dry)" % nm, good, lv)

# task NB FX run 47: the analysis devices (dev_tap.h; their own checks: build/altapcheck and nb_tap_check.py) pass the
# sound bit for bit on a track and on the master, with and without the page's id
L0, R0, _ = render([track("a", "mix.wav", [])], SR)
for ty in ("loud", "spec", "tuner", "measure"):
    L, R, info = render([track("a", "mix.wav", [{"type": ty, "p": {"_nbid": "fx" + ty, "target": -14}}])], SR, master_fx=[{"type": ty, "p": {}}])
    check("%s_passes_the_sound_bit_for_bit (max difference)" % ty, L == L0 and R == R0 and not info.get("skipped"), max(abs(a - b) for a, b in zip(L + R, L0 + R0)))

# task NB FX run 48: the Comb and Resonator (dev_cmb.h, lane L's SND-18a): every preset renders, knobs act as named, it rings on
# after the input stops and then sleeps, a pitch sweep while it rings does not click, Hi-Fi on and off both work
CP = dict(mode='res', chord='single', freq=220, fb=85, damp=8000, spread=20, mod=0, rate=.5, drive=0, mix=50, out=0, _sq='clean')
COMB_PRE = {"init": {}, "metal": dict(freq=110, fb=93, damp=4500, mix=45), "string": dict(freq=196, fb=96, damp=3000, spread=10, mix=60),
            "tube": dict(freq=330, fb=-85, damp=6000), "min7": dict(chord='min7', freq=110, fb=92, damp=5000, spread=30, mix=40),
            "maj7": dict(chord='maj7', freq=220, fb=88, damp=9000, mod=20, rate=.3, mix=35), "power": dict(chord='power', freq=82.4, fb=90, drive=25, mix=45),
            "psy": dict(chord='sus', freq=146.8, fb=94, damp=7000, drive=15, mix=35), "flange": dict(mode='notch', freq=260, fb=70, mod=70, rate=.25, spread=40),
            "sweep": dict(mode='notch', freq=180, fb=-80, mod=90, rate=.15, spread=30), "robot": dict(freq=120, fb=90, damp=12000, mix=55)}
def comb(**kw): d = dict(CP); d.update(kw); return [{"type": "comb", "p": d}]
for nm, pp in COMB_PRE.items():
    for sq in ("clean", "eco"):
        L, R, info = render([track("a", "mix.wav", comb(_sq=sq, **pp))], 2 * SR)
        lv = db(rms(L)) - mix_db; pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -14 < lv < 9 and pk < 3.0 and info["timesRealTime"] > AL_RT and wet > 0.01 and clicks(L, mixL) < 4
        check("comb_%s_%s_preset_works (level dB vs dry)" % (nm, sq), good, lv)
def spec_at(x, hz, a, b):
    re = sum(x[i] * math.cos(2 * math.pi * hz * i / SR) for i in range(a, b)); im = sum(x[i] * math.sin(2 * math.pi * hz * i / SR) for i in range(a, b))
    return math.hypot(re, im) / (b - a)
wav_write(os.path.join(OUT, "noise.wav"), [((i * 1103515245 + 12345) % 65536 / 32768 - 1) * 0.2 for i in range(SR // 2)] + [0.0] * (SR * 7 // 2))
L, R, _ = render([track("a", "noise.wav", comb(freq=200, fb=95, damp=12000, mix=100, spread=0))], 4 * SR)
on, off = spec_at(L, 200, SR // 2, SR // 2 + 9600), spec_at(L, 290, SR // 2, SR // 2 + 9600)
check("comb_rings_at_its_pitch_after_the_input_stops (200 Hz against 290 Hz)", on > 5 * off and rms(L, SR // 2, SR) > 1e-3, on / max(off, 1e-12))
check("comb_dies_away_and_sleeps (last second)", rms(L, 3 * SR) < 1e-6 and all(math.isfinite(v) for v in L), rms(L, 3 * SR))
a = rms(render([track("a", "mix.wav", comb(fb=30, mix=100))], SR)[0]); b = rms(render([track("a", "mix.wav", comb(fb=95, mix=100, damp=20000))], SR)[0])
check("comb_feedback_changes_the_sound (rms 95 % vs 30 %)", abs(db(b) - db(a)) > 0.3 or b != a, db(b) - db(a))
Ln = render([track("a", "mix.wav", comb(mode='notch', fb=90, mix=100))], SR)[0]; Lr = render([track("a", "mix.wav", comb(fb=90, mix=100))], SR)[0]
check("comb_notch_and_resonator_differ", max(abs(x - y) for x, y in zip(Ln, Lr)) > 0.01, max(abs(x - y) for x, y in zip(Ln, Lr)))
dry = render([track("a", "mix.wav", comb(mix=0))], SR)[0]
check("comb_mix_0_is_the_dry_sound (max difference)", max(abs(x - y) for x, y in zip(dry, mixL[:SR])) < 1e-6, max(abs(x - y) for x, y in zip(dry, mixL[:SR])))

# task NB FX run 48: the LFO Shaper (dev_lfosh.h): a preset of each kind renders, a 1/4 gate at 120 bpm opens and closes on the
# beat (from the song's start), pan moves the sound between the sides, the filter darkens, depth 0 passes the sound, no clicks
def sp0(a): return [{"x": a[i], "y": a[i + 1], "c": a[i + 2]} for i in range(0, len(a), 3)]
def shPulse(n, duty, hi, lo):
    a = []
    for k in range(n): x0 = k / n; x1 = x0 + duty / n; a += [x0, hi, 0, x1 - .0001, hi, 0, x1, lo, 0, (k + 1) / n - .0001, lo, 0]
    return sp0(a + [1, lo, 0])
def shSine(n): S8 = 8 * n; return sp0(sum([[k / S8, .5 + .5 * math.sin(2 * math.pi * (k / S8 * n - .25)), 0] for k in range(S8 + 1)], []))
def shSC(n, dep, cv=.55): return sp0(sum([[k / n, 1 - dep, 0, (k + .62) / n, 1, cv] for k in range(n)], []) + [1, 1 - dep, 0])
def shp(tgt, div, pts, depth=100, sm=False, **kw): d = dict(tgt=tgt, rsync=div, rate=1, depth=depth, phase=0, smooth=sm, pts=pts, fbase=16000); d.update(kw); return [{"type": "shaper", "p": d}]
SH_PRE = {"gate8": shp('vol', '1 bar', shPulse(8, .5, 1, 0)), "softgate": shp('vol', '1 bar', shPulse(8, .55, 1, .05), 100, True), "pump": shp('vol', '1 bar', shSC(4, .85)),
          "trem": shp('vol', '1/4', shSine(2), 70, True), "pan": shp('pan', '1 bar', shSine(1), 100, True), "wobble": shp('filter', '1/4', shSine(1), 85, True),
          "free": shp('vol', 'free', shSine(1), 100, True, rate=3)}
for nm, fx in SH_PRE.items():
    L, R, info = render([track("a", "mix.wav", fx)], 2 * SR)
    lv = db(rms(L + R)) - mix_db; pk = max(abs(v) for v in L + R)
    good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -20 < lv < 3 and pk < 3.0 and info["timesRealTime"] > AL_RT and clicks(L, mixL) < 4
    check("shaper_%s_preset_works (level dB vs dry)" % nm, good, lv)
wav_write(os.path.join(OUT, "dc.wav"), [0.5] * (2 * SR))
L, R, _ = render([track("a", "dc.wav", shp('vol', '1/4', shPulse(1, .5, 1, 0)))], 2 * SR)   # a beat = 24000 frames: open for 12000, shut for 12000
check("shaper_quarter_gate_opens_and_shuts_on_the_beat", abs(L[6000] - .5) < 1e-3 and abs(L[18000]) < 1e-3 and abs(L[30000] - .5) < 1e-3 and abs(L[42000]) < 1e-3, [L[6000], L[18000], L[30000], L[42000]])
st = max(abs(L[i + 1] - L[i]) for i in range(len(L) - 1))
check("shaper_gate_edge_is_soft (largest step of a 0.5 DC)", st < 0.05, st)
L, R, _ = render([track("a", "dc.wav", shp('pan', '1 bar', sp0([0, 0, 0, .5, 0, 0, .5001, 1, 0, 1, 1, 0])))], 2 * SR)
check("shaper_pan_moves_the_sound (left then right)", L[10000] > .9 and R[10000] < 1e-3 and L[60000] < 1e-3 and R[60000] > .9, [L[10000], R[10000], L[60000], R[60000]])
Lf = render([track("a", "sin8k.wav", shp('filter', '1 bar', sp0([0, 0, 0, 1, 0, 0]), fbase=16000))], SR)[0]
check("shaper_filter_darkens_an_8kHz_tone (dB)", db(rms(Lf, SR // 2)) - db(rms(sine(8000, 1)[SR // 2:])) < -20, db(rms(Lf, SR // 2)) - db(rms(sine(8000, 1)[SR // 2:])))
L0 = render([track("a", "mix.wav", shp('vol', '1/8', shPulse(1, .5, 1, 0), 0))], SR)[0]
check("shaper_depth_0_passes_the_sound (max difference)", max(abs(a - b) for a, b in zip(L0, mixL)) < 1e-6, max(abs(a - b) for a, b in zip(L0, mixL)))

# task NB FX run 48: the Phase Rotate (dev_lfosh.h): Shift 0 passes the sound; 120 degrees at 50 Hz lags a 50 Hz sine by 120 degrees
# at the same level; turning Shift while it plays does not click
def phase_at(x, hz, a, b):
    re = sum(x[i] * math.cos(2 * math.pi * hz * i / SR) for i in range(a, b)); im = sum(x[i] * math.sin(2 * math.pi * hz * i / SR) for i in range(a, b))
    return math.atan2(im, re), math.hypot(re, im) * 2 / (b - a)
wav_write(os.path.join(OUT, "sin50.wav"), sine(50, 2))
s50 = sine(50, 2)
L0 = render([track("a", "sin50.wav", [{"type": "ftrot", "p": {"deg": 0, "hz": 50}}])], 2 * SR)[0]
check("ftrot_shift_0_leaves_the_sound_alone (max difference; the all-pass sits at 0.45 x the rate, as the page's)", max(abs(a - b) for a, b in zip(L0, s50)) < 3e-3, max(abs(a - b) for a, b in zip(L0, s50)))
for deg in (40, 120, 300):
    L1 = render([track("a", "sin50.wav", [{"type": "ftrot", "p": {"deg": deg, "hz": 50}}])], 2 * SR)[0]
    pa, ma = phase_at(s50, 50, SR, 2 * SR); pb, mb = phase_at(L1, 50, SR, 2 * SR)
    lag = math.degrees(pb - pa) % 360
    check("ftrot_%d_degrees_at_50Hz (measured lag, level ratio)" % deg, abs(lag - deg) < 2 and abs(mb / ma - 1) < .01, [round(lag, 2), round(mb / ma, 4)])
L2 = render([track("a", "mix.wav", [{"type": "ftrot", "p": {"deg": 200, "hz": 80}}])], SR)[0]
check("ftrot_on_the_mix_is_finite_without_clicks", all(math.isfinite(v) for v in L2) and clicks(L2, mixL) < 4, clicks(L2, mixL))

# task NB FX run 51: Clouds (dev_cld.h, lane L's SND-19) through the engine's registry: the presets render at a sane level, Mix 0
# is the dry sound, the same song renders the same grains twice (playback = bounce), no clicks (its own check: build/alcldcheck)
CLP = dict(freeze=0, pos=400, size=120, dens=20, pitch=0, scat=30, pj=0, rev=0, smooth=80, chaos=50, spread=70, fb=20, mix=50, out=0, _sq='clean', _nbid='fx3')
def clouds(**kw): d = dict(CLP); d.update(kw); return [{"type": "clouds", "p": d}]
for nm, pp in {"init": {}, "pad": dict(size=300, dens=30, scat=50, smooth=100, fb=45, mix=70), "dust": dict(size=25, dens=60, scat=70, chaos=100, smooth=50, mix=40),
               "up": dict(pitch=12, size=250, dens=24, scat=20, fb=55, smooth=100, mix=45), "rev": dict(rev=100, pos=900, size=420, dens=10, scat=20, smooth=100, fb=50, mix=60),
               "stut": dict(pos=120, size=60, dens=8, scat=0, chaos=0, smooth=30, spread=0, fb=0, mix=60)}.items():
    for sq in ("clean", "eco"):
        L, R, info = render([track("a", "mix.wav", clouds(_sq=sq, **pp))], 2 * SR)
        lv = db(rms(L, SR // 2)) - db(rms(mixL, SR // 2)); pk = max(abs(v) for v in L + R); wet = max(abs(a - b) for a, b in zip(L, mixL))
        good = all(math.isfinite(v) for v in L + R) and rms(L) > 1e-3 and -14 < lv < 9 and pk < 3.0 and info["timesRealTime"] > AL_RT and wet > 0.01 and clicks(L, mixL) < 4
        check("clouds_%s_%s_preset_works (level dB vs dry)" % (nm, sq), good, lv)
dry = render([track("a", "mix.wav", clouds(mix=0))], SR)[0]
check("clouds_mix_0_is_the_dry_sound (max difference)", max(abs(x - y) for x, y in zip(dry, mixL[:SR])) < 1e-6, max(abs(x - y) for x, y in zip(dry, mixL[:SR])))
A = render([track("a", "mix.wav", clouds(mix=100))], SR)[0]; B = render([track("a", "mix.wav", clouds(mix=100))], SR)[0]
check("clouds_renders_the_same_grains_twice (playback = bounce)", A == B, max(abs(x - y) for x, y in zip(A, B)))

# task NB N2 rest (4 Dec): lane C's Multi Shaper 'ftms' (FT-F17) and Step FX 'ftsf' (FT-F19) in 421Brain: they work (streamline N5)
def flat(y): return [{"x": 0, "y": y, "c": 0}, {"x": 1, "y": y, "c": 0}]
def MS(**kw):
    p = dict(cyc="1", depth=100, soft=2, phase=0, res=.8, smooth=True, on_flt=False, on_pan=False, on_wid=False, on_crs=False); p.update(kw)
    return [{"type": "ftms", "p": p}]
L, R, _ = render([track("a", "mix.wav", MS())], SR)
check("ftms_all_curves_off_leaves_the_sound_alone (max difference)", max(abs(a - b) for a, b in zip(L, mixL[:SR])) < 1e-6, max(abs(a - b) for a, b in zip(L, mixL[:SR])))
L, _, _ = render([track("a", "sin8k.wav", MS(on_flt=True, pts_flt=flat(0)))], SR)
check("ftms_filter_curve_down_closes_the_filter (dB on 8 kHz)", db(rms(L, SR // 4)) - db(rms(sine(8000, 1), SR // 4)) < -30, db(rms(L, SR // 4)) - db(rms(sine(8000, 1), SR // 4)))
s8 = sine(8000, 1)
L, R, _ = render([track("a", "sin8k.wav", MS(cyc="1/2", on_flt=True, pts_flt=[{"x": 0, "y": .15, "c": .4}, {"x": .98, "y": 1, "c": 0}, {"x": 1, "y": 1, "c": 0}]))], SR)
d1 = db(rms(L, SR // 50, SR // 8)) - db(rms(s8, SR // 50, SR // 8)); d2 = db(rms(L, 8 * SR // 10, 19 * SR // 20)) - db(rms(s8, 8 * SR // 10, 19 * SR // 20))
check("ftms_filter_moves_over_the_cycle_locked_to_the_song (dB start, dB end on 8 kHz)", d1 < d2 - 20 and all(math.isfinite(v) for v in L), [round(d1, 2), round(d2, 2)])
L, R, _ = render([track("a", "pad.wav", MS(on_pan=True, pts_pan=flat(0)))], SR)
check("ftms_pan_curve_left_moves_the_sound_left (rms L, rms R)", rms(R, SR // 4) < 1e-4 and rms(L, SR // 4) > 1.3 * rms(pad, SR // 4, SR), [round(rms(L, SR // 4), 4), round(rms(R, SR // 4), 6)])
L, R, _ = render([track("a", "stereo.wav", MS(on_wid=True, pts_wid=flat(0)))], SR)
check("ftms_width_curve_0_is_mono (max L-R)", max(abs(a - b) for a, b in zip(L[SR // 4:], R[SR // 4:])) < 1e-6, max(abs(a - b) for a, b in zip(L[SR // 4:], R[SR // 4:])))
A = render([track("a", "mix.wav", MS(on_crs=True, pts_crs=flat(1), on_pan=True, on_wid=True, on_flt=True))], SR)[0]
B = render([track("a", "mix.wav", MS(on_crs=True, pts_crs=flat(1), on_pan=True, on_wid=True, on_flt=True))], SR)[0]
check("ftms_crush_works_and_renders_the_same_twice (difference to dry, peak)", A == B and max(abs(a - b) for a, b in zip(A, mixL)) > .01 and max(abs(v) for v in A) < 2, [round(max(abs(a - b) for a, b in zip(A, mixL)), 4), round(max(abs(v) for v in A), 4)])

def SF(steps, **kw):
    p = dict(div="16", mix=100, steps=[{"t": t, "a": a} for t, a in steps] + [{"t": 0, "a": .6}] * (16 - len(steps))); p.update(kw)
    return [{"type": "ftsf", "p": p}]
L, _, _ = render([track("a", "mix.wav", SF([]))], SR)
check("ftsf_all_steps_empty_leaves_the_sound_alone (max difference)", max(abs(a - b) for a, b in zip(L, mixL[:SR])) < 1e-6, max(abs(a - b) for a, b in zip(L, mixL[:SR])))
L, _, _ = render([track("a", "pad.wav", SF([(3, 1)] * 16))], SR)
check("ftsf_gate_on_every_step_cuts_the_sound (dB)", db(rms(L, SR // 4)) - db(rms(pad, SR // 4, SR)) < -6, db(rms(L, SR // 4)) - db(rms(pad, SR // 4, SR)))
for nm, ty in (("stutter", 1), ("reverse", 2), ("crush", 4)):
    A = render([track("a", "mix.wav", SF([(ty, .8), (0, .6), (0, .6), (0, .6)] * 4))], 2 * SR)[0]
    B = render([track("a", "mix.wav", SF([(ty, .8), (0, .6), (0, .6), (0, .6)] * 4))], 2 * SR)[0]
    wet = max(abs(a - b) for a, b in zip(A, mixL)); pk = max(abs(v) for v in A)
    check("ftsf_%s_steps_work_and_render_the_same_twice (difference to dry, peak)" % nm, A == B and wet > .01 and pk < 2 and all(math.isfinite(v) for v in A), [round(wet, 4), round(pk, 4)])

# task NB (7 Dec, alengine 1.16): Compressor v2 ('comp'): Knee, Detector, Sidechain high-pass and Mix act as named
def CMP(**kw):
    p = dict(threshold=-24, ratio=8, attack=5, release=100, makeup=0, knee=0, rms=0, hpf=20, mix=100); p.update(kw)
    return [{"type": "comp", "p": p}]
wav_write(os.path.join(OUT, 'sin1k_m26.wav'), sine(1000, 1, 10 ** (-26 / 20) * math.sqrt(2) * 0.999))
def lvl(src, **kw): return db(rms(render([track("a", src, CMP(**kw))], SR)[0], SR // 2))
src_db = db(rms(sine(1000, 1, 10 ** (-26 / 20) * math.sqrt(2) * 0.999), SR // 2))
hard, soft = lvl('sin1k_m26.wav', threshold=-20, knee=0), lvl('sin1k_m26.wav', threshold=-20, knee=24)
auto_ = 0.6 * 20 * (1 - 1 / 8)   # the automatic make-up at threshold -20, ratio 8
check("comp_knee_24_compresses_just_below_the_threshold_where_0_does_not (dB vs input less the auto make-up: hard, soft)", abs(hard - src_db - auto_) < .3 and soft < hard - 1, [round(hard - src_db - auto_, 2), round(soft - src_db - auto_, 2)])
wet100 = db(rms(render([track("a", "loud.wav", CMP(threshold=-30, ratio=20))], SR)[0], SR // 2, SR - 2000))
wet0 = db(rms(render([track("a", "loud.wav", CMP(threshold=-30, ratio=20, mix=0))], SR)[0], SR // 2, SR - 2000))
check("comp_mix_0_is_the_dry_sound_and_100_compresses (dB: mix 0 vs dry, mix 100 vs dry)", abs(wet0 - db(rms(loud, SR // 2, SR - 2000))) < .1 and wet100 < wet0 - 10, [round(wet0 - db(rms(loud, SR // 2, SR - 2000)), 2), round(wet100 - wet0, 2)])
b20 = db(rms(render([track("a", "sin100.wav", CMP(threshold=-30, ratio=20))], SR)[0], SR // 2))
b500 = db(rms(render([track("a", "sin100.wav", CMP(threshold=-30, ratio=20, hpf=500))], SR)[0], SR // 2))
check("comp_sidechain_hpf_500_lets_a_100_hz_tone_through_louder (dB more than hpf 20)", b500 > b20 + 6, round(b500 - b20, 2))
pk_ = db(max(map(abs, render([track("a", "kick.wav", CMP(threshold=-30, ratio=4, rms=0))], 2 * SR)[0])))
rm_ = db(max(map(abs, render([track("a", "kick.wav", CMP(threshold=-30, ratio=4, rms=100))], 2 * SR)[0])))
check("comp_detector_rms_lets_a_hit_s_front_through_more_than_peak (output peak dB, rms minus peak)", rm_ > pk_ + .5, round(rm_ - pk_, 2))

# task NB (7 Dec, alengine 1.18): the Bitcrusher's Anti-alias knob, sent by the page as "aa", acts in 421Thalamus
wav_write(os.path.join(OUT, 'sin9k.wav'), sine(9000, 1))
def crl(aa): return db(rms(render([track("a", "sin9k.wav", [{"type": "crush", "p": dict(bits=24, rate=1, jit=0, dith=0, aa=aa, post=20000, drive=0, mix=100, out=0)}])], SR)[0], SR // 2))
c_open, c_aa = crl(20000), crl(1000)
check("crush_anti_alias_1000_darkens_a_9k_tone (dB vs aa 20000)", c_aa < c_open - 10, round(c_aa - c_open, 2))

# the Gain fader every device and instrument has (p.og / inst.og, dB): once, whether the device has its own (sat) or not
def ogl(fx): return db(rms(render([track("a", "sin100.wav", fx)], SR)[0], SR // 2))
for ty, p in (("filter", dict(freq=800, q=1)), ("chorus", dict()), ("sat", dict()), ("clip", dict())):
    d = ogl([{"type": ty, "p": dict(p, og=-12)}]) - ogl([{"type": ty, "p": dict(p, og=0)}])
    check("device_gain_-12_on_%s (dB)" % ty, abs(d + 12) < .1, round(d, 2))
def ogi(inst):
    n = {"id": "i", "kind": "midi", "vol": 1, "pan": 0, "fx": [], "inst": inst, "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 36, "s": 0, "l": 3, "v": .8}]}]}
    return db(rms(render([n], SR)[0]))
for ty in ("saw", "psyb", "fm6", "vxkit", "drums"):
    d = ogi({"preset": ty, "og": -12}) - ogi({"preset": ty, "og": 0})
    check("instrument_gain_-12_on_%s (dB)" % ty, abs(d + 12) < .3, round(d, 2))

# task BH2: Black Hole ('bhole'), its checks in their own file
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fx_bhole.py')).read())

ok = all(c["ok"] for c in checks)
print(json.dumps({"tool": "fx_check", "ok": ok, "passed": sum(c["ok"] for c in checks), "of": len(checks), "checks": checks}, indent=1))
sys.exit(0 if ok else 1)
