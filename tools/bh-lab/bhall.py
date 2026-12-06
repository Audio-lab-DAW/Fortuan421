# task BH1 run 5: the whole device from the contract's ids (docs/black-hole-device.md section 4), for presets,
# examples and the reference numbers. It only wires the decided parts together (bhcore, bhfall, bhorbit, bhspace):
#   device(x, P, bpm=, key_times=)  x: [n] or [2, n] at 44.1 kHz; P: any of the contract's ids; returns [2, n]
# What it adds to live4: note values at a tempo, Trigger Sidechain (the key's hit times are given), Polarity White
# (the section 2 path in both channels, without Spin, Ring, Hawking and Orbit: not prototyped in White), Morph with
# State B, Listen, Mix and Level.
import numpy as np
import bhcore as B, bhfall as F, bhorbit as O, bhspace as SP

SR = 44100

# The contract's defaults (section 4), as tuned in run 5.
DEFAULTS = dict(
    mass=60, depth=-90, sense=6, hold=20, tex=80,
    hor=180, hsync='Free', hnote='1/8', plunge=70, edge=50, trig='Onsets', gnote='1/8', gsync='Note', pol='Black',
    hang=-90, linger=2,
    shift=12, bend=1.0, dim=50, dilate=30, blue=0,
    tilt=0, tstr=1, smear=20, tear=0,
    spin=0, srate=0.5, ssync='Free', snote='1/4', kepler=50, dopp=30, swid=100, sdir='Right',
    grain=32, heat=0, turb=10, q='Live',
    ring=0, orbits=0, pgap=40, pfade=13.6, glow=0,
    hawk=-90, htemp=50, hdel=0, hdsync='Free', hdnote='1/4', hout=0,
    cap=0, oper=250, osync='Note', onote='1/8', odec=6, insp=0,
    sp=0, place='After', curve=50, exp=60, pdel=0, pdsync='Free', pdnote='1/8', lo=0, hi=0, res=0, drift=20, drate=0.5,
    loop=0, shold=0, smute=0,
    listen='All', mix=100, level=0, morph=0, b={})

RANGES = dict(  # numeric ids: (low, high); everything else is a switch
    mass=(0, 150), depth=(-90, -6), sense=(1, 24), hold=(0, 500), tex=(0, 100), hor=(5, 4000), plunge=(0, 100),
    edge=(0, 100), hang=(-90, -12), linger=(0.1, 20), shift=(0, 36), bend=(0.25, 4), dim=(0, 100), dilate=(0, 100),
    tilt=(-100, 100), tstr=(0, 4), smear=(0, 100), tear=(0, 100), spin=(0, 100), srate=(0.05, 12), kepler=(0, 100),
    dopp=(0, 100), swid=(0, 200), grain=(8, 256), heat=(0, 100), turb=(0, 100), ring=(-12, 12), orbits=(0, 6),
    pgap=(5, 250), pfade=(3, 30), glow=(0, 100), hawk=(-90, 0), htemp=(0, 100), hdel=(0, 2000), cap=(0, 100),
    oper=(20, 2000), odec=(1, 24), insp=(0, 100), sp=(0, 100), curve=(-100, 100), exp=(0, 100), pdel=(0, 2000),
    lo=(-18, 12), hi=(-18, 12), res=(0, 100), drift=(0, 100), drate=(0.05, 10), loop=(0, 100), mix=(0, 100),
    level=(-24, 12), morph=(0, 100))
WHOLE = ('orbits', 'grain')            # numeric ids that are whole numbers
NOTES = ['1/1', '1/2', '1/4', '1/8', '1/16', '1/32', '1/64']
SWITCH = dict(hsync=('Free', 'Note', 'Dotted', 'Triplet'), trig=('Onsets', 'Grid', 'Sidechain', 'Both'), pol=('Black', 'White'),
              sdir=('Left', 'Right', 'Both'), q=('Live', 'Deep'), place=('Before', 'After', 'Hawking'), listen=('All', 'Kept', 'Swallowed'))
for _k in ('gsync', 'ssync', 'hdsync', 'osync', 'pdsync'):
    SWITCH[_k] = SWITCH['hsync']
for _k in ('hnote', 'gnote', 'snote', 'hdnote', 'onote', 'pdnote'):
    SWITCH[_k] = tuple(NOTES)
for _k in ('blue', 'hout', 'shold', 'smute'):
    SWITCH[_k] = (0, 1)


def check(P):
    """Every id known, every value inside the contract's range. Returns the list of problems (empty = fine)."""
    bad = []
    for k, v in P.items():
        if k == 'b':
            bad += ['b.' + s for s in check(v)]
        elif k in RANGES:
            lo, hi = RANGES[k]
            if not (isinstance(v, (int, float)) and lo <= v <= hi) or (k in WHOLE and v != int(v)):
                bad.append('%s=%r outside %r..%r' % (k, v, lo, hi))
        elif k in SWITCH:
            if v not in SWITCH[k]:
                bad.append('%s=%r not one of %r' % (k, v, SWITCH[k]))
        else:
            bad.append('unknown id %s' % k)
    return bad


def morphed(P):
    """Morph 0..100 %: numeric knobs move in a straight line to State B's value, switches change at 50 %."""
    P = {**DEFAULTS, **P}; m = P['morph'] / 100.0; out = dict(P)
    for k, vb in P['b'].items():
        if k in RANGES:
            v = P[k] + (vb - P[k]) * m
            out[k] = int(round(v)) if k in WHOLE else v
        elif m >= 0.5:
            out[k] = vb
    return out


def note_s(note, sync, bpm):
    """Length of a note value in seconds ('Free' is read as 'Note' where only a note makes sense)."""
    num, den = note.split('/')
    return 240.0 / bpm * float(num) / float(den) * dict(Free=1.0, Note=1.0, Dotted=1.5, Triplet=2.0 / 3.0)[sync]


def resolved(P, bpm):
    """Morph, then every synced knob as a time: what the DSP sees."""
    P = morphed(P)
    if P['hsync'] != 'Free':
        P['hor'] = float(np.clip(note_s(P['hnote'], P['hsync'], bpm) * 1000, 5, 4000))
    if P['ssync'] != 'Free':
        P['srate'] = float(np.clip(1.0 / note_s(P['snote'], P['ssync'], bpm), 0.05, 12))
    if P['hdsync'] != 'Free':
        P['hdel'] = float(np.clip(note_s(P['hdnote'], P['hdsync'], bpm) * 1000, 0, 2000))
    if P['osync'] != 'Free':
        P['oper'] = float(np.clip(note_s(P['onote'], P['osync'], bpm) * 1000, 20, 2000))
    if P['pdsync'] != 'Free':
        P['pdel'] = float(np.clip(note_s(P['pdnote'], P['pdsync'], bpm) * 1000, 0, 2000))
    P['grid_s'] = note_s(P['gnote'], P['gsync'], bpm)
    return P


def _white(xs, P, sr):
    """Polarity White: the section 2 path per channel, brought back in time by the look-ahead."""
    out = []
    for ch in xs:
        y, w = F.live2(ch, P, sr, want=True)
        out.append(np.concatenate([y[w['lat']:], np.zeros(w['lat'])]))
    return np.vstack(out)


def device(x, P, bpm=140.0, key_times=None, sr=SR, hold=None, mute=None):
    assert not check(P), check(P)
    P = resolved(P, bpm)
    xs = np.vstack([x, x]) if x.ndim == 1 else x
    n = xs.shape[1]
    kw = {k: v for k, v in (('hold', hold), ('mute', mute)) if v is not None}
    old = B.grid_ticks
    if P['trig'] == 'Sidechain':               # the key's hits restart all bands together (the engine detects them itself)
        idx = np.round(np.asarray(key_times) * sr).astype(np.int64).clip(0, n - 1)
        def ticks(P_, K, n_, fs):
            t = np.zeros((K, n_), np.uint8); t[:, idx[idx < n_]] = 1
            return t
        B.grid_ticks = ticks
        P = {**P, 'trig': 'Grid'}
    try:
        if P['pol'] == 'White':
            core = (lambda z: _white(z, P, sr))
            if P['sp'] <= 0:
                y = core(xs)
            elif P['place'] == 'Before':
                y = core(SP.mix(xs, SP.space(xs, P, sr, **kw), P['sp']))
            else:                               # After (Hawking has nothing to work on in the White prototype)
                m = core(xs); y = SP.mix(m, SP.space(m, P, sr, **kw), P['sp'])
        else:
            y = SP.live4(xs, P, sr, **kw)
    finally:
        B.grid_ticks = old
    m = P['mix'] / 100.0
    return (m * y + (1 - m) * xs) * 10 ** (P['level'] / 20.0)
