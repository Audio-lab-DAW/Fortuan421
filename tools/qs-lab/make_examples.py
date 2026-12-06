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
RUN_N = 3
RUN = 'Run 3: the Events, the Fates through the hole, and Real scale'
INTRO = ('Eight sounds made in code from black hole physics. Four Events (a star torn apart, a hot spot falling in, a jet, a tiny hole evaporating), '
         'three Fates (a note that swings past, one that circles and spirals in, notes that fall into the hole) and Real scale, where the pitch and the time come '
         'from the mass. Each follows a real law; the text under each player says which. The examples of the earlier runs follow below the new ones.')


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


def examples():
    import qsgas as G, qsevents as E
    ex = []
    A = 220.0
    # 1 Tidal disruption
    y = seq([(0.1, E.event('Tidal', 110.0, dict(btime=0.8, rng=-90)), 1.0), (1.2, E.event('Tidal', 110.0, dict(btime=0.8, rng=-6, rspin=0.3, rstrike=90, rover=60)), 1.0),
             (2.4, E.event('Tidal', 440.0, dict(btime=3.0, rng=-10, rspin=0.95, rmodes=3, rlen=400)), 1.0)], 5.8)
    ex.append(('1-tidal-disruption', 'Tidal disruption: a star torn apart', y,
               'A star that comes too close is pulled apart; half of it falls back and lights up. The glow rises fast and then fades by a power law, time to the power -5/3: '
               'steep at first, then a tail that never quite ends. As the glow fades it cools, so the pitch sinks with the level (one octave for every 24 dB). '
               'First the event alone on a low A (a kick made by gravity), then with the Ring struck at the same moment, then a long one of 3 s two octaves higher.',
               'Physics: brightness ~ t^(-5/3) (Rees 1988, corrected by Phinney 1989); colour ~ brightness^(1/4) (a glowing body). Event Tidal disruption, Spiral time 0.8 s and 3 s; the peak comes at 1/171 of the length (4.7 ms), -60 dB at the end.'))
    # 2 Flare
    y = seq([(0.1, E.event('Flare', 440.0, dict(btime=2.6, btilt=30, bstart=3, rng=-8, rspin=0.9, rmodes=3, rlen=300)), 1.0),
             (3.3, E.event('Flare', 330.0, dict(btime=2.0, btilt=90, bstart=2, rng=-8, rspin=0.9, rmodes=3, rlen=300)), 0.8)], 6.3)
    ex.append(('2-flare', 'Flare: a hot spot circles in and falls', y,
               'A bright knot of gas lights up in the disk and circles the hole, faster and higher as it sinks toward the inner edge; each time it swings toward us it is louder and higher (Doppler), '
               'and it moves left and right. Five turns, then it falls in and the hole rings. First seen at 30 degrees (three octaves of climb), then edge-on (two octaves): the swings are much larger.',
               'Physics: orbit pitch ~ radius^(-3/2); speed 0.41 of light at the inner edge; seen in 2018 at the centre of the Milky Way (period about 45 minutes, 30 % of the speed of light). Event Flare, Spiral time 2.6 s and 2 s, Start 3 and 2, Tilt 30 and 90.'))
    # 3 Jet
    y = seq([(0.1, E.event('Jet', A, dict(btime=1.1, btilt=0, bstart=3)), 1.0), (1.9, E.event('Jet', A, dict(btime=1.1, btilt=30, bstart=3)), 1.0),
             (3.7, E.event('Jet', A, dict(btime=1.1, btilt=90, bstart=3)), 1.0)], 5.6)
    ex.append(('3-jet', 'Jet: the beam and its twin, from three sides', y,
               'A black hole shoots two beams in opposite directions, nearly as fast as light. The one coming at us is shifted up and made brighter; its twin going away is shifted down and fades. '
               'Pointing straight at us (Tilt 0): three octaves up, hard and bright. At 30 degrees: up one octave, then back down a fourth as the beam outruns its own light, with the twin sinking under it. '
               'From the side (Tilt 90): both beams sink together, two octaves, one left and one right.',
               'Physics: Doppler factor 1 / (gamma (1 - speed x cos Tilt)); the twin has + instead of -. Start 3 = final speed 0.969 of light (gamma 4.1). Event Jet, Spiral time 1.1 s, note A3.'))
    # 4 Evaporation
    y = seq([(0.1, E.event('Evaporation', 880.0, dict(btime=2.2, bstart=3, bcurve=0)), 1.0), (2.8, E.event('Evaporation', 880.0, dict(btime=2.6, bstart=4, bcurve=85)), 1.0)], 5.8)
    ex.append(('4-evaporation', 'Evaporation: the last moments of a tiny hole', y,
               'A black hole glows faintly, and the smaller it gets the hotter it glows, so it shrinks faster and faster and ends in a flash. After the flash there is no hole left, so nothing rings. '
               'First the real law: almost nothing happens for 88 % of the time (the first of three octaves), then it runs away. Then the same with Curve at 85 %, which spreads the climb evenly: a riser.',
               'Physics: temperature ~ 1 / mass, mass ~ (time left)^(1/3), brightness ~ temperature^2: 12 dB louder for every octave. Event Evaporation, Spiral time 2.2 s (Start 3, Curve 0) and 2.6 s (Start 4, Curve 85 %).'))
    # 5 Flyby
    n = int(2.6 * SR); t = np.arange(n) / SR; parts = []
    for k, (sh, dp, f0) in enumerate(((7, 30, A), (12, 100, A * 1.5))):
        pf, lv, pan, D = E.flyby_laws(t, 2.6, shift=sh, dopp=dp, dim=50)
        parts.append((0.1 + 2.8 * k, G.gate(E.place(E.matter(f0 * pf, bright=0.7), pan, lv), 0.02, 0.15), 1.0))
    ex.append(('5-flyby', 'Fate Flyby: a note swings past and escapes', seq(parts, 5.7),
               'A plain bright tone (Matter) passes the hole on an open path. Its clock runs slow near the hole, so the pitch dips and comes back; before the closest point it moves toward us (a little sharp), after it away (flat), and it crosses from left to right. '
               'First Redshift 7: a dip of a fifth, closest approach at three times the horizon radius. Then Redshift 12 with Doppler 100 %: one octave, the deepest dip a real flyby can come back from; any closer and the hole keeps it.',
               'Physics: on a fall from far away the clock runs at 1 - (horizon radius / distance); the path is a parabola (Barker\'s equation, solved in closed form). Fate Flyby, Spiral time 2.6 s, Redshift 7 then 12, Doppler 30 then 100 %.'))
    # 6 Orbit, then the fall
    n = int(4.4 * SR); pf, lv, pan, th = E.orbit_laws(n, SR, 0.25, dopp=70, tilt=60, insp=100, t_fall=3.0, fall_s=1.2)
    t = np.arange(n) / SR; yv = np.clip((t - 3.0) / 1.2, 0, 1); fall = (1 - yv) ** 2.0 * (yv < 1)
    tone = E.matter(A * pf * 2.0 ** (-7 / 12 * yv ** 1.5), bright=0.5, sub=0.3)
    ex.append(('6-orbit-and-fall', 'Fate Orbit: circling while held, spiralling in on release', G.gate(E.place(tone, pan, lv * fall), 0.03, 0.05),
               'While the key is held the note circles the hole four times a second: toward us it is higher and louder, away from us lower and softer, and it turns left and right. '
               'At 3 s the key is released: the orbit shrinks by the same law as the two holes of run 1, so the wobble speeds up (to 40 turns a second) and deepens as the note falls, sinks in pitch and is gone.',
               'Physics: pitch x 1 / (1 - speed toward you), brightness by the square of that; on release the period shrinks as (1 - time)^(3/8) and the speed grows as period^(-1/3). Fate Orbit, Period 250 ms, Doppler 70 %, Tilt 60, Inspiral 100 %, Horizon about 1 s.'))
    # 7 Collapse through the hole (BH1's prototype)
    Pb = dict(rspin=0.998, rmodes=4, rlen=1200, rstrike=50, rover=20, btilt=40, rng=0)
    dry = np.zeros((int(2.8 * SR), 2))
    for k, f0 in enumerate((A, A * 1.5, A * 2)):
        r = Q.voice(f0, Pb, fate='Ring')[:len(dry)]; dry[:len(r)] += 0.3 * r
    ch = sum(E.matter(np.full(len(dry), f0), bright=0.8) for f0 in (A / 2, A * 0.75, A * 1.25))
    dry += 0.25 * G.gate(np.stack([ch, ch], axis=1), 0.005, 0.3)
    wet = hole(dry, dict(mass=100, hor=700, hold=60, shift=12, bend=1.5, dim=60, dilate=40, spin=70, srate=1.5, kepler=80, dopp=60, tear=30, smear=30))
    ex.append(('7-collapse', 'Fate Collapse: bells and a chord fall into the hole', seq([(0.0, dry, 1.0), (2.9, wet, 1.0)], 5.8),
               'Three long bells (the Ring at the fastest spin) over a bright chord (Matter). First as they are. Then the same notes with the Fate Collapse: each note opens the hole and falls in during the Horizon time (0.7 s), '
               'sinking in pitch, slowing, darkening and circling faster as it goes, which is the Black Hole effect\'s own chain (its prototype by lane BH1) set off by the note instead of by a detector.',
               'Ring: Hole spin 0.998, Modes 4, Length 1200 %. The hole: Mass 100 %, Horizon 700 ms, Stable orbit 60 ms, Redshift 12, Dim 60 %, Spin 70 % at 1.5 Hz, Kepler 80 %, Tear 30 %.'))
    # 8 Real scale
    def real_merge(M, a=0.67, q=0.806, st=2.84):
        r = E.real_scale(M, q, a, st)
        return Q.voice(r['ring_heard_hz'], dict(btime=r['spiral_heard_s'], bstart=st, bratio=q, rspin=a, bin=-3, rng=-3)), r
    m1, r1 = real_merge(10.0); m2, r2 = real_merge(67.6); m3, r3 = real_merge(4.3e6)
    dk = G.gate(G.disk(r1['disk_inner_hz'], 2.2, dict(dsk=-12, dfifth=100, dflick=40, dfrate=5, dvisc=30), real_pair=r1['pair_hz']), 0.05, 0.3)
    ex.append(('8-real-scale', 'Real scale: three real holes, then a real disk', seq([(0.2, m1, 0.5), (1.0, m2, 1.0), (2.0, m3, 1.0), (3.0, dk, 1.0)], 5.4),
               'With Real scale on, the pitch and the time come from the mass. A merger that leaves a hole of 10 Suns: a chirp of %.0f thousandths of a second ending at %.0f Hz, exactly as it would arrive, nothing moved. '
               'The 2015 merger as the detectors heard it (67.6 Suns after the stretch of the expanding universe): %.2f s, ending at %.0f Hz. A hole like the one in the centre of the Milky Way (4.3 million Suns): '
               'the real spiral over the same span takes %.1f hours and ends at %.4f Hz; raised 16 octaves it is %.2f s and %.0f Hz. Last, the disk of the 10 Sun hole at its real pitches: inner edge %.0f Hz, the 3:2 pair at %.0f and %.0f Hz.'
               % (r1['spiral_s'] * 1000, r1['ring_hz'], r2['spiral_s'], r2['ring_hz'], r3['spiral_s'] / 3600, r3['ring_hz'], r3['spiral_heard_s'], r3['ring_heard_hz'], r1['disk_inner_hz'], r1['pair_hz'][0], r1['pair_hz'][1]),
               'Physics: every pitch is a number divided by the mass in Suns (ring 17.3 kHz at spin 0.7, disk edge 4.65 kHz, pair 1862 and 2793 Hz); every time is multiplied by it. Folding by whole octaves keeps all intervals and speeds the time up by the same factor.'))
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
