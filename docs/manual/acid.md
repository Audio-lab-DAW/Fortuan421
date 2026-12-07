# Acid: a plain-language guide

**Acid** is Fortuan 4:2:1's classic 303-style monophonic acid synth — built for squelchy, resonant bass lines, twisting psytrance riffs, and screaming techno leads. It pairs a single bold oscillator (plus an optional octave-down sub) with a 2×-oversampled **diode-style ladder filter**, **drive inside the filter loop**, and authentic **accent** and **slide** behaviour: loud notes push the filter wider and stack extra brightness when several accents hit in a row, while overlapping notes glide smoothly in pitch without restarting the attack. It runs in both 421Thalamus and the web engine, and sits in the **Bass & acid** group of the Instrument Browser.

(Source of every name, range, and default below: the Acid engine, display, presets, and panel in `index.html` and the native implementation in `native/instruments/acid.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset** from the title bar (**31 built-in presets** across 7 groups: Init, Classic, Techno, Psytrance, Bass, Lead, and FX). Adding Acid loads **Psy twister** by default; switch to **Init (classic acid)** for a clean starting point.
2. **Watch the live filter picture** on the left: the orange curve shows the low-pass filter shape from low bass to treble (with subtle guide lines at **100 Hz**, **1 kHz**, and **10 kHz**) and leaps upward on every note before falling back toward **Cutoff**.
3. **Choose the wave** underneath the picture: **Saw** for classic cutting, buzzy acid, or **Square** for a hollower, rubbery bounce.
4. **Write slides and accents in your clip**:
   - **Accent:** set a note's velocity **above 88 %** (shown on the panel as *"Velocity above 90% = accent"*). Accented notes play louder, ring slightly harder, open the filter wider, and charge an internal accent sweep so consecutive accents climb brighter.
   - **Slide:** make a note overlap the start of the next note (or end within **12 ms** of it) to glide smoothly from pitch to pitch without re-triggering the volume attack.
   - **Fastest way:** turn the clip into a **Step sequencer clip** — on an Acid track, accented steps automatically cross Acid's accent line, plain steps stay below it, and slide steps overlap the next note automatically.
5. **Sweep Cutoff, Reso, and Drive live**: **Cutoff**, **Reso**, **Drive**, and **Level** glide smoothly on sounding notes without clicks, so they are ideal for live twisting and automation lanes.

Tip: classic acid bass lines live around **C1 to C3** (`33` to `131 Hz`); move up to **C3 to C5** with a little **Tracking** for whistling acid leads.

## What each control does, in sound terms

### Waveform selector (under the filter picture)
- **Saw** *(default)*: bright, sawtooth wave packed with all harmonics — the classic biting acid sound that cuts through dense mixes.
- **Square**: hollow, woodier wave with a rubbery bounce — great for classic Chicago acid house, minimal ticks, and dark psy lines.
- *(Note: three built-in presets — **Soft acid**, **Round triangle acid**, and **Whistling acid lead** — load a smoother **Triangle** wave, which both engines play; clicking **Saw** or **Square** switches away from Triangle until you reload one of those presets.)*

### Filter and accent knobs
- **Cutoff** (`60 to 8000 Hz`, default `380 Hz`; *Psy twister* loads at `450 Hz`): where the low-pass filter rests once the note's envelope has closed. Lower values (`150–400 Hz`) keep the line dark and bubbling; raising **Cutoff** over 8 or 16 bars is the classic acid build-up. Glides smoothly while notes sound.
- **Reso** (`0 to 30`, default `18`; *Psy twister* `21`): boosts frequencies right at the cutoff point to create the signature liquid squelch. `6–14` gives warm resonant bass; `18–24` gives classic acid bite; `25–30` sings and whistles sharply. Glides smoothly while notes sound.
- **Env mod** (`0 to 100 %`, default `70 %`; *Psy twister* `78 %`): how far the filter sweeps upward at the start of every note (up to 5 octaves on normal notes, and even wider on accents). At `0 %`, the filter stays flat at **Cutoff**; high values (`70–100 %`) create sharp plucks, bubbles, and laser zaps.
- **Decay** (`0.03 to 1.50 s`, default `0.18 s`; *Psy twister* `0.14 s`): how fast the filter closes back down to **Cutoff** on normal notes. Short times (`0.05–0.14 s`) give crisp, percussive psytrance squirts; medium (`0.18–0.30 s`) is classic acid; longer (`0.40–0.60 s`) gives singing Goa and liquid sweeps.
- **Accent** (`0 to 100 %`, default `60 %`; *Psy twister* `70 %`): how much extra filter opening accented notes (velocity above 88 %) get on top of **Env mod**. Accented notes also play louder and ring slightly harder, and back-to-back accents build up extra brightness (up to 1.5 octaves more) just like a real 303's accent circuit.
- **Accent decay** (`10 to 150 %`, default `62 %`): sets the filter decay time on accented notes, measured as a percentage of **Decay**. Below `100 %` (like the `62 %` default), accents snap shut faster and punch harder than normal notes; above `100 %`, accented notes stay open longer and howl.

### Pitch, tone, and output knobs
- **Slide** (`0.01 to 0.30 s`, default `0.06 s`; *Psy twister* `0.03 s`): how long the pitch takes to glide when a note overlaps the previous one (or starts within `12 ms` of its end). `0.02–0.04 s` gives tight psytrance snaps; `0.05–0.08 s` is classic 303 glide; `0.10–0.15 s` melts notes into liquid bends.
- **Drive** (`0 to 100 %`, default `30 %`; *Psy twister* `55 %`): saturates the signal inside the diode ladder's feedback loop (running at 2× oversampling to stay clean). Low values (`0–25 %`) stay clean and round; `40–65 %` adds gritty psytrance crunch; `80–100 %` pushes into screaming hard-techno and industrial distortion. Glides smoothly while notes sound.
- **Tracking** (`0 to 100 %`, default `0 %`): opens the filter automatically on higher notes (centred at `A2 / 110 Hz`). Leave at `0 %` for classic 303 behaviour where high octave jumps stay tight and dark; raise toward `50–100 %` when playing acid leads or wide octave melodies so higher notes keep their brightness.
- **Soft attack** (`0 to 30 ms`, default `0 ms`): adds up to `30 ms` of extra fade-in on top of Acid's built-in `3 ms` click-free attack. Keep at `0 ms` for snappy 16th-note lines; raise to `5–20 ms` to round off the leading edge for smoother bass or lead lines.
- **Sub** (`0 to 100 %`, default `0 %`): mixes in a clean sine wave one octave below the played note to restore deep low-end weight when high **Reso** thins out the bass. *(In 421Thalamus, Sub passes through the filter and Drive with the main wave; in the web engine, Sub is mixed cleanly after the filter.)*
- **Level** (`0 to 100 %`, default `35 %`): overall output volume of Acid. Glides smoothly while notes sound.

### Built-in presets (31)
- **Init:** Init (classic acid)
- **Classic:** First acid, Squelch, Rubber square, Bubble, Wah, Deep acid, Liquid, Soft acid, Round triangle acid
- **Techno:** Hard acid, Squelch rave, Dark acid, Industrial acid, Screamer, Minimal tick acid
- **Psytrance:** Psy twister *(default on add)*, Psy squirt, Goa acid, singing, Full-on squelch, Forest twister, Hi-tech zap line, Night acid, Progressive acid, Goa square acid
- **Bass:** Acid bass, low and round, Rubber bass, Electro acid bass
- **Lead:** Acid lead, bright, Whistling acid lead
- **FX:** Acid zap

## Four quick recipes (starting points)

1. **Classic Chicago acid house bass.** Load **Init (classic acid)** (or **Classic > First acid** for Square): **Saw**, Cutoff `350–420 Hz`, Reso `20–24`, Env mod `70 %`, Decay `0.20 s`, Accent `65 %`, Accent decay `62 %`, Slide `0.06 s`, Drive `25–35 %`, Sub `15 %`. Program a 16th-note loop around **C2–C3** with 3 or 4 accented steps (velocity `95–100 %`) and a couple of octave-up slides; automate **Cutoff** slowly up during builds.
2. **Twisting 145 BPM psytrance acid line.** Start from **Psy twister** (or **Psytrance > Full-on squelch**): **Saw**, Cutoff `450 Hz`, Reso `21`, Env mod `78–85 %`, Decay `0.12–0.14 s`, Accent `75 %`, Accent decay `55 %`, Slide `0.03 s`, Drive `55 %`, Tracking `20 %`. Follow Acid with **Phaser**, a dotted-8th **Echo Tape** or delay (mix ~`20 %`), and a touch of **Hall** reverb; automate **Cutoff** from `250 Hz` up to `2500 Hz` across phrases.
3. **Singing Goa / liquid acid lead.** Load **Psytrance > Goa acid, singing** (or **Classic > Liquid**): **Saw**, Cutoff `450 Hz`, Reso `26`, Env mod `75 %`, Decay `0.32–0.45 s`, Accent `70 %`, Accent decay `85 %`, Slide `0.08–0.12 s`, Drive `40 %`, Tracking `40 %`. Use long overlapping slides across Phrygian intervals in **C2–C4** so notes melt and sing into each other.
4. **Hard techno screamer.** Load **Techno > Hard acid** or **Screamer**: **Saw**, Cutoff `650–800 Hz`, Reso `24–26`, Env mod `85 %`, Decay `0.12–0.18 s`, Accent `90–95 %`, Accent decay `60 %`, Slide `0.03–0.04 s`, Drive `85–95 %`, Soft attack `0 ms`. Put accents on offbeat 16ths and pair with a heavy kick; add a touch of **Compressor** (e.g. *Acid line tamer*) if resonant peaks jump too far ahead of the mix.

## If it does not sound right
- **Accents are not firing:** make sure accented notes have velocity **above 88 %** (aim for `90–100 %`), and keep non-accented notes at `85 %` or lower so the contrast stands out. In a **Step sequencer clip** on an Acid track, the step accent button sets this automatically.
- **Notes are not sliding into each other:** the first note must **overlap** the second note (or end within `12 ms` of its start). In the piano roll, drag the right edge of the first note slightly past the start of the next note, or turn on the **Slide** toggle in a step sequencer clip.
- **The low end thins out when Reso is turned up high:** high resonance naturally scoops lows in a ladder filter. Raise **Sub** (`20–45 %`) to put solid weight back underneath, or lower **Reso** slightly on the lowest bass notes.
- **High octave notes sound muffled or disappear:** raise **Tracking** (`30–70 %`) so the filter opens automatically as the melody climbs above `A2`.
- **Resonant spikes feel too sharp when sweeping Cutoff:** pull **Reso** back a notch (from `26–30` down to `20–23`), increase **Drive** slightly to round off peaks inside the filter loop, or follow Acid with [Compressor](compressor.md) (*Acid line tamer*) or [Pro EQ](pro-eq.md).
