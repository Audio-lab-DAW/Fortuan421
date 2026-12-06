# task BH1 run 4: the measurements of Space (docs/black-hole-dsp.md 4.9).  python3 tools/bh-lab/run4_measure.py
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import bhspace as SP, sounds as S, measure as M

SR = 44100
R = {}


def imp(sec):
    x = np.zeros((2, int(sec * SR))); x[:, 0] = 1.0
    return x


def band(y, lo, hi):
    return signal.sosfilt(signal.butter(4, [lo, hi], 'band', fs=SR, output='sos'), y)


def t60(h, lo=500.0, hi=2000.0, a=-5.0, b=-25.0):
    """Decay time from the backward-integrated energy, a line through a..b dB (or what the render holds)."""
    e = band(h, lo, hi) ** 2
    sch = np.cumsum(e[::-1])[::-1]; sch = 10 * np.log10(sch / sch[0] + 1e-30)
    lim = sch[int(0.9 * len(sch))] + 1.0                 # do not fit into the render's end
    b = max(b, lim)
    if b > a - 1.0:
        a, b = -0.5, max(lim, -3.0)
    i0 = np.argmax(sch <= a); i1 = np.argmax(sch <= b)
    if i1 <= i0 + 10:
        return float('nan')
    p = np.polyfit(np.arange(i0, i1) / SR, sch[i0:i1], 1)
    return float(-60.0 / p[0])


def ned_time(h, target=0.9, win=0.02):
    """Abel and Huang's echo density: the share of samples outside one standard deviation in a 20 ms window, against
    a normal signal's 0.3173. Returns the time where it first reaches the target."""
    w = int(win * SR); hop = w // 4
    for i in range(0, len(h) - w, hop):
        seg = h[i:i + w]; sd = np.sqrt(np.mean(seg ** 2))
        if sd > 0 and np.mean(np.abs(seg) > sd) / 0.3173 >= target:
            return (i + w / 2) / SR
    return float('nan')


def ring_db(h, t0, t1, lo=100.0, hi=8000.0, N=8192):
    """Metallic ringing: single spectra of 186 ms pieces of the tail (5 Hz wide bins) against the local median of their
    neighbours in the same piece (third octave); the 99.9th percentile of that ratio. A noise-like tail gives 10.0 dB; modes that stick out
    or a comb give more."""
    seg = h[int(t0 * SR):int(t1 * SR)]
    env = np.sqrt(np.convolve(seg ** 2, np.ones(2048) / 2048, 'same')) + 1e-12
    seg = seg / env                                      # take the decay out
    X = np.array([np.abs(np.fft.rfft(seg[i:i + N] * np.hanning(N))) ** 2 for i in range(0, len(seg) - N, N // 2)])
    fr = np.fft.rfftfreq(N, 1 / SR)
    k = np.nonzero((fr >= lo) & (fr <= hi))[0]
    med = np.stack([np.median(X[:, np.searchsorted(fr, fr[i] / 2 ** (1 / 6)):np.searchsorted(fr, fr[i] * 2 ** (1 / 6)) + 1], axis=1) for i in k], axis=1)
    return float(10 * np.log10(np.percentile(X[:, k] / med, 99.9)))


def rms(v):
    return float(np.sqrt(np.mean(v ** 2)))


def r1(v):
    return round(float(v), 2)


# 1. decay time against the target
tab = {}
for ex in (0, 30, 60, 85, 100):
    for cv in (0, 25, 50, 75, 100):
        P = dict(curve=cv, exp=ex, drift=0)
        T = SP.decay_time({**SP.D4, **P})
        h = SP.space(imp(min(max(2.5 * T, 3.0), 60.0)), P)[0]
        tab['exp%d_curve%d' % (ex, cv)] = dict(target=r1(T), at_150_350=r1(t60(h, 150, 350)), at_500_2k=r1(t60(h)))
R['decay'] = tab
print('decay', {k: tuple(v.values()) for k, v in tab.items()})

# 2. echo density and ringing, with and without the all-pass inside the lines
ed = {}
for ex in (0, 60, 85, 100):
    for inl in (True, False):
        P = dict(curve=50, exp=ex, drift=20)
        h = SP.space(imp(8.0), P, inline=inl)[0]
        T = SP.decay_time({**SP.D4, **P})
        ed['exp%d_%s' % (ex, 'allpass' if inl else 'plain')] = dict(density_09_at_s=r1(ned_time(h)), ring_db=r1(ring_db(h, 1.0, 5.0)))
R['density_ring'] = ed
print('density', ed)
rg = {}
for name, P in (('default', dict()), ('drift0', dict(drift=0)), ('drift100', dict(drift=100)), ('curve100', dict(curve=100)),
                ('curve100_drift0', dict(curve=100, drift=0)), ('tiny_curve100', dict(exp=0, curve=100)), ('huge', dict(exp=100, curve=70))):
    h = SP.space(imp(10.0), P)
    rg[name] = dict(left=r1(ring_db(h[0], 2.0, 9.0)), right=r1(ring_db(h[1], 2.0, 9.0)),
                    lr_corr=r1(np.corrcoef(h[0][SR:], h[1][SR:])[0, 1]))
R['ring'] = rg
print('ring', rg)

# 3. level at every Expanse and Curve: a snare hit's wet peak window, and steady noise
rng = np.random.default_rng(4)
noise = rng.standard_normal((2, 12 * SR)) * 0.1
sn = S.snare_hit(); snx = np.zeros((2, 6 * SR)); snx[:, :len(sn)] = sn[:6 * SR]
lev = {}
for ex in (0, 30, 60, 85, 100):
    for cv in (0, 50, 100):
        P = dict(curve=cv, exp=ex)
        yn = SP.space(noise, P); ys = SP.space(snx, P)
        e = M.rms_env(ys[0], 50.0)
        lev['exp%d_curve%d' % (ex, cv)] = dict(noise_wet_minus_dry_db=r1(M.db(rms(yn[:, 8 * SR:]) / rms(noise))),
                                                 snare_wet_peak50ms_db=r1(M.db(e.max() / (M.rms_env(snx[0], 50.0).max()))))
R['level'] = lev
print('level', lev)

# 4. shelves and resonance: decay time per band
P0 = dict(curve=50, exp=60, drift=0)
sh = {}
for name, P in (('flat', {}), ('lo-18', dict(lo=-18)), ('lo+12', dict(lo=12)), ('hi-18', dict(hi=-18)), ('hi+12', dict(hi=12)),
                ('res100', dict(res=100)), ('lo+12_hi+12_res100', dict(lo=12, hi=12, res=100))):
    h = SP.space(imp(20.0), {**P0, **P})[0]
    sh[name] = dict(t_80_160=r1(t60(h, 80, 160)), t_330_370=r1(t60(h, 330, 370)), t_700_1000=r1(t60(h, 700, 1000)),
                    t_1900_2100=r1(t60(h, 1900, 2100)), t_6k_10k=r1(t60(h, 6000, 10000)))
R['shelves'] = dict(target_mid=r1(SP.decay_time({**SP.D4, **P0})), **sh)
print('shelves', R['shelves'])

# 5. Light delay, the inverse half
h = SP.space(imp(2.0), dict(pdel=500, curve=0))[0]
R['light_delay_500_first_ms'] = r1(np.argmax(np.abs(h) > 1e-9) / SR * 1000)
inv = {}
for cv in (-25, -50, -100):
    for ex in (30, 60, 100):
        h = SP.space(imp(8.0), dict(curve=cv, exp=ex))
        e = M.rms_env(np.sqrt(0.5 * (h[0] ** 2 + h[1] ** 2)), 30.0); ip = int(np.argmax(e)); edb = M.db(e / e.max())
        after = np.nonzero(edb[ip:] < -30)[0]
        q = int(np.argmax(edb > -30))
        seg = M.db(M.rms_env(np.sqrt(0.5 * (h[0] ** 2 + h[1] ** 2)), 60.0))[q:ip:int(0.01 * SR)]   # the way up, 60 ms windows
        dip = float(np.max(np.maximum.accumulate(seg) - seg)) if len(seg) else 0.0
        inv['curve%d_exp%d' % (cv, ex)] = dict(peak_at_s=r1(ip / SR), rise_from_m30_s=r1((ip - q) / SR),
                                                 stop_to_m30_s=r1(after[0] / SR if len(after) else float('nan')),
                                                 largest_dip_on_the_way_up_db=r1(dip))
R['inverse'] = inv
print('inverse', inv)

# 6. Loop: one turn's energy, echoes, and stability at 100 with everything pushed
lp = {}
for name, P in (('curve0', dict(curve=0)), ('curve50', dict(curve=50)), ('curve100', dict(curve=100)), ('tiny', dict(exp=0, curve=30)),
                ('huge', dict(exp=100, curve=30)), ('inverse', dict(curve=-60))):
    x = np.zeros((2, 30 * SR)); x[:, :2000] = rng.standard_normal((2, 2000)) * 0.05
    y, d, red = SP.space(x, P, want=True)
    lp[name] = r1(10 * np.log10(np.sum((y * d['lnorm']) ** 2) / np.sum(x ** 2)))   # Low, High 0: the colour shelves are flat   # the return's energy against the input's
R['loop_turn_energy_db'] = lp
print('loop turn', lp)
x = np.zeros((2, 8 * SR)); x[:, :len(sn)] = sn[:8 * SR]
y = SP.space(x, dict(curve=0, exp=30, pdel=400, loop=70))
e = M.rms_env(y[0], 20.0)
pk = [float(M.db(e[int((0.4 * k + 0.0) * SR):int((0.4 * k + 0.4) * SR)].max())) for k in range(1, 7)]
R['loop70_echo_levels_db'] = [r1(v) for v in pk]
R['loop70_step_db'] = r1(np.mean(np.diff(pk)))
print('loop echoes', pk)
drums = S.drum_loop()[0]; dr = np.tile(drums, 12)[:60 * SR]; dr = np.vstack([dr, dr])
stab = {}
for name, P in (('loop100_default', dict(loop=100)),
                ('loop100_all_pushed', dict(loop=100, curve=100, exp=100, lo=12, hi=12, res=100, drift=100, drate=10)),
                ('loop100_tiny_pushed', dict(loop=100, curve=100, exp=0, lo=12, hi=12, res=100)),
                ('loop100_short_delay', dict(loop=100, curve=0, exp=30, pdel=250)),
                ('loop100_inverse', dict(loop=100, curve=-100, exp=60))):
    y, d, red = SP.space(dr, P, want=True)
    stab[name] = dict(peak_first_30s_db=r1(M.db(np.abs(y[:, :30 * SR]).max())), peak_last_30s_db=r1(M.db(np.abs(y[:, 30 * SR:]).max())),
                      rms_last_10s_db=r1(M.db(rms(y[:, 50 * SR:]))), limiter_at_most_db=r1(M.db(red.min())),
                      dc_db=r1(M.db(abs(np.mean(y[:, 50 * SR:])) + 1e-12)))
# the input stops after 10 s: does Loop 100 hold the sound?
x = dr.copy(); x[:, 10 * SR:] = 0
y = SP.space(x, dict(loop=100))
stab['loop100_after_input_stops'] = dict(rms_10_15s_db=r1(M.db(rms(y[:, 10 * SR:15 * SR]))), rms_55_60s_db=r1(M.db(rms(y[:, 55 * SR:]))))
R['stability'] = stab
print('stability', stab)

# 7. Hold and Mute: level kept, no clicks
pad = S.pad(); x = np.tile(pad, 8)[:40 * SR]; x = np.vstack([x, x])
hold = np.zeros(40 * SR, np.uint8); hold[3 * SR:] = 1
hm = {}
for name, P in (('default', {}), ('drift100', dict(drift=100, drate=2)), ('lo-18_hi-18', dict(lo=-18, hi=-18)), ('tiny', dict(exp=0))):
    y = SP.space(x, P, hold=hold)
    hm['hold_' + name] = dict(rms_4_5s_db=r1(M.db(rms(y[:, 4 * SR:5 * SR]))), rms_39_40s_db=r1(M.db(rms(y[:, 39 * SR:]))),
                              hi_8k_4_22s_db=r1(M.db(rms(signal.sosfilt(signal.butter(4, 8000, 'high', fs=SR, output='sos'), y[0, 4 * SR:22 * SR])))),
                              hi_8k_22_40s_db=r1(M.db(rms(signal.sosfilt(signal.butter(4, 8000, 'high', fs=SR, output='sos'), y[0, 22 * SR:])))),
                              hi_8k_4_5s_db=r1(M.db(rms(signal.sosfilt(signal.butter(4, 8000, 'high', fs=SR, output='sos'), y[0, 4 * SR:5 * SR])))),
                              hi_8k_39_40s_db=r1(M.db(rms(signal.sosfilt(signal.butter(4, 8000, 'high', fs=SR, output='sos'), y[0, 39 * SR:])))))
# clicks: an 80 Hz sine through the reverb, Hold and Mute switched on and off; the energy above 2 kHz around the switch
t = np.arange(8 * SR) / SR; sine = 0.5 * np.sin(2 * np.pi * 80 * t); x = np.vstack([sine, sine])
sw = np.zeros(8 * SR, np.uint8); sw[3 * SR:5 * SR] = 1
hp = signal.butter(6, 2000, 'high', fs=SR, output='sos')
for name, kw in (('hold', dict(hold=sw)), ('mute', dict(mute=sw)), ('none', {})):
    y = SP.space(x, dict(curve=30), **kw)[0]
    z = signal.sosfilt(hp, y)
    hm['click_' + name + '_db'] = r1(M.db(np.abs(z[int(2.9 * SR):int(5.5 * SR)]).max() / np.abs(y[2 * SR:3 * SR]).max()))
y = SP.space(x, dict(curve=30), mute=sw)[0]
hm['mute_tail_after_1s_db'] = r1(M.db(rms(y[4 * SR:int(4.2 * SR)]) / rms(y[2 * SR:3 * SR])))
R['hold_mute'] = hm
print('hold mute', hm)

# 8. Drift: no zipper noise from the moving all-pass read (a 1 kHz sine, the energy above 6 kHz), and the pitch spread
t = np.arange(6 * SR) / SR; sine = 0.05 * np.sin(2 * np.pi * 1000 * t); x = np.vstack([sine, sine])
dz = {}
for name, P in (('drift0', dict(drift=0)), ('drift20', dict()), ('drift100_10hz', dict(drift=100, drate=10)), ('drift100_05hz', dict(drift=100))):
    y = SP.space(x, P)[0][3 * SR:]
    X = np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2; fr = np.fft.rfftfreq(len(y), 1 / SR)
    tot = X.sum(); near = X[(fr > 980) & (fr < 1020)].sum()
    cen = np.sum(fr[(fr > 900) & (fr < 1100)] * X[(fr > 900) & (fr < 1100)]) / X[(fr > 900) & (fr < 1100)].sum()
    sd = np.sqrt(np.sum((fr[(fr > 900) & (fr < 1100)] - cen) ** 2 * X[(fr > 900) & (fr < 1100)]) / X[(fr > 900) & (fr < 1100)].sum())
    dz[name] = dict(above_6k_db=r1(10 * np.log10(X[fr > 6000].sum() / tot + 1e-30)), spread_cents=r1(1200 * np.log2((1000 + sd) / 1000)))
R['drift'] = dz
print('drift', dz)

# 9. the cost: operations a sample (counted from the kernel)
R['cost'] = 'per sample: 16 x (1 all-pass read, 1 all-pass, 2 first-order shelves, 2 biquads, 1 sine) + 8 diffusers + one 16-point Hadamard (64 adds) + 48 taps x 2 in the inverse half'

json.dump(R, open(os.path.join(HERE, 'run4_numbers.json'), 'w'), indent=1)
print('written run4_numbers.json')
