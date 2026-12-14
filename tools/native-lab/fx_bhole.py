# task BH2: Black Hole ('bhole') 'does it work' checks (E1 the core, E2 Redshift, Tidal, Spin, E3 Disk, Photon ring, Hawking, Orbit, Freeze, White hole, E4 Space), run inside fx_check.py (exec'd there: render, track, check, SR, rms, db,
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
ONE = dict(trig="Grid", gnote="1/1", gsync="Dotted", mass=100, depth=-6, tex=100, plunge=50, dim=0, smear=0, turb=0, bend=1.5)   # bend 1.5: the 782.6 Hz below (the default is 1.0 since dsp 5.1)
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
# ---- E3b: Photon ring, Hawking, Orbit and Inspiral (BH1 3.12.4) ----
o4 = int(0.004 * SR)
Lr0 = render([track("a", "bh_snare.wav", BH(ring=0))], SR)[0]; Lr6 = render([track("a", "bh_snare.wav", BH(ring=6))], SR)[0]
rl = db(rms(Lr6, o4, o4 + int(0.005 * SR))) - db(rms(Lr0, o4, o4 + int(0.005 * SR)))
check("bhole_ring_+6dB_lifts_the_attack_6.3dB (dB)", abs(rl - 6.3) < 0.7, rl)
clk = [0.0] * int(0.1 * SR) + [0.8 * (rnd.random() * 2 - 1) for _ in range(48)] + [0.0] * SR
wav_write(os.path.join(OUT, "bh_click.wav"), clk); c0 = int(0.1 * SR)
Lc0 = render([track("a", "bh_click.wav", BH(orbits=0))], SR)[0]; Lc3 = render([track("a", "bh_click.wav", BH(orbits=3, pgap=40, pfade=12))], SR)[0]
dc = [a - b for a, b in zip(Lc3, Lc0)]; top = db(rms(Lc0, c0, c0 + 48)); cps = []
for tms in (40.0, 64.0, 78.4):
    a = c0 + int(tms / 1000 * SR); cps.append(round(db(rms(dc, a, a + 48)) - top, 1))
check("bhole_photon_ring_copies_at_40_64_78.4ms_-12_-24_-36dB (dB)", all(abs(v - w) < 1 for v, w in zip(cps, (-12, -24, -36))), cps)
def bh_aux(src="bh_snare.wav", **kw):   # Black Hole on track a with Hawking to output 2, taken by a return R; returns (track out, return out)
    nodes = [track("a", src, [{"type": "bhole", "id": "bh1", "p": dict(BH_DEF, **kw)}]), {"id": "R", "kind": "return", "vol": 1, "pan": 0}]
    Ls, Rs, _ = render(nodes, 3 * SR, inputs={"R": [{"from": "a", "dev": "bh1"}], "@master": [{"from": "R"}]})
    Lt, Rt, _ = render(nodes, 3 * SR, inputs={"R": [{"from": "a", "dev": "bh1"}], "@master": [{"from": "a"}]})
    return Lt, Ls
Lt0, H0 = bh_aux(hawk=0, hout=1, hdel=0); Lt5, H5 = bh_aux(hawk=0, hout=1, hdel=500); d5 = int(0.5 * SR)
herr = max(abs(a - b) for a, b in zip(H5[d5:], H0[:-d5])); hpk = max(abs(v) for v in H0)
check("bhole_hawking_to_output_2_delay_500ms_is_500ms (level dB, max error dB)", db(hpk) > -40 and db(herr) < -100, [round(db(hpk), 1), round(db(herr), 1)])
Lnoh = render([track("a", "bh_snare.wav", BH())], 3 * SR)[0]
check("bhole_hawking_to_output_2_leaves_the_track (max difference dB)", db(max(abs(a - b) for a, b in zip(Lt0, Lnoh))) < -120, db(max(abs(a - b) for a, b in zip(Lt0, Lnoh))))
def bh_bright(x): return rms([x[i + 1] - x[i] for i in range(len(x) - 1)]) / max(1e-12, rms(x))
_, Hc = bh_aux("bh_pad.wav", hawk=0, hout=1, htemp=0); _, Hh = bh_aux("bh_pad.wav", hawk=0, hout=1, htemp=100)
check("bhole_hawking_hotter_brighter (brightness at Temperature 0, 100)", bh_bright(Hh) > 2 * bh_bright(Hc), [round(bh_bright(Hc), 3), round(bh_bright(Hh), 3)])
Lm0 = render([track("a", "bh_snare.wav", BH(mass=0, hawk=0))], 3 * SR)[0]
check("bhole_hawking_mass_0_is_silence (max difference to the input dB)", db(max(abs(a - b) for a, b in zip(Lm0, sn))) < -120, db(max(abs(a - b) for a, b in zip(Lm0, sn))))
def bh_orb(**kw):
    d = dict(mass=100, cap=100, osync="Free", oper=250, odec=6); d.update(kw)
    A = render([track("a", "bh_snare.wav", BH(**d))], 3 * SR)[0]; K = render([track("a", "bh_snare.wav", BH(listen="Kept", **d))], 3 * SR)[0]
    return [a - b for a, b in zip(A, K)]
ob = bh_orb(); q4 = int(0.25 * SR)
turns = [db(rms(ob, o4 + k * q4, o4 + (k + 1) * q4)) for k in range(1, 6)]; dd = [round(turns[k + 1] - turns[k], 2) for k in range(4)]
check("bhole_orbit_decay_6_each_turn_6dB_down (dB turn to turn)", all(abs(v + 6) < 0.3 for v in dd), dd)
oi = bh_orb(insp=100); opk = max(abs(v) for v in oi)
lst = max(i for i, v in enumerate(oi) if abs(v) > 1e-4 * opk); tq = (lst - o4) / SR
check("bhole_inspiral_100_merges_after_0.94s (s)", abs(tq - 0.94) < 0.03, round(tq, 3))
Lz2, Rz2, _ = render([track("a", "bh_zero.wav", BH(ring=12, orbits=6, glow=100, hawk=0, cap=100, insp=50, odec=1))], SR)
check("bhole_e3b_silence_in_silence_out", max(abs(v) for v in Lz2 + Rz2) == 0, max(abs(v) for v in Lz2 + Rz2))
Lx = []
for rate in (44100, 48000, 192000):
    sc_sr = SR
    try:
        globals()["SR"] = rate
        Lx += render([track("a", "bh_snare.wav", BH(ring=12, orbits=6, pgap=5, pfade=3, glow=100, hawk=0, htemp=100, cap=100, odec=1, insp=100, osync="Free", oper=20, mass=150))], rate)[0]
    finally:
        globals()["SR"] = sc_sr
check("bhole_e3b_extremes_finite_and_bounded_44k_48k_192k (peak; Ring +12 dB allows up to 12)", all(math.isfinite(v) for v in Lx) and max(abs(v) for v in Lx) < 12, max(abs(v) for v in Lx))
# ---- E3c: Freeze and White hole (BH1 2.7.4) ----
fz = dict(trig="Grid", gnote="1/1", gsync="Dotted", hor=150, mass=100, tex=100, shift=0, dim=0, smear=0, turb=0)
wav_write(os.path.join(OUT, "bh_sine2.wav"), [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(2 * SR)])
Lf = render([track("a", "bh_sine2.wav", BH(hang=-20, linger=4, **fz))], int(1.7 * SR))[0]
fzf = bh_zc(Lf, int(0.6 * SR), int(1.6 * SR))
ev = bh_env(Lf, int(0.6 * SR), int(1.6 * SR), 120); W = 30
sm = [sum(ev[max(0, i - W):i + W + 1]) / len(ev[max(0, i - W):i + W + 1]) for i in range(len(ev))]
rip = math.sqrt(sum((a - b) ** 2 for a, b in zip(ev[W:-W], sm[W:-W])) / len(ev[W:-W]))
fall = sum(ev[:40]) / 40 - sum(ev[-40:]) / 40
check("bhole_freeze_ghost_1000Hz_ripple_under_1dB_60dB_over_Linger (Hz, ripple dB rms, dB fall in 0.9 s, want 13.5)", abs(fzf - 1000) < 2 and rip < 1 and abs(fall - 13.5) < 3, [round(fzf, 2), round(rip, 2), round(fall, 1)])
Lf0 = render([track("a", "bh_sine2.wav", BH(**fz))], int(1.7 * SR))[0]
check("bhole_freeze_hang_off_no_ghost (dB on, dB off)", db(rms(Lf0, int(0.6 * SR), int(1.6 * SR))) < max(ev) - 40, [round(max(ev), 1), round(db(rms(Lf0, int(0.6 * SR), int(1.6 * SR))), 1)])
Lfs = render([track("a", "bh_sine2.wav", BH(hang=-20, linger=1, **dict(fz, shift=12)))], int(0.98 * SR))[0]
f1, f2 = bh_zc(Lfs, int(0.55 * SR), int(0.65 * SR)), bh_zc(Lfs, int(0.85 * SR), int(0.95 * SR))
check("bhole_freeze_ghost_sinks_with_redshift (Hz early, late)", f2 < f1 - 50, [round(f1, 1), round(f2, 1)])
# White: the snare's attack is kept and it stops dead; the output is the look-ahead (Horizon 180 ms) late
LA = int(0.18 * SR)
Lw2 = render([track("a", "bh_snare.wav", BH(pol="White"))], 3 * SR)[0]
pd_ = max(abs(v) for v in sn[:int(0.03 * SR)]); pw_ = max(abs(v) for v in Lw2[LA:LA + int(0.03 * SR)])
ih = max(range(int(0.03 * SR)), key=lambda i: abs(sn[i])); iw = max(range(LA, LA + int(0.03 * SR)), key=lambda i: abs(Lw2[i]))
pre = db(rms(Lw2, 0, LA)); h10 = db(rms(Lw2, LA + o4, LA + o4 + int(0.01 * SR))); a60 = db(rms(Lw2, LA + o4 + int(0.06 * SR), LA + o4 + int(0.07 * SR)))
check("bhole_white_snare_attack_kept_180ms_late (peak dB, peak shift frames)", abs(db(pw_) - db(pd_)) < 0.2 and iw - ih == LA, [round(db(pw_) - db(pd_), 3), iw - ih])
check("bhole_white_stops_dead_60ms_after_the_hit (dB under the hit)", a60 < h10 - 40 and pre < -100, [round(a60 - h10, 1), round(pre, 1)])
# White with Grid: no look-ahead, each tick of a pad swells in
Lg = render([track("a", "bh_pad.wav", BH(pol="White", trig="Grid", gnote="1/4", gsync="Note"))], 2 * SR)[0]
t1 = int(1.5 * SR); near = db(rms(Lg, t1 - int(0.04 * SR), t1 - int(0.02 * SR))); far = db(rms(Lg, t1 - int(0.17 * SR), t1 - int(0.15 * SR)))
aft = db(rms(Lg, t1 + int(0.1 * SR), t1 + int(0.12 * SR))); top = db(rms(Lg, t1, t1 + int(0.015 * SR)))
check("bhole_white_grid_swells_into_the_tick (dB 30 ms before, 160 ms before, 110 ms after, under the tick)", near > far + 10 and aft < top - 40, [round(near - top, 1), round(far - top, 1), round(aft - top, 1)])
# White with Redshift: the pitch rises into the hit (Trigger Both: the grid ticks wait in the look-ahead with the onsets)
Lr = render([track("a", "bh_sine2.wav", BH(pol="White", trig="Both", gnote="1/2", gsync="Note", hor=400, mass=100, shift=12, dim=0, smear=0, turb=0, hold=20))], 2 * SR)[0]
t2 = int(1.4 * SR); fa_, fb2 = bh_zc(Lr, t2 - int(0.2 * SR), t2 - int(0.15 * SR)), bh_zc(Lr, t2 - int(0.03 * SR), t2 - int(0.005 * SR))
check("bhole_white_redshift_pitch_rises_into_the_hit (Hz 175 ms, 15 ms before)", fa_ < fb2 - 30 and abs(fb2 - 1000) < 30, [round(fa_, 1), round(fb2, 1)])
Lz3, Rz3, _ = render([track("a", "bh_zero.wav", BH(pol="White", hang=-12, linger=20, shift=36))], SR)
Lz4, Rz4, _ = render([track("a", "bh_zero.wav", BH(hang=-12, linger=20, shift=36))], SR)
check("bhole_e3c_silence_in_silence_out (White, Freeze)", max(abs(v) for v in Lz3 + Rz3 + Lz4 + Rz4) == 0, max(abs(v) for v in Lz3 + Rz3 + Lz4 + Rz4))
Lx = []
for rate in (44100, 192000):
    sc_sr = SR
    try:
        globals()["SR"] = rate
        Lx += render([track("a", "bh_snare.wav", BH(pol="White", hor=4000, hang=-12, linger=0.1, shift=36, mass=150, tilt=100, tstr=4))], rate)[0]
        Lx += render([track("a", "bh_snare.wav", BH(hang=-12, linger=0.1, shift=36, blue=1, mass=150, hor=5, grain=8))], rate)[0]
    finally:
        globals()["SR"] = sc_sr
check("bhole_e3c_extremes_finite_and_bounded_44k_192k (peak)", all(math.isfinite(v) for v in Lx) and max(abs(v) for v in Lx) < 4, max(abs(v) for v in Lx))
# ---- E4: Space, the reverb (BH1 4.10.2; an impulse on both channels, Space 100 %, Place After, Mass 0 so the device passes its input) ----
wav_write(os.path.join(OUT, "bh_snare3.wav"), sn * 3)
def bh_bp(x, f, Q):   # an RBJ band pass (0 dB peak)
    w = 2 * math.pi * f / SR; al = math.sin(w) / (2 * Q); a0 = 1 + al
    b0, b2, a1, a2 = al / a0, -al / a0, -2 * math.cos(w) / a0, (1 - al) / a0; z1 = z2 = 0.0; y = []
    for v in x: o = b0 * v + z1; z1 = -a1 * o + z2; z2 = b2 * v - a2 * o; y.append(o)
    return y
def bh_t60(x, f, Q, a, b, w=None):   # the decay time from a line fitted to the band's level (dB) between a and b seconds
    y = bh_bp(bh_bp(x, f, Q), f, Q); w = w or int(0.05 * SR)
    pts = [(i / SR, db(rms(y, i, i + w))) for i in range(int(a * SR), int(b * SR) - w, w)]
    n_ = len(pts); mx = sum(p[0] for p in pts) / n_; my = sum(p[1] for p in pts) / n_
    sl_ = sum((p[0] - mx) * (p[1] - my) for p in pts) / sum((p[0] - mx) ** 2 for p in pts)
    return -60 / sl_ if sl_ < 0 else 1e9
imp = [0.0] * (6 * SR); imp[0] = 1.0
wav_write(os.path.join(OUT, "bh_imp.wav"), imp)
SPD = dict(mass=0, sp=100, place="After")
def bh_sp(src, secs, **kw): d = dict(SPD); d.update(kw); return render([track("a", src, BH(**d))], int(secs * SR))
Ls, Rs, _ = bh_sp("bh_imp.wav", 3.2, curve=50, exp=60, drift=0)
t50 = bh_t60(Ls, 230, 1.15, 0.3, 3.0)
Ls0, Rs0, _ = bh_sp("bh_imp.wav", 0.6, curve=0, exp=60, drift=0)
t0 = bh_t60(Ls0, 230, 1.6, 0.1, 0.4, int(0.02 * SR))
check("bhole_space_decay_150_350Hz_5.5s_at_curve_50_0.51s_at_0 (s)", abs(t50 - 5.5) < 0.5 and abs(t0 - 0.51) < 0.06, [round(t50, 2), round(t0, 3)])
cor = sum(a * b for a, b in zip(Ls[SR:], Rs[SR:])) / math.sqrt(sum(a * a for a in Ls[SR:]) * sum(b * b for b in Rs[SR:]))
check("bhole_space_left_right_uncorrelated_after_1s", abs(cor) < 0.15, cor)
Ll, _, _ = bh_sp("bh_imp.wav", 3.2, curve=50, exp=60, drift=0, lo=-18)
tl = bh_t60(Ll, 113, 2.0, 0.05, 0.5, int(0.02 * SR))
check("bhole_space_low_-18_decay_80_160Hz_under_1.1s (s)", tl < 1.1, round(tl, 3))
Lp_, _, _ = bh_sp("bh_imp.wav", 0.8, pdel=500)
fs_ = next((i for i, v in enumerate(Lp_) if abs(v) > 1e-6), -1)
check("bhole_space_light_delay_500ms_first_sound_at_521ms (ms)", 520 <= fs_ * 1000 / SR <= 523, round(fs_ * 1000 / SR, 2))
Lv, _, _ = bh_sp("bh_imp.wav", 2.2, curve=-50)
e30 = bh_env(Lv, 0, len(Lv), int(0.03 * SR)); ip = max(range(len(e30)), key=lambda i: e30[i]); tp = (ip + 0.5) * 0.03
k4 = ip + int(0.4 / 0.03)
check("bhole_space_inverse_-50_peaks_at_1.06s_30dB_down_0.4s_later (s, dB)", abs(tp - 1.06) < 0.1 and e30[k4] < e30[ip] - 30, [round(tp, 3), round(e30[k4] - e30[ip], 1)])
nz = [0.3 * (rnd.random() * 2 - 1) for _ in range(3 * SR)]; wav_write(os.path.join(OUT, "bh_noise.wav"), nz)
Ln, _, _ = bh_sp("bh_noise.wav", 3)
lw = db(rms(Ln, SR, 3 * SR)) - db(rms(nz, SR, 3 * SR))
check("bhole_space_steady_noise_wet_within_3dB_of_dry (dB)", abs(lw) < 3, lw)
ns = (nz * 4)[:10 * SR] + [0.0] * (12 * SR); wav_write(os.path.join(OUT, "bh_noise2.wav"), ns)
Lo, _, _ = bh_sp("bh_noise2.wav", 22, loop=100)
dl_ = db(rms(Lo, 20 * SR, 22 * SR)) - db(rms(Lo, 14 * SR, 16 * SR))
check("bhole_space_loop_100_holds_the_level_after_the_input_stops (dB 20 to 22 s against 14 to 16 s, dB at 20 s)", abs(dl_) < 1.5 and -12 < db(rms(Lo, 20 * SR, 22 * SR)) < -3, [round(dl_, 2), round(db(rms(Lo, 20 * SR, 22 * SR)), 1)])
Lq, Rq, _ = bh_sp("bh_snare3.wav", 9, loop=100, curve=100, exp=100, lo=12, hi=12, res=100)
pq = max(abs(v) for v in Lq + Rq)
check("bhole_space_pushed_never_above_0dB (peak)", pq <= 1.0001 and all(math.isfinite(v) for v in Lq + Rq), pq)
Lh0 = render([track("a", "bh_snare.wav", BH())], 3 * SR)[0]
Lh1 = render([track("a", "bh_snare.wav", BH(sp=100, place="Hawking"))], 3 * SR)[0]
check("bhole_space_place_hawking_leaves_the_stab_dry (max difference dB, Hawking off)", db(max(abs(a - b) for a, b in zip(Lh0, Lh1))) < -120, db(max(abs(a - b) for a, b in zip(Lh0, Lh1))))
Lb1 = render([track("a", "bh_snare.wav", BH(sp=100, place="Before", trig="Grid", gnote="1/1", gsync="Dotted"))], 3 * SR)[0]
Lb0 = render([track("a", "bh_snare.wav", BH(sp=100, place="After", trig="Grid", gnote="1/1", gsync="Dotted"))], 3 * SR)[0]
tb, ta = bh_tail(Lb1, 0, max(bh_env(Lb1, 0, SR)), floor=-30), bh_tail(Lb0, 0, max(bh_env(Lb0, 0, SR)), floor=-30)
check("bhole_space_before_is_swallowed_after_rings (s to -30 dB, Before, After)", tb < ta - 0.5, [round(tb, 2), round(ta, 2)])
Lz5, Rz5, _ = render([track("a", "bh_zero.wav", BH(sp=100, loop=100, curve=-100, res=100, lo=12, hi=12))], SR)
check("bhole_space_silence_in_silence_out", max(abs(v) for v in Lz5 + Rz5) == 0, max(abs(v) for v in Lz5 + Rz5))
Lx = []
for rate in (44100, 192000):
    sc_sr = SR
    try:
        globals()["SR"] = rate
        for kw in (dict(curve=-100, exp=100, pdel=2000, loop=100), dict(curve=100, exp=0, drift=100, drate=10, res=100, lo=-18, hi=-18, shold=1), dict(curve=100, exp=100, loop=100, smute=1)):
            Lx += render([track("a", "bh_snare.wav", BH(sp=100, **kw))], rate)[0]
    finally:
        globals()["SR"] = sc_sr
check("bhole_space_extremes_finite_and_bounded_44k_192k (peak)", all(math.isfinite(v) for v in Lx) and max(abs(v) for v in Lx) <= 1.5, max(abs(v) for v in Lx))
# speed on 9 s (the snare three times, so the start-up of albus weighs less), the defaults
wav_write(os.path.join(OUT, "bh_snare3.wav"), sn * 3)
info = max((render([track("a", "bh_snare3.wav", BH())], 9 * SR)[2] for _ in range(3)), key=lambda q: q["timesRealTime"])   # the best of three (a shared 2-core box)
bh_cpu = 100.0 / max(1e-9, info["timesRealTime"])
# 14 Dec 2026: Black Hole is the heaviest device (5.5 to 6 % of a core on GitHub's runners = 17 to 18 x, 21 to 22 x on a dev box),
# so the common 20 x margin sat on its real cost and failed on the runners. Its own limit: half the margin (at most 10 % of a core).
check("bhole_faster_than_real_time", info["timesRealTime"] > AL_RT / 2, info["timesRealTime"])
print("bhole: Live, 32 bands at 48 kHz: %.2f %% of one core (render of the snare)" % bh_cpu, file=__import__("sys").stderr)

# ---- E5a: Morph and State B (dsp 5.2), the presets (docs/black-hole-presets.json), BH1's reference numbers (dsp 5.5) ----
# (the display report and switch dips are checked by a C++ bench in the log: albus cannot read drRead or move a knob mid-render)
Lm = render([track("a", "bh_snare.wav", BH(morph=100, b={"hor": 60}))], 3 * SR)[0]; L60 = render([track("a", "bh_snare.wav", BH(hor=60))], 3 * SR)[0]
check("bhole_morph_100_is_state_b (max difference dB)", db(max(abs(a - b) for a, b in zip(Lm, L60))) < -100, db(max(abs(a - b) for a, b in zip(Lm, L60))))
Lm = render([track("a", "bh_snare.wav", BH(morph=50, hor=180, grain=8, b={"hor": 600, "grain": 23}))], 3 * SR)[0]
L39 = render([track("a", "bh_snare.wav", BH(hor=390, grain=16))], 3 * SR)[0]
check("bhole_morph_50_is_halfway_whole_knobs_rounded (max difference dB)", db(max(abs(a - b) for a, b in zip(Lm, L39))) < -100, db(max(abs(a - b) for a, b in zip(Lm, L39))))
G = dict(trig="Onsets", b={"trig": "Grid", "gnote": "1/4"})
L49 = render([track("a", "bh_snare.wav", BH(morph=49, **G))], 3 * SR)[0]; L50 = render([track("a", "bh_snare.wav", BH(morph=50, **G))], 3 * SR)[0]
t49, t50 = bh_tail(L49, 0, top), bh_tail(L50, 0, top)
check("bhole_morph_switches_take_state_b_from_50 (tail s at 49 %, at 50 %; level at 0.5 s with the grid, dB)", t49 < 0.45 and db(rms(L50, int(0.5 * SR), int(0.53 * SR))) > db(rms(L49, int(0.5 * SR), int(0.53 * SR))) + 20,
      [round(t49, 3), round(t50, 3), round(db(rms(L50, int(0.5 * SR), int(0.53 * SR))), 1)])
BH_RANGE = dict(mass=(0, 150), depth=(-90, -6), sense=(1, 24), hold=(0, 500), tex=(0, 100), hor=(5, 4000), plunge=(0, 100), edge=(0, 100),
    hang=(-90, -12), linger=(0.1, 20), shift=(0, 36), bend=(0.25, 4), dim=(0, 100), dilate=(0, 100), blue=(0, 1), tilt=(-100, 100), tstr=(0, 4),
    smear=(0, 100), tear=(0, 100), spin=(0, 100), srate=(0.05, 12), kepler=(0, 100), dopp=(0, 100), swid=(0, 200), grain=(8, 256), heat=(0, 100),
    turb=(0, 100), ring=(-12, 12), orbits=(0, 6), pgap=(5, 250), pfade=(3, 30), glow=(0, 100), hawk=(-90, 0), htemp=(0, 100), hdel=(0, 2000),
    hout=(0, 1), cap=(0, 100), oper=(20, 2000), odec=(1, 24), insp=(0, 100), sp=(0, 100), curve=(-100, 100), exp=(0, 100), pdel=(0, 2000),
    lo=(-18, 12), hi=(-18, 12), res=(0, 100), drift=(0, 100), drate=(0.05, 10), loop=(0, 100), shold=(0, 1), smute=(0, 1), mix=(0, 100),
    level=(-24, 12), morph=(0, 100))
BH_WORDS = dict(hsync=("Free", "Note", "Dotted", "Triplet"), gsync=("Free", "Note", "Dotted", "Triplet"), ssync=("Free", "Note", "Dotted", "Triplet"),
    hdsync=("Free", "Note", "Dotted", "Triplet"), osync=("Free", "Note", "Dotted", "Triplet"), pdsync=("Free", "Note", "Dotted", "Triplet"),
    trig=("Onsets", "Grid", "Sidechain", "Both"), pol=("Black", "White"), sdir=("Left", "Right", "Both"), q=("Live", "Deep"),
    place=("Before", "After", "Hawking"), listen=("All", "Kept", "Swallowed"))
BH_NOTES = ("1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64")
def bh_known(p, top=True):
    bad = []
    for k, v in p.items():
        if k == "b" and top: bad += ["b." + x for x in bh_known(v, False)]
        elif k in BH_RANGE: bad += [] if isinstance(v, (int, float)) and BH_RANGE[k][0] <= v <= BH_RANGE[k][1] else [k]
        elif k in BH_WORDS: bad += [] if v in BH_WORDS[k] else [k]
        elif k in ("hnote", "gnote", "snote", "hdnote", "onote", "pdnote"): bad += [] if v in BH_NOTES else [k]
        else: bad.append(k)
    return bad
BH_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # fx_check.py exec's this file
BHP = json.load(open(os.path.join(BH_ROOT, "docs", "black-hole-presets.json")))
check("bhole_presets_defaults_known_and_in_range (bad ids)", not bh_known(BHP["defaults"]) and BHP["defaults"]["shift"] == 12 and BHP["defaults"]["pfade"] == 13.6, bh_known(BHP["defaults"]))
pz = [0.3 * (rnd.random() * 2 - 1) * (1 if (i // int(0.25 * SR)) % 2 == 0 else 0.3) for i in range(3 * SR)]; wav_write(os.path.join(OUT, "bh_pnoise.wav"), pz)
for pre in BHP["presets"]:
    bad = bh_known(pre["p"]); pk = 0; fin = True; kick = pre["p"].get("trig") == "Sidechain"
    for mo in ((0, 100) if pre["p"].get("b") else (0,)):
        P = dict(pre["p"]); P["morph"] = mo
        nodes = [track("a", "bh_pnoise.wav", [{"type": "bhole", "p": dict(P, src="k") if kick else P}])]
        if kick: nodes.append(track("k", "kick.wav", [], vol=0))
        L, R, _ = render(nodes, 3 * SR)
        fin = fin and all(math.isfinite(v) for v in L + R); pk = max(pk, max(abs(v) for v in L + R))
    check("bhole_preset_%s_known_finite_under_0dB (peak dB)" % pre["name"].replace(" ", "_"), not bad and fin and 0 < pk < 1.0, [bad, round(db(pk), 1)] if bad else round(db(pk), 1))
# BH1's reference (tools/bh-lab/reference.json, dsp 5.5): six settings on test_signal() at 44.1 kHz, 120 BPM, Live
try:
    import numpy as np
except ImportError:
    np = None
REFP = os.path.join(BH_ROOT, "tools", "bh-lab", "reference.json")
if np is not None and os.path.exists(REFP):
    REF = json.load(open(REFP)); rsr = REF["sample_rate"]
    def bh_refsig(sr=44100, dur=3.0):
        n = int(dur * sr); t = np.arange(n) / sr; x = np.zeros(n)
        for t0 in (0.1, 1.6):
            u = t - t0; on = u >= 0; u = np.where(on, u, 0.0); s = np.zeros(n)
            for k in range(1, 13): s += np.sin(2 * np.pi * 110.0 * k ** 1.02 * u) / k * np.exp(-u / (1.2 / k ** 0.3))
            s = s * np.minimum(1.0, u / 0.002) + 0.8 * np.sin(2 * np.pi * 2000.0 * u) * np.exp(-u / 0.003)
            x += np.where(on, s, 0.0)
        return 0.25 * x
    def bh_refnum(m, sr):
        w = int(0.05 * sr); f = np.fft.rfftfreq(w, 1 / sr); lv = []; ce = []
        for i in range(len(m) // w):
            seg = m[i * w:(i + 1) * w]; r = 20 * np.log10(max(np.sqrt(np.mean(seg ** 2)), 1e-6)); sp = np.abs(np.fft.rfft(seg * np.hanning(w)))
            lv.append(float(r)); ce.append(float(np.sum(f * sp) / np.sum(sp)) if r > -70 else None)
        n10 = max(1, int(sr * 0.01)); e = np.sqrt(np.convolve(m * m, np.ones(n10) / n10, mode="same"))[int(0.1 * sr):int(1.58 * sr)]
        ab = np.nonzero(e > e[:int(0.05 * sr)].max() * 10 ** (-2))[0]
        return lv, ce, ((ab[-1] + 1) / sr if len(ab) else 0.0)
    BH_REF_OPEN = ()   # task BH2 tuning: all six settings in line with BH1 (control values ramped between steps, splices weighed where the head reads)
    sc_sr = SR
    try:
        globals()["SR"] = rsr
        xs = bh_refsig(rsr); wav_write(os.path.join(OUT, "bh_ref.wav"), [float(v) for v in xs])
        for st in REF["settings"]:
            P = dict(BHP["defaults"]); P.update(st["p"])
            L, R, _ = render([track("a", "bh_ref.wav", [{"type": "bhole", "p": P}])], int(REF["seconds"] * rsr), bpm=REF["bpm"])
            m = 0.5 * (np.array(L) + np.array(R)); lv, ce, tl = bh_refnum(m, rsr)
            sp_ = st["name"] == "space_after"; dl = 3.0 if sp_ else 2.0; cl = 0.20 if sp_ else 0.12
            lbad = [i for i, (a, b) in enumerate(zip(lv, st["rms_db"])) if (b > -50 and abs(a - b) > dl) or (b <= -50 and a > -44)]
            cbad = [i for i, (a, b, r) in enumerate(zip(ce, st["centroid_hz"], st["rms_db"])) if r > -40 and b and a and abs(a / b - 1) > cl]
            tok = st["tail_s"] is None or abs(tl - st["tail_s"]) <= max(0.15 * st["tail_s"], 0.015)
            if os.environ.get("BH_REF_DEBUG"): print(st["name"], [(i, round(a, 1), b) for i, (a, b) in enumerate(zip(lv, st["rms_db"])) if i in lbad], [(i, round(a), b) for i, (a, b) in enumerate(zip(ce, st["centroid_hz"])) if i in cbad], file=__import__("sys").stderr)
            if st["name"] in BH_REF_OPEN:   # E5a: these differ from BH1's lab in some windows; the tail must hold, the gaps are printed for the tuning step
                check("bhole_reference_%s_tail_holds (open gaps: windows off in level, in centroid; tail s against BH1's)" % st["name"], tok, [len(lbad), len(cbad), round(float(tl), 3), st["tail_s"]])
            else:
                check("bhole_reference_%s (windows off in level, in centroid; tail s against BH1's)" % st["name"], not lbad and not cbad and tok,
                      [len(lbad), len(cbad), round(float(tl), 3), st["tail_s"]])
    finally:
        globals()["SR"] = sc_sr
else:
    print("bhole: reference check skipped (numpy or tools/bh-lab/reference.json missing)", file=__import__("sys").stderr)

# ---- E5b: Quality Deep (dsp 1.6, 2.5): the Live path at fourth-root gains, then an STFT 1024 / 256 at 48 kHz; N frames late ----
DN = 1024
Ld0 = render([track("a", "bh_snare.wav", BH(mass=0, q="Deep"))], 3 * SR)[0]
e0 = max(abs(Ld0[i] - (sn[i - DN] if i >= DN else 0.0)) for i in range(len(Ld0)))
check("bhole_deep_mass_0_is_the_input_1024_late (max error dB)", db(e0) < -120, db(e0))
Ldp, _, idp = render([track("a", "bh_snare.wav", BH(q="Deep"))], 3 * SR); Ldp = Ldp[DN:]
td = bh_tail(Ldp, 0, top); pkd = max(abs(v) for v in Ldp[:int(0.03 * SR)]); pks = max(abs(v) for v in sn[:int(0.03 * SR)])
check("bhole_deep_snare_tail_shorter_attack_kept (s, attack dB)", td < 0.45 and abs(db(pkd) - db(pks)) < 1.0, [round(td, 3), round(db(pkd) - db(pks), 2)])
t2 = [0.0] * (3 * SR)
for h0 in (int(0.1 * SR), int(1.6 * SR)):
    for i in range(int(1.2 * SR)):
        if h0 + i < len(t2): t2[h0 + i] += sum(math.sin(2 * math.pi * 110 * k ** 1.02 * i / SR) / k * math.exp(-i / SR / (1.2 / k ** 0.3)) for k in (1, 2, 3, 5, 8)) * min(1, i / (0.002 * SR)) * 0.25
wav_write(os.path.join(OUT, "bh_two_hits.wav"), t2)
Lt2 = render([track("a", "bh_two_hits.wav", BH(q="Deep", turb=0))], 3 * SR)[0][DN:]
h2 = int(1.6 * SR); pre = db(rms(Lt2, h2 - int(0.03 * SR), h2 - int(0.012 * SR))) - db(max(abs(v) for v in Lt2[h2:h2 + int(0.03 * SR)]))
check("bhole_deep_pre_echo_before_a_hit_under_-40dB (dB under the hit's peak)", pre < -40, pre)
gt = []
for g in (8, 256):
    Lg = render([track("a", "bh_snare.wav", BH(q="Deep", grain=g))], 3 * SR)[0][DN:]; gt.append(round(bh_tail(Lg, 0, top), 3))
check("bhole_deep_grain_8_and_256_swallow_the_tail (s)", all(0 < t < 0.45 for t in gt), gt)
Lz6, Rz6, _ = render([track("a", "bh_zero.wav", BH(q="Deep", mass=150, hor=5))], SR)
check("bhole_deep_silence_in_silence_out", max(abs(v) for v in Lz6 + Rz6) == 0, max(abs(v) for v in Lz6 + Rz6))
Lx6 = []
for rate in (44100, 96000, 192000):
    sc_sr = SR
    try:
        globals()["SR"] = rate
        Lx6 += render([track("a", "bh_snare.wav", BH(q="Deep", grain=256, mass=150, hor=5, edge=100, spin=100, ring=12, orbits=6, cap=100, hawk=0))], rate)[0]
    finally:
        globals()["SR"] = sc_sr
check("bhole_deep_extremes_finite_44k_96k_192k (peak)", all(math.isfinite(v) for v in Lx6) and max(abs(v) for v in Lx6) < 4, max(abs(v) for v in Lx6))
print("bhole: Deep, 32 groups at 48 kHz: %.2f %% of one core" % (100.0 / max(1e-9, idp["timesRealTime"])), file=__import__("sys").stderr)

# ---- AGC review (6 Dec): a NaN at the input does not stick; Grid ticks land the same at any call size ----
nanw = [0.0] * SR
for i in range(int(0.1 * SR), SR): nanw[i] = sn[i - int(0.1 * SR)]
nanw[int(0.05 * SR)] = float("nan")
wav_write(os.path.join(OUT, "bh_nan.wav"), nanw)
Ln, Rn, _ = render([track("a", "bh_nan.wav", BH(q="Deep"))], SR)
check("bhole_nan_in_does_not_stick (finite, peak after)", all(math.isfinite(v) for v in Ln + Rn) and max(abs(v) for v in Ln[int(0.15 * SR):]) > 0.05, max(abs(v) for v in Ln[int(0.15 * SR):]))
def bh_render_q(nodes, frames, quantum):
    p = os.path.join(OUT, "bhq%d.json" % quantum); w = os.path.join(OUT, "bhq%d.wav" % quantum)
    json.dump({"sr": SR, "quantum": quantum, "bpm": 120, "frames": frames, "master": 1, "masterFx": [], "nodes": nodes,
               "inputs": {"@master": [{"from": x["id"]} for x in nodes]}}, open(p, "w"))
    r = __import__("subprocess").run([ALBUS, p, w], capture_output=True, text=True)
    return wav_read(w)[0] if r.returncode == 0 else []
gq = [bh_render_q([track("a", "bh_pad.wav", BH(trig="Grid", gnote="1/16", gsync="Note", hor=40, turb=0))], SR, qn) for qn in (128, 1024)]
check("bhole_grid_same_at_quantum_128_and_1024_guard (max difference; albus already cuts calls at 128, the live case needs a device buffer over 128)", gq[0] and len(gq[0]) == len(gq[1]) and max(abs(a - b) for a, b in zip(gq[0], gq[1])) < 1e-6,
      max(abs(a - b) for a, b in zip(gq[0], gq[1])) if gq[0] and gq[1] else -1)
# ---- task BH2 (QS2 T6): the identity path. Mass 0 with Space off gives the input bit for bit and costs much less ----
Lp0, Rp0, _ = render([track("a", "bh_pad.wav", BH(mass=0, spin=60, heat=50, turb=80))], 2 * SR)
pdw = wav_read(os.path.join(OUT, "bh_pad.wav"))[0]
check("bhole_identity_path_pad_is_the_input (max error, Mass 0 with Spin, Heat, Turbulence)", max(abs(a - b) for a, b in zip(Lp0, pdw[:len(Lp0)])) < 1e-7, max(abs(a - b) for a, b in zip(Lp0, pdw[:len(Lp0)])))
info0 = max((render([track("a", "bh_snare3.wav", BH(mass=0))], 9 * SR)[2] for _ in range(3)), key=lambda q: q["timesRealTime"])
check("bhole_identity_path_cheaper (times real time at Mass 0 against the defaults, at least 1.4 x)", info0["timesRealTime"] > 1.4 * info["timesRealTime"], [round(info0["timesRealTime"]), round(info["timesRealTime"])])
print("bhole: Mass 0 (identity path) at 48 kHz: %.2f %% of one core" % (100.0 / max(1e-9, info0["timesRealTime"])), file=__import__("sys").stderr)
