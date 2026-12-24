# Mouth Kit: a plain-language guide

Mouth Kit is Fortuan's **beatbox-to-drums instrument**. Beatbox into your microphone and a 7-pad drum kit plays your kicks, snares, hats, claps, rims, and toms live — **your raw voice is never heard**. Four core drums (**Kick**, **Snare**, **Closed hat**, **Open hat**) work right out of the box, and you can teach any of the 7 pads your own mouth sounds in 8 quick hits (saved for you across every project). You can play Mouth Kit's own built-in drum kits, route your beatboxing to **any other instrument track** (such as a full [Drum kit](drum-kit.md)), and record your beatboxed grooves straight into back-dated MIDI clips. Mouth Kit runs in both **421Thalamus** and the **web engine**, ships with **4 built-in kits**, and lives under **Voice** in the **Instruments** browser.

*(Want to sing, whistle, or beatbox live into **any** instrument or VST3 plug-in on a track—automatically reusing your taught Mouth Kit sounds in `Drums` mode? See [Sing](sing.md). Want to hum or sing melodies into a key-locked synth? See [Sing Synth](sing-synth.md). Want a 16-pad drum machine with custom audio slices and a stacked Kick Designer that Mouth Kit can trigger? See [Drum kit](drum-kit.md). For sculpting a standalone kick drum, see [Kick Designer](kick-designer.md). For gluing and thickening your recorded drum bus, see [Drum Bus](drum-bus.md) and [Glue Compressor](glue-compressor.md).)*

(Source of every detector threshold, window, pad layout, knob range, default, tooltip, recording rule, and kit preset below: `vxkFeatF`, `vxkWLF` (`al-vxk`), `VXK_C`/`VXK_N`/`VXK_DEF`/`VXK_NM`/`VXK_SAY`, `VXKPRE`/`vxkParams`, `VXK_LAT`, `vxkClass`/`vxkVel`, `vxkHit`/`vxkTail`, `vxkDraw`, `VXKTIP`, `vxkDev`, `vxkInit`, `vxkTgtSel`/`vxkRecHit`, `NPVK`/`npVkSend`, and `PRZDEF.vxkit` in `index.html`, plus `al::inst::VxKit` in `native/instruments/vx_kit.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Put on headphones and click `Listen`.** Adding Mouth Kit loads **`Psytrance kit`** with **`Balanced`** detection (`~23 ms` analysis window). Click **`Listen`** in the top-left — or **arm the track** — to open your microphone (using the input device and channel set in **Settings › Audio**). Keep headphones on so speaker playback does not re-trigger the microphone.
2. **Beatbox straight away on the 4 core pads.** **Kick** (`b`/`p`/`"boom"`), **Snare** (`"pf"`/`"k"`/`"psh"`), **Closed hat** (`"t"`/`"ts"`), and **Open hat** (`"tsss"`) are active immediately using built-in starting examples. Each detected hit lights up its pad with a white confidence ring, and a hat that keeps ringing `80 ms` later automatically opens into an **Open hat** (while a short hit chokes an open hat back to closed).
3. **Teach your own sounds (and unlock Clap, Rim, and Tom).** Click any pad on the display (or in the pad bar) and click **`Teach <pad>`**, then make your sound **8 times** into the mic. Teaching makes recognition dramatically more accurate for your voice and microphone, unlocks the three extra dimmed pads (**Clap**, **Rim**, and **Tom** — each activates after at least `3` taught hits), and is remembered for you in every future project.
4. **Play any other drum track or record straight to MIDI.** Leave the target menu on **`Plays this kit`** to use Mouth Kit's 4 built-in kits, or switch it to **`Plays <Track name>`** to drive a [Drum kit](drum-kit.md) or any other instrument track live. Arm the Mouth Kit track and press **Record** to write every beatboxed hit as a `1/16`-note General MIDI drum hit — automatically back-dated by the analysis delay so your groove lands right on time.

## The 7 pads and MIDI layout

Mouth Kit uses the exact same General MIDI drum notes as Fortuan's [Drum kit](drum-kit.md), so patterns recorded with Mouth Kit play identically on any Drum kit track:

| Pad | Note (MIDI) | Active by default? | Suggested mouth sound |
|---|---|---|---|
| **Kick** | `C1` (`36`) | Yes (built-in examples) | `b`, `p`, or a low `"boom"` |
| **Snare** | `D1` (`38`) | Yes (built-in examples) | `"pf"`, `"k"`, or `"psh"` |
| **Closed hat** | `F♯1` (`42`) | Yes (built-in examples) | A short `"t"` or `"ts"` |
| **Open hat** | `A♯1` (`46`) | Yes (built-in examples) | A long `"tsss"` |
| **Clap** | `D♯1` (`39`) | Dimmed until taught (`≥ 3` hits) | A sharp `"ka"` or a click |
| **Rim** | `C♯1` (`37`) | Dimmed until taught (`≥ 3` hits) | A tongue click |
| **Tom** | `A1` (`45`) | Dimmed until taught (`≥ 3` hits) | A hummed `"dum"` |

*(Note: MIDI note `36`, the standard General MIDI Bass Drum note, is **`C1`** in Fortuan, as in Ableton Live. Some hardware manuals call it `C2`.)*

## The live pad display

- **Seven clickable pads:** click any pad to select it for editing or teaching and hear it immediately (`85%` velocity). The currently selected pad has a thicker coloured border. **Clap**, **Rim**, and **Tom** appear dimmed until you teach them at least `3` hits.
- **Hit glow & white confidence ring:** whenever your microphone triggers a pad, it flashes in its colour and draws a white circular arc around the centre showing how sure Mouth Kit was (`0%` to `100%`, fading over `1.5 s`). Low-confidence hits (`< 15%`) automatically play slightly softer (`70%` velocity) so uncertain triggers stay subtle.
- **Taught-hit dots:** up to `8` small coloured squares along the bottom of a pad show how many of your own hits are stored for that sound. (If you teach a pad again, Mouth Kit keeps your newest `12` hits.) While teaching is active, a dashed white border wraps the pad being taught.
- **Top-left readout:** shows the active kit preset (or **`Plays <Track name>`** when routing to another track), the listening mode (`Fast`, `Balanced`, or `Accurate`), and the estimated analysis delay (`about 15`, `23`, or `33 ms`).
- **Top-right status:** prompts **`Press Listen, then beatbox. Use headphones.`**, switches to **`Listening: beatbox`** or **`Last: <Pad> · <N>% sure`** while live, and displays **`Teaching: make <sound prompt>, N of 8`** while teaching.
- **Right-edge level meter:** shows live microphone level from `−70 dB` to `−10 dB` with a horizontal white **`Gate`** marker. The bar turns amber whenever your input rises above the gate.

## What each control does, in sound terms

### Listening, speed, and routing (top row)
- **`Listen`** / **`Listening`** (toggle button): opens or closes your microphone input (device and mono/Left/Right channel come from **Settings › Audio**). Never plays raw mic audio. Switches on automatically when you arm the Mouth Kit track.
- **Listening window** (3 buttons, default **`Balanced`**): sets how long Mouth Kit inspects the start of each hit before firing the pad:
  - **`Fast`** (`12 ms` window, `~15 ms` analysis delay): snappiest live feel for fast beatboxing, with less time to tell similar sounds apart.
  - **`Balanced`** (`20 ms` window, `~23 ms` analysis delay): everyday sweet spot between tight response and clean separation.
  - **`Accurate`** (`30 ms` window, `~33 ms` analysis delay): hears more of each syllable's body and tail to mix up fewer sounds, with slightly more latency.
  *(Teaching captures all three window lengths at once, so you can switch between `Fast`, `Balanced`, and `Accurate` anytime without re-teaching.)*
- **Target track menu** (default **`Plays this kit`**): chooses where your beatboxed hits go — either Mouth Kit's own 7 pads (**`Plays this kit`**) or **`Plays <Track name>`** for any other instrument track in your song (for example a [Drum kit](drum-kit.md) with custom sliced samples or a stacked [Kick Designer](kick-designer.md)). When routed to another track, MIDI recording writes the take directly onto that target track.

### Pad bar and teaching (middle rows)
- **Pad selector** (`Kick`, `Snare`, `Closed hat`, `Open hat`, `Clap`, `Rim`, `Tom`): selects a pad and triggers a preview hit. The three pad knobs below and **`Teach`** / **`Forget pad`** apply to the chosen pad.
- **`Teach <pad>`** / **`Teaching N/8`** (toggle button): opens the mic (if not already listening) and records **8 hits** of your own voice for the selected pad, then finishes automatically. Clicking it again cancels early. Your taught hits are saved per user and travel with you into every project, and once you have at least `6` taught hits across any pads, Mouth Kit also calibrates its velocity curve to your own loudest and softest hits.
- **`Forget pad`**: deletes your taught hits for the selected pad (**Kick**, **Snare**, **Closed hat**, and **Open hat** return to their built-in starting examples; **Clap**, **Rim**, and **Tom** deactivate until taught again).
- **`Forget all`**: clears every taught sound across all 7 pads at once.

### Pad and kit knobs (bottom row)
- **`Tune`** (`−24 st` to `+24 st`, default `0 st`, snaps in `1 st` steps): shifts the selected pad's pitch up or down in semitones.
- **`Decay`** (`0.2×` to `4×`, default `1×`): shortens or lengthens how long the selected pad rings *(also the default destination for MIDI channel pressure)*.
- **`Level`** (`0%` to `100%`, default `80%`, `70%` on **Open hat**): adjusts the volume of the selected pad relative to the rest of the kit.
- **`Gate`** (`−70 dB` to `−20 dB`, default `−48 dB`): minimum microphone level needed before a sudden `9 dB` rise triggers a hit (with a `50 ms` guard against accidental double hits). Raise it just above room noise and breathing.
- **`Kit level`** (`0%` to `150%`, default `90%`): overall output level of Mouth Kit's built-in kit. *(With **421Thalamus** active, `Kit level` reaches full level at `100%`.)*

*(Engine note: with **421Thalamus** on, Mouth Kit's hit detector, 21-feature classifier, hat ring-out check, and drum playback all run directly inside the native audio engine on the monitored input buffer for the lowest possible beatbox-to-sound latency, while sending hit, confidence, and teaching events back to the display and MIDI recorder. Recorded MIDI clips and keyboard notes play the exact same 7-pad drum engine in both 421Thalamus and the web engine.)*

## Built-in kits (4)

Pick a kit from the device header's preset menu (each sets the kick model and per-pad `Tune`, `Decay`, and `Tone`):

- **Psytrance kit** *(default when added)* — Punchy `Psy · Zap` kick with bright, tight snare (`Decay 0.9×`), crisp hats (`Closed 0.8×`, `Open 0.9×`), snappy clap, pitched-up rim (`+2 st`), and tight tom (`−3 st`, `0.8×`).
- **Techno kit** — Classic `Techno 909` kick, darker snare, longer open hat and clap (`1.25×`), and deep tom (`−5 st`).
- **808 kit** — Long `Trap 808` sub kick, darker low snare (`−2 st`, `1.3×`), tight closed hat (`0.7×`), long open hat (`1.4×`) and clap (`1.3×`), and subby low tom (`−7 st`, `1.6×`).
- **Acoustic-ish kit** — Warm `Lo-fi thump` kick with longer natural-ringing snare (`1.4×`), open hat (`1.6×`), and tom (`−2 st`, `1.4×`), plus softer clap and low rim (`−2 st`).

## Three quick recipes (starting points)

1. **One-minute personalized beatbox groove.** Add Mouth Kit (default **`Psytrance kit`**), put on headphones, and teach the four core pads first: select **Kick** → **`Teach kick`** (8 crisp `"b"`/`"p"` hits), **Snare** → **`Teach snare`** (8 sharp `"pf"` or `"k"` hits), **Closed hat** → **`Teach closed hat`** (8 tight `"t"` hits), and **Open hat** → **`Teach open hat`** (8 long `"tsss"` hits). Leave the window on **`Balanced`**, arm the track, hit **Record**, and lay down a 4-bar groove. Every hit lands back-dated onto the grid, and you can tighten timing or tweak individual hits in the Piano Roll right after.
2. **Drive a custom Drum kit or sliced breakbeat with your mouth.** Add a [Drum kit](drum-kit.md) track (load any of its 19 genre kits or slice a favourite drum loop onto its pads), then add a Mouth Kit track and set its top-row routing menu to **`Plays Drum kit`**. Keep **`Listen`** on and arm the Mouth Kit track: your beatboxing now plays the Drum kit's custom kicks, snares, hats, and slices live — and pressing **Record** writes the MIDI drum pattern directly onto the Drum kit track.
3. **Add tongue-click rims, claps, and hummed toms for minimal techno.** Load **`Techno kit`**, switch the listening window to **`Accurate`** (`~33 ms`) so Mouth Kit has extra time to separate extra percussive sounds, and teach **`Rim`** (8 sharp tongue clicks), **`Clap`** (8 crisp `"ka"` hits), and **`Tom`** (8 short hummed `"dum"` notes). Nudge **Tom** **`Decay`** up to `1.4×` and **Rim** **`Tune`** to `+3 st` for a bouncing minimal percussion loop, then send the track to [Echo delay](echo-delay.md) or [Space reverb](space-reverb.md).

## If it does not sound right
- **Kick and snare (or snare and hat) keep getting mixed up:** teach each pad **8 hits** of your own voice using **`Teach`** — the built-in examples are synthetic starting guesses and cannot match your voice and mic capsule. Make each sound distinct (for example, low lip-pop `"p"` for kick, sharp breathy `"pf"` or inward `"k"` for snare, crisp `"t"` for hat) and try **`Accurate`** mode.
- **Clap, Rim, or Tom never trigger when I beatbox:** those three pads start inactive (dimmed) so they do not steal hits from your core four drums. Select each one you want to use and teach it at least `3` hits (ideally all `8`) with **`Teach`**.
- **Speakers or room noise keep firing random drums:** put on headphones so the drum sounds do not bleed back into the microphone, and raise **`Gate`** until the white line on the right-edge meter sits safely above your room's idle level and normal breathing.
- **Fast doubles miss the second hit:** Mouth Kit enforces a `50 ms` guard after every detected hit so a single loud syllable cannot double-trigger. Very fast rolls faster than `~20` hits per second (`1/32` notes above `~150 BPM`) will be thinned by the guard; record the main groove with your mouth and paint ultra-fast rolls in the Piano Roll.
- **I clicked another pad while teaching, and it kept teaching the previous pad:** finish the 8 hits or click **`Teaching N/8`** once to cancel teaching before selecting a different pad, then click **`Teach`** for the new pad.
- **Live beatboxing feels slightly behind the beat:** switch from **`Accurate`** to **`Balanced`** or **`Fast`** (`~15 ms` analysis window), and choose a smaller audio buffer in **Settings › Audio**. Recorded MIDI hits are automatically back-dated by the analysis delay so they still sit in time on playback.
