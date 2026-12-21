# Piano: a plain-language guide

Piano is Fortuan's **physically modelled acoustic piano**. Instead of playing back gigabytes of fixed audio samples, it simulates the instrument live from the ground up — felt hammers striking 1, 2, or 3 stiff, slightly detuned steel and copper-wound strings per key, real two-stage piano decay, lifting felt dampers (with no dampers on the top 20 keys), sympathetic string resonance under the sustain pedal, a wooden soundboard and room, and **four dedicated mechanical noise sliders** (**Hammer noise**, **Key noise**, **Damper noise**, and **Pedal noise**). One lightweight engine covers everything from a nine-foot concert grand to a close-miked felt upright or a dusty saloon honky-tonk.

Piano runs in **421Thalamus** (the Fortuan desktop app's native engine), adds **zero latency**, uses only ~`1.5 %` of one CPU core on a typical passage (`0 %` when silent), and lives under **Physical** in the **Instruments** browser (Command Palette: **`Add a Piano track (the physical instrument)`**).

*(Piano plays in **421Thalamus** only: make sure **View > Play Through 421Thalamus** is turned on in the desktop app. When 421Thalamus is off — or in the web version — Piano stays silent and shows a reminder on its display. For synthetic electric/tine keys and dual modal-plus-waveguide modelling, see [Monolith](monolith.md); for plucked/bowed solo strings and wind tubes, see [Filament](filament.md); for lightweight classic synth keys, see [Analog synths](analog-synths.md); to add extra hall space or shimmer after the piano, see [Hall](hall.md), [Space reverb](space-reverb.md), or [Keystone](keystone.md).)*

(Source of every name, range, default, preset, and engine detail below: `task PNO` in `index.html`, `tools/edits/pno/pno_page.js`, `tools/edits/pno/pno_presets.json`, `docs/piano.md`, `al::inst::Piano` in `native/instruments/piano.cpp`, and `physical()` in `native/app/devices/pictures.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Piano track and pick a piano type.** A fresh Piano loads **Basics > Default** (matching **Starting points > Concert Grand**): a nine-foot concert grand in a small hall with balanced hammers, warm body, and natural action sounds. Open **Preset** at the top of the panel for **9 menu entries** (**`Basics > Default`** + **8 tailored Starting points**: `Concert Grand`, `Studio Grand`, `Jazz Grand`, `Bright Pop Grand`, `Upright Piano`, `Felt Piano`, `Honky-tonk`, and `Vintage Upright`), or press and hold **Preview** (`▶`) on the preset bar to hear middle C (`C4`).
2. **Follow the physical chain:**
   - **Hammers**: each key press fires a felt force pulse whose contact time (`~4 ms` in the bass down to `~0.5 ms` at the top) gets shorter, sharper, and brighter the harder you play — shaped by **Hardness**, **Dynamics**, **Strike point**, **Felt mute**, and the soft pedal (**CC 67**).
   - **Strings**: authentic grand string layout — **1** copper-wound string (two polarisations) on `A0–E1`, **2** strings on `F1–A#2`, and **3** strings on `B2–C8` — each modelled with real string **Stiffness**, Railsback **Stretch** tuning, **Unison** detune, **Condition** ageing, and a separate bridge-drained **Prompt decay** loop alongside the singing **Sustain** aftersound.
   - **Dampers & Pedals**: releasing a key drops a felt damper onto the strings (`A0–E6`) at **Damper time** speed; the top 20 keys (`F6–C8`) have no dampers and always ring out freely. Holding the **Sustain pedal (`CC 64`)** lifts all dampers and awakens 24 sympathetic strings (`E1–D#3`) controlled by **Resonance**.
   - **Mechanical Noises**: **Hammer noise** (frame thud, wood knock, felt slap), **Key noise** (key landing on the keybed and rising back against the rail), **Damper noise** (felt landing on ringing strings), and **Pedal noise** (case thump and damper-row swish) each mix in cleanly on their own slider.
   - **Body & Space**: keys pan across stereo (**Width** & **Listen from**), pass through the wooden soundboard's radiation filters and **Lid** shelf, blend with the 8-line **Soundboard** resonator and 8-line **Room**, and finish with a DC blocker and gentle safety soft limiter.
3. **Read the live overhead piano display (left):**
   - **Top-left:** shows the case style from **Body** (`Concert grand` above `85 %`, `Grand` `45–85 %`, or `Upright` below `45 %`), plus `· felt` when **Felt mute** is above `0 %` and `· old` when **Condition** is above `30 %`.
   - **Top-right:** while notes ring, shows **`Pedal down`** (`CC 64`), **`Soft pedal`** (`CC 67`), or the live count of ringing keys (`N keys ringing`).
   - **Inside the case:** switches between a curved grand case and a straight upright frame. All **88 strings** fan out (copper-wound bass on the left, steel treble on the right) and glow as each key rings; a dashed amber line marks the **Strike point**; a brown strip appears across the strings when **Felt mute** is active; the **dampers** lift on held keys or pedal down (stopping 20 keys before the top); and the **hammers** jump and flash on the newest strike.
   - **Keyboard & noise lamps:** the 88-key keyboard lights held keys bright amber and fading keys warm orange. Just above the keys sit three tiny indicator lamps (**`hammer`**, **`keys`**, **`dampers`**) showing their slider levels and flashing as those mechanisms fire.
   - *(In the native desktop app's device card, a streamlined vector overhead piano mirrors **Body**, **Strike point**, and **Hardness**.)*
4. **Navigate the four parameter tabs** (Fortuan remembers your last open tab per track):
   - **Piano** ("The hammers and the sounds of the mechanism: hammer, keys, dampers, pedal"): **Hammers** and **Noises**.
   - **Strings** ("Tuning, stiffness and how the strings ring and stop"): **Strings** and **Decay**.
   - **Body** ("The case, the soundboard, the lid and the room"): **Body** and **Space**.
   - **Output** ("Voices, tuning and level"): **Keys** and **Output** (with **Volume** and one-click **Render**).

Tips:
- **Primary boxed dials:** **Hammer noise** and **Key noise** are highlighted as main dials right on the first tab, alongside boxed **Hardness** and **Volume** dials so the most musical tweaks are always immediate.
- **Real 88-key piano compass:** Piano sounds on standard acoustic piano keys **`A0` (`MIDI 21`) through `C8` (`MIDI 108`)** after **Tune** transposition. Notes outside that range stay silent.
- **Real re-striking:** striking a key that is already ringing (for example while holding the sustain pedal) hits the *same* vibrating strings instead of stacking duplicate voices — just like an acoustic piano.
- **Zero idle CPU:** after `0.5 s` of silence, Piano clears its internal spaces and sleeps cleanly until the next note or pedal press.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **Basics > Default** plus **8 Starting points** (listed below).
- **Preview** (`▶` button on the preset bar): press and hold to play middle C (`C4`, held for at least `0.35 s`); release to let the damper land naturally.

### `Piano` tab

#### `Hammers` box
Shapes how the felt hammers hit the strings:
- **Hardness** (`0 to 100 %`, default `55 %`): firmness of the hammer felt. Low values (`10–35 %`) give a soft, round, dark ballad tone; high values (`70–100 %`) produce a bright, crisp, singing attack. Playing harder on your keyboard *always* makes the strike shorter and brighter on top of this knob.
- **Dynamics** (`0 to 100 %`, default `55 %`): sets the volume span between your softest and hardest key velocities, from a tight, mix-ready **`18 dB`** at `0 %` up to a wide concert-hall **`50 dB`** at `100 %`.
- **Strike point** (`6 to 20 %`, default `12 %`): where along the string's length the hammer strikes (roughly `1/17` to `1/5` from the end, default `~1/8`). Lower values (`6–10 %`, closer to the bridge/end) sound thinner, brighter, and more nasal; higher values (`15–20 %`, further inward) cancel upper harmonics for a rounder, hollower, softer tone.
- **Felt mute** (`0 to 100 %`, default `0 %`): lowers a strip of cloth felt between the hammers and the strings — the practice/moderator pedal found on upright pianos. Softens the hammer blow, darkens upper partials, rolls off presence and treble, and gives a hushed, intimate, close-up sound.

#### `Noises` box
Every mechanical noise uses a musical `−30 dB` to `0 dB` scale (`0 %` is completely off; `100 %` sits roughly `7 dB` below the musical note itself — like sitting right inside the lid):
- **Hammer noise** (`0 to 100 %`, default `30 %`): the physical knock of the hammer and action through the piano frame and soundboard — a low frame thud (`~85–125 Hz`), a woody treble-brighter knock (`~0.9–1.4 kHz`), and a quick felt slap that responds to **Hardness** and **Felt mute**.
- **Key noise** (`0 to 100 %`, default `22 %`): the sounds of the keys themselves — both the woody thump when a key bottoms out on the keybed felt (`3–12 ms` after the hammer hits) and the lighter click when the key returns up against the front rail on release.
- **Damper noise** (`0 to 100 %`, default `22 %`): the soft muffled thud and felt brush of the damper landing on a ringing string when you let a key go (`A0–E6`). Scales naturally with how loud the string was still vibrating.
- **Pedal noise** (`0 to 100 %`, default `25 %`): triggered whenever you press or release the sustain pedal (`CC 64`) — a deep `62 Hz` thump in the wooden case, a mechanism knock, and the airy swish of all 68 dampers lifting off or settling back onto the strings.

### `Strings` tab

#### `Strings` box
Controls string tuning, chorus, stiffness, and age:
- **Unison** (`0 to 12 ct`, default `1.0 ct`): how far apart the two or three strings of each key are tuned in cents. `0 ct` is sterile and still; `0.8–1.8 ct` gives a living acoustic grand chorus; `6–12 ct` creates classic honky-tonk detuned shimmer.
- **Stiffness** (`0 to 300 %`, default `90 %`): physical stiffness (inharmonicity) of the strings, where `90–100 %` matches a concert grand. Shorter upright strings are stiffer (`180–230 %`), pushing upper overtones sharper and giving the bass a woodier, slightly metallic bite.
- **Stretch** (`0 to 200 %`, default `100 %`): Railsback stretched tuning, just as a piano tuner voices an acoustic piano — tuning the lowest bass slightly flat (up to `−28 ct` at `100 %`) and the highest treble slightly sharp (up to `+32 ct` at `100 %`) so octaves lock in purely against the strings' **Stiffness**. Turn down to `0 %` for strict equal temperament (helpful when layering tightly with synths).
- **Condition** (`0 to 100 %`, default `0 %`): ages the piano from freshly serviced (`0 %`) to a neglected old instrument (`100 %`). Adds slight per-key tuning drift (`±7 ct`), uneven unison detuning, uneven hammer strikes, shorter sustain, and duller, worn-felt high partials.

#### `Decay` box
Shapes the piano's characteristic two-stage envelope and damping:
- **Sustain** (`10 to 300 %`, default `115 %`): overall string ring-out time relative to a real concert grand (`100 %` — from `~35–40 s` in the deep bass down to `~1.8 s` at `C8`). Also lengthens pedal sympathetic resonance.
- **Prompt decay** (`0 to 100 %`, default `50 %`): controls the classic acoustic piano two-stage decay. Right after a strike, unison strings swing in phase and drain quickly into the bridge (the loud *prompt* sound); once they drift out of phase, a quieter *aftersound* sings on for seconds. Higher values make that initial drop bolder and punchier; `0 %` gives a single smooth, even decay.
- **Tone decay** (`0 to 100 %`, default `65 %`): how long the bright high overtones survive as a note rings. Lower values (`20–45 %`) darken quickly after the attack (felt, mellow jazz, worn hammers); higher values (`75–100 %`) keep the tail shimmering and bright.
- **Damper time** (`10 to 400 %`, default `100 %`): how quickly the damper felts silence a note when you lift a key (longer in the bass, brisk in the treble, scaled by this dial). Low values (`20–60 %`) make staccato playing extra crisp; high values (`150–400 %`) leave a gentle release bloom. *(Remember: the top 20 keys `F6–C8` have no dampers and always ring out.)*

### `Body` tab

#### `Body` box
Models the wooden cabinet, soundboard, sympathetic strings, and lid:
- **Body** (`0 to 100 %`, default `100 %`): physical size of the instrument, from a small living-room upright (`0 %`) to a nine-foot concert grand (`100 %`). Larger bodies lower the wood resonance, extend deep bass radiation, lengthen string sustain, relax string stiffness, and deepen the soundboard cavity.
- **Soundboard** (`0 to 100 %`, default `55 %`): mixes in the short (`0.22–0.47 s`), warm, woody ringing of the 8-line soundboard resonator.
- **Resonance** (`0 to 100 %`, default `45 %`): sympathetic resonance of the open strings (`24` tuned loops across `E1–D#3`). Subtle when the pedal is up, and rich and blooming when you hold the sustain pedal (`CC 64`) so every free string hums along with your chords.
- **Lid** (`0 to 100 %`, default `65 %`): opens or closes the piano lid, sweeping both `2.6 kHz` presence and a `5.5 kHz` treble shelf from closed and dark (`0 %`) to wide-open concert sparkle (`100 %`).

#### `Space` box
- **Room** (`0 to 100 %`, default `25 %`): blends an acoustic room around the piano (`0.8–1.4 s` stereo network), from dry close miking (`0–10 %`) to a warm recital hall (`30–60 %`).
- **Width** (`0 to 100 %`, default `75 %`): stereo spread of the 88 keys across left and right (mechanical noises follow at `70 %` of this width; pedal noise stays centred).
- **Listen from** (`Player`, `Audience`, `Mono`; default **`Player`**):
  - **`Player`**: bass on the left, treble on the right — sitting at the bench.
  - **`Audience`**: bass on the right, treble on the left — listening from the hall.
  - **`Mono`**: collapses the keyboard stereo spread into the centre (great for vintage upright tracks or tight mono pop layers).

### `Output` tab

#### `Keys` box
- **Voices** (`8 to 64`, integer, default `48`): maximum keys that can ring simultaneously. Pedalled passages need plenty of voices (`32–64`); when full, Piano steals the quietest *unheld* key first (falling back to the oldest key if all voices are held).
- **Tune** (`−12 to +12 st`, integer, default `0 st`): transposes the entire keyboard in semitones.
- **Fine** (`−50 to +50 ct`, default `0 ct`): fine-tunes the whole piano in cents (`0 ct` = `A4 = 440 Hz`).

#### `Output` box
- **Volume** (`−24 to +12 dB`, default `0 dB`): master output level before the DC blocker and smooth soft limiter.
- **Render** button (also Command Palette: **`Piano: render middle C to a new audio track`**): asks **421Thalamus** to render a middle-C (`C4`) strike, trims silence below `−90 dB`, and puts the audio clip on a new audio track right underneath.

### Pedals & MIDI controllers
- **Velocity**: shapes loudness (across the `18–50 dB` **Dynamics** span), shortens hammer contact time, brightens upper harmonics, and scales hammer/key noises naturally.
- **Sustain pedal (`CC 64`)**: `≥ 64` lifts all dampers, holds released notes until you lift the pedal, opens up **Resonance** sympathetic strings, and plays **Pedal noise** on press and release.
- **Soft pedal / Una corda (`CC 67`)**: `≥ 64` shifts the action so hammers strike 2 of 3 strings (barely grazing the first string) with a softer, rounder part of the felt — gentler attack and warmer highs without changing your playing velocity.
- **Pitch bend & Mod wheel (`CC 1`)**: intentionally ignored on an acoustic piano. Use **Modulators** or track automation on any Piano knob (such as **Lid**, **Felt mute**, **Hammer noise**, or **Room**) when you want expressive movement.

### Built-in presets (9 menu entries: Default + 8 Starting points)
Every preset is voiced independently and level-matched within roughly `2 dB`:
- **Basics (1):**
  - **Default** — matches **Concert Grand**: nine-foot grand (`Body 100%`, `Lid 65%`, `Hardness 55%`, `Sustain 115%`, `Room 25%`, `Hammer noise 30%`, `Key noise 22%`, `Player`). Full bass, long singing sustain, even hammers.
- **Starting points (8):**
  - **Concert Grand** — nine-foot concert grand in a hall: full bass, long singing sustain, balanced hammers (`Body 100%`, `Stiffness 90%`, `Sustain 115%`, `Room 25%`).
  - **Studio Grand** — seven-foot grand miked close in a studio (`Body 80%`, `Room 8%`, `Hardness 58%`, `Dynamics 45%`, `Width 85%`, `Hammer 38%` / `Key 30%`). Clear, tighter, drier, with more of the action.
  - **Jazz Grand** — warm, round grand (`Body 75%`, `Hardness 38%`, `Strike point 13%`, `Tone decay 50%`, `Lid 45%`, `Unison 1.4 ct`, `Condition 5%`) voiced for rich chords and ballads.
  - **Bright Pop Grand** — hard, voiced-up hammers (`Hardness 80%`, `Lid 85%`, `Strike point 11%`, `Tone decay 75%`, tight `Dynamics 35%`, `Room 10%`, `Width 90%`) that cut cleanly through dense drums and synths.
  - **Upright Piano** — living-room upright (`Body 15%`, `Stiffness 220%`, `Stretch 120%`, `Sustain 70%`, `Unison 1.6 ct`, `Hammer 45%` / `Key 45%`, `Width 55%`): shorter, stiffer strings, woody bass, and lively key sound.
  - **Felt Piano** — upright with the felt moderator lowered (`Felt mute 85%`, `Hardness 15%`, `Tone decay 25%`, `Lid 30%`, `Resonance 55%`, `Hammer 60%` / `Key 65%` / `Damper 55%`). Hushed, close, intimate, with the mechanism right in your ear.
  - **Honky-tonk** — saloon upright whose unison strings drifted apart (`Unison 9 ct`, `Condition 45%`, `Hardness 72%`, `Stiffness 200%`, `Body 20%`). Classic ragtime and old-time bar-piano chorus.
  - **Vintage Upright** — old family upright (`Body 10%`, `Condition 70%`, `Unison 2.8 ct`, `Hardness 35%`, `Tone decay 35%`, `Sustain 60%`, `Hammer 50%` / `Key 60%` / `Pedal 50%`). Worn felt, charming slight detuning, and plenty of mechanical creak.

## Four quick recipes (starting points)

1. **Intimate cinematic felt piano (soft, close, mechanical).** Load **Starting points > Felt Piano**. On the **Piano** tab, fine-tune **Felt mute** (`75–95 %`) and **Hardness** (`10–25 %`) for softness, then blend **Key noise** (`55–80 %`), **Hammer noise** (`45–65 %`), and **Damper noise** (`45–60 %`) until you hear the felt and wood breathing between quiet chords. On **Body**, raise **Resonance** (`55–75 %`) and play slowly with the sustain pedal (`CC 64`) held across bar changes.
2. **Punchy pop / house piano that slices through a mix.** Load **Starting points > Bright Pop Grand**. On **Piano**, keep **Dynamics** low (`25–40 %`) so every chord hits with consistent energy, push **Hardness** (`75–90 %`) and **Strike point** (`9–11 %`) for crisp attack, and trim **Key noise** / **Damper noise** down (`10–20 %`) to keep the groove clean. On **Strings**, raise **Prompt decay** (`60–75 %`) for bold percussive chord hits, and on **Body** keep **Room** dry (`0–10 %`) so your mix reverb controls the space.
3. **Dusty lo-fi / indie upright.** Load **Starting points > Vintage Upright**. On **Piano**, raise **Felt mute** (`30–50 %`) to dull the top end slightly while leaving **Key noise** (`55–70 %`) audible. On **Strings**, adjust **Condition** (`55–85 %`) for nostalgic pitch wobble and **Unison** (`2–4 ct`) for warmth. On **Body**, switch **Listen from** to **`Mono`** (or narrow **Width** to `25–40 %`) so the upright sits like a single vintage room microphone.
4. **Lush concert grand layered cleanly with synths.** Load **Starting points > Concert Grand**. If the piano is playing in unison with a digital synth bass or pad and the extreme bass/treble octaves feel slightly stretched against the synth, open **Strings** and lower **Stretch** from `100 %` down to **`0–30 %`** so Piano locks to pure equal temperament. Pull **Body > Lid** to `55–70 %` and **Room** to `20–35 %` for natural depth.

## If it does not sound right
- **Piano makes no sound at all:** Piano runs in **421Thalamus** only. In the desktop app, turn on **View > Play Through 421Thalamus**; in the web browser version, Piano is intentionally silent (shown by the notice at the bottom of its display).
- **Very low or very high MIDI notes are silent:** Piano models a real 88-key acoustic keyboard (`A0` to `C8`, MIDI `21–108`) after **Output > Keys > Tune** transposition. Move your notes inside `A0–C8` or adjust **Tune** back toward `0 st`.
- **High treble notes keep ringing after I let go of the keys:** by design — just like a real acoustic piano, the top 20 keys (`F6` through `C8`) have no dampers, so they always decay naturally.
- **Holding the sustain pedal cuts off earlier notes in dense arpeggios:** raise **Output > Keys > Voices** up toward **`64`** so long pedalled chords do not run out of voices.
- **Pitch bend or the mod wheel does nothing:** acoustic pianos ignore pitch bend and mod wheel (`CC 1`). Use **CC 64** (Sustain), **CC 67** (Soft / Una corda), key velocity, or Fortuan's **Modulators** and track automation on Piano's knobs instead.
- **The piano sounds slightly out of tune against a sub-bass or synth pad in the lowest or highest octaves:** real pianos use Railsback stretched tuning (**Strings > Stretch `100 %`**) to match string stiffness. Lower **Stretch** toward **`0 %`** (and set **Condition** to **`0 %`**) when you want strict equal-temperament alignment with synths.
- **Clicking `Render` cuts off a very long bass sustain tail early:** the quick **Render** button plays a `1.5 s` middle-C hold with a `4 s` tail. To capture a long sustained chord or full pedal wash, bounce or freeze a MIDI clip on the track instead.
