# Drum Bus: a plain-language guide

Drum Bus is an **all-in-one drum character and weight processor** built to make a whole drum group — or a single kick, snare, loop, or hi-hat track — feel dense, punchy, and unified. In one compact panel it combines an optional **fixed pre-compressor**, three-shape **Drive** (auto level-matched), upper-band **Crunch**, a smooth **Damp** low-pass, stereo-linked **Transients** shaping, a mono tuned sub-bass **Boom** resonator, clean **Output** trim, and parallel **Dry/wet** blending. It has **zero latency**, runs identically in both **421Thalamus** and the **web engine** (including exports, freezes, and bounces), and appears under **Colour & distortion** in the **Effects browser** and **＋ Add effect** menus (short mixer name: **`DrumBus`**).

*(Use Drum Bus for drum character, grit, punch, and sub weight; for rhythmic bus movement and pumping cohesion use [Glue Compressor](glue-compressor.md). Want independent 3-band Attack/Sustain control with look-ahead? Use [Transient Shaper](transient-shaper.md). Want standalone multi-curve saturation or 3-band distortion? Use [Drive](drive.md) or [Saturate](saturate.md). Want a playable sub-bass synth? Use [Sub](sub.md).)*

(Source of every name, range, and default below: `GDB`, `ND('dbus')`, `gdbBusCore`, `gdbBusDraw`, `gdbBusHnd`, and `FXMETA.dbus` in `index.html`, plus `al::gdb::Bus` in `native/engine/core/dev_gdb.h` and `fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While drums pass, two bars at the left show the level before and after the effect, the Boom's hill lights up when it rings, and the number in the corner is what the compressor takes away.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Drum Bus on a drum group or single drum track.** A fresh Drum Bus opens on **Drums > Warm bus** (`Drive 20%`, `Soft` shape, everything else off or neutral) for immediate gentle kit warmth. Open **Preset** at the top of the right panel for **9 starting points** across **Drums** and **Single drums**.
2. **Understand the signal flow:** audio runs in order through optional **Compressor** (`−16 dB`, `3:1`, `3 ms` / `120 ms`, `+3 dB`) → **Drive** (level-matched at `−12 dBFS`) → **Crunch** (highs above `1.5 kHz`) → **Damp** (`12 dB/oct` low-pass) → **Transients** → **＋ Boom** (tapped from the **dry mono input**, so heavy Drive or Damp never starves or distorts your sub ring) → **Output** → **Dry/wet**.
3. **Read the display from left to right:**
   - **Drive curve (left):** plots the live saturation transfer curve (`−1` to `+1`) in orange for your current **Drive** and **Shape** (`SOFT`, `MEDIUM`, or `HARD`). While drums play, a soft orange band widens across the curve to show the live input peak.
   - **Boom rings (upper right):** three concentric cyan rings that glow brighter whenever the sub resonator rings, labelled with **`BOOM <freq> HZ`**, the closest **musical note** (such as `B1`, `A1`, or `G1`), and the **Boom `%`**.
   - **Transients history (lower right):** a scrolling ~2.5-second orange trace around a centre `0 dB` line (`±12 dB`), rising above the line on attack boosts and dipping below it on cuts, labelled **`TRANSIENTS ±X%`**.
   - **Top bar (right):** shows the live **output peak** in **`dB`** at the top right, plus a cyan **`COMP X.X DB`** gain-reduction readout whenever **Compressor** is switched on.
4. **Switch between the four right-hand tabs:** **Drive** (`Drive`, `Shape`, `Crunch`, `Damp`), **Transients** (`Transients`, `Compressor`), **Boom** (`Boom`, `Boom freq`, `Boom decay`), and **Output** (`Output`, `Dry/wet`). Fortuan remembers your last open tab.

Tips:
- **Zero latency & true clean bypass:** Drum Bus adds **0 ms latency** (safe for live playing and tight drum tracking). With `Drive 0%` and the other stages off/neutral, audio passes through completely untouched.
- **Built-in Assistant workflows:** say *"put a drum bus on the drums"* or *"glue the drums"* in Fortuan's Assistant to audition Drum Bus automatically level-matched against your dry kit (and compared side by side with [Glue Compressor](glue-compressor.md)).

## Direct picture handles
- **Orange dot (`Drive`):** drag **up or down** on the left transfer-curve box to set **Drive** (`0–100%`).
- **Blue dot (`Boom`):** drag **left or right** over the cyan rings to tune **Boom freq** (`30–150 Hz`, watching the note readout) and **up or down** to set **Boom** amount (`0–100%`).

## What each control does, in sound terms

### Preset menu (top of right panel)
- **Preset**: 9 curated starting points across **Drums** and **Single drums** (listed below).

### `Drive` tab
- **Drive** (`0 to 100%`, default `20%`, dial + orange canvas dot): pushes up to **`+24 dB`** into the waveshaper while automatically **level-matching at `−12 dBFS`**, so drums grow thicker, denser, and more harmonically alive without jumping wildly in volume. Below `10%` it crossfades smoothly into full bypass; at `0%` it adds no colour at all.
- **Shape** (`Soft`, `Medium`, `Hard`, menu; default **`Soft`**): chooses the saturation curve:
  - **`Soft`**: smooth symmetric saturation (`tanh`) that adds warm odd harmonics and rounds off sharp drum spikes gently.
  - **`Medium`**: asymmetric saturation that adds warm **even harmonics** alongside odd ones (with an automatic `8 Hz` DC blocker) for vintage console and transistor bite.
  - **`Hard`**: steep smooth clipping that stays clean on quieter hits and clips loud peaks hard for aggressive punch and room-mic crunch.
- **Crunch** (`0 to 100%`, default `0%`, dial): isolates the upper frequencies **above `1.5 kHz`**, drives them hard (auto-level compensated), and blends that gritty high band back in. Gives snare wires, rimshots, claps, and cymbals crisp sizzle and presence without muddying the kick or sub-bass.
- **Damp** (`1000 to 20000 Hz`, default `20000 Hz` = off, dial): a smooth `12 dB/oct` low-pass filter sitting right after Crunch (bypassed above `19.9 kHz`). Roll it down to **`8–14 kHz`** to soften harsh cymbal fizz or tame high Crunch, or down to **`4–6 kHz`** for warm, dark lo-fi drum loops.

### `Transients` tab
- **Transients** (`−100% to +100%`, default `0%`, dial): stereo-linked dual-envelope transient shaper (`±12 dB` range, fading out cleanly below `−60 dBFS` so silence never pumps):
  - **Positive (`+1%` to `+100%`)**: lifts sharp drum attacks (kick beater, snare crack, hi-hat stick) while gently tucking down steady tails (up to `−3 dB`), making hits punch forward and feel tighter.
  - **Negative (`−1%` to `−100%`)**: softens sharp attack spikes while gently bringing up sustain and body (up to `+3 dB`), smoothing poky transients or pulling up room ambience.
- **Compressor** (`Off` / `On`, default `Off`, checkbox): switches in a fixed pre-drive bus compressor (**`−16 dB` threshold**, **`3:1` ratio**, **`6 dB` soft knee**, **`3 ms` attack**, **`120 ms` release**, **`+3 dB` make-up**) at the very start of the chain. Evens out dynamic drum hits before they reach Drive and Crunch; its live gain reduction appears as **`COMP X.X DB`** at the top of the display.

### `Boom` tab
- **Boom** (`0 to 100%`, default `0%`, dial + blue canvas dot up/down): adds a resonant, soft-limited **mono** sub-bass ring excited by the low end of the **dry input** (low-passed at `2 × Boom freq` so hi-hats and snares do not trigger it). Because Boom taps the untouched input and outputs strictly in mono, heavy Drive or Damp never distorts or starves it, and your low end stays dead-centre.
- **Boom freq** (`30 to 150 Hz`, default `60 Hz`, dial + blue canvas dot left/right): tunes the pitch of the Boom ring. Use the note name inside the cyan rings (`G1`, `A1`, `B1`, etc.) to lock the boom to your track's root note or fifth.
- **Boom decay** (`0 to 100%`, default `40%`, dial): controls how tightly tuned and long the Boom note rings after each kick hit. Lower settings (`15–35%`) add a short, tight sub thump; higher settings (`55–85%`) stretch into a sustained 808-style tail.

### `Output` tab
- **Output** (`−12 to +12 dB`, default `0 dB`, dial): clean wet level trim smoothed over `20 ms`, applied *before* **Dry/wet** (so `Dry/wet 0%` always matches the dry track regardless of Output). Use it to keep active and bypassed loudness matched.
- **Dry/wet** (`0 to 100%`, default `100%`, dial): smoothed `20 ms` parallel mix between the untouched dry drums (`0%`) and the full Drum Bus chain (`100%`). Pulling **Dry/wet** down to **`40–75%`** gives effortless parallel drum smash while keeping natural acoustic attack.

### Built-in presets (9)
- **Drums (6):**
  - **Warm bus** *(initial preset)* — `Drive 20%`, `Soft`. Gentle harmonic glue for a whole drum group.
  - **Punchy kit** — `Drive 30%`, `Transients +40%`, `Compressor On`. Levels the kit up front, adds warmth, and pushes attacks forward.
  - **808 boom** — `Drive 15%`, `Boom 45%`, `Boom freq 50 Hz` (`G1`), `Boom decay 60%`. Adds a tuned sub tail under the kick.
  - **Crushed room** — `Drive 70%`, `Hard`, `Crunch 50%`, `Damp 9000 Hz`, `Transients −30%`, `Dry/wet 70%`. Heavy parallel drive and upper-band grit softened at the top and blended under the dry kit.
  - **Tight and dry** — `Drive 25%`, `Transients −40%`, `Damp 14000 Hz`. Rounds off sharp peaks and softens bright highs.
  - **Lo-fi loop** — `Drive 55%`, `Medium`, `Crunch 30%`, `Damp 6000 Hz`, `Dry/wet 80%`. Asymmetric grit with dark tape-like damping for breakbeats and loops.
- **Single drums (3):**
  - **Kick weight** — `Drive 25%`, `Transients +20%`, `Boom 35%`, `Boom freq 55 Hz` (`A1`), `Boom decay 45%`. Extra click and tuned sub weight for a single kick channel.
  - **Snare crack** — `Drive 35%`, `Crunch 40%`, `Transients +50%`. Sharp attack and crisp snare-wire grit.
  - **Hats grit** — `Drive 30%`, `Hard`, `Crunch 60%`, `Damp 16000 Hz`, `Transients +20%`, `Dry/wet 60%`. Parallel metallic sizzle and snap on hi-hats without harsh piercing highs.

## Four quick recipes (starting points)

1. **Cohesive, punchy full drum group.** Put Drum Bus on your Drums group and load **Drums > Punchy kit** (`Drive 30%`, `Transients +40%`, `Compressor On`). Watch the cyan **`COMP`** readout so the pre-compressor works lightly (`2–5 dB`), dial **Drive** between **`20–35%`** in **`Soft`** or **`Medium`** shape, and use **Output** (typically `−2` to `−3 dB` when Compressor is on) to match bypassed loudness.
2. **Tuned 808-style weight under an acoustic or short kick.** Load **Drums > 808 boom** (or **Single drums > Kick weight**). Drag the **blue dot** sideways until the note inside the cyan rings matches your song's root note (for example **`55 Hz` / `A1`** or **`49 Hz` / `G1`**), then drag it up until the sub sits firmly beneath the kick (`25–45%`). Adjust **Boom decay** (`35–60%`) so each sub note clears cleanly before the next kick hits.
3. **Parallel crushed room & breakbeat energy.** Load **Drums > Crushed room** (`Drive 70%`, `Hard`, `Crunch 50%`, `Damp 9000 Hz`, `Dry/wet 70%`) on a drum bus or loop. Pull **Dry/wet** down to **`0%`** and slowly raise it to **`35–65%`** until the dry kit gains huge sustain, body, and grit without losing its crisp original punch.
4. **Snare crack or dark lo-fi drum loop.** On a dull snare, load **Single drums > Snare crack** (`Drive 35%`, `Crunch 40%`, `Transients +50%`) and roll **Damp** down to **`11–14 kHz`** if the top end gets too sharp. On a clean loop that needs vintage dust, load **Drums > Lo-fi loop** (`Medium` shape, `Damp 6000 Hz`) and sweep **Damp** to taste.

## If it does not sound right
- **The Boom clashes with my bassline or sounds out of tune:** check the note name inside the cyan **Boom** rings and drag the **blue dot** sideways until **Boom freq** matches your track's key (usually `41–65 Hz`, `E1–C2`).
- **The low end feels muddy or keeps building up on fast kicks:** lower **Boom decay** toward **`20–40%`** so each boom finishes before the next kick arrives, or lower **Boom** amount.
- **Crunch makes the cymbals or hi-hats sound too harsh or fizzy:** open the **Drive** tab and pull **Damp** down to **`10000–14000 Hz`**, or lower **Dry/wet** on the **Output** tab to blend in more dry highs.
- **Switching `Compressor` on made the track noticeably louder:** the fixed pre-compressor includes **`+3 dB` of make-up gain**. Open the **Output** tab and pull **Output** down by **`2–3 dB`** to keep a fair A/B comparison.
- **Negative `Transients` made the snare softer instead of drying up the room tail:** in Drum Bus, negative **Transients** softens sharp attacks and slightly lifts sustain (`+3 dB` max), while positive **Transients** lifts attacks and gently trims tails (`−3 dB` max). For deep tail shortening or gating without touching attack, use [Transient Shaper](transient-shaper.md) (turn **Sustain** down) or [Gate](gate.md).
- **Nothing changes when I turn up Boom on a hi-hat or high-passed snare track:** Boom is excited only by low frequencies below `2 × Boom freq` (`60–300 Hz`), so tracks with no low-end energy will not trigger it.
