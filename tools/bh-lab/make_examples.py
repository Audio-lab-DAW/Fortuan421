# task BH1: the six before/after examples and the listening page.
#   python3 tools/bh-lab/make_examples.py   -> tools/bh-lab/out/*.wav (16 bit, 44.1 kHz, mono), docs/black-hole-listen.html
# The page embeds MP3 (192 kbit/s, needs ffmpeg) to stay small; the WAV files in out/ are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, bhfall as F, measure as M

SR = 44100
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'black-hole-listen.html')
RUN = 'Run 2: redshift, tidal, freeze, white hole'
INTRO = ('Six sounds made in code, each before and after. New in this run: the falling part sinks in pitch and brightness '
         '(Redshift, Dim), is strung out and torn (Smear, Tear), can hang as a frozen ghost at the horizon (Hang, Linger), '
         'and the White hole turns it round: each hit swells out of nothing and stops dead. Spin, the photon ring and the '
         'reverb come in the next runs.')
EX = [  # file stem, title, source, settings (over the defaults), the settings in plain words
    ('1-pad-sinking', 'Pad to stabs that sink into the hole', S.pad(),
     dict(trig='Grid', grid_s=0.5, hor=400, mass=100, shift=12, dim=60, dilate=100),
     'Live. Trigger on the grid, 1/4 notes at 120 BPM. Horizon 400 ms, Mass 100 %, Redshift 12 semitones, Dim 60 %, Dilate 100 %. Each stab bends down an octave and darkens as it goes.'),
    ('2-snare-falls-away', 'Snare: the hall falls away', S.snare_hall(),
     dict(hor=700, mass=100, plunge=100, shift=24, dim=70, dilate=100, q='Deep', grain=128),
     'Deep, 128 bands. Trigger on onsets. Horizon 700 ms, Plunge 100 % (free fall), Mass 100 %, Redshift 24 semitones, Dim 70 %. The tail is not faded: it drops two octaves and goes dark.'),
    ('3-pluck-spaghettified', 'Plucked chord, spaghettified', S.pluck(),
     dict(hor=500, mass=100, tilt=60, tstr=3, smear=60, tear=40, shift=5),
     'Live. Horizon 500 ms, Tilt +60 %, Stretch 3 octaves (highs fall first), Smear 60 %, Tear 40 %, Redshift 5 semitones. The chord is pulled apart on the way in.'),
    ('4-frozen-at-the-horizon', 'Frozen at the horizon', S.pluck(),
     dict(hor=250, mass=100, hang=-16, linger=4.0, shift=12, dim=40),
     'Live. Horizon 250 ms, Mass 100 %, Hang -16 dB, Linger 4 s, Redshift 12 semitones, Dim 40 %. The chord is swallowed, and its last image stays: quiet, an octave down, still sinking.'),
    ('5-white-hole-drums', 'White hole on drums', S.drum_loop()[0],
     dict(hor=220, mass=100, pol='White', shift=12, hold=30),
     'Live, Polarity White. Horizon 220 ms, Stable orbit 30 ms, Mass 100 %, Redshift 12 semitones. The room before each hit swells up into it, rising in pitch; after the hit it stops dead. Look-ahead 220 ms.'),
    ('6-voice-blueshift', 'Voice, blueshifted', S.vocal(),
     dict(hor=300, hold=60, mass=100, blue=1, shift=7, dim=50),
     'Live. Stable orbit 60 ms, Horizon 300 ms, Mass 100 %, Blueshift on, 7 semitones, Dim 50 %. Each syllable rises and thins out as it falls.'),
]

def write_wav(path, x):
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())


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
    rows = []
    for stem, title, x, P, words in EX:
        y = F.deep2(x, P) if P.get('q') == 'Deep' else F.live2(x, P)
        y = y * min(1.0, 0.98 / (np.max(np.abs(y)) + 1e-9))
        a, b = os.path.join(OUT, stem + '-source.wav'), os.path.join(OUT, stem + '-result.wav')
        write_wav(a, x); write_wav(b, y)
        rx, ry = np.sqrt(np.mean(x ** 2)), np.sqrt(np.mean(y ** 2))
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over 5 seconds, source and result"><path d="%s" fill="none" stroke="var(--src)" stroke-width="1"/><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<div class="key"><span><i style="background:var(--src)"></i>source</span><span><i style="background:var(--res)"></i>result</span><span>level, 0 to -60 dB, 5 s</span></div>
<div class="players"><div><label for="%s-s">Source</label><audio id="%s-s" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div>
<div><label for="%s-r">Result</label><audio id="%s-r" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div></div>
<p>%s</p><div class="num">average level %.1f dB &rarr; %.1f dB</div></section>''' % (
            title, env_path(x), env_path(y), stem, stem, mp3_b64(a), stem, stem, mp3_b64(b), words, M.db(rx), M.db(ry)))
        print(stem, 'rms %.1f -> %.1f dB' % (M.db(rx), M.db(ry)))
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
