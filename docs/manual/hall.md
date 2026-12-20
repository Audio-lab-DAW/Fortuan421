# Hall: a plain-language guide

Hall is a smooth algorithmic reverb that places any sound inside a warm room, a grand concert hall, a dense metal plate, or a vast glowing ambience. It includes built-in **Shimmer** (an octave-up glow inside the tail), **Freeze** (locks the ringing tail into an endless pad), and **Duck** (gently steps the reverb aside while the dry sound plays). It runs in both 421Thalamus and the web engine with zero extra latency, and sits in **Space & time** (in the track Add Effect menu) and **Delay & space** (in the Effects browser).

*(Want a reverb whose tail keeps only the notes of your song key, chord lane, or another MIDI track so huge decays never clash? See [Keystone](keystone.md). Want fast convolution rooms with tempo-synced pre-delay? See [Space reverb](space-reverb.md).)*

(Source of every name, range, and default below: the Hall panel, presets, display, and `al-snd-hall` core in `index.html`, and the native engine in `native/engine/core/dev_hall.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or choose Hall vs. Plate.** Open **Preset** for 11 starting points across **Halls**, **Plates**, and **Creative** — or use **Type** at the top to switch between **Hall** (spacious room and cathedral tails) and **Plate** (bright, dense, immediate metal-plate reverb).
2. **Read the live decay picture:**
   - **White vertical line (left):** shows **Pre-delay**, the short gap before the reverb tail enters.
   - **Cyan curve:** shows the main **Decay** fading down by 60 dB (its glow responds to the live reverb level). When **Freeze** is ticked, the curve flattens across the top and the status line shows **FROZEN**.
   - **Purple curve:** shows **Damping** — how much faster the bright highs fade out compared to the main tail.
   - **Top status line:** summarises the current type (`Hall` or `Plate`), decay time, pre-delay, plus **shimmer %**, **duck %**, and **FROZEN** whenever those are active.
3. **Shape the four main controls right on the picture, or fine-tune in the side rail.** Because Hall has 15 controls, it opens with its side rail visible; click the **eye** button on the right edge whenever you want to collapse or reopen the rail.

Tip: Hall automatically sleeps when silent for a second (with **Freeze** off), so you can leave it on quiet tracks without wasting CPU.

## Direct picture handles
You can adjust the four core settings straight on the display:
- **White dot (top of the vertical line):** drag sideways to set **Pre-delay** (`0 to 500 ms`).
- **Cyan dot (bottom of the cyan curve):** drag sideways to set **Decay** (`0.2 to 30 s`).
- **Purple dot (bottom of the purple curve):** drag sideways to set **Damping** (`500 to 20000 Hz`).
- **Green dot (right edge):** drag up or down to set **Mix** (`0 to 100 %`).

## What each control does, in sound terms

### Mode and hold
- **Type** (`Hall` or `Plate`, default `Hall`): chooses the internal reverb tank. **Hall** uses longer delay lines for an open, spacious room, concert hall, or cathedral tail. **Plate** uses shorter, denser lines with higher built-in diffusion for a bright, thick, immediate wash with no early gaps — classic on vocals, snares, and crisp leads.
- **Freeze** (`Off` or `On`, default `Off`): closes the reverb input and holds whatever is already ringing inside the tank forever, like a frozen synth pad. Untick **Freeze** to let the tail decay naturally and accept new sound again.

### Space and decay
- **Size** (`0.5 to 2 x`, default `1 x`): scales the size of the virtual space. Below **1 x** feels tighter, closer, and quicker; above **1 x** feels huge and slower to bloom. Moving **Size** glides smoothly without clicks (and 421Thalamus caps the glide speed so automation never causes harsh pitch swoops).
- **Decay** (`0.2 to 30 s`, default `2.8 s`): how long the tail takes to fade away (by 60 dB). Use **0.4–1.2 s** for tight rooms and snappy snares, **1.6–3.5 s** for vocals, leads, and natural halls, and **6–30 s** for cathedrals and huge ambient washes.
- **Pre-delay** (`0 to 500 ms`, default `20 ms`): a brief silent gap before the reverb enters. **10–40 ms** keeps a vocal, snare, or lead crisp and upfront ahead of the tail; **60–200+ ms** creates a noticeable bloom or rhythmic echo gap. *(In 421Thalamus, small moves glide smoothly and jumps over 5 ms crossfade cleanly in 30 ms.)*

### Tone and texture
- **Damping** (`500 to 20000 Hz`, default `7000 Hz`): sets how quickly high frequencies fade out inside the reverb tail. Lower values (**1500–4500 Hz**) give a dark, warm, velvety tail that never clashes with bright hats or vocals; higher values (**9000–20000 Hz**) keep the tail airy and sparkling.
- **Low cut** (`20 to 1000 Hz`, default `80 Hz`): removes low rumble before the sound enters the reverb (your dry bass stays untouched). Raise it to **120–350 Hz** on vocals, leads, and busy mixes so low notes don't muddy the tail.
- **Diffusion** (`0 to 100 %`, default `70 %`): smears the start of the sound before it enters the main tank. High settings (**70–100 %**) give a silky, instant wash; low settings (**0–40 %**) let distinct early echoes flutter through. *(In **Plate** mode, internal diffusion never drops below 60 % so plates stay dense.)*
- **Modulation** (`0 to 100 %`, default `35 %`): gently moves the internal delay lines so the tail stays lush and alive instead of ringing with metallic resonances. Low values (**0–20 %**) sound plain and steady; higher values (**50–100 %**) add a rich chorus-like shimmer and motion.
- **Mod rate** (`0.05 to 3 Hz`, default `0.6 Hz`): speed of that internal movement. Slow settings (**0.1–0.6 Hz**) drift naturally; faster settings (**1.2–3 Hz**) add obvious chorus swirl to the tail.

### Creative and output
- **Shimmer** (`0 to 100 %`, default `0 %`): shifts part of the feedback tail up by one octave and feeds it back into the space for a bright, rising halo. Because it swaps energy rather than boosting loop gain, even **100 % Shimmer** at long **Decay** stays controlled and never runs away.
- **Duck** (`0 to 100 %`, default `0 %`): pulls the reverb tail down while the dry sound is playing (fast 5 ms grab) and lets it swell back in the gaps (smooth 300 ms release). Great for keeping huge reverbs clean around vocals, plucks, and fast psytrance leads.
- **Width** (`0 to 200 %`, default `100 %`): stereo spread of the reverb tail. **0 %** is mono, **100 %** is normal stereo, and **120–200 %** widens the sides for an enveloping wrap-around tail.
- **Mix** (`0 to 100 %`, default `30 %`): crossfade between the dry signal (**0 %**) and the wet reverb (**100 %**). Turn to **100 %** when placing Hall on a dedicated send/return track.
- **Output** (`−24 to +24 dB`, default `0 dB`): final volume trim after the dry/wet mix, useful for level-matching when comparing bypassed vs. active.

### Presets (11 built-in)
- **Halls:** Warm hall *(default)*, Concert hall, Cathedral, Small room.
- **Plates:** Bright plate, Vocal plate, Snare plate.
- **Creative:** Shimmer pad, Ducked bloom, Dark drone, Wide and short.

## Four quick recipes (starting points)

1. **Upfront vocal or lead plate.** Start from **Plates > Vocal plate** (**Type Plate**, **Size 0.9 x**, **Decay 1.6 s**, **Pre-delay 12 ms**, **Damping 9000 Hz**, **Low cut 180 Hz**, **Mix 22 %**). If the phrase is fast or busy, raise **Pre-delay** to **25–35 ms** and turn **Duck** up to **25–40 %** so the voice stays crystal clear while the tail glows between words.
2. **Big ducked psy lead or pluck wash.** Start from **Creative > Ducked bloom** (**Type Hall**, **Size 1.3 x**, **Decay 4.5 s**, **Pre-delay 15 ms**, **Duck 70 %**, **Mix 45 %**). Raise **Low cut** to **250–400 Hz** so low mids stay clean and lower **Damping** to **5500–7000 Hz** if the tail competes with hi-hats. Every gap between notes fills with a lush swell without blurring the hits.
3. **Glowing shimmer pad and frozen drone.** Start from **Creative > Shimmer pad** (**Size 1.4 x**, **Decay 7 s**, **Pre-delay 30 ms**, **Damping 9000 Hz**, **Modulation 60 %**, **Shimmer 55 %**, **Mix 40 %**). Play a simple chord or single note, wait a beat for the octave glow to bloom, and tick **Freeze** to hold it indefinitely as a background bed while you play another part over it.
4. **Punchy snare or percussion plate.** Start from **Plates > Snare plate** (**Type Plate**, **Size 0.7 x**, **Decay 1.1 s**, **Pre-delay 0 ms**, **Damping 11000 Hz**, **Mix 30 %**). Raise **Low cut** to **180–250 Hz** so the snare body stays tight, and pull **Decay** down toward **0.7–0.9 s** for fast dance or psytrance grooves.

## If it does not sound right
- **The reverb sounds muddy or boomy:** raise **Low cut** to **150–350 Hz** to strip bass out of the wet signal, and pull **Mix** back.
- **The dry vocal, lead, or snare gets pushed too far back:** add **15–40 ms** of **Pre-delay**, turn up **Duck** (**30–70 %**), or lower **Damping** (**4000–6000 Hz**) so the tail sits politely behind the dry attack.
- **The tail rings forever and new notes do not enter the reverb:** check that **Freeze** is unticked (the top status line reads **FROZEN** whenever Freeze is active).
- **Sustained notes have a metallic ring in the tail:** raise **Modulation** (**30–55 %**) and **Diffusion** (**70–90 %**) to break up repeating resonances.
- **Shimmer sounds overly bright or piercing:** lower **Damping** toward **3500–6000 Hz** and dial **Shimmer** back to **25–50 %**.
