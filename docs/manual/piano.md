# Piano: a plain-language guide

Piano is Fortuan's **modelled acoustic piano**, built from careful measurements of three real pianos: a **Steinway B** concert grand, a **Yamaha C5** studio grand and a **Knight** upright. Every string of every note rings with the frequencies, beating and two-stage fade measured on the real instrument, and changes with how hard you play. The knocks of the hammers and the sounds of the keys, dampers and pedal come from recordings, each with its own slider (**Hammer noise**, **Key noise**, **Damper noise**, **Pedal noise**).

Piano runs in **421Thalamus**, adds **zero latency**, uses about `2 to 3 %` of one CPU core on a typical passage (`0 %` when silent), and lives under **Physical** in the **Instruments** browser (Command Palette: **`Add a Piano track (the physical instrument)`**).

*(For synthetic electric/tine keys, see [Monolith](monolith.md); for plucked/bowed solo strings and wind tubes, see [Filament](filament.md); for lightweight classic synth keys, see [Analog synths](analog-synths.md).)*

(Source of every name, range, default and preset below: `docs/piano.md`, `al::inst::Piano` in `native/instruments/piano.cpp`, and the Piano in `native/app/devices/catalog.json` and `inst_presets.json`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Piano track and pick a piano type.** A fresh Piano loads **Basics > Default**: the studio grand, close and clear. Open **Preset** at the top of the panel for the other **11 Starting points**: `Concert Grand`, `Studio Grand`, `Jazz Grand`, `Bright Pop Grand`, `Upright Piano`, `Felt Piano`, `Honky-tonk`, `Vintage Upright`, `Tack Piano`, `Wooden Hammers`, and `Soft Hammers`.
2. **Follow the physical chain:**
   - **Hammers**: the harder you play, the louder and brighter each note gets, as measured on the real piano, shaped by **Hardness**, **Dynamics**, **Strike point**, **Felt mute**, and the soft pedal (**CC 67**).
   - **Strings**: the measured strings of each key, with **Stiffness**, **Stretch** tuning, **Unison** detune, **Condition** ageing, the fast first fade (**Prompt decay**) and the long singing one (**Sustain**).
   - **Dampers & Pedals**: releasing a key drops a felt damper onto the strings (`A-1–E5`) at **Damper time** speed; the top 20 keys (`F5–C7`) have no dampers and always ring out freely. Holding the **Sustain pedal (`CC 64`)** lifts all dampers and lets the free strings of the whole piano ring along, controlled by **Resonance**.
   - **Mechanical Noises**: **Hammer noise** (the knock of the hammer through the wood), **Key noise** (the key landing and coming back up), **Damper noise** (felt landing on ringing strings), and **Pedal noise** (the pedal going down and up).
   - **Body & Space**: keys pan across stereo (**Width** & **Listen from**), pass through the wooden soundboard's radiation filters and **Lid** shelf, blend with the 8-line **Soundboard** resonator and 8-line **Room**, and finish with a DC blocker and gentle safety soft limiter.
3. **Read the live overhead piano display (left):**
   - **Top-left:** shows the case style from **Body** (`Concert grand` above `85 %`, `Grand` `45–85 %`, or `Upright` below `45 %`), plus `· felt` when **Felt mute** is above `0 %` and `· old` when **Condition** is above `30 %`.
   - **Top-right:** while notes ring, shows **`Pedal down`** (`CC 64`), **`Soft pedal`** (`CC 67`), or the live count of ringing keys (`N keys ringing`).
   - **Inside the case:** switches between a curved grand case and a straight upright frame. All **88 strings** fan out (copper-wound bass on the left, steel treble on the right) and glow as each key rings; a dashed amber line marks the **Strike point**; a brown strip appears across the strings when **Felt mute** is active; the **dampers** lift on held keys or pedal down (stopping 20 keys before the top); and the **hammers** jump and flash on the newest strike.
   - **Keyboard & noise lamps:** the 88-key keyboard lights held keys bright amber and fading keys warm orange. Just above the keys sit three tiny indicator lamps (**`hammer`**, **`keys`**, **`dampers`**) showing their slider levels and flashing as those mechanisms fire.
   - *(In the native desktop app's device card, a streamlined vector overhead piano mirrors **Body**, **Strike point**, and **Hardness**.)*
4. **Navigate the four parameter tabs** (Fortuan remembers your last open tab per track):
   - **Piano** ("The hammers and the sounds of the mechanism: hammer, keys, dampers, pedal"): **Hammers**, **Hammer sound** and **Noises**.
   - **Strings** ("Tuning, stiffness and how the strings ring and stop"): **Strings** and **Decay**.
   - **Body** ("The case, the soundboard, the lid and the room"): **Body** and **Space**.
   - **Output** ("Voices, tuning and level"): **Keys** and **Output** (with **Volume** and one-click **Render**).

Tips:
- **Primary boxed dials:** **Hammer noise** and **Key noise** are highlighted as main dials right on the first tab, alongside boxed **Hardness** and **Volume** dials so the most musical tweaks are always immediate.
- **Real 88-key piano compass:** Piano sounds on standard acoustic piano keys **`A-1` (`MIDI 21`) through `C7` (`MIDI 108`)** after **Tune** transposition. Notes outside that range stay silent.
- **Real re-striking:** striking a key that is already ringing (for example while holding the sustain pedal) hits the *same* vibrating strings instead of stacking duplicate voices — just like an acoustic piano.
- **Zero idle CPU:** after `0.5 s` of silence, Piano clears its internal spaces and sleeps cleanly until the next note or pedal press.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **Basics > Default** plus **11 Starting points** (listed below).
- **Preview** (`▶` button on the preset bar): press and hold to play middle C (`C3`, held for at least `0.35 s`); release to let the damper land naturally.

### `Piano` tab

#### `Hammers` box
Shapes how the felt hammers hit the strings:
- **Hardness** (`0 to 100 %`, default `55 %`): firmness of the hammer felt. Low values (`10–35 %`) give a soft, round, dark ballad tone; high values (`70–100 %`) produce a bright, crisp, singing attack. Playing harder on your keyboard *always* makes the strike shorter and brighter on top of this knob.
- **Dynamics** (`0 to 100 %`, default `34 %`): sets the volume span between your softest and hardest key velocities, from a tight, mix-ready **`18 dB`** at `0 %` up to a wide concert-hall **`50 dB`** at `100 %`.
- **Strike point** (`6 to 20 %`, default `12 %`): where along the string's length the hammer strikes (roughly `1/17` to `1/5` from the end, default `~1/8`). Lower values (`6–10 %`, closer to the bridge/end) sound thinner, brighter, and more nasal; higher values (`15–20 %`, further inward) cancel upper harmonics for a rounder, hollower, softer tone.
- **Felt mute** (`0 to 100 %`, default `0 %`): lowers a strip of cloth felt between the hammers and the strings — the practice/moderator pedal found on upright pianos. Softens the hammer blow, darkens upper partials, rolls off presence and treble, and gives a hushed, intimate, close-up sound.

#### `Hammer sound` box
Changes what the hammers are made of and how their knock sounds. Turn **Hammer noise** up to hear it best:
- **Hammers** (`Soft felt`, `Felt`, `Hard felt`, `Wood`, `Tacks`; default `Felt`, as recorded): the material. Softer is rounder and darker, harder is brighter, also in the strings. **Wood** adds a short wooden click, **Tacks** the metal tick of thumbtacks pressed into the felt (the tack piano of saloons and old pop records).
- **Hammer tone** (`-100 to 100 %`, default `0 %`): from a dull thud to a thin, bright tick.
- **Hammer length** (`10 to 200 %`, default `100 %`): from a very short tap to a longer thump.
- **Hammer pitch** (`-12 to 12 st`, default `0 st`): a bigger, lower hammer or a smaller, higher one. The notes stay in tune.

#### `Noises` box
`0 %` is off, about `30 to 35 %` is what you hear beside a real piano, and `100 %` puts the noise clearly in front of the note:
- **Hammer noise** (`0 to 100 %`, default `45 %`): the knock of the hammer through the soundboard and frame. `35 %` is as recorded; `100 %` is up to `22 dB` louder, well in front of the note.
- **Key noise** (`0 to 100 %`, default `30 %`): the thump when a key lands on the keybed just after the hammer hits, and the lighter knock when it comes back up.
- **Damper noise** (`0 to 100 %`, default `30 %`): the felt landing on a ringing string when you let a key go (`A-1–E5`).
- **Pedal noise** (`0 to 100 %`, default `30 %`): the thump and the lifting or falling dampers each time you press or release the sustain pedal (`CC 64`).

### `Strings` tab

#### `Strings` box
Controls string tuning, chorus, stiffness, and age:
- **Unison** (`0 to 12 ct`, default `1.0 ct`): how far apart the two or three strings of each key are tuned in cents. `0 ct` is sterile and still; `0.8–1.8 ct` gives a living acoustic grand chorus; `6–12 ct` creates classic honky-tonk detuned shimmer.
- **Stiffness** (`0 to 300 %`, default `100 %`): stiffness (inharmonicity) of the strings, where `100 %` is the measured piano. Higher values push the upper overtones sharper, giving the bass a woodier, slightly metallic bite.
- **Stretch** (`0 to 200 %`, default `100 %`): Railsback stretched tuning, just as a piano tuner voices an acoustic piano — tuning the lowest bass slightly flat (up to `−28 ct` at `100 %`) and the highest treble slightly sharp (up to `+32 ct` at `100 %`) so octaves lock in purely against the strings' **Stiffness**. Turn down to `0 %` for strict equal temperament (helpful when layering tightly with synths).
- **Condition** (`0 to 100 %`, default `0 %`): ages the piano from freshly serviced (`0 %`) to a neglected old instrument (`100 %`). Adds slight per-key tuning drift (`±7 ct`), uneven unison detuning, uneven hammer strikes, shorter sustain, and duller, worn-felt high partials.

#### `Decay` box
Shapes the piano's characteristic two-stage envelope and damping:
- **Sustain** (`10 to 300 %`, default `100 %`): how long the strings ring, where `100 %` is the measured piano. Also lengthens pedal sympathetic resonance.
- **Prompt decay** (`0 to 100 %`, default `50 %`): controls the classic acoustic piano two-stage decay. Right after a strike, unison strings swing in phase and drain quickly into the bridge (the loud *prompt* sound); once they drift out of phase, a quieter *aftersound* sings on for seconds. Higher values make that initial drop bolder and punchier; `0 %` gives a single smooth, even decay.
- **Tone decay** (`0 to 100 %`, default `65 %`): how long the bright high overtones survive as a note rings. Lower values (`20–45 %`) darken quickly after the attack (felt, mellow jazz, worn hammers); higher values (`75–100 %`) keep the tail shimmering and bright.
- **Damper time** (`10 to 400 %`, default `100 %`): how quickly the damper felts silence a note when you lift a key (longer in the bass, brisk in the treble, scaled by this dial). Low values (`20–60 %`) make staccato playing extra crisp; high values (`150–400 %`) leave a gentle release bloom. *(Remember: the top 20 keys `F5–C7` have no dampers and always ring out.)*

### `Body` tab

#### `Body` box
Models the wooden cabinet, soundboard, sympathetic strings, and lid:
- **Body** (`0 to 100 %`, default `82 %`): picks the piano. Above `85 %` it is the concert grand (Steinway B), `45–85 %` the studio grand (Yamaha C5), below `45 %` the upright (Knight). Within each one, higher is bigger and fuller, lower is smaller and thinner.
- **Soundboard** (`0 to 100 %`, default `20 %`): adds extra short, woody ringing on top of what the measured pianos already have.
- **Resonance** (`0 to 100 %`, default `45 %`): the other strings ringing along. Subtle without the pedal (only the highest strings, which have no dampers). While you hold the sustain pedal (`CC 64`) every string answers in a long, soft wash, at `45 %` about as strong as on a real concert grand.
- **Lid** (`0 to 100 %`, default `62 %`): opens or closes the piano lid, sweeping both `2.6 kHz` presence and a `5.5 kHz` treble shelf from closed and dark (`0 %`) to wide-open concert sparkle (`100 %`).

#### `Space` box
- **Room** (`0 to 100 %`, default `16 %`): blends an acoustic room around the piano (`0.8–1.4 s` stereo network), from dry close miking (`0–10 %`) to a warm recital hall (`30–60 %`).
- **Width** (`0 to 100 %`, default `80 %`): stereo width of the piano.
- **Listen from** (`Player`, `Audience`, `Mono`; default **`Player`**):
  - **`Player`**: bass on the left, treble on the right — sitting at the bench.
  - **`Audience`**: bass on the right, treble on the left — listening from the hall.
  - **`Mono`**: collapses the keyboard stereo spread into the centre (great for vintage upright tracks or tight mono pop layers).

### `Output` tab

#### `Keys` box
- **Voices** (`8 to 64`, integer, default `48`): maximum keys that can ring simultaneously. Pedalled passages need plenty of voices (`32–64`); when full, Piano steals the quietest *unheld* key first (falling back to the oldest key if all voices are held).
- **Tune** (`−12 to +12 st`, integer, default `0 st`): transposes the entire keyboard in semitones.
- **Fine** (`−50 to +50 ct`, default `0 ct`): fine-tunes the whole piano in cents (`0 ct` = `A3 = 440 Hz`).

#### `Output` box
- **Volume** (`−24 to +12 dB`, default `0 dB`): master output level before the DC blocker and smooth soft limiter.
- **Render** button (also Command Palette: **`Piano: render middle C to a new audio track`**): asks **421Thalamus** to render a middle-C (`C3`) strike, trims silence below `−90 dB`, and puts the audio clip on a new audio track right underneath.

### Pedals & MIDI controllers
- **Velocity**: shapes loudness (across the `18–50 dB` **Dynamics** span), shortens hammer contact time, brightens upper harmonics, and scales hammer/key noises naturally.
- **Sustain pedal (`CC 64`)**: `≥ 64` lifts all dampers, holds released notes until you lift the pedal, opens up **Resonance** sympathetic strings, and plays **Pedal noise** on press and release.
- **Soft pedal / Una corda (`CC 67`)**: `≥ 64` shifts the action so hammers strike 2 of 3 strings (barely grazing the first string) with a softer, rounder part of the felt — gentler attack and warmer highs without changing your playing velocity.
- **Pitch bend & Mod wheel (`CC 1`)**: intentionally ignored on an acoustic piano. Use **Modulators** or track automation on any Piano knob (such as **Lid**, **Felt mute**, **Hammer noise**, or **Room**) when you want expressive movement.

### Built-in presets (12 menu entries: Default + 11 Starting points)
Every preset is voiced independently and level-matched within roughly `2 dB`:
- **Basics (1):**
  - **Default**: the studio grand as measured, in a small room.
- **Starting points (11):**
  - **Concert Grand**: the Steinway in a hall, wide and full (`Body 100%`, `Room 28%`).
  - **Studio Grand**: the Yamaha, close and dry, with a little more of the action (`Body 83%`, `Room 14%`, `Hammer 48%`).
  - **Jazz Grand**: warm Steinway with softer hammers and a lower lid (`Body 90%`, `Hardness 44%`, `Lid 54%`).
  - **Bright Pop Grand**: hard, bright hammers and tight dynamics that cut through a mix (`Body 76%`, `Hardness 82%`, `Lid 84%`, `Dynamics 32%`).
  - **Upright Piano**: the Knight upright with lively key sound (`Body 25%`, `Hammer 52%` / `Key 42%`).
  - **Felt Piano**: the upright with felt between hammers and strings (`Felt mute 60%`, `Hammer 62%` / `Key 62%` / `Damper 58%`). Hushed and close, with the mechanism right in your ear.
  - **Honky-tonk**: a saloon upright whose strings drifted apart (`Unison 9 ct`, `Condition 38%`, `Hardness 74%`).
  - **Vintage Upright**: an old family upright (`Body 12%`, `Condition 65%`, `Unison 2.6 ct`, `Hammer 60%` / `Key 54%`).
  - **Tack Piano**: an upright with tacks in its hammers, bright and ticking (`Hammers Tacks`, `Hammer 58%`).
  - **Wooden Hammers**: the Yamaha struck with wood (`Hammers Wood`, `Hammer 62%`, `Hammer length 120%`).
  - **Soft Hammers**: the Steinway with soft felt and a dull, warm knock (`Hammers Soft felt`, `Hammer 48%`, `Hammer tone -20%`).

## Four quick recipes (starting points)

1. **Intimate cinematic felt piano (soft, close, mechanical).** Load **Starting points > Felt Piano**. On the **Piano** tab, fine-tune **Felt mute** (`75–95 %`) and **Hardness** (`10–25 %`) for softness, then blend **Key noise** (`55–80 %`), **Hammer noise** (`45–65 %`), and **Damper noise** (`45–60 %`) until you hear the felt and wood breathing between quiet chords. On **Body**, raise **Resonance** (`55–75 %`) and play slowly with the sustain pedal (`CC 64`) held across bar changes.
2. **Punchy pop / house piano that slices through a mix.** Load **Starting points > Bright Pop Grand**. On **Piano**, keep **Dynamics** low (`25–40 %`) so every chord hits with consistent energy, push **Hardness** (`75–90 %`) and **Strike point** (`9–11 %`) for crisp attack, and trim **Key noise** / **Damper noise** down (`10–20 %`) to keep the groove clean. On **Strings**, raise **Prompt decay** (`60–75 %`) for bold percussive chord hits, and on **Body** keep **Room** dry (`0–10 %`) so your mix reverb controls the space.
3. **Dusty lo-fi / indie upright.** Load **Starting points > Vintage Upright**. On **Piano**, raise **Felt mute** (`30–50 %`) to dull the top end slightly while leaving **Key noise** (`55–70 %`) audible. On **Strings**, adjust **Condition** (`55–85 %`) for nostalgic pitch wobble and **Unison** (`2–4 ct`) for warmth. On **Body**, switch **Listen from** to **`Mono`** (or narrow **Width** to `25–40 %`) so the upright sits like a single vintage room microphone.
4. **Lush concert grand layered cleanly with synths.** Load **Starting points > Concert Grand**. If the piano is playing in unison with a digital synth bass or pad and the extreme bass/treble octaves feel slightly stretched against the synth, open **Strings** and lower **Stretch** from `100 %` down to **`0–30 %`** so Piano locks to pure equal temperament. Pull **Body > Lid** to `55–70 %` and **Room** to `20–35 %` for natural depth.

## If it does not sound right
- **Very low or very high MIDI notes are silent:** Piano has a real 88-key acoustic keyboard (`A-1` to `C7`, MIDI `21–108`) after **Output > Keys > Tune** transposition. Move your notes inside `A-1–C7` or adjust **Tune** back toward `0 st`.
- **High treble notes keep ringing after I let go of the keys:** by design — just like a real acoustic piano, the top 20 keys (`F5` through `C7`) have no dampers, so they always decay naturally.
- **Holding the sustain pedal cuts off earlier notes in dense arpeggios:** raise **Output > Keys > Voices** up toward **`64`** so long pedalled chords do not run out of voices.
- **Pitch bend or the mod wheel does nothing:** acoustic pianos ignore pitch bend and mod wheel (`CC 1`). Use **CC 64** (Sustain), **CC 67** (Soft / Una corda), key velocity, or Fortuan's **Modulators** and track automation on Piano's knobs instead.
- **The piano sounds slightly out of tune against a sub-bass or synth pad in the lowest or highest octaves:** real pianos use Railsback stretched tuning (**Strings > Stretch `100 %`**) to match string stiffness. Lower **Stretch** toward **`0 %`** (and set **Condition** to **`0 %`**) when you want strict equal-temperament alignment with synths.
- **Clicking `Render` cuts off a very long bass sustain tail early:** the quick **Render** button plays a `1.5 s` middle-C hold with a `4 s` tail. To capture a long sustained chord or full pedal wash, bounce or freeze a MIDI clip on the track instead.
