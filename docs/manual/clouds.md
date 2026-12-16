# Clouds: a plain-language guide

Clouds is a granular effect that slices the last few seconds of incoming audio into tiny overlapping snippets ("grains") and rearranges them into lush ambient pads, shimmering pitch clouds, reverse washes, dusty crackle, frozen drones, or rhythmic stutters. It holds up to **64 simultaneous grains** over an internal buffer of several seconds, runs in both 421Thalamus and the web engine with zero extra latency, and sits in **Space & time** (in the track Add Effect menu) and **Delay & space** (in the Effects browser).

(Source of every name, range, and default below: the Clouds panel, presets, tooltips, display, and `al-snd-cld` core in `index.html`, and the native engine in `native/engine/core/dev_cld.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or start from Soft cloud.** Open **Preset** for 12 starting points across **Textures**, **Pitch**, and **Creative** — from gentle atmospheric smear to octave shimmer, reverse wash, stutter, and infinite frozen drones.
2. **Read the live grain picture:**
   - **White vertical line:** marks **Position** — how far back in time (`0 to 2000 ms`) new grains are grabbed from the audio buffer. Faint vertical grid lines mark every `500 ms` across the timeline.
   - **Light-blue arcs:** visualize the cloud of grains scattered around **Position**. Wider arcs reflect longer **Size** (and pitch playback speed), and taller, rounder arches show higher **Smooth** fade-in/out edges.
   - **Soft spectrum behind the arcs:** shows the live output frequency balance.
   - **Top status line:** summarises **Position** (`ms back`), **Size** (`grains ... ms`), **Density** (`/s`), plus the **Pitch** shift (when not zero) and **frozen** whenever **Freeze** is ticked.
3. **Drag the three main dots directly on the picture, or fine-tune in the side rail.** Click the **eye** button on the right edge whenever you want to collapse or reopen the side rail of knobs.

Tips:
- **Automatic level balance:** as you turn **Density** or **Size** up, Clouds automatically scales the overlapping grains so the cloud stays close to the input volume instead of suddenly getting louder.
- **No clicks while tweaking:** **Feedback**, **Mix**, and **Output** glide smoothly over 10 ms, **Freeze** fades the recorder in/out over 30 ms, and **Position**, **Size**, **Pitch**, **Scatter**, and **Spread** take effect cleanly on each new grain.
- **High quality reading & sleep:** Clouds follows the project's **High quality** setting (**Settings > Project > High quality**, on by default) — High quality uses smoother 4-point Hermite playback for cleaner highs when pitching grains up or down, while Classic uses lighter linear reading. In 421Thalamus, each Clouds device gets its own deterministic grain stream from its device ID (so playback and bounce sound identical), and when unfrozen it automatically sleeps after a buffer-length (~5 s) of silence.

## Direct picture handles
You can adjust four core settings straight on the display:
- **Blue dot (on the white Position line):** drag sideways to set **Position** (`0 to 2000 ms`), and up or down to set **Size** (`10 to 500 ms`).
- **Amber dot (far right edge):** drag up or down to set **Density** (`1 to 100 /s`).
- **Green dot (just left of the amber dot):** drag up or down to set **Mix** (`0 to 100 %`).

## What each control does, in sound terms

### Buffer hold and grain core
- **Freeze** (`Off` or `On`, default `Off`): stops recording new audio into the buffer (with a smooth 30 ms fade) and keeps whatever is already inside looping through the grains like an endless drone or pad. Untick **Freeze** to start capturing incoming audio again.
- **Position** (`0 to 2000 ms`, default `400 ms`): how far back in time each grain is taken from the last two seconds of sound. Short values (**0–150 ms**) hug what is playing right now; longer values (**500–2000 ms**) reach back into earlier notes like a drifting memory.
- **Size** (`10 to 500 ms`, default `120 ms`): the length of every grain. Very short grains (**10–40 ms**) sound rough, sparkly, dusty, or buzzy; medium grains (**80–180 ms**) blur notes into a soft haze; long grains (**220–500 ms**) preserve phrases and chords for smooth pads and reverse washes.
- **Density** (`1 to 100 /s`, default `20 /s`): how many new grains start each second (up to 64 active at once). Low settings (**1–10 /s**) let individual droplets or stutters stand out; higher settings (**25–100 /s**) blend overlapping grains into a thick, continuous cloud.

### Pitch, scatter, and motion
- **Pitch** (`−24 to +24 st`, default `0 st`): plays every grain faster or slower in semitones. **+12 st** creates an octave-up shimmer, **+7 st** adds a fifth-above harmony, and **−12 st** drops the cloud an octave down for deep, dark weight.
- **Scatter** (`0 to 100 %`, default `30 %`): randomly shifts where each grain starts around **Position** (up to ±500 ms at `100 %`). At **0 %**, grains grab the same spot for clean repeats or stutters; higher values scatter them across the buffer for a smooth, cloud-like wash.
- **Pitch random** (`0 to 100 %`, default `0 %`): adds a random pitch offset to every grain — up to **±12 semitones** (±1 octave) at `100 %`. Subtle settings (**3–10 %**) give a gentle tape-warble or chorus detune; higher settings (**25–100 %**) turn notes into swirling sci-fi or crystalline scatter.
- **Reverse** (`0 to 100 %`, default `0 %`): the percentage chance that each new grain plays backwards. Try **25–50 %** for subtle dreamy swells mixed with forward sound, or **100 %** for a full backwards wash.
- **Smooth** (`0 to 100 %`, default `80 %`): shapes the fade-in and fade-out edges of each grain. Low values (**0–30 %**) give crisp, choppy, clicky edges for stutters and glitch textures; **100 %** gives every grain a full bell-shaped (Hann) fade for seamless, liquid pads.
- **Timing** (`0 to 100 %`, default `50 %`): controls how regularly grains trigger. At **0 %**, grains fire at strict machine-like intervals (great for rhythmic stutters); at **100 %**, they trigger at completely random moments like falling rain.
- **Spread** (`0 to 100 %`, default `70 %`): places each grain at a random left-to-right stereo pan position. **0 %** keeps the cloud focused in the center; **70–100 %** opens a wide, enveloping stereo field.

### Feedback and output
- **Feedback** (`0 to 95 %`, default `20 %`): routes the grain cloud back into the recording buffer through gentle soft-clipping (`tanh`), so grains get re-sliced into ever-evolving layers. Moderate values (**25–55 %**) build lush tails and rising pitch shimmers; high values (**65–95 %**) create long, glowing ambient washes without runaway overload. *(Feedback pauses while **Freeze** is on, since buffer writing is stopped.)*
- **Mix** (`0 to 100 %`, default `50 %`): crossfade between the dry signal (**0 %**) and the wet grain cloud (**100 %**). Set to **100 %** when using Clouds on a send/return track or for pure frozen drones.
- **Output** (`−24 to +24 dB`, default `0 dB`): final volume trim after the dry/wet mix, handy for level-matching when comparing bypassed vs. active.

### Presets (12 built-in)
- **Textures:** Soft cloud *(default)*, Pad maker, Dust, Tape smear.
- **Pitch:** Shimmer up, Octave down, Wobbly pitch, Fifth cloud.
- **Creative:** Reverse wash, Stutter, Frozen drone, Rain room.

## Four quick recipes (starting points)

1. **Lush evolving pad from any pluck or vocal.** Start from **Textures > Pad maker** (**Size 300 ms**, **Density 30 /s**, **Scatter 50 %**, **Smooth 100 %**, **Feedback 45 %**, **Mix 70 %**). Play a sparse chord or vocal phrase, then raise **Position** to **600–900 ms** so the cloud drifts lazily behind the dry notes. Tick **Freeze** at a sweet chord moment and set **Mix** to **100 %** to hold it as an infinite background bed.
2. **Crystalline octave shimmer wash.** Start from **Pitch > Shimmer up** (**Pitch +12 st**, **Size 250 ms**, **Density 24 /s**, **Scatter 20 %**, **Smooth 100 %**, **Feedback 55 %**, **Mix 45 %**). Because **Feedback** re-slices already-pitched grains, each pass climbs another octave into an airy halo. Pull **Feedback** down to **30–40 %** for a gentler single-octave sparkle, or switch **Pitch** to **+7 st** (**Fifth cloud**) for a harmonic sci-fi glow.
3. **Dreamy backwards swell on leads or guitars.** Start from **Creative > Reverse wash** (**Reverse 100 %**, **Position 900 ms**, **Size 420 ms**, **Density 10 /s**, **Scatter 20 %**, **Smooth 100 %**, **Feedback 50 %**, **Mix 60 %**). Pull **Mix** down to **25–40 %** on busy grooves so the original attack stays clear while backwards trails bloom between notes.
4. **Crisp rhythmic glitch stutter.** Start from **Creative > Stutter** (**Position 120 ms**, **Size 60 ms**, **Density 8 /s**, **Scatter 0 %**, **Timing 0 %**, **Smooth 30 %**, **Spread 0 %**, **Feedback 0 %**, **Mix 60 %**). Automate **Mix** from `0 %` up to `80–100 %` on the last beat of a bar for a tight robotic repeat, or nudge **Pitch** up to **+12 st** during the fill for a rising stutter break.

## If it does not sound right
- **Grains sound clicky or choppy when you want a smooth pad:** raise **Smooth** toward **85–100 %**, increase **Size** (`200–400 ms`), and add some **Scatter** (`30–60 %`) and **Timing** (`40–70 %`).
- **Nothing new enters the cloud (or it keeps playing forever after playback stops):** check that **Freeze** is unticked (the display's top line shows **frozen** when it is on).
- **The effect sounds too chaotic or out of tune:** lower **Pitch random** toward **0 %** (even `15–30 %` spans several semitones) and check **Pitch** is at **0 st** (or a musical interval like **+7** or **±12 st**).
- **A stutter feels uneven instead of rhythmic:** set both **Scatter** and **Timing** to **0 %** so grains start evenly from the same point in the buffer.
- **High-pitched shimmer sounds slightly gritty:** check that **High quality** is enabled in **Settings > Project > High quality** so Clouds uses 4-point Hermite grain playback instead of linear interpolation.
