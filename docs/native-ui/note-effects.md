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

## Open (not built)
- Harmonize: notes follow the chord lane or another track's notes.
- Step sequencer as a device (Stepwise).
- Bend and Micro-pitch: need pitch per note in every instrument.
- Controller devices (an LFO or a curve on mod wheel, pressure, pitch bend).
- Layers: several note effects side by side, or a switch between them.
