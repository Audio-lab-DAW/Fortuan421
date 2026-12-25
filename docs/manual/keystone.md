# Keystone: a plain-language guide

Keystone is a **key-aware spectral reverb** designed so huge, lush reverb tails never clash with the rest of your song. It builds a smooth stereo hall and runs the late tail through a musical frequency mask that keeps only the notes of your **song key**, an **own scale**, the **chord lane**, another **MIDI track**, or **what it hears** (`Listen`), gently turning out-of-key resonances down. It also includes **Freeze** (locks the ringing tail into an endless pad that each new chord recolours), **Shimmer** (feeds the kept notes an octave up back into the tail), and **Duck** (pulls the reverb out of the way while the dry sound plays).

Keystone runs identically in both **421Thalamus** and the **web engine**, adds **zero latency** to your dry sound and early reflections, and sits under **Space & time** in the track **＋ Add effect** menu (right after Space reverb) and **Delay & space** in the **Effects browser** (short mixer name: **`Keystn`**).

*(Want a classic modulated Hall or Plate without key filtering? See [Hall](hall.md). Want fast convolution rooms with tempo-synced pre-delay? See [Space reverb](space-reverb.md). Want real room impulse files? See [Convolution Reverb](convolution-reverb.md). Want granular or pitched ambient textures? See [Clouds](clouds.md) or [Blur](blur.md).)*

(Source of every name, range, default, and preset below: `task KST` in `index.html`, `tools/edits/kst/kst_core.js` and `kst_ui.js`, `docs/keystone.md`, and `al::kst::Keystone` in `native/engine/core/dev_kstone.h` + `native/engine/core/fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, each of the twelve notes under the room has two bars: white at its left for what the room keeps of that note, amber at its right for what it takes away.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Keystone on a vocal, lead, piano, pad, synth, or send bus.** A freshly added Keystone opens on **Vocals & leads > In-key vocal hall** (`Size 70%`, `Decay 3.2 s`, `Pre-delay 40 ms`, `Damping 8000 Hz`, `Low cut 180 Hz`, `Early 20%`, `Strength 85%`, `Width 30 ct`, `Duck 35%`, `Dry/wet 28%`, `Key from: Song key`). Open **Preset** at the top of the right-hand panel for **12 built-in starting points** across **Vocals & leads**, **Pads & ambient**, and **Rooms & mixes**.
2. **Follow the signal path:** `Input` → **Pre-delay** (glides smoothly without clicks) → splits into two parallel wet paths:
   - **8 Early reflections** (`7–57 ms` scaled by **Size**, blended by **Early**) — completely unmasked and **zero latency**, so the room feels immediate and natural.
   - **Low cut** → **4 input diffusers** → **8-line FDN reverb tail** (`Size`, `Decay`, `Damping`) → **Spectral key mask** (`4096`-point STFT at 44.1/48 kHz, `8192` above 60 kHz, 4× overlap) with **Freeze** and octave-up **Shimmer** feedback.
   - Both wet paths combine, **Duck** under the dry input, pass through a gentle soft limiter (preventing runaway peaks above `−2 dBFS`), and crossfade with the dry audio via **Dry/wet**.
3. **Read the live ring picture:**
   - **12-note circular keyboard:** the 12 pitch classes wrap clockwise like a clock face with **`C`** at 12 o'clock (`C`, `C♯`, `D`, …, `B`). Sharp/flat slices sit slightly darker than natural notes.
   - **Four concentric octave rings:** from the inside out, each note slice shows live tail energy across four registers — low (`100–262 Hz`), low-mid (`262–523 Hz`), high-mid (`523–1047 Hz`), and high (`1047–8000 Hz`).
   - **Blue outer arcs & cyan glow:** notes currently allowed by the key or chord wear a bright blue rim and light up in **cyan-blue** as they ring.
   - **Warm gold glow & drifting dust:** out-of-key notes that leak through (when **Strength** is below `100%`) glow softly in **gold**, while the energy Keystone removes drifts outward past the rim as fading **dust**. *(Set `UI.kstDust = false` if you prefer the ring without drifting dust.)*
   - **Ring centre:** displays the active key or chord (note names like `C E G` when 1–5 notes are active, otherwise the key/scale name, or `LISTENING`), plus **`FREEZE`** (warm gold) when Freeze is active or **`SHIMMER <N>%`** when Shimmer is above `0%`.
   - **Right-hand track & readouts:** the vertical **`STRENGTH`** track sits beside the ring, followed by live **`KEY FROM`** (with **`· HOLD`** when active), **`DECAY`** in seconds, and **`TURNED DOWN`** (a gold bar and percentage showing how much of the reverb tail's energy the key mask is currently removing).
   - **Bottom status strip:** summarises **`SIZE`**, **`PRE`** (ms), **`WIDTH`** (cents), **`MIX`**, and **`DUCK`** (when above `0%`).
4. **Navigate the four parameter tabs:** under the **Preset** menu, controls are organised into **Reverb**, **Key**, **Freeze**, and **Output** (Fortuan remembers your last open tab). Context controls in **Key** (`Root`, `Scale`, `Track`, and `Hold notes`) appear only when the selected **Key from** mode uses them.

Tips:
- **Zero dry latency:** your dry signal and early reflections have **0 ms latency** (nothing is added to delay compensation). The masked late tail arrives one FFT frame later (`~85 ms` at `48 kHz`), blending naturally as part of the reverb's pre-delay.
- **Smooth bass & chord changes:** below roughly `200 Hz` (where individual semitones are narrower than two FFT bins), the key mask fades out gracefully so low fundamentals are never garbled, and chord transitions crossfade smoothly over about `50 ms`.
- **Automatic sleep:** when the input is silent and the tail has decayed (with **Freeze** off), Keystone sleeps to exact zeros and uses almost no CPU (`~0.02%` idle vs. `~0.8%` playing).
- **Web vs. 421Thalamus tempo maps:** both engines produce sample-for-sample matching audio; on songs with tempo changes, **421Thalamus** tracks the full tempo map for `Chord lane` and `MIDI track` lookups, while the web engine follows the current fixed BPM.

## Direct picture handles
You can adjust Keystone's two signature controls straight on the live display (and **Strength**, **Decay**, and **Dry/wet** are boxed as primary dials in the parameter panel):
- **Gold dot (inside the ring centre):** drag up or down to set **Decay** (`0.3 to 60 s`, logarithmic, `0.1 s` steps).
- **Blue dot (on the vertical `STRENGTH` track):** drag up or down to set **Strength** (`0 to 100 %`).

## What each control does, in sound terms

*(Note: a freshly added Keystone loads **In-key vocal hall** first; where the underlying engine default differs from that starting preset, both are noted below.)*

### `Reverb` tab
- **Size** (`0 to 100 %`, engine default `55 %`, opening preset `70 %`): scales the virtual room dimensions — both the 8 early reflection tap times (`0.4× to 1.3×`) and the 8 FDN tail lines (`0.25× to 1.75×`). Low values (`15–35 %`) feel intimate and close; high values (`75–100 %`) open into vast halls and cathedrals. Glides smoothly (~80 ms on the tail, ~50 ms on early taps) without clicks.
- **Decay** (`0.3 to 60 s`, logarithmic, engine default `4 s`, opening preset `3.2 s`): how long the late reverb tail takes to drop by 60 dB (`RT60`). Because out-of-key clutter is removed, you can push **Decay** much longer (`6–25+ s`) than on an ordinary reverb without turning the mix to mud.
- **Pre-delay** (`0 to 250 ms`, engine default `20 ms`, opening preset `40 ms`): delays the wet reverb relative to the dry audio (glides smoothly over 50 ms so automation never clicks). Use **`20–60 ms`** on vocals and leads to keep attacks upfront; use **`60–120 ms`** for big rhythmic swells.
- **Damping** (`1000 to 20000 Hz`, logarithmic, engine default `7000 Hz`, opening preset `8000 Hz`): low-pass filter inside the reverb feedback loop controlling how quickly highs fade out as the tail rings. Lower settings (`2000–4500 Hz`) yield a dark, velvety cathedral; higher settings (`9000–16000 Hz`) keep airy sparkle and bright shimmer.
- **Low cut** (`20 to 1000 Hz`, logarithmic, engine default `120 Hz`, opening preset `180 Hz`): high-pass filter before the late reverb tail (your dry bass and early reflections stay untouched). Raise to **`180–350 Hz`** on vocals, leads, and full mixes so low notes never bloat the wash.
- **Early** (`0 to 100 %`, engine default `25 %`, opening preset `20 %`): level of the 8 stereo early reflections that arrive right after **Pre-delay** without passing through the spectral key mask. Higher settings (`40–70 %`) give tight, realistic room presence; lower settings (`0–15 %`) emphasize the pure, floating spectral tail.

### `Key` tab
- **Key's notes** (`Stay` / `Go`): with **Stay** only the notes of the key ring on. **Go** is the other way round: the key's notes are taken out of the reverb, narrow and deep, so whatever plays them stays clear in front of a big space. What is left is brought up by as much as 12 dB, so it is as loud as the whole reverb would be. **Strength** is then how deep they are cut and **Width** how far around each note (up to 45 ct). A click on the word *Keeps* or *Takes out* under the picture changes it too. Presets: **Out of the way**.
- **Strength** (`0 to 100 %`, engine default `80 %`, opening preset `85 %`): how strongly Keystone turns down frequencies that fall outside the allowed notes.
  - **`0 %`**: mask bypassed — acts as a lush, unmasked hall reverb.
  - **`50–75 %`**: gentle harmonic tidying that preserves natural room colour while softening clashes.
  - **`80–95 %`**: clean, musical in-key tails even at 10–25 second decays.
  - **`100 %`**: strict note-only filtering that turns even noisy drums or chromatic lines into pure chord tones.
- **Width** (`5 to 100 ct`, engine default `30 ct`): how wide the kept frequency window is on each side of every allowed note, in cents (100 cents = 1 semitone), with a smooth fade-out slope beyond it.
  - **Narrow (`10–25 ct`)**: laser-tight, synth-like harmonic focus — great for huge chord washes and psy leads.
  - **Medium (`30–45 ct`)**: natural tolerance for vocal vibrato, acoustic piano stretch tuning, and chorus-widened synths.
  - **Wide (`60–100 ct`)**: softer, looser filtering that lets expressive pitch bends and overtones breathe.
- **Key from** (`Song key`, `Own scale`, `Chord lane`, `MIDI track`, `Listen`, default **`Song key`**): chooses where Keystone gets its allowed notes:
  - **`Song key`**: follows the project key (or the Piano Roll scale when no project key is set). If the project scale is chromatic (`None`), all 12 notes stay open.
  - **`Own scale`**: locks the tail to any fixed **Root** and **Scale** regardless of the project key — handy for modal colours or pedal-tone washes.
  - **`Chord lane`**: reads Fortuan's arrangement **Chord lane** at the playhead and shifts the tail's harmonic mask automatically on every chord change. During gaps with no chord (or while stopped), it falls back to the **Song key** unless **Hold notes** is ticked.
  - **`MIDI track`**: reads the unmuted MIDI notes on any instrument track you choose in **Track** (even if that track is muted in the mixer, so a silent "ghost chord" track works smoothly). Falls back to **Song key** in gaps unless **Hold notes** is ticked.
  - **`Listen`**: analyses the audio ringing inside the reverb over a ~2.5-second rolling memory and automatically keeps the strongest pitch classes it hears — ideal for audio loops, live jams, or unknown keys.
- **The row of twelve notes under the picture** shows what the tail keeps: lit notes ring on, the amber one is the root. Click a note to keep a scale of your own from there. A Keystone from a song saved before 24 December 2026 shows **C major**, because that is what it always played; choose **Song key** to let it follow your song.
- **Root** (`C` through `B`, default `C`; shown only when **Key from** is **`Own scale`**): root note of your custom scale or chord.
- **Scale** (15 choices, default `Minor`; shown only when **Key from** is **`Own scale`**): **`Major`**, **`Minor`**, **`Dorian`**, **`Phrygian`**, **`Lydian`**, **`Mixolydian`**, **`Harmonic minor`**, **`Melodic minor`**, **`Major pentatonic`**, **`Minor pentatonic`**, **`Blues`**, **`Whole tone`**, **`Root and fifth`**, **`Major chord`**, **`Minor chord`**.
- **Track** (`Pick a track` + all instrument tracks; shown only when **Key from** is **`MIDI track`**): selects which instrument track's MIDI clips drive the reverb's allowed notes.
- **Hold notes** (`Off` or `On`, default `Off`; shown for **`Chord lane`**, **`MIDI track`**, and **`Listen`**):
  - In **`Chord lane`** and **`MIDI track`** modes: keeps the most recent chord active across empty gaps (and after stopping playback) instead of falling back to the full Song key.
  - In **`Listen`** mode: freezes the pitch classes Keystone has learned so far and pauses listening until you untick **Hold notes**.

### `Freeze` tab
- **Freeze** (`Off` or `On`, default `Off`): holds a snapshot of the reverb tail's spectrum indefinitely as a smooth, evolving stereo pad with gently turning phases.
  - **Pressed while sound is ringing:** immediately locks the current tail.
  - **Pressed during silence:** arms Keystone to wait for the first sound that arrives and hold that automatically.
  - **Recoloured by new chords:** because the snapshot is stored *before* the key mask, changing the song key, chord lane, or MIDI track smoothly morphs the frozen pad to match every new chord.
- **Shimmer** (`0 to 100 %`, engine default `0 %`): shifts the kept spectral bins up by one octave and feeds them (gently soft-saturated) back into the reverb tank. Because only allowed notes are shifted, the octave halo stays strictly in key and never builds dissonant haze or runaway feedback.

### `Output` tab
- **Duck** (`0 to 100 %`, engine default `0 %`, opening preset `35 %`): pushes the wet reverb down whenever the dry signal plays (fast `5 ms` attack, smooth `300 ms` release) and lets the tail bloom back in the spaces between phrases. Essential for keeping long leads and vocals sharp.
- **Dry/wet** (`0 to 100 %`, engine default `35 %`, opening preset `28 %`): crossfade between the untouched dry track (`0 %`) and the processed wet reverb (`100 %`). Set to **`100 %`** when placing Keystone on a dedicated return/send track.

### Built-in presets (12)
- **Vocals & leads (4):**
  - **In-key vocal hall** *(opening preset)* — `Song key`, `Size 70%`, `Decay 3.2 s`, `Pre-delay 40 ms`, `Damping 8000 Hz`, `Low cut 180 Hz`, `Early 20%`, `Strength 85%`, `Width 30 ct`, `Duck 35%`, `Dry/wet 28%`. A clean hall for vocals: the tail keeps only the notes of the song key.
  - **Long lead tail** — `Song key`, `Size 85%`, `Decay 7 s`, `Pre-delay 60 ms`, `Strength 90%`, `Width 25 ct`, `Duck 45%`, `Dry/wet 32%`. A long tail for leads that never clashes with the next chord.
  - **Psy lead tail (ducked)** — `Song key`, `Size 75%`, `Decay 6 s`, `Pre-delay 80 ms`, `Low cut 300 Hz`, `Strength 95%`, `Width 20 ct`, `Duck 80%`, `Dry/wet 40%`. Bright, long, and heavily ducked under the lead so it fills only the gaps.
  - **Piano bloom** — `Song key`, `Size 60%`, `Decay 4.5 s`, `Damping 6000 Hz`, `Strength 75%`, `Width 40 ct`, `Dry/wet 30%`. A warm bloom for keys; a wider `Width` lets more of the piano's own colour through.
- **Pads & ambient (6):**
  - **Huge chord wash** — `Chord lane`, `Hold notes: On`, `Size 100%`, `Decay 18 s`, `Pre-delay 30 ms`, `Early 10%`, `Strength 95%`, `Width 20 ct`, `Dry/wet 45%`. Follows the chord lane: every chord change cleans the tail to the new chord (`Hold notes` keeps the last chord in gaps).
  - **Shimmer heaven** — `Song key`, `Size 90%`, `Decay 12 s`, `Damping 12000 Hz`, `Low cut 250 Hz`, `Strength 90%`, `Shimmer 60%`, `Dry/wet 40%`. An octave up on the kept notes, fed back into the tail.
  - **Freeze the first sound** — `Song key`, `Freeze: On`, `Size 90%`, `Decay 10 s`, `Strength 90%`, `Dry/wet 50%`. `Freeze` is armed: the first sound that comes in is held as a pad and recoloured by each new key or chord.
  - **Ambient from anything (Listen)** — `Listen`, `Size 95%`, `Decay 14 s`, `Strength 90%`, `Dry/wet 50%`. Listens to what plays and keeps the notes it hears most.
  - **Dark cathedral** — `Song key`, `Size 100%`, `Decay 25 s`, `Damping 2500 Hz`, `Low cut 90 Hz`, `Strength 80%`, `Dry/wet 40%`. A huge, dark space where out-of-key notes fall away.
  - **Follow a MIDI track** — `MIDI track`, `Hold notes: On`, `Decay 6 s`, `Strength 95%`, `Dry/wet 40%`. Pick an instrument track in the **Key** tab so the tail keeps the exact notes that track plays.
- **Rooms & mixes (2):**
  - **Tight in-key room** — `Song key`, `Size 20%`, `Decay 0.9 s`, `Pre-delay 5 ms`, `Early 50%`, `Strength 70%`, `Dry/wet 25%`. A short room with strong early reflections.
  - **Full mix, subtle** — `Song key`, `Size 50%`, `Decay 2 s`, `Low cut 250 Hz`, `Strength 60%`, `Width 40 ct`, `Dry/wet 12%`. A gentle touch of in-key space across a bus or full mix.

## Four quick recipes (starting points)

1. **Crystal-clear vocal or psytrance lead hall.** Start from **Vocals & leads > In-key vocal hall** (or **Psy lead tail (ducked)** for fast electronic leads). Make sure your project key is set (or switch **Key from** to **`Own scale`**). Drag the blue **Strength** dot to **`85–95%`** so passing chromatic notes never blur together, and push **Duck** to **`40–80%`** on the **Output** tab so the tail rises smoothly right in the breathing spaces.
2. **Massive chord-following ambient wash.** Add chords to Fortuan's **Chord lane** (or place long sustained chords on a muted instrument track) and load **Pads & ambient > Huge chord wash** (or **Follow a MIDI track**, then select your chord track in **Key > Track**). Keep **Hold notes** ticked so gaps between chords stay harmonically locked, and watch the ring light up each new chord as the 18-second tail crossfades cleanly on every change.
3. **Morphing frozen shimmer pad from a single hit.** Load **Pads & ambient > Freeze the first sound**, open the **Freeze** tab, and raise **Shimmer** to **`35–55%`**. Switch **Key from** to **`Chord lane`** (or **`MIDI track`**) with **Hold notes** on. Trigger a single guitar pluck, drum hit, or synth note: Keystone captures it into an infinite glowing bed that automatically re-harmonises as your song moves through its chord progression.
4. **Instant harmonic ambience on an unpitched loop or jam.** Drop **Pads & ambient > Ambient from anything (Listen)** onto a vocal sample, field recording, or live guitar track whose key you haven't set yet. Play a bar or two while Keystone learns the dominant pitches (`~2.5 s` window); once you like the glowing notes on the ring, tick **Hold notes** in the **Key** tab to lock that harmonic palette in place.

## If it does not sound right
- **The ring shows all 12 notes lit and `TURNED DOWN` reads `0 %`:** when **Key from** is **`Song key`**, Keystone reads your project key (or Piano Roll scale). If the project scale is set to **`None`** (chromatic), every note is allowed. Either set a project key/scale or switch **Key from** to **`Own scale`**, **`Chord lane`**, **`MIDI track`**, or **`Listen`**.
- **I cannot see `Root`, `Scale`, `Track`, or `Hold notes`:** Keystone hides controls that do not apply to the active **Key from** mode. Pick **`Own scale`** to see `Root` and `Scale`, **`MIDI track`** to see `Track` and `Hold notes`, or **`Chord lane`** / **`Listen`** to see `Hold notes`.
- **Low bass notes are still ringing out of key:** below roughly `200 Hz`, individual semitones are narrower than two FFT bins, so Keystone intentionally fades out the spectral mask there to avoid garbling bass fundamentals. Raise **Low cut** (`150–350 Hz`) on the **Reverb** tab to keep bass out of the reverb tail instead.
- **Short early slapback still sounds unmasked:** the 8 **Early** reflections bypass the FFT so they stay zero-latency and natural. Pull **Early** down toward **`0–10 %`** if you want only the strictly filtered spectral tail.
- **Vocals or expressive leads sound slightly thin or robotic in the tail:** loosen **Width** from `30 ct` up to **`45–65 ct`** (so vibrato and pitch slides stay inside the mask) and ease **Strength** down to **`65–80 %`**.
- **`MIDI track` mode is not following my chords:** check that the chosen track in **Key > Track** is an instrument track containing unmuted MIDI clips (Keystone reads raw clip notes directly, even if the track itself is muted in the mixer), and remember to play the transport so the playhead moves through the timeline.
- **`Freeze` is ticked but nothing is sounding yet:** if you ticked **Freeze** while the reverb was silent, Keystone is armed and waiting — feed any sound into the track and it will catch and hold the first audio that arrives.
- **The tail keeps ringing forever after stopping playback:** check the **Freeze** tab (or look for **`FREEZE`** in gold inside the ring centre) and untick **Freeze** to let the tail decay naturally.
