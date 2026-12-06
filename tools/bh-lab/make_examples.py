# task BH1: the six before/after examples and the listening page (run 4: Space, bhspace.live4).
#   python3 tools/bh-lab/make_examples.py   -> tools/bh-lab/out/*.wav (16 bit, 44.1 kHz; sources mono, results stereo), docs/black-hole-listen.html
# The page embeds MP3 (192 kbit/s, needs ffmpeg) to stay small; the WAV files in out/ are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, bhfall as F, bhorbit as O, bhspace as SP, measure as M

SR = 44100
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'black-hole-listen.html')
RUN = 'Run 4: Space, the reverb'
DUR = 3.9
INTRO = ('Six sounds made in code, each before and after. New in this run: Space, the reverb around the hole. It can sit '
         'after the hole (the short stab rings out in a huge space), before it (the huge space itself is swallowed after '
         'every hit), or only on the Hawking radiation (the stab stays dry and its ghost floats). Curve to the right makes '
         'the space longer and denser; to the left it turns the tail round, so it swells and stops. Loop sends the tail '
         'back in, Hold freezes it. Use headphones or speakers: every result is in stereo.')
SRC = dict(snare=('Snare with a 3 s hall', S.snare_hall), drums=('Drum loop with room', lambda: S.drum_loop()[0]), pad=('Evolving pad chord', S.pad),
           pluck=('Plucked chord, long release', S.pluck), vocal=('Vocal-like phrase', S.vocal))
N = int(DUR * SR)
HOLD = np.zeros(5 * SR, np.uint8); HOLD[int(1.45 * SR):] = 1
EX = [  # file stem, title, source key, settings (over the defaults), extra arguments, the settings in plain words
    ('1-snare-stab-in-the-void', 'Snare: a dry stab, then the void', 'snare',
     dict(hor=150, mass=100, sp=42, place='After', curve=62, exp=82, drift=30), {},
     'Horizon 150 ms, Mass 100 %: the snare\'s own hall is swallowed. Space 42 %, Place After, Curve 62 %, Expanse 82 % (3 times the middle size, a decay of 17 s). The stab is short and dry, and behind it a very large, slow space opens.'),
    ('2-drums-huge-space-swallowed', 'Drums: a huge hall, swallowed after every hit', 'drums',
     dict(hor=160, mass=100, shift=5, sp=55, place='Before', curve=55, exp=68), {},
     'Space 55 %, Place Before, Curve 55 %, Expanse 68 %: the drums first get a hall of 9 s. Then the hole: Horizon 160 ms, Mass 100 %, Redshift 5 semitones. Each hit carries a burst of the big hall that sinks and is gone before the next one.'),
    ('3-snare-ghost-floats', 'Snare: the stab stays dry, its ghost floats', 'snare',
     dict(hor=150, mass=40, hawk=-2, htemp=45, hdel=120, sp=85, place='Hawking', curve=58, exp=75, hi=-6), {},
     'Horizon 150 ms, Mass 40 %. Radiation -2 dB, Temperature 45 %, Delay 120 ms. Space 85 %, Place Hawking, Curve 58 %, Expanse 75 %, High -6 dB. Only what was swallowed gets the space: the hit is dry and tight, and a soft cloud of it hangs far behind.'),
    ('4-pluck-swell-and-stop', 'Plucked chord: the tail turned round', 'pluck',
     dict(hor=300, mass=100, sp=58, place='After', curve=-70, exp=60), {},
     'Horizon 300 ms, Mass 100 %. Space 58 %, Place After, Curve -70 % (the inverse half), Expanse 60 %. After the short chord its echo swells for 1.4 s and stops, like a tape played backwards.'),
    ('5-pad-stabs-loop', 'Pad to stabs, the space sent round again', 'pad',
     dict(trig='Grid', grid_s=0.75, hor=200, mass=100, sp=40, place='After', curve=12, exp=45, pdel=375, loop=75), {},
     'Trigger on the grid every 750 ms, Horizon 200 ms, Mass 100 %. Space 40 %, Place After, Curve 12 % (a short, tight room), Expanse 45 %, Light delay 375 ms, Loop 75 %. Each stab is answered by its room 375 ms later, and that answer comes round again and again, softer each time.'),
    ('6-vocal-held', 'Vocal phrase: frozen with Hold', 'vocal',
     dict(hor=260, mass=80, sp=50, place='After', curve=45, exp=66, drift=35), dict(hold=HOLD),
     'Horizon 260 ms, Mass 80 %. Space 50 %, Place After, Curve 45 %, Expanse 66 %. At 1.45 s Hold is switched on: what is in the space at that moment stays for ever, without fading and without a click, and nothing new enters. The phrase goes on dry in front of it.'),
]

def write_wav(path, x):
    """x: [n] mono or [2, n] stereo."""
    with wave.open(path, 'wb') as w:
        w.setnchannels(1 if x.ndim == 1 else 2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x.T, -1, 1) * 32767).astype('<i2').tobytes())


def cut(x):
    n = int(DUR * SR); f = int(0.05 * SR); x = x[..., :n].copy(); x[..., -f:] *= np.linspace(1, 0, f)
    return x


def mp3_b64(wav):
    mp3 = wav[:-4] + '.mp3'
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', wav, '-codec:a', 'libmp3lame', '-b:a', '192k', mp3], check=True)
    b = base64.b64encode(open(mp3, 'rb').read()).decode(); os.remove(mp3)
    return b


def env_path(x, w=560, h=64, floor=-60.0):
    e = M.db(M.rms_env(x, 8.0)[::max(1, len(x) // w)][:w])
    yv = h - 2 - (np.clip(e, floor, 0) - floor) / -floor * (h - 4)
    return 'M' + ' L'.join('%d %.1f' % (i, v) for i, v in enumerate(yv))


CSS = '''
/* layout: one column of rows, each row = name, the level drawing (source behind, result in front), two players, the settings */
:root{--bg:#f3f4f1;--panel:#fbfbf9;--ink:#191c1f;--dim:#5d6468;--hair:#d3d6d1;--src:#9aa1a5;--res:#b4541a;--unit:#8a5a12;
 --sans:"Avenir Next","Segoe UI",system-ui,sans-serif;--mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace}
@media (prefers-color-scheme: dark){:root:not([data-theme="light"]){--bg:#0d0f11;--panel:#14171a;--ink:#e6e8e4;--dim:#9299a0;--hair:#2a2f34;--src:#5b636a;--res:#f0a35c;--unit:#d9a441;color-scheme:dark}}
:root[data-theme="dark"]{--bg:#0d0f11;--panel:#14171a;--ink:#e6e8e4;--dim:#9299a0;--hair:#2a2f34;--src:#5b636a;--res:#f0a35c;--unit:#d9a441;color-scheme:dark}
body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 var(--sans)}
main{max-width:860px;margin:0 auto;padding-block:28px 48px;padding-left:max(16px,env(safe-area-inset-left,0px));padding-right:max(16px,env(safe-area-inset-right,0px));display:flex;flex-direction:column;gap:18px}
h1{font-size:26px;line-height:1.15;margin:0;letter-spacing:-.01em;text-wrap:balance}
.run{font:12px var(--mono);letter-spacing:.08em;text-transform:uppercase;color:var(--unit)}
p{margin:0;max-width:66ch;color:var(--dim)}
.row{background:var(--panel);border:1px solid var(--hair);border-radius:6px;padding:16px;display:flex;flex-direction:column;gap:12px}
h2{font-size:17px;margin:0}
svg{display:block;width:100%;height:64px}
.key{display:flex;gap:16px;font:11px var(--mono);color:var(--dim)}
.key i{display:inline-block;width:14px;height:2px;vertical-align:middle;margin-right:6px}
.players{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:12px}
.players div{min-width:0;display:flex;flex-direction:column;gap:4px}
label{font:11px var(--mono);letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
audio{width:100%;height:36px}
.num{font:12px var(--mono);color:var(--unit);font-variant-numeric:tabular-nums}
'''


def main():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        os.remove(os.path.join(OUT, f))
    rows = []; src = {}
    for key, (label, fn) in SRC.items():
        src[key] = fn(); write_wav(os.path.join(OUT, 'source-%s.wav' % key), cut(src[key]))
    b64 = {key: mp3_b64(os.path.join(OUT, 'source-%s.wav' % key)) for key in SRC}
    for stem, title, key, P, kw, words in EX:
        x = src[key]
        y = SP.live4(x, P, **kw)
        x = cut(x); y = cut(y)
        y = y * min(1.0, 0.98 / (np.max(np.abs(y)) + 1e-9))
        a, b = os.path.join(OUT, 'source-%s.wav' % key), os.path.join(OUT, stem + '-result.wav')
        write_wav(b, y)
        rx, ry = np.sqrt(np.mean(x ** 2)), np.sqrt(np.mean(y ** 2))
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over 3.9 seconds, source and result"><path d="%s" fill="none" stroke="var(--src)" stroke-width="1"/><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<div class="key"><span><i style="background:var(--src)"></i>source</span><span><i style="background:var(--res)"></i>result</span><span>level, 0 to -60 dB, 3.9 s</span></div>
<div class="players"><div><label for="%s-s">Source</label><audio id="%s-s" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div>
<div><label for="%s-r">Result</label><audio id="%s-r" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div></div>
<p>%s</p><div class="num">average level %.1f dB &rarr; %.1f dB</div></section>''' % (
            title, env_path(x), env_path(np.sqrt(0.5 * (y[0] ** 2 + y[1] ** 2))), stem, stem, b64[key], stem, stem, mp3_b64(b), words, M.db(rx), M.db(ry)))
        print(stem, 'rms %.1f -> %.1f dB' % (M.db(rx), M.db(ry)), 'stereo' if y.ndim == 2 else 'mono', 'peak %.1f' % M.db(np.max(np.abs(y))))
    body = '''<main><div class="run">%s</div><h1>Black Hole: listening page</h1>
<p>%s</p>
%s
<p>The players use MP3 at 192 kbit/s to keep this page small. The exact renders are the WAV files in tools/bh-lab/out/.</p></main>''' % (RUN, INTRO, '\n'.join(rows))
    head = '<meta name="claude:viewport-fit-sides" content="cover">\n<title>Black Hole: listening page</title>\n<style>%s</style>\n' % CSS
    open(DOC, 'w').write('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n%s</head><body>\n%s\n</body></html>\n' % (head, body))
    if len(sys.argv) > 1:                       # a copy without the document wrapper, for publishing as an artifact
        open(sys.argv[1], 'w').write(head + body + '\n')
    print('out/ %.2f MB, page %.2f MB' % (sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT)) / 1e6, os.path.getsize(DOC) / 1e6))


if __name__ == '__main__':
    main()
