# Phaser: a plain-language guide

Phaser sweeps a series of deep, vocal frequency notches back and forth through a sound — turning static synth leads, [Acid](acid.md) lines, guitars, pads, hi-hats, and percussion loops into swirling, breathing movement. Under the hood, six chained all-pass filter stages shift the phase of different frequencies and blend the shifted copy back with the dry signal so specific frequencies cancel into notches while neighbouring ones rise into resonant peaks. It runs with **zero latency** in both 421Thalamus and the web engine (with smooth 8 ms knob gliding in 421Thalamus) and sits in the **Modulation** group of both the Effects browser and the track **＋ Add effect** menu (as well as one-click **+ Phaser** on [Fractal](fractal.md)'s `After` tab).

*(Want pitch-detuned stereo doubling or metallic delay-line jet flanging? Use [Chorus / Flanger](chorus.md). Want pure frequency-dispersion laser chirps and smears without comb notches? Use [Prism](prism.md). Want an endless one-way rising or falling "barber-pole" phaser? Use [Frequency Shifter](frequency-shifter.md) with its **Barber-pole phaser (slow)** preset. Want tempo-synced filter sweeps? Use [Auto Filter](auto-filter.md).)*

(Source of every name, range, and default below: the Phaser panel, presets, display, handles, and `mkPhaser` patch in `index.html`, and the native engine in `native/engine/core/dev_fx2.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or drag right on the display.** A newly added Phaser loads **Init > Default settings** (`Rate: 0.35 Hz`, `Depth: 70%`, `Fb: 45%`, `Mix: 50%`) — a smooth, medium-slow swirl ready for leads, keys, and guitars. Open **Preset** in the top header bar for 22 starting points across six groups, or drag the three coloured dots straight on the graph.
2. **Read the live notch display (`40 Hz` to `12 kHz`):**
   - **Faint green ghost curves:** mark the lowest and highest points your sweep will travel to (`200 Hz` at the bottom up to `1600 Hz` at the top when **Depth** is `100%`), against vertical frequency guides at **`100`**, **`1k`**, and **`10k`** Hz.
   - **Bright glowing green curve:** shows the exact live frequency response (from `−30 dB` to `+12 dB`) gliding back and forth between those two limits at your **Rate**. Turn up **Fb** and watch the peaks between notches sharpen; turn up **Mix** and watch the notches carve deeper.
   - **Top-left readout:** prints the live sweep speed and depth (for example, `0.35 Hz sweep · 70% deep`).
3. **Closed rail by default:** because Phaser has only four controls, a newly added device starts with its side rail collapsed and a compact hover dock along the bottom (**Rate**, **Depth**, **Fb**, **Mix**). Click the **eye** button at top right to pin the side rail open, or open the device menu and choose **On the picture** to place **Rate** and **Depth** beside the green dot, **Fb** beside the purple dot, and **Mix** beside the blue dot.

Tips:
- **Match a sweep to your song's tempo:** Phaser's **Rate** is free-running in Hz rather than tempo-synced. To land one full up-and-down swirl per bar or phrase, divide `BPM ÷ 60 ÷ beats` (at **140 BPM**: `1 bar` ≈ `0.58 Hz`, `2 bars` ≈ `0.29 Hz`, `4 bars` ≈ `0.15 Hz`, `8 bars` ≈ `0.07 Hz`).
- **Dry signal stays anchored even at `Mix 100%`:** an all-pass filter chain alone has flat volume and only shifts phase — the swirling notches happen only when the phase-shifted signal combines with the dry sound. Phaser keeps half of the dry signal (`−6 dB`) blended in even at `Mix 100%` so the notches keep working all the way up the dial.
- **Park the notches for static vocal tone:** set **Depth** to **`0%`** to freeze all six stages at `900 Hz`, turning Phaser into a stationary comb/nasal tone shaper without any movement.

## Direct picture handles
You can dial all four controls straight on the live curve without opening the side rail:
- **Green dot (inside the plot):** drag **left or right** for **Rate** (`0.02 to 8 Hz`, logarithmic scale), and **up or down** for **Depth** (`0 to 100%`).
- **Purple dot (left edge):** drag **up or down** for **Feedback** (`0 to 90%`).
- **Blue dot (right edge):** drag **up or down** for **Mix** (`0 to 100%`).

## What each control does, in sound terms

### Presets (header bar)
- **Preset**: 22 built-in starting points grouped into **Init**, **Gentle**, **Classic**, **Fast**, **Deep**, and **Psytrance**.

### Main controls (dock, side rail, or On the picture)
- **Rate** (`0.02 to 8 Hz`, logarithmic, default `0.35 Hz`): how fast the sine LFO sweeps the six all-pass stages back and forth. Very slow (**`0.03–0.15 Hz`**, taking 7 to 33 seconds per cycle) creates hypnotic psytrance lead evolutions and slowly drifting pads; medium (**`0.2–0.6 Hz`**) delivers classic 70s pedal and guitar swirl; fast (**`1.2–3 Hz`**) gives energetic hi-hat and synth movement; very fast (**`5–8 Hz`**) creates Leslie-like rotary warble and rhythmic shimmer.
- **Depth** (`0 to 100%`, default `70%`): how far the six stages sweep away from their `900 Hz` centre (`±700 Hz` at `100%`, travelling from `200 Hz` to `1600 Hz`). Low settings (**`25–45%`**) add subtle, tasteful shimmer in the midrange without chewing up the lows or highs; medium settings (**`55–75%`**) give classic, balanced phasing; high settings (**`85–100%`**) carve deep, dramatic sweeps right down into the upper bass.
- **Fb** *(Feedback — shown as **Fb** in the rail/dock and **Feedback** on the purple handle; `0 to 90%`, default `45%`)*: sends the output of the 6th all-pass stage back into the 1st (internally scaled by `0.85×` so even `90%` stays strongly resonant without runaway self-oscillation). Low values (**`10–30%`**) produce soft, transparent phase movement; medium values (**`45–60%`**) give the unmistakable classic phaser vocal swoop; high values (**`70–90%`**) sharpen the peaks between notches into intense, liquid jet-plane resonance.
- **Mix** (`0 to 100%`, default `50%`): blends the phase-shifted signal with the dry sound (`dry = 1 − Mix ÷ 200`, `wet = Mix ÷ 100`). Lower values (**`25–40%`**) add movement while keeping drums, vocals, and basses solid; **`50–70%`** is the deepest classic phaser sweet spot where dry and wet cancel cleanly; **`75–100%`** pushes the resonant wet peaks loudest for bold, psychedelic textures.

### Built-in presets (22)
- **Init (1):** Default settings *(initial preset)*.
- **Gentle (5):** Subtle shimmer, Gentle, Notch fade, Bass thickener, Vocal shimmer.
- **Classic (5):** Slow sweep, Classic, Guitar 70s, Drum phase, Hat swirl.
- **Fast (3):** Fast, Rotary-like, Tremor.
- **Deep (5):** Pad swirl, Wide wash, Jet, Slow motion, Spaceship.
- **Psytrance (3):** Deep psy, Psychedelic, Hat and percussion swirl.

## Four quick recipes (starting points)

1. **Hypnotic psytrance [Acid](acid.md) or synth lead swirl.** Place Phaser right after your synth (and *before* [Echo Tape](echo-tape.md) and [Hall](hall.md) so the moving notches wash into the echoes). Load **Psytrance > Deep psy** (`Rate: 0.15 Hz`, `Depth: 90%`, `Fb: 70%`, `Mix: 55%`) — at 140 BPM, `0.15 Hz` completes one deep swirl every 4 bars. Pull **Fb** up to `80–88%` (or try **Psytrance > Psychedelic**) for liquid sci-fi resonance on risers and breakdowns.
2. **Grooving psytrance hi-hats or percussion loop.** On your hi-hat or top-percussion bus, load **Psytrance > Hat and percussion swirl** (`Rate: 0.11 Hz`, `Depth: 85%`, `Fb: 70%`, `Mix: 45%`) for a slow, evolving groove, or **Classic > Hat swirl** (`Rate: 1.2 Hz`, `Depth: 80%`, `Fb: 55%`, `Mix: 50%`) for tighter rhythmic motion. Pull **Mix** down to **`30–40%`** if you want the sharp stick attack to stay completely steady while the tail swirls.
3. **Classic 70s electric guitar, electric piano, or warm pad.** Load **Classic > Guitar 70s** (`Rate: 0.5 Hz`, `Depth: 65%`, `Fb: 55%`, `Mix: 50%`) on chords or guitar strums, or **Deep > Pad swirl** (`Rate: 0.08 Hz`, `Depth: 80%`, `Fb: 60%`, `Mix: 55%`) on long synth pads. If the chord roots feel thin as the notch passes through `200–300 Hz`, lower **Depth** to **`50–60%`** so the sweep stays above the low end.
4. **Rotary-speaker organ shimmer or subtle vocal movement.** On organs and keys, load **Fast > Rotary-like** (`Rate: 5 Hz`, `Depth: 40%`, `Fb: 20%`, `Mix: 40%`) and automate **Rate** between `0.8 Hz` (slow horn) and `5.5 Hz` (fast horn) across song sections. On vocals or backing harmonies, load **Gentle > Vocal shimmer** (`Rate: 0.6 Hz`, `Depth: 50%`, `Fb: 35%`, `Mix: 35%`) and lower **Mix** to `20–30%` for effortless air and motion without sounding obviously effected.

## If it does not sound right
- **It does not make a mono synth wide in stereo:** Phaser sweeps both Left and Right channels with the same LFO in phase, so it preserves your stereo image cleanly instead of inventing artificial width. Follow Phaser with [Chorus / Flanger](chorus.md) (try **Dimension** mode) or **Stereo Imager** if you want the swirling sound to spread wide across the speakers.
- **High feedback feels harsh or jumps in volume on peaks:** strong **Fb** (`75–90%`) combined with high **Mix** (`65–100%`) creates narrow resonant peaks between notches that can boost up to `+12 dB` on dense sounds. Pull **Fb** back toward **`50–65%`**, dial **Mix** down to **`45–55%`**, or follow Phaser with a gentle [Compressor](compressor.md) or [Limiter](limiter.md).
- **The bass thins out every few seconds:** at `Depth 90–100%`, the notches sweep down to `200 Hz` and can scoop out warmth on basses or low chords. Lower **Depth** to **`35–60%`** (or start from **Gentle > Bass thickener**) so the sweep stays higher in the midrange.
- **I want the sweep to lock to exact bars instead of drifting:** Phaser's **Rate** runs freely in Hz. Calculate `BPM ÷ 60 ÷ beats` to get close to the bar length, or automate **Rate** / use [Auto Filter](auto-filter.md) or **LFO Shaper** when you need strict song-position lock.
- **Moving the purple dot says "Feedback", while the slider says "Fb":** they are the exact same control (`0 to 90%`).
- **I cannot see the sliders or I want them pinned beside the curve:** hover over the display to use the bottom dock, click the **eye** button in the top-right corner of Phaser's header to open the side rail, or switch the device menu to **On the picture**.
