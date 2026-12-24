# Keystone: the key-aware spectral reverb (task KST, 19 December 2026)

Ilja (19 Dec): "start all 3 of them and also make the later stages for the same device". Item 3 of the heavy devices list
(research doc docs/research-new-devices-2026-12.md, section 3.4). Type id `kstone`, effect, group Delay & space.
All stages of the research design are built in this one task, so 421Thalamus changes once (alengine 1.62).

## What it does
A big reverb whose tail keeps only the notes that fit the song, so huge tails never clash with the next chord.

```
 in --> pre-delay (glides) --> early taps (8, unmasked, no latency) ------------------------------------+--> wet
                           \-> low cut --> 4 diffusers --> 8-line FDN (Hadamard, damped, RT60 = Decay)  |
                                ^                                 |                                     |
                                |  octave-up kept notes (Shimmer)  v                                     |
                                +---------------------------  STFT 4096, 4x overlap  -------------------+
                                                              KEY MASK, FREEZE
 wet: Duck under the dry sound, soft limit;  out = dry + Mix x (wet - dry)
```

| Stage | Built | What |
|---|---|---|
| 1 | yes | Reverb (Size, Decay 0.3-60 s, Pre-delay 0-250 ms, Damping, Low cut, Early) + key mask from the **song key** or an **own scale** (root + 15 scales/chords), Strength, Width |
| 2 | yes | **Chord lane** and **MIDI track** as key source: the page turns them into a [beat, 12-bit mask] timeline, the processor looks it up at the song's beat; **Hold notes** keeps the last chord in gaps (stopped: last chord or the song key) |
| 3 | yes | **Listen**: the processor learns the pitch classes it hears (about 2.5 s memory) and keeps the strongest; Hold notes stops listening |
| 4 | yes | **Freeze** (holds the spectrum heard when pressed, phases turning; a new chord recolours it; pressed in silence it holds the first sound), **Shimmer** (kept notes an octave up, fed back into the tail), **Duck** |

## The mask
Per FFT bin: the nearest semitone and the one on the other side, with the distance in cents. A bin is kept when it lies within
Width cents of an allowed pitch class (never less than one bin), fading out over another half Width (at least 15 cents); the
rest is turned down by Strength. Where a semitone is narrower than two bins (below about 200 Hz at 48 kHz) the mask fades out
so bass notes are not torn apart. Gains glide per hop (about 50 ms), so a chord change crossfades.

## Latency
The dry sound and the early reflections have none. The masked tail is one FFT frame late (4096 frames, 85 ms at 48 kHz, 8192
above 60 kHz): it acts as part of the pre-delay. Nothing is reported to delay compensation.

## Files
- Page: block `task KST` after `end task GDB` in index.html; source tools/edits/kst/kst_core.js (DSP) + kst_ui.js (worklet,
  node, page-side key/timeline, picture, device, tabs, 421Thalamus feed); re-insert with `python3 tools/edits/kst/kst_insert.py`
  (idempotent; on a rebase take main's index.html and run it again).
- Engine: native/engine/core/dev_kstone.h (registered in devices.cpp), the same code line for line. Defaults in fx_defaults.h.
- Checks: tools/native-lab/kst_check.py (in ci_local; web = 421Thalamus sample for sample on 6 settings, mask, chord timeline,
  Listen, Freeze, Shimmer bound, Mix 0, sleep); UI test tools/ui-tests/taskKST.py.
- Hooks: `KST_HOOKS` (core, derive, timeline, key, stat). Off switch for the dust in the picture: `UI.kstDust=false`.

## Settings the processor reads
Knobs `size decay pdly damp lo early strength width shimmer duck mix`, `src` (song, scale, chords, track, learn), `hold`, `freeze`,
plus from the page: `kp` (12-bit key mask), `tl` (flat [beat, mask, ...], at most 1024 pairs). The web worklet also gets `at`,
`on`, `bpm` (the song's beat = (currentTime - at) x bpm / 60); 421Thalamus uses beat0 + currentFrame and rolling().
Note: the pre-delay knob is `pdly` because `pre` is the preset slot of every device.

## In Fortuan Native
The scene builder works out `kp` and `tl` on every load (`keystoneKey` in native/model/scene.h; until 24 Dec 2026 nothing did, and
every Keystone kept the notes of C major, the engine's value without `kp`):
- Song key: `S.prKey` (root, scale); every note while the song has none. Own scale: `root` and `scale`. Chord lane: `S.chords`, every
  chord kind the lane can hold, a gap is a step to 0. MIDI track: the notes of track `srcT` as they sound, without muted notes and
  clips and what a clip cuts off; the track itself may be muted.
- `kv`: 1 marks a Keystone made since then. One without it (an older song) gets no key and sounds as before; the panel shows it as
  Own scale, C, Major, which is what it plays, and writes `kv` with the first change (devices/song_link.cpp).
- A new key in the note editor, an edit of the chord lane or of the notes loads the scene again (`usesProjectKey` in core/app_core.cpp).
- The picture (devices/fx_pics.cpp) shows the kept notes under the room; a click on one makes an own scale from there.

## Cost (cloud runner, 48 kHz)
0.8 % of one core while playing, 0.02 % idle (api_fx_idle_cost); the tail sleeps to exact zeros after it ends. No loop, timer,
canvas or light of its own: the ring is drawn by the shared device display loop from the reports (one per hop, about 47 a second).

## Not done / later
- The web engine follows the song's tempo, not a tempo map (421Thalamus follows the map).
- Not heard on a real Mac or Windows yet; needs the native build after the merge.
