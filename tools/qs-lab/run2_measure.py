# Task QS1 run 2: the numbers behind docs/quasar-dsp.md sections 5 and 6 (Drone and Disk). Writes run2_numbers.json.
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import qsgas as G

SR = G.SR
R = {}


def rms_db(x):
    return float(20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-12))


def st(r):
    return float(12 * np.log2(r))


# ---- Perseus: the real pitch and its folding
f0 = G.PERSEUS_HZ
bb4 = 440 * 2 ** (1 / 12)
kpc_km = 3.0857e16
R['perseus'] = dict(period_years=9.6e6, hz=f0, up57_hz=f0 * 2 ** 57, up58_hz=f0 * 2 ** 58, factor57=2.0 ** 57, factor58=2.0 ** 58,
                    b_flat4_hz=bb4, cents_above_b_flat4=1200 * np.log2(f0 * 2 ** 57 / bb4),
                    period_from_11kpc_1170kms_years=11 * kpc_km / 1170 / G.YEAR,
                    up57_from_rounded_hz=2 ** 57 / (11 * kpc_km / 1170),
                    b_flat_57_octaves_below_b_flat4_period_years=1 / (bb4 / 2 ** 57) / G.YEAR,
                    middle_c_down_57_period_years=1 / (261.626 / 2 ** 57) / G.YEAR)

# ---- Drone: pitch bend with direction, the scan, the bubbles, levels
th = np.linspace(0, G.TAU, 3601)
W = G.DR_W[0] * np.sin(th) + G.DR_W[1] * np.sin(2 * th + G.DR_W[2]) + G.DR_W[3] * np.sin(3 * th + G.DR_W[4])
R['drone'] = dict(bend_cents_at_moan_100=[float(100 * W.min()), float(100 * W.max())],
                  scan_turn_seconds={str(s): 1 / (0.02 + 0.45 * (s / 100) ** 2) for s in (0, 30, 50, 100)},
                  band_Q=[min(100.0, 60.0 + 8 * k) for k in range(12)],
                  build_up_ms_first_band={str(f): 1000 * 60 / (np.pi * f) for f in (58.27, 116.54, 466.16)})
lev = {}
for N in (1, 2, 4, 8, 12):
    y = G.drone(116.54, 24.0, dict(dripple=N, dcav=0, dscan=30, dmoan=40))
    lev[str(N)] = dict(rms_db=rms_db(y[SR:]), peak_db=float(20 * np.log10(np.abs(y).max())))
R['drone']['level_by_ripples_Bb2'] = lev
for f in (58.27, 466.16):
    y = G.drone(f, 24.0, dict(dripple=4, dcav=0))
    R['drone']['level_ripples4_%g' % f] = dict(rms_db=rms_db(y[SR:]), peak_db=float(20 * np.log10(np.abs(y).max())))
# the bubbles: level in and out of a bubble (scan fast enough to cross all four in the render)
y, TH = G.drone(116.54, 30.0, dict(dripple=4, dcav=100, dscan=50, dmoan=0), want=True)
m = np.sqrt(signal.sosfiltfilt(signal.butter(2, 3, fs=SR, output='sos'), np.mean(y, axis=1) ** 2).clip(1e-12))
tu = TH / G.TAU
ins = (np.abs(tu - 0.20) < 0.03) | (np.abs(tu - 0.72) < 0.03); out = (np.abs(tu - 0.05) < 0.03) | (np.abs(tu - 0.88) < 0.03)
R['drone']['bubble_drop_db_cavities_100'] = float(20 * np.log10(np.median(m[ins]) / np.median(m[out])))
# the measured pitch of the first band against the direction (Moan 100, slow enough to follow)
y, TH = G.drone(233.08, 40.0, dict(dripple=1, dcav=0, dscan=40, dmoan=100), want=True)
f, t, Z = signal.stft(np.mean(y, axis=1), SR, nperseg=16384, noverlap=12288)
band = (f > 200) & (f < 270); pk = f[band][np.argmax(np.abs(Z[band]), axis=0)]
R['drone']['measured_bend_cents_moan_100'] = [float(1200 * np.log2(np.percentile(pk, 2) / 233.08)), float(1200 * np.log2(np.percentile(pk, 98) / 233.08))]

# ---- Disk
x = G.ring_x(1, 12)
R['disk'] = dict(ring_radii=x.tolist(), ring_semitones_below_note=[st(v ** -1.5) for v in x], heat_levels_db={
    str(h): (20 * np.log10(G.heat_levels(x, h / 100))).tolist() for h in (0, 60, 100)},
    brightest_radius_real=2.25, brightest_ring_semitones_below_note=st(2.25 ** -1.5), hottest_radius_real=49 / 36,
    fifths_stack_outer_edge_8_rings=1.5 ** (7 / 1.5),
    isco_hz_one_sun=dict(spin0=G.isco_hz(1, 0), spin07=G.isco_hz(1, 0.7), spin08=G.isco_hz(1, 0.8), spin09=G.isco_hz(1, 0.9), spin0998=G.isco_hz(1, 0.998)),
    resonance_3_2_radius_GM=10.8, resonance_pair_of_inner_edge_pitch=[(10.8 / 6) ** -1.5 * 2 / 3, (10.8 / 6) ** -1.5],
    resonance_pair_semitones_from_half_and_third=[st((10.8 / 6) ** -1.5 * 2 / 3 * 3), st((10.8 / 6) ** -1.5 * 2)],
    measured_pair_hz_times_suns=[2 * G.QPO_NU0_SUN, 3 * G.QPO_NU0_SUN],
    gro_j1655=dict(suns=6.3, pair_from_fit=[2 * 931 / 6.3, 3 * 931 / 6.3], pair_measured=[300, 450], isco_spin0=G.isco_hz(6.3, 0), isco_spin08=G.isco_hz(6.3, 0.8),
                   note_for_pair_at_third_and_half=900.0))
# flicker: coherence Q of the pulse for several wander depths, and its depth
fl = {}
for wdr in (0.12, 0.18, 0.25):
    _, FL = G.disk(220, 400.0, dict(dflick=100, dfrate=6, dvisc=0), wander=wdr, want=True)
    e = FL[::8] - FL[::8].mean(); fs = SR / 8
    f, P = signal.welch(e, fs, nperseg=2 ** 16)
    b = (f > 3) & (f < 9); i = np.argmax(P[b]); fp = f[b][i]; half = P[b][i] / 2
    above = f[b][P[b] >= half]; fw = max(above.max() - above.min(), f[1] - f[0])
    b2 = (f > 10.5) & (f < 13.5)
    fl[str(wdr)] = dict(peak_hz=float(fp), fwhm_hz=float(fw), Q=float(fp / fw), second_harmonic_db=float(10 * np.log10(P[b2].max() / P[b][i])))
R['disk']['flicker_Q_by_wander'] = fl
R['disk']['flicker_depth_db'] = {str(v): float(20 * np.log10(1 - v / 100 + 1e-3)) for v in (20, 50, 100)}
# viscosity: rms level and the spread of the level over time
vis = {}
for v in (0, 50, 100):
    y = G.disk(220, 20.0, dict(dvisc=v, dflick=0))
    e = np.sqrt(signal.sosfiltfilt(signal.butter(2, 20, fs=SR, output='sos'), np.mean(y, axis=1) ** 2).clip(1e-12))[SR:]
    vis[str(v)] = dict(rms_db=rms_db(y[SR:]), band_Q=3 + 40 * (1 - v / 100), level_swing_db_5_to_95=float(20 * np.log10(np.percentile(e, 95) / np.percentile(e, 5))))
R['disk']['viscosity'] = vis
# hot spots: the Doppler range and the light curve's harmonics
hs = {}
for tilt in (0, 30, 60, 90):
    row = []
    for k in range(6):
        b = G.spot_beta(k, tilt); tune = 0.5 * (1 + np.sqrt(1 - b * b))
        ps = np.linspace(0, G.TAU, 4096, endpoint=False); u = ((1 - b) / (1 - b * np.cos(ps))) ** 4
        H = np.abs(np.fft.rfft(u - u.mean()))
        row.append(dict(beta=float(b), pitch_of_note=1 / (k + 1.0), semitones_up=st(tune / (1 - b)), semitones_down=st(tune / (1 + b)),
                        level_swing_db=float(40 * np.log10((1 + b) / (1 - b))), harmonic2_db=float(20 * np.log10(H[2] / H[1])), harmonic3_db=float(20 * np.log10(H[3] / H[1])),
                        circle_hz_at_rate_6=6 / (8.0 * (k + 1))))
    hs[str(tilt)] = row
R['disk']['hot_spots_by_tilt'] = hs
R['disk']['real_static_redshift_semitones'] = {str(k + 1): st(np.sqrt(1 - 0.5 * (k + 1.0) ** (-2 / 3))) for k in range(6)}
for sp in (1, 3, 6):
    y = G.disk(220, 16.0, dict(dspots=sp, dsk=0, dflick=0, btilt=30))
    R['disk']['level_spots_%d' % sp] = dict(rms_db=rms_db(y[SR:]), peak_db=float(20 * np.log10(np.abs(y).max())))
y = G.disk(220, 16.0, dict(dfifth=100, dflick=0))
f, P = signal.welch(np.mean(y, axis=1), SR, nperseg=2 ** 16)
R['disk']['fifth_peaks_hz'] = [float(f[(f > 60) & (f < 90)][np.argmax(P[(f > 60) & (f < 90)])]), float(f[(f > 95) & (f < 125)][np.argmax(P[(f > 95) & (f < 125)])])]
R['disk']['level_defaults_A3'] = dict(rms_db=rms_db(G.disk(220, 16.0)[SR:]))

json.dump(R, open(os.path.join(HERE, 'run2_numbers.json'), 'w'), indent=1)
print(json.dumps(R, indent=1))
