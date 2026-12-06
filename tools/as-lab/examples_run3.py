# task AS1 run 3: the eight sound examples of run 3, kept as a library (run3_measure.py and make_examples.py use its drums,
# presets and page code). The current examples: make_examples.py (run 4).
#   -> tools/as-lab/out/*.wav (16 bit, 44.1 kHz, mono; replaced every run), docs/alpha-centauri-listen.html
# The page embeds MP3 (160 kbit/s, needs ffmpeg) to stay small; the WAV files are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, amps as A, talk as T, space as S

SR = R.SR
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'alpha-centauri-listen.html')
RUN = 'Run 3: Transmission (the talking), Abduction, mode Warp, the Field, the Waves'
INTRO = ('Eight short sounds made in code. New in this run: the reactor speaks (it fires three emissions per cycle, one per '
         'formant of a vowel, so the voice stays locked to the note and runs through everything else); Language goes from '
         'understandable to alien; Abduction pulls pitch, Charge and the emitters toward a target with a growing wobble; mode '
         'Warp is a riser or a drop in one note; the Field is a small glassy room with a shimmer and an echo; the Waves move '
         'controls. Only the kick, the snare and the plain hat are lab drums. Not tuned by ear yet: run 4 does that.')

# ---------- the run's presets (the measurements use the same ideas) ----------
PSY = A.P_(iso='Core', ipos=0.35, charge=1.0, cenv=3.0, ctime=50, half=1.0, e115=0.6, len=85, aa=0.5, ar=4)
HUM = A.P_(iso='Core', ipos=0.2, charge=3.0, cenv=0.0, half=0.9, fus=0.42, e115=0.45, drift=0.8, glide=70, sub=-3.0, suboct=-1)
TICK = A.P_(iso='Core', ipos=0.6, charge=4.0, cenv=0.0, half=0.5, e115=0.4, ticks=1)                      # a bare tick: one emission
HAT = dict(TICK, ticks=2, a2=-4.0, a2amt=0.0, lfix=1, lsize=20.0, lshape=1 / 3, lring=22.0)              # a tick with a tiny hexagonal ring on top
METAL = dict(TICK, a1=-90.0, a2=0.0, a2amt=0.0, lshape=0.0, lring=70.0)                                  # a cubic crystal, struck
RIM = dict(TICK, ipos=0.8, a1=-8.0, a2=0.0, a2amt=0.0, lshape=1 / 3, lring=110.0)
GLASS = dict(TICK, charge=3.0, a1=-14.0, a2=0.0, a2amt=0.0, lshape=2 / 3, lring=900.0)                   # a quasicrystal, long ring
ZAP = A.P_(iso='Core', ipos=0.4, charge=1.0, cenv=0.0, e115=0.5, bsweep=4.0, btime=150.0)
REESE = A.P_(iso='Core', ipos=0.55, charge=2.0, cenv=0.0, half=1.0, e115=0.45, drift=0.3, glide=60, a1=-3.0, a3=-6.0, a3amt=0.0, bsweep=0.0,
             focus=0.4, fshape='Detune', belly=0, sub=-4.0, suboct=-1, e1x=-35, e3x=0)


# ---------- plain lab drums (not the instrument) ----------
def kick():
    t = np.arange(int(0.20 * SR)) / SR
    return np.sin(2 * np.pi * (48 * t + (190 - 48) * 0.018 * (1 - np.exp(-t / 0.018)))) * np.exp(-t / 0.07) * np.minimum(1, t / 0.0005)


def snare(rng):
    t = np.arange(int(0.16 * SR)) / SR
    n = signal.sosfilt(signal.butter(2, 1500, 'high', fs=SR, output='sos'), rng.standard_normal(len(t)))
    return 0.5 * n * np.exp(-t / 0.045) + 0.7 * np.sin(2 * np.pi * 195 * t) * np.exp(-t / 0.03)


def hat(rng):
    t = np.arange(int(0.03 * SR)) / SR
    return 0.35 * signal.sosfilt(signal.butter(2, 7000, 'high', fs=SR, output='sos'), rng.standard_normal(len(t))) * np.exp(-t / 0.006)


def put(mix, x, t, g=1.0):
    i = int(round(t * SR)); n = min(len(x), len(mix) - i)
    if n > 0:
        mix[i:i + n] += g * x[:n]


def sample_hit():
    """The 'dropped sample' of the lab: a struck metal bar with a noisy start (made here, not taken from anywhere)."""
    rng = np.random.default_rng(115); t = np.arange(int(0.5 * SR)) / SR; x = np.zeros(len(t))
    for i, r in enumerate([1.0, 2.76, 5.40, 8.93, 13.34]):
        x += np.sin(2 * np.pi * 180 * r * t + i) * np.exp(-t * (6 + 5 * i)) / (1 + i)
    return x + 0.4 * rng.standard_normal(len(t)) * np.exp(-t / 0.01)


def sample_slice(start=0.04, size=0.08):
    s = sample_hit(); a = int(start * len(s)); return s[a:a + max(16, int(size * len(s)))]


# ---------- the eight examples (each returns left and right) ----------
def nrm(x, peak=1.0):
    L, Rr = x; g = peak / (max(np.abs(L).max(), np.abs(Rr).max()) + 1e-12); return L * g, Rr * g


def put2(mix, x, t, g=1.0):
    x = x if isinstance(x, tuple) else (x, x)
    put(mix[0], x[0], t, g); put(mix[1], x[1], t, g)


def space(sec):
    return [np.zeros(int(sec * SR)), np.zeros(int(sec * SR))]


def talk_pulse(P, key, syl, amt, lang=0.7, tongue=40.0, throat=0.0):
    """One Pulse note that speaks one syllable (Talk amount amt)."""
    n = int(round(P['len'] / 1000.0 * SR)) * R.OS; tk = T.curves([syl], [0.0], [P['len'] / 1000.0], n, SR * R.OS, lang, tongue, throat); tk['amt'] = amt
    return A.pulse_note(dict(P, _talk=tk), key)


def talk_line(P, notes, sylls, total, lang, tongue=60.0, throat=0.0, amt=1.0, **kw):
    """A Hover line that speaks: one syllable per note."""
    n = int(total * SR) * R.OS; tk = T.curves(sylls, [a for a, b, k, v in notes], [b - a for a, b, k, v in notes], n, SR * R.OS, lang, tongue, throat); tk['amt'] = amt
    return A.hover_line(dict(P, _talk=tk), notes, total, **kw)


def drums174(mix, bars, rng, hat_g=0.12):
    b = 60.0 / 174; k, sn, h = kick(), snare(rng), hat(rng)
    for bar in range(bars):
        t0 = bar * 4 * b
        put2(mix, k, t0, 0.8); put2(mix, k, t0 + 2.5 * b, 0.8); put2(mix, sn, t0 + b, 0.45); put2(mix, sn, t0 + 3 * b, 0.45)
        for e in range(8):
            put2(mix, h, t0 + e * b / 2, hat_g)


def ex1():
    """The psy bass learns to talk, 145 bpm: Talk amount 0, 35, 60 %, then typed syllables."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.3); k = kick(); P = dict(PSY, sub=-8.0, suboct=0); n = 0
    typed = T.syllables('zu ki ra ko zi ka ru ko za ki ro ku')
    for i in range(64):
        t = i * s16; bar = i // 16
        if i % 4 == 0:
            put2(mix, k, t, 0.9); continue
        if bar == 0:
            put2(mix, A.pulse_note(P, 31), t)
        elif bar < 3:
            put2(mix, talk_pulse(P, 31, T.random_syllable(51, n % 6), [0.35, 0.6][bar - 1]), t); n += 1
        else:
            put2(mix, talk_pulse(P, 31, typed[n % 12], 0.6, lang=0.3), t); n += 1
    return mix


SPEAK = A.P_(iso='Core', ipos=0.45, charge=1.0, cenv=0.0, half=1.0, e115=0.45, drift=0.0, glide=25)
PHRASE = 'proxima centauri calling'


def ex2():
    """Typed text at 174 bpm: one syllable per 1/8 note, Language 0, 50 and 100 %."""
    b = 60.0 / 174; total = 12 * b + 0.5; rng = np.random.default_rng(3); mix = space(total); drums174(mix, 3, rng, 0.08)
    sy = T.syllables(PHRASE); keys = [43, 43, 46, 43, 41, 43, 48, 46]
    for bar, lang in enumerate((0.0, 0.5, 1.0)):
        notes = [(bar * 4 * b + i * b / 2, bar * 4 * b + (i + 0.92) * b / 2, keys[i], 1.0) for i in range(8)]
        put2(mix, talk_line(SPEAK, notes, sy, total, lang, tongue=50.0, adsr=(0.003, 0, 1, 0.02)), 0, 1.3)
    return mix


def ex3():
    """Five syllables, six ways: Language 0, 35, 70, 100 %, then Throat down and up."""
    s8 = 60.0 / 145 / 2; mix = space(8.0); sy = T.syllables('ka zu mi no ra'); t0 = 0.0
    for lang, throat in ((0.0, 0), (0.35, 0), (0.7, 0), (1.0, 0), (0.35, -7), (0.35, 7)):
        notes = [(i * s8, (i + 0.9) * s8, [45, 45, 48, 43, 45][i], 1.0) for i in range(5)]
        put2(mix, talk_line(SPEAK, notes, sy, 5 * s8 + 0.1, lang, throat=throat, adsr=(0.003, 0, 1, 0.02)), t0); t0 += 5 * s8 + 0.2
    return mix


def ex4():
    """Abduction: the humming bass is pulled up two octaves over two bars, wobbling, then snaps back into the psy bass (stereo)."""
    bar = 4 * 60.0 / 145; total = 4 * bar + 0.3; mix = space(total); k = kick(); n = int(total * SR) * R.OS; fs = SR * R.OS
    ab = S.abduct(n, fs, bar, 3 * bar, 'Up', 2.0, 2 * bar * 1000.0, 0.6, 8.0, 30.0)
    P = dict(HUM, a2=-12.0, a2amt=0.98, lshape=2 / 3, lring=300.0, a3=-9.0, a3amt=0.5, bsweep=0.0, focus=0.6, belly=0, e1x=0, e2x=-50, e2y=20, e3x=50, e3y=20, e1y=0)
    P = S.emitters(P, ab['c'], 'Up'); P['charge'] = P['charge'] * 2.0 ** ab['charge']; P['_pitch_oct'] = ab['pitch']
    b = bar / 4; notes = [(0, 1.9 * b, 31, 1), (2 * b, 2.9 * b, 34, 1), (3 * b, 3.95 * b, 31, 1), (4 * b, 12 * b, 31, 1)]
    send = []; dry = A.hover_line(P, notes, 3 * bar + 0.05, sends=send)
    put2(mix, S.space_out(dry, send[0], dict(space=0.45, shim=0.3), 145), 0, 1.5)
    for i in range(16):
        put2(mix, k, i * b, 0.9 if i < 4 or i >= 12 else 0.0)
    psy = A.pulse_note(PSY, 31)
    for i in range(16):
        if i % 4:
            put2(mix, psy, 3 * bar + i * b / 4)
    return mix


def ex5():
    """Mode Warp at 174 bpm: a two-bar riser that is cut on the bar, a bar of bass, then a one-bar drop."""
    b = 60.0 / 174; bar = 4 * b; total = 4 * bar + 0.4; rng = np.random.default_rng(5); mix = space(total); fs = SR * R.OS
    PA = A.P_(iso='Core', ipos=0.5, charge=2.0, cenv=0.0, half=1.0, stab=1.0, fus=0.0, e115=0.5, drift=0.0, a1amt=0.0, lens=0.3, folds=0.0, a3=-8.0, a3amt=0.8, bsweep=0.0, belly=0, e3x=40, e1x=-20)
    PB = dict(stab=0.82, fus=0.5, a1amt=0.7, folds=2.5, charge=6.0)
    L = 2 * bar; pull = S.abduct(int(L * fs), fs, 0.0, None, 'Up', 2.5, L * 1000.0, 0.5, 6.0)
    send = []; dry = A.warp_note(PA, PB, 43, L, pull, sends=send)
    put2(mix, S.space_out(dry, send[0], dict(space=0.4, shim=0.5, echo=0.0), 174), 0, 0.9)
    one = space(bar + 0.2); drums174(one, 1, rng); put2(mix, tuple(one), 2 * bar)
    put2(mix, A.hover_line(dict(HUM, drift=0.5), [(0, 1.4 * b, 41, 1), (1.5 * b, 2.4 * b, 41, 1), (2.5 * b, 3.9 * b, 44, 1)], bar + 0.1), 2 * bar, 1.5)
    L = bar; pull = S.abduct(int(L * fs), fs, 0.0, None, 'Down', 3.0, L * 1000.0, 0.7, 5.0)
    send = []; dry = A.warp_note(dict(PA, charge=4.0), dict(fus=0.6, a1amt=0.5, charge=1.0), 65, L, pull, attack_s=0.005, sends=send)
    put2(mix, S.space_out(dry, send[0], dict(space=0.5, shim=0.0, echo=0.3, ebeats=0.75, efb=0.4), 174), 3 * bar, 0.9)
    put2(mix, kick(), 3 * bar, 0.8)
    return mix


def ex6():
    """The Field on the glass phrase: one bar dry, then the space, the shimmer and the echo (stereo)."""
    s8 = 60.0 / 145 / 2; mix = space(8.0)
    P = dict(GLASS, a3=-10.0, a3amt=0.85, bsweep=1.0, btime=30.0, bpol='Odd', focus=0.45, fshape='Time', belly=0, e1y=-30, e2y=40, e2x=-40, e3y=60, e3x=40)
    keys = [72, 79, 75, 84, 82, 79, 87, 84]
    dry = space(8 * s8 + 1.5); send = space(8 * s8 + 1.5)
    for i, key in enumerate(keys):
        s = []; y = A.tick_note(dict(P, lring=800.0), key, sends=s); g = 0.5 / (max(np.abs(y[0]).max(), np.abs(y[1]).max()) + 1e-12)
        put2(dry, y, i * s8, g); put2(send, s[0], i * s8, g)
    put2(mix, tuple(dry), 0)
    put2(mix, S.space_out(tuple(dry), tuple(send), dict(space=0.6, shim=0.0, echo=0.0), 145), 8 * s8)
    put2(mix, S.space_out(tuple(dry), tuple(send), dict(space=0.6, shim=0.8, echo=0.35, ebeats=0.75, efb=0.45), 145), 16 * s8)
    return mix


MOVE = A.P_(iso='Core', ipos=0.5, charge=2.0, cenv=0.0, half=1.0, e115=0.5, drift=0.0, glide=50, a1=-2.0, lens=0.35, a3=-7.0, a3amt=0.0, bsweep=0.0,
            focus=0.5, fshape='Detune', belly=0, sub=-3.0, suboct=-1, e1x=-25, e3x=10)


def ex7():
    """A deep, moving bass at 174 bpm: Wave 1 (Flight) on Charge, Wave 2 (Triangle, 1/4 note) on Mass (stereo)."""
    b = 60.0 / 174; total = 16 * b + 0.4; rng = np.random.default_rng(2); mix = space(total); drums174(mix, 4, rng)
    n = int(total * SR) * R.OS; fs = SR * R.OS
    w1 = S.wave(n, fs, 1.1, 'Flight', 115, 1); w2 = S.wave(n, fs, 174 / 60.0, 'Triangle')
    P = dict(MOVE, charge=2.0 * 2.0 ** (1.4 * w1), a1amt=0.35 + 0.35 * w2)
    notes = [(0, 3.9 * b, 41, 1), (4 * b, 6 * b, 41, 1), (6 * b, 7.9 * b, 39, 1), (8 * b, 11 * b, 44, 1), (11 * b, 11.9 * b, 43, 1), (12 * b, 15.8 * b, 41, 1)]
    put2(mix, A.hover_line(P, notes, total), 0, 1.5)
    return mix


def ex8():
    """The plain psy bass stays dry and identical; the tick kit sits in the Field with a dotted echo, 145 bpm (stereo)."""
    s16 = 60.0 / 145 / 4; total = 64 * s16 + 0.3; mix = space(total); k = kick(); dry = space(total); send = space(total)
    bass = {key: A.pulse_note(PSY, key) for key in (31, 34, 36)}; keys = [31] * 48 + [31] * 8 + [34] * 4 + [36] * 4

    def hit(P, key, t, g):
        s = []; y = A.tick_note(dict(P, belly=0), key, sends=s); q = g / (max(np.abs(y[0]).max(), np.abs(y[1]).max()) + 1e-12)
        put2(dry, y, t, q); put2(send, s[0], t, q)
    for i in range(64):
        t = i * s16; st = i % 16
        if st % 4 == 0:
            put2(mix, k, t, 0.9)
        else:
            put2(mix, bass[keys[i]], t)
        if st % 4 == 2:
            hit(dict(HAT, e1x=20, e2x=20), 96, t, 0.30)
        if st in (3, 6, 9, 11, 14):
            hit(dict(TICK, e1x=-60 if st % 2 else 60, e1y=40), 91, t, 0.22)
        if st in (4, 12):
            hit(dict(METAL, e2x=-30, e2y=50), 86, t, 0.28)
        if i in (15, 31, 47, 58, 61):
            hit(dict(GLASS, lring=500.0, e2x=70, e2y=70), 79, t, 0.25)
    put2(mix, S.space_out(tuple(dry), tuple(send), dict(space=0.35, shim=0.2, echo=0.25, ebeats=0.75, efb=0.35), 145), 0)
    return mix


EX = [
    ('1-talking-psy-bass-145', 'The psy bass learns to talk, 145 bpm', ex1,
     'Mode Pulse, 85 ms, G1, with the Sub on the note at -8 dB. Bar 1: Talk 0 %. Bar 2: Talk 35 %, random syllables from Seed 51 (a loop of six), Language 70 %. Bar 3: Talk 60 %. Bar 4: typed text "zu ki ra ko zi ka ru ko za ki ro ku", Language 30 %. Every note is still exactly 85 ms and the same syllable is the same sound every time.'),
    ('2-typed-text-174', 'Typed text, 174 bpm: "proxima centauri calling"', ex2,
     'One syllable per 1/8 note (prok si ma sen tau ri kal lin), played around G2, Tongue 50 ms. Bar 1: Language 0 % (as understandable as it gets). Bar 2: Language 50 %. Bar 3: Language 100 % (the alien mouth: three resonances in equal golden steps, consonants turned into ticks and small beam chirps).'),
    ('3-language-and-throat', 'Language and Throat: "ka zu mi no ra" six ways', ex3,
     'The same five syllables: Language 0, 35, 70, 100 %; then Language 35 % with Throat -7 (a giant) and +7 (a small being).'),
    ('4-abduction-145', 'Abduction: pulled up, then snapped back, 145 bpm (stereo)', ex4,
     'Bar 1: the humming bass with a quasicrystal and a comb beside it, a little Field. Bars 2 and 3: Abduct is held: Up, Depth 2 octaves, Time 2 bars, Wobble 60 % at 8 Hz (growing to 16 Hz); the three emitters are drawn to the top of the plate, so the sound gets brighter, narrower and further into the space. Bar 4: released with Snap 30 ms, straight into the plain psy bass.'),
    ('5-warp-riser-and-drop-174', 'Mode Warp: a riser and a drop, 174 bpm (stereo)', ex5,
     'Two bars: one Warp note, Up 2.5 octaves, morphing from a clean tone to State B (Stability 82 %, Fusion 50 %, Mass 70 %, Folds 2.5, Charge 6), Shimmer on; cut exactly on the bar. One bar of humming bass. Then a one-bar Warp drop: Down 3 octaves with a wobble and an echo.'),
    ('6-field-on-glass-145', 'The Field on glass, 145 bpm (stereo)', ex6,
     'The glass phrase of run 2 three times: dry; with Space 60 % (a glassy room of about one second); with Shimmer 80 % (the room feeds itself one octave up) and the Echo at 35 % on dotted 1/8 notes, left then right.'),
    ('7-moving-deep-bass-174', 'A deep, moving bass, 174 bpm (stereo)', ex7,
     'Mode Hover, F2 with the Sub at 44 Hz. Wave 1 (Flight, 1.1 Hz) moves Charge by up to 1.4 octaves on a seeded random path; Wave 2 (Triangle, one per beat) moves Mass between 0 and 70 %. Beam is a second, detuned voice (Focus 50 %). Everything under 150 Hz stays mono.'),
    ('8-dry-bass-ticks-in-space-145', 'Dry psy bass, ticks in the Field, 145 bpm (stereo)', ex8,
     'Two copies of the instrument. The bass: Space 0 %, so it stays tight and identical. The tick kit of run 2 (tick, hat, struck cubic crystal, quasicrystal ping), each emitter moved away from the centre: the further out, the more of it reaches the Field (Space 35 %, Shimmer 20 %, Echo 25 % dotted 1/8).'),
]


def write_wav(path, L, Rr=None):
    x = L if Rr is None else np.stack([L, Rr], 1).reshape(-1)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1 if Rr is None else 2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())


def mp3_b64(wav):
    mp3 = wav[:-4] + '.mp3'
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', wav, '-codec:a', 'libmp3lame', '-b:a', '160k', mp3], check=True)
    b = base64.b64encode(open(mp3, 'rb').read()).decode(); os.remove(mp3)
    return b


def env_path(x, w=560, h=64, floor=-48.0):
    n = max(1, int(SR * 0.004)); e = np.sqrt(np.convolve(x * x, np.ones(n) / n, mode='same'))
    e = 20 * np.log10(np.maximum(e[::max(1, len(x) // w)][:w], 1e-9))
    yv = h - 2 - (np.clip(e, floor, 0) - floor) / -floor * (h - 4)
    return 'M' + ' L'.join('%d %.1f' % (i, v) for i, v in enumerate(yv))


CSS = '''
/* layout: one column of rows; each row = name, the level drawing, one player, the settings in plain words */
:root{--bg:#f3f4f1;--panel:#fbfbf9;--ink:#191c1f;--dim:#5d6468;--hair:#d3d6d1;--res:#1f6f8b;--unit:#2b6477;
 --sans:"Avenir Next","Segoe UI",system-ui,sans-serif;--mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace}
@media (prefers-color-scheme: dark){:root:not([data-theme="light"]){--bg:#0b0e10;--panel:#12171a;--ink:#e4e9ea;--dim:#8f9aa0;--hair:#263036;--res:#6fd0ee;--unit:#8ccfe2;color-scheme:dark}}
:root[data-theme="dark"]{--bg:#0b0e10;--panel:#12171a;--ink:#e4e9ea;--dim:#8f9aa0;--hair:#263036;--res:#6fd0ee;--unit:#8ccfe2;color-scheme:dark}
body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 var(--sans)}
main{max-width:860px;margin:0 auto;padding-block:28px 48px;padding-left:max(16px,env(safe-area-inset-left,0px));padding-right:max(16px,env(safe-area-inset-right,0px));display:flex;flex-direction:column;gap:18px}
h1{font-size:26px;line-height:1.15;margin:0;letter-spacing:-.01em;text-wrap:balance}
.run{font:12px var(--mono);letter-spacing:.08em;text-transform:uppercase;color:var(--unit)}
p{margin:0;max-width:66ch;color:var(--dim)}
.row{background:var(--panel);border:1px solid var(--hair);border-radius:6px;padding:16px;display:flex;flex-direction:column;gap:12px}
h2{font-size:17px;margin:0}
svg{display:block;width:100%;height:64px}
audio{width:100%;height:36px}
.num{font:12px var(--mono);color:var(--unit);font-variant-numeric:tabular-nums}
'''


def main():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        os.remove(os.path.join(OUT, f))
    rows = []
    for stem, title, fn, words in EX:
        L, Rr = fn(); L, Rr = L[:8 * SR], Rr[:8 * SR]
        last = np.nonzero(np.abs(L) + np.abs(Rr) > 3e-4 * np.abs(L).max())[0][-1] + int(0.25 * SR); L, Rr = L[:last], Rr[:last]; assert np.isfinite(L).all() and np.isfinite(Rr).all()
        g = 0.89 / (max(np.abs(L).max(), np.abs(Rr).max()) + 1e-9); L, Rr = L * g, Rr * g; stereo = np.max(np.abs(L - Rr)) > 1e-6
        p = os.path.join(OUT, stem + '.wav'); write_wav(p, L, Rr if stereo else None); y = 0.5 * (L + Rr)
        X = np.abs(np.fft.rfft(y)) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
        num = '%.1f s, %s, average level %.1f dB, %.0f %% of the energy below 150 Hz' % (len(y) / SR, 'stereo' if stereo else 'mono', 10 * np.log10(np.mean(y ** 2)), 100 * X[f < 150].sum() / X.sum())
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over time"><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<audio controls preload="none" aria-label="%s" src="data:audio/mpeg;base64,%s"></audio>
<p>%s</p><div class="num">%s</div></section>''' % (title, env_path(y), title, mp3_b64(p), words, num))
        print(stem, num)
    body = '''<main><div class="run">%s</div><h1>Proxima Centauri: listening page</h1>
<p>%s</p>
%s
<p>The players use MP3 at 160 kbit/s to keep this page small. The exact renders are the WAV files in tools/as-lab/out/.</p></main>''' % (RUN, INTRO, '\n'.join(rows))
    head = '<meta name="claude:viewport-fit-sides" content="cover">\n<title>Alpha Centauri: listening page</title>\n<style>%s</style>\n' % CSS
    open(DOC, 'w').write('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n%s</head><body>\n%s\n</body></html>\n' % (head, body))
    if len(sys.argv) > 1:                       # a copy without the document wrapper, for publishing as an artifact
        open(sys.argv[1], 'w').write(head + body + '\n')
    print('out/ %.2f MB, page %.2f MB' % (sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT)) / 1e6, os.path.getsize(DOC) / 1e6))


if __name__ == '__main__':
    main()
