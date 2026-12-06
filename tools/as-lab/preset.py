# task AS1 run 4: everything together. A preset in the contract's own ids and units (docs/alpha-centauri-presets.json) is
# played through the whole lab: reactor.py, amps.py, talk.py, space.py. Also the four proposals of run 4 ('proposed by AS1',
# docs/alpha-centauri-instrument.md section 5): Pitch snap (penv, ptime), Accent (accent), the syllable loop (tloop) and the
# Waves' Restart and synced note value (w1retrig, w2retrig, w1note, w2note). docs/alpha-centauri-dsp.md section 4.
#   full(preset)                     the contract's defaults + the preset's 'set'
#   note(d, key, ...)                one note of the modes Pulse, Tick, Beam, Warp -> (left, right), (send left, send right)
#   line(d, notes, total, ...)       a played line of the modes Hover and Talk     -> the same
#   wet(d, dry, send, bpm)           + the Field and the Echo
import numpy as np
import reactor as R, amps as A, talk as T, space as S

SR = R.SR; OS = R.OS
BEATS = {'1/32': 0.125, '1/16': 0.25, '1/8': 0.5, '1/8 dotted': 0.75, '1/4': 1.0, '1/2': 2.0, '1/1': 4.0, '2/1': 8.0, '4/1': 16.0}
# the contract's table (section 2) with the engine's envelope defaults (AS3 R1) and run 4's proposals
DEF = dict(mode='Pulse', shot=0, voices=4, mono=1, glide=0, tune=0, fine=0, len=90, lsync='Free', lnote='1/16', ticks=1,
           iso='Core', ipos=0, sstart=0, ssize=10, charge=1, ctrack=100, half=100, stab=100, seed=115, fiss=1, fus=0, e115=50,
           sub=-90, suboct=-1, subiso=0, plock=1, cenv=3, ctime=50, drift=20,
           config='Delta', asel=1, a1=0, a1amt=0, lens=50, folds=0, a2=-90, a2amt=50, lshape=0, lsize=1, lfix=0, lring=400,
           a3=-90, a3amt=60, bsweep=2, btime=80, bpol='All', focus=100, fshape='Detune',
           e1x=0, e1y=0, e2x=0, e2y=0, e3x=0, e3y=0, belly=1,
           text='', rand=1, tseed=51, lang=70, tongue=60, throat=0, tstep='1/8', tsync='Note', talk=0,
           abd=0, abdir='Up', abdep=2, abtime=1000, absync='Note', abnote='1/1', abwob=40, abrate=8, absnap=30, abhold=0, abmw=0,
           space=0, shim=0, echo=0, enote='1/8 dotted', efb=30,
           w1rate=1, w1sync='Free', w1shape='Sine', w1to='', w1amt=0, w2rate=1, w2sync='Free', w2shape='Sine', w2to='', w2amt=0,
           aa=0.002, ah=0, ad=0.4, **{'as': 30}, ar=0.15, ma=0.002, mh=0, md=0.3, ms=0, mr=0.1, mto='', mamt=0,
           level=-6, morph=0, b={},
           # proposed by AS1 (run 4)
           penv=0, ptime=30, accent=0, tloop=8, w1retrig=0, w2retrig=0, w1note='1/4', w2note='1/4')
PCT = ('ipos', 'ctrack', 'half', 'stab', 'fus', 'e115', 'drift', 'a1amt', 'lens', 'a2amt', 'lshape', 'a3amt', 'focus', 'space',
       'shim', 'echo', 'efb', 'lang', 'talk', 'abwob', 'accent')
# what a Wave at 100 % moves a control by (half of its range, on its own scale; dsp doc 3.8), and the control's limits, in lab units
AIM = dict(charge=(3.5, 0.25, 32.0), a1amt=(0.5, 0.0, 1.0), half=(0.49, 0.02, 1.0), fus=(0.5, 0.0, 1.0), stab=(0.5, 0.0, 1.0),
           e115=(0.75, 0.0, 1.5), lens=(0.5, 0.0, 1.0), folds=(4.0, 0.0, 8.0))
ACC_SWEEP = 1.0        # Accent 100 %: the Charge sweep goes from 0 (velocity 0) to twice its size (velocity 127)
ACC_E115 = 0.30        # ... and Element 115 moves by -30 to +30 points
BEAM_DECAY_REF = 0.4   # mode Beam: the level falls as e^(-3 d t / Time), d = 0.4 / the amp envelope's Decay in seconds (0.05 .. 4)


def full(preset):
    d = dict(DEF); d.update(preset.get('set', preset)); return d


def lab(d):
    """Contract units -> the lab's units (percent -> 0..1; the rest as it is)."""
    P = A.P_()
    for k, v in d.items():
        if k in P or k in ('space', 'shim', 'echo', 'efb'):
            P[k] = v / 100.0 if k in PCT else v
    return P


def _flight(n, fs, rate, seed, which, phase):
    t = phase + np.arange(n) * rate / fs; i = np.floor(t).astype(int); fr = t - i; i0 = int(i.min())
    v = np.array([R.pattern(seed, 200 + which, 100000 + j)[0] * 2 - 1 for j in range(i0, int(i.max()) + 2)])
    s = 0.5 - 0.5 * np.cos(np.pi * fr); return v[i - i0] * (1 - s) + v[i - i0 + 1] * s


def waves(d, P, n, fs, bpm, t_song):
    """The two Waves aimed at up to three controls each. Restart (proposal): the Wave starts again with the note."""
    for w in (1, 2):
        to = [x for x in d['w%dto' % w].split(',') if x]; amt = d['w%damt' % w] / 100.0
        if not to or amt == 0:
            continue
        rate = bpm / 60.0 / BEATS[d['w%dnote' % w]] if d['w%dsync' % w] == 'Note' else d['w%drate' % w]
        ph = 0.0 if d['w%dretrig' % w] else rate * t_song; sh = d['w%dshape' % w]
        wv = _flight(n, fs, rate, d['seed'], w, ph) if sh == 'Flight' else S.wave(n, fs, rate, sh, d['seed'], w, ph)
        for k in to:
            span, lo, hi = AIM[k]
            P[k] = np.clip(P[k] * 2.0 ** (span * amt * wv) if k == 'charge' else P[k] + span * amt * wv, lo, hi)
    return P


def accent(d, P, vel):
    """Proposal: Accent. A harder hit opens the Charge sweep and adds fuel; at velocity 64 nothing changes."""
    a = d['accent'] / 100.0
    if a > 0:
        g = a * (2.0 * vel - 1.0); P['cenv'] = P['cenv'] * (1.0 + ACC_SWEEP * g); P['e115'] = float(np.clip(P['e115'] + ACC_E115 * g, 0.0, 1.5))
    return P


def syllable(d, n):
    """Syllable n of the instrument: random ones loop after 'tloop' (proposal), typed text loops over its own length."""
    if d['rand'] or not d['text'].strip():
        return T.random_syllable(d['tseed'], n % max(1, int(d['tloop'])))
    sy = T.syllables(d['text']); return sy[n % len(sy)]


def length_s(d, bpm):
    return BEATS[d['lnote']] * 60.0 / bpm if d['lsync'] == 'Note' else d['len'] / 1000.0


def _pitch(d, key, tt):
    f = R.key_hz(key, d['tune'] + d['fine'] / 100.0)
    return f * 2.0 ** (d['penv'] * np.exp(-3.0 * tt / (d['ptime'] / 1000.0))) if d['penv'] else np.full(len(tt), f)   # proposal: Pitch snap


def note(d, key, vel=1.0, bpm=145.0, t_song=0.0, nsyl=0):
    """One note of the modes Pulse, Tick, Beam and Warp. Returns (left, right) dry and the Field send."""
    P = accent(d, lab(d), vel); fs = SR * OS; s = []; mode = d['mode']; f0 = R.key_hz(key, d['tune'] + d['fine'] / 100.0)
    if mode == 'Pulse':
        L = length_s(d, bpm); n = int(round(L * SR)); N = n * OS; tt = np.arange(N) / fs
        na, nr = max(1, int(0.0005 * SR)), max(1, int(0.004 * SR)); env = np.ones(n); env[:na] = R._rc(na); env[n - nr:] *= R._rc(nr)[::-1]
        P = waves(d, P, N, fs, bpm, t_song)
        if d['talk'] > 0:
            tk = T.curves([syllable(d, nsyl)], [0.0], [L], N, fs, d['lang'] / 100.0, d['tongue'], d['throat'], d['tseed']); tk['amt'] = d['talk'] / 100.0; P['_talk'] = tk
        y = A.render(P, _pitch(d, key, tt), np.repeat(env, OS) * vel, tt, key, f0, SR, gate=env, sends=s)
    elif mode == 'Tick':
        n = int(np.ceil(d['ticks'] / f0 * SR)) + 2; N = n * OS; tt = np.arange(N) / fs
        tail = (min(d['lring'] / 1000.0 * 1.2, 4.0) if d['a2'] > -90 else 0.0) + (0.25 if d['a3'] > -90 else 0.0) + 0.002
        y = A.render(P, _pitch(d, key, tt), np.full(N, float(vel)), tt, key, f0, SR, max_n=int(d['ticks']), tail_s=tail, sends=s)
    elif mode == 'Beam':
        y = A.beam_note(dict(P, bdecay=float(np.clip(BEAM_DECAY_REF / max(d['ad'], 1e-3), 0.05, 4.0))), key, vel, sends=s)
    elif mode == 'Warp':
        L = length_s(d, bpm); B = {k: (v / 100.0 if k in PCT else v) for k, v in d['b'].items()}
        pull = S.abduct(int(L * fs), fs, 0.0, None, d['abdir'], d['abdep'], L * 1000.0, d['abwob'] / 100.0, d['abrate'])
        y = A.warp_note(P, B, key, L, pull, vel=vel, attack_s=min(d['aa'], L), sends=s)       # an Attack longer than Length = the whole Length
    else:
        raise ValueError('use line() for ' + mode)
    return y, s[0]


def line(d, notes, total, bpm=145.0, t_song=0.0, abd=None):
    """A played line of the modes Hover and Talk: notes = [(start s, end s, key, velocity)]. abd = (press s, release s or None)."""
    P = lab(d); fs = SR * OS; N = int(total * SR) * OS; s = []
    P = waves(d, P, N, fs, bpm, t_song)
    amt = 1.0 if d['mode'] == 'Talk' else d['talk'] / 100.0
    if amt > 0:
        tk = T.curves([syllable(d, i) for i in range(len(notes))], [a for a, b, k, v in notes], [b - a for a, b, k, v in notes], N, fs,
                      d['lang'] / 100.0, d['tongue'], d['throat'], d['tseed']); tk['amt'] = amt; P['_talk'] = tk
    if abd is not None:
        T_ab = BEATS[d['abnote']] * 60.0 / bpm * 1000.0 if d['absync'] == 'Note' else d['abtime']
        ab = S.abduct(N, fs, abd[0], abd[1], d['abdir'], d['abdep'], T_ab, d['abwob'] / 100.0, d['abrate'], d['absnap'], d['abhold'])
        P = S.emitters(P, ab['c'], d['abdir']); P['charge'] = np.clip(P['charge'] * 2.0 ** ab['charge'], 0.25, 32.0); P['_pitch_oct'] = ab['pitch']
    if d['tune'] or d['fine']:
        P['_pitch_oct'] = (P['_pitch_oct'] if P.get('_pitch_oct') is not None else np.zeros(N)) + (d['tune'] + d['fine'] / 100.0) / 12.0
    y = A.hover_line(P, notes, total, adsr=(max(d['aa'], 0.0005), 0.0, 1.0, max(d['ar'], 0.002)), sends=s)
    return y, s[0]


def wet(d, dry, send, bpm=145.0):
    """Dry + the Field and the Echo (one per instrument)."""
    return S.space_out(dry, send, dict(space=d['space'] / 100.0, shim=d['shim'] / 100.0, echo=d['echo'] / 100.0, efb=d['efb'] / 100.0, ebeats=BEATS[d['enote']]), bpm)
