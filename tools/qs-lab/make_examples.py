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
RUN_N = 2
RUN = 'Run 2: Drone (the Perseus pressure waves) and Disk (the orbiting gas)'
INTRO = ('Eight sounds made in code from the physics of hot gas around black holes. The Drone is the Perseus sound: pressure waves '
         'in the gas of a galaxy cluster, read outward from the centre while the reading direction turns like a radar, as NASA did in 2022. '
         'The Disk is gas in orbit: each ring has its own pitch (faster inside), it flickers, and bright knots circle in it. '
         'No effects, no reverb: the raw generators, as the engine will make them. The examples of the earlier runs follow below the new ones.')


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


def examples():
    import qsgas as G
    ex = []
    bb = 440 * 2 ** (1 / 12)
    f57 = G.PERSEUS_HZ * 2 ** 57
    y = G.gate(G.drone(f57, 6.0, dict(dripple=2, dscan=55, dmoan=40, dcav=40), theta0=0.9), 0.4, 0.8)
    ex.append(('1-perseus-57-and-58-octaves-up', 'The Perseus waves, raised 57 and 58 octaves', y,
               'The gas of the Perseus cluster carries pressure waves about 11 thousand parsecs apart: one wave every 9.6 million years. '
               'Raised 57 octaves (144 quadrillion times) that is 476 Hz, a slightly sharp B flat; NASA layered a second copy one octave higher. '
               'Here both layers, each a wave train that is almost but not exactly regular, while the reading direction makes one turn: the pitch leans '
               'as the spacing of the waves changes with direction, and the level drops where the scan crosses a bubble in the gas.',
               'Physics: period 9.6 million years = 3.3e-15 Hz; x 2^57 = 475.7 Hz. Drone, note 475.7 Hz, Ripples 2, Scan 55 % (one turn in 6.4 s), Moan 40 %, Cavities 40 %.'))
    y = G.gate(G.drone(bb / 8, 7.0, dict(dripple=6, dscan=50, dmoan=100, dcav=30), theta0=0.45, seed=77), 0.8, 1.0)
    ex.append(('2-the-deep-moan', 'The deep moan', y,
               'The same waves three octaves lower (raised 54 octaves): B flat 1, 58 Hz, with six bands: the wave and its overtones, as a pressure wave that steepens has. '
               'Moan at 100 %: the pitch bends up to a semitone with the direction, and a vowel-like resonance wanders over the overtones. Needs speakers with bass.',
               'Drone, note B flat 1, Ripples 6, Scan 50 %, Moan 100 %, Cavities 30 %.'))
    y = G.gate(G.drone(bb / 4, 5.5, dict(dripple=8, dscan=70, dmoan=20, dcav=100), theta0=0.0, seed=5), 0.3, 0.6)
    ex.append(('3-bubbles-and-the-scan', 'Bubbles: the scan crossing the hollows', y,
               'The black hole has blown bubbles into the gas: two large ones close in, two older ones further out. With Cavities at 100 % the two lowest bands '
               'almost vanish each time the scan crosses one (10 dB down), and the sound turns hollow. The scan also turns the sound from left to right. One turn takes 4.2 s here.',
               'Drone, note B flat 2, Ripples 8, Scan 70 %, Moan 20 %, Cavities 100 %.'))
    ch = sum(G.drone(f, 5.5, dict(dripple=5, dscan=35, dmoan=35, dcav=20), theta0=t0, seed=sd) for f, t0, sd in ((bb / 4, 0.0, 11), (bb / 4 * 1.5, 0.33, 12), (bb / 2 * 1.2, 0.66, 13)))
    ex.append(('4-drone-chord', 'A pad: three drones as a chord', G.gate(ch, 1.0, 1.2),
               'Three notes (B flat, F, D flat), each its own scan at its own angle. The slow swelling of every band is what a narrow band of noise does by itself; nothing is added.',
               'Drone on three notes, Ripples 5, Scan 35 %, Moan 35 %, Cavities 20 %.'))
    a = G.disk(440.0, 3.0, dict(dvisc=0, dflick=0)); b = G.disk(440.0, 2.7, dict(dvisc=100, dflick=0))
    ex.append(('5-disk-smooth-to-rough', 'The disk: tuned rings, then turbulence', G.gate(xf(a, b, 2.8)[:int(5.5 * SR)], 0.05, 0.3),
               'Eight rings of gas between the inner edge (the note, A 440) and 12 times that radius; each ring sounds at its orbit\'s pitch, which falls with distance by Kepler\'s law, '
               'so the rings stand 9.2 semitones apart; the outer ones are below hearing. First Viscosity 0: narrow, steady bands. Then Viscosity 100: the rings smear into a rough hiss, '
               'and slow swells from the outer rings ride inward on everything inside them, as in a real disk.',
               'Physics: pitch ~ radius^(-3/2); loudness per ring by the real heat profile (brightest at 2.25 times the inner edge, not at the edge). Disk, note A4, Heat 60 %, Flicker 0, Viscosity 0 then 100 %.'))
    y = G.disk(900.0, 4.5, dict(dsk=-14, dfifth=100, dflick=70, dfrate=6, dvisc=30), real_pair=(300.0, 450.0))
    ex.append(('6-real-3-2-pair', 'A measured fifth: the black hole GRO J1655-40', G.gate(y, 0.05, 0.3),
               'This black hole of about six Suns flickers at 300 and 450 times a second: a pure fifth, measured in its X-rays, and already in hearing range: nothing is transposed. '
               'Under it the slow flicker (6 times a second, a little unsteady, as the real ones are). Nobody knows for certain what makes the pair; the lower tone is the stronger one.',
               'Physics: the pairs of three black holes sit at 2 and 3 times 931 Hz divided by the mass in Suns (Remillard and McClintock 2006). Disk -14 dB, Fifth 100 %, Flicker 70 % at 6 Hz, note 900 Hz.'))
    p1 = G.disk(220.0, 2.0, dict(dsk=-18, dspots=1, btilt=30, dflick=0, dfrate=8)); p2 = G.disk(220.0, 2.0, dict(dsk=-18, dspots=3, btilt=60, dflick=0, dfrate=8))
    p3 = G.disk(220.0, 2.0, dict(dsk=-18, dspots=6, btilt=90, dflick=0, dfrate=8))
    ex.append(('7-hot-spots', 'Hot spots: one, three, six bright knots circling', G.gate(xf(xf(p1, p2, 1.8), p3, 3.6)[:int(5.5 * SR)], 0.05, 0.3),
               'A bright knot in the disk is seen moving toward us and away once a turn: its pitch rises and falls by the Doppler effect and it is much brighter while approaching. '
               'One knot at the inner edge seen at 30 degrees (the pitch swings +4.5 and -3.9 semitones), then three at 60 degrees, then six seen edge-on (+8.3 and -6.7 semitones, 15 dB louder coming than going). '
               'The knots sit on the orbits that take 1, 2, 3 ... times as long as the innermost: their pitches are the note, an octave below, a twelfth below, and so on.',
               'Physics: speed at the inner edge 0.41 of light; pitch x 1 / (1 - speed toward you); brightness ~ that factor to the 4th power, which also shapes the tone itself. Disk -18 dB, note A3, Flicker rate 8 Hz (the first knot circles once a second).'))
    dr = G.gate(G.drone(bb / 8, 4.5, dict(dripple=6, dscan=45, dmoan=70, dcav=20), theta0=0.3, seed=3), 0.3, 0.8)
    dk = G.gate(G.disk(bb / 2, 4.5, dict(dsk=-8, dflick=50, dfrate=4, dvisc=30, dfifth=40, dspots=2, btilt=40)), 0.3, 0.8)
    Pb = dict(rspin=0.998, rmodes=4, rlen=400, rstrike=40, rover=20, btilt=40, rng=0)
    mel = seq([(0.3 + 0.5 * k, Q.voice(f, Pb, fate='Ring'), 0.35) for k, f in enumerate([bb / 2, bb / 2 * 1.2, bb / 2 * 1.5, bb / 2 * 1.8, bb, bb / 2 * 1.5, bb / 2 * 1.2])], 4.5)
    ex.append(('8-together', 'Together: bells over the moan and a flickering disk', dr + 0.7 * dk + mel,
               'The Drone on B flat 1, the Disk two octaves above it with its slow flicker, the 3:2 pair and two hot spots, and the Ring of run 1 playing a melody on top.',
               'Drone (Ripples 6, Moan 70 %), Disk (Flicker 50 % at 4 Hz, Fifth 40 %, Hot spots 2, Viscosity 30 %), Ring (Hole spin 0.998, Modes 4).'))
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
