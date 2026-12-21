# Analog synths (classic instruments): a plain-language guide

Fortuan's **nine classic analog instruments** — **Saw lead**, **Square lead**, **Soft pad**, **Strings**, **Pluck**, and **Soft keys** (under **Synths** in the **Instruments** browser), plus **Sub bass**, **Square bass**, and **Reese bass** (under **Bass & acid**) — all share the same **lightweight, zero-latency polyphonic subtractive synthesizer engine** (`Analog`). Each browser entry starts pre-tuned for its musical role and carries its own tailored preset bank (**144 presets** across the nine instruments), giving you instant, CPU-friendly leads, basses, plucks, pads, strings, and keys without menus or pages getting in the way. They run identically in **421Thalamus** and the **web engine**.

*(When you want a physically modelled acoustic grand or upright piano, see [Piano](piano.md); when you want stereo unison, dual-oscillator morphing, FM, and built-in space, step up to [Plant](plant.md); for scanning wavetables or deep modulation, see [Wavetable](wavetable.md) and [Venom](venom.md); for alias-free overtone sub-bass with small-speaker layers, see [Sub](sub.md); for rolling psytrance or 303 bass, see [Psy Bass](psy-bass.md) and [Acid](acid.md). To add stereo width, grit, or movement after any classic synth, pair it with [Chorus / Flanger](chorus.md), [Echo delay](echo-delay.md), [Space reverb](space-reverb.md), [Drive](drive.md), or [Sidechain](sidechain.md).)*

(Source of every name, range, default, handle, preset, and engine detail below: `PRESETS`, `IPAR`, `ILAB`, `instDevHtml`, `DUBI`, `duBasicDraw`, `PS_BASIC`, `DVBASIC`, `DV5`, `DVIRULE`, `dvBasicH`, `IVT.reg.du_basic`, `PRZDEF`, `pvParams`, and `al-poly` in `index.html`, plus `al::inst::Analog` in `native/instruments/analog.cpp` and `native/instruments/inst_dsp.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a starting role in the Instruments browser.** All nine classic synths use the exact same 9 controls (**Waveform** + 8 knobs), so you can turn any one into another — picking **Soft pad**, **Pluck**, or **Reese bass** simply drops you straight into that role's starting tone and preset bank.
2. **Sculpt straight on the live picture.** Every classic synth opens in a compact, picture-first view showing the **FILTER** curve (green) and the loudness **ENVELOPE** (blue). Drag the green dot on the filter curve for **Cutoff** and **Resonance**, or drag the three blue dots on the envelope for **Attack**, **Decay / Sustain**, and **Release**.
3. **Hover for the rest, or open the full rail.** Hovering the picture reveals the bottom dock (**Cutoff**, **Resonance**, **Detune**; **Attack**, **Decay**, **Sustain**, **Release**, **Level**) plus the **Preset**, **Change…**, and **Waveform** pill at the top. Click the arrow/eye in the title strip whenever you want the full parameter rail pinned open (or switch to **On the picture** chips).
4. **Pick a waveform and detune.** Choose **`sine`** (pure sub/flute), **`triangle`** (soft keys/plucks), **`sawtooth`** (bright leads/pads/Reeses), or **`square`** (hollow retro/bass). Keep **`Detune`** at `0 ct` for a tight single oscillator, or raise it (`4–40 ct`) to layer a second detuned oscillator for beating warmth and width.
5. **Browse 144 built-in presets.** Each of the nine entries has its own preset selector (`‹` / menu / `›`) with **11 to 20** level-matched presets covering Leads, Stabs, Plucks, Arps, Pads, Strings, Keys, Basses, Sub, and Psytrance.

## The nine classic instruments at a glance

| Browser name | Group | Default wave | Detune | Cutoff | Reso | A / D / S / R | Level | Best register | Presets |
|---|---|---|---|---|---|---|---|---|---|
| **Saw lead** | Synths | `sawtooth` | `7 ct` | `3.2 kHz` | `2.0` | `5 ms / 250 ms / 60% / 250 ms` | `35%` | `C3–C6` | **20** |
| **Square lead** | Synths | `square` | `5 ct` | `2.4 kHz` | `3.0` | `5 ms / 200 ms / 70% / 200 ms` | `30%` | `C3–C6` | **16** |
| **Soft pad** | Synths | `sawtooth` | `12 ct` | `1.4 kHz` | `1.0` | `350 ms / 600 ms / 80% / 1.20 s` | `22%` | `C3–C5` | **18** |
| **Strings** | Synths | `sawtooth` | `9 ct` | `2.6 kHz` | `0.7` | `180 ms / 400 ms / 85% / 700 ms` | `22%` | `C3–C5` | **15** |
| **Pluck** | Synths | `triangle` | `0 ct` | `5.0 kHz` | `6.0` | `2 ms / 180 ms / 0% / 200 ms` | `50%` | `C4–C6` | **20** |
| **Soft keys** | Synths | `triangle` | `3 ct` | `3.5 kHz` | `1.0` | `4 ms / 900 ms / 25% / 450 ms` | `45%` | `C3–C5` | **15** |
| **Sub bass** | Bass & acid | `sine` | `0 ct` | `900 Hz` | `1.0` | `3 ms / 200 ms / 90% / 100 ms` | `60%` | `C1–C2` | **11** |
| **Square bass** | Bass & acid | `square` | `4 ct` | `600 Hz` | `4.0` | `3 ms / 200 ms / 80% / 120 ms` | `40%` | `C1–C3` | **15** |
| **Reese bass** | Bass & acid | `sawtooth` | `22 ct` | `900 Hz` | `2.0` | `10 ms / 300 ms / 90% / 200 ms` | `35%` | `C1–C3` | **14** |

*(Tip: **Sub bass** is the lightweight single-oscillator sine sub in this family; for exact harmonic overtones, small-speaker `Phones`/`Top` layers, 808 pitch drops, and one-click kick ducking, use [Sub](sub.md), which sits right above it in **Bass & acid**.)*

## The live picture & touch handles

Every classic synth displays a two-part dark live view (stacked top/bottom when tall, or side-by-side when wide):

- **`FILTER` (top / left, green):**
  - Plots the low-pass filter curve across **`30 Hz` to `20 kHz`** (vertical guide lines at **`100`**, **`1k`**, and **`10k`** Hz) with the current **`Cutoff`** readout at top right.
  - The **dashed green curve** shows where the filter automatically starts at the attack of each note (**`2.5× Cutoff`**, capped at `18 kHz`) before gliding back down to the solid curve.
  - **Drag the green handle** left/right to sweep **`Cutoff`** (`60 Hz–18 kHz`) and up/down to adjust **`Resonance`** (`0.1–18`).
- **`ENVELOPE` (bottom / right, blue):**
  - Draws the loudness ADSR shape with an **`<Attack> up, <Release> down`** summary at top right and a glowing white dot that traces each live note as it plays.
  - **Drag the first blue handle** left/right for **`Attack`** (`1 ms–2.0 s`).
  - **Drag the middle blue handle** left/right for **`Decay`** (`10 ms–2.0 s`) and up/down for **`Sustain`** (`0–100%`).
  - **Drag the right blue handle** left/right for **`Release`** (`10 ms–4.0 s`).
- **Display-first controls:** Newly added classic synths start with their side rail folded so the live picture fills the device. Hovering the picture reveals the two-row bottom dock and top preset/waveform pill; switching the eye mode to **On the picture** anchors the filter and envelope chips directly onto the curves (with **Preset**, **Waveform**, **Detune**, **Level**, and **Gain** under **More**); opening the rail pins all controls on the right.

## What each control does, in sound terms

### Oscillator & pitch
- **`Waveform`** (`sine` | `triangle` | `sawtooth` | `square`; menu in the title bar / top pill): chooses the raw timbre before the filter:
  - **`sine`**: pure fundamental tone with no overtones — clean sub-bass, soft mallets, calm sine pads.
  - **`triangle`**: soft, hollow odd harmonics that roll off quickly — gentle electric pianos, harps, plucks, and glassy pads.
  - **`sawtooth`**: full, bright harmonic series (every even and odd overtone) — classic trance leads, brassy stabs, rich pads, strings, and beating Reese basses.
  - **`square`**: strong odd harmonics only — hollow retro leads, chiptune, woody clarinets, combo organs, and punchy house/garage basses.
- **`Detune`** (`0 ct` to `40 ct`, default varies by instrument):
  - At **`0 ct`**, each voice runs **one** pure band-limited oscillator — crisp, focused, and completely free of phase cancellation (ideal for subs, acid sequences, and tight mono plucks).
  - Above **`0 ct`**, each voice runs **two** oscillators tuned symmetrically to **`−Detune`** and **`+Detune`** cents (automatically level-compensated at `0.6×` each so turning Detune on does not jump the volume). Small amounts (`2–8 ct`) add subtle analog shimmer; medium amounts (`10–18 ct`) thicken leads, pads, and strings; heavy detune (`22–40 ct`) creates dramatic beating Reese basses and 90s rave hoovers.

### Filter
- **`Cutoff`** (`60 Hz` to `18 kHz`, logarithmic): sets the resting corner frequency of the resonant `12 dB/oct` low-pass filter — everything to the left passes through, while bright overtones to the right roll off.
  - **Built-in note-start brightness sweep:** every note automatically opens the filter at **`2.5× Cutoff`** (up to `18 kHz`) and settles smoothly back down to **`Cutoff`** over **`60 ms + 0.3 × Decay`**. This gives even dark basses and plucks a natural punchy attack without needing a separate filter-envelope knob.
- **`Resonance`** (`0.1` to `18`): boosts frequencies right at **`Cutoff`**. Low values (`0.7–2`) keep the filter smooth and transparent; medium values (`3–6`) add bite and analog warmth; high values (`8–14+`) produce singing Goa leads, rubbery plucks, and squelchy acid sequences.

### Amplitude envelope & output
- **`Attack`** (`1 ms` to `2.0 s`, logarithmic): how quickly a note rises from silence to full loudness. Use `1–5 ms` for snappy plucks, basses, and leads; `20–60 ms` for soft brass and flutes; `150 ms–1.6 s` for swelling strings, pads, and drones.
- **`Decay`** (`10 ms` to `2.0 s`, logarithmic): how long a note takes to fall from its initial peak down to **`Sustain`** — and also stretches the built-in filter sweep time (`60 ms + 0.3 × Decay`). When **`Sustain`** is `0%`, **`Decay`** sets the entire body of a pluck, stab, or 808-style sub hit.
- **`Sustain`** (`0%` to `100%`): the steady loudness held while a key stays down. Keep high (`75–100%`) for held basses, pads, organs, and leads; pull to `0%` for percussive plucks, bells, mallets, and rolling 16th basslines.
- **`Release`** (`10 ms` to `4.0 s`, logarithmic): how long a note rings out after you let go of the key. Short values (`30–120 ms`) keep fast basses and arps tight; longer values (`0.5–3.0 s`) let pads, strings, and vibraphones melt smoothly across chord changes.
- **`Level`** (`0%` to `100%`): the instrument's own output volume before track effects and the mixer fader.

## Mono output, polyphony, pressure & engines

- **Mono dual-oscillator output:** Both oscillators sum equally to left and right (`L = R`), so basslines and leads stay solid in mono without stereo phase holes. For wide pads, strings, and supersaw leads, drop [Chorus / Flanger](chorus.md), [Echo delay](echo-delay.md), [Space reverb](space-reverb.md), or [Stereo Imager](stereo-imager.md) right after the synth (or switch to [Plant](plant.md) for built-in stereo unison).
- **421Thalamus (desktop native engine):** Runs up to **16 polyphonic voices** (`al::inst::Analog` with PolyBLEP oscillators and a zero-delay-feedback TPT State Variable Filter; a 17th note smoothly fades out the oldest voice over `3 ms`). Moving **`Cutoff`**, **`Resonance`**, **`Detune`**, **`Sustain`**, or **`Level`** glides click-free in `6–10 ms` on already-sounding notes — including fading the second oscillator smoothly in when **`Detune`** moves above `0 ct` — while **`Attack`**, **`Decay`**, and **`Release`** apply to the next note. Pitch bend and vibrato work automatically.
- **Web engine:** Runs up to **32 active voices** (40-slot `al-poly` worklet pool), with smooth `~4 ms` live parameter glides on sounding voices and automatic **High quality** upgrades (16-tap Blackman-windowed BLEP/BLAMP oscillators + Cytomic zero-delay SVF) whenever your project quality is set to **High quality**.
- **MIDI pad & key pressure (Aftertouch):** Pressing harder on a held Push pad or pressure-capable keyboard automatically opens **`Cutoff`** (`+35%` depth on Saw lead, Square lead, Pluck, Square bass, and Reese bass; `+30%` on Soft pad, Strings, Soft keys, and Sub bass). Change or remove this route anytime under **Modulators > Pressure**.

## Built-in presets (144 across 9 instruments)

Every classic synth starts with an **`Init`** preset (its own default settings from the table above) plus its dedicated bank, grouped by role:

- **Saw lead (20 presets):** `Init`; **Lead (8)** (`Bright saw lead`, `Soft saw lead`, `Trance anthem lead`, `Dark lead`, `Thin mono lead`, `Detuned anthem lead`, `Eighties brass lead`, `Swelling lead`); **Stab (3)** (`Short stab`, `House chord stab`, `Rave stab`); **Pluck (2)** (`Saw pluck`, `Long saw pluck`); **Arp (2)** (`Tight arp`, `Resonant sequence`); **Bass (1)** (`Saw bass`); **Psytrance (3)** (`Full-on lead`, `Goa lead`, `Bright psy hook`).
- **Square lead (16 presets):** `Init`; **Lead (6)** (`Hollow flute`, `Chip lead`, `Buzzy square`, `Woody reed`, `Bright retro lead`, `Soft triangle lead`); **Pluck (2)** (`Short blip`, `Resonant square pluck`); **Arp (1)** (`Square arp`); **Stab (1)** (`Square stab`); **Keys (1)** (`Square organ`); **Pad (1)** (`Square pad`); **Bass (1)** (`Square bass`); **Psytrance (2)** (`Goa square lead`, `Goa pluck`).
- **Soft pad (18 presets):** `Init`; **Pad (14)** (`Slow swell`, `Bright pad`, `Dark pad`, `Glass pad`, `Warm analog pad`, `Supersaw pad`, `Trance pad`, `Soft choir`, `Sine pad`, `Hollow pad`, `Ambient wash`, `Short warm pad`, `Deep low pad`, `Resonant pad`); **Stab (1)** (`Chord hit`); **Psytrance (2)** (`Psy atmosphere`, `Dark psy drone`).
- **Strings (15 presets):** `Init`; **Strings (10)** (`Slow strings`, `Dark strings`, `Wide section`, `Seventies string machine`, `Medium strings`, `Low strings`, `High violins`, `Epic swell`, `Glassy strings`, `Warm ensemble`); **Stab (2)** (`Short strings`, `Staccato strings`); **Pluck (1)** (`Pizzicato`); **Psytrance (1)** (`Psy string bed`).
- **Pluck (20 presets):** `Init`; **Pluck (12)** (`Soft pluck`, `Bright pluck`, `Long pluck`, `Square pluck`, `Resonant pluck`, `Trance pluck`, `House chord pluck`, `Future bass pluck`, `Harp`, `Koto pluck`, `Glass pluck`, `Muted pluck`); **Keys (2)** (`Soft mallet`, `Marimba`); **Arp (1)** (`Tiny tick arp`); **Bass (1)** (`Deep pluck bass`); **Psytrance (3)** (`Psy pluck`, `Full-on arp pluck`, `Rubber blip`).
- **Soft keys (15 presets):** `Init`; **Keys (10)** (`Bright keys`, `Mellow keys`, `Reedy piano`, `House piano stab`, `Dark electric piano`, `Clav`, `Music box`, `Vibraphone`, `Lo-fi keys`, `Bell keys`); **Organ (2)** (`Square organ`, `Soft church organ`); **Stab (1)** (`Chord stab keys`); **Psytrance (1)** (`Psy bell keys`).
- **Sub bass (11 presets):** `Init`; **Sub (9)** (`Long sub`, `Punchy sub`, `Triangle sub`, `Short thump`, `Long decay sub`, `Warm square sub`, `Filtered saw sub`, `Bouncy sub`, `Resonant sub knock`); **Psytrance (1)** (`Psy sub`).
- **Square bass (15 presets):** `Init`; **Bass (11)** (`Dark and round`, `Bright bite`, `Plucked bass`, `Saw bass`, `House organ bass`, `Funky synth bass`, `Offbeat trance bass`, `Techno rumble`, `Fat analog bass`, `Acid-style bass`, `Electro bass`); **Psytrance (3)** (`Rolling bass, simple`, `Dark rolling bass`, `Goa square roller`).
- **Reese bass (14 presets):** `Init`; **Bass (9)** (`Slow and wide`, `Tight reese`, `Dark growl`, `Bright and thin`, `Classic reese`, `Old-school reese`, `Neuro reese`, `Square reese`, `Sub reese`); **Lead (2)** (`Reese lead`, `Hoover-style lead`); **Pad (1)** (`Reese pad`); **Psytrance (1)** (`Psy reese layer`).

## Three quick recipes

1. **Classic trance melody pluck**
   - Add **Pluck** (or switch any classic synth to **`sawtooth`**), set **`Detune`** `5 ct`, **`Cutoff`** `2.0 kHz`, **`Resonance`** `7`, **`Attack`** `2 ms`, **`Decay`** `550 ms`, **`Sustain`** `0%`, **`Release`** `250 ms`.
   - Play melodies or arpeggios in `C4–C6` and place [Echo delay](echo-delay.md) (`1/4` or `1/8 dotted`, ping-pong on) + [Space reverb](space-reverb.md) after it.

2. **Punchy club house / off-beat bass**
   - Add **Square bass** (`square`), set **`Detune`** `0 ct` (locked mono phase), **`Cutoff`** `480 Hz`, **`Resonance`** `4`, **`Attack`** `2 ms`, **`Decay`** `180 ms`, **`Sustain`** `20%`, **`Release`** `80 ms`.
   - Play `C1–C3` off-beat eighth notes and add [Drive](drive.md) (`Tube`, `20%`) for subtle small-speaker warmth, or [Sidechain](sidechain.md) for pump.

3. **Wide moving Reese pad or bass**
   - Add **Reese bass** (`sawtooth`), push **`Detune`** to `24–32 ct`, **`Cutoff`** `700 Hz`, **`Resonance`** `3.5`, **`Attack`** `15 ms` (or `500 ms` for a dark chord pad), **`Decay`** `400 ms`, **`Sustain`** `90%`, **`Release`** `250 ms` (`1.2 s` for pad).
   - Add [Chorus / Flanger](chorus.md) (in **Dimension** or **Chorus** mode with **`Wet low cut`** around `150 Hz`) so the upper harmonics spread wide while the low end stays tight in the centre.

## Troubleshooting & tips
- **Why does the sound stay mono even with high `Detune`?** By design, the two detuned oscillators sum equally into both channels (`L = R`) so leads and basses stay solid on mono club systems. Add [Chorus / Flanger](chorus.md), [Space reverb](space-reverb.md), or [Echo delay](echo-delay.md) for width, or switch to [Plant](plant.md) / [Wavetable](wavetable.md) / [Venom](venom.md) when you want built-in stereo unison.
- **Why do notes start bright even when `Cutoff` is turned low?** Every note has a built-in filter sweep that starts at `2.5× Cutoff` (shown by the dashed green curve) and settles down over `60 ms + 0.3 × Decay`. To make the attack darker, pull **`Cutoff`** further down, lengthen **`Attack`**, or use a smoother **`Waveform`** (`triangle` or `sine`).
- **Why did the tone jump slightly when turning `Detune` from `0 ct` to `1 ct`?** At `0 ct` only one oscillator runs; any value above `0 ct` brings in the second oscillator (`±Detune`) so the two waves begin slowly beating against each other.
- **Need more controls (sub oscillator, LFO, FM, noise, or unison stereo)?** Click **Change…** in the title bar and switch straight to [Plant](plant.md), [Wavetable](wavetable.md), [Venom](venom.md), or [Sub](sub.md) — your MIDI clips and track effects stay right where they are.
