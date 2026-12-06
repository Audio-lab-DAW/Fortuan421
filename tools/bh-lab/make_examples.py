# task BH1: the six before/after examples and the listening page (run 5: presets, bhall.device).
#   python3 tools/bh-lab/make_examples.py   -> tools/bh-lab/out/*.wav (16 bit, 44.1 kHz; sources mono, results stereo), docs/black-hole-listen.html
# The page embeds MP3 (192 kbit/s, needs ffmpeg) to stay small; the WAV files in out/ are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhall as A, presets as PR, measure as M

SR = 44100
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'black-hole-listen.html')
RUN = 'Run 5: everything together, six of the twelve presets'
DUR = 3.7
INTRO = ('Six sounds made in code, each before and after. This run puts the whole device together: these are six of the '
         'twelve preset recipes of docs/black-hole-presets.json, played exactly as written. Also new: by default the pitch '
         'now sinks much more clearly while the tail is still heard (Redshift 12 semitones, Bend 1.0), so a fall no longer '
         'sounds like a plain fade. Use headphones or speakers: every result is in stereo.')
SRC = dict(pad=('Evolving pad chord', S.pad, 140), snare=('Snare with a 3 s hall', S.snare_hall, 140), bass=('Psytrance bass line, 140 BPM', lambda: S.psy_bass()[0], 140),
           pluck=('Plucked chord, long release', S.pluck, 140), drums=('Drum loop with room, 120 BPM', lambda: S.drum_loop()[0], 120), vocal=('Vocal-like phrase', S.vocal, 140))
N = int(DUR * SR)
EX = [  # file stem, title, source key, preset name, the settings in plain words
    ('1-pad-to-stabs', 'Preset "Pad to Stabs": a held chord cut into sinking stabs', 'pad', 'Pad to Stabs',
     'Trigger on the 1/8 grid (140 BPM), Mass 100 %, Horizon 140 ms, Redshift 12 semitones, Dim 55 %. Ring +3 dB with 2 Orbits 45 ms apart: two fast echoes of each attack. Space 20 %, a small room. Each stab sinks in pitch and darkens as it goes.'),
    ('2-swallowed-snare', 'Preset "Swallowed Snare": the tail falls in and circles', 'snare', 'Swallowed Snare',
     'Mass 100 %, Horizon 280 ms, Plunge 85 %. Redshift 18 semitones, Dim 75 %, Dilate 50 %. Tilt 40 % with Stretch 2 octaves: highs fall first. Spin 55 % at 1.5 Hz, Kepler 100 %, Doppler 50 %: the tail circles faster as it sinks. The 3 s hall is gone.'),
    ('3-kick-is-the-black-hole', 'Preset "Kick Is the Black Hole": the bass is pulled in after every beat', 'bass', 'Kick Is the Black Hole',
     'Trigger Sidechain: a kick on every beat is the key (not heard here). Mass 100 %, Horizon 230 ms, Stable orbit 50 ms, Redshift 12 semitones. Radiation -12 dB, delayed by a 1/8 note: what was swallowed comes back quietly between the beats. Level +3 dB.'),
    ('4-inspiral-riser', 'Preset "Inspiral Riser": the tail caught in a shrinking orbit', 'pluck', 'Inspiral Riser',
     'Mass 100 %, Horizon 320 ms. Capture 100 %, Period 1/8 note, Decay 1.5 dB a turn, Inspiral 45 %: the echoes of each chord come faster, higher and louder until they merge and stop. Space 22 %. Level +3 dB.'),
    ('5-white-hole-swell', 'Preset "White Hole Swell": every drum hit swells out of nothing', 'drums', 'White Hole Swell',
     'Polarity White, Mass 100 %, Horizon 320 ms, Redshift 12 semitones: time reversed. Each hit grows out of silence with its pitch rising into it, then stops dead. Space 22 %. (Shown in time with the source: in the app the look-ahead is made up for.)'),
    ('6-frozen-at-the-horizon', 'Preset "Frozen at the Horizon": it never quite arrives', 'vocal', 'Frozen at the Horizon',
     'Mass 100 %, Horizon 360 ms, Plunge 90 %, Redshift 12 semitones, Dim 65 %. Hang -16 dB, Linger 8 s: after each syllable falls, its last grain hangs at the edge, dim and low, slowly sinking. Space 28 %. Level +3 dB.'),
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
    for key, (label, fn, bpm) in SRC.items():
        src[key] = fn(); write_wav(os.path.join(OUT, 'source-%s.wav' % key), cut(src[key]))
    b64 = {key: mp3_b64(os.path.join(OUT, 'source-%s.wav' % key)) for key in SRC}
    PS = {pr['name']: PR.full(pr) for pr in PR.PRESETS}
    for stem, title, key, name, words in EX:
        x = src[key]; bpm = SRC[key][2]
        y = A.device(x, PS[name], bpm=bpm, key_times=np.arange(0, 5.0, 60.0 / bpm) if PS[name]['trig'] == 'Sidechain' else None)
        x = cut(x); y = cut(y)
        y = y * min(1.0, 0.98 / (np.max(np.abs(y)) + 1e-9))
        a, b = os.path.join(OUT, 'source-%s.wav' % key), os.path.join(OUT, stem + '-result.wav')
        write_wav(b, y)
        rx, ry = np.sqrt(np.mean(x ** 2)), np.sqrt(np.mean(y ** 2))
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over 3.7 seconds, source and result"><path d="%s" fill="none" stroke="var(--src)" stroke-width="1"/><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<div class="key"><span><i style="background:var(--src)"></i>source</span><span><i style="background:var(--res)"></i>result</span><span>level, 0 to -60 dB, 3.7 s</span></div>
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
