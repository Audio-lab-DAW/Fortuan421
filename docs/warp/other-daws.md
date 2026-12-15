# How other DAWs warp, and what Fortuan took from it (task WFX stage 8, 15 Dec 2026)

Ilja, 15 Dec 20:42: "do some research on also other DAWs, how they do it and how the algorithm is, and improve the warp algorithm."
Free, open-source-compatible code only (no élastique, no Rubber Band R3: GPL/paid). Earlier engine research: docs in memory stretch-engine.md.

| DAW | Modes | How it works (as far as published) | Fortuan today |
|---|---|---|---|
| Ableton Live | Beats, Tones, Texture, Re-Pitch, Complex, Complex Pro | Beats: cut at transients, each piece plays at its own speed, Preserve / Transient loop (Off, Forward, Back-and-forth) / Transient envelope. Tones: granular, grain size follows how clear the pitch is. Texture: granular with Flux (random). Complex / Pro: spectral, Formants and Envelope | Beats with all three settings, Texture with Flux, Re-Pitch, Complex (Signalsmith) Light / Normal / High; **Tones added now** |
| Logic Pro Flex Time | Slicing, Rhythmic, Monophonic, Polyphonic, Speed, Tempophone | Slicing: no stretch, slices moved (Decay, Slice length gate). Rhythmic: loops the end of each slice (for riffs, loops). Monophonic: pitch-synchronous, Percussive option keeps attacks. Polyphonic: phase vocoder, Complex option. Speed: varispeed. Tempophone: granular tape-machine effect | Slicing = Beats with Transient loop Off; Rhythmic = Beats Forward; Monophonic = **Tones**; Polyphonic = Complex; Speed = Re-Pitch; Percussive = Complex High (attacks kept) |
| Cubase / Nuendo AudioWarp | élastique Pro, Pro Formant, Efficient, Tape; Time / Pitch priority; MPEX (older) | zplane élastique (closed, licensed). Tape = varispeed | Complex (Signalsmith, free) fills the élastique role; Signalsmith 1.3 also has formant keep, already used by clip Transpose/Formant |
| Bitwig | Stretch, Stretch HD, Repitch, Raw, Slices, Cycles | Stretch / HD: own spectral and granular stretchers; Slices: Beats-like; Cycles: loop-based for tonal one-shots | covered by Complex, Beats, Re-Pitch |
| Reaper | élastique 3 (Pro / Efficient / Soloist), Rubber Band, SoundTouch, Simple windowed | per item; stretch markers with a fade size; Simple windowed = WSOLA with a window setting | Smooth = our WSOLA (grain size setting since v1.573) |
| FL Studio | Resample, E3 Generic, E3 Mono, Auto, Slice stretch, Slice map | élastique 3 and slicing | Re-Pitch, Complex, Beats |

## What was missing, and what was built

- **Tones** (Ableton Tones, Logic Monophonic, élastique Soloist): for voices, bass and solo instruments. Built as a pitch-synchronous WSOLA: the clip's pitch period is measured once (autocorrelation, median over up to 160 frames), the grain is about 4 periods (at least 25 ms, Small / Normal / Large scale it) and the overlap search covers one full period, so every grain joins on the same point of the wave.
- Measured (harmonic tone, energy off the harmonics, lower is cleaner; 0.8x / 1.25x speed):

| Pitch | Smooth | Tones | Complex |
|---|---|---|---|
| 55 Hz bass | -0.1 / -0.4 dB (smeared) | **-42.7 / -41.1 dB** | -20.8 / -42.3 dB |
| 110 Hz | -31.6 / -28.8 | **-36.8 / -34.9** | -56 / -61 |
| 220 Hz | -18.5 / -18.1 | **-20.9 / -28.4** | |
| 330 Hz | -17.0 / -15.8 | -16.2 / -15.2 | |

  Why Smooth fails on bass: its overlap search is a quarter grain (about 6 ms), shorter than one period of a 55 Hz note (18 ms), so the grains cannot line up. Smooth is left as it is (old songs keep their sound); Tones is the mode for pitched solo material. Cost: about Smooth's (render once, nothing while playing).
- Not taken: Tempophone (effect, not a warp mode), Bitwig Cycles, Time/Pitch priority (élastique-specific). Candidates for later: "Slice length" gate % on Beats (Logic), stretch-marker fade size (Reaper), Auto picking Tones for a monophonic pitched clip.

Sources: Ableton manual "Audio Clips, Tempo, and Warping"; Apple Logic Pro "Flex Time algorithms and parameters"; Sound On Sound "Flex Education"; Steinberg help "élastique"; Signalsmith Stretch 1.3.2 header (formant API).
