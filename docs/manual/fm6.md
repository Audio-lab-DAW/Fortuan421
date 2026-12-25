# FM6: a plain-language guide

FM6 is Fortuan's **six-operator FM synthesizer** for glassy electric pianos, shimmering bells, punchy FM bass, brass swells, drawbar organs, metallic hits, wide detuned pads, and biting psytrance leads. Inside every note, **six pure sine-wave oscillators ("operators")** bend each other's pitch at audio rate across **8 selectable arrangements ("Algorithms")** — turning simple sine waves into rich, expressive timbres that shift smoothly from bright and metallic on the attack to warm and pure as they ring out. It supports **16-voice polyphony**, runs in both **421Thalamus** (always 2× oversampled, `16`-sample latency, click-free knob glides and algorithm crossfades) and the **web engine**, and lives under **Synths** in the **Instruments** browser.

*(For an orbital physics FM synth with crackle, transits, and interactive throwing, see [Orbit](orbit.md); for a warmer hybrid subtractive synth with built-in chorus/reverb, see [Plant](plant.md); for scanning wavetables, see [Wavetable](wavetable.md); for patching your own modular FM and subtractive voices with cables, see [Grid](grid.md); for acoustic physical bells and mallets, see [Percussion](percussion.md) and [Resonant Matter](resonant-matter.md); for adding chorus, stereo space, or tape echo after FM6, see [Chorus / Flanger](chorus.md), [Space reverb](space-reverb.md), and [Timeless delay](timeless-delay.md).)*

(Source of every name, range, default, algorithm, interactive diagram handle, engine detail, and preset below: `FM6ALG`, `sndFm6Proc` (`al-fm6`), `FM6P`, `FM6L`, `FM6TIP`, `FM6TABS`, `FM6PRE`, `PS_FM6`, `fm6Draw`, `fm6Dev`, `fm6Init`, `ivtReg('fm6_main')`, `QGOG`, and `PRZDEF.fm6` in `index.html`, plus `al::inst::Fm6` in `native/instruments/fm6.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Read the six-box diagram from top to bottom.** The boxes on the **bottom row** (with a thick border and a line down to **`Out`**) are the **carriers** — the operators you actually hear. Every box **above** them is a **modulator** — it bends (phase-modulates) whichever box its arrow points into.
2. **Raise Operator 2 to hear FM come alive.** Adding FM6 loads **`Init`** (`1 Stack`), where only **`Op 1`** is up (`100%`) — a pure sine wave. Drag **`Op 2`**'s knob on the **`Level`** tab (or drag the coloured bar right on box **`2`** in the diagram) to `30–70%` and listen to the sine transform into rich FM harmonics.
3. **Change the character in one click with `Algorithm` (`Sound` tab).** Use **`1 Stack`** for fierce leads and bass, **`2 Pairs`** for layered electric pianos and marimbas, **`4 Fan out`** or **`7 Bell`** for shimmering metal and bells, **`6 Organ`** for pure additive drawbars, and **`8 Twin fans`** for wide stereo pads.
4. **Pick whole Ratios for musical tones, fractional Ratios for bells.** On the **`Ratio`** tab, `1.00×`, `2.00×`, `3.00×`, and `4.00×` stay cleanly in tune; values like `1.41×`, `2.76×`, `3.51×`, or `14.00×` add glassy tines, clangy bells, and metallic sparkle.
5. **Shape how brightness moves with `Env > Mod` and `Vel > Mod` (`Sound` tab).** High **`Env > Mod`** (`70–100%`) makes every note strike bright and soften as it decays (electric pianos, bells, plucks); high **`Vel > Mod`** makes soft notes mellow and hard hits bite.

## The live six-operator diagram

The canvas shows all six operators laid out for the current **Algorithm** (its name sits top-left, with the **`Out`** bus along the bottom):

- **Carriers vs modulators:** carriers sit along the bottom row with thicker frames and vertical output lines to **`Out`**. Modulators sit above them with coloured arrows pointing down into the operators they bend.
- **Live activity glow:** while you play, each box and arrow brightens in real time to show how hard each operator is working.
- **Feedback arc on Operator `6`:** whenever **`Feedback`** is above `0%`, a curved loop appears on the upper-right corner of box **`6`** and grows as you turn **`Feedback`** up.
- **Drag operator levels directly on the picture:** every box has a coloured level bar along its bottom edge with a draggable dot. Hover to read `Operator <n> level <L>% · x<R>`, and drag left or right to adjust **`Op 1`–`Op 6` Level (`0–100%`)** directly — even while another knob tab (`Ratio`, `Fine`, `Sound`, or `Envelope`) is open.

## What each control does, in sound terms

*(In the app: the tab **`Operators`** holds the algorithm, `Feedback`, and for each operator its level, ratio and fine tuning side by side; **`Sound`** holds the envelope, `Env > Mod`, `Vel > Mod`, pitch, width and gain. A control that does nothing with the others as they are, such as the ratio of an operator whose level is `0%`, is drawn pale and still works.)*

### The 8 Algorithms (`Sound` tab → `Algorithm`)
Higher-numbered operators always feed lower-numbered ones (`6 → 5 → 4 → 3 → 2 → 1`). The carriers on the bottom row are spread left-to-right across the stereo field by **`Width`**.

| # | Algorithm | Routing | Heard carriers | Best for |
|---|---|---|---|---|
| 1 | **`Stack`** *(default)* | `6 → 5 → 4 → 3 → 2 → 1` | `1` (`Op 1`) | Punchy FM bass, biting psy leads, feedback saws, deep single-chain FM |
| 2 | **`Pairs`** | `2 → 1`, `4 → 3`, `6 → 5` | `3` (`Ops 1, 3, 5`) | Electric pianos, tine pianos, marimbas, clavinets, stereo layered bells |
| 3 | **`Two towers`** | `3 → 2 → 1` and `6 → 5 → 4` | `2` (`Ops 1, 4`) | Thick FM brass, dual-oscillator leads, detuned synth stacks |
| 4 | **`Fan out`** | `6 → (1, 2, 3, 4, 5)` | `5` (`Ops 1–5`) | Metallic hits, gong-like clusters, wide swirling risers (one modulator drives 5 carriers) |
| 5 | **`Fan in`** | `(2, 3, 4, 5, 6) → 1` | `1` (`Op 1`) | Complex, bright mono tones with five independent harmonic/inharmonic sidebands |
| 6 | **`Organ`** | No modulation (all 6 straight to `Out`) | `6` (`Ops 1–6`) | Pure additive drawbar organs and warm harmonic pads (`Op 6` can still add self-`Feedback`) |
| 7 | **`Bell`** | `4 → 3 → 1` and `6 → 5 → 2` | `2` (`Ops 1, 2`) | Tower bells, chimes, resonant metallic percussion |
| 8 | **`Twin fans`** | `3 → (1, 2)` and `6 → (4, 5)` | `4` (`Ops 1, 2, 4, 5`) | Wide, shimmering stereo pads (detune paired carriers on the **`Fine`** tab) |

### Operator tabs (`Level`, `Ratio`, `Fine`)
Each of the first three tabs gives six knobs — **`Op 1`** through **`Op 6`** — one per operator:

- **`Level`** (`0%` to `100%`; default `Op 1 = 100%`, `Op 2–6 = 0%`):
  - On a **carrier** (bottom row): how loud that operator is in the output mix.
  - On a **modulator** (rows above): how strongly it bends the operator(s) below it. Depth follows a smooth squared curve (`3 × Level²` cycles), giving fine, gentle control in the lower half (`15–45%`) and intense, gritty overtones near `80–100%`.
  - *(On pressure-sensitive MIDI pads or keyboards, aftertouch defaults to pushing **`Op 2` Level** up by `30%` so pressing into a held note brightens it.)*
- **`Ratio`** (`0.25×` to `16.00×`, logarithmic; default `1.00×`): pitch of each operator as a multiple of the played note.
  - `0.50×` = one octave below; `1.00×` = unison; `2.00×` = one octave up; `3.00×` = octave + fifth; `4.00×` = two octaves up; `7.00×` / `14.00×` = classic glassy electric-piano tine sparkle.
  - Non-integer ratios (`1.41×`, `2.76×`, `3.51×`, `5.40×`) break the harmonic series for bells, gongs, chimes, and metallic FX.
- **`Fine`** (`−50 ct` to `+50 ct`, default `0 ct`): detunes each operator in cents. Offsetting two carriers by `±3` to `±8 ct` (as in **`Electric piano`** and **`Glass pad`**) creates slow, stereo chorus movement with no external effect needed.

### `Sound` tab
- **`Algorithm`** (`1 Stack` to `8 Twin fans`, default `1 Stack`): switches which operators are heard and which modulate which.
- **`Feedback`** (`0%` to `100%`, default `0%`): routes **Operator `6`** back into its own phase (smoothed across its last two samples). Low-to-mid values (`15–55%`) turn Op `6` into a bright, saw-like wave; high values (`60–100%`) push it into gritty metallic buzz and noise. Only heard when Op `6` is a carrier or modulates an active operator chain (`Op 6` Level above `0%`).
- **`Env > Mod`** (`0%` to `100%`, default `60%`, `Init` `0%`): how strongly all **modulators** follow the main loudness envelope. At `0%` the tone stays constant for the whole note; at `85–100%` notes start bright and sharp on the attack and melt smoothly into pure sine warmth as they decay.
- **`Vel > Mod`** (`0%` to `100%`, default `40%`): how strongly MIDI key velocity increases modulation depth (in addition to scaling volume). Set to `0%` for flat, organ-like consistency; raise (`40–80%`) for expressive pianos, clavs, and basses that bark when played hard.
- **`Mod fall`** (`0%` to `100%`, default `0%`): the modulators die by themselves, faster than the note. At `0%` the brightness follows the loudness; at `30–60%` a note begins with a bright strike and rings on as a round tone, which is what makes an electric piano or a plucked string sound real.
- **`High fall`** (`0%` to `100%`, default `0%`): every operator dies the faster the higher its **`Ratio`**, heard or not. This is how wood and metal behave: `20–40%` for bells, bars and strings, `60–80%` for a tine that is only a short glint.
- **`Key > Mod`** (`0%` to `100%`, default `0%`): above C3 the modulators bend less and less, so high notes stay round instead of turning shrill. At `100%` the depth halves with every octave.
- **`Width`** (`0%` to `100%`, default `40%`): spreads **carriers** evenly from left to right across the stereo image (equal-power pan). `0%` sums all carriers to mono centre; `55–85%` creates wide stereo pianos, bells, and pads whenever the algorithm has 2 or more active carriers.
- **`Gain`** (`0%` to `100%`, default `60%`): overall output level of FM6 (in addition to the device header's `Output` trim, `−24` to `+24 dB`).

### `Envelope` tab
One shared ADSR envelope shapes all carriers (and, scaled by **`Env > Mod`**, all modulators), plus global pitch transposition:

- **`Attack`** (`0.001 s` to `5.0 s`, logarithmic; default `0.005 s`): linear fade-in time — `1–2 ms` for crisp tines, bells, and plucks; `60 ms` for brass swells; `0.6–2.5 s` for pads and risers.
- **`Decay`** (`0.005 s` to `8.0 s`, logarithmic; default `0.8 s`, `Init` `0.5 s`): fall from full peak to **`Sustain`**, in a straight line unless **`Curve`** is up.
- **`Curve`** (`0%` to `100%`, default `0%`): bends the Decay from a straight line to a natural fall, fast at first and then slower. Turn it up for plucks, pianos and bells.
- **`Sustain`** (`0%` to `100%`, default `60%`, `Init` `80%`): level held while a key stays down. Setting **`Sustain`** to `0%` lets every note ring out and die away naturally like a bell or marimba even if you hold the key.
- **`Release`** (`0.01 s` to `8.0 s`, logarithmic; default `0.3 s`, `Init` `0.2 s`): smooth exponential ring-out after you release a key.
- **`Pitch`** (`−24 st` to `+24 st`, default `0 st`): transposes all six operators together in semitones (`−12 st` for deep bells, `−24 st` for sub-heavy FM bass).
- **`Fine`** (`−50 ct` to `+50 ct`, default `0 ct`): global fine-tuning of all six operators together in cents.

*(Engine note: in **421Thalamus**, FM6 always runs at **2× oversampling** (`16`-sample latency, automatically aligned with the mix) so loud, bright high notes stay clean and free of aliasing; every knob glides smoothly in `~5 ms` on sounding voices, **`Algorithm`** crossfades over `10 ms` without clicking, and pitch bend + mod wheel are supported. In the **web engine**, FM6 switches between **1×** (`0` latency) and **2×** halfband anti-aliasing following **Settings > Project > High quality**, and live knob edits update sounding voices immediately.)*

## Built-in presets (17)

### Init (1)
- **Init** *(default)* — Pure single sine wave (`Stack`, `Op 1 = 100%`, `Env > Mod 0%`). Raise **`Op 2`** on the **`Level`** tab to start building an FM patch from scratch.

### Keys (5)
- **Electric piano** — Classic warm 3-pair FM electric piano (`Pairs`, `Op 2 = 14×` tine shimmer, `Op 5 = +6 ct` chorus, `Env > Mod 85%`, `Width 55%`, `C3–C5`).
- **Tine piano** — Crisper, faster-decaying tine piano (`Pairs`, `Op 2 = 7×`, `Op 3/5 = ±5 ct`, `Env > Mod 100%`, `Decay 1.4 s`, `C3–C5`).
- **Marimba** — Short, hollow wooden mallet (`Pairs`, `4×` and `10×` modulators, `Decay 0.5 s`, `Sustain 0%`, `C3–C6`).
- **Clav** — Plucky, biting FM clavinet with `3×` and `5×` modulators plus `Feedback 30%` on Pair 3 (`Pairs`, `Decay 0.25 s`, `C3–C5`).
- **Drawbar organ** — Six additive drawbars (`Organ`, ratios `0.5×, 1×, 2×, 3×, 4×, 6×`, `Env > Mod 0%`, `Vel > Mod 0%`, `Sustain 100%`, `C3–C5`).

### Bell (2)
- **Glass bell** — Shimmering 3-pair crystal bell with inharmonic ratios (`3.51×`, `1.41×`, `5.4×`), `Decay 4.0 s`, `Release 3.5 s`, `Width 60%` (`C4–C6`).
- **Tower bell** — Deep church bell an octave down (`Bell`, `Pitch −12 st`, ratios `2.4×`, `1.41×`, `3.5×`, `2.76×`, `Decay 5.0 s`, `Release 4.0 s`, `C3–C5`).

### Lead (2)
- **Brass** — Classic swelling FM brass (`Two towers`, `Attack 60 ms`, `Op 4 = +4 ct` unison warmth, `Env > Mod 60%`, `C3–C5`).
- **Soft lead** — Smooth, singing 3-op lead (`Stack`, `Op 3 = 2×`, `Env > Mod 30%`, `C4–C6`).

### Psytrance (1)
- **Psy lead** — Snappy, resonant 4-op FM acid/psy lead (`Stack`, `Op 2 = 70%`, `Op 3 = 45%` at `2×`, `Op 4 = 18%`, `Attack 3 ms`, `C4–C6`).

### Bass (2)
- **FM bass** — Clean, punchy 2-op FM bass two octaves down (`Stack`, `Pitch −24 st`, `Op 2 = 55%`, `Env > Mod 70%`, `Decay 0.3 s`, `C3–C4`).
- **Slap bass** — Punchy FM bass two octaves down with a snappy attack (`Pairs`, `Pitch −24 st`, `Env > Mod 100%`, `Decay 0.18 s`, `C3–C4`; raise **`Op 3`** slightly on the **`Level`** tab to bring in the `7×` slap-pop click from **`Op 4`**!).

### Pad (2)
- **Glass pad** — Wide, slow-blooming stereo pad (`Twin fans`, `Op 1/2 = ±8 ct`, `Op 4/5 = ±3 ct` an octave up, `Attack 0.6 s`, `Release 1.6 s`, `Width 85%`, `C3–C5`).
- **Feedback saw** — Rich, saw-like synth pad built from all six stacked operators driven by `Feedback 60%` (`Stack`, `Env > Mod 0%`, `C3–C5`).

### FX (2)
- **Metal hit** — Clangorous, long-ringing metallic impact (`Fan out`, ratios `1.4×` to `11.2×`, `Op 6 = 70%`, `Feedback 25%`, `Decay 1.2 s`, `Release 1.0 s`, `C3+`).
- **Metal riser** — Dense, detuned metallic build-up that swells over `2.5 s` (`Fan out`, `Feedback 45%`, `Attack 2.5 s`, `Width 80%` — hold a note into a drop).

## Three quick recipes (starting points)

1. **Lush lo-fi / neo-soul electric piano.** Load **`Keys > Electric piano`** (`Pairs`). Lower **`Op 2` Level** from `30%` to `18–24%` (drag right on box **`2`** in the diagram) for a softer, rounder tine, widen **`Op 5` Fine** to `+8` or `+10 ct` on the **`Fine`** tab for gentle stereo beating, and add subtle [Chorus / Flanger](chorus.md) (`Dimension` or `Chorus`, `Mix 25%`) plus warm [Space reverb](space-reverb.md).
2. **Tight house / UK garage "Lately" FM bass.** Start from **`Bass > FM bass`** (`Stack`, `Pitch −24 st`). Switch **`Op 2` Ratio** to `2.00×` (or `0.50×` for sub-octave growl), nudge **`Op 2` Level** to `55–70%`, pull **`Decay`** to `0.18–0.28 s` and **`Sustain`** to `25–45%`, and raise **`Env > Mod`** to `85–100%` so every eighth-note starts with a woody knock and settles into a clean sub fundamental. Add [Drive](drive.md) (`Tape`, `Mix 20%`) for extra warmth.
3. **Evolving psytrance FM squelch lead.** Load **`Psytrance > Psy lead`** (`Stack`). Raise **`Op 5`** and **`Op 6`** on the **`Level`** tab to `20–35%` so **`Feedback`** (`35–55%`) feeds all the way down the chain for screaming metallic harmonics, then automate **`Op 2` Level** (`25% → 85%`) across a 4-bar phrase and feed the track through [Auto Filter](auto-filter.md) and a dotted-eighth ping-pong [Echo delay](echo-delay.md).

## If it does not sound right
- **Turning `Op 2`–`Op 6` knobs has no effect (or sounds silent):** check the **six-operator diagram**! A modulator only changes the sound if the operator(s) below it all the way to the **`Out`** row have **`Level > 0%`**. For example, in **`1 Stack`**, **`Op 4`** is silent unless **`Op 3`**, **`Op 2`**, and **`Op 1`** are also turned up — and in **`2 Pairs`**, **`Op 4`** only bends **`Op 3`**.
- **Turning `Feedback` up does nothing:** **`Feedback`** applies specifically to **Operator `6`**. Make sure **`Op 6` Level** is above `0%` *and* that **`Op 6`**'s path reaches the bottom **`Out`** row (in **`1 Stack`**, that means **`Op 5`**, **`Op 4`**, **`Op 3`**, **`Op 2`**, and **`Op 1`** must all be above `0%`).
- **`Width` doesn't make the sound stereo:** **`Width`** pans the **carriers** (bottom row) apart from each other. Algorithms with only **one carrier** (**`1 Stack`** and **`5 Fan in`**) are mono by design — switch to **`2 Pairs`**, **`3 Two towers`**, **`4 Fan out`**, **`6 Organ`**, **`7 Bell`**, or **`8 Twin fans`** (with at least two carriers turned up), or follow FM6 with [Chorus / Flanger](chorus.md) or [Space reverb](space-reverb.md).
- **The tone sounds harsh, metallic, or out of tune on chords:** check the **`Ratio`** tab — non-integer ratios (`1.41×`, `2.76×`, `3.51×`) deliberately create bell-like inharmonic partials. Reset ratios to clean whole numbers (`0.50×`, `1.00×`, `2.00×`, `3.00×`, `4.00×`) for smooth chords, or lower modulator **`Level`**s.
- **High notes sound gritty or aliased in the web engine:** turn on **Settings > Project > High quality** (or use **View > Play Through 421Thalamus** in the desktop app, where FM6 always runs at **2× oversampling**) to eliminate harsh high-frequency foldback on bright FM settings.
- **Notes cut off too fast or ring forever:** check **`Envelope > Sustain`** and **`Release`**. Bell and mallet presets set **`Sustain`** to `0%` so notes die away on their own (`Decay`), whereas pads and bells with long **`Release`** (`1.6–4.0 s`) ring well past the end of each MIDI note.
