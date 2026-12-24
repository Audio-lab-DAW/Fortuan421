# Psy Bass: a plain-language guide

Psy Bass is a dedicated synth built for the psytrance rolling bass — and works just as well for progressive offbeats, galloping techno bass lines, and acid rollers. Instead of piecing together a saw synth, a steep filter, a transient click, and a sidechain gate by hand, it puts all of them into one instrument where every note starts from the exact same point and shuts cleanly before the kick hits. It runs in both 421Thalamus and the web engine, and sits first in the **Bass & acid** group of the Instrument Browser.

*(For talking vowel growls, squelches, and sub-free psytrance talking mids, see [Growl](growl.md); for pure overtone sub-bass, see [Sub](sub.md); for 303 acid lines, see [Acid](acid.md).)*

(Source of every name, range, and default below: the Psy Bass engine and panel in `index.html` and the native implementation in `native/instruments/psybass.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset** from the title bar (43 presets across Init, Full-on, Progressive, Dark and forest, Hi-tech, and Goa) — or start from **Full-on roller 145** (default). The 22 added on 23 December 2026 use the pitch blip, the ladder drive, the start phase, soft attacks, the 12 dB filter and the velocity controls that no earlier preset moved.
2. **Watch the live picture** on the left: the top half shows one full beat from **Kick** to **Next kick** with your actual bass notes, the white **level** curve, the yellow dashed **filter** curve, and a green readout telling you how many milliseconds stay silent before the next kick (or a red `"rings into the kick"` warning if a note bleeds into the kick). The bottom half shows the harmonics of one note from 20 Hz to 5 kHz. Click the picture at any time to audition a bass note.
3. **Shape the punch with the top 8 knobs**: **Cutoff**, **Opening**, and **Close time** set the pluck; **Decay**, **Release**, and **Gate** set how tight each note sits in its 16th; **Tick** adds the crisp attack click.
4. **Dig into the three lower tabs** whenever you need rhythm (**Roll and gate**), wave/filter colour (**Sound**), or envelope curves and velocity feel (**Envelopes**).

Tip: rolling psy bass lives low — typically **E0 to A0** (41 to 55 Hz). Keep **Gate to the kick** on and watch the green silence gap on the picture so the low end never fights your kick.

## What each control does, in sound terms

In Fortuan Native the settings stand on three pages. **Bass** holds the sound in the order it is made: Oscillator (Square, Sub, Start phase, Blip, Blip time), Filter (slope, Cutoff, Resonance, Opening, Key track), Filter shape (Open time, Close time, Stays open, Close curve) and Amp (Attack, Decay, Sustain, Curve, Release). **Punch** holds Gate to the kick, Snap attack, Tick and Gate, Drive (Ladder drive, Drive, Saturate), Velocity (Velocity, Vel bright), and Output (Level, Low cut). **Roll** holds Roll on, Steps (16ths or Triplets), Pattern, Accent, Octave, Sub pitch and Restart.

With **Roll on**, the lower half of the picture becomes the step grid of one bar: click a step to turn it on, accent it or turn it off, and click below it for an octave up or down. The upper half shows the first beat of that pattern. How the roll plays:
- One held note plays the pattern on the song's beats, wherever the note begins. Starting the song in the middle of the note, or looping inside it, keeps the roll going.
- While the song stands, a key starts the pattern at its first sounding step, so you hear it at once.
- With several keys down the newest one plays; let it go and the one before goes on.
- Switches, patterns and steps change while it plays.

### Top row (always visible)
- **Cutoff**: where the low-pass filter rests when closed, **40 to 8000 Hz** (default **420 Hz**). Lower is deeper and rounder; higher is brighter and buzzier. Most rolling basses sit around 200 to 700 Hz.
- **Resonance**: boosts frequencies right at the cutoff, **0 to 95 %** (default **10 %**). A little adds a woody vowel; high values turn it into a squelchy acid or forest bass.
- **Opening**: how far the filter sweeps upward at the start of every note, **0.0 to 6.0 oct** (default **2.0 oct**). This is the main pluck of the bass: 1 to 2 octaves for classic full-on, 3+ octaves for talking squelch.
- **Close time**: how fast the filter snaps back down to Cutoff, **5 ms to 1.00 s** (default **45 ms**). 30 to 60 ms gives a tight psy pluck; longer makes each note talk.
- **Decay**: how long the note's volume falls toward Sustain, **10 ms to 2.00 s** (default **75 ms**). With **Sustain** at 0 %, this controls the note's natural length (typically 60 to 90 ms at 145 BPM).
- **Release**: fade-out time once a note ends, **1 ms to 300 ms** (default **20 ms**). Short values (10 to 30 ms) keep fast 16ths separated; when **Gate to the kick** is on, the release is automatically capped so it never spills into the next step.
- **Tick**: a tiny 3-millisecond extra snap of the filter right at note start, **0 to 100 %** (default **25 %**). Adds the crisp clicking attack that helps a rolling bass cut through a dense mix; 0 % is soft.
- **Gate**: how much of its step each note plays when **Gate to the kick** is on, **20 to 95 %** (default **62 %**). 50 to 75 % leaves a clean silent pocket before the next note and before the next kick.

### Roll and gate tab
- **Gate to the kick / Gate off** (switch, default **on**): automatically ends each note at the **Gate** percentage of its step (16th or triplet) and finishes its release before the next step or kick. Switch it off if you want notes to ring for their full written length plus Release. Changing presets leaves this switch as you set it.
- **Roll on / Roll off** (switch, default **off**): turns on the built-in pattern player so one long held note in a clip plays the rolling step pattern below in time with the song. Leave it off when your clip already contains individual 16th or triplet notes. Changing presets leaves this switch as you set it.
- **Pattern** (dropdown): ready-made one-bar rolls (`K` is the kick, `B` is a bass note):
  - **K-B-B-B** (default) — classic three-16ths full-on roll after every kick.
  - **K-B-B-B, first note softer** — accents the second and third bass notes after each kick so the first note sits gently under the kick tail.
  - **Galloping (K-.-B-B)** — skips the first 16th after the kick for a driving gallop.
  - **Offbeat (K-.-B-.)** — one longer note halfway between kicks, classic progressive and trance.
  - **Triplet (K-B-B)** — two notes in triplet feel after every kick.
  - **K-B-B-B with octave jumps** — lifts the last 16th of beats 2 and 4 up an octave.
  - **Every 16th** — continuous 16th notes across the whole bar.
  - **K-B-B-B, last step free** — leaves the very last 16th of the bar silent for a breath before beat 1.
  - Switches to **Own pattern** automatically if you edit the steps by hand.
- **16ths / Triplets** (switch): chooses 4 steps per beat (16 per bar) or 3 steps per beat (12 per bar).
- **Accent**: how much louder — and slightly brighter — accented steps play, **0 to 12 dB** (default **4 dB**).
- **Step grid** (one bar):
  - **Top row**: click any step to cycle **off -> on -> accented**. Red markers show where each kick beat lands.
  - **Bottom row**: click under any step to cycle its octave shift (**normal -> +8 -> -8**).

### Sound tab
- **Filter** (**24 dB** / **12 dB**, default **24 dB**): **24 dB** is a steep transistor-style ladder low-pass for tight, classic psy bass; **12 dB** is a gentler slope that lets more saw harmonics through and squelches harder with high resonance.
- **Restart** (switch, default **on**): resets the wave, filter, and envelopes to the exact same state on every note so every hit in a roll is identical. Switch **off** to let the oscillator run freely like vintage analogue gear, giving each note subtle organic variation.
- **Sub pitch** (dropdown): plays the **Sub** sine either **Sub on the note** (default) or **Sub an octave down**.
- **Octave** (dropdown): shifts the whole synth by **-2, -1, 0, +1, or +2 octaves** (default **Octave 0**), handy when a MIDI clip is written an octave higher than bass range.
- **Square**: blends the sawtooth wave into a hollower, softer square wave, **0 to 100 %** (default **0 %**, pure saw).
- **Sub**: mixes a clean sine wave alongside the filter (bypassing the filter and saturation), **0 to 100 %** (default **0 %**), for solid low-end weight on big systems.
- **Drive**: softly saturates the wave before the filter, **0 to 100 %** (default **0 %**). Thickens the tone and makes the filter bite harder without harsh aliasing.
- **Saturate**: soft saturation after the filter, **0 to 100 %** (default **20 %**). Adds warm harmonics and makes the bass feel fuller at the same peak level.
- **Key track**: raises Cutoff automatically as you play higher notes (from A0 / 55 Hz upward), **0 to 100 %** (default **30 %**), keeping higher notes from sounding muffled.
- **Level**: the output level, **-12 to +12 dB** (default **0 dB**). Use it to match presets; drive and saturation stay as they are.
- **Low cut**: removes ultra-low rumble below this frequency, **10 to 120 Hz** (default **30 Hz**). At 30 Hz it strips wasted sub-rumble; push to ~85 Hz if your kick owns the sub and the bass plays an octave above.
- **Start phase**: where the oscillator wave begins on each note when **Restart** is on, **0 to 360 deg** (default **0 deg**). **0 deg** starts cleanly at zero crossing (tightest, click-free); **90 deg** starts at the waveform peak for a sharper click.
- **Ladder drive**: saturates each internal stage of the **24 dB** ladder filter, **0 to 100 %** (default **25 %**). Warms up resonance so it stays round instead of piercing; 0 % is clean linear; does nothing in **12 dB** mode.
- **Blip**: starts every note higher in pitch and snaps down to the note, **0 to 24 st** (default **0 st**, off). Around 5 to 12 semitones adds a pitched click that makes each 16th pop.
- **Blip time**: how quickly **Blip** drops back to the note's pitch, **2 ms to 150 ms** (default **20 ms**). 5 to 20 ms sounds like a punchy click; longer turns into a noticeable pitch drop.
- **Snap attack** (switch, default **off**): replaces **Attack** with a fixed 0.3 ms smooth fade-in — the snappiest possible start that still avoids clicks.

### Envelopes tab
At the top, a live readout translates your tempo and settings into plain milliseconds (how long a 16th lasts, how long your note sounds including release, and how much silence remains before the next kick).
- **Open time**: filter attack time, **0.1 ms to 50 ms** (default **0.1 ms**). Leave at minimum for a sharp pluck; raise slightly for a softer, bowed onset.
- **Stays open**: filter sustain level while a note is held, **0 to 100 %** of Opening (default **0 %**). Keep at 0 % for tight rolling basses; raise for droning or Goa-style lines.
- **Close curve**: shape of the filter closing, **0 to 100 %** (default **60 %**). 0 % is a straight line; higher drops fast at first and tapers smoothly like an analogue envelope.
- **Attack**: volume fade-in time, **0.1 ms to 50 ms** (default **0.5 ms**). Ignored while **Snap attack** is on.
- **Sustain**: volume level held while a note stays down, **0 to 100 %** (default **0 %**). At 0 %, every note decays on its own regardless of held length.
- **Curve**: shape of the volume decay and release, **0 to 100 %** (default **60 %**). Higher curves fall faster at the start for a punchier pluck.
- **Vel bright**: closes the filter on quieter notes by up to this many octaves, **0.0 to 3.0 oct** (default **0.5 oct**). Great for making the first 16th after the kick slightly softer and darker.
- **Velocity**: how strongly note velocity changes volume, **0 to 100 %** (default **40 %**).

## Four quick recipes (starting points)

1. **Classic 145 BPM full-on roller.** Start from **Full-on roller 145**: Filter **24 dB**, Restart **on**, Cutoff **420 Hz**, Resonance **10 %**, Opening **2.0 oct**, Close time **45 ms**, Decay **75 ms**, Release **20 ms**, Tick **25 %**, Gate **62 %** with **Gate to the kick** on, Saturate **20 %**, Ladder drive **25 %**, Low cut **30 Hz**. Play 16ths on F0 or G0 (or turn **Roll on** in the web engine with **K-B-B-B**). Lower the first bass note's velocity slightly so it glides out from behind the kick.
2. **Deep progressive offbeat.** Filter **24 dB**, Cutoff **280 Hz**, Resonance **12 %**, Opening **1.3 oct**, Close time **90 ms**, Decay **160 ms**, Sustain **25 %**, Release **40 ms**, Tick **8 %**, Gate **78 %**, Sub **30 %** (**Sub on the note**), Saturate **15 %**. Play eighth notes on the offbeat (halfway between kicks) at 132 to 138 BPM on F0 to A0.
3. **Squelchy forest / dark psy roller.** Switch Filter to **12 dB**, Cutoff **200 Hz**, Resonance **70 %**, Opening **3.8 oct**, Close time **50 ms**, Decay **62 ms**, Gate **56 %**, Square **20 %**, Drive **25 %**, Saturate **35 %**, Tick **35 %**, **Snap attack** on, Blip **7 st** with Blip time **10 ms**. Play fast 16ths at 150 to 156 BPM on E0 to G0; automate **Cutoff** slowly over 8 bars to make it talk.
4. **Tight hi-tech clicky roller (180+ BPM).** Filter **24 dB**, Cutoff **340 Hz**, Resonance **28 %**, Opening **2.5 oct**, Close time **25 ms**, Decay **44 ms**, Release **12 ms**, Tick **68 %**, Gate **54 %**, **Snap attack** on, Blip **9 st**, Blip time **8 ms**, Drive **30 %**, Saturate **35 %**, Sub **25 %**. Keeps every 16th crisp and distinct even at 185 BPM.

## If it does not sound right
- **Bass blurs into the kick (muddy low end)**: check that **Gate to the kick** is **on**, then lower **Gate** (toward 55 %) and **Release** (10 to 20 ms) until the top picture shows a clear green `"silent ... ms"` gap instead of red `"rings into the kick"`. Also keep **Low cut** at 30 Hz or higher.
- **Every hit sounds slightly different when you want machine-tight rolls**: open **Sound** and switch **Restart** **on**, with **Start phase** at **0 deg**.
- **Too dull or lost on small speakers**: raise **Tick** (30 to 50 %), add a short **Blip** (5 to 10 st at 8 to 15 ms), or push **Saturate** and **Ladder drive** up a little.
- **Roll on, but the clip's 16ths sound cut up**: the roll is meant for one long note. Switch **Roll on** off when the clip already holds the 16ths, or replace them with one long note.
- **Notes sound too high or too thin**: check the **Octave** dropdown in **Sound** (normal rolling bass sits around E0 to A0) and make sure **Low cut** is not left high (like 85 Hz) unless the kick is intentionally carrying the sub.
