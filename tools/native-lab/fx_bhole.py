# task BH2: Black Hole ('bhole') 'does it work' checks (E1 the core, E2 Redshift, Tidal, Spin), run inside fx_check.py (exec'd there: render, track, check, SR, rms, db,
# wav_write, OUT and AL_RT come from it). Plain Python, no numpy. Step E1: the collapse core in Live (docs/black-hole-dsp.md 1).
import math, os, random

BH_DEF = dict(mass=60, depth=-90, sense=6, hold=20, tex=80, hor=180, plunge=70, edge=50, trig="Onsets", grain=32, q="Live", mix=100, level=0)
def BH(**kw): d = dict(BH_DEF); d.update(kw); return [{"type": "bhole", "p": d}]
def bh_env(x, a, b, w=480):   # the level (dB) of x in windows of w frames from a to b
    return [db(rms(x, i, i + w)) for i in range(a, b - w + 1, w)]
def bh_tail(x, at, top, w=480, floor=-40):   # seconds from 'at' until the 10 ms level stays under top + floor dB
    lv = bh_env(x, at, len(x)); last = 0
    for k, v in enumerate(lv):
        if v > top + floor: last = k + 1
    return last * w / SR
def bh_goertzel(x, f, a, b):
    w = 2 * math.pi * f / SR; cw = 2 * math.cos(w); s1 = s2 = 0.0
    for v in x[a:b]: s0 = v + cw * s1 - s2; s2 = s1; s1 = s0
    return math.sqrt(max(0.0, s1 * s1 + s2 * s2 - cw * s1 * s2)) * 2 / max(1, b - a)

# test sounds: a snare in a 2 s hall (noise burst, then a decaying noise tail), a 1 kHz burst after silence, a steady sine,
# a pad, two sines (200 Hz and 5 kHz) starting together, an 80 Hz sine for clicks
rnd = random.Random(421)
sn = [0.0] * (3 * SR)
for i in range(int(0.004 * SR), 3 * SR):
    t = (i - int(0.004 * SR)) / SR
    hit = 0.9 * math.exp(-t / 0.03) if t < 0.2 else 0.0
    tail = 0.25 * math.exp(-t * 6.9 / 2.0) * min(1.0, t / 0.01)
    sn[i] = (hit + tail) * (rnd.random() * 2 - 1)
wav_write(os.path.join(OUT, "bh_snare.wav"), sn)
bu = [0.0] * int(0.2 * SR) + [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(SR)]
wav_write(os.path.join(OUT, "bh_burst.wav"), bu)
s1k = [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(SR)]
wav_write(os.path.join(OUT, "bh_sine.wav"), s1k)
pd = [0.25 * (math.sin(2 * math.pi * 220 * i / SR) + math.sin(2 * math.pi * 330 * i / SR) + math.sin(2 * math.pi * 440 * i / SR)) for i in range(2 * SR)]
wav_write(os.path.join(OUT, "bh_pad.wav"), pd)
two = [0.3 * math.sin(2 * math.pi * 200 * i / SR) + 0.3 * math.sin(2 * math.pi * 5000 * i / SR) for i in range(SR)]
wav_write(os.path.join(OUT, "bh_two.wav"), two)
s80 = [0.5 * math.sin(2 * math.pi * 80 * i / SR) for i in range(2 * SR)]
wav_write(os.path.join(OUT, "bh_s80.wav"), s80)

# 1. Mass 0 gives the input (dsp 1.8: error under -120 dB)
L, R, info = render([track("a", "bh_snare.wav", BH(mass=0))], 3 * SR)
err = max(abs(a - b) for a, b in zip(L, sn))
check("bhole_mass_0_is_the_input (max error dB)", db(err) < -120, db(err))
# 2. all bands at the floor 0.5 give half the input (dsp 1.8): Mass 100, Depth -6.02, Texture 100, after the fall
L, R, _ = render([track("a", "bh_sine.wav", BH(mass=100, depth=-6.0206, tex=100, hor=20, hold=0, shift=0, smear=0, dim=0, dilate=0, turb=0))], SR)
err = max(abs(a - 0.5 * b) for a, b in zip(L[SR // 2:], s1k[SR // 2:]))
check("bhole_floor_0.5_gives_half_the_input (max error dB)", db(err) < -90, db(err))
# 3. the attack stays: a 1 kHz burst after silence is through at full level inside 2 ms (dsp 1.8: gain above 0.9)
L, R, _ = render([track("a", "bh_burst.wav", BH())], int(1.2 * SR))
o = int(0.2 * SR); g2 = max(abs(v) for v in L[o + int(0.002 * SR):o + int(0.004 * SR)]) / 0.5
check("bhole_attack_through_inside_2ms (gain 2 to 4 ms after the onset)", g2 > 0.9, g2)
# 4. the tail is swallowed: the snare's 2 s hall
Ld, _, _ = render([track("a", "bh_snare.wav", BH(mass=0))], 3 * SR); top = max(bh_env(Ld, 0, SR))
t_dry = bh_tail(Ld, 0, top); Lw, _, info = render([track("a", "bh_snare.wav", BH())], 3 * SR); t_wet = bh_tail(Lw, 0, top)
check("bhole_snare_tail_to_-40dB_shorter (s before, after)", t_dry > 0.8 and t_wet < 0.45, [round(t_dry, 3), round(t_wet, 3)])
pk_d = max(abs(v) for v in Ld[:int(0.03 * SR)]); pk_w = max(abs(v) for v in Lw[:int(0.03 * SR)])
check("bhole_snare_attack_peak_kept (dB)", abs(db(pk_w) - db(pk_d)) < 1.0, db(pk_w) - db(pk_d))
bh_cpu = 100.0 / max(1e-9, info["timesRealTime"])
# 5. Horizon: shorter Horizon, shorter tail
t60 = bh_tail(render([track("a", "bh_snare.wav", BH(hor=60))], 3 * SR)[0], 0, top)
t600 = bh_tail(render([track("a", "bh_snare.wav", BH(hor=600))], 3 * SR)[0], 0, top)
check("bhole_shorter_horizon_shorter_tail (s at 60 ms, at 600 ms)", t60 < t600 - 0.15, [round(t60, 3), round(t600, 3)])
# 6. Mass: more Mass, the tail pushed further down (0.4 to 0.8 s after the hit)
l30 = db(rms(render([track("a", "bh_snare.wav", BH(mass=30))], 3 * SR)[0], int(0.4 * SR), int(0.8 * SR)))
l100 = db(rms(render([track("a", "bh_snare.wav", BH(mass=100))], 3 * SR)[0], int(0.4 * SR), int(0.8 * SR)))
check("bhole_more_mass_lower_tail (dB at 30 %, at 100 %)", l100 < l30 - 15, [round(l30, 1), round(l100, 1)])
# 7. Plunge: free fall (100 %) holds the level longer than the exponential shape (0 %), early in the fall
def bh_mid(pl): x = render([track("a", "bh_burst.wav", BH(plunge=pl, hor=400, hold=0, tex=100))], int(1.2 * SR))[0]; return db(rms(x, o + int(0.12 * SR), o + int(0.16 * SR)))
m0, m100 = bh_mid(0), bh_mid(100)
check("bhole_plunge_free_fall_holds_longer (dB at 0 %, at 100 %)", m100 > m0 + 10, [round(m0, 1), round(m100, 1)])
# 8. Stable orbit: a longer hold keeps the sound whole longer
h0 = db(rms(render([track("a", "bh_burst.wav", BH(hold=0, hor=50))], int(1.2 * SR))[0], o + int(0.15 * SR), o + int(0.2 * SR)))
h300 = db(rms(render([track("a", "bh_burst.wav", BH(hold=300, hor=50))], int(1.2 * SR))[0], o + int(0.15 * SR), o + int(0.2 * SR)))
check("bhole_stable_orbit_keeps_it_whole (dB at 0 ms, at 300 ms)", h300 > h0 + 30 and h300 > -10, [round(h0, 1), round(h300, 1)])
# 8b. Texture: at 0 % the falling part is pressed onto the curve (a tremolo flattens), at 100 % its inner movement stays
tr = [0.0] * int(0.1 * SR) + [0.5 * (0.6 + 0.4 * math.cos(2 * math.pi * 8 * i / SR)) * math.sin(2 * math.pi * 1000 * i / SR) for i in range(SR)]
wav_write(os.path.join(OUT, "bh_trem.wav"), tr)
def bh_trem(tx):
    x = render([track("a", "bh_trem.wav", BH(tex=tx, mass=100, hold=0, hor=600, plunge=50, shift=0, smear=0, turb=0))], int(1.1 * SR))[0]
    lv = bh_env(x, int(0.3 * SR), int(0.5 * SR), 240); return max(lv) - min(lv)
x0, x100 = bh_trem(0), bh_trem(100)
check("bhole_texture_0_flattens_a_tremolo (swing dB at 0 %, at 100 %)", x0 < x100 - 6, [round(x0, 1), round(x100, 1)])
# 9. Tilt: +100 % lets the highs fall first, -100 % the lows (two steady sines, Stretch 4 octaves)
def bh_tilt(t):
    x = render([track("a", "bh_two.wav", BH(tilt=t, tstr=4, hor=200, hold=0, tex=100, mass=100))], SR)[0]
    a, b = int(0.15 * SR), int(0.25 * SR)
    return db(bh_goertzel(x, 5000, a, b)) - db(bh_goertzel(x, 200, a, b))
tp, tn = bh_tilt(100), bh_tilt(-100)
check("bhole_tilt_plus_highs_fall_first (5k minus 200 Hz dB, at +100, at -100)", tp < tn - 20, [round(tp, 1), round(tn, 1)])
# 10. Grid: a held pad becomes stabs on every 1/4 at 120 BPM
L, R, _ = render([track("a", "bh_pad.wav", BH(trig="Grid", gnote="1/4", gsync="Note", hor=120, hold=10, tex=100))], 2 * SR)
on = [db(rms(L, b * SR // 2 + 240, b * SR // 2 + 2640)) for b in range(1, 4)]; off = [db(rms(L, b * SR // 2 - 4800, b * SR // 2 - 240)) for b in range(1, 4)]
check("bhole_grid_stabs_a_pad (dB on the beat minus before the next)", min(a - b for a, b in zip(on, off)) > 30, round(min(a - b for a, b in zip(on, off)), 1))
# 11. no clicks: grid stabs on an 80 Hz sine with a 30 ms Horizon (largest step against the sine's own)
L, R, _ = render([track("a", "bh_s80.wav", BH(trig="Grid", gnote="1/8", gsync="Note", hor=30, hold=0, mass=100, tex=100))], 2 * SR)
st = max(abs(L[i + 1] - L[i]) for i in range(len(L) - 1)) / max(abs(s80[i + 1] - s80[i]) for i in range(len(s80) - 1))
check("bhole_grid_stabs_on_80Hz_no_click (largest step / the sine's)", st < 1.5, st)
# 12. Listen: Kept + Swallowed = the input (dsp 3.8: each raw band x (1 - G), no second bank: to about -30 dB; nothing lagging); Mix 0 = the input
KS = dict(shift=0, smear=0, turb=0, dim=0)
Lk = render([track("a", "bh_snare.wav", BH(listen="Kept", **KS))], 3 * SR)[0]; Ls = render([track("a", "bh_snare.wav", BH(listen="Swallowed", **KS))], 3 * SR)[0]
err = rms([a + b - c for a, b, c in zip(Lk, Ls, sn)]) / rms(sn)
check("bhole_kept_plus_swallowed_is_the_input (error dB under the input, RMS)", db(err) < -25, db(err))
err = max(abs(a - b) for a, b in zip(render([track("a", "bh_snare.wav", BH(mix=0))], 3 * SR)[0], sn))
check("bhole_mix_0_is_the_input (max error dB)", db(err) < -120, db(err))
Ll = render([track("a", "bh_snare.wav", BH(level=-6))], 3 * SR)[0]
check("bhole_level_-6dB", abs(db(rms(Ll, 0, SR // 4)) - db(rms(Lw, 0, SR // 4)) + 6) < 0.05, db(rms(Ll, 0, SR // 4)) - db(rms(Lw, 0, SR // 4)))
# 13. silence in, silence out; renders the same twice
wav_write(os.path.join(OUT, "bh_zero.wav"), [0.0] * SR)
Lz, Rz, _ = render([track("a", "bh_zero.wav", BH())], SR)
check("bhole_silence_in_silence_out", max(abs(v) for v in Lz + Rz) == 0, max(abs(v) for v in Lz + Rz))
A = render([track("a", "bh_snare.wav", BH(trig="Both", grain=13))], 3 * SR)[0]; B = render([track("a", "bh_snare.wav", BH(trig="Both", grain=13))], 3 * SR)[0]
check("bhole_renders_the_same_twice", A == B, A == B)
# 14. every knob at its extremes, at 44.1, 96 and 192 kHz: finite, bounded
lows = dict(mass=0, depth=-90, sense=1, hold=0, tex=0, hor=5, plunge=0, edge=0, grain=8, tilt=-100, tstr=4, shift=0, bend=0.25, dim=0, dilate=0, smear=0, srate=0.05, kepler=0, dopp=0, swid=0, heat=0, turb=0)
highs = dict(mass=150, depth=-6, sense=24, hold=500, tex=100, hor=4000, plunge=100, edge=100, grain=256, tilt=100, tstr=4, level=12, shift=36, bend=4, dim=100, dilate=100, blue=1, smear=100, tear=100, spin=100, srate=12, kepler=100, dopp=100, swid=200, sdir="Both", heat=100, turb=100)
worst = 0.0; fin = True
for rate in (44100, 96000, 192000):
    for kn in (lows, highs, dict(mass=150, hor=5, hold=0, edge=100, sense=1, grain=24, shift=36, tear=100, spin=100, swid=200, srate=12, kepler=100, dopp=100), dict(mass=100, hor=4000, hold=0, shift=36, bend=0.25, dilate=0, trig="Grid", gnote="1/64")):
        sc_sr = SR
        try:
            globals()["SR"] = rate
            L, R, _ = render([track("a", "bh_snare.wav", BH(**kn))], rate)
        finally:
            globals()["SR"] = sc_sr
        fin = fin and all(math.isfinite(v) for v in L + R); worst = max(worst, max(abs(v) for v in L + R))
check("bhole_extremes_finite_and_bounded_44k_96k_192k (peak; Level +12 dB, Heat and Spin at Width 200 % allow up to 8)", fin and worst < 8.0, worst)
# ---- E2: Redshift, Tidal smear and tear, Spin (the falling part) ----
FALL = dict(mass=100, hold=0, hor=600, tex=100, plunge=50, smear=0, dim=0, dilate=0, shift=0)
def bh_peak(x, a, b, lo, hi, st=10):   # the strongest frequency between lo and hi (Hz) in x[a:b]
    best = (0, lo)
    for f in range(lo, hi + 1, st):
        v = bh_goertzel(x, f, a, b)
        if v > best[0]: best = (v, f)
    return best[1]
fa, fb_ = o + int(0.45 * SR), o + int(0.55 * SR)
def bh_fall(**kw): d = dict(FALL); d.update(kw); return render([track("a", "bh_burst.wav", BH(**d))], int(1.2 * SR))
f0 = bh_peak(bh_fall()[0], fa, fb_, 300, 2000); f12 = bh_peak(bh_fall(shift=12)[0], fa, fb_, 300, 2000)
fbl = round(1000 * 0 + (lambda x: (lambda t: (len(t) - 1) * SR / (t[-1] - t[0]))([i + x[i] / (x[i] - x[i + 1]) for i in range(fa, fb_) if x[i] <= 0 < x[i + 1]]))(bh_fall(shift=12, blue=1)[0]))   # Blueshift splices: counted by zero crossings
check("bhole_redshift_tail_pitch_sinks (Hz late in the fall at 0, at 12 st, Blueshift 12 st)", abs(f0 - 1000) <= 20 and f12 < 900 and fbl > 1100, [f0, f12, fbl])
fe = bh_peak(bh_fall(shift=12, bend=0.5)[0], fa, fb_, 300, 2000)
check("bhole_bend_low_sinks_sooner (Hz at Bend 0.5 under Bend 1.5)", fe < f12, [fe, f12])
d0 = bh_fall(shift=0, dim=0)[0]; d100 = bh_fall(shift=0, dim=100)[0]
lv0, lv100 = db(bh_goertzel(d0, 1000, fa, fb_)), db(bh_goertzel(d100, 1000, fa, fb_))
check("bhole_dim_darkens_the_tail (1 kHz dB late in the fall, Dim 0, 100)", lv100 < lv0 - 6, [round(lv0, 1), round(lv100, 1)])
# BH1 2.7.4: 1 kHz sine, one Grid tick, Stable orbit 50 ms, Horizon 400 ms, Plunge 50, Mass 100, Depth -6, Texture 100, Redshift 12:
# 250 ms after the tick (u = 0.5) the pitch is 1000 x 2^(-0.3536) = 783 Hz within 2 cents; Dilate 0 (the 10 ms limit, splices) keeps it
s2 = [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(3 * SR)]
wav_write(os.path.join(OUT, "bh_sine3.wav"), s2)
def bh_zc(x, a, b):   # the mean frequency from upward zero crossings (interpolated) between a and b
    t = [i + x[i] / (x[i] - x[i + 1]) for i in range(a, b) if x[i] <= 0 < x[i + 1]]
    return (len(t) - 1) * SR / (t[-1] - t[0]) if len(t) > 2 else 0.0
ONE = dict(trig="Grid", gnote="1/1", gsync="Dotted", mass=100, depth=-6, tex=100, plunge=50, dim=0, smear=0, turb=0)
def bh_one(**kw): d = dict(ONE); d.update(kw); return render([track("a", "bh_sine3.wav", BH(**d))], 3 * SR)
p100 = bh_zc(bh_one(hold=50, hor=400, shift=12, dilate=100)[0], int(0.245 * SR), int(0.255 * SR))
p0 = bh_zc(bh_one(hold=50, hor=400, shift=12, dilate=0)[0], int(0.245 * SR), int(0.255 * SR))
c100, c0 = 1200 * math.log2(max(p100, 1) / 782.6), 1200 * math.log2(max(p0, 1) / 782.6)
check("bhole_redshift_exact_pitch_and_dilate_0_splices_keep_it (cents from 782.6 Hz, Dilate 100, Dilate 0)", abs(c100) < 2 and abs(c0) < 5, [round(c100, 2), round(c0, 2)])
def bh_diff(a, b, i, j): return db(rms([u - v for u, v in zip(a[i:j], b[i:j])])) - db(rms(a, i, j))
t0 = bh_fall()[0]; tt = bh_fall(tear=100)[0]; sm = bh_fall(smear=100)[0]
check("bhole_tear_and_smear_change_the_fall (difference dB under the fall, Tear 100, Smear 100)", bh_diff(tt, t0, fa, fb_) > -30 and bh_diff(sm, t0, fa, fb_) > -20, [round(bh_diff(tt, t0, fa, fb_), 1), round(bh_diff(sm, t0, fa, fb_), 1)])
Ls0, Rs0, _ = bh_fall(); Ls1, Rs1, _ = bh_fall(spin=100, srate=4, sdir="Right"); Ll1, Rl1, _ = bh_fall(spin=100, srate=4, sdir="Left")
side0 = db(rms([a - b for a, b in zip(Ls0[fa:fb_], Rs0[fa:fb_])])); side1 = db(rms([a - b for a, b in zip(Ls1[fa:fb_], Rs1[fa:fb_])])) - db(rms(Ls1, fa, fb_))
check("bhole_spin_moves_the_fall_in_stereo (side dB at Spin 0, at 100 under the level)", side0 < -200 and side1 > -15, [round(side0, 1), round(side1, 1)])
mir = max(abs(a - b) for a, b in zip(Ls1, Rl1))
check("bhole_spin_left_mirrors_right (max difference dB)", db(mir) < -100, db(mir))
ka1 = db(max(abs(v) for v in Ls1[o:o + int(0.003 * SR)])) - db(max(abs(v) for v in Ls0[o:o + int(0.003 * SR)]))
check("bhole_spin_leaves_the_attack (peak of the first 3 ms against Spin 0, dB)", abs(ka1) < 0.5, ka1)
L, R, _ = render([track("a", "bh_s80.wav", BH(trig="Grid", gnote="1/8", gsync="Note", hor=30, hold=0, mass=100, tex=100, shift=24, spin=100, srate=8, tear=100))], 2 * SR)
st = max(abs(L[i + 1] - L[i]) for i in range(len(L) - 1)) / max(abs(s80[i + 1] - s80[i]) for i in range(len(s80) - 1))
check("bhole_e2_grid_stabs_on_80Hz_no_click (largest step / the sine's)", st < 1.5, st)
Lz, Rz, _ = render([track("a", "bh_zero.wav", BH(shift=36, smear=100, spin=100, tear=100, dim=100, heat=100, turb=100))], SR)
check("bhole_e2_silence_in_silence_out", max(abs(v) for v in Lz + Rz) == 0, max(abs(v) for v in Lz + Rz))
# ---- E3a: BH1 3.12.4 on the one-tick sine (Stable orbit 20 ms, Horizon 300 ms, Redshift 0), measured from 0.6 s (at the horizon) ----
SP = dict(hold=20, hor=300, shift=0)
def bh_bal(L, R, a, b, w=96):   # the balance crossing rate (per second) and the L^2 + R^2 ripple (dB) in windows of w
    bal = []; pw = []
    for i in range(a, b - w, w):
        l2 = sum(v * v for v in L[i:i + w]); r2 = sum(v * v for v in R[i:i + w]); bal.append(l2 - r2); pw.append(10 * math.log10(max(l2 + r2, 1e-24)))
    t = [j for j in range(len(bal) - 1) if (bal[j] < 0) != (bal[j + 1] < 0)]
    rate = (len(t) - 1) / ((t[-1] - t[0]) * w / SR) if len(t) > 2 else 0.0
    return rate, max(pw) - min(pw)
a6, b6 = int(0.6 * SR), int(2.9 * SR)
Lp, Rp, _ = bh_one(spin=100, srate=2, kepler=0, dopp=0, **SP); cr, rip = bh_bal(Lp, Rp, a6, b6)
check("bhole_spin_2Hz_crosses_4_a_second_power_flat (crossings/s, ripple dB)", abs(cr - 4) < 0.3 and rip < 1.5, [round(cr, 2), round(rip, 2)])
Lk1, Rk1, _ = bh_one(spin=100, srate=2, kepler=100, dopp=0, **SP); ck, _ = bh_bal(Lk1, Rk1, a6, b6, 48)
check("bhole_kepler_100_at_the_horizon_5.2x (Hz, want 10.4)", abs(ck / 2 - 10.4) < 0.3, round(ck / 2, 2))
Ll2, Rl2, _ = bh_one(spin=100, srate=2, kepler=0, dopp=0, sdir="Left", **SP)
mir = max(abs(a - b) for a, b in zip(Ll2, Rp))
check("bhole_spin_left_is_right_swapped (max difference dB)", db(mir) < -100, db(mir))
def bh_swing(x, a, b, w=480):
    cs = [1200 * math.log2(max(bh_zc(x, i, i + w), 1) / 1000) for i in range(a, b - w, w)]
    return (max(cs) - min(cs)) / 2
Ld1 = bh_one(spin=100, srate=2, kepler=0, dopp=100, **SP)[0]; sw1 = bh_swing([u + v for u, v in zip(Ld1, bh_one(spin=100, srate=2, kepler=0, dopp=100, **SP)[1])], a6, b6)
sw0 = bh_swing([u + v for u, v in zip(Lp, Rp)], a6, b6)
check("bhole_doppler_100_pitch_swing_24_cents (cents at Doppler 0, 100)", sw0 < 8 and abs(sw1 - 24) < 5, [round(sw0, 2), round(sw1, 2)])
def bh_h3(amp):
    wav_write(os.path.join(OUT, "bh_sine3q.wav"), [amp * v for v in s2])
    x = render([track("a", "bh_sine3q.wav", BH(heat=100, **dict(ONE, **SP)))], 3 * SR)[0]
    return db(bh_goertzel(x, 3000, int(1.5 * SR), int(1.9 * SR))) - db(bh_goertzel(x, 1000, int(1.5 * SR), int(1.9 * SR)))
h3a, h3b = bh_h3(1.0), bh_h3(0.1)
check("bhole_heat_100_third_harmonic_-21.4dB_at_any_level (dB at 0 dB and -20 dB in)", abs(h3a + 21.4) < 2 and abs(h3b + 21.4) < 2, [round(h3a, 1), round(h3b, 1)])
Lt0 = bh_fall(turb=0, mass=60)[0]; Lt1 = bh_fall(turb=100, mass=60)[0]
Lt10 = bh_fall(turb=10, mass=60)[0]
dt1, dt10 = bh_diff(Lt1, Lt0, fa, fb_), bh_diff(Lt10, Lt0, fa, fb_)
check("bhole_turbulence_moves_the_fall (difference dB under the fall, Turbulence 10, 100)", dt1 > -20 and dt10 < dt1 - 6, [round(dt10, 1), round(dt1, 1)])
Lh = render([track("a", "bh_snare.wav", BH(heat=100, spin=100, dopp=100, turb=100))], 3 * SR)[0]
ka = db(max(abs(v) for v in Lh[:int(0.01 * SR)])) - db(max(abs(v) for v in Lw[:int(0.01 * SR)]))
check("bhole_heat_spin_turbulence_leave_the_attack (snare peak dB against defaults)", abs(ka) < 0.5, ka)
# speed on 9 s (the snare three times, so the start-up of albus weighs less), the defaults
wav_write(os.path.join(OUT, "bh_snare3.wav"), sn * 3)
_, _, info = render([track("a", "bh_snare3.wav", BH())], 9 * SR); bh_cpu = 100.0 / max(1e-9, info["timesRealTime"])
check("bhole_faster_than_real_time", info["timesRealTime"] > AL_RT, info["timesRealTime"])
print("bhole: Live, 32 bands at 48 kHz: %.2f %% of one core (render of the snare)" % bh_cpu, file=__import__("sys").stderr)
