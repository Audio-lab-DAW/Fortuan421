# Note effects before the instrument: what others have, what Fortuan has (23 Dec 2026)

Ilja asked for a button between the track and the instrument that adds "all kinds of note effects", as Bitwig has, with research
on which effects belong there. Sources: the Bitwig user guide (Note FX), Ableton Live 12's MIDI effect reference, Logic Pro's MIDI
plug-ins, Cubase's MIDI inserts.

## What the others have
| Kind | Bitwig | Ableton Live | Logic Pro | Cubase |
|---|---|---|---|---|
| Arpeggio | Arpeggiator | Arpeggiator | Arpeggiator | Arpache |
| Chords from one note | Multi-note | Chord | Chord Trigger | Chorder |
| Repeats | Note Repeats, Echo, Dribble | Note Echo | Note Repeater | MIDI Echo |
| Length | Note Length | Note Length | | |
| Hold | Latch | (in Note Length) | | |
| Strum | Strum | (in Chord) | | |
| Timing | Quantize, Humanize, Note Delay | | | Quantizer |
| Velocity | Velocity Curve | Velocity | Velocity Processor | MIDI Compressor |
| Pitch | Note Transpose, Transpose Map, Key Filter | Pitch, Scale | Transposer | Transformer |
| Chance | Randomize | Random | Randomizer | Density |
| Filter | Note Filter | | Modifier | Context Gate |
| Physics | Ricochet, Dribble | | | |
| Sequencer | Stepwise | | | StepDesigner, Beat Designer |
| Follows other tracks | Harmonize | | | |
| Tuning | Micro-pitch, Bend | | | Micro Tuner |
| Controllers | | CC Control | Modulator | Auto LFO |

## What Fortuan has
- Before 23 Dec: Chord, Arpeggiator, MIDI Toolkit (scale, transpose, range, velocity, humanize, harmony, strum of its harmonies, echo), Bouncy Notes, Sing.
- Added 23 Dec: Note Repeats (with bursts and Euclid rhythms), Strum, Latch, Note Length, Quantize (with swing), Velocity, Note Filter, Note Delay, Randomize (in the song's key).
- Own ideas, added 23 Dec: Mono (a bass line or a top line out of chords), Accent (a pulse of harder and softer notes by the place in the bar).
- Left out because Fortuan has it under another name: Echo and Humanize (MIDI Toolkit), Multi-note (Chord), Dribble and Ricochet (Bouncy Notes), Key Filter and Transpose (MIDI Toolkit).

## Part 2, 23 Dec (native/engine/core/dev_notefx3.h)
- Harmonize (nharm): every note moves to the nearest note of the chord the chord lane holds at that place (or the next one up or down), can add up to three chord notes above, and held notes move on when the chord changes. The scene builder writes the lane into the device's `hcl` ("beat,length,mask;...", fm::scene chordLane()). With the song stopped it takes the chord at the playhead. Without a chord at that place the note passes unchanged. Since 1.852 a new Harmonize gets every kind of chord the lane can hold (`"kv":1` in its values, `chordLane` in native/model/scene.h); one from an older song knew nine kinds and played the others as major, and keeps that sound.
- Step Sequencer (nseq): a held key plays a row of up to 16 steps on the song's grid; each step has a pitch counted from the key and a level, level 0 is a rest; forward, backward, to and fro or by chance; swing; can stay in a scale or the song's key.
- Bend (nbend): every note starts bent and slides to its pitch, or glides in from the note before it (a glide for any instrument), on every note or only on tied notes.
- Note LFO (nlfo): a wave that starts with the note (or runs with the song) and moves the pitch (up to two semitones each way), the mod wheel or the pressure, with a delay and a fade in.
- Tide Notes (ntide, 25 Dec 2026, dev_notefx4.h): two waters (core/water.h) play the instrument: floats on the first one trigger on the grid, the second one sets the pitch, on the notes of the song (key, chord lane, a track, held notes); keys throw stones. The melody rule is core/water_plan.h, which its picture asks too.
- Controllers from note devices: Bend and Note LFO send `NoteEvt::ctl` events (dev_midifx.h) that pass through the devices after them and reach the instrument in BusNode::noteFxRun. A value holds for one block; a device says it again each block, and the engine sets pitch, wheel or pressure back to 0 once no device does, so a device that is switched off or removed leaves nothing bent. The instrument has one pitch bend, one wheel and one pressure for all its notes: these two suit a single line, and of two devices on the same controller the later one in the chain wins. A pitch slide drawn in a clip's notes uses the same bend, so the two do not add up.

## Part 3, 25 Dec: devices that make their own notes (native/engine/core/dev_canon.h, dev_notefx5.h)
Six of the 23 creative devices Ilja picked (`/mnt/project-files/creative-devices/build-briefs.md`).
- Canon `ncan`: reads the clip itself (the scene hands it the phrases, `canonNotes` in model/scene.h), with up to four heads: own speed, direction, height, start, mirrored. Its own notes replace the clip's.
- Colony `colny`: 16 x 12 cells, Conway's Game of Life on a torus; the line that reads them plays the living ones. Life sets how often the cells live on one round, and the drawing comes back after so many rounds (Back to the drawing).
- Habit `nhab`: a ring of 2 to 16 notes. At each step the dice say if the note stays; Habit sets that chance (0 % is new every round, 100 % never changes). A pinned step (list `pins`) is never thrown again.
- Metro `nmet`: stations and lines (lists `stations`, `lines`); the time between two stations is their distance in steps (`play::ways`), and a train chooses its next line by the Changes dial.
- Fireflies `nffl`: 2 to 16 coupled clocks (Kuramoto). Together is the coupling: below about 35 % each keeps its own speed, above 85 % they stand in one rhythm.
- Answer `nans`: records a turn and plays its answer in the next (`play::compose`: rhythm and heights of the question, changed by Freedom, in the song's notes).
- All of them are the same at the same place in the song: the state at a bar is worked out from the seed and the song position, never from what ran before (a bounce is the playback). `alnotefxcheck` tests that with seeks and other block sizes.
- The reckoning the pictures share with the engine is `note_play.h` (std only); the pictures are `native/app/devices/fx_pics_play.cpp` and `fx_pics_own.cpp`.
- Which notes they may use comes from the song (`songNotesFx`, `song_notes.h`): the song's key, the key and the chords, an own scale, the chord lane, a MIDI track, or any note.
- "Key and chords" (`"src":"fit"`, 25 Dec, after Ilja marked 19 of the first 79 presets as not good): a line keeps its shape in the key, lands on a note of the chord on every beat, and between the beats leaves out what stands a semitone above a chord note. The chords come from the chord lane; without one `heardChords` (model/scene.h) hears them in what the other tracks play, a triad for every two beats.
- What was wrong with the marked ones, measured from the notes they played: about half the notes on the beats were outside the chord (as chance has it), Colony in thirds ran over three octaves, long notes at 1/16 lay over each other. New presets for these devices should have no note on a beat outside the chord, a mean step below about 5 semitones, and note lengths under 60 % at 1/16. Colony's rows are now "Five notes that fit" by default, and two notes closer than three semitones never start together there.
- "Key and chords, for a bass" (`"src":"bass"`): the same, and where a bar or a chord begins it takes the chord's root. The scene says the root in bits 24 to 27 of each step of `tl` (`chordRoot`).
- Accents (`acc`, Colony and Metro, 0 by default): the first beat of the bar full, the other beats, the eighths and the sixteenths softer (`Player::felt`). Habit has its own by slot.
- Fireflies, "A beat: kick, then snare" (`"place":"back"`): the crowd's places are a drummer's beat over the round, so "Once a half note" gives kick, snare and hats; it is in time from the song's first bar on.
- Second rating (25 Dec 06:38Z): 27 of 79 not good. Kept: what plays exactly on the grid, comes back every bar or two, has one voice or a clear chord, is a straight and close copy of the melody, short answers of half a bar, bass lines. Out: mirrored or backward copies, loose crowds, several trains with changes, swing over 50 %, steps that shift against the bar (one kept, one out), answers of four bars or full freedom. Measured by their notes the marked ones were not further from the chords than the kept ones, so the chords alone do not make it good.
- Third rating (25 Dec 06:55Z): of 25 new presets made that way 23 passed. Marked: a second bar that differs from the first, answers at the same height as the question (an octave away passed), Fireflies in "Each its own place" where kick and snare fall together. Fireflies can also blink once a bar, for a slow beat.
- Presets and dials: `tools/native-lab/creative_notes.py` writes them into catalog.json; run it again after a change.

## Open (not built)
- Harmonize from another track's notes (today: the chord lane only).
- Micro-pitch (a tuning per note of the scale): needs pitch per note in every instrument.
- A curve from velocity or key to a controller (the Note LFO covers the moving part).
- Layers: several note effects side by side, or a switch between them.
- The Step Sequencer's steps are dials on tabs; a row to draw in is a job for the device redesign.
