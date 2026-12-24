# Transient Shaper: a plain-language guide

Transient Shaper boosts or softens the **initial hit** (**Attack**) and the **body or tail** (**Sustain**) of any sound — independently of volume. Unlike a compressor or gate, it has no threshold knob: a quiet ghost note and a loud accent get shaped by the same amount. You can run it full-range or split the sound into **Low**, **Mid**, and **High** bands, choose which band drives the detector, dial in **Look-ahead** up to `5 ms` for crisp drum transients, blend in parallel with **Mix**, and catch hot peaks with **Soft clip**. It runs in both 421Thalamus and the web engine and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want to cut quiet noise or tails completely below a chosen volume threshold? Use **[Gate](gate.md)**. Want to shave peak spikes at a hard or soft ceiling for loudness? Use **[Clipper](clipper.md)**.)*

(Source of every name, range, and default below: the Transient Shaper panel, presets, display, and `al-trans` worklet in `index.html`, and the native engine in `native/engine/core/dev_md.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or drag on `ONE HIT`.** A newly added Transient Shaper loads **Drums > Punchy drums** (`Attack +60%`, `Sustain −10%`, `Attack time 12 ms`, `Release time 140 ms`, `Look-ahead 2 ms`, `Mix 100%`) so drums immediately sound tighter and punchier. Open **Preset** for 29 starting points across five groups, or drag the orange and cyan dots right on the `ONE HIT` preview.
2. **Read the two-pane display:**
   - **Scrolling history (left, ~2.8 seconds, freezes when audio stops):** the upper pane (`0 to −48 dB`) fills in **cyan (`INPUT`)** for the fast envelope with a faint **dashed line** for the slow envelope; every detected hit (where the fast envelope jumps more than `3 dB` above the slow one) gets a vertical **orange hairline** and top triangle (**`HITS`**). The lower pane (`+12 to −12 dB`) plots the **orange `GAIN`** band and curve, while the live readout at top right shows the exact gain being applied right now (up to the full **±18 dB** range). Along the bottom sit your active settings (`ATK`, `REL`, `LOOK`, plus `MIX` under `100%` and `CLIP` when on).
   - **`ONE HIT` preview (right, `10`, `100`, `500 MS` on a stretched time axis):** runs a synthetic hit through the exact same detection and gain engine. The faint line is the dry hit; the bright **orange line** shows how **Attack**, **Sustain**, **Attack time**, **Release time**, **Speed**, **Sensitivity**, **Look-ahead**, and **Mix** reshape it.
   - **3-band strip (appears beneath the scrolling graph whenever `Split into bands` is ticked or `Detect from` is not `Full range`):** divides `20 Hz – 20 kHz` into **LOW**, **MID**, and **HIGH** with draggable crossover dividers. Bands filled with **orange** are being shaped; bands left unfilled pass untouched; the band whose label glows **cyan** is the one driving the detector (`DETECT LOW / MID / HIGH`).
3. **Side rail and view options:** because Transient Shaper has 11 continuous controls plus switches, a fresh device opens with the side rail visible. Click the **eye** button at top right to collapse the rail or switch to **On the picture**, which places **Attack**, **Sustain**, **Attack time**, and **Release time** right beside their display dots.

Tips:
- **Level-independent shaping:** because the detector measures the dB *difference* between a fast follower and a slow follower, changing a clip's gain or automating volume before Transient Shaper does not throw off your settings (shaping only fades out gently below `−74 to −80 dB` so silent noise floors do not pump).
- **Zero-phase band splitting:** when **Split into bands** is on, Fortuan uses 24 dB Linkwitz-Riley crossovers with phase compensation on the Low band, so any untouched band sums back completely flat (`0.000 dB` ripple).
- **Latency and live playing:** **Look-ahead** defaults to **`2 ms`** (`96` samples at 48 kHz) and is reported automatically to delay compensation so every track stays sample-aligned. Because Transient Shaper does not switch look-ahead off automatically under Dual Path Latency, turn **Look-ahead** down to **`0 ms`** if you want zero latency while live-playing a track through it.

## Direct picture handles
You can adjust six controls — plus the three band switches — right on the canvas:
- **Orange dot (left of `ONE HIT`):** drag **up or down** to set **Attack** (`−100% to +100%`, snaps in 5% steps).
- **Cyan dot (right of `ONE HIT`):** drag **up or down** to set **Sustain** (`−100% to +100%`, snaps in 5% steps).
- **Left small white dot (bottom of `ONE HIT`):** drag **left or right** to set **Attack time** (`1 to 60 ms`).
- **Right small white dot (bottom of `ONE HIT`):** drag **left or right** to set **Release time** (`20 to 1000 ms`, snaps in 5 ms steps).
- **Two white crossover dots (on the 3-band strip, when visible):** drag **left or right** to move **Low / mid** (`40 to 1000 Hz`) and **Mid / high** (`600 to 12000 Hz`, 10 Hz steps; always kept at least `1.5×` apart).
- **Band dots inside `LOW`, `MID`, `HIGH` (when `Split into bands` is ticked):** **click/tap** each dot to switch shaping **on** (orange) or **off** (grey, band passes dry) for that band.

## What each control does, in sound terms

### Presets, detection focus, and switches (top of rail)
- **Preset**: 29 built-in presets grouped into **Drums**, **Instruments**, **Creative**, **Psytrance**, and **Psytrance and EDM**.
- **Detect from** (`Full range` *(default)*, `Low band`, `Mid band`, `High band`): chooses which part of the frequency spectrum the detector listens to. Set **Low band** on a drum bus so the kick drives the punch without hi-hats triggering false hits; set **Mid band** on a synth lead or vocal; set **High band** to lock onto hi-hat ticks. Choosing Low, Mid, or High reveals the 3-band strip so you can aim the crossovers.
- **Split into bands** *(button, default Off)*: splits the audio into **LOW**, **MID**, and **HIGH** bands; the three buttons **Low**, **Mid** and **High** under it (all on by default) choose which bands are shaped, the others pass untouched (for example, tightening a rolling bass in Low and Mid while leaving airy top-end highs untouched).
- **Soft clip** *(checkbox, default Off)*: turns on a smooth output safety clipper at the very end of the device (soft knee starting around `−2 dB`, never exceeding `0 dBFS`). Ideal whenever strong positive **Attack** pushes drum peaks into the red.

### Main knobs
- **Attack** (`−100 to +100%`, default `0%`; starts at `+60%` via **Punchy drums**): turns the start of every hit up or down (up to **±18 dB**). Positive values add snap, click, and punch to kicks, snares, plucks, and bass; negative values soften sharp picks, harsh hats, or turn staccato synths into gentle swells.
- **Sustain** (`−100 to +100%`, default `0%`; starts at `−10%`): turns the body, ring, and room tail after each hit up or down (up to **±18 dB**). Negative values dry up muddy kicks, long snare rings, and boomy rooms; positive values pull up drum room ambience, clap tails, and tom weight.
- **Output** (`−12 to +12 dB`, default `0 dB`): final volume trim *after* **Mix** and *before* **Soft clip**. Use it to level-match after boosting Attack or trimming Sustain, or push gently into **Soft clip** for controlled drum slam.
- **Attack time** (`1 to 60 ms`, default `12 ms`): sets how long the slow envelope takes to catch up to a new hit — effectively how wide the "attack window" is. Short values (**4–10 ms**) isolate just the sharp click of a kick, hat, or rolling bass; longer values (**15–40 ms**) lift the whole front weight of a snare, tom, or drum bus.
- **Release time** (`20 to 1000 ms`, default `140 ms`): sets how long the detector treats the sound after a hit as its tail. Fast release (**50–100 ms**) keeps shaping nimble on fast 16th-note patterns and tight hats; slower release (**200–500 ms**) reaches further into snare rooms, tom rings, and clap tails.
- **Look-ahead** (`0 to 5 ms`, default `2 ms`): delays the audio slightly behind the detector so the gain boost arrives *right on* the very first sample of a hit instead of a split-second late. Keep **`1–3 ms`** for crisp, click-free drum transients; set **`0 ms`** for zero latency during live recording or playing.
- **Mix** (`0 to 100%`, default `100%`): blends the shaped signal with the delay-matched dry signal. Dialing **Mix** back to **50–70%** lets you push aggressive **Attack** or **Sustain** settings in parallel on a drum bus or master while keeping natural dynamics underneath.

### Fine-tuning sliders (below the knobs)
- **Speed** (`0.5× to 2×`, default `1×`): scales all detector speeds together — higher values make both attack and release react faster (snappier on fast hats and psy bass), lower values slow everything down (broader, smoother swells on pads and rooms).
- **Sensitivity** (`0 to 100%`, default `50%`): adjusts how strongly transient differences push the gain (`50%` is neutral `1.0×`; `0%` halves the sensitivity for subtle, even shaping; `100%` boosts it to `1.5×` so even soft or dense mixes trigger clear shaping).
- **Low / mid** (`40 to 1000 Hz`, default `150 Hz`): sets the split between **LOW** and **MID** when **Split into bands** is on or **Detect from** is not `Full range`.
- **Mid / high** (`600 to 12000 Hz`, default `2500 Hz`): sets the split between **MID** and **HIGH** (always kept at least `1.5×` above **Low / mid** so the bands never collide).

### Built-in presets (29)
- **Drums (9):** Punchy drums *(initial preset)*, Tight kick, Snare crack *(Output −2.0 dB)*, Bring up the room, Dry it up, Soften harsh hits, Hat definition, Fat toms, Loop groove lift.
- **Instruments (6):** Bass tighten, Pluck clarity, Soft pluck, Pad swell (soften attack), Piano bite, Synth stab punch.
- **Creative (4):** Gate-like decay, Pure snap *(Output −3.5 dB)*, Reverb-like bloom, Sustain squash.
- **Psytrance (2):** Psy kick, shorter tail; Rolling bass click *(Output −2.5 dB)*.
- **Psytrance and EDM (8):** Kick click, Kick tail out, Rolling bass, Lead bite, Drum group punch, Tight hats, Clap and room, Master lift.

## Four quick recipes (starting points)

1. **Tighten a psytrance kick for a clean rolling bass pocket.** Load **Psytrance and EDM > Kick click** (`Attack +45%`, `Sustain −35%`, `Attack time 8 ms`, `Release time 90 ms`, `Look-ahead 2 ms`) on the kick track for sharper "tok" and a tighter body, or load **Kick tail out** (`Attack +10%`, `Sustain −65%`, `Attack time 10 ms`, `Release time 120 ms`, `Detect from Low band`, `Split into bands` on). If you only want to dry up the sub tail and leave the upper click completely untouched, click the orange dots inside **MID** and **HIGH** on the band strip to switch them off, then turn **Soft clip** on if your peaks touch `0 dB`.
2. **Give a rolling 16th bass crisp bite without making the highs harsh.** Put Transient Shaper on your bass track and load **Psytrance and EDM > Rolling bass** (`Attack +35%`, `Sustain −25%`, `Attack time 5 ms`, `Release time 70 ms`, `Detect from Low band`, `Split into bands` on, `Low / mid 120 Hz`, **LOW** and **MID** shaped, **HIGH** off). Watch the `HITS` triangles lock onto every 16th note; nudge **Sustain** between `−15%` and `−40%` until each note stops cleanly right before the next one without sounding thin.
3. **Tame piercing hi-hats or a sharp synth pluck.** Load **Psytrance and EDM > Tight hats** (`Attack +30%`, `Sustain −45%`, `Attack time 4 ms`, `Release time 60 ms`, `Detect from High band`, `Split into bands` on, `Mid / high 6000 Hz`, **HIGH** only) and flip **Attack** negative (**−20% to −45%**) if the hats are too spiky, or keep **Attack** positive and pull **Sustain** down to tighten splashy cymbals. For an aggressive mid-range lead, load **Lead bite** (`Detect from Mid band`, `LOW` off, `250 Hz` / `4 kHz`) and push **Attack** to `+30% to +50%` (or negative to smooth a harsh pluck).
4. **Pull up drum room ambience or clap tail in parallel.** Start from **Psytrance and EDM > Clap and room** (`Attack +20%`, `Sustain +40%`, `Attack time 12 ms`, `Release time 300 ms`) or **Drums > Bring up the room** (`Attack 0%`, `Sustain +70%`). Raise **Release time** (`250–500 ms`) so the sustain boost holds the room tail, tick **Soft clip** to keep peaks tidy, and dial **Mix** back to **50–75%** if you want the bigger room layered subtly behind the dry hit.

## If it does not sound right
- **Boosting Attack pushes the track meter into clipping:** tick **Soft clip** in the side rail (smooth ceiling at `0 dBFS`) or lower **Output** by a few dB — sharper transients raise peak level even when perceived loudness barely changes.
- **The 3-band strip is not visible (or moving `Low / mid` and `Mid / high` does nothing):** the band crossovers and strip only activate when **Split into bands** is ticked or **Detect from** is set to **Low band**, **Mid band**, or **High band**.
- **Hi-hats or cymbal splash are triggering weird pumping on a full drum bus:** set **Detect from** to **Low band** and drag **Low / mid** around `120–180 Hz` so only the kick drives the detector, then click the **HIGH** band dot off if you want cymbals completely untouched.
- **The scrolling graph is frozen:** Transient Shaper intentionally pauses scrolling whenever the input is silent (`MOVES WHILE SOUND PASSES`) so you can inspect the last hit after pressing Stop. Press Play or trigger a note to watch it scroll again.
- **You notice a tiny delay while playing a live MIDI instrument through Transient Shaper:** **Look-ahead** defaults to **`2 ms`** and stays active during live playing. Turn **Look-ahead** to **`0 ms`** while recording, then dial it back to `1–3 ms` when mixing.
- **A dense or heavily compressed sound barely shows any orange `HITS` markers:** raise **Sensitivity** above `50%` (`70–100%`) and shorten **Attack time** (`4–8 ms`) or raise **Speed** (`1.2×–1.6×`) so smaller level jumps register cleanly as hits.
