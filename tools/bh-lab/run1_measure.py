# task BH1 run 1: every number of docs/black-hole-dsp.md section 1 comes from this script.
#   python3 tools/bh-lab/run1_measure.py        -> prints the tables and writes tools/bh-lab/run1_numbers.json
import json, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, measure as M

SR = 44100
D = B.DEFAULTS


def engines():
    return {
        'Live 24 (decided)': lambda x, P: B.live(x, {**P, 'grain': 24}),
        'Live 16': lambda x, P: B.live(x, {**P, 'grain': 16}),
        'Live, LR4 ladder for the sound too': lambda x, P: B.live(x, {**P, 'grain': 24}, bank='lr4'),
        'Deep 1024/256 look 1/4 (decided)': lambda x, P: B.deep(x, {**P, 'grain': 128}, look=0.25),
        'Deep 1024/256 look 1/2': lambda x, P: B.deep(x, {**P, 'grain': 128}, look=0.5),
        'Deep 2048/512 look 1/4': lambda x, P: B.deep(x, {**P, 'grain': 128}, N=2048, look=0.25),
        'Deep 2048/512 look 0': lambda x, P: B.deep(x, {**P, 'grain': 128}, N=2048, look=0.0),
    }


def main():
    snare = S.snare_hall(); pluck = S.pluck(); vocal = S.vocal(); pad = S.pad()
    drums, d_on = S.drum_loop(); bass, b_on = S.psy_bass(); nt = S.noise_tail(); sb = S.sine_burst()
    kicks = [t for i, t in enumerate(d_on) if (i * 0 + round(t / 0.125)) % 16 in (0, 6, 8, 10)]
    syl = (0.15, 0.85, 1.5, 2.45, 3.2)
    imp = np.zeros(SR); imp[SR // 4] = 1.0
    out = {}
    for name, f in engines().items():
        r = {}
        P = dict(D)
        y = f(snare, P)
        r['snare tail before s'] = M.tail_len(snare, 0.10, 2.70); r['snare tail after s'] = M.tail_len(y, 0.10, 2.70)
        r['snare attack 1 dB'] = M.attack_db(y, snare, 0.10); r['snare attack 2 dB'] = M.attack_db(y, snare, 2.75)
        y = f(snare, {**P, 'mass': 100})
        r['30 ms before hit 2, dB under the hit peak (source: %.1f)' % M.pre_echo_db(snare, snare, 2.75)] = M.pre_echo_db(y, snare, 2.75)
        y = f(pluck, P)
        r['pluck tail before s'] = M.tail_len(pluck, 0.10, 2.55); r['pluck tail after s'] = M.tail_len(y, 0.10, 2.55)
        r['pluck attack 2 dB'] = M.attack_db(y, pluck, 2.6, 40)
        y = f(drums, {**P, 'hor': 60})
        a = [M.attack_db(y, drums, t) for t in d_on]; r['drums attack mean dB (Horizon 60 ms)'] = float(np.mean(a)); r['drums attack worst dB (Horizon 60 ms)'] = float(a[int(np.argmax(np.abs(a)))])
        a = [M.attack_db(y, drums, t, 30) for t in kicks]; r['kick attack worst dB (Horizon 60 ms)'] = float(a[int(np.argmax(np.abs(a)))])
        y = f(bass, {**P, 'hor': 60})
        a = [M.attack_db(y, bass, t, 30) for t in b_on]; r['bass attack mean dB (Horizon 60 ms)'] = float(np.mean(a)); r['bass attack worst dB (Horizon 60 ms)'] = float(a[int(np.argmax(np.abs(a)))])
        y = f(vocal, P)
        r['vocal attack mean dB (60 ms)'] = float(np.mean([M.attack_db(y, vocal, t, 60) for t in syl]))
        r['vocal texture dB (flatness to 5 kHz, result - source)'] = float(np.mean([M.flatness_db(y, t + 0.005, t + 0.13, hi=5000) - M.flatness_db(vocal, t + 0.005, t + 0.13, hi=5000) for t in syl]))
        Pg = {**P, 'trig': 'Grid', 'grid_s': 0.25}
        y = f(pad, Pg); g = np.arange(0.5, 4.5, 0.25)
        r['pad texture dB (flatness, result - source)'] = float(np.mean([M.flatness_db(y, t + 0.005, t + 0.13) - M.flatness_db(pad, t + 0.005, t + 0.13) for t in g]))
        r['pad stab length s (-40 dB)'] = float(np.mean([M.tail_len(y, t, t + 0.25) for t in g]))
        for edge in (50, 100):
            y = f(sb, {**P, 'trig': 'Grid', 'grid_s': 0.25, 'hor': 30, 'plunge': 100, 'edge': edge, 'mass': 100, 'hold': 20})
            r['click splatter dB (80 Hz sine, Horizon 30 ms, Edge %d)' % edge] = M.splatter_db(y)
        y = f(nt, {**P, 'mass': 100})
        r['noise tail fine flatness dB (0.12-0.25 s, result - source)'] = M.flatness_db(y, 0.12, 0.25, fine=True) - M.flatness_db(nt, 0.12, 0.25, fine=True)
        h = f(imp, {**P, 'mass': 0})
        r['unity: 99 % of an impulse inside ms'] = M.spread_ms(h); r['unity: level error dB'] = float(M.db(np.sqrt(np.sum(h ** 2))))
        out[name] = r
        print(name); [print('   %-62s %8.2f' % (k, v)) for k, v in r.items()]
    r = {'source splatter dB': M.splatter_db(sb)}
    # triggers
    for sense in (6, 3):
        P = {**D, 'sense': sense}
        for nm, x, tt in (('drums', drums, d_on), ('bass', bass, b_on), ('noise tail', nt, (0.1,)), ('vocal', vocal, syl), ('pad', pad, (0.0,))):
            _, i = B.live(x, P, want=True); st = M.onset_stats(i['ON'], SR, tt); ff = M.onset_stats(i['ON'], SR, tt, pre=0.002, post=0.006)
            r['Live Sense %d %s: hits found inside 6 ms, false onsets per band per s' % (sense, nm)] = [ff[0], st[1]]
    r['Deep bin groups at Grain 32, 64, 128, 256'] = [int(len(B.deep_bands(g, 1024))) for g in (32, 64, 128, 256)]
    out['other'] = r; print('other'); [print('   %-62s %s' % (k, np.round(v, 2))) for k, v in r.items()]
    json.dump(out, open(os.path.join(HERE, 'run1_numbers.json'), 'w'), indent=1)


if __name__ == '__main__':
    main()
