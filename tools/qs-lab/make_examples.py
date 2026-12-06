# Task QS1: the listening page. Renders the examples to out/ (16 bit stereo WAV) and writes docs/quasar-listen.html
# (self-contained, MP3 inside). Reuses the page style and the MP3 helper of the Black Hole lab (tools/bh-lab).
import os, sys, wave
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'bh-lab'))
import qscore as Q
from make_examples import CSS, mp3_b64          # the Black Hole lab's

SR = Q.SR
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'quasar-listen.html')
RUN = 'Run 1: Binary (the chirp) and Ring (the bell), Fate Merge'
INTRO = ('Eight sounds made in code from the real formulas: two black holes spiralling together (pitch and loudness rise by '
         'the law of the inspiral), the merge, and the new hole ringing at the pitches and decay times of its real modes. '
         'No effects, no reverb: this is the raw generator, as the engine will make it. Left and right are the two '
         'polarisations of the wave. Use headphones or speakers with bass: several examples are very low.')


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


def examples():
    z = 0.09; mc = Q.chirp_mass(36, 29) * (1 + z)
    f_ring = Q.qnm_F('220', 0.67) / (2 * np.pi * 62 * (1 + z) * Q.TSUN); T = float(Q.tau_to_merge(35, mc)); st = float(np.log2(f_ring / 35))
    real = dict(btime=T, bstart=st, bratio=29 / 36, rspin=0.67, btilt=30, bharm=20, rover=30, rmodes=2, bin=0, rng=0)
    ex = []
    v = Q.voice(f_ring, real, tail=0.25)
    ex.append(('1-first-detection-real-pitch', 'The 2015 merger at its real pitch', seq([(0.2, v, 1), (1.2, v, 1), (2.2, v, 1)], 3.0),
               'Played three times. Two holes of 36 and 29 Suns: the pitch climbs from 35 Hz to 162 Hz in 0.16 s (8.6 turns of the wave), '
               'the level rises 9 dB, then the new hole of 62 Suns rings at 250 Hz and is gone in a few thousandths of a second. '
               'The paper gives 35 to 250 Hz, about 8 cycles, about 0.2 s. A low thump with an upward flick: this is all there was.',
               'Physics: f ~ (time left)^(-3/8), level ~ f^(2/3); ring 2,2,0 at spin 0.67, Q 3.2. Note 249.9 Hz, Spiral time 0.165 s, Start 2.84 octaves, Ratio 0.81.'))
    fast = signal.resample_poly(v, 1, 4)
    ours = Q.voice(4 * f_ring, real, tail=0.25)
    ex.append(('2-first-detection-raised-three-ways', 'The same merger, raised three ways', seq([(0.2, fast, 1), (0.8, fast, 1), (1.6, shift_hz(v, 400), 1), (2.4, shift_hz(v, 400), 1), (3.3, ours, 1), (4.1, ours, 1)], 4.9),
               'Each twice. First: played 4 times faster (two octaves up, the honest way; 0.04 s, a blip). Second: every frequency moved up by 400 Hz, '
               'as LIGO did for its well-known audio file (435 to 650 Hz: the sweep shrinks from almost three octaves to about half an octave). '
               'Third: our instrument: the note two octaves higher with the same Spiral time, so the whole sweep and its length are kept.',
               'Quasar keeps the sweep in octaves (Start) and the time (Spiral time) apart from the note, so the chirp can be played at any pitch.'))
    v = Q.voice(220.0, dict(btime=5.5, bstart=3, bcurve=80, bratio=0.5, btilt=60, bharm=60, rspin=0.95, rmodes=4, rlen=1600, rover=60, rstrike=80, bin=-3, rng=0))
    ex.append(('3-riser-impact-bell', 'Riser, impact and bell (Fate Merge)', seq([(0.1, v, 1)], 8.6),
               'A long spiral from 27 Hz up to the merge, then a fast-spinning hole that rings for seconds. On the real law the pitch hardly moves for most of '
               'the time and runs away at the very end (the last octave takes about a fifteenth of the time). Here the new Curve knob bends it 80 % toward an even climb, '
               'so the rise is heard all the way; loudness still follows the pitch by the real rule. The loudest moment is 0.65 of the bell\'s pitch; '
               'the pitch then climbs the last fifth while it starts to ring.',
               'Note A3, Spiral time 5.5 s, Start 3 octaves, Curve 80 %, Ratio 0.5, Tilt 60, Harmonics 60 %, Hole spin 0.95, Modes 4, Length 1600 %.'))
    v = Q.voice(49.0, dict(btime=0.12, bstart=4, rspin=0.5, rlen=300, rover=100, rstrike=100, bin=-3, rng=0, bharm=0))
    ex.append(('4-impacts', 'Impacts: a short spiral into a low ring', seq([(0.5 * k + 0.13, v, 1) for k in range(5)], 2.9),
               'Five hits at 120 beats a minute. A kick drum falls in pitch; this rises for a tenth of a second and lands on the beat, where the low ring takes over.',
               'Note G1 (49 Hz), Spiral time 0.12 s, Start 4 octaves, Hole spin 0.5, Length 300 %, Overtones 100 %, Strike 100 %.'))
    notes = [220.0, 261.63, 329.63, 392.0, 440.0, 392.0, 329.63, 220.0, 196.0, 220.0]
    Pb = dict(rspin=0.998, rmodes=4, rlen=400, rstrike=40, rover=20, btilt=40, rng=0)
    ex.append(('5-bell-melody', 'Bells: the ring alone, a hole spinning as fast as nature allows', seq([(0.1 + 0.42 * k, Q.voice(f, Pb, fate='Ring'), 0.5) for k, f in enumerate(notes)], 5.6),
               'Ten notes. At spin 0.998 the ring lasts ten times longer than at spin 0.7, and its modes move to almost whole-number ratios '
               '(octave below, fifth above, octave above): a fast-spinning hole is a nearly harmonic bell. The note is always the main mode.',
               'Ring only, Hole spin 0.998, Modes 4, Length 400 %, Strike 40 %.'))
    Pk = dict(rspin=0.2, rmodes=3, rlen=100, rstrike=100, rover=100, btilt=20, rng=0)
    Pl = dict(rspin=0.9, rmodes=1, rlen=400, rstrike=90, rover=100, btilt=0, rng=0)
    pat = [(0, 0), (2, 2), (3, 1), (4, 0), (6, 2), (7, 3), (8, 0), (10, 2), (11, 1), (12, 0), (13, 3), (14, 2), (15, 1)]
    fk = [None, 180.0, 240.0, 320.0]
    ex.append(('6-knocks-and-kick', 'Knocks and a kick: slow-spinning holes', seq([(0.1 + 0.125 * s, Q.voice(55.0, Pl, fate='Ring') if k == 0 else Q.voice(fk[k], Pk, fate='Ring'), 1.0 if k == 0 else 0.45) for s, k in pat], 2.6),
               'A slow hole (spin 0.2) rings for two or three turns only: a dry knock, with a minor sixth and a ninth above the note. '
               'The low hit is a 55 Hz ring at spin 0.9, four times its real length.',
               'Ring only. Knocks: Hole spin 0.2, Modes 3, Length 100 %, Overtones 100 %, Strike 100 %. Kick: note A1, spin 0.9, Length 400 %.'))
    v = Q.voice(220.0, dict(btime=6.0, bstart=5, becc=80, btilt=45, bharm=20, rspin=0.8, rlen=400, bin=0, rng=-3))
    ex.append(('7-eccentric-orbit', 'An oval orbit: bursts at each close pass', seq([(0.1, v, 1)], 6.8),
               'Eccentric 80 %. The two holes swing close once a turn: each pass is a bright chirp-like burst, with quiet between. '
               'The bursts come evenly at first and rush together at the end, and the orbit rounds off as it shrinks (by Peters\' exact relation), so the pulsing melts into a tone before the merge.',
               'Note A3, Spiral time 6 s, Start 5 octaves, Eccentric 80 %, Tilt 45.'))
    a = Q.voice(164.81, dict(btime=2.6, bstart=4, bratio=0.15, btilt=90, bharm=60, rspin=0.4, rmodes=4, rlen=800, bin=0, rng=-2))
    b = Q.voice(164.81, dict(btime=2.6, bstart=4, bratio=0.15, btilt=0, bharm=60, rspin=0.4, rmodes=4, rlen=800, bin=0, rng=-2))
    ex.append(('8-unequal-masses-two-views', 'Unequal masses, seen from the side and from above', seq([(0.1, a, 1), (3.3, b, 1)], 6.4),
               'A small hole circling a big one (Ratio 0.15). First seen edge-on (Tilt 90): one polarisation only, so it is mono, and the extra modes are strong: '
               'a tone an octave below and a fifth above the main one. Then from above (Tilt 0): both polarisations, a wide stereo tone, and the extra modes almost gone.',
               'Note E3, Spiral time 2.6 s, Start 4 octaves, Ratio 0.15, Harmonics 60 %, Hole spin 0.4, Modes 4, Length 800 %.'))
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
%s
<p>The players use MP3 at 192 kbit/s to keep this page small. The exact renders are the WAV files in tools/qs-lab/out/. Numbers and sources: docs/quasar-dsp.md.</p></main>''' % (RUN, INTRO, '\n'.join(rows))
    head = '<meta name="claude:viewport-fit-sides" content="cover">\n<title>Quasar: listening page</title>\n<style>%s</style>\n' % CSS
    open(DOC, 'w').write('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n%s</head><body>\n%s\n</body></html>\n' % (head, body))
    if len(sys.argv) > 1:                       # a copy without the document wrapper, for publishing as an artifact
        open(sys.argv[1], 'w').write(head + body + '\n')
    print('out/ %.2f MB, page %.2f MB' % (sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT)) / 1e6, os.path.getsize(DOC) / 1e6))


if __name__ == '__main__':
    main()
