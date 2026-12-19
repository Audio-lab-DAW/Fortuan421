# AudioLab remake framework

Tools for recreating an existing song inside AudioLab Studio and checking the result against the original.
A script drives the real app, builds the project, renders it through the app's own audio engine, measures
the render against the original and its stems, and corrects the project. Then it does that again.

## What is in here

| File | What it does |
|---|---|
| `alab.py` | The bridge client. Opens AudioLab headless and talks to `window.AudioLab` (built into the app from v0.131). `build(recipe)`, `render(...)`, `run(code)`, `state()`, `add_audio(...)`, `save(path)`. |
| `measure.py` | The "ears". Loudness (LUFS), tonal balance per band, spectrogram distance, rhythm and low-end envelope correlation, chroma, stereo width, one 0-100 score, and a picture (`plot_compare`). `Ref` cuts any span of beats out of the original or a stem. |
| `fit.py` | Fitting. `fit_params` (bounded pattern search through real renders), `eq_match` (Pro EQ gains that give a sound the target's octave balance), `automix` (track levels by non-negative least squares on band energy over time). |
| `models.py` | Exact Python ports of simple AudioLab sound models (the Kick designer), so a fit can run thousands of times without the browser. Always verified with a real render afterwards. |

## The bridge inside the app

`window.AudioLab` (see the comment block in `index.html`):

- `run(code)`: runs JavaScript in the app's own scope. Every internal function and variable is reachable, so anything can be inspected or changed.
- `build(recipe)`: replaces the current project with one described as plain data.
- `render({b0,b1,sr,only,tracks,tail})`: offline render through the real engine (mix, one track, or a set of tracks). `pull` reads the samples back.
- `audioNew/audioPut/audioDone`: brings audio in (reference tracks, samples).
- `pack()`: the current project as an `.audiolab` file.

Nothing runs unless a script calls it.

## Recipe format

```json
{"name": "Song", "bpm": 145, "master": 0,
 "sections": [{"name": "Intro", "start": 0, "len": 64, "color": "#4cc9f0"}],
 "mfx": [{"type": "clip", "p": {"gain": 11, "thr": -8, "ceil": -1.8, "shape": "tanh"}}],
 "tracks": [{
   "name": "Kick", "preset": "kick", "color": "#ff6b6b", "vol": 1.0,
   "inst": {"tune": 30.5, "start": 405, "sweep": 0.25},
   "fx": [{"type": "eq", "p": {"out": 2.8, "bands": [{"t": "peaking", "f": 90, "g": 0.5, "q": 1.2, "on": true}]}}],
   "clips": [{"start": 0, "len": 32, "name": "Kick 1",
              "notes": [{"p": 36, "s": 0, "l": 0.25, "v": 0.95}],
              "env": {"cut": [{"b": 0, "v": 0.5}]}}]}]}
```

Positions and lengths are in beats. `inst` overrides fields of the instrument preset; `fx[].p` overrides effect
parameters; clip `env` holds the clip envelopes (`vol`, `pan`, `cut`, `res`; `b` in beats from the clip start, `v` 0-1).

## The loop

1. **Analyse the original.** Tempo and beat grid (find the kick's click, not its low end), structure per bar, key.
2. **Split into stems** (Demucs `htdemucs`: drums, bass, other, vocals).
3. **Transcribe** each stem on the 16th grid: kick, bass notes and levels, hats, claps, fills, and where a part is filtered.
4. **Fit the sounds.** Kick: fit the pitch sweep first, then length, click and drive. Bass and other synths: `fit_params` through real renders. Then `eq_match` each sound against its stem.
5. **Build** the recipe and send it to the app.
6. **Render and compare** in 8-bar blocks: `compare(ref.cut(b0, b1), render)`.
7. **Correct**: `automix` for levels, a master clipper for loudness, and a closed loop that corrects each band in each block.
8. Repeat 6 and 7 until the numbers stop improving, then render the whole song, save the `.audiolab` file and the report.

## What it can and cannot do

- Drums and bass with a clear shape (kick, rolling bass, hats) can be rebuilt as real instruments and notes and fitted closely.
- Parts whose character is timbre movement on one note (most psytrance leads and effects) are rebuilt as *followers*: a drone on the song's root through a band-pass, with a clip volume envelope that follows the original's energy in that band. This tracks rhythm and tone well; it is not a note-for-note transcription and it does not reproduce the exact waveform.
- Voices and samples cannot be synthesised. The followers treat them like any other sound.
- "Listening" here is measurement. A high score means the render is close in loudness, tone, rhythm and harmony by these measures. It does not replace a human listen.

## Requirements

Python 3 with `playwright` (Chromium), `numpy`, `scipy`, `librosa`, `soundfile`, `pyloudnorm`, `matplotlib`, and `demucs` for the stems.

## Native renders and the song map (task RMK, 19 December 2026)

The native app (421Thalamus) sounds a little different from the web engine, so a remake is now scored on native renders.

| File | What it does |
|---|---|
| `native.py` | `NativeLab`: the bridge client inside the real desktop app (Electron + `desktop/`) with 421Thalamus attached. `render_native(b0, b1, only=, tracks=)` renders offline through the engine's export (`AudioLab.renderNative` in index.html, block `tools/edits/rmk/`). `render()` (web) still works for a quick look. |
| `songmap.py` | Listens to a song: whole-BPM grid from the kick, the asked bars cut out, Demucs 6 stems, levels per bar, kick/clap/hat per 16th, bass notes, one note per 16th for the melodic stems, key. Writes `songmap.json` (about 40 s for 48 bars on 4 cloud cores). |
| `examples/fractals_drop/remake.py` | The first remake on this path: the Fractals drop (bars 145-192). Fits kick and bass on small grids of native renders, picks each part's octave, mixes by band energy, matches loudness, scores per 8 bars, writes the `.421`, `remake.wav`, `ab.wav` (original, 1 s, remake) and `report.json`. |

Set up in the cloud (Linux, about 5 minutes):
```
cmake -S native -B /tmp/nb -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C /tmp/nb alengine
mkdir -p /tmp/el && (cd /tmp/el && npm i electron@45 && node node_modules/electron/install.js)
(cd desktop && npm ci --ignore-scripts)
pip install numpy scipy soundfile librosa pyloudnorm playwright torch torchaudio demucs
python3 tools/remake/songmap.py song.flac /tmp/map --from-bar 145 --bars 48
xvfb-run -a python3 tools/remake/examples/fractals_drop/remake.py /tmp/map /tmp/map/out
```
Demucs downloads its weights from Hugging Face; in the cloud set `HF_HUB_DISABLE_XET=1` (songmap.py does). The Linux engine is
the same C++ as the Mac app; confirm a finished remake once with an export on the Mac.

## Method 2 and the listener score (task RMK2, 19 December 2026)

Read `docs/remake/method.md` before a remake. It says why the first native remake failed, what to measure, and the
steps with a gate after each one.

| File | What it does |
|---|---|
| `listen.py` | The listener score: bass note, kick and bass movement, the pattern of every bar, the right notes at the right time, tone against noise, sections, tone, dynamics. `listen(ref, mix, sr, bpm)` returns the score, the eight answers and `fails` in words. `python3 listen.py song_cut.wav --bpm 145` scores damaged copies of the song against itself; run it once per song. Use this, not `measure.compare`, to judge a remake. |
| `loopsplit.py` | `loop_split(x, sr, bpm)`: the repeating loop and everything that does not repeat, without stems, with sameness and rest level per bar. |
| `songmap.py` `kick_start` | Moves the grid to the kick's first sample (the sub band alone was 45 ms late on Fractals). |

## Remake 2 of the Fractals drop (task RMK3)

`examples/fractals_drop/remake2.py` follows docs/remake/method.md: every sound of the one-bar loop from numbers measured
on the song's averaged beat and checked by native renders, followers for what does not repeat, the master by balance and
crest factor, scored with `listen.py` (66.7 on 19 Dec 2026). Fitted values go to OUT/fit.json, so a rerun only renders.

## Remake 4 of the Fractals drop (task RMK4): rebuilt from zero

`examples/fractals_drop/rebuild4.py "<song.flac>" OUT` takes the whole song. It finds the kick + bass loop in bars 33-38
(they play alone there), subtracts it from each bar of the drop to get everything else, and builds the drop from
that: three bass notes a beat, a saw bass with a fast closing filter, the acid line as notes on four resonant voices,
hats, clap, the break bars. Every level comes from the song. `docs/remake/fractals-drop-list.md` has the list of what
changed against remake 3 and what is still missing.
