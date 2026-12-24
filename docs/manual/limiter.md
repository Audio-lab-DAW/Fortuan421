# Limiter: a plain-language guide

Limiter sets a hard volume ceiling that peaks cannot cross, letting you make a mix, master, bus, or individual track louder and more controlled without digital clipping. Use it at the end of the master chain to reach club or streaming loudness, on a drum or kick-and-bass group to catch stray spikes, or with `0 dB` Gain as an invisible safety net while you produce. It runs in both 421Thalamus and the web engine, and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want to shave fast drum peaks gently before limiting so the limiter works less hard? Place **[Clipper](clipper.md)** right before Limiter. Want to shape groove and punch without a brickwall ceiling? Use **[Compressor](compressor.md)**. Note also that Limiter is an effect you place in a track or master chain — separate from **Settings > Audio > Safety limiter**, which protects your speakers during live playback, **Export > Safety limiter**, which automatically catches overs above `−1 dBTP` during export, and the master **Headroom guard**, which slowly turns down master volume before the limiter.)*

(Source of every name, range, and default below: the Limiter panel, presets, display, `al-limit` worklet, and `SQTP` true-peak core in `index.html`, and the native engine in `native/engine/core/dev_dynamics.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, a white dot shows how loud it is on the curve, and the amber line above it how much the Limiter takes away right now, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the picture.** A newly added Limiter loads **Master > Transparent master** (`Gain +3 dB`, `Ceiling −0.3 dB`, `Rel 150 ms`, `Look-ahead 3 ms`, **Transparent** style, **True peak** on) so you hear gentle mastering lift right away. Open **Preset** for 18 starting points across **Master**, **Bus and source**, and **Psytrance** — or drag the three handles directly on the display.
2. **Read the live 4-second display (`−30` to `+3 dBFS`):**
   - **Grey fill (`IN`):** the signal entering the limiter *after* **Gain**.
   - **Bright line (`OUT`):** the limited output level.
   - **Red curve hanging from the top (`GR`):** live gain reduction (how many dB the limiter is turning peaks down), paired with the right-hand **GR** scale, live dB readout, and 4-second peak reduction (`max ... in 4 s`).
   - **Dashed orange line (`ceiling`):** your **Ceiling** level. Along the bottom sits the active **Style** and peak mode.
3. **Display-first view and side rail:** a newly added Limiter opens with the side rail closed. Move your pointer over the display to reveal the compact **bottom dock** with all five knobs, click the **eye** button at top right to open the full side rail (which also holds **Style**, **True peak**, and **Preset**), or choose **On the picture** to place **Gain**, **Ceiling**, and **Rel** right beside their handles.

Tips:
- **Pair with Clipper on loud mixes:** putting **[Clipper](clipper.md)** right before **Limiter** to shave 1–2 dB off the sharpest drum spikes lets **Limiter** do less work (**2–4 dB** of GR instead of **6–8 dB**), keeping the master cleaner and punchier.
- **Latency and live playing:** Limiter's look-ahead introduces a small delay (`Look-ahead` in **Transparent** and **Punchy**, a quarter of `Look-ahead` in **Aggressive**, and `Look-ahead + 18 samples` — about `0.4 ms` extra at 48 kHz — in **True peak 4x**). The mixer compensates other tracks automatically. While live-playing an armed track with **Reduced latency when monitoring** on, the track no longer waits for slower tracks; the Limiter's own look-ahead stays, because it is how it catches peaks cleanly.
- **One-click master safety net when clipping:** if a mix clips, the **Clip** explanation card includes a **Limiter on the master** button that adds (or switches on) Limiter at the end of the master chain set to **Safety net** (`Gain 0 dB`, `Ceiling −1 dB`, `Rel 200 ms`, `Look-ahead 5 ms`, **Transparent**, **True peak** on).

## Direct picture handles
You can adjust the three main controls directly on the display without opening the side rail:
- **Orange dot (Ceiling, on the right end of the orange line):** drag **up or down** to set **Ceiling** (`−12 to 0 dB`).
- **Blue dot (Input gain, on the left edge):** drag **up or down** to set **Gain** (`0 to +24 dB`).
- **Green dot (Release, along the bottom edge):** drag **left or right** to set **Rel** *(Release, `10 to 1000 ms`, logarithmic scale)*.

## The four Styles (and True peak)
- **Transparent *(default)*:** blends a fast release (`12 %` of **Rel**) with a slower main release (`100 %` of **Rel**) and uses the full **Look-ahead** window. Short drum spikes recover immediately while sustained loud sections stay smooth and uncoloured without pumping.
- **Punchy:** single-stage faster release (`1.6×` quicker recovery) with full **Look-ahead**. Springs back briskly between hits so drums, bass, and energetic dance masters keep their snap and forward drive.
- **Aggressive:** same fast release as **Punchy**, plus it quarters the effective **Look-ahead** (`Look-ahead ÷ 4`). Transients hit harder and louder for dense, slammed masters or heavy drum clamping, at the cost of a little more edge.
- **True peak 4x:** broadcast-grade **ITU-R BS.1770-5 4× oversampled true-peak detection** (stereo-linked) with Transparent's dual-stage release, followed by a **4× oversampled error-signal safety clipper**. Audio below the ceiling passes untouched (apart from ~0.4 ms extra latency), and peaks *between* digital samples are caught cleanly without sample-level hard-clipping buzz. Use this style whenever you want strict **−1 dBTP** compliance for streaming or MP3/AAC encoding. *(4× true-peak detection is always active in this style regardless of the **True peak** checkbox.)*

## What each control does, in sound terms

### Style, True peak, and Presets (header / side rail)
- **Preset**: 18 ready-made starting points grouped into **Master**, **Bus and source**, and **Psytrance**.
- **Style** (`Transparent` *(default)*, `Punchy`, `Aggressive`, `True peak 4x`): chooses the release behaviour, look-ahead feel, and whether the full 4× true-peak core is used.
- **True peak** *(checkbox, default On)*: used by **Transparent**, **Punchy**, and **Aggressive** to estimate peaks between digital samples with a fast lightweight curve so fewer inter-sample overs slip past. Turn it **Off** on individual drums or synths if you prefer raw sample-peak limiting and slightly sharper bite; switch **Style** to **True peak 4x** when you need guaranteed zero inter-sample overs on a hot master.

### Knobs
- **Gain** (`0 to +24 dB`, default `0 dB`; new device starts at `+3 dB` via **Transparent master**): drives the signal harder into the ceiling to raise loudness. Watch the red **GR** readout on the right — **1–4 dB** of reduction keeps most mixes open and punchy; **6–10+ dB** squeezes the mix densely and flattens transients.
- **Ceiling** (`−12 to 0 dB`, default `−0.3 dB`): the brickwall peak limit before **Output**. Set **`−1.0 dB`** (with **Style: True peak 4x**) for streaming platforms and lossy encoding headroom, **`−0.3 to −0.5 dB`** for club WAV masters, or lower (**`−3 to −6 dB`**) when holding a bus, vocal, or FX return under a strict peak.
- **Rel** *(Release, `10 to 1000 ms`, default `120 ms`; starts at `150 ms`)*: how quickly volume recovers after a peak is caught. Short (**30–80 ms**) keeps kicks and fast psytrance patterns loud and tight (going too short on heavy sub can add low-end fuzz); medium (**100–200 ms**) works smoothly on most masters and buses; long (**200–400 ms**) feels gentle and glued on vocals, pads, and acoustic tracks.
- **Look-ahead** (`0.5 to 10 ms`, default `2 ms`; starts at `3 ms`): how far ahead the limiter looks so it can smoothly reduce volume *before* a sharp hit arrives. Longer values (**3–5 ms**) keep vocals and full mixes cleaner; shorter values (**0.8–2 ms**) keep drums and kicks snappier. *(In **Aggressive** style, the effective look-ahead is automatically quartered.)*
- **Output** (`−12 to +12 dB`, default `0 dB`): final volume trim *after* limiting. Because **Output** scales both the limited audio and the final clamp together, leave it at **`0 dB`** on the master so your **Ceiling** stays exact. Turning **Output** *down* (`−3 to −6 dB`) is handy for loudness-matching against bypassed audio without changing how hard the limiter works; avoid turning it *above* `0 dB` on a master or peaks can exceed `0 dBFS`.

### Built-in presets (18)
- **Master (7):** Transparent master *(initial preset)*, Streaming safe, −1 dB true peak, Gentle glue 2 dB, Club headroom, Loud EDM master, Maximum loudness, Safety net (no gain).
- **Bus and source (8):** Drum bus punch, Kick clamp, Bass leveller, Vocal protector, Synth stack tamer, Group safety (no gain), Wild FX squash, Hard ceiling −6 dB.
- **Psytrance (3):** Psytrance slam, Psy master, 4 dB, −1 dB true peak, Kick and bass group.

## Four quick recipes (starting points)

1. **Clean, streaming-ready master (`−1 dBTP`).** Place Limiter last on the Master track, load **Master > Streaming safe, −1 dB true peak**, and switch **Style** to **True peak 4x** (**Ceiling −1.0 dB**, **Rel 150 ms**, **Look-ahead 3 ms**, **Output 0 dB**). Play the loudest section of your song and drag the blue **Gain** dot up until the red **GR** curve kisses **2 to 4 dB** on the biggest hits. Your exported master stays cleanly at or below `−1 dBTP` with no inter-sample clipping.
2. **Loud, punchy psytrance or club master.** Aim for your mix to peak around `−6 dBFS` entering the master chain. Optionally insert **[Clipper](clipper.md)** first (**Mastering > Before the limiter** or **Gentle peak trim**, shaving 1–2 dB off the sharpest drum spikes), then place **Limiter** after it on **Psytrance > Psy master, 4 dB, −1 dB true peak** (**Gain +9 dB**, **Ceiling −1.0 dB**, **Rel 80 ms**, **Look-ahead 2 ms**, **Style: Punchy**, **True peak: On**). Adjust **Gain** so **GR** averages **3 to 4 dB** in the drop without dulling the kick snap (or switch **Style** to **True peak 4x** for strict true-peak compliance).
3. **Tight drum bus or kick-and-bass group control.** Put Limiter on your Drums or Kick & Bass group and load **Psytrance > Kick and bass group** (**Gain +3 dB**, **Ceiling −3 dB**, **Rel 40 ms**, **Look-ahead 1 ms**, **Style: Punchy**) or **Bus and source > Drum bus punch** (**Gain +5 dB**, **Ceiling −1 dB**, **Rel 60 ms**, **Look-ahead 1 ms**). Tune **Gain** or **Ceiling** until only the sharpest combined kick+bass or snare spikes touch **2 to 3 dB** of red **GR**, keeping the low end steady before it hits the master.
4. **Invisible safety net while writing and mixing.** Load **Master > Safety net (no gain)** (**Gain 0 dB**, **Ceiling −1.0 dB**, **Rel 200 ms**, **Look-ahead 5 ms**, **Output 0 dB**, **Style: Transparent**, **True peak: On**). As long as your mix stays below `−1 dB`, the red **GR** line stays flat at `0.0 dB` and the limiter does nothing — it only steps in if a sudden resonant filter sweep or synth stack spikes toward `0 dBFS`.

## If it does not sound right
- **The output still clips above `0 dBFS` or exceeds `Ceiling`:** check that **Output** is at **`0 dB`** (positive **Output** boosts the signal *after* the ceiling and raises the final clamp above `Ceiling`). If the peak meter shows tiny inter-sample overs (`+0.1` to `+0.3 dBTP`) on a very loud master, switch **Style** from **Transparent** / **Punchy** / **Aggressive** to **True peak 4x**.
- **The mix sounds flat, dull, or the kick loses punch:** too much **Gain** is pushing deep into limiting. Pull **Gain** down until **GR** sits around **2–4 dB**, try **Punchy** style with a shorter **Look-ahead** (`1–2 ms`), or shave `1–2 dB` of sharp transient peaks first with **[Clipper](clipper.md)** before Limiter.
- **Deep bass or sub sounds buzzy or gritty when limited:** **Rel** is so fast that the limiter is chasing individual low-frequency bass cycles. Raise **Rel** toward **100–200 ms** and switch **Style** to **Transparent** or **True peak 4x**.
- **The whole mix ducks or pumps heavily after every kick:** either **Rel** is too slow (holding the track down too long after each hit — shorten **Rel** to **60–120 ms**) or the kick/sub is much louder than the rest of the mix and needs balancing before the master.
- **Unchecking True peak does not change the sound in True peak 4x style:** **True peak 4x** always runs full 4× ITU-R BS.1770 true-peak limiting regardless of the **True peak** checkbox (use **Transparent**, **Punchy**, or **Aggressive** with **True peak** off if you specifically want sample-peak limiting).
