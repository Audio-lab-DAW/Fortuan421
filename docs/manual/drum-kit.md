# Drum kit: a plain-language guide

Drum kit is Fortuan's **16-pad drum machine and beat slicer**. Every pad maps to a classic drum-machine MIDI note from **`C1` to `D#2`** (MIDI notes `36–51`, displayed in a 4×4 MPC-style grid) and can run any of **13 built-in synthesized drum voices**, a full stacked **[Kick Designer](kick-designer.md)** right beside the pads, or a sliced piece of your own audio (`Slice`). Every built-in kit keeps the exact same pad layout — Kick on `C1`, Rim on `C#1`, Snare on `D1`, Clap on `D#1`, Hats on `F#1`/`G#1`/`A#1`, Toms, Percussion, and Cymbals — so a beat you write plays cleanly on all **19 genre kits**. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Drums & percussion** in the **Instruments** browser.

*(Want to trigger drum pads live by beatboxing into your microphone? See [Mouth Kit](mouth-kit.md). For dedicated standalone drum designers, see [Kick Designer](kick-designer.md), [Snare Designer](snare-designer.md), [Clap Designer](clap-designer.md), [Hat Designer](hat-designer.md), and [Tom Designer](tom-designer.md); for struck melodic mallets, bells, handpans, log drums, and tuned percussion, see [Percussion](percussion.md); for slicing up to 64 hits across the keyboard or playing single/multisampled audio files, see [Sampler](sampler.md); for gluing and adding weight to a Drum kit bus, see [Drum Bus](drum-bus.md) and [Glue Compressor](glue-compressor.md); for ducking a bass track from just the Kick pad of a Drum kit, see [Volume Shaper](volume-shaper.md).)*

(Source of every name, range, default, and preset below: `PRESETS.drums`, `DTYPE`, `DPAR`, `DPL`, `defaultPads`, `padPlay`, `kitPlay`, `kitDev`, `DUKIT`, `PS2_DRUMS` / `KIT` / `kitPads`, `ftSlMake` / `ftSlPad`, `sbf` right-click menu, and `p1bDrum` in `index.html`, plus `al::inst::DrumKit` in `native/instruments/drumkit.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a genre kit from the top bar.** Adding a Drum kit track loads **Init > Default kit (house)** — a clean 909-style kit across all 16 pads. Open the **Preset** dropdown (or step through with **`‹`** / **`›`**) to switch between **19 genre kits** spanning House, Techno, Trance, Psytrance, Drum and bass, EDM, and Hip hop and trap. Because every kit keeps the same pad positions, you can audition whole kits live while your pattern plays.
2. **Tap any pad to hear and shape it.** Click a pad in the 4×4 grid to trigger it and load its settings in the right-hand editor (**Sound** type, **Tune**, **Decay**, **Tone**, **Level**, **Pan**). Click the small **`M`** badge in a pad's corner to mute or unmute it, or double-click the pad's name at the top of the right-hand panel to rename it (up to 18 characters). Pads flash briefly each time they are triggered during playback.
3. **Stack a full Kick Designer right inside the kit.** Click **＋ Kick designer** in the header (or change any pad's **Sound** menu to **`Kick designer`**). The full [Kick Designer](kick-designer.md) — with its draggable/drawable pitch and amplitude curves, five click types, and drive — opens directly beside the Drum kit whenever that pad is selected. *(The four Psytrance kit presets do this automatically on `C1`.)*
4. **Turn any audio loop into 16 playable pads.** Right-click an audio clip in the arrangement and choose **Slice…** (or click **To drum pads / Sampler…** inside **Slice & Rearrange**), then click **To pads**. Fortuan creates a new Drum kit with the first **16 slices** loaded onto **`Slice`** pads and optionally writes a MIDI clip that replays them in order. Right-click any **`Slice`** pad to run **Find similar samples** against your sample library.
5. **Plays smoothly across the whole DAW:**
   - **Piano Roll & Step Sequencer:** notes `C1`–`D#2` automatically show each pad's name and colour stripe instead of plain piano keys, and new step patterns open straight into 16-pad **Drums** mode.
   - **Automatic hi-hat choking:** triggering a **`Closed hat`** (or a new **`Open hat`**) cleanly chokes any ringing **`Open hat`** in `6 ms`, just like a real hi-hat pedal.
   - **Controllers & Ableton Push 1:** standard MIDI drum pad controllers (channel 10 from MIDI note `36`) trigger all 16 pads; on **Ableton Push 1**, the lower-left 4×4 pads play the kit and the top two rows become a 16-step sequencer for the currently selected pad.
   - **Single-pad ducking:** when you point [Volume Shaper](volume-shaper.md) (in **On notes of a track** mode) at a Drum kit track, its **Notes filter** lists your pad names so you can trigger ducking on **`Only Kick`** while ignoring snares and hats.

## Default 16-pad layout

Pads are arranged in classic 4×4 drum-machine order — **Row 1** (`C1`–`D#1`) at the bottom, **Row 4** (`C2`–`D#2`) at the top:

| Pad | Note (MIDI) | Default name | Sound type | Default tweaks (beyond `0 st`, `100%`, `50%`, `80%`, `C`) |
|---:|---|---|---|---|
| 1 | `C1` (`36`) | **Kick** | `Kick` | Kick preset: **House punch** |
| 2 | `C#1` (`37`) | **Rim** | `Rim` | — |
| 3 | `D1` (`38`) | **Snare** | `Snare` | — |
| 4 | `D#1` (`39`) | **Clap** | `Clap` | — |
| 5 | `E1` (`40`) | **Snare 2** | `Snare` | `Tune +2 st`, `Tone 80%` (brighter ghost/layer snare) |
| 6 | `F1` (`41`) | **Low tom** | `Tom` | `Tune −5 st` |
| 7 | `F#1` (`42`) | **Closed hat** | `Closed hat` | — |
| 8 | `G1` (`43`) | **Mid tom** | `Tom` | — |
| 9 | `G#1` (`44`) | **Pedal hat** | `Closed hat` | `Decay 55%`, `Tone 35%` (tight, darker foot chick) |
| 10 | `A1` (`45`) | **High tom** | `Tom` | `Tune +5 st` |
| 11 | `A#1` (`46`) | **Open hat** | `Open hat` | — |
| 12 | `B1` (`47`) | **Conga** | `Conga` | — |
| 13 | `C2` (`48`) | **Shaker** | `Shaker` | — |
| 14 | `C#2` (`49`) | **Crash** | `Crash` | `Level 60%` |
| 15 | `D2` (`50`) | **Cowbell** | `Cowbell` | — |
| 16 | `D#2` (`51`) | **Ride** | `Ride` | `Level 60%` |

*(Note: MIDI note `36`, the standard General MIDI Bass Drum note, is **`C1`** in Fortuan, as in Ableton Live. Some hardware manuals call it `C2`.)*

## What each control does, in sound terms

### Top bar
- **Preset** (`‹` / menu / `›`): chooses from **19 built-in kits** grouped by genre. Switching presets replaces all 16 pads with that kit's sounds and tuning (Undo restores your previous kit).
- **＋ Kick designer** *(shown whenever no pad is already a `Kick designer`)*: turns pad **`C1`** into a full **`Kick designer`** pad loaded with **`Psy · Zap`**, unmutes it, selects it, and opens the Kick Designer panel immediately to the right.
- **Change**: opens the Instrument Browser to audition or swap the Drum kit for another instrument on this track.

### 4×4 Pad Grid (left)
- **Click any pad**: auditions the pad immediately and selects it for editing on the right.
- **`M` corner button**: mutes or unmutes that pad individually without deleting its settings or MIDI notes — handy when you move the kick to its own [Kick Designer](kick-designer.md) track and keep the rest of the kit for snares, claps, and hats.
- **Right-click a `Slice` pad**: opens **Find similar samples** to search your loaded sample folders for hits with a matching timbre.

### Pad Editor (right)
- **Pad name** *(double-click to rename)*: custom label shown on the pad, in the Piano Roll, in the Step Sequencer, and in Volume Shaper's note filter (up to 18 characters). Switching **Sound** type automatically updates default names, while keeping any custom name you typed.
- **Sound** (15 pad types): chooses the voice engine running on the selected pad:
  - **`Kick`**: plays any of Fortuan's **47 visible Kick presets** (selected from the second dropdown that appears beside **Sound**; default **`House punch`**). Each new kick hit cleanly chokes the previous kick in `4 ms`.
  - **`Kick designer`**: embeds a complete editable [Kick Designer](kick-designer.md) inside the pad — select the pad to edit its pitch/amp curves, click layer, and drive in the panel directly to the right.
  - **`Snare`**: pairs a dual-oscillator dropping body (`185 Hz` + `330 Hz` triangle waves) with high-passed, upper-mid-boosted snare-wire noise (`190 ms` base decay).
  - **`Clap`**: fires three tightly staggered `11 ms` hand-clap bursts into a band-passed noise tail (`240 ms` base decay).
  - **`Rim`**: crisp, short (`35 ms` base) band-passed triangle + square stick click (`1650 Hz` + `480 Hz`).
  - **`Closed hat`**: six inharmonic metallic square oscillators blended with white noise through a steep high-pass and `10 kHz` band-pass (`55 ms` base decay). Automatically chokes any ringing **`Open hat`**.
  - **`Open hat`**: the same metallic-plus-noise hat engine with a long `420 ms` base decay; choked smoothly in `6 ms` whenever a **`Closed hat`** or another **`Open hat`** hits.
  - **`Shaker`**: soft-attack (`18 ms` swell) band-passed noise (`5–9 kHz`, `100 ms` base decay) for shuffling offbeat percussion.
  - **`Tom`**: warm, gently saturated sine pitch drop (`178.5 → 105 Hz` base, `340 ms` decay) plus a short low-passed beater thud.
  - **`Conga`**: tighter, higher-pitched sine drop (`445 → 330 Hz` base, `160 ms` decay) with a crisp band-passed hand-slap transient.
  - **`Cowbell`**: classic 808-style pair of detuned square waves (`587 Hz` and `845 Hz`) through an `800 Hz` band-pass with a snappy `30 ms` attack accent into a `280 ms` metallic ring.
  - **`Crash`**: sweeping high-passed metallic oscillator bank and bright noise wash (`4 ms` attack, `1.6 s` base decay).
  - **`Ride`**: focused, higher-pitched metallic shimmer and ping (`1.2 s` base decay).
  - **`Slice`**: plays a slice from an audio clip (created via **Slice audio > To pads** or **Slice & Rearrange > To drum pads / Sampler…**) with smooth `2 ms` fade-in and `6 ms` fade-out so chops never click. *(Choosing `Slice` manually on a blank pad stays silent because no audio buffer is attached yet.)*
  - **`Empty`**: silences and disables the pad.
- **Kick preset** *(shown only when **Sound** is **`Kick`**)*: selects from **47 Kick presets** grouped by genre (Psytrance, Trance, Techno, House, EDM, Hardstyle, Drum and bass, Hip hop and trap, FX).
- **Tune** (`−24 st` to `+24 st`, 1-semitone steps, default `0 st`): shifts the pad's pitch up or down by up to two octaves. On **`Kick`** and **`Kick designer`**, it transposes the kick's base pitch; on **`Slice`**, it speeds up or slows down playback cleanly by semitones; on hats, cymbals, claps, and shakers, it shifts the metallic oscillator frequencies or band-pass centre.
- **Decay** (`20%` to `400%`, default `100%`): scales how long the pad rings. Pull down (`35–70%`) for tight, clipped psytrance hats, snappy techno claps, and crisp ghost snares; push up (`130–250%`) for big-room crashes, long lo-fi tails, or booming toms. On **`Slice`**, values below `100%` shorten the slice from its end (down to `5%` of the slice length); values above `100%` stop at the slice's natural end. On **`Kick`** and **`Kick designer`**, kick length is capped at `2.5 s`.
- **Tone** (`0%` to `100%`, default `50%`): shapes brightness and attack character:
  - On **`Kick`**: scales the attack **Click** level from `30%` (dark, round) up to `170%` (sharp, clicky).
  - On **`Snare`**, **`Closed hat`**, **`Open hat`**, **`Crash`**, **`Ride`**: sweeps the high-pass (and snare crispness peak) higher as you turn up — lower for dusty vintage warmth, higher for sizzling modern top end.
  - On **`Clap`**, **`Rim`**, **`Shaker`**, **`Conga`**: sweeps the band-pass filter from dark/hollow (`0%`) to sharp/airy (`100%`).
  - On **`Tom`**: opens the low-pass filter on the stick-attack transient (`1.2–4.2 kHz`).
  - On **`Cowbell`**: shifts the resonator band in **421Thalamus** (`550–1050 Hz` base); ignored in the web engine.
  - On **`Kick designer`** and **`Slice`**: not used (shape a stacked Kick designer's **Click** directly in its panel on the right).
- **Level** (`0%` to `100%`, default `80%`; `60%` on Crash and Ride): balances each pad inside the kit. Overall kit volume is controlled by the track fader in the mixer (and can be automated via the instrument's `Level` parameter in 421Thalamus).
- **Pan** (`L100` to `C` to `R100`, default `C`): places the pad anywhere across the stereo field. Keep **Kick** and main **Snare** dead centre (`C`), then spread **Hats**, **Toms**, **Conga**, **Shaker**, **Crash**, and **Ride** slightly left and right (`L25` to `R35`) for an instant wide drum stage.

## Built-in kit presets (19)

- **Init (1):**
  - **Default kit (house)** — Clean 909-style house kit with **House punch** kick and balanced pads. Great starting point.
- **House (3):**
  - **Deep house, soft** — Round deep-house kick with longer, darker pads (`118–124 BPM`).
  - **Tech house** — Short tech-house kick, brighter and tighter pads, forward conga and rim (`124–128 BPM`).
  - **Deep and long** — Default kit tuned `−3 st` lower and `1.5×` longer with a **Deep sub** kick.
- **Techno (3):**
  - **Peak time techno** — Punchy techno kick, dry clap, tight bright hats, low-tuned toms, and prominent ride (`128–135 BPM`).
  - **Hard techno** — Distorted kick with shorter, brighter, lower-pitched pads (`140–150 BPM`).
  - **Tight and dry** — Default kit tightened to `60%` decay with the **Techno 909** kick.
- **Trance (1):**
  - **Uplifting trance** — Punchy trance kick, brighter and higher pads, long clap, short roll-ready snare, extended crash (`136–140 BPM`).
- **Psytrance (4)** *(all four stack an editable **Kick designer** on `C1`)*:
  - **Full-on 145** — Short G-tuned Kick designer that clears before the first 16th bass note, bright short hats, 909-style snare + bright clap for 2 & 4, tight fill toms (`145 BPM`).
  - **Forest and dark 150** — Ultra-short clicky Kick designer, razor-short bright hats, darker snare, deep toms (`148–160 BPM`).
  - **Progressive psy 138** — Rounder Kick designer for offbeat/galloping bass, slightly lower and longer pads, open hats and shaker (`134–140 BPM`).
  - **Goa 140** — Soft analog-style Kick designer on E, warm snare and clap, longer toms and cowbell (`138–145 BPM`).
- **Drum and bass (1):**
  - **Drum and bass** — Short punchy kick, everything tuned up (`+4 st`) and tighter, snappy high main snare, ultra-bright **Snare 2** for ghost notes, shimmering ride (`170–176 BPM`).
- **EDM (2):**
  - **Big room** — Long driven big-room kick, bigger clap, long crash, slightly lower pads (`126–130 BPM`).
  - **Bright and snappy** — Default kit tuned `+2 st` higher, brighter, and shorter with the **Big room** kick.
- **Hip hop and trap (4):**
  - **Lo-fi hip hop** — Boom-bap kick, much darker (`−35%` tone), pitched down `−5 st`, longer tails, prominent rim and shaker (`70–90 BPM`).
  - **Dark and low** — Default kit pitched `−2 st` darker with the **Lo-fi thump** kick.
  - **Trap kit** — Default kit slightly longer and lower with the **Trap 808** kick.
  - **Modern trap** — **Trap 808** kick with brighter, shorter, higher pads and fast roll-ready closed/pedal hats (`130–150 BPM` half-time).

## Four quick recipes (starting points)

1. **Psytrance or techno top-loop kit (alongside a standalone Kick track).** Load **Psytrance > Full-on 145** (or **Techno > Peak time techno**) and click **`M`** on pad **`C1` (Kick)** so your dedicated [Kick Designer](kick-designer.md) track owns the low end. Pan **Closed hat** (`F#1`) to `L18`, **Pedal hat** (`G#1`) to `R14`, **Open hat** (`A#1`) to `R22`, and **Shaker** (`C2`) to `L28`. Program 16th-note hats with varying velocities, layer **Snare** (`D1`) and **Clap** (`D#1`) on beats 2 and 4, and add a gentle **Pro EQ** high-pass around `160 Hz` so nothing clashes with the kick and bass.
2. **One-track beat with a custom sculpted kick.** Start from **Init > Default kit (house)** and click **＋ Kick designer** in the header. Shape the kick's pitch dive and click in the Kick Designer panel on the right until it locks with your bassline. Next, select **Snare 2** (`E1`), pull **Decay** down to `45%` and **Level** to `40%`, and place quiet ghost notes on offbeat 16ths around your main snare for an instant rolling groove.
3. **Chopped breakbeat or vocal slices on 16 pads.** Drag a drum loop or vocal phrase onto an audio track, right-click the clip, choose **Slice…**, pick **Hits** (or **The beat grid > Every 1/8**), and click **To pads**. Fortuan creates a Drum kit with each hit on its own **`Slice`** pad (`C1`–`D#2`). Now select individual slice pads to pitch a snare hit up **`+2 st`**, tighten a muddy tail with **Decay `55%`**, pan percussion slices left and right, or mute slices you do not want in the loop.
4. **Warm dusty lo-fi pocket kit.** Load **Hip hop and trap > Lo-fi hip hop**, lower **Closed hat** **Tone** to `25%`, nudge **Snare** **Tune** to `−3 st`, and add [MIDI Toolkit](midi-toolkit.md) **before** the Drum kit (with **Scale** set to **No scale (off)**!) using `Humanize 8–12 ms` and `Vel random 12`. Follow the Drum kit with [Drum Bus](drum-bus.md) (`Soft` drive `20%`, `Damp` `6 kHz`, light `Boom`) or [Glue Compressor](glue-compressor.md) (`4:1`, `10 ms` attack, `Auto` release, `2–3 dB` needle swing) for cohesive vintage glue.

## If it does not sound right
- **Notes outside `C1`–`D#2` are silent (or play a generic tom):** Drum kit's 16 pads live strictly on **`C1`–`D#2`** (MIDI `36–51`). In **421Thalamus**, notes outside that range stay silent; in the web engine they fall back to a basic built-in drum synth. Keep your drum MIDI notes between `C1` and `D#2`.
- **The on-screen Keyboard Piano's `Pads` tab is silent (or plays low toms):** the Keyboard Piano window's **Pads** mode currently sends notes two octaves below `C1` (`MIDI 12–27`). Until that is fixed, trigger the Drum kit by clicking pads directly on the Drum kit panel, using **Piano** / **QWERTY** mode at octave **`C1`**, or playing a MIDI pad controller / Ableton Push 1.
- **Several genre kits sound like they have the same kick in 421Thalamus:** on plain **`Kick`** pads, 421Thalamus currently recognises the 10 core kick presets (`House punch`, `Techno 909`, `Big room`, `Trap 808`, `Deep sub`, `Lo-fi thump`, `Hardstyle`, `Melodic techno`, `Psy · Zap`, `Psy · Rolling`) and falls back to `House punch` for newer kick presets (`Deep house, soft`, `Tech house`, `Peak time techno`, `Hard techno`, `Uplifting trance`, `Drum and bass`, `Lo-fi hip hop`). Switch pad **`C1`** to **`Kick designer`** (click **＋ Kick designer** and pick your kick preset in the Kick Designer panel on the right) to hear every kick preset identically in 421Thalamus.
- **My Open hat cuts off early:** that is intentional hi-hat choking — any **`Closed hat`** (including **Pedal hat**) or retriggered **`Open hat`** chokes a ringing **`Open hat`** in `6 ms`. If you want a cymbal that rings out freely over closed hats, use a **`Ride`** or **`Crash`** pad instead.
- **Turning `Tone` on a `Kick designer` or `Slice` pad does nothing:** **`Tone`** shapes the synthesized drum voices and plain **`Kick`** pads' click level. For a stacked **`Kick designer`** pad, adjust **Click** and **Drive** in its panel on the right; for a **`Slice`** pad, place [Pro EQ](pro-eq.md) or [Low-pass filter](low-pass-filter.md) after the Drum kit.
- **All my drum hits play the wrong pads after adding MIDI Toolkit:** [MIDI Toolkit](midi-toolkit.md) defaults to **Lock to C minor**, which shifts drum notes onto scale pitches. Set MIDI Toolkit's **Scale** to **No scale (off)** whenever you use it on a Drum kit track.
