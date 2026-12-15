# Prism: a plain-language guide

Prism is a **frequency-dispersion effect** that smears a sound in time by frequency without changing its volume balance. Just as a glass prism splits a beam of white light into colours, Prism passes audio through up to **256 all-pass stages** so different frequencies arrive at different moments: a sharp click turns into a falling or rising **laser chirp**, a kick or snare gains a tight sculpted snap, a bass gets sweeping liquid phase motion, and pads dissolve into watery or glassy haze. It has **zero latency**, runs in **421Thalamus** (the Fortuan desktop app's native engine), and sits under **Tone** in the **Effects browser** and **＋ Add effect** menus (short mixer name: **`Prism`**; Command Palette: **`Add Prism to the selected track`**).

*(Prism plays in **421Thalamus** only: turn on **View > Play Through 421Thalamus** in the desktop app. When 421Thalamus is off — or in the web version — Prism lets your audio pass through untouched and displays a notice at the bottom of its screen. For struck, plucked, or bowed physical modal tones, see [Resonant Matter](resonant-matter.md); for waveguide strings and wind tubes, see [Filament](filament.md); for tuned delay-line ringing pitches, see [Comb and Resonator](comb.md); for sweeping frequency notches, see [Phaser](phaser.md); for pitch-shifted or granular haze, see [Clouds](clouds.md) or [Blur](blur.md).)*

(Source of every name, range, default, and preset below: `PHY`, `PHYPRI`, `PHYPRESETS.prism`, `phyPrismPaint`, and `phyReg({type:'prism'...})` in `index.html`, `docs/physical-devices.md` section 1, `docs/physical-dsp.md` section 1, `docs/physical-presets.json`, and `al::prism::Prism` in `native/engine/core/dev_prism.h` + `native/instruments/phy_kit.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Prism on drums, percussion, bass, or synths.** A fresh Prism opens on **Basics > Default** (`32 stages`, `Pitch 800 Hz`, `Spread 50%`, `Direction: Down`, `Mix 100%`), giving an immediate short laser chirp on sharp clicks and hits (about `7 ms` of delay at `800 Hz`, peaking around `13 ms` in the `200–400 Hz` range). Open **Preset** for **11 starting points** (**Basics** + **10 Starting points**).
2. **Understand how dispersion works:** every stage is an **all-pass filter** — it keeps every frequency at the exact same loudness while bending its phase so some frequencies are delayed more than others. In **`Down (highs first)`**, highs arrive right away and lows lag behind (a falling zap). In **`Up (lows first)`**, lows arrive first and highs lag behind (a rising chirp or bright smear).
3. **Follow the signal path:** `Input` → **Band** split (`All`, or `Lo` / `Mid` / `Hi` via `24 dB/oct` Linkwitz–Riley crossovers; the unchosen part bypasses cleanly) → **Transient** gate (`0–100%`, optionally routing only sharp hits into the chain while keeping the body dry) → **＋ Feedback** (with **Tone** low-pass) → **All-pass chain** (`Stages`, `Pitch`, `Spread`, `Direction`, and optional tempo-synced **Sweep**) → **＋ dry bypassed part** → **Mix** → `Output`.
4. **Read the display:**
   - **Prism fan (top half):** a white beam enters the glass triangle from the left and fans out into **32 coloured rays** from **30 Hz** (warm red-orange at the top) to **16 kHz** (cool blue at the bottom). Each ray's length shows its delay relative to the peak delay, and its brightness follows **Mix**. Raising **Feedback** above `2%` draws up to **3 fading echo copies** behind the fan.
   - **Group-delay curve (bottom half):** plots the exact **Delay by frequency (Hz)** from `30 Hz` to `16 kHz` (labelled `100`, `1k`, `10k`) against `0` to peak **`ms`**. While 421Thalamus plays, the curve updates live — including during a tempo-synced **Sweep**.
   - **Top readouts:** **`<N> stages · highs first`** (or **`lows first`**) on the left, and live **`In <x> dB   Out <y> dB`** levels on the right while 421Thalamus is running.
5. **Fold sections you are not using:** the controls are grouped into six columns — **Prism** (always open) plus **Chain**, **Feedback**, **Sweep**, **Split**, and **Transient**. Click any section title to collapse or reopen that column; Fortuan remembers your folded layout.

Tips:
- **Zero latency & true unity bypass:** Prism adds **0 ms latency** (no look-ahead, even with **Transient** at `100%`), so it is safe for live playing. At **`0 stages`**, audio passes through completely untouched even when a **Band** split is active.
- **Click-free automation & sweeps:** **Pitch** and **Spread** glide smoothly over `30 ms`, and changing **Stages** or hitting a **Sweep** cycle reset smoothly cross-fades over `20 ms` between two internal chains so there are no pops or clicks.

## What each control does, in sound terms

### Preset menu (top of device)
- **Preset**: **11 built-in presets** — `Default` under **Basics** plus **10 Starting points** (listed below).

### `Prism` column (always open)
- **Mix** (`0 to 100%`, default `100%`, dial): parallel blend between the untouched dry track (`0%`) and the dispersed wet signal (`100%`). Pulling **Mix** down to `40–70%` layers a laser chirp, spring drip, or glassy sheen over the original punch without losing clarity.
- **Band** (`All`, `Lo`, `Mid`, `Hi`, menu; default **`All`**): selects which frequency band enters the all-pass chain, using `24 dB/oct` Linkwitz–Riley crossovers at **Split low** and **Split high**:
  - **`All`**: smears the full frequency range.
  - **`Lo`**: smears only lows below **Split low**; mids and highs pass through untouched.
  - **`Mid`**: smears only the band between **Split low** and **Split high** — great for keeping sub-bass tight and hi-hats crisp while adding movement to a Reese bass or synth.
  - **`Hi`**: smears only highs above **Split high** — ideal for adding tiny psytrance chirps to hi-hats or percussion tops while leaving kicks and bass solid.

### `Chain` column
- **Stages** (`0 to 256 stages`, default `32 stages`, dial): how many all-pass dispersion steps the sound passes through (built internally as `round(Stages / 2)` second-order sections, so `0` is pure bypass and `256` is the maximum `128`-section smear).
  - **`16–48 stages`**: tight clicks, drum punch, and subtle laser edge (`~2–15 ms` smear).
  - **`64–128 stages`**: bold laser zaps, spring drips, and underwater washes.
  - **`160–256 stages`**: extreme liquid stretching and long rising chirps (especially helpful in **`Up`** direction).
- **Pitch** (`30 to 12000 Hz`, logarithmic, default `800 Hz`, dial): the centre frequency of the smeared band. Lower settings (`80–400 Hz`) focus the smear on kicks and bass weight; mid settings (`500–2500 Hz`) create classic vocal/laser zaps; high settings (`3000–6000 Hz`) target snares, hats, and metallic clicks.
- **Spread** (`0 to 100%`, default `50%`, dial): how wide the smeared band is around **Pitch**, from a tight **`0.25`-octave** cluster (`0%`) up to **`8` octaves** (`100%`; the default `50%` spans `4` octaves, e.g. `200–3200 Hz` around `800 Hz`). Narrow **Spread** concentrates delay sharply around **Pitch** for a focused pitchy chirp; wide **Spread** stretches a broad sweep of frequencies smoothly.
- **Direction** (`Down (highs first)`, `Up (lows first)`, menu; default **`Down (highs first)`**): chooses which end of the spectrum arrives first:
  - **`Down (highs first)`**: highs arrive immediately and lower frequencies arrive progressively later, turning sharp hits into classic **falling laser zaps**.
  - **`Up (lows first)`**: lows arrive first and higher frequencies trail behind, creating **rising chirps** and bright, airy smears. Because upper octaves span far more Hertz than low octaves, **`Up`** needs more **Stages** (often `128–200+`) to produce the same peak delay as **`Down`**.

### `Feedback` column
- **Feedback** (`0 to 95%`, default `0%`, dial): sends the output of the all-pass chain back to its input (through a short `32`-sample loop plus the chain's own delay), making each chirp repeat and stretch into a **spring-tank drip**, watery shimmer, or sci-fi metallic tail. Always stable — even at `95%`, the tail decays safely without running away.
- **Tone** (`500 to 20000 Hz`, logarithmic, default `8000 Hz`, dial): a gentle low-pass filter (`6 dB/oct`) sitting inside the feedback loop. Lowering **Tone** (`1500–5000 Hz`) darkens each repeat into an organic spring or underwater echo; raising it (`10000–16000 Hz`) keeps repeats bright and glassy. *(Only audible when **Feedback** is above `0%`.)*

### `Sweep` column
- **Sweep** (`Off`, `1/16 bar`, `1/8 bar`, `1/4 bar`, `1/2 bar`, `1 bar`, `2 bars`, `4 bars`, menu; default **`Off`**): locks a repeating downward pitch sweep to your song's tempo and bar grid. At the start of each cycle, the smeared band starts at **Pitch**, falls smoothly by **Sweep depth** octaves, and resets cleanly on the next cycle boundary.
- **Sweep depth** (`0.0 to 6.0 oct`, default `2.0 oct`, dial; dimmed when **Sweep** is `Off`): how far **Pitch** sweeps downward over each cycle — from subtle `1–2 oct` phase motion on basses to dramatic `4–6 oct` rhythmic laser dives.

### `Split` column *(dimmed when `Band` is `All`)*
- **Split low** (`40 to 1000 Hz`, logarithmic, default `150 Hz`, dial): crossover frequency between **Lo** and **Mid** (active in **`Lo`** and **`Mid`** modes).
- **Split high** (`1000 to 12000 Hz`, logarithmic, default `3000 Hz`, dial): crossover frequency between **Mid** and **Hi** (active in **`Mid`** and **`Hi`** modes).

### `Transient` column
- **Transient** (`0 to 100%`, default `0%`, dial): routes only the sharp attack of each hit through the all-pass chain (using a stereo-linked fast/slow detector with an `8 ms` release), while the sustained body and tail pass through dry. At **`0%`**, the whole signal is dispersed; at **`100%`**, kicks, snares, and hats get a crisp chirped front edge without muddying their body or room tail.

### Built-in presets (11)
- **Basics (1):**
  - **Default** — `32 stages`, `Pitch 800 Hz`, `Spread 50%`, `Down`, `Mix 100%`. Thirty-two stages around `800 Hz`: a plain, short laser on a click.
- **Starting points (10):**
  - **Laser Down** — `96 stages`, `Pitch 2400 Hz`, `Spread 70%`, `Down`, `Mix 100%`. Classic falling sci-fi zap where highs arrive first.
  - **Laser Up** — `192 stages`, `Pitch 1500 Hz`, `Spread 45%`, `Up`, `Mix 100%`. The reverse: lows arrive first for a rising chirp (`~34 ms` peak delay).
  - **Kick Punch** — `20 stages`, `Pitch 110 Hz`, `Spread 40%`, `Down`, `Transient 100%`, `Mix 70%`. Smears only the attack into a tight falling click on top of a kick while keeping the sub body dry.
  - **Snare Crack** — `48 stages`, `Pitch 3500 Hz`, `Spread 60%`, `Down`, `Transient 100%`, `Mix 60%`. Adds a bright laser snap to the snare hit while the body stays clean.
  - **Spring Drip** — `160 stages`, `Pitch 4200 Hz`, `Spread 45%`, `Down`, `Feedback 55%`, `Tone 5000 Hz`, `Mix 50%`. Repeating chirps that mimic a surf-guitar spring reverb drip.
  - **Reese Motion** — `64 stages`, `Pitch 600 Hz`, `Spread 55%`, `Up`, `Feedback 35%`, `Tone 3500 Hz`, `Sweep 1 bar`, `Sweep depth 2.0 oct`, `Band Mid` (`150–3000 Hz`), `Mix 60%`. Slow tempo-locked phase movement across the mids of a bass, leaving the sub untouched.
  - **Psy Tick** — `24 stages`, `Pitch 5000 Hz`, `Spread 25%`, `Down`, `Band Hi`, `Transient 100%`, `Mix 80%`. Tiny high-band laser chirp on every hi-hat or percussion tick.
  - **Underwater** — `128 stages`, `Pitch 500 Hz`, `Spread 85%`, `Down`, `Feedback 40%`, `Tone 1800 Hz`, `Mix 70%`. Long `~200 ms` wide-band dispersion with dark feedback for submerged liquid textures.
  - **Zap Sweep 1/4** — `96 stages`, `Pitch 5000 Hz`, `Spread 50%`, `Down`, `Feedback 20%`, `Tone 9000 Hz`, `Sweep 1/4 bar`, `Sweep depth 4.0 oct`, `Mix 100%`. Pitch dives 4 octaves every quarter-bar for rhythmic psytrance and techno zaps.
  - **Glass Smear** — `200 stages`, `Pitch 2500 Hz`, `Spread 60%`, `Up`, `Feedback 25%`, `Tone 14000 Hz`, `Mix 45%`. Wide, bright, lows-first crystalline haze blended in parallel.

## Four quick recipes (starting points)

1. **Psytrance / techno laser punch on kicks or snares.** Drop Prism on a kick or snare and load **Starting points > Kick Punch** (for kicks) or **Snare Crack** (for snares). Keep **Transient** at **`100%`** so the drum body never gets loose or hollow, sweep **Pitch** (`80–250 Hz` on kicks, `2000–4500 Hz` on snares) to tune the chirp, and pull **Mix** (`35–75%`) until the snap sits naturally on the front of the hit.
2. **Moving mid-range texture on a Reese or psy bass.** Load **Starting points > Reese Motion** (`Band: Mid`, `Split low 150 Hz`, `Split high 3000 Hz`, `Sweep: 1 bar`). Because **Band** is **`Mid`**, your sub below `150 Hz` stays rock-solid and mono-tight while the mid harmonics swirl smoothly every bar. Try **`2 bars`** or **`4 bars`** for slower build-ups, and raise **Feedback** (`30–55%`) for more liquid squelch.
3. **Surf spring drip or sci-fi dub splashes.** Load **Starting points > Spring Drip** (`160 stages`, `Feedback 55%`, `Tone 5000 Hz`, `Mix 50%`) on a percussion bus, rimshot, or guitar pluck. Raise **Feedback** toward **`65–80%`** for longer ringing drips, lower **Tone** (`2500–4000 Hz`) for warmer vintage tank darkness, or switch **Direction** to **`Up`** for eerie reverse-like droplets.
4. **Rhythmic quarter-bar laser chops on hi-hats or percussion loops.** Load **Starting points > Zap Sweep 1/4** (`96 stages`, `Pitch 5000 Hz`, `Sweep 1/4 bar`, `Sweep depth 4.0 oct`) on a percussive loop. If the low end gets busy, set **Band** to **`Hi`** (and adjust **Split high** around `2000–3500 Hz`) or dial **Transient** up to **`70–100%`** so only the hits zap while the background groove stays tight.

## If it does not sound right
- **I do not hear any effect at all:** check the bottom of Prism's display. Prism runs only in **421Thalamus** (the desktop app). Turn on **View > Play Through 421Thalamus**, and check that **Stages** is above `0` and **Mix** is above `0%`.
- **Direction `Up (lows first)` sounds much subtler than `Down` at the same knob positions:** highs span many more Hz per octave than lows, so spreading stages upward creates a shorter peak delay per stage. Raise **Stages** toward **`128–220`** (as in **Laser Up** or **Glass Smear**) and narrow **Spread** (`40–60%`) to make rising chirps stand out clearly.
- **Turning `Tone` does not change the sound:** **Tone** only filters the signal inside the **Feedback** loop. Raise **Feedback** above `0%` first.
- **Turning `Split low` or `Split high` does not change the sound:** those crossovers are only active when **Band** is set to **`Lo`** (`Split low`), **`Mid`** (both), or **`Hi`** (`Split high`). On **`All`**, the full spectrum goes straight into the chain.
- **Raising `Transient` made the effect disappear on a pad or drone:** **Transient** only feeds sharp level jumps into the chain. Smooth sustained pads have few sharp transients, so keep **Transient** at **`0%`** (or low) for continuous sounds.
- **My kick's sub-bass feels looser or lost its punch:** set **Transient** to **`80–100%`** so only the beater click is smeared (as in **Kick Punch**), or switch **Band** to **`Mid`** or **`Hi`** so the sub below **Split low** bypasses the chain completely.
- **CPU rises when stacking many Prisms at `256 stages`:** CPU scales directly with **Stages** (around `0.4%` of a core at `32 stages` up to `~3.1%` at `256 stages` at `48 kHz`). Use lower **Stages** (`20–96`) when a subtle chirp is all you need.
