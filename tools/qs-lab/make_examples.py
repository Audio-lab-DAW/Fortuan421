# Task QS1: the listening page. Renders the examples to out/ (16 bit stereo WAV) and writes docs/quasar-listen.html
# (self-contained, MP3 inside). Reuses the page style and the MP3 helper of the Black Hole lab (tools/bh-lab).
import os, re, sys, wave
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'bh-lab'))
import qscore as Q
from make_examples import CSS, mp3_b64          # the Black Hole lab's

SR = Q.SR
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'quasar-listen.html')
RUN_N = 4
RUN = 'Run 4: the 16 presets, played by the real engine'
INTRO = ('These eight rows are no longer lab sketches: they are the 16 presets of docs/quasar-presets.json played by Quasar\'s real engine (421Thalamus, lane QS2), '
         'so this is what the app plays. Three use real numbers (the 2015 merger, the Perseus B flat, a 3:2 flickering disk). Row 2 also plays the two kicks the way they '
         'will sound once the engine lets a note\'s first thousandths of a second through at full level (docs/quasar-dsp.md 15). The lab examples of runs 1 to 3 follow below.')


def seq(items, dur):
    y = np.zeros((int(dur * SR), 2))
    for t, v, g in items:
        i = int(t * SR); n = min(len(v), len(y) - i)
        if n > 0:
            y[i:i + n] += g * v[:n]
    return y


def shift_hz(x, hz):            # a frequency shift (not a transposition), the way LIGO made its second audio file
    t = np.arange(len(x)) / SR
    return np.stack([np.real(signal.hilbert(x[:, k]) * np.exp(2j * np.pi * hz * t)) for k in (0, 1)], axis=1)


def xf(a, b, t, w=0.25):     # a, then b from time t, cross-faded over w seconds
    n = max(len(a), int(t * SR) + len(b)); y = np.zeros((n, 2)); i = int(t * SR); k = int(w * SR)
    k = min(k, len(a) - i); e = np.ones(len(a)); e[i:i + k] = 0.5 + 0.5 * np.cos(np.pi * np.arange(k) / k)
    y[:len(a)] += a * e[:, None]
    e = np.ones(len(b)); e[:k] = 0.5 - 0.5 * np.cos(np.pi * np.arange(k) / k)
    y[i:i + len(b)] += b * e[:, None]
    return y


def hole(y, P):                 # the Black Hole effect's prototype (BH1 run 3: collapse, redshift, spin), triggered by the note's own start
    import bhorbit as B3
    return B3.live3(np.ascontiguousarray(y.T), P).T


def cut(y, dur, fade=0.25):      # the first dur seconds, faded out over the last fade seconds
    n = min(len(y), int(dur * SR)); y = y[:n].copy(); k = min(n, int(fade * SR))
    y[n - k:] *= (0.5 + 0.5 * np.cos(np.pi * np.arange(k) / k))[:, None]
    return y


def examples():
    import qsengine as En, qspresets as Pr
    by = {p['name']: p for p in Pr.PRESETS}

    def play(name, notes, secs, build=None, **over):
        P = Pr.full(by[name]); P.update(over)
        return En.render(P, notes, secs, build_dir=build)

    def knobs(name, ids):
        p = by[name]['p']; return ', '.join('%s %s' % (k, p[k]) for k in ids if k in p)
    ex = []
    # 1 the three with real numbers
    y = seq([(0.1, play('The First Chirp', [(0.02, 0, 60)], 0.6), 1.0), (0.75, cut(play('Perseus B Flat', [(0.02, 2.0, 70)], 2.6), 2.5, 0.5), 0.9),
             (3.3, cut(play('Three to Two', [(0.02, 1.6, 60)], 2.3), 2.2, 0.4), 0.8)], 5.6)
    ex.append(('1-real-numbers', 'Real numbers: The First Chirp, Perseus B Flat, Three to Two', y,
               'Three presets with Real scale on. First the merger measured in September 2015 at its real pitch and speed: 0.16 s, from 35 Hz up to a ring near 250 Hz, nothing moved. '
               'Then the pressure wave of the Perseus cluster as NASA made it audible: one wave every 9.6 million years, raised 57 octaves, two layers an octave apart, slowly scanned. '
               'Then the gas disk of a hole of 6.3 Suns: its two measured flicker tones stand a pure fifth apart, near 300 and 450 Hz, over the hiss of the orbiting gas.',
               'Physics: chirp pitch ~ (time left)^(-3/8) and the ring of a hole of 68 Suns (Abbott 2016, Berti 2006); the Perseus ripples (Fabian 2003, NASA 2022); the 3:2 pair at 1862 and 2793 Hz divided by the mass in Suns (Remillard and McClintock 2006). Keys: middle C, B flat 4, middle C.'))
    # 2 kicks, now and with the note's start let through
    kk = [(0.02, 0, 33), (0.52, 0, 33)]; ki = [(0.02, 0, 31), (0.52, 0, 31)]; alt = En.build_alt()       # the engine with the two changes of docs/quasar-dsp.md 15
    parts = [(0.1, cut(play('Torn Star Kick', kk, 1.05), 1.0, 0.1), 1.0), (1.2, cut(play('Infall Kick', ki, 1.05), 1.0, 0.1), 1.0)]
    if alt:
        parts += [(2.4, cut(play('Torn Star Kick', kk, 1.05, build=alt), 1.0, 0.1), 1.0), (3.5, cut(play('Infall Kick', ki, 1.05, build=alt), 1.0, 0.1), 1.0)]
    ex.append(('2-kicks', 'Kicks: Torn Star Kick and Infall Kick', seq(parts, 4.6 if alt else 2.3),
               'Torn Star Kick, twice: a star is torn apart, the glow jumps up and fades by the real power law, and the pitch sinks with the glow; the hole\'s own ring gives the knock. '
               'Infall Kick, twice: a whole merger in a ninth of a second, four octaves up into the beat, then one knock of the new hole. '
               + ('Then the same four hits as they sound when the engine lets the first thousandths of a second of a note through at full level: today the hole opens over 4 to 8 thousandths of a second and the 2 ms fade-in comes on top, which takes the snap off short sounds. '
                  'Listen for the click of the first two hits: it is the difference.' if alt else ''),
               'Physics: glow ~ t^(-5/3), pitch ~ glow^(1/4) (a kick\'s pitch curve, made by the law). Torn Star Kick: %s. Infall Kick: %s. Keys A1 and G1.' % (knobs('Torn Star Kick', ('btime', 'rng', 'rspin', 'rlen')), knobs('Infall Kick', ('btime', 'bstart', 'bcurve', 'rspin', 'rover')))))
    # 3 stab and plucks
    y = seq([(0.1, cut(play('Jet Stab', [(0.02, 0, 57), (0.02, 0, 60), (0.02, 0, 64), (0.62, 0, 55), (0.62, 0, 59), (0.62, 0, 62)], 1.4), 1.35, 0.2), 1.0),
             (1.5, cut(play('Kerr Pluck', [(0.02, 0, 57), (0.32, 0, 64), (0.62, 0, 69), (0.92, 0, 76)], 1.5), 1.45, 0.1), 1.0),
             (3.0, cut(play('Oval Orbit Pluck', [(0.02, 0, 57), (0.62, 0, 64), (1.22, 0, 52)], 2.4), 2.35, 0.2), 1.0)], 5.4)
    ex.append(('3-stab-and-plucks', 'Stab and plucks: Jet Stab, Kerr Pluck, Oval Orbit Pluck', y,
               'Jet Stab, two chords: a beam seen at an angle jumps up an octave and falls back as it outruns its own light, its twin sinking underneath. '
               'Kerr Pluck, four notes: only the ring of a fast-spinning hole, a fifth and an octave inside it at the real, slightly untuned ratios; lower notes ring longer because a ring lasts a fixed number of swings. '
               'Oval Orbit Pluck, three notes: two holes on an oval orbit, a bright burst at each close pass, faster and faster, then one short ring.',
               'Physics: Doppler factor of a beam and of its twin (Event Jet, Tilt 35); quasinormal modes at Hole spin 0.93 (Berti 2006); the wave of an eccentric orbit with Peters\' law for how it rounds off (Eccentric 75 %).'))
    # 4 bell
    ex.append(('4-bell', 'Bell: Extremal Bell', cut(play('Extremal Bell', [(0.1, 0, 69), (0.9, 0, 76), (1.7, 0, 64)], 4.3), 4.2, 0.8),
               'Three notes of a hole that spins as fast as a hole can. Its four modes then move toward an octave below, the note, a fifth and an octave above without quite reaching them, and each lasts many swings instead of two or three: a soft, deep bell made of nothing but the real ring.',
               'Physics: at Hole spin 0.998 the modes sit at -9.5, 0, +6.6 and +11.2 semitones and the note swings 32 times before it has faded by 27 dB (spin 0.7: 3 times). Ring alone, Modes 4, Length 900 %.'))
    # 5 drone
    ex.append(('5-drone', 'Drone: Cluster Moan', cut(play('Cluster Moan', [(0.02, 4.4, 46)], 5.3), 5.2, 0.8),
               'The Perseus wave with its overtones, an octave down: seven layers that swell in turn, a scan that moves the sound around and lets it go hollow each time it crosses one of the bubbles the black hole has blown into the gas, and a wandering vowel on top. One low B flat, held.',
               'Physics: a pressure wave that travels far steepens, so its overtones are whole multiples falling as 1 / n; each layer is a narrow band of noise (a wave train that is nearly regular, as the real ripples are). Drone, Ripples 7, Scan 45 %, Moan 70 %, Cavities 45 %, Octave -1, a little Disk under it.'))
    # 6 pad
    ex.append(('6-pad', 'Pad: Accretion Pad', cut(play('Accretion Pad', [(0.02, 3.0, 57), (0.02, 3.0, 64), (0.02, 3.0, 67)], 4.9), 4.8, 0.5),
               'A held chord. Each note is a gas disk: eight rings of hiss stacked in fifths under the note, two bright knots circling with their Doppler sweep, a string table underneath, and the whole note circling the hole slowly. At 3 s the keys are released and every note spirals in.',
               'Physics: orbit pitch ~ radius^(-3/2) (Outer edge 6.63 makes the rings exact fifths), the real heat profile at Heat 60 %, knots brighter by the 4th power of their Doppler factor, the inspiral law on the fall. Fate Orbit, Period 1.2 s, Inspiral 60 %.'))
    # 7 riser
    ex.append(('7-riser', 'Riser: Inspiral Riser', cut(play('Inspiral Riser', [(0.05, 0, 57)], 5.7), 5.6, 0.5),
               'Four seconds of two unequal holes spiralling in, brighter and wider as they close, then the merge and the long ring of a fast-spinning hole. Curve at 80 % spreads the climb so it is heard all the way; on the real law (Curve 0) more than half of the climb would happen in the last third of a second. The hit lands exactly at 4 s.',
               'Physics: pitch ~ (time left)^(-3/8), level ~ pitch^(2/3); the extra tones an octave below and a fifth above grow with the mass difference (Ratio 0.35) and when seen from the side (Tilt 70); the merge hands over to the ring on one oscillator. Spiral time 4 s, Start 3.5, Hole spin 0.96, Length 1000 %.'))
    # 8 impact and strange effects
    y = seq([(0.1, cut(play('Merger Impact', [(0.02, 0, 36)], 1.7), 1.65, 0.4), 1.0), (1.8, cut(play('Spaghetti', [(0.02, 0, 57)], 2.0), 1.9, 0.2), 1.0),
             (3.7, cut(play('Last Second', [(0.02, 0, 84)], 2.5), 2.45, 0.1), 0.9), (6.1, cut(play('Slingshot', [(0.02, 0, 64)], 2.6), 2.5, 0.1), 1.0)], 8.6)
    ex.append(('8-impact-and-strange', 'Impact and strange effects: Merger Impact, Spaghetti, Last Second, Slingshot', y,
               'Merger Impact: the last tenth of a second of a merger on a low C with every mode and overtone struck, echoes from the light ring and a dark space. '
               'Spaghetti: a bright tone falls in and is stretched, torn, slowed and dragged down two octaves while it whirls. '
               'Last Second: a tiny hole evaporates, pitch and level run away upward together and end in a flash, and nothing rings after it because no hole is left. '
               'Slingshot: a note swings past the hole and escapes, dipping one full octave at the closest point, the deepest a real flyby can come back from.',
               'Physics: the merger and ring laws; the Black Hole effect\'s own chain on Matter (Fate Collapse, Redshift 24, Tear 65 %); temperature ~ 1 / mass and mass ~ (time left)^(1/3), 12 dB per octave (Event Evaporation, Curve 70 %); a parabolic pass with the slowed clock 1 - horizon radius / distance (Fate Flyby, Redshift 12, Doppler 100 %).'))
    return ex


def write_wav(path, x):
    with wave.open(path, 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())


def env_path(x, w=560, h=64, floor=-60.0):
    m = np.sqrt(np.mean(x ** 2, axis=1)); n = max(1, len(m) // w)
    e = np.array([np.sqrt(np.mean(m[i * n:(i + 1) * n] ** 2)) for i in range(w)])
    e = 20 * np.log10(e / (e.max() + 1e-12) + 1e-9)
    yv = h - 2 - (np.clip(e, floor, 0) - floor) / -floor * (h - 4)
    return 'M' + ' L'.join('%d %.1f' % (i, v) for i, v in enumerate(yv))


def main():
    os.makedirs(OUT, exist_ok=True)
    # the rows of earlier runs stay on the page (blocks <!--run:N--> ... <!--/run-->), under the new ones
    old = open(DOC).read() if os.path.exists(DOC) else ''
    earlier = ''.join(m.group(0) for m in re.finditer(r'<!--run:(\d+)-->.*?<!--/run-->', old, re.S) if int(m.group(1)) != RUN_N)
    for f in os.listdir(OUT):
        os.remove(os.path.join(OUT, f))
    rows = []
    for stem, title, y, words, physics in examples():
        assert np.isfinite(y).all()
        y = y * (0.89 / (np.max(np.abs(y)) + 1e-9))
        p = os.path.join(OUT, stem + '.wav'); write_wav(p, y)
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over time"><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<div class="key"><span>level, 0 to -60 dB, %.1f s</span></div>
<div class="players"><div><label for="%s">Listen</label><audio id="%s" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div></div>
<p>%s</p><div class="num">%s</div></section>''' % (title, env_path(y), len(y) / SR, stem, stem, mp3_b64(p), words, physics))
        print(stem, '%.1f s' % (len(y) / SR))
    body = '''<main><div class="run">%s</div><h1>Quasar: listening page</h1>
<p>%s</p>
<!--run:%d-->%s<!--/run-->
%s
<p>The players use MP3 at 192 kbit/s to keep this page small. The exact renders are the WAV files in tools/qs-lab/out/. Numbers and sources: docs/quasar-dsp.md.</p></main>''' % (RUN, INTRO, RUN_N, '\n'.join(rows), earlier)
    head = '<meta name="claude:viewport-fit-sides" content="cover">\n<title>Quasar: listening page</title>\n<style>%s</style>\n' % CSS
    open(DOC, 'w').write('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n%s</head><body>\n%s\n</body></html>\n' % (head, body))
    if len(sys.argv) > 1:                       # a copy without the document wrapper, for publishing as an artifact
        open(sys.argv[1], 'w').write(head + body + '\n')
    print('out/ %.2f MB, page %.2f MB' % (sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT)) / 1e6, os.path.getsize(DOC) / 1e6))


if __name__ == '__main__':
    main()
