# Remaking a song so it sounds like the song: method 2

Task RMK2, 19 December 2026. Written after the first native remake of the Fractals drop (PR 997) got 0 out of 10
from Ilja ("that doesn't even sound like the song"). This file is the brief for the next try: what went wrong,
measured; what the drop really is, measured; what the research says; and the method, step by step, with a gate
after each step. Everything marked [measured] was measured in this task on the files in
`/mnt/project-files/remake/`; [source] has a link; [guess] is a guess.

New tools in `tools/remake/` (all three tested on the Fractals drop):

| File | What it does |
|---|---|
| `listen.py` | The listener score. Replaces `measure.compare` as the number a remake is judged by. Names in words what is wrong. |
| `loopsplit.py` | Splits a section into its repeating loop and everything that does not repeat, without stems. |
| `songmap.py`, `kick_start` | Moves the beat grid to the kick's first sample. The old grid was 45 ms late. |

## 1. What went wrong in the first native remake

Seven causes, in the order they did damage. Each one is checked against the audio, not taken from the report.

1. **The beat grid was 45 ms late.** [measured] The grid was fitted to the rise of the sub band (35 to 90 Hz). The
   kick starts with a click and a sweep from about 390 Hz; the sub band comes up 45 ms later. 45 ms is almost half
   a 16th (103 ms), so every 16th cell of the analysis lay across two notes. All the following steps read a
   smeared picture.
2. **The bass pattern was read wrong.** [measured] The song plays **kick, gap, bass, bass** on each beat: a long kick
   (about 185 ms, nearly two 16ths) and two bass notes on the 3rd and 4th 16th. Through the shifted cells the map
   saw three bass notes per beat (559 notes instead of about 370).
3. **The bass played an octave too high, on three pitches.** [measured] The song's bass is one note, 54.4 Hz
   (A1, about 20 cents flat). The remake's bass measured 110 Hz, and its notes were MIDI 44, 45 and 63. Two
   mistakes made this: the map named the note from a long FFT, which is wrong for a bass that restarts its phase on
   every note (the spectrum then has lines at multiples of the 16th rate, 48.3 and 58.0 Hz, and none at the pitch);
   and the octave was then chosen by a "level-free mel loss", which preferred +11 semitones because that put more
   energy where the stem's overtones are.
4. **A melody was invented where the song has none.** [measured] The map wrote one "most salient pitch" into every
   16th of the stems called vocals, other and guitar: 383 + 151 + 29 notes over 34 different pitches, played by saw
   synths. In the song these stems together are 19 dB under the drums and bass. And the loudest thing in the
   "vocals" stem is not a voice or a lead: it peaks on beats 2 and 4, so it is the body of the snare that the stem
   splitter put there, plus a quiet one-note layer near 194 Hz. The remake turned a snare into 383 random notes and
   played them loud. This is the main reason it does not sound like the song.
5. **The mix was set by an equation, not by parts.** [measured] Track levels came from a least-squares fit of band
   energies. With wrong parts the fit pushed the bass to its limit (gain 3.6, clamped at 2.0) and the wrong notes
   stayed loud. The master clipper's input was then raised to +12.7 dB to reach the song's loudness.
6. **One generic saw sound for every pitched part**, and a kick fitted on a coarse grid of 108 settings against a
   band envelope, with no check of its pitch sweep. In the two-bar picture the song's kick sweep is plain to see
   on every beat; the remake's is not there
   (`/mnt/project-files/remake/research-v2/original-vs-v1-two-bars.png`).
7. **The score said 50 out of 100 and steered the choices.** See the next section. Nothing stopped the remake
   from being sent.

What worked and stays: the tempo (145.000 BPM), the stem split as an analysis aid, the native render loop
(`NativeLab.render_native`, about 0.5 s for a 16-bar track), saving the `.421`.

### Why the older remakes sounded more like music

v6 (`tools/remake/examples/fractals_v6/song.py`) was written from rules: bass fixed on the root A1, kick on every
beat, hats and claps from a fixed pattern, one melody at a time. Nothing in it could be a wrong note. From v7 on,
the layers that are timbre and not notes were rebuilt as "followers" (`examples/fractals/followers.py`): a drone
through a band-pass with a volume curve copied from the song. The first native remake dropped both ideas and
trusted a transcription of every stem. Method 2 takes the two ideas back and adds measurement where v6 guessed
(v6 also played three bass notes per beat; the song plays two).

## 2. The old score cannot hear the song

`measure.compare` adds up long-term averages: band balance, average chroma, loudness, width, one mel distance and
one onset correlation. I scored damaged copies of the original drop against the original. [measured]

| What was scored against the original drop | Old score | Listener score (new) |
|---|---|---|
| The first native remake (0/10 from Ilja) | 50 to 57 | 4 |
| Noise with the song's spectrum and loudness curve | 52 | 9 |
| The song 1 semitone up | 67 | 36 |
| The song 3 semitones up | 66 | 6 |
| The song with its bass stem removed | 86 | 68 * |
| The song with everything under 180 Hz removed | not run | 8 |
| Only the song's drum and bass stems | 77 | 80 |
| The song in mono | 89 | 99 |

(* the stem splitter leaves part of the bass in the drum stem, so "bass stem removed" still has low end.)

The old score gave pure noise 52 and the remake 50. Average chroma was 0.99 for noise and 0.95 for the song three
semitones up. It is of no use as a judge and must not be used to choose octaves, notes or levels.

One row matters for the method: **only the drum and bass stems score 80**. In this drop the kick, the bass and the
drums are 95 % of the energy. A remake with only those, done right, is most of the way there. Everything else is
detail on top, and a wrong detail costs more than a missing one.

### The listener score (`tools/remake/listen.py`)

It asks what a listener would ask, each question in time on the beat grid, each answer 0 to 1:

| Answer | Question | How |
|---|---|---|
| `bass_note` | Is the bass on the right note? | pitch inside each 16th (autocorrelation under 300 Hz, shortest period), in semitones |
| `low_groove` | Do kick and bass move like the song's? | 35-150 Hz and 150-300 Hz envelopes, 32 points per beat |
| `pattern` | Is every bar's pattern right? | log-mel per bar, 48 bands by 64 steps, each band against itself |
| `pitch_time` | Are the right notes on at the right time? | chroma per 16th, compared step by step (not averaged over the song) |
| `texture` | Tone against noise in each range | harmonic against percussive energy per band; catches synth notes where the song has drums |
| `sections` | Do breaks and entries come when they do? | band level per bar, over the bars |
| `tone` | Long-term tonal balance | nine bands |
| `dynamics` | Is the master squashed? | crest factor |

The total is the weighted geometric mean times 100, so one answer near zero pulls it down whatever the rest does.
`L["fails"]` lists every answer under 0.5 as a sentence, and `L["detail"]["late_ms"]` says how many ms the low, mid
and high ranges are off the song's grid. `python3 listen.py ref.wav --bpm 145` runs the damaged-copy test on any
new song; do that once per song before trusting the number.

Limits, said plainly: it is a set of measurements, not ears. It was tuned on one drop. Hard clipping only costs it
13 points (the `dynamics` sentence still fires). It needs both files cut on the same grid. A second opinion that
costs little: CLAP embeddings (`laion/clap-htsat-unfused` through `transformers`, torch from PyPI works in the
cloud). [measured] cosine similarity of 10 s windows against the song: another part of the song itself 0.92, the first
remake 0.78, shaped noise 0.47. But 3 semitones up scored 0.92 and bass removed 0.96, so CLAP hears "the same kind
of track", not notes or low end. Use it as a second gate only.

## 3. What the Fractals drop is (bars 145 to 192) [measured]

Cut on the corrected grid: first downbeat of the song at -0.0004 s, bar 145 at 238.345 s, 48 bars to 317.793 s.
Files: `/mnt/project-files/remake/research-v2/` (the drop on the corrected grid, its loop, its rest).

**It is a one-bar loop.** Every bar correlates 0.85 to 0.95 with the median bar. Bars 145 and 146 are the bare
loop (the rest is 31 dB under it). A layer of effects grows from bar 147 (-24 dB) to bar 159 (-12 dB). One-bar
breaks at bars 160, 168, 176 and 192 (the loop drops out, a fill plays). Bars 177 to 186 are almost bare again.

**Kick**, on every beat. A click at 0 ms, then a sweep, times from the kick's first sample:
6 ms 390 Hz, 10 ms 280, 14 ms 220, 19 ms 170, 25 ms 136, 33 ms 105, 43 ms 87, 55 ms 74, 69 ms 64, 85 ms 57,
94 ms 54, then 46 to 52 Hz held from 105 to 175 ms. The level stays within 3 dB for the whole 175 ms, then it is
cut and silent by 195 ms. So: a long, flat, loud kick with no decay, nearly two 16ths long, tail pitch near G1.

**Bass**, two notes per beat, on the 3rd and 4th 16th (208 ms and 311 ms after the kick starts, 1 ms
from the grid), each about 97 ms, silent about 9 ms before the next kick. One pitch for the whole drop: 54.4 Hz (53.7 to 54.9 by three methods), which is A1
about 20 cents flat [guess: the track is tuned near A = 435]. Every note restarts its phase (48 beats average to
0.96 of one beat's level). Each note opens with a short downward chirp (about 600 Hz to 80 Hz in 15 ms: a filter
or pitch envelope click), then sits. Harmonics against the fundamental: 2nd -11 dB, 3rd -23, 4th -20, 5th to 11th
-23 to -25, falling to -32 by the 16th. A plain saw would be -6, -9.5, -12: so this is nearly a sine with a low,
flat shelf of overtones, a strongly low-passed saw or a sine plus a quiet saw. Spectral centre 450 to 550 Hz in
the body, 800 to 1400 Hz in the click.

**Hats and claps** (6 to 16 kHz and 1 to 3.5 kHz, per 16th of the bar, strongest = 0 dB): open hat on every offbeat
(steps 2, 6, 10, 14: 0 dB), closed hats on the other 16ths (-4 to -8 dB), all 3 to 5 ms after their step, clap or snare on beats 2 and 4 (steps
4 and 12) with a body near 140 to 190 Hz, a small extra hit about 68 ms after beats 2 and 4.

**Everything else** is 12 dB or more under the loop: effects, sweeps, a quiet gated one-note layer near 194 Hz
(G3, 20 cents flat) from bar 148, rising runs in bars 189 to 190 (a pitch glide, not notes). No melody with
several notes was found that holds for more than a bar. [measured with pyin; look at the pictures before
believing any note here.]

**Master**: -5.3 LUFS, crest 6.8 dB, side 11.6 dB under mid. Lows are mono.

## 4. What the research says

- **Sound matching: no loss is best for every sound; pick the loss by what the sound does.** A 2025 study compared
  spectrogram losses, scattering (JTFS) and an envelope loss with dynamic time warping on four synth types: the
  envelope loss won for sounds whose character is their loudness movement, a scale-invariant spectrogram loss for
  a filtered-noise synth, scattering only for an additive synth. They still recommend listening tests.
  [source](https://arxiv.org/html/2506.22628v2) For us: fit a kick on its pitch curve and envelope, a bass on its
  envelope and harmonic levels, and only then on a spectrogram. Never set pitch with a spectrogram loss.
- **Search: CMA-ES, few parameters, start from measured values.** A 2026 system that recovers synth settings from
  recordings found CMA-ES better than gradient descent, more parameters not better, and a start from spectral
  analysis faster than a random start. [source](https://arxiv.org/abs/2603.15905) `pip install cma` works in the
  cloud; a native 4-bar solo render is well under a second, so 300 tries cost a few minutes.
- **Repeating structure separates loop from foreground.** REPET takes the median of a spectrogram over the repeat
  period; what repeats is the background, the rest the foreground.
  [source](https://users.cs.northwestern.edu/~zra446/repet.html) `loopsplit.py` does this with the period given by
  the grid. [measured] its loop matches the stem splitter's drums + bass with correlation 0.98, with no model.
- **Transcription models.** MuScriptor (Kyutai, 2026; code and weights at github.com/muscriptor/muscriptor, 60 M to
  1.3 B parameters) is the strongest open multi-instrument model; its paper does not test synth music and it
  cannot write two overlapping notes of one pitch. [source](https://huggingface.co/papers/2607.08168) For one-voice
  lines a pitch tracker is enough and far more reliable: pyin (in librosa), PESTO (`pip install pesto-pitch`,
  [source](https://arxiv.org/abs/2508.01488)) or SwiftF0 ([source](https://arxiv.org/html/2508.18440v1)).
  basic-pitch does not install in the cloud. Whatever the model: a transcription is a claim, to be checked by
  playing it back (step 6 below).
- **Similarity embeddings.** MuQ-MuLan and CLAP agree with people on "which of these two is closer" about 72 % of
  the time on full mixes [source](https://arxiv.org/html/2601.19109v1); see section 2 for what CLAP misses here.
- **How psytrance kick and bass are made** (producers' forum): a saw through a 12 or 24 dB low-pass with almost
  no resonance, minimal attack, no sustain, the lower layer filtered until it is nearly a sine; the starting phase
  changes the sound, so phase is locked; the bass tail and the kick tail are lined up by hand; plug-in delay is
  checked because a few ms matter. [source](https://psynews.org/forums/topic/72935-the-ins-and-outs-of-psytrance-bassline)
  This matches what was measured in section 3.

## 5. Method 2, step by step

Rules for the whole job:

- **Loop first.** Build one bar. Do not start the next layer before the gate of the current one is passed.
- **When in doubt, leave it out.** A layer goes in only when it passes the test in step 6. Missing detail costs a
  few points; a wrong loud part costs the whole remake.
- **Pitch and timing are measured, never searched.** A search may tune tone and envelope. It may not choose an
  octave, a note or a step.
- **Look before sending.** Make the two-bar picture (original above, remake below, as in `research-v2/`) for each
  section and read it. A missing kick sweep or a stack of harmonic lines that the song does not have is visible
  at once.
- **Do not send a remake under 70 on the listener score**, and send the list of `fails` with it.

Step 1. **Grid.** `songmap.py` now moves the grid to the kick's first sample (`kick_start`). Check it: average 48
beats sample by sample and print the level per ms; the kick's click must sit at 0 ms, with a quiet gap just
before. Gate: within 2 ms.

Step 2. **Loop and rest.** `loop_split(cut, sr, bpm)` gives the loop audio, the rest audio, `sameness` per bar and
`rest_db` per bar. Sections come from these two lists: a bar with `rest_db` above -4 is a break or fill; a run of
bars where the rest rises is a build. Try `bars_per_loop` 1, 2 and 4 and keep the shortest that does not lose
sameness. Stems (Demucs) stay an aid for looking inside the loop; never trust a stem's name (the snare was in
"vocals").

Step 3. **One-shot targets.** Average the loop's beats sample by sample to get one clean kick and one clean pair of
bass notes (they repeat exactly, everything else averages out). From them read, with times in ms, not 16ths:
kick pitch curve (zero crossings), kick level curve, kick length; bass pitch inside a note (zero crossings or
`listen.bass_f0`), bass note starts and length, harmonic levels, level curve. For hats and claps: the band
envelope averaged over the bars at 1 ms, peaks listed in ms, then snapped to the nearest 16th or 32nd with the
remainder printed. Gate: every event's remainder under 8 ms, or it is placed off the grid on purpose.

Step 4. **Kick.** Kick designer, solo native render of 4 beats, compared with the kick target. Loss = pitch curve
error (in semitones, at the times of section 3) + level curve error (dB) first; when both are close, add the
spectrum. Start from the measured values (start pitch, sweep time, tail pitch, length, flat level), search at most
8 settings with CMA-ES or `fit.fit_params`. Gate: pitch curve within 1 semitone at every listed time, length
within 10 ms, tail level within 2 dB.

Step 5. **Bass.** Notes exactly as measured (two per beat, their starts in ms turned into steps, length 97 ms), pitch
set by the note number plus fine tune to hit 54.4 Hz; check with `bass_f0` on the solo render, gate 10 cents.
Then fit the tone: cutoff, filter envelope amount and decay, resonance, sub level, against harmonic levels and
the level curve of the target. Make sure the oscillator restarts on each note. Then render kick and bass together
and score against the loop's low end: gate `low_groove` 0.85 and `bass_note` 1.0.

Step 6. **Hats, claps, then the rest, one layer at a time.** Hats and claps from the measured events. For anything
in the rest: first decide what it is.
- It is **notes** only if a pitch tracker is voiced for more than half of its time, the pitch holds for a 16th or
  longer, and the same notes come back in other bars. Then write the repeating riff (the median over its
  repeats), not every bar on its own. Check by playing the notes with a plain sine and scoring `pitch_time` against
  that layer of the song: gate 0.6. Below that, it is not notes.
- Otherwise it is **texture**: rebuild it as a follower (noise or a drone through a band-pass, volume and filter
  curves copied from the song's band energy), or leave it out.
- Its level is copied from `rest_db` per band and bar. It may never be louder than the song's rest in that bar.
After each added layer, score the mix. Keep the layer only if the listener score does not drop.

Step 7. **Sections.** Breaks, fills and entries from step 2: the bars where the loop drops, where the kick stops,
where the rest comes in. Gate: `sections` 0.8.

Step 8. **Mix and master.** Levels come from the parts: kick and bass against the loop's low band per step, hats and
claps against their bands, the rest from `rest_db`. `fit.automix` may trim by at most 3 dB afterwards. Master: match
the crest factor within 1.5 dB with a limiter doing at most 3 dB; do not chase loudness with a clipper. If the
remake ends up quieter than the song, turn the song down in the A/B file. A level-matched A/B is the fair one.

Step 9. **Timing check on the render.** `L["detail"]["late_ms"]` for low, mid and high must be within 5 ms. In the
first remake the highs were 52 ms off (45 ms grid plus 8 to 13 ms of slow attack in the hat and clap presets).
If one track is late by its effects, nudge it.

Step 10. **Judge.** `listen()` on the whole section and per 8 bars; the two-bar pictures; CLAP above 0.88 as the
second opinion [guess for the limit: the song against itself is 0.92, the first remake 0.78]. Report the score, the eight answers, the `fails` and what was left out on purpose.

## 6. The Fractals drop, next try: order of work

1. Cut the drop with the corrected grid (or take `research-v2/drop on corrected grid (bars 145-192).flac`).
2. Kick from section 3's numbers, gate of step 4.
3. Bass: A1, fine tune to 54.4 Hz, two notes per beat on steps 2 and 3 of each beat, gate of step 5.
4. Hats and clap from section 3, then score the bare loop against bars 145 to 146: aim for 80.
5. Breaks at bars 160, 168, 176, 192.
6. Only then the rest: the effect layer as followers at its measured level, the quiet G3 layer if it passes the
   notes test. No saw melodies.
7. Master by crest factor, A/B level-matched, send with score and fails.

Expected: the bare loop done right should score about what the song's own drum and bass stems score (80), and
should already be recognisable as the song. That is the first thing to send if time is short.

## 7. What this does not solve

- Sounds whose character is a complex moving timbre (most psytrance leads and effects) are still approximated.
- Voices cannot be synthesised.
- The listener score is tuned on one drop; run its damaged-copy test on every new song.
- The Linux engine equals the Mac engine in code; confirm one finished remake with a Mac export.
