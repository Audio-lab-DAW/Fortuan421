# OTT: a plain-language guide

OTT ("Over The Top") is a three-band **upward and downward** dynamics processor inspired by classic electronic multiband squash. Instead of only turning loud peaks down like a normal compressor, OTT splits your audio into **Low** (`< 120 Hz`), **Mid** (`120 Hz – 2.5 kHz`), and **High** (`> 2.5 kHz`) bands and simultaneously **pulls loud peaks down** while **lifting quiet details up**. At high **Depth** (`70–100%`) it delivers the dense, bright, in-your-face psytrance, dubstep, and EDM sound; at low **Depth** (`15–40%`) it adds quick polish, glue, and air to leads, drums, vocals, or a mix bus. It runs in both 421Thalamus and the web engine with **no delay** (**Look-ahead**, `0 to 10 ms`, catches the first milliseconds of a hit too; other tracks are kept in time) and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want single-band compression with a transfer curve and attack/release control? Use [Compressor](compressor.md). Want three-band or Mid/Side compression with adjustable crossover frequencies and per-band solo? Use [Multiband Dynamics](multiband-dynamics.md). Want precision peak shaving for loudness? Use [Clipper](clipper.md) or [Limiter](limiter.md). Want a kick-triggered volume duck? Use [Ducker](ducker.md).)*

(Source of every name, range, and default below: the OTT panel, presets, display, handles, and `al-snd-mb` worklet in `index.html`, and the native engine in `native/engine/core/dev_mb.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, each band has a white bar for its level, and a second one that shows how far the band is turned down (amber) or up (green) right now.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the display.** A newly added OTT loads **Basics > Classic OTT** (`Depth: 100%`, `Time: 120 ms`, `Upward: 70%`, `Downward: 75%`, `Low / Mid / High / Output: 0 dB`) — the full signature squash. Open **Preset** for 22 level-matched starting points across eight groups, or drag the five dots (and the background) right on the canvas.
2. **Read the three-band meter display:**
   - **Three coloured band meters (`LOW < 120 Hz`, `MID 120 Hz to 2.5 kHz`, `HIGH > 2.5 kHz`):** the wider bar on the left of each band shows its live input peak level from `−60` to `0 dBFS`. The **dashed white horizontal line** across each meter marks the active **Downward** threshold (`−10 dB` near the top at `0%`, dropping to `−48 dB` near the bottom at `100%`). Beneath each meter sit the band label, frequency range, and post-compression gain trim in `dB`.
   - **Per-band `GR dB` bars:** the narrow bar on the right of each band hangs downward from the top to show live downward gain reduction on the studio scale (`0` to `30 dB`, giving the first few dB the most visual room), with a **white peak-hold tick** held for 2 seconds and a numeric dB readout below.
   - **Top-right readout:** shows the active **`depth <N>%`** wet/dry blend.
3. **Closed rail by default:** because OTT has 8 controls, a newly added device opens with its side rail collapsed. Hover over the display to reveal the compact **bottom dock** (holding all controls plus **Preset**), or click the **eye** button at top right to pin the full side rail open (where the **Sidechain** selector also lives).

Tips:
- **Depth is your best dial:** even the heaviest preset (**Classic OTT**, **Smash**, **Drum smash**) becomes clean studio glue when you pull **Depth** down to **`20–45%`**. Because OTT delays the dry signal by the same 6 ms as the compressed bands, parallel **Depth** blending stays completely phase-aligned.
- **Upward brings out texture, Downward tightens peaks:** raise **Upward** to pull reverb tails, synth shimmer, breath, and room ambience forward; raise **Downward** to clamp spikes and lock uneven notes into a steady wall.
- **Silence stays silent:** OTT's upward compressor smoothly fades its lift to zero between `−80 dBFS` and `−95 dBFS`, so empty gaps between notes or clips will not drag up background hiss.

## Direct picture handles
You can shape OTT straight on the canvas with five draggable dots plus background dragging:
- **Red dot (LOW column):** drag **up or down** for **Low** band gain (`−12.0 to +12.0 dB`).
- **Yellow dot (MID column):** drag **up or down** for **Mid** band gain (`−12.0 to +12.0 dB`).
- **Cyan dot (HIGH column):** drag **up or down** for **High** band gain (`−12.0 to +12.0 dB`).
- **White dot (far right edge):** drag **down or up** for **Downward** compression (`0%` near the top to `100%` near the bottom, tracking the dashed white threshold line).
- **Green dot (far right edge):** drag **up or down** for **Upward** compression (`100%` at the top to `0%` at the bottom).
- **Empty background (anywhere off the dots):** drag **up or down** to adjust **Depth** (`0%` to `100%`).

## What each control does, in sound terms

### Presets and external sidechain (top of rail)
- **Preset**: 22 level-matched presets grouped into **Basics**, **Bass**, **Drums**, **Vocals**, **Synths**, **Master**, **Psytrance**, and **Direction**.
- **Sidechain** (`Own sound` *(default)* or another track): lets any other track drive OTT's three band detectors instead of the track's own audio. OTT splits the sidechain key through matching 120 Hz and 2.5 kHz crossovers, so a kick's sub punch triggers only OTT's Low band while its click triggers the High band. Click **Sidechain** in the open side rail to pick a source track and tap point (**After its effects**, **After its fader**, **Before its effects**, or **After a device**), or drag a cable to this track in the Mixer and choose **`OTT on <Track> listens to <Source>`**.

### Dynamics and blend sliders
- **Depth** (`0 to 100%`, default `100%`): parallel mix between the dry signal (`0%`, time-aligned to **Look-ahead**) and the three-band OTT output (`100%`). **`15–35%`** adds subtle density and polish on buses, vocals, and masters; **`45–70%`** lifts leads, pads, and hats without crushing transients; **`80–100%`** gives the classic heavy OTT sound-design squash.
- **Time** (`10 to 1000 ms`, default `120 ms`): sets how quickly all three bands recover (release time) after clamping a peak or lifting a quiet tail, while attack stays fixed at a fast **3 ms**. Fast values (**`30–80 ms`**) sound aggressive, gritty, and energetic on rolling bass, growls, and FX; medium values (**`90–160 ms`**) suit leads, vocals, and general squash; slow values (**`200–400 ms`**) smooth out pads, atmospheres, and mix-bus glue without pumping.
- **Upward** (`0 to 100%`, default `70%`): controls how strongly quiet signals below `−28 dBFS` are lifted in each band (scaling the upward ratio from `1:1` at `0%` up to `6:1` at `100%`, with a ceiling of up to `+18 dB` of lift). Raising **Upward** brings out air, fizz, synth sustain, reverb tails, and low-level detail; lowering it toward `0%` turns OTT into a pure downward multiband compressor.
- **Downward** (`0 to 100%`, default `75%`): controls how hard loud peaks above the dashed white threshold line are compressed in each band (lowering the soft-knee threshold from `−10 dB` at `0%` down to `−48 dB` at `100%` and steepening the ratio from `2:1` up to `16:1`, with automatic make-up gain built in). Raising **Downward** flattens uneven dynamics and locks peaks into a tight ceiling; lowering it lets transients punch through while **Upward** lifts the body underneath.

### Band balance and output knobs
- **Low** (`−12.0 to +12.0 dB`, default `0.0 dB`): post-compression level trim for frequencies **below 120 Hz**. Boost (`+1 to +4 dB`) to reinforce rolling bass and sub weight; cut (`−3 to −6 dB`) on leads, hats, pads, and FX so upward compression does not bloat low-end rumble.
- **Mid** (`−12.0 to +12.0 dB`, default `0.0 dB`): post-compression level trim for **`120 Hz` to `2.5 kHz`**. Nudge up (`+1 to +3 dB`) to push leads, snarls, and drum body forward, or pull back slightly (`−1 to −2 dB`) on basslines to leave clean pocket room.
- **High** (`−12.0 to +12.0 dB`, default `0.0 dB`): post-compression level trim for frequencies **above 2.5 kHz**. Boost (`+2 to +6 dB`) for classic bright OTT sparkle and air on plucks, pads, and vocals; pull down (`−2 dB`) on basslines and sharp hi-hats to tame harsh top fizz.
- **Output** (`−12.0 to +12.0 dB`, default `0.0 dB`): final master level trim applied **after** the **Depth** wet/dry blend, so you can match loudness against bypass regardless of how much parallel **Depth** you dial in.

### Built-in presets (22)
- **Basics (5):** Classic OTT *(initial preset)*, Gentle glue, Bright air, Bass tamer, Smash.
- **Bass (2):** Bass punch, Growl and wobble.
- **Drums (2):** Drum smash, Hat and top tamer.
- **Vocals (2):** Vocal shine, Smooth vocal.
- **Synths (3):** Pad lift, Lead presence, Fizz and sparkle.
- **Master (2):** Master mild, Master loud.
- **Psytrance (4):** Rolling bass bite, Lead sparkle, Atmosphere bloom, FX and zap crunch.
- **Direction (2):** Upward only, Downward only.

## Four quick recipes (starting points)

1. **Tight, punchy psytrance rolling bass.** Load **Psytrance > Rolling bass bite** (`Depth: 85%`, `Time: 60 ms`, `Upward: 65%`, `Downward: 75%`, `Low: +3 dB`, `Mid: −1 dB`, `High: −2 dB`, `Output: 0 dB`) after your bass synth and drive. Every 16th note locks to the same weight with crisp top click and zero mud. If you want tighter peaks with less upward buzz between notes, switch to **Basics > Bass tamer** (`Upward: 20%`, `Downward: 70%`, `Time: 150 ms`) and tune **Depth** between `40%` and `70%`.
2. **Present lead or vocal that cuts straight through the mix.** On a psy lead or synth hook, load **Psytrance > Lead sparkle** (`Depth: 55%`, `Time: 70 ms`, `Upward: 55%`, `Downward: 60%`, `Low: −4 dB`, `Mid: +1 dB`, `High: +3 dB`, `Output: +2 dB`) or **Synths > Lead presence** (`Mid: +3 dB`). On vocals, load **Vocals > Vocal shine** (`Depth: 45%`, `Time: 120 ms`, `Low: −2 dB`, `High: +3 dB`) and nudge **Depth** between `25%` and `50%` until the voice sits effortlessly on top without sibilance turning sharp.
3. **Lush pad bloom and quiet-tail lift.** On atmospheric pads, choirs, or textured reverbs, load **Psytrance > Atmosphere bloom** (`Depth: 60%`, `Time: 300 ms`, `Upward: 75%`, `Downward: 20%`, `Low: −6 dB`, `Mid: 0 dB`, `High: +2 dB`) or **Synths > Pad lift** (`High: +5 dB`, `Time: 250 ms`). The slow release and high **Upward** lift bring hidden shimmer and reverb tails forward while keeping the bottom end out of the kick and bass.
4. **Parallel drum-group excitement or subtle mix-bus polish.** On a drum bus, load **Drums > Drum smash** (`Time: 50 ms`, `Upward: 75%`, `Downward: 80%`, `Mid: +2 dB`, `High: +2 dB`) and pull **Depth** back to **`25–40%`** so the dry transients stay punchy while room tails and snare crack swell underneath. On the Master bus, start from **Master > Master mild** (`Depth: 20%`, `Time: 300 ms`, `Upward: 25%`, `Downward: 30%`, `High: +1 dB`) or **Basics > Gentle glue** (`Depth: 30%`), and trim **Output** so A/B bypass matches loudness.

## If it does not sound right
- **The sound turns harsh, brittle, or overly bright:** **Classic OTT** runs at `100%` Depth with strong upward lift on the High band (`> 2.5 kHz`). Pull **Depth** down to **`25–50%`**, trim **High** by `−1 to −4 dB`, or lower **Upward** (`25–45%`) so top-end fizz settles back into place.
- **The `GR dB` bars read `0.0` even though I clearly hear the sound getting louder:** the three narrow `GR dB` bars show net **downward** gain reduction only. When **Upward** lift outweighs **Downward** reduction (for example in **Direction > Upward only** or on quiet passages), the net gain is positive and the downward GR meters stay at `0.0` — that is normal.
- **My bass or kick loses punch and feels squashed flat:** lower **Depth** to **`30–60%`** so dry transients blend back in cleanly, raise **Time** (`120–250 ms`) so OTT does not pump aggressively between hits, and lower **Upward** (`15–35%`) if low-end tails are swelling too loudly.
- **Low rumble swells up on leads, hats, or pads:** OTT lifts quiet low-frequency rumble below 120 Hz just like any other band. Pull the **Low** knob down (`−4 to −12 dB`), or place a high-pass filter in [Pro EQ](pro-eq.md) before OTT.
- **The white Downward dot and green Upward dot overlap on the right edge of the display:** both dots travel vertically along the same right-hand track. If they sit on top of each other (around `Downward 32%` and `Upward 63%`), hover the display to adjust **Upward** or **Downward** in the bottom dock, or click the **eye** button to open the side rail.
- **I cannot find the Sidechain selector:** click the **eye** button in the top-right corner of the OTT header to open the full side rail — the **Sidechain** button sits right below **Preset**.
