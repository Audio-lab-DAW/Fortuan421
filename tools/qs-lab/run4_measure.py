# Task QS1 run 4: the reference numbers for the engine's checks (reference.json), each measured here on the real engine too.
# expect = what the law says (docs/quasar-dsp.md, runs 1 to 3); engine = what quasar.cpp plays today; ok = within tol.
import json, os, sys
import numpy as np
from scipy import signal
import qsengine as En, qscore as Q, qsgas as G, qsevents as E, qscheap as C

HERE = os.path.dirname(os.path.abspath(__file__)); SR = En.SR
PURE = dict(mass=0, hor=2000)                 # the hole left out of the way, so the generator's own law is measured


def inst_f(y, lo=20.0):                        # instantaneous pitch of the middle signal (analytic signal), and its level
    m = y.mean(axis=1); a = signal.hilbert(m); ph = np.unwrap(np.angle(a))
    f = np.gradient(ph) * SR / (2 * np.pi); k = int(SR * 0.004) | 1
    return np.convolve(f, np.ones(k) / k, 'same'), np.abs(a)


def at(x, t):
    return float(x[int(t * SR)])


def peak_hz(y, a, b, lo, hi):                  # the strongest spectral peak between lo and hi Hz in the stretch a..b seconds
    m = y.mean(axis=1)[int(a * SR):int(b * SR)]; n = 1 << int(np.ceil(np.log2(len(m) * 8)))
    s = np.abs(np.fft.rfft(m * np.hanning(len(m)), n)); fr = np.fft.rfftfreq(n, 1 / SR); k = (fr >= lo) & (fr <= hi)
    i = np.argmax(s * k); d = 0.5 * (s[i - 1] - s[i + 1]) / (s[i - 1] - 2 * s[i] + s[i + 1] + 1e-20)
    return float((i + d) * SR / n)


def note(f):                                   # the key and Fine that play exactly f
    m = En.midi(f); return m, 1200 * np.log2(f / En.hz(m))


def main():
    checks = []; T0 = 0.05

    def add(cid, what, settings, expect, engine, tol, unit, sec):
        ok = bool(abs(engine - expect) <= tol)
        checks.append(dict(id=cid, what=what, settings=settings, expect=round(float(expect), 4), tol=tol, unit=unit, engine=round(float(engine), 4), ok=ok, dsp=sec))
        print('%-4s %-22s expect %10.3f  engine %10.3f  %s  %s' % ('ok' if ok else 'OFF', cid, expect, engine, unit, what))

    # ---- Binary and Ring: the 2015 numbers (run 1)
    m, fine = note(249.9); P = dict(PURE, btime=0.1647, bstart=2.84, bratio=0.806, rspin=0.67, fine=fine)
    y = En.render(P, [(T0, 0, m)], 0.6); f, a = inst_f(y)
    lab, info = Q.voice(249.9, dict(btime=0.1647, bstart=2.84, bratio=0.806, rspin=0.67), want=True)
    s = '2015: note 249.9 Hz, Spiral time 0.1647 s, Start 2.84, Ratio 0.806, Hole spin 0.67, Mass 0'
    # expect = the lab's own render measured the same way (the read pitch of a fast sweep with other modes in it is not the nominal one:
    # nominal 37.6, 73.7, 161.7 and 249.9 Hz)
    lf, la = inst_f(np.concatenate([np.zeros((int(T0 * SR), 2)), lab, np.zeros((SR // 4, 2))]))
    add('chirp_start', 'pitch 30 ms after the note-on', s, at(lf, T0 + 0.030), at(f, T0 + 0.030), 2.0, 'Hz', '1.1')
    add('chirp_mid', 'pitch 20 ms before the merge', s, at(lf, T0 + 0.1447), at(f, T0 + 0.1447), 3.0, 'Hz', '1.1')
    add('chirp_merge', 'pitch at the merge (kappa x the note)', s, at(lf, T0 + 0.1647), at(f, T0 + 0.1647), 5.0, 'Hz', '1.1, 3')
    add('chirp_end', 'pitch 12 ms after the merge (the note)', s, at(lf, T0 + 0.1767), at(f, T0 + 0.1767), 5.0, 'Hz', '3')
    la = la[int(T0 * SR):]
    add('chirp_rise', 'level at the merge over the level 30 ms after the note-on', s, 20 * np.log10(at(la, 0.1647) / at(la, 0.030)), 20 * np.log10(at(a, T0 + 0.1647) / at(a, T0 + 0.030)), 1.5, 'dB', '1.1')
    # the ring's modes at three spins (long Length so the peaks are sharp)
    for sp in (0.0, 0.7, 0.998):
        y = En.render(dict(PURE, fate='Drone', bin=-90, rng=0, rspin=sp, rmodes=4, rover=0, rlen=1600, linger=10), [(T0, 0, 57)], 1.5)
        for k, md in ((1, '330'), (2, '440'), (3, '210')):
            ex = 220.0 * Q.qnm_F(md, sp) / Q.qnm_F('220', sp)
            add('mode_%s_spin_%g' % (md, sp), 'the %s mode of a ring on A3' % md, 'Ring alone, Modes 4, Overtones 0, Length 1600 %%, Hole spin %g' % sp, ex, peak_hz(y, T0, T0 + 0.5, ex * 0.94, ex * 1.06), 1.5, 'Hz', '2.1')
    # ---- Drone and Disk (run 2)
    for n_r, ex in ((1, -16.1), (4, -18.3), (12, -18.2)):
        y = En.render(dict(PURE, fate='Drone', shot=0, bin=-90, rng=-90, drn=0, dripple=n_r), [(T0, 5.5, 46)], 6.0)
        e = y[int(1.0 * SR):int(5.5 * SR)]; add('drone_level_%d' % n_r, 'RMS of the Drone at 0 dB, B flat 2', 'Ripples %d' % n_r, ex, 10 * np.log10(np.mean(e ** 2)), 2.5, 'dB', '5.2')
    y = En.render(dict(PURE, fate='Drone', shot=0, bin=-90, rng=-90, drn=0, dripple=1, dmoan=0, dscan=0), [(T0, 5.5, 46)], 6.0)
    add('drone_pitch', 'the spectrum peak of one ripple', 'Ripples 1, Moan 0, Scan 0, B flat 2', En.hz(46), peak_hz(y, 1.0, 5.0, 60, 240), 1.5, 'Hz', '5.2')
    y = En.render(dict(PURE, fate='Drone', shot=0, bin=-90, rng=-90, dsk=0, dfifth=100, dflick=0, dvisc=0), [(T0, 5.5, 57)], 6.0)
    add('disk_fifth_low', 'the lower tone of the 3:2 pair (note / 3)', 'Disk, Fifth 100 %, note 220 Hz', 73.33, peak_hz(y, 1.0, 5.0, 66, 82), 1.0, 'Hz', '6.3')
    add('disk_fifth_high', 'the upper tone (note / 2)', 'the same', 110.0, peak_hz(y, 1.0, 5.0, 100, 121), 1.5, 'Hz', '6.3')
    # ---- Events (run 3)
    Tn = 0.8; y = En.render(dict(PURE, fate='Event', event='Tidal disruption', btime=Tn, rng=-90, bin=-90), [(T0, 0, 57)], 1.2); f, a = inst_f(y)
    env = np.sqrt(np.convolve(y.mean(axis=1) ** 2, np.ones(64) / 64, 'same'))
    add('tidal_peak_ms', 'time of the loudest moment', 'Tidal disruption, Spiral time 0.8 s, A3, Ring off', 1000 * Tn / 171, 1000 * (np.argmax(env) / SR - T0), 2.5, 'ms', '8.2')
    w = lambda t0, t1: 10 * np.log10(np.mean(y[int((T0 + t0) * SR):int((T0 + t1) * SR)] ** 2) + 1e-20)
    yl = E.event('Tidal', 220.0, dict(btime=Tn, rng=-90)); wl = lambda t0, t1: 10 * np.log10(np.mean(yl[int(t0 * SR):int(t1 * SR)] ** 2) + 1e-20)
    ex = wl(0.30, 0.34) - wl(0.10, 0.14)      # the lab's render, the same windows (the law alone says -14.1 dB; the noise part adds scatter)
    add('tidal_tail', 'level at 0.30 to 0.34 s over the level at 0.10 to 0.14 s (the t^-5/3 tail)', 'the same', ex, w(0.30, 0.34) - w(0.10, 0.14), 3.0, 'dB', '8.2')
    y = En.render(dict(PURE, fate='Event', event='Jet', btime=1.0, bstart=3, btilt=0), [(T0, 0, 57)], 1.6)
    add('jet_head_on', 'the beam\'s pitch at the end of Spiral time, Tilt 0', 'Jet, Start 3, 1 s, A3', 220 * float(E.jet_doppler(1.0, 3, 0)[0]), peak_hz(y, T0 + 0.97, T0 + 1.03, 1200, 2000), 25.0, 'Hz', '8.4')
    y = En.render(dict(PURE, fate='Event', event='Jet', btime=1.0, bstart=3, btilt=90), [(T0, 0, 69)], 1.6)
    add('jet_side', 'both beams at the end, Tilt 90 (1 / gamma)', 'Jet, Start 3, 1 s, A4', 440 * float(E.jet_doppler(1.0, 3, 90)[0]), peak_hz(y, T0 + 0.95, T0 + 1.05, 80, 160), 4.0, 'Hz', '8.4')
    y = En.render(dict(PURE, fate='Event', event='Evaporation', btime=2.0, bstart=3, bcurve=0), [(T0, 0, 69)], 2.4)
    add('evap_half', 'pitch half way (the real law)', 'Evaporation, Start 3, 2 s, A4, Curve 0', 440 * 2.0 ** -float(E.evap_octaves(1.0, 2.0, 3)), peak_hz(y, T0 + 0.9, T0 + 1.1, 50, 100), 1.5, 'Hz', '8.5')
    add('evap_end', 'pitch 30 ms before the flash', 'the same', 440 * 2.0 ** -float(E.evap_octaves(1.97, 2.0, 3)), peak_hz(y, T0 + 1.96, T0 + 1.98, 100, 400), 12.0, 'Hz', '8.5')
    # ---- Fates (run 3): a plain tone through Flyby and Orbit
    tone = dict(PURE, bin=-90, rng=-90, mat=0, mtab='basic', mpos=0)
    y = En.render(dict(tone, fate='Flyby', btime=2.0, shift=7, dopp=0, dim=0), [(T0, 0, 69)], 2.4); f, a = inst_f(y)
    add('flyby_dip', 'the lowest pitch of the pass, in semitones', 'Flyby, Redshift 7, Doppler 0, 2 s, A4, Matter', -7.0, 12 * np.log2(np.min(f[int((T0 + 0.5) * SR):int((T0 + 1.5) * SR)]) / 440), 0.15, 'st', '9.2')
    y = En.render(dict(tone, fate='Flyby', btime=2.0, shift=24, dopp=0, dim=0), [(T0, 0, 69)], 2.4); f, a = inst_f(y)
    add('flyby_octave', 'Redshift 24 dips one octave and no more', 'the same with Redshift 24', -12.0, 12 * np.log2(np.min(f[int((T0 + 0.5) * SR):int((T0 + 1.5) * SR)]) / 440), 0.2, 'st', '9.2')
    y = En.render(dict(tone, fate='Orbit', shot=0, oper=500, dopp=100, btilt=90, kepler=50), [(T0, 3.0, 69)], 3.2); f, a = inst_f(y); seg = f[int(1.0 * SR):int(2.5 * SR)]
    add('orbit_up', 'the highest pitch of the circle, in semitones', 'Orbit, Period 500 ms, Doppler 100 %, Tilt 90, A4, Matter', 10.8, 12 * np.log2(np.max(seg) / 440), 0.5, 'st', '9.1')
    add('orbit_down', 'the lowest pitch', 'the same', -8.2, 12 * np.log2(np.min(seg) / 440), 0.5, 'st', '9.1')
    # ---- Real scale (run 3)
    r = E.real_scale(67.6, 0.806, 0.67, 2.84)
    y = En.render(dict(PURE, real=1, msun=67.6, bratio=0.806, rspin=0.67, bstart=2.84), [(T0, 0, 60)], 0.6); f, a = inst_f(y); tm = np.argmax(a) / SR - T0
    def lab_ring(r_, P_):
        yl = Q.voice(r_['ring_heard_hz'], dict(P_, btime=r_['spiral_heard_s'])); fl, _ = inst_f(np.concatenate([np.zeros((int(T0 * SR), 2)), yl, np.zeros((SR // 4, 2))]))
        return at(fl, T0 + r_['spiral_heard_s'] + 0.012)
    add('real_2015_ring', 'the ring of 67.6 Suns, middle C, read 12 ms after the merge (nominal %.1f Hz)' % r['ring_hz'], 'Real scale, 67.6 Suns, Ratio 0.806, spin 0.67, Start 2.84', lab_ring(r, dict(bstart=2.84, bratio=0.806, rspin=0.67)), at(f, T0 + r['spiral_s'] + 0.012), 5.0, 'Hz', '11')
    add('real_2015_time', 'the loudest moment after the note-on (the real spiral time)', 'the same', r['spiral_s'], tm, 0.006, 's', '11')
    r = E.real_scale(4.3e6, 0.8, 0.7, 3.0)
    y = En.render(dict(PURE, real=1, msun=4.3e6, rlen=800), [(T0, 0, 60)], 1.0); f, a = inst_f(y)
    add('real_milky_way', 'the ring of 4.3 million Suns, raised 16 octaves, read 12 ms after the merge (nominal %.1f Hz)' % r['ring_heard_hz'], 'Real scale, 4.3e6 Suns, Length 800 %', lab_ring(r, dict(rlen=800)), at(f, T0 + r['spiral_heard_s'] + 0.012), 5.0, 'Hz', '11')
    y = En.render(dict(PURE, fate='Drone', shot=0, bin=-90, rng=-90, real=1, msun=6.3, dsk=0, dfifth=100, dflick=0, dvisc=0), [(T0, 5.5, 60)], 6.0)
    add('real_pair_low', 'the 3:2 pair of 6.3 Suns, lower tone', 'Real scale, 6.3 Suns, Disk, Fifth 100 %', 1862 / 6.3, peak_hz(y, 1.0, 5.0, 280, 312), 2.0, 'Hz', '11')
    add('real_pair_high', 'upper tone', 'the same', 2793 / 6.3, peak_hz(y, 1.0, 5.0, 425, 462), 3.0, 'Hz', '11')
    y = En.render(dict(PURE, fate='Drone', shot=0, bin=-90, rng=-90, real=1, drn=0, dripple=1, dmoan=0, dscan=0), [(T0, 5.5, 70)], 6.0)
    add('real_perseus', 'B flat 4 with Real scale: 35 cents sharp', 'Real scale, Drone, Ripples 1, Moan 0', 475.7, peak_hz(y, 1.0, 5.0, 440, 510), 2.0, 'Hz', '11')
    # ---- the attack through the hole (run 4, dsp 15)
    att = {}
    for mname, mk in (('A1', 33), ('A3', 57), ('A5', 81)):
        for mass in (0, 60):
            y = En.render(dict(bin=-90, rng=0, mass=mass), [(T0, 0, mk)], 0.6); att['%s mass %d' % (mname, mass)] = round(20 * np.log10(np.max(np.abs(y))), 1)
        att['%s lab' % mname] = round(20 * np.log10(np.max(np.abs(Q.voice(En.hz(mk), dict(rng=0), fate='Ring')))), 1)
    print('ring alone, peak dB:', att)

    old = {}
    for r_ in (1, 2, 3):
        old['run%d' % r_] = json.load(open(os.path.join(HERE, 'run%d_numbers.json' % r_)))
    ref = dict(made_by='task QS1 run 4 (tools/qs-lab/run4_measure.py)', engine='quasar.cpp as of alengine 0.94, 44.1 kHz, block 128, through tools/qs-lab/qsrender.cpp',
               how='checks: expect is the law (docs/quasar-dsp.md, section in dsp), engine is what quasar.cpp played when this file was made, ok = within tol. laws: the numbers of runs 1 to 3 as they were measured in the lab. cheap: section 14, the errors of the cheap forms. attack: section 15.',
               checks=checks, attack_ring_alone_peak_db=att, cheap=C.measure(), laws=old)
    json.dump(ref, open(os.path.join(HERE, 'reference.json'), 'w'), indent=1)
    print('%d checks, %d off' % (len(checks), sum(not c['ok'] for c in checks)))


if __name__ == '__main__':
    main()
