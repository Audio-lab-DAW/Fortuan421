# Proxima Centauri cockpit (task AS2)

**Run 3 (6 December 2026):** the write-up for lane AS4 is docs/alpha-centauri-cockpit.md; the drop-in code is tools/as-lab/as_cockpit.js (one function `asCockpit`), tested by tools/as-lab/cockpit_test.html.

## Run 2 (6 December 2026): concept A "Seat view" finished

Prototype: `tools/as-lab/cockpit.html` (one file, no libraries; buttons on top: size, frame theme, Play, Sound, Measure). The three concepts of run 1 stay openable in `tools/as-lab/cockpit-concepts.html`. Nothing in index.html, desktop/ or native/ was touched.

**Why A:** it is the only one of the three that reads as "the inside of the cockpit" (the user's first sentence) and still sits in a device frame like our other devices; the beams, the emitter glass and the hologram are in one line of sight, so what you hear is where you look. B (Plan view) is the most alien but hides the hologram around the reactor and has no room for the fine controls; C (Light bench) is the easiest to read but looks like a signal-flow diagram, not a cockpit. From C the finished panel takes the idea that an amplifier's crystal stands on its own beam.

**One line for the scheduling chat:** Proxima Centauri cockpit: AS2 chose A Seat view (you sit at the console) over B Plan view (the craft from above) and C Light bench (left to right); say B or C to overrule before run 3.

### What is on the panel
| Place | Controls |
|---|---|
| Face, wide 900 x 420 | six mode shapes; the reactor dome (drag: Charge up and down, Half-life left and right; drop a sample on it); crystals Charge, Half-life, Stability, Focus, and Mass, Strike, Feedback standing on their beams; the three bays (Bend: lens and Folds; Lattice: Shape and Size; Beam: Sweep and Time) with their name tags (a tag picks the amplifier that plays alone in Omicron) and level knobs; knobs Fission, Fusion, Element 115, Position, Space, Level; the emitter glass with three lights and Belly first; the glyph strip with the text box; Abduct with its cone |
| Tray (the slot along the console's lower edge) | eight stations: Voice, Reactor, Amplifiers, Transmission, Abduction, Field, Waves, Envelopes. The tray follows the control you touch. Small values are knobs in the skin, switches and choices are moulded pills with their word. A Wave or the second envelope is aimed by dragging from its Aims pill to a control (up to three; a click removes the last; by keyboard: Enter on the pill, go to a control, Enter) |
| Compact 560 x 300 | its own layout: modes in a row, glyph strip, hologram, emitters, reactor, the seven crystals, the three bays, Abduct, Level, Element 115; everything else in the tray (seven per page, a More pill turns the page) |

Every id of the contract (section 2) is placed in both layouts; `node tools/as-lab/cockpit_check.js` proves it (and: every control has a name, a drag and the arrow keys work, idle draws nothing, the words pass WCAG AA: 9.1 to 1, section names 5.7 to 1).

### What moves, and what it shows
- Reactor: one light per emission; a skipped one is a dashed ring with a cross; Fission 2 to 8 lights; Fusion shakes them and throws sparks; Charge = rings inside; Half-life = size; while it talks the light takes the vowel's shape; Element 115 = the wedge sinking in, white hot above 100 % with a flare on each note.
- Beams: brightness = each amplifier's level; in Omicron only the chosen one is lit; Belly first snaps the three lights under the reactor.
- Hologram: the real cycle of the wave; one line at full Focus, three coloured ghosts as Focus falls.
- Crystals: lilac fill = the value; clear blue while dragged, focused or aimed at by a Wave; a bright line rides at the moved value while it sounds.
- Glyph strip: one glyph per syllable, the spoken one bright. Cone: tightens with the pull, wobbles at the Wobble rate.

### Speed (headless Chromium, no graphics card, 3840 x 2160 at zoom 1.5; real animation frames while playing; `node tools/as-lab/cockpit_check.js measure`, numbers in tools/as-lab/cockpit_numbers.json)
| Drawing per frame, ms | Wide: median | mean | Compact: median | mean |
|---|---|---|---|---|
| Pulse bass | 0.2 | 0.40 | 0.2 | 0.23 |
| Hover held | 0.1 | 0.42 | 0.1 | 0.12 |
| Talk | 0.2 | 0.27 | 0.3 | 0.27 |
| Worst case (Focus 50, Fission 4, Fusion 60, pull held, a Wave on two crystals) | 0.2 | 0.53 | 0.3 | 0.27 |
| Same with the pixels forced out in the frame (software drawing: an upper bound, a graphics card does this off the main thread) | 0.6 to 3.2 | 0.7 to 3.4 | 0.6 to 2.5 | 0.6 to 3.2 |

- The timer in headless Chromium steps by 0.1 ms and the machine is shared: the means carry a few 3 to 8 ms spikes that are not the cockpit's (they also appear in the Hover row, where 1.7 zones are drawn per frame).
- One control changed: 0.02 ms (only its rectangle is cleared and redrawn). All controls: 0.3 ms (once, at set-up or a layout change).
- Idle: no frame is asked for (checked: 0 draws in a second); one slow glow on the reactor by the compositor.
- How: four layers (still console; controls; beams; lights). The lights are zones that never overlap (reactor, three bays, hologram, glyph strip, cone, one per moved crystal); each has a signature and is cleared and drawn only when its picture changed (a held Hover note redraws 1.7 zones a frame, a Pulse bass 5.3). Beams are stretched pictures, not stroked paths; plain blending (the 'lighter' mode cost 3 to 4 times more). No objects are made per frame.
- Level of detail: 0 full; 1 thinner beams, hologram at 64 points with one stroke, no rings or sparks, slower twinkle; 2 = level 1 on every second frame. It steps down by itself when the smoothed frame cost stays over 0.5 ms for 30 frames and back up after 480 calm frames (in the app: by PX_HOOKS' budget).

### Screenshots
cockpit-wide.png, cockpit-wide-focus-split-pull-waves.png (Light frame, Focus 45 %, Fission 4, Stability 55 %, pull held, Element 115 critical, the Waves station), cockpit-wide-omicron-belly-first.png, cockpit-compact.png, cockpit-compact-talk.png.

### Open for run 3 and for AS3 and AS4
- Asked of AS3's display report (the lab fakes them): `syl` the syllable being spoken, `benv` where the Beam's sweep is (1 to 0), `env` the voice's level, `mod` the offset of each moved control (-1..1 of its travel).
- The lab keeps choices as their index (the contract uses words) and Mode as 0..5; run 3's drop-in code maps them.
- Morph and State B are placed (Field station) but the lab's sound model does not morph; reduced motion (stop the twinkle and the wobble) is run 3's.

---

# Run 1: three concepts

Prototype then: `tools/as-lab/cockpit.html`, now `tools/as-lab/cockpit-concepts.html` (one file, no libraries; open it in a browser, buttons on top: concept, size, frame theme, Play, Sound, Measure).
Nothing in index.html, desktop/ or native/ was touched. The final write-up for lane AS4 (docs/alpha-centauri-cockpit.md) comes in run 3.
All three concepts are working: every control shown can be dragged, has a name and the arrow keys, and the lights follow a faked display report
from a small built-in sound model (the same report the engine will send: one cycle of the wave, emission flags, amplifier levels, focus error, abduction, vowel).

## The three concepts

| | Concept | The idea | Screenshots |
|---|---|---|---|
| **A** | **Seat view** | You sit at the console. A moulded dashboard curves around you, the reactor dome stands in its middle, crystals grow out of the metal. Three beams rise from the amplifier bays, pass through the three lights on a floating glass plate (the emitters) and meet above the reactor in the hologram. The cone of light comes down from the roof. The closest to "the inside of the cockpit". | concept-a-seat-view.png, concept-a-focus-split-light.png (Focus 45 %, Fission 3, abduction held, Light frame), concept-a-idle.png |
| **B** | **Plan view** | The craft seen from above, everything round. The reactor in the middle under the emitter glass, the three bays at 120 degrees, the big controls as ring-shaped crystals that fill around the disc, the hologram as a ring around the reactor (three rings when Focus falls), the pull as shrinking rings. The most alien, the least like a standard device. | concept-b-plan-view.png, concept-b-talk.png |
| **C** | **Light bench** | The sound runs left to right like our other devices: reactor, a splitter, three lanes of light pressed into the metal (Bend, Lattice, Beam), each through its control and its crystal, then the lanes meet in the hologram and go on to the emitter plate. The easiest to read. | concept-c-light-bench.png, concept-c-compact.png (560 x 300) |

Common to all three (the shared kit in the file):
- **Skin**: one dark moulded shape per console, drawn from smooth closed curves (no corners), soft top light and wells pressed in for the bays.
- **Reactor**: one light per emission of the cycle; a skipped emission is an empty dashed ring; Fission shows 2 to 8 lights; Fusion shakes them and throws sparks; Charge is the number of rings inside each light; Half-life is their size; Element 115 is the amber wedge sinking into the dome. Drag the dome: up and down Charge, left and right Half-life.
- **Crystals**: fill with lilac light to their value, clear blue while dragged or focused.
- **Bays**: Bend = a lens on a line of light (drag left and right for Lens, up for Folds; Mass bends the line), Lattice = 12 points (the 12 resonators) that move between cubic, hex, quasi and ring as Shape turns, Beam = a ray that swings back from its Sweep angle on every note (the arc shows Time).
- **Beams and hologram**: beam brightness is the amplifier's level; the meeting point and the hologram split in three as the focus error rises.
- **Transmission**: 40 invented glyphs (six points on a ring plus a centre; strokes, arcs, dots), one per syllable, the spoken one bright; the typed text under it is a real text box.
- **Abduction**: hold the button (or Space on it): the cone tightens and wobbles.
- **Mode**: six shapes with their words.

## Speed so far (headless Chromium on the cloud machine, software drawing, 3840x2160 at zoom 1.5, panel 900 x 420 = 1350 x 630 px)

| | A | B | C |
|---|---|---|---|
| Lights per frame, Pulse bass, drawing calls | 0.032 ms | 0.041 ms | 0.031 ms |
| Lights per frame, worst case (Hover held, Focus 50, Fission 4, Fusion 60, abduction) | 0.054 ms | 0.064 ms | 0.060 ms |
| Same, cheaper level of detail | 0.037 ms | 0.045 ms | 0.042 ms |
| With the pixels forced out each frame (no graphics card here: an upper bound) | 1.4 to 4.4 ms | 1.6 to 3.8 ms | 1.4 to 4.7 ms |
| Controls layer, only when a value changes | 0.13 ms | 0.14 ms | 0.13 ms |
| Idle | no frame at all (checked: 0 draws in a second); one slow glow on the reactor by the compositor |

The drawing calls are far under the 0.5 ms target; the forced-pixel number is what the software rasteriser needs for the wide glow strokes and the full-layer clear, and is run 2's work: clear and draw only the rectangles that hold light, glow from kept pictures instead of wide strokes, one layer less, and a real-frame measurement.

## Known gaps (run 2)
- Compact 560 x 300 is the wide layout scaled down; it needs its own layout and larger words.
- Not placed yet: Voices, Mono, Glide, Tune, Length, Emissions, isotope and sample, Sub, Phase lock, Charge sweep, Config (Omicron, Delta), levels of the three amplifiers, Ring, Fixed, Polarity, Spread shape, Belly first, Language, Tongue, Throat, Random, the abduction and Field values, Waves and envelopes, Morph.
- "Modulated" crystals (clear blue while a Wave moves them) need the modulation amounts in the report.
- Two extras asked of AS3's report: the syllable being spoken, and where the Beam's sweep is (0..1).

**One line for the scheduling chat:** Proxima Centauri cockpit, three working concepts to pick from: A Seat view (you sit at the console, beams rise to the hologram; recommended), B Plan view (the craft from above, ring crystals), C Light bench (left to right like our devices); AS2 finishes A in run 2 unless the user says otherwise.
