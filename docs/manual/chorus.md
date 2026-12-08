# Chorus / Flanger: a plain-language guide

Chorus / Flanger is a four-in-one stereo modulation effect: **Chorus** for warm 80s doubling, **Ensemble** for lush 3-voice string-machine swirl, **Flanger** for resonant jet sweeps and metallic combs, and **Dimension** for subtle 4-voice studio widening. It includes tempo-synced or free LFO rates, **Sine** and **Triangle** sweep shapes, positive and negative **Feedback**, stereo **Width**, and **Wet low cut / high cut** tone filters so you can widen leads and pads while keeping the bass clean and mono. It runs with zero latency in both 421Thalamus and the web engine and sits in the **Modulation** group of both the Effects browser and the track Add Effect menu.

*(Want swirling all-pass phase notches instead of delay-line sweeps? Use Phaser. Want tempo-locked volume, filter, or pan patterns? Use LFO Shaper. Want a dedicated mono-bass / 4-band stereo width tool without pitch movement? Use Stereo Imager.)*

(Source of every name, range, and default below: the Chorus / Flanger panel, presets, display, and `al-chorus` worklet in `index.html`, and the native engine in `native/engine/core/dev_modulation.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or drag on the display.** A newly added Chorus / Flanger loads **Chorus > Classic chorus** (`Mode: Chorus`, `Rate: 0.60 Hz`, `Depth: 45%`, `Delay: 10.0 ms`, `Feedback: 0%`, `Width: 85%`, `Mix: 50%`) for instant stereo thickening. Open **Preset** for 24 starting points across five groups, or drag the four coloured dots right on the canvas.
2. **Read the two-pane display:**
   - **Delay sweep curves (left, `delay`):** plots two full LFO cycles for each voice — **1 voice (green)** in Flanger, **2 voices (green, cyan)** in Chorus, **3 voices (green, cyan, purple)** in Ensemble, and **4 voices (green, cyan, purple, orange)** in Dimension. Glowing dots ride along the curves in real time, and the bottom-right readout shows base delay, live rate in Hz, and active mode (e.g., `10 ms · 0.60 Hz · chorus`).
   - **Stereo stage (right, `L`–`R` arc):** shows a steady white dot at the bottom for the centre dry signal and glowing coloured voice orbs fanning out between **L** and **R** as **Width**, **Depth**, and output level move them, with **`wet <Mix>%`** printed underneath.
3. **Closed rail by default:** because Chorus / Flanger has 8 continuous controls, a newly added device opens with the side rail collapsed and a compact hover dock along the bottom. Click the **eye** button at top right to open the full side rail (where **Mode**, **LFO**, **Rate sync**, **Wet low cut**, and **Wet high cut** live), or switch the device menu to **On the picture** to place **Rate**, **Depth**, **Delay**, **Mix**, and **Feedback** right next to their canvas handles.

Tips:
- **Keep your low end tight:** raise **Wet low cut** to **`150–350 Hz`** on synths, basses, or group buses so the sub frequencies stay completely untouched in mono while only the mids and highs spread wide.
- **Finding the widest stereo setting per mode:** **Width** shifts the right channel's LFO phase relative to the left (up to half a cycle at `100%`). In **Flanger** (1 voice) and **Ensemble** (3 voices), **`100%`** gives the widest spread. In **Chorus** (2 voices spaced half a cycle apart), `0%` and `100%` line up the same two phases on both sides — **`50%`** gives the widest stereo image. In **Dimension** (4 voices a quarter-cycle apart), `50%` and `100%` likewise align the four phases — **`25%`** or **`75%`** gives the widest stereo spread.
- **Always keeps a dry anchor:** even at **`Mix 100%`**, half of the dry signal (`−6 dB`) stays blended with the wet voices so the effect stays grounded in the mix rather than detaching completely.

## Direct picture handles
You can shape the core modulation sound straight on the canvas with four draggable dots:
- **Cyan dot (inside the delay pane):** drag **left or right** for **Rate** (`0.02 to 10 Hz`; dragging automatically switches **Rate sync** to `Free`), and **up or down** for **Depth** (`0 to 100%`).
- **Orange dot (left edge of the delay pane):** drag **up or down** for **Delay time** (`0.5 to 30 ms`; down = longer delay, up = shorter).
- **Purple dot (right edge of the delay pane):** drag **up or down** for **Feedback** (`−95% to +95%`; up = positive jet resonance, down = inverted/hollow).
- **Green dot (far right edge of the stereo stage):** drag **up or down** for **Mix** (`0 to 100%`).

## What each control does, in sound terms

### Presets and mode switches (top of rail)
- **Preset**: 24 built-in presets grouped into **Chorus**, **Ensemble**, **Flanger**, **Dimension**, and **Psytrance**.
- **Mode** (`Chorus` *(default)*, `Ensemble`, `Flanger`, `Dimension`): chooses the voice layout and modulation character:
  - **Chorus**: 2 voices spaced half a cycle apart — classic warm doubling and gentle pitch movement.
  - **Ensemble**: 3 voices spaced a third of a cycle apart, plus a second slower modulation wave (`0.37×` Rate) blended in — rich, swirling vintage string-machine and pad thickness without a predictable loop.
  - **Flanger**: 1 voice sweeping across almost the entire delay time (`±92%`) with full feedback strength — bold jet-plane sweeps, metallic resonance, and rhythmic comb filtering.
  - **Dimension**: 4 voices spaced a quarter-cycle apart with a subtle `±18%` delay swing — wide studio-rack presence with minimal audible pitch wobble.
- **LFO** (`Sine` *(default)*, `Triangle`): chooses the sweep contour. **Sine** pauses gently at the turnarounds for smooth, rounded chorus; **Triangle** moves at a steady linear pace for classic jet flanging and even pitch glides.
- **Rate sync** (`Free` *(default)*, `1/32`, `1/16`, `1/16 dotted`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`, `4 bars`): locks the modulation cycle to the project tempo instead of **Rate** in Hz. *(Note: Rate sync currently follows song tempo in the web engine; in 421Thalamus it currently stays on the **Rate** Hz knob — see Troubleshooting below.)*

### Main knobs
- **Rate** (`0.02 to 10 Hz`, default `0.6 Hz`): speed of the sweep. Slow (`0.06–0.4 Hz`) gives long psytrance sweeps and liquid pads; medium (`0.5–1.5 Hz`) gives classic chorus; fast (`3–10 Hz`) creates rapid warble and rotary-style shimmer.
- **Depth** (`0 to 100%`, default `50%`; starts at `45%`): how far each voice's delay time moves — controls the amount of pitch detuning and sweep range. Low values (`15–30%`) thicken cleanly; high values (`65–100%`) create dramatic detuning and deep flanger sweeps.
- **Delay** (`0.5 to 30 ms`, default `8 ms`; starts at `10 ms`): centre time of the modulated delay lines. Very short (**0.5–5 ms**) produces tight metallic combs and classic jet flanging; medium (**6–15 ms**) is the sweet spot for lush chorus and Dimension widening; longer (**16–30 ms**) adds loose doubling and hazy swim.
- **Feedback** (`−95 to +95%`, default `0%`): routes the delayed signal back into the input. Positive values (`+30% to +90%`) sharpen comb peaks into classic jet-plane swoosh or metallic ringing; negative values (`−50% to −85%`) invert the feedback for hollow, vocal, through-zero-like cancellation. *(In Chorus, Ensemble, and Dimension modes, feedback is halved internally to keep multi-voice patches smooth; in Flanger mode it runs at full strength.)*
- **Width** (`0 to 100%`, default `80%`; starts at `85%`): shifts the right channel's LFO phase relative to the left (up to half a cycle at `100%`). Use **`100%`** in Flanger and Ensemble, around **`50%`** in Chorus, and **`25%` or `75%`** in Dimension for maximum stereo separation.
- **Mix** (`0 to 100%`, default `50%`): blends the modulated wet voices with the dry signal (`0%` is completely dry; `35–60%` is the sweet spot for stereo thickening; `100%` pushes the wet voices loudest while still keeping half of the dry level underneath).

### Wet tone filters (bottom of rail)
- **Wet low cut** (`20 to 1000 Hz`, default `20 Hz`): gentle 6 dB/oct high-pass filter applied only to the wet voices. Set to **`150–350 Hz`** on leads, basses, and full loops to keep low frequencies tight and centred, or up to **`1000 Hz`** for sparkling top-end width only.
- **Wet high cut** (`1000 to 20000 Hz`, default `20000 Hz`): gentle 6 dB/oct low-pass filter applied only to the wet voices. Lower to **`6–12 kHz`** for warm, dark analogue BBD or tape-style chorus without bright digital fizz.

### Built-in presets (24)
- **Chorus (7):** Classic chorus *(initial preset)*, Two-voice chorus, Slow lush, Subtle widener, Vibrato (wet only), Thickener, Dub chorus.
- **Ensemble (4):** String ensemble, Pad swarm, Choir shimmer, Tape ensemble.
- **Flanger (6):** Jet flange, Slow flange, Through-zero style, Metallic resonator, Tight comb, Rhythmic 1/2 flange.
- **Dimension (4):** Dimension classic, Dimension wide, Dimension subtle, Wide space.
- **Psytrance (3):** Psy sweep 4 bars, Hat flange 1 bar, Lead widener, no low end.

## Four quick recipes (starting points)

1. **Widen a psytrance lead without muddying the bass.** Load **Psytrance > Lead widener, no low end** (`Mode: Dimension`, `Rate: 0.30 Hz`, `Depth: 25%`, `Delay: 7.0 ms`, `Wet low cut: 300 Hz`, `Wet high cut: 16000 Hz`, `Mix: 35%`) and pull **Width** to **`75%`** (or **`25%`**) so the four Dimension taps spread cleanly across left and right. Adjust **Mix** between `25%` and `45%` until the lead opens around the kick and rolling bass without losing its centre punch.
2. **Classic lush 80s synth pad or string swarm.** Load **Ensemble > String ensemble** (`Mode: Ensemble`, `Rate: 0.55 Hz`, `Depth: 55%`, `Delay: 12 ms`, `Width: 100%`, `Mix: 60%`) or **Pad swarm** (`Rate: 0.22 Hz`, `Depth: 75%`, `Delay: 16 ms`). Pull **Wet low cut** up to `120–200 Hz` to keep chord roots solid, and roll **Wet high cut** down to `8–10 kHz` for a darker, vintage analogue sheen.
3. **Hypnotic psytrance hi-hat or percussion flanger.** Load **Psytrance > Hat flange 1 bar** (`Mode: Flanger`, `Delay: 2.5 ms`, `Depth: 85%`, `Feedback: +60%`, `Width: 100%`, `Mix: 40%`, `Rate sync: 1 bar`) or **Psy sweep 4 bars** for long build-ups. Switch **LFO** to **Triangle** for a crisp, linear jet sweep, push **Feedback** negative (`−65%`) for a hollow, liquid phase-cancel texture, or dial **Mix** down to `25–35%` so the hats stay sharp in the groove.
4. **Warm, wide guitar, keys, or vocal thickener.** Start from **Chorus > Two-voice chorus** (`Delay: 7 ms`, `Rate: 0.80 Hz`, `Depth: 55%`) and set **Width** to **`50%`** for true wide stereo separation. Pull **Wet high cut** to `9–12 kHz` and **Wet low cut** to `150 Hz`, then lower **Depth** to `25–35%` if you want width without noticeable pitch wobble.

## If it does not sound right
- **Chorus or Dimension sounds unexpectedly mono at `Width 100%`:** in **Chorus** mode (2 voices) `0%` and `100%` put the same two LFO phases on both channels — set **Width** near **`50%`** for the widest stereo spread. In **Dimension** mode (4 voices), `50%` and `100%` do the same — set **Width** near **`25%`** or **`75%`**. (**Flanger** and **Ensemble** are widest at **`100%`**.)
- **Rate sync does not match song tempo in 421Thalamus:** currently **Rate sync** locks to BPM in the web engine, while 421Thalamus reads the **Rate** Hz knob directly. Until 421Thalamus adds tempo-sync support to Chorus / Flanger, set **Rate** manually in Hz (`BPM ÷ 60 ÷ beats`, for example `0.58 Hz` for 1 bar at 140 BPM, or `0.15 Hz` for 4 bars at 140 BPM).
- **The low end sounds phasey or hollow on bass or drum loops:** raise **Wet low cut** (`150–350 Hz`) so sub and low-mid frequencies bypass the moving delay lines and stay locked in mono.
- **Flanger rings too loudly or sounds overly metallic:** pull **Feedback** closer to `0%` (try `+35% to +55%` instead of `+80%`) and lengthen **Delay** slightly (`3–5 ms`), or lower **Wet high cut** (`6–10 kHz`) to tame piercing upper harmonics.
- **Vibrato (wet only) still sounds like chorus instead of pure pitch vibrato:** Chorus / Flanger always keeps half of the dry signal blended in even at `Mix 100%`, so it acts as a strong wet-forward chorus rather than a 100%-wet vibrato.
- **I cannot see Mode, LFO, Rate sync, or the tone filters:** click the **eye** button in the top-right corner of the Chorus / Flanger header to open its full side rail.
