# Proxima Centauri cockpit, run 1: three concepts (task AS2, 6 December 2026)

Prototype: `tools/as-lab/cockpit.html` (one file, no libraries; open it in a browser, buttons on top: concept, size, frame theme, Play, Sound, Measure).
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
