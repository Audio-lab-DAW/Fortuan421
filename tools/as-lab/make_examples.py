# task AS1: the eight sound examples of the run and the listening page.
#   python3 tools/as-lab/make_examples.py [copy-for-publishing.html]
#   -> tools/as-lab/out/*.wav (16 bit, 44.1 kHz, mono; replaced every run), docs/alpha-centauri-listen.html
# The page embeds MP3 (160 kbit/s, needs ffmpeg) to stay small; the WAV files are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R

SR = R.SR
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'alpha-centauri-listen.html')
RUN = 'Run 1: the Reactor, modes Pulse and Hover'
INTRO = ('Eight short sounds made in code by the Reactor alone: one burst (an emission) per cycle of the note, cut from a '
         'wavetable or from a slice of a sample. No filter is used anywhere: the squelch is the Charge sweep. The three '
         'amplifiers, the ticks, beams and the talking come in the next runs. The kick, snare and hat are plain lab drums, '
         'only there so the basses are heard in rhythm.')

# ---------- the run's presets (the measurements use the same ones) ----------
PSY = R.P_(iso='Core', ipos=0.35, charge=1.0, cenv=3.0, ctime=50, half=1.0, e115=0.6, len=85, aa=0.5, ar=4)
PSY_SAMPLE = R.P_(iso='sample', charge=1.0, cenv=2.5, ctime=45, half=0.8, e115=0.55, len=85, sub=-4.0, suboct=0)
HUM = R.P_(iso='Core', ipos=0.2, charge=3.0, cenv=0.0, half=0.9, fus=0.42, e115=0.45, drift=0.8, glide=70, sub=-3.0, suboct=-1)
DRONE = R.P_(iso='Core', ipos=0.1, charge=2.0, cenv=0.0, half=0.8, e115=0.3, drift=0.0)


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


# ---------- the eight examples ----------
def psy_phrase(bpm, bars, P_of, keys, with_kick=True, sample=None):
    """Kick on the beat, the bass on the three sixteenths after it (the psytrance pattern)."""
    s16 = 60.0 / bpm / 4; mix = np.zeros(int((bars * 16 * s16 + 0.3) * SR)); k = kick(); i = 0
    for bar in range(bars):
        for step in range(16):
            t = (bar * 16 + step) * s16
            if step % 4 == 0:
                if with_kick:
                    put(mix, k, t, 0.9)
            else:
                P = P_of(bar, step)
                put(mix, R.pulse_note(P, keys[(bar * 16 + step) % len(keys)], sample=sample), t); i += 1
    return mix


def ex1():
    keys = [31] * 48 + [31, 31, 31, 31, 31, 31, 31, 31, 34, 34, 34, 34, 36, 36, 36, 36]
    return psy_phrase(145, 4, lambda b, s: PSY, keys)


def ex2():
    return psy_phrase(145, 4, lambda b, s: dict(PSY, cenv=4.0 * (b * 16 + s) / 63.0), [31], with_kick=False)


def ex3():
    return psy_phrase(145, 4, lambda b, s: dict(PSY_SAMPLE, fiss=2 if (b == 3 and s > 8) else 1), [31] * 32 + [29] * 16 + [31] * 16, sample=sample_slice())


def ex4():
    bpm = 174; b = 60.0 / bpm; total = 16 * b + 0.4; rng = np.random.default_rng(1)
    mix = np.zeros(int(total * SR)); k, sn, h = kick(), snare(rng), hat(rng)
    for bar in range(4):
        t0 = bar * 4 * b
        put(mix, k, t0, 0.8); put(mix, k, t0 + 2.5 * b, 0.8); put(mix, sn, t0 + b, 0.6); put(mix, sn, t0 + 3 * b, 0.6)
        for e in range(8):
            put(mix, h, t0 + e * b / 2, 0.5)
    notes = [(0, 3 * b, 41, 1), (3 * b, 4 * b, 44, 1), (4 * b, 7.5 * b, 41, 1), (8 * b, 10 * b, 39, 1), (10 * b, 12 * b, 36, 1),
             (12 * b, 14.5 * b, 41, 1), (14.5 * b, 15.8 * b, 53, 0.9)]
    put(mix, R.hover_line(HUM, notes, total), 0, 1.6)
    return mix


def ramp(a, b, sec, hold=0.0):
    n = int(sec * SR) * R.OS; return np.concatenate([np.linspace(a, b, n), np.full(int(hold * SR) * R.OS, b)])


def ex5():
    return R.hover_line(dict(DRONE, fus=ramp(0, 1, 7.0, 1.0)), [(0, 7.7, 29, 1)], 8.0, adsr=(0.05, 0, 1, 0.2))


def ex6():
    P = R.P_(iso='Core', ipos=0.5, charge=6.0, cenv=0.0, half=0.3, e115=0.4, stab=ramp(1, 0, 5.5, 0.6), drift=0.0)
    y = R.hover_line(P, [(0, 6.0, 45, 1)], 8.0, adsr=(0.01, 0, 1, 0.05))
    Q = dict(P, stab=0.3)
    for t in (6.3, 7.1):                       # the same Seed, the same note: the same crackle twice
        put(y, R.hover_line(Q, [(0, 0.6, 45, 1)], 0.7, adsr=(0.002, 0, 1, 0.02)), t)
    return y


def ex7():
    y = np.zeros(8 * SR)
    for i in range(16):
        P = R.P_(iso='Core', ipos=0.3, charge=3.0, cenv=0.0, half=1.0 if i < 8 else 0.25, fiss=i % 8 + 1, e115=0.4, drift=0.0)
        put(y, R.hover_line(P, [(0, 0.42, 43, 1)], 0.5, adsr=(0.003, 0, 1, 0.03)), i * 0.5)
    return y


def ex8():
    e = [0.25, 0.75, 1.10, 1.50]
    return psy_phrase(145, 4, lambda b, s: dict(PSY, e115=e[b]), [31], with_kick=False)


EX = [
    ('1-psy-bass-145', 'Psy bass, 145 bpm', ex1,
     'Mode Pulse, 85 ms, Phase lock on. Isotope Core at 35 %, Charge 1 with a sweep of 3 octaves in 50 ms, Half-life 100 %, Element 115 60 %. Note G1 (49 Hz), the last bar walks up. Every hit of one note is the same, sample for sample.'),
    ('2-charge-sweep-opens', 'The same bass, the Charge sweep opens', ex2,
     'No kick. The Charge sweep grows from 0 to 4 octaves over the four bars: from a round thud to a hard squelch, with no filter.'),
    ('3-sample-isotope-bass', 'A slice of a sample as the isotope', ex3,
     'Mode Pulse. A 40 ms slice of a struck metal bar is the burst: Charge 1, sweep 2.5 octaves in 45 ms, Half-life 80 %. A slice has little fundamental of its own, so the Sub (a sine on the note itself, -4 dB) carries the weight. The note drops to F1 in bar 3; the last hits use Fission 2 (a ghost an octave up).'),
    ('4-hover-bass-174', 'Deep humming bass line, 174 bpm', ex4,
     'Mode Hover, Mono, Glide 70 ms. Charge 3 with Drift 80 %, Fusion 42 % (the growl), Element 115 45 %, Sub one octave down at -3 dB. Played on F2, so the Sub sits at 44 Hz. One channel only: mono-safe.'),
    ('5-fusion-rises', 'One low note, Fusion from 0 to 100 %', ex5,
     'Mode Hover, F1 (44 Hz), Charge 2. Fusion rises over 7 seconds: clean, then a second voice an octave down appears (near 40 %), then growl, then noise.'),
    ('6-stability-falls', 'Stability from 100 % to 0, then the same crackle twice', ex6,
     'A2 (110 Hz), Charge 6, Half-life 30 %. Stability falls over 5.5 seconds: tone, crackle, single ticks like a Geiger counter. Then two short notes at Stability 30 % with the same Seed: they are identical.'),
    ('7-fission-steps', 'Fission 1 to 8, twice', ex7,
     'G2 (98 Hz), Charge 3. Eight notes with Fission 1 to 8 at Half-life 100 % (the ghost pitch climbs the harmonics), then the same eight at Half-life 25 % (thin, the ghost fades inside each cycle).'),
    ('8-element-115', 'Element 115 at 25, 75, 110 and 150 %', ex8,
     'The psy bass of example 1, one bar each. Up to 100 % it is drive. Above 100 % the reactor goes critical: the bursts last longer and Fusion comes up by itself, more on loud notes.'),
]


def write_wav(path, x):
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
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
        y = fn(); y = y[:8 * SR]; assert np.isfinite(y).all()
        y = y * 0.89 / (np.max(np.abs(y)) + 1e-9)
        p = os.path.join(OUT, stem + '.wav'); write_wav(p, y)
        X = np.abs(np.fft.rfft(y)) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
        num = '%.1f s, average level %.1f dB, %.0f %% of the energy below 150 Hz' % (len(y) / SR, 10 * np.log10(np.mean(y ** 2)), 100 * X[f < 150].sum() / X.sum())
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
