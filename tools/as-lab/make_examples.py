# task AS1: the eight sound examples of the run and the listening page.
#   python3 tools/as-lab/make_examples.py [copy-for-publishing.html]
#   -> tools/as-lab/out/*.wav (16 bit, 44.1 kHz, mono; replaced every run), docs/alpha-centauri-listen.html
# The page embeds MP3 (160 kbit/s, needs ffmpeg) to stay small; the WAV files are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, amps as A

SR = R.SR
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'alpha-centauri-listen.html')
RUN = 'Run 2: the three amplifiers (Bend, Lattice, Beam), Focus, the Emitters, modes Tick and Beam'
INTRO = ('Eight short sounds made in code. New in this run: Bend pulls the wave toward one point of its cycle, Lattice rings a '
         'crystal of twelve resonators (cubic, hexagonal, quasicrystal or harmonic), Beam is a swept comb; Focus spreads the '
         'three apart and the Emitters place them left and right. Mode Tick fires a few emissions and lets the crystal ring; '
         'mode Beam sweeps the note itself. Every tick, hit and zap here is the instrument; only the kick and the snare are '
         'plain lab drums. Examples 2, 4 and 8 are stereo. The talking, the pull (Abduction) and the space come in run 3.')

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


def ex1():
    """Psy bass (run 1's) with the instrument's own ticks, 145 bpm."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.3); k = kick()
    bass = {key: A.pulse_note(PSY, key) for key in (31, 34, 36)}; keys = [31] * 48 + [31] * 8 + [34] * 4 + [36] * 4
    hat = nrm(A.tick_note(HAT, 96)); tick = nrm(A.tick_note(TICK, 91)); metal = nrm(A.tick_note(METAL, 86)); ping = nrm(A.tick_note(dict(GLASS, lring=500.0), 79))
    for i in range(64):
        t = i * s16; st = i % 16
        if st % 4 == 0:
            put2(mix, k, t, 0.9)
        else:
            put2(mix, bass[keys[i]], t)
        if st % 4 == 2:
            put2(mix, hat, t, 0.30)
        if st in (3, 6, 9, 11, 14):
            put2(mix, tick, t, 0.22)
        if st in (4, 12):
            put2(mix, metal, t, 0.28)
        if i in (15, 31, 47, 58, 61):
            put2(mix, ping, t, 0.25)
    return mix


def ex2():
    """174 bpm: the humming bass with a tick kit placed by the emitters (stereo)."""
    b = 60.0 / 174; total = 16 * b + 0.4; rng = np.random.default_rng(1); mix = space(total); k, sn = kick(), snare(rng)
    wide = lambda P, x: dict(P, belly=0, e1x=x, e2x=x)
    hat = [nrm(A.tick_note(wide(HAT, x), 96)) for x in (-35, 35)]; tick = [nrm(A.tick_note(wide(dict(TICK, ticks=3), x), 93)) for x in (60, -60)]
    rim = nrm(A.tick_note(wide(RIM, 20), 74)); metal = nrm(A.tick_note(wide(dict(METAL, lshape=0.5, lring=160.0), -25), 81))
    for bar in range(4):
        t0 = bar * 4 * b
        put2(mix, k, t0, 0.8); put2(mix, k, t0 + 2.5 * b, 0.8); put2(mix, sn, t0 + b, 0.45); put2(mix, sn, t0 + 3 * b, 0.45)
        put2(mix, rim, t0 + b, 0.3); put2(mix, rim, t0 + 3 * b, 0.3); put2(mix, metal, t0 + 1.75 * b, 0.25); put2(mix, metal, t0 + 3.5 * b, 0.18)
        for e in range(16):
            put2(mix, hat[e % 2], t0 + e * b / 4, 0.26 if e % 4 == 2 else 0.12)
            if e in (3, 7, 10, 13, 15):
                put2(mix, tick[e % 2], t0 + e * b / 4, 0.2)
    notes = [(0, 3 * b, 41, 1), (3 * b, 4 * b, 44, 1), (4 * b, 7.5 * b, 41, 1), (8 * b, 10 * b, 39, 1), (10 * b, 12 * b, 36, 1),
             (12 * b, 14.5 * b, 41, 1), (14.5 * b, 15.8 * b, 53, 0.9)]
    put2(mix, A.hover_line(HUM, notes, total), 0, 1.6)
    return mix


def ex3():
    """One strike, four crystals, then the morph."""
    mix = space(8.0); P = dict(GLASS, lring=700.0)
    for i, sh in enumerate((0.0, 1 / 3, 2 / 3, 1.0)):
        put2(mix, nrm(A.tick_note(dict(P, lshape=sh), 60)), i * 0.85)
    for i in range(9):
        put2(mix, nrm(A.tick_note(dict(P, lshape=i / 8.0, lring=350.0), 60)), 3.5 + i * 0.45)
    return mix


def ex4():
    """A glass phrase: Tick mode played as a tuned instrument, the three amplifiers fanned in time (stereo)."""
    s8 = 60.0 / 145 / 2; mix = space(8.0)
    P = dict(GLASS, a3=-10.0, a3amt=0.85, bsweep=1.0, btime=30.0, bpol='Odd', focus=0.45, fshape='Time', belly=0, e1y=-30, e2y=40, e3y=60)
    for i, key in enumerate([72, 79, 75, 84, 82, 79, 87, 84, 72, 79, 75, 84, 91, 87, 84, 79]):
        put2(mix, nrm(A.tick_note(dict(P, lring=1400.0 if i == 15 else 800.0), key)), i * s8, 0.5)
    return mix


def ex5():
    """Mode Beam: lasers and zaps."""
    mix = space(7.6); t = 0.15
    shots = [(ZAP, 48, 0.5), (ZAP, 48, 0.5), (dict(ZAP, bsweep=5.0, btime=40.0), 60, 0.22), (dict(ZAP, bsweep=5.0, btime=40.0), 60, 0.22), (dict(ZAP, bsweep=5.0, btime=40.0), 63, 0.4),
             (dict(ZAP, ipos=1.0, bsweep=3.0, btime=80.0, a3=-6.0, a3amt=0.9, bpol='Odd'), 60, 0.5), (dict(ZAP, a1amt=0.75, lens=0.2, bsweep=3.0, btime=220.0), 43, 0.6),
             (dict(ZAP, ipos=0.7, bsweep=-3.0, btime=400.0, bdecay=0.2), 72, 0.7), (dict(ZAP, fiss=3, bsweep=4.0, btime=120.0, a2=-6.0, lring=200.0, a2amt=0.3), 55, 0.6),
             (dict(ZAP, stab=0.7, bsweep=2.0, btime=300.0, charge=4.0, a3=-6.0, a3amt=0.93), 50, 0.7), (dict(ZAP, ipos=0.5, bsweep=4.5, btime=1200.0, a1amt=0.5, folds=1.5), 36, 1.4)]
    for P, key, gap in shots:
        put2(mix, nrm(A.beam_note(P, key)), t, 0.7); t += gap
    return mix


def ex6():
    """Bend alone on one low note: Mass, then Lens, then Folds."""
    n = int(7.6 * SR) * R.OS; t = np.arange(n) / (SR * R.OS)
    mass = np.where(t < 2.6, np.clip(t / 2.4, 0, 1), np.where(t < 5.0, 0.8, np.clip((5.6 - t) / 0.5, 0, 1) * 0.8))
    lens = np.where(t < 2.6, 0.5, np.clip((t - 2.8) / 2.0, 0, 1)); folds = np.clip((t - 5.2) / 2.1, 0, 1) * 8.0
    P = A.P_(iso='Core', ipos=0.25, charge=1.0, cenv=0.0, e115=0.3, drift=0.0, a1amt=mass, lens=lens, folds=folds)
    return A.hover_line(P, [(0, 7.4, 31, 1)], 7.6, adsr=(0.03, 0, 1, 0.1))


def ex7():
    """The psy bass with Beam on it: a zap on every note, 145 bpm."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.3); k = kick(); memo = {}
    for i in range(64):
        t = i * s16; bar = i // 16
        if i % 4 == 0:
            put2(mix, k, t, 0.9); continue
        P = dict(PSY, cenv=2.0, a3=[-90.0, -8.0, -4.0, -4.0][bar], a3amt=[0.6, 0.7, 0.85, 0.85][bar], bsweep=[2.0, 2.0, 3.0, -2.0][bar], btime=[60.0, 60.0, 70.0, 80.0][bar], bpol=['All', 'All', 'All', 'Odd'][bar])
        if bar not in memo:
            memo[bar] = A.pulse_note(P, 31)
        put2(mix, memo[bar], t)
    return mix


def ex8():
    """A wide, deep bass at 174 bpm: Focus opens from one point to a detuned fan; under 150 Hz it stays mono (stereo)."""
    b = 60.0 / 174; total = 16 * b + 0.4; rng = np.random.default_rng(2); mix = space(total); k, sn = kick(), snare(rng)
    tick = nrm(A.tick_note(dict(HAT, belly=0, e1x=30, e2x=30), 96))
    for bar in range(4):
        t0 = bar * 4 * b
        put2(mix, k, t0, 0.8); put2(mix, k, t0 + 2.5 * b, 0.8); put2(mix, sn, t0 + b, 0.5); put2(mix, sn, t0 + 3 * b, 0.5)
        for e in range(8):
            put2(mix, tick, t0 + e * b / 2, 0.14)
    n = int(total * SR) * R.OS; t = np.arange(n) / (SR * R.OS)
    P = dict(REESE, focus=np.clip(1.0 - 0.75 * t / (8 * b), 0.25, 1.0))
    notes = [(0, 3.9 * b, 41, 1), (4 * b, 6 * b, 41, 1), (6 * b, 7.9 * b, 39, 1), (8 * b, 11 * b, 44, 1), (11 * b, 11.9 * b, 43, 1), (12 * b, 15.8 * b, 41, 1)]
    put2(mix, A.hover_line(P, notes, total), 0, 1.5)
    return mix


EX = [
    ('1-psy-bass-and-ticks-145', 'Psy bass with the instrument\'s own ticks, 145 bpm', ex1,
     'The bass is run 1\'s (mode Pulse, 85 ms, G1). On top, mode Tick: a bare tick of one emission at G6 (0.6 ms long), a two-emission tick with a tiny hexagonal crystal fixed near 5 kHz (the hat on the off-beat), a struck cubic crystal (Ring 70 ms) on beats 2 and 4, and a quasicrystal ping (Ring 500 ms) at the end of each bar. Every hit of a kind is the same, sample for sample.'),
    ('2-ticks-and-hum-174', 'Humming bass with a tick kit, 174 bpm (stereo)', ex2,
     'Run 1\'s humming bass (mode Hover, Fusion 42 %, Sub at 44 Hz) with a kit of ticks: hats left and right, three-emission ticks far out, a hexagonal rim hit with the snare, a half cubic, half hexagonal clank. Belly first is off for the ticks so the emitters can place them; the bass stays in the middle.'),
    ('3-four-crystals', 'One strike, four crystals, then the morph', ex3,
     'Mode Tick, one emission on C4, Lattice Ring 700 ms. Shape at Cubic (square roots: 1, 1.41, 1.73, 2 ...), Hex (1, 1.73, 2, 2.65 ...), Quasi (golden steps: 1, 1.62, 2, 2.62 ...) and Harmonic (1, 2, 3 ...). Then nine strikes while Shape moves from 0 to 100 %.'),
    ('4-glass-phrase', 'A glass phrase, 145 bpm (stereo)', ex4,
     'Mode Tick played as a tuned instrument: Quasi crystal, Ring 800 ms, a little Beam (Odd, Feedback 85 %) for a hollow edge. Focus 45 % with Spread Time: the crystal answers 14 ms after the tick and the beam 27 ms after, fanned left and right. Emitters: tick dark, crystal and beam bright.'),
    ('5-lasers-and-zaps', 'Lasers and zaps (mode Beam)', ex5,
     'Eleven shots. Two falls of 4 octaves in 150 ms; three of 5 octaves in 40 ms; a bright one through the comb (Odd, Feedback 90 %); one with Mass 75 % (the hard, vocal edge); a rise of 3 octaves in 400 ms; one with Fission 3 into a crystal; a crackling one (Stability 70 %, Feedback 93 %); a long fall of 4.5 octaves in 1.2 s with Mass and Folds.'),
    ('6-bend-mass-lens-folds', 'Bend alone: Mass, then Lens, then Folds', ex6,
     'One held G1 (49 Hz), a soft isotope, no filter. Mass rises from 0 to 100 % (the wave is pulled toward one point of its cycle: round, then hard and bright), then Lens moves the point from the start of the cycle to its end at Mass 80 %, then Mass goes back and Folds rise from 0 to 8.'),
    ('7-zap-bass-145', 'The psy bass with Beam on it, 145 bpm', ex7,
     'One bar each: the plain bass (Charge sweep 2 octaves); Beam added at -8 dB, sweeping 2 octaves down onto the note in 60 ms (a small zap on every hit); stronger (-4 dB, 3 octaves, Feedback 85 %); then Polarity Odd, sweeping up from below (hollow). Still exactly 85 ms, still identical on every hit.'),
    ('8-wide-deep-bass-174', 'A wide, deep bass, 174 bpm (stereo)', ex8,
     'Mode Hover, F2 with the Sub at 44 Hz. Bend holds the note a little to the left; Beam is used as a second voice (Feedback 0). Focus falls from 100 % to 25 % over two bars with Spread Detune: the second voice drifts up to 23 cents away and out to the right. Belly first is off, yet everything under 150 Hz stays mono: that part of the rule is always on.'),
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
