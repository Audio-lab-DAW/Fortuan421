# Sing: plan (task SNG, 16 December 2026)

Ilja (15 Dec, 23:47 Brussels): use what Cortex taught us for (1) the piano roll's Sing to notes, which does not work great, and
(2) a new **Sing device**: put it on a track, choose an instrument inside it, and play that instrument live with your voice at
the lowest latency possible.

## What is reused from Cortex
- **The Live pitch tracker** (docs/cortex-dsp.md 2.1, native/instruments/cortex_feat.h): 16 kHz resampler, NSDF/MPM with a window of
  two of the note's own periods, octave guard. Measured on sung voice: 96.5 % of frames within 50 cents, delay = 2 periods + one
  4 ms frame (9 ms at 400 Hz, 14 at 200, 29 at 80). Ported to JS as `sngCore` (same numbers; the page, the worklet and the tests
  share one function).
- **The engine's audio-in path** (alengine 1.51): instruments that listen get the monitored input through `input()` right before
  their block (bus_graph.h renderNode). The Sing device sits on that same spot; no new input path.
- **The Studio idea** (look-ahead decoding): a finished take is decoded again with a Viterbi path over silence and notes, with the
  singer's own tuning taken out; that is what gets written.

## Measured (tools/sing/sing_eval.js; synthetic sung melodies with vibrato, scoops, legato, a sharp singer, noise; real NSynth
## acoustic vocal notes strung into melodies)

| | Notes right (F) | Delay to the right note |
|---|---|---|
| Old Sing to notes (YIN, 25 ms window) | 88 % synthetic, 76 % real voices | 60 ms / 52 ms |
| New, live | 96 % / 96 % | 28 ms / 24 ms |
| New, after the take (what is written) | 97 % / 97 % | (written in place) |

Old failures: scoops into a note wrote the wrong note, vibrato split notes, octave slips; the fixed 25 ms YIN window made it late.

## Latency budget of the Sing device (desktop app, 48 kHz, buffer 128)
| Part | ms |
|---|---|
| input + output buffers | about 5.3 (2 x 2.7) plus the interface's own |
| resampler to 16 kHz | 0.35 |
| tracker: two periods of the note | 10 at 200 Hz (5 at 400, 25 at 80) |
| waiting for the 4 ms frame | 0 to 4 |
| note start check (Fast: 2 frames; Instant: 0, the pitch is corrected by a slide) | 0 to 8 |
| **total at 200 Hz** | **about 16 to 28** |

The web preview runs the same tracker in a worklet, but its notes go through the page (postMessage) and the browser's output
latency, so it is a preview (about 40 to 70 ms), not the live instrument.

## Stages
1. **SNG1 (page only, no engine change):** Sing to notes runs on the new tracker and note finder, the take is decoded again when
   Record stops. `UI.sngOld=true` brings back the old path. Tests: tools/sing/sing_eval.js, tools/ui-tests/taskSNG1.py, and the
   old taskFT_F41.py still passes.
2. **SNG2 (page):** the Sing device. A front device on an instrument track (`t.sing`), shown with the track's instrument inside its
   frame ("Instrument: Change…" opens the browser). Knobs: Response (Instant / Fast / Steady), Glide (how much the sound follows
   the exact sung pitch, 0 = clean steps), Stay in key, Octave, Gate, Loudness to velocity. Web: the worklet + note finder play the
   track's instrument (`voiceOn`), like Sing to notes' Listen. Built on the device kit and the frame batch, no own loop or canvas.
   **Done (PR after 829, v1.606):** `ND('sing')` in the MIDI group (tools/edits/sng2/), Listen / Instrument... buttons, Response
   Instant / Fast / Steady, Glide (pitch bend in 421Thalamus), Octave, Gate, Loudness to velocity, Release, Stay in key, Voice range;
   armed + Record writes the notes into the take (REC.notes); test tools/ui-tests/taskSNG2.py (11/11). Note: the device row draws
   MIDI devices after the instrument (as Chord and Arpeggiator), so Sing shows "Plays <instrument>" in its display.
3. **SNG3 (engine, one native build):** `native/instruments/sing_front.h`: the tracker of cortex_feat.h + the same note finder in
   C++; the bus graph feeds the monitored input to the track's Sing front before its instrument's block, and the front calls
   noteOn / noteOff / control(4, slide in semitones) on the instrument (built-ins and VST3 alike, pitch bend for plug-ins). caps
   answers `sing:true`; the page then stops its own tracker for that track. Check tool: cortex-style `sing_check` against the JS
   reference frames.
   **Done (alengine 1.54, page v1.609, needs the next native build):** `native/instruments/sing_front.h` (named `sing_front.h`,
   the tracker of sngCore ported line for line on Cortex's Resampler16, so the engine and the page find the same notes),
   `midi::Sing` in dev_midi.h (device 'sing'), `BusNode::singRun` in bus_graph.h before the instrument renders (notes through
   nOn / nOff, so Chord follows; Glide as control 4, pitch bend for plug-ins that do not take it), caps `sing`. Page block
   tools/edits/sng3/ (after task NP 13): a Listening Sing's track asks for mode In; while the engine hears it the page plays no
   notes or bends but still finds notes for the display and the take; Stay in key sends `km` / `kr`. Checks: sing_check (4 voices,
   page vs engine: every frame and every note identical, Glide identical; 0.75 % of a cloud core while listening, low notes on),
   tools/native-lab/sng3_sing_check.py (9/9: caps, silent before, A3 sung = A3 played, Octave +1, off = silent, monitoring off
   ends the note), tools/ui-tests/taskSNG3.py (17/17). Voice to sound in the engine: input + output buffers (the monitor list's
   latency, about 13 ms at 128) + two periods + 2 frames, about 25 ms at 200 Hz with Fast, about 21 with Instant.

## Later stages (Ilja, 19 Dec 2026: "make the later stages for the same device")
4. **SNG4 (page): the device standard and a clearer picture.** Parameters right in the shared panel of the physical devices
   (`PHY.reg.sing`, phyArrange: the Sing column with Listen, Instrument..., Response and Glide; Pitch: Octave, Stay in key, Voice;
   Feel: Gate, Release, Loudness to velocity), presets at the top left (FXPRE: Clean lead, Expressive lead, Bass from your voice,
   Whistle, Hummed pad), Glide is the main dial (DBX.T). Done: PR 988, v1.746, test taskSNG4.py. Picture: the voice's level with the gate line, the key's rows, the sung
   pitch and the note played, the sung note with its cents, a resting picture when not listening. `UI.sg4Old=true` = old picture.
5. **SNG5 (page + engine): harmony voices.** Harmony Off / Third above / Third and fifth / Third below / Octave below / Chord lane
   (the next two chord tones above the sung note, from S.chords at the song position; no chord: third and fifth), Harmony level.
   Thirds and fifths step through the project key (no key: a major third and a fifth). The page plays them with the note and writes
   them into the take; 421Thalamus plays them itself from alengine 1.64 (`singh` in caps; the page sends km / kr, `hc` the chord at
   the playhead and `hcl` the chord lane). One rule, `sg5Harm` in the page and `Sing::harmony` in dev_midi.h. Page done: PR 989,
   v1.747, test taskSNG5.py.
6. **SNG6 (page): Drums mode.** Mode Melody / Drums: in Drums, beatbox sounds play the track's drum pads (General MIDI kick 36,
   rim 37, snare 38, clap 39, closed hat 42, tom 45, open hat 46) instead of pitched notes. The hits come from Mouth Kit's hit finder
   (worklet 'al-vxk') on the same microphone, sorted by Mouth Kit's vote (vxkClass) over the sounds taught in Mouth Kit or its
   built-in examples; armed + Record writes them into the take. 421Thalamus is not asked to hear the voice in Drums (alengine 1.64
   also keeps its front silent there); the page plays the hits through voiceOn. Done: PR 991, v1.749, test taskSNG6.py.
7. **SNG7 (page): Push.** While Sing listens on a track the Push plays, the Push 1 display's 4th line ends with what Sing plays
   (its last box: "Sing D#4 +2" with the number of harmony voices, "Sing Kick" in Drums), and in Note mode the pads of the notes
   Sing plays (the note and its harmony) light like held pads. Painted on note and hit events only. Done: v1.750, test taskSNG7.py.
8. **Engine part of stages 5 and 6 (alengine, one native build):** `Sing::harmony` in dev_midi.h, harmony notes in BusNode::singRun,
   caps `singh`, silent front in Drums: alengine 1.64, merged after the native build that carried alengine 1.63 (Lattice),
   so only one engine change rides on each build. Check tools/native-lab/sng8_sing_harmony_check.py. Before it the page plays
   the harmony as live notes into 421Thalamus.

## Decision for Ilja
- **How the instrument sits "inside" Sing.** Recommended (building this now): Sing is a front device and the track's own
  instrument plays inside it, so every instrument works (built-in, Cortex, VST3), presets and saving stay as they are. The other
  way, Sing as an instrument that hosts a second instrument, would need every instrument path (save, presets, browser, engine) to
  learn about a nested instrument.
