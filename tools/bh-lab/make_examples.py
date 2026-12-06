# task BH1: the six before/after examples and the listening page (run 3: the stereo engine of bhorbit.py).
#   python3 tools/bh-lab/make_examples.py   -> tools/bh-lab/out/*.wav (16 bit, 44.1 kHz, mono), docs/black-hole-listen.html
# The page embeds MP3 (192 kbit/s, needs ffmpeg) to stay small; the WAV files in out/ are the exact renders.
import base64, os, subprocess, sys, wave
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, bhfall as F, bhorbit as O, measure as M

SR = 44100
OUT = os.path.join(HERE, 'out'); DOC = os.path.join(HERE, '..', '..', 'docs', 'black-hole-listen.html')
RUN = 'Run 3: spin, photon ring, disk, Hawking, orbit'
DUR = 4.4
INTRO = ('Six sounds made in code, each before and after. New in this run: the falling part circles the stereo field, faster '
         'as it falls (Spin, Kepler, Doppler); the attack gets a ring of fast fading echoes (Photon ring, Glow); the disk '
         'heats up and flickers (Heat, Turbulence); what was swallowed comes back as a faint hot glow (Hawking); and the '
         'tail can be caught in a loop that shrinks and chirps upward until it merges (Orbit, Inspiral). Use headphones '
         'or speakers for 1, 2 and 5. The reverb comes in the next run.')
EX = [  # file stem, title, source, settings (over the defaults), the settings in plain words
    ('1-pad-circling-stabs', 'Pad to stabs that circle the hole', S.pad(),
     dict(trig='Grid', grid_s=0.5, hor=420, mass=100, shift=7, dim=50, spin=100, srate=2.0, kepler=100, dopp=60),
     'Trigger on the grid, 1/4 notes at 120 BPM. Horizon 420 ms, Mass 100 %, Redshift 7 semitones. Spin 100 %, Rate 2 Hz, Kepler 100 %, Doppler 60 %. Each stab starts in the middle, swings out and circles faster as it sinks (2 Hz at the start, 10 Hz at the horizon).'),
    ('2-snare-down-the-drain', 'Snare: the hall goes down the drain', S.snare_hall(),
     dict(hor=800, mass=100, plunge=55, shift=12, dim=60, dilate=100, spin=100, srate=1.5, kepler=100, dopp=50, sdir='Both', swid=150),
     'Horizon 800 ms, Plunge 55 %, Mass 100 %, Redshift 12 semitones, Dim 60 %. Spin 100 %, Rate 1.5 Hz, Kepler 100 %, Direction Both (neighbouring bands turn against each other), Width 150 %. The hit stays in the middle; its hall is pulled round and down.'),
    ('3-drums-photon-ring', 'Drums with a photon ring', S.drum_loop()[0],
     dict(hor=90, mass=100, ring=4, orbits=5, pgap=70, pfade=8, glow=35),
     'Horizon 90 ms, Mass 100 % (the room is gone). Ring +4 dB, Orbits 5, Gap 70 ms, Fade 8 dB, Glow 35 %. Each hit is followed by five quick copies of its attack, closer and closer together, each 8 dB quieter, with a thin bright ring on top.'),
    ('4-pluck-hot-disk', 'Plucked chord in a hot, restless disk', S.pluck(),
     dict(hor=1200, mass=100, depth=-50, plunge=40, shift=5, dim=30, heat=85, turb=80, tilt=-40, tstr=2),
     'Horizon 1200 ms, Plunge 40 %, Mass 100 %, Depth -50 dB, Redshift 5 semitones, Tilt -40 % (lows fall first). Heat 85 %, Turbulence 80 %. The longer the chord falls, the more it glows with overtones and flickers band by band; the attack is untouched.'),
    ('5-snare-hawking', 'Snare: the swallowed hall radiates back', S.snare_hall(),
     dict(hor=150, mass=40, depth=-90, hawk=-5, htemp=75, hdel=180),
     'Horizon 150 ms, Mass 40 % (a small hole is a hot one). Radiation -5 dB, Temperature 75 %, Delay 180 ms. The snare is cut to a stab; what was swallowed returns late, thin and hissing, like heat coming off the hole.'),
    ('6-pluck-inspiral', 'Plucked chord caught in orbit, spiralling in', S.pluck(),
     dict(hor=260, mass=100, shift=0, dim=0, cap=100, oper=220, odec=1.5, insp=70),
     'Horizon 260 ms, Mass 100 %. Capture 100 %, Period 220 ms, Decay 1.5 dB a turn, Inspiral 70 %. The falling chord is caught in a loop; the loop shrinks, its echoes come faster and higher, and after 1.2 s it merges and is gone.'),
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
    rows = []
    for stem, title, x, P, words in EX:
        y = O.live3(x, P)
        if np.max(np.abs(y[0] - y[1])) < 1e-9:
            y = y[0]                             # both channels equal: a mono file
        x = cut(x); y = cut(y)
        y = y * min(1.0, 0.98 / (np.max(np.abs(y)) + 1e-9))
        a, b = os.path.join(OUT, stem + '-source.wav'), os.path.join(OUT, stem + '-result.wav')
        write_wav(a, x); write_wav(b, y)
        rx, ry = np.sqrt(np.mean(x ** 2)), np.sqrt(np.mean(y ** 2))
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over 4.4 seconds, source and result"><path d="%s" fill="none" stroke="var(--src)" stroke-width="1"/><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<div class="key"><span><i style="background:var(--src)"></i>source</span><span><i style="background:var(--res)"></i>result</span><span>level, 0 to -60 dB, 4.4 s</span></div>
<div class="players"><div><label for="%s-s">Source</label><audio id="%s-s" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div>
<div><label for="%s-r">Result</label><audio id="%s-r" controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div></div>
<p>%s</p><div class="num">average level %.1f dB &rarr; %.1f dB</div></section>''' % (
            title, env_path(x), env_path(y if y.ndim == 1 else np.sqrt(0.5 * (y[0] ** 2 + y[1] ** 2)) * np.sign(y[0] + 1e-30)), stem, stem, mp3_b64(a), stem, stem, mp3_b64(b), words, M.db(rx), M.db(ry)))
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
