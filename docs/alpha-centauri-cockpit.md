# Proxima Centauri: the cockpit (task AS2 run 3, for lane AS4)

The look of the instrument Proxima Centauri (type 'acen', first called Alpha Centauri) as code AS4 can put into the app.
Concept A "Seat view": you sit at a moulded console, three beams rise from the amplifier bays through the emitter glass and meet above the reactor in a hologram of the real wave. Why A and the two other concepts: docs/alpha-centauri/README.md.

| File | What |
|---|---|
| `tools/as-lab/as_cockpit.js` | **the drop-in code**: one function `asCockpit`, plain JavaScript, no libraries, 67 kB |
| `tools/as-lab/cockpit_test.html` | headless test page: builds it twice (wide, compact) with a scripted report, prints pass or fail (50 checks); `?show=1&scene=pulse|hover|talk|worst` to look at it |
| `tools/as-lab/cockpit_check.js` | `node tools/as-lab/cockpit_check.js [measure]` runs the lab's checks and the test page; `measure` writes `cockpit_dropin_numbers.json` |
| `tools/as-lab/cockpit.html` | the lab prototype of run 2 with its own small sound model (to play with; the drop-in is the newer code) |

## 1. Drop-in: how AS4 uses it

Paste the whole of `as_cockpit.js` into AS4's block. It adds ONE top-level name, `asCockpit` (the Assistant, task AS, already owns `asRun`, `asFail`, `asReady`, `asSetRender`, `asClick`, `asTokLine`, `asStatus`, `asMonth`, `asUI`: nothing inside the cockpit is visible outside, so nothing clashes). Its styles go into one `<style id="as-cockpit-css">` it adds itself; every class starts with `as-`.

```js
const ck = asCockpit(container, settings, report, {
  set(id, value) { /* the player moved a control: write the setting, send it to the engine, undo */ },
  kick() { PX_HOOKS.wake() },        // ask the frame scheduler for a frame; without it the cockpit runs its own animation frames
  readout(text) { /* 'Charge  2.00 x' for the title strip */ },
  sample(file) { /* a file was dropped on the reactor */ },
  storeB() { /* the Store button of State B */ },
  isotopes: ['Core', 'Hollow', 'Prime', 'Shard']   // the real wavetable names; 'Sample' is added as the last choice
});
// each frame while the panel is shown (inside the scheduler's frame, as the Black Hole display does with PX_HOOKS.busy):
const more = ck.draw(now);           // now in seconds; false = still, stop asking for frames
ck.changed('charge');                // a setting changed from outside (automation, undo); ck.changed() = all (a preset)
ck.resize();                         // the container changed size (reads its size once); under 760 points wide = the compact layout
ck.setLod(1);                        // when the frame scheduler is over budget (section 6)
ck.destroy();                        // removes its elements and listeners
```

- **container**: an empty element with a size, inside the standard device frame (title strip, eye, dock and fold stay lane I's; the frame follows the app theme, the cockpit stays dark in both). Wide about 900 x 420 points, compact about 560 x 300; other sizes are scaled to fit and centred.
- **settings**: the contract's ids (docs/alpha-centauri-instrument.md, section 2). Numbers as numbers. A choice goes in and out in the type it was given: its word ('Delta', 'Flight', '1/8', 'Up') or its index or true and false; left out, it comes out as the word and a switch as 0 or 1. `mode` as its word, `asel` 1 to 3, `suboct` 0, -1 or -2, `iso` a table name or 'sample' (`sname` = the sample's file name to show), `w1to` `w2to` `mto` as lists of up to three ids, `text` a string. A missing id shows the contract's default.
- **report**: the object the engine's display report is written into, changed in place: `wave` (256 samples of one cycle), `flags` and `nf` (which emissions of the last cycle fired, how many per cycle), `amp[3]` (0..1), `ferr` (0 = one point), `abd` 0..1, `f1` `f2` (the vowel after Language and Throat), `voices`. If the engine also sends them the picture is exact: `env` (the voice's level 0..1), `syl` (a counter of spoken syllables), `benv` (where the Beam's sweep is, 1 at the note's start to 0), `mod` (id to offset, -1..1 of the control's travel, for every control a Wave or the second envelope moves). Without them the cockpit works them out (env from the amplifier levels while voices > 0, syl from the vowel changing, benv from the note's start and Beam time) and modulated crystals simply do not show their riding line.
- **The frame**: the caller owns it. `draw(now)` draws only what changed and returns true while there is sound, a pull, or a skipped frame at level 2. When a note starts while the panel is still, call `ck.wake()` or just start calling `draw` again. While the panel is folded or hidden: do not call `draw`; call `ck.changed()` when it is shown again.
- **Gestures**: `set` is called on every step of a drag; group them for undo by time or by pointer down and up on the container. A double click sets the contract's default. Shift makes a drag four times finer.
- The text box stops key events from reaching the app (Space would start the transport while typing).
- Also returned: `setCalm(bool)` (reduced motion, section 6), `report(obj)` (use another report object), `station(i, page)`, `stats()`, `placed()`, `contrast()`, `ids` (the tables of section 3) and `glyphs`.

## 2. Layout

Units are layout points; `asGeo(compact)` in the code holds every position (re reactor, ho hologram, fp meeting point, bay, em emitter plate, tx glyph strip, ti text box, co cone, ab Abduct, cry crystals, kn knobs, md modes, sk the two skins, tr the tray).

| Place | Wide 900 x 420 | Compact 560 x 300 |
|---|---|---|
| Mode: six round shapes with their words | an arc top left | a row top left |
| Hologram | top centre, 260 x 92, the meeting point of the beams in it | top centre, 152 x 62 |
| Emitter glass (an ellipse, three lights) | under the hologram, with Belly first beside it | under the hologram |
| Transmission: glyph strip and the text box under it | top right | under the modes |
| Abduction: the cone from the roof and the Abduct button | right edge | right, beside Level and Element 115 |
| Reactor dome | centre of the console | centre |
| Crystals | Charge, Half-life left of the dome, Stability, Focus right; Mass and Feedback stand on their beams, Strike beside the Lattice bay | the same seven, smaller |
| Bays: Bend left, Lattice centre front, Beam right, each in a hollow with its name tag | radius 36, 30, 36 | radius 28, 22, 28 |
| Knobs on the face | Bend level, Fission, Fusion, Element 115, Lattice level, Position, Space, Level, Beam level | Level, Element 115 |
| Tray (a slot along the lower edge): eight stations Voice, Reactor, Amplifiers, Transmission, Abduction, Field, Waves, Envelopes | twelve places | seven places, a More pill turns the page |

The tray shows the station of the control you touch. An id that is on the face is left out of its station. Every id of the contract is on the face or in the tray in both layouts (the test proves it).

## 3. Each control

| Control | Looks like | Pointer | Keyboard, screen reader |
|---|---|---|---|
| Mode | six shapes: a wave (Hover), a short bar (Pulse), three dots (Tick), a ray with a head (Beam), a rising curve (Warp), two arcs facing a dot (Talk) | click | buttons 'Mode Hover' and so on, pressed state |
| Reactor dome | half-sphere | drag up and down Charge, left and right Half-life; drop a sample file | Charge and Half-life are also crystals |
| Crystals (Charge, Half-life, Stability, Focus, Mass, Strike, Feedback) | faceted, lilac fill to the value; clear blue while dragged, focused or aimed at by a Wave or envelope 2; a bright line rides at the moved value while it sounds | drag up (and a little to the right) | a slider each, arrow keys, the value as text |
| Bend bay | a lens on a line of light: the lens slides (Lens), the line bends at the lens by Mass and ripples behind it by Folds | drag left and right Lens, up and down Folds | two sliders |
| Lattice bay | twelve points joined in a grid that reshape from cubic to hex to quasi to a ring (Shape) and spread (Size) | left and right Shape, up and down Size | two sliders |
| Beam bay | a ray from a pivot at its Sweep angle, a dashed rest line, an arc whose radius is Time | left and right Sweep, up and down Time | two sliders |
| Bay name tags | Bend, Lattice, Beam in their beam colour | click: that amplifier plays alone when Config is Omicron | buttons 'Amplifier Bend alone in Omicron' |
| Emitter lights | three coloured lights on the glass | drag: left to right and dark to bright; dragging switches Belly first off | two sliders per light |
| Abduct | a round button under the cone | hold; with Hold on, a press starts the pull and the next lets go | Space or Enter held |
| Knobs | round, in the skin, lilac arc (from the centre for two-sided values) | drag up | sliders |
| Switches and choices | pills moulded into the skin: a switch lights, a choice shows its word | click steps on, Shift click back | a pressed button or a slider with the word as its value |
| Aims (Wave 1, Wave 2, Envelope 2) | a pill with a blue dot | drag from the pill to a control (up to three; a click removes the last) | Enter on the pill, go to a control, Enter; Delete removes the last |
| Station tabs | words with a glyph | click | tabs |
| Text | a real text box under the glyph strip | type | 'Transmission text' |

All words are plain; glyphs are decoration beside section and station names. Words on the metal: 9.1 to 1, section names 5.7 to 1 (WCAG AA needs 4.5). The focus ring is a clear-blue outline.

## 4. What moves and what it shows (nothing else moves)

| Light | Shows |
|---|---|
| Reactor | one light per emission of the cycle; a skipped one is a dashed ring with a cross; Fission = 2 to 8 smaller lights; Fusion shakes them and throws sparks; Charge = rings inside; Half-life = size; while it talks the light takes the vowel's shape (f1 tall, f2 wide); Element 115 = the amber wedge sinking in, white hot above 100 %, then the dome's rim glows amber with the level |
| Beams | brightness = each amplifier's level; in Omicron only the chosen one; they pass through the emitter lights; as Focus falls the Lattice's and the Beam's ends move apart, Bend's stays (AS1, dsp 2.5); the pull draws the three lights to the top (Up) or bottom (Down) of the glass (AS1, dsp 3.5) |
| Hologram | the report's cycle of the wave; one line at full Focus, three coloured ghosts as it falls (Bend's in the middle); a flat faint line at rest |
| Bays | Bend: the bent line lit; Lattice: the twelve points twinkle while the crystal rings; Beam: the ray swings back from its Sweep angle on every note |
| Glyph strip | one glyph per syllable of the text, the spoken one bright and in the middle, a small shove on each new syllable; '.', ',' and '-' are an empty place (a rest) |
| Cone | appears with the pull, tightens as it grows, wobbles at the Wobble rate |
| Idle | one slow glow on the reactor, a CSS opacity animation done by the compositor alone |

## 5. Draw order and caching

Four canvases stacked in the container, then the hidden inputs, the text box, the focus ring and the aim line.

1. **l0, the still console**: hull ribs, the two skins (smooth closed curves through a few points, no corners), sheen, hollows, wells, the tray slot, the emitter glass, the dome, section names and every word. Drawn once per size.
2. **l1, the controls**: every control is an object with a hit box, a draw box and the ids it shows. `changed(id)` or a drag marks the draw boxes of the controls that show that id; the next frame clears and redraws only that rectangle (one control: 0.03 ms).
3. **l2, the beams**: three small kept pictures stretched and turned along their lines (no paths are stroked), one signature for all three; redrawn only when a level, the focus error, the pull or an emitter changed, and then only their own rectangles are cleared.
4. **l3, the lights**: fourteen zones that never overlap (reactor, three bays, hologram, glyph strip, cone, seven crystals). Each has a signature, a number made of what its picture depends on, coarsely stepped; a zone is cleared and drawn only when its signature changed. A held Hover note redraws about 3 zones a frame, a Pulse bass about 5.6.

Kept pictures (made once, shared by every cockpit on the page, `asCockpit.kit`): seven soft lights, three beam strips, the glyph atlas (40 x 48 px cells), the cone. Blending is plain (the 'lighter' mode cost 3 to 4 times more). Nothing is allocated per frame and no layout is read per frame (the container's place is read once per press, its size once per resize).

## 6. Level of detail and reduced motion

| Level | What changes |
|---|---|
| 0 | full |
| 1 | thinner beams, the hologram at 64 points with one stroke (no soft under-stroke), no rings or sparks in the reactor, the lattice twinkle at half rate |
| 2 | level 1 drawn on every second frame |

Rule for AS4: `ck.setLod(1)` when the frame scheduler is over budget for about half a second with the panel shown, `setLod(2)` if it still is, back down one step after about two calm seconds. (Alone, `options.auto: true` does this by the cockpit's own measured cost: up over 0.5 ms for 30 frames, down under 0.2 ms for 480.)

Reduced motion (the system setting, `options.reduced` or `ck.setCalm(true)`): no idle glow, no twinkle, no wobble, no sparks, the Fusion shake at four steps a second, the hologram and the reactor's lights updated at most 10 times a second. Levels and values still show.

## 7. Speed

Headless Chromium without a graphics card (software drawing), 3840 x 2160 at zoom 1.5 (the wide panel is 1350 x 630 px), 480 real animation frames, the cost of `draw()` alone, the scripted report changing the wave every frame (`tools/as-lab/cockpit_dropin_numbers.json`). The timer steps by 0.1 ms and the machine is shared, so the means carry a few spikes of 3 to 12 ms.

| draw() per frame, ms | Wide: median | mean | Compact: median | mean |
|---|---|---|---|---|
| Pulse bass | 0.2 | 0.49 | 0.2 | 0.20 |
| Hover held | 0.1 | 0.24 | 0.2 | 0.16 |
| Talk | 0.2 | 0.33 | 0.2 | 0.48 |
| Worst case (Focus 50, Fission 4, Fusion 60, pull held, critical fuel, a Wave on two crystals) | 0.2 | 0.61 | 0.2 | 0.45 |
| Worst case at level 1 | 0.2 | 0.25 | 0.2 | 0.18 |

The median is under the 0.5 ms target everywhere; the worst case's mean is over it on software drawing at level 0 (the soft under-stroke of a three-ghost hologram) and under it at level 1. Idle: `draw` is not needed and draws nothing (checked: 0 draws in 60 calls).

## 8. Colours and materials

| Token | Value | Used for |
|---|---|---|
| space | #04050a to #0b0e18 (top to bottom), container #05060a | behind the console |
| skin | #1a2030, #0e121c, #06070c; the front skin lifted: #2a3348, #141926, #06070c | the moulded metal: a vertical fall of light, a soft blue rim light inside the upper edge, a dark inner shadow |
| well | #030408 to #0a0d16 | bays and the tray slot, pressed in |
| words | #d3dbec, section names #a3aecb | all text |
| value | #c4b5ff (lilac) | a crystal's fill, a knob's arc |
| live | #63ccff (clear blue), bright #a8e4ff, white core | moved, focused or modulated; the reactor's light; the hologram at full Focus; the glyphs; the cone |
| Bend, Lattice, Beam | #b68cff, #5ff0d0, #ffb45e | each amplifier's beam, emitter light, name tag, bay drawing and hologram ghost |
| fuel | #ff8a3c, white hot #ffffff over 100 % | Element 115 |

Materials: metal that set like wax (closed curves, blurred rim and shadow strokes clipped to the shape, no seams, no corners); glass (the dome and the emitter plate: a faint blue fill, a thin bright edge, one soft highlight); crystal (a six-sided outline with one dark side, one bright top facet and three inner edges); light (kept radial pictures, never a blur filter per frame).

## 9. The glyph alphabet (40 signs, invented here, decoration only)

Every sign sits on a ring of six points (0 on top, clockwise 1 to 5) plus the centre (6). A sign is a few tokens: `ab` a stroke from point a to point b, `aXY` an arc on the ring from point X clockwise to Y, `dX` a dot on point X, `o` a small ring in the centre. Stroke width 0.16 of the radius, round ends. `asGlyph(c, i, x, y, radius)` draws sign i.

```
 0 '03 d1'        1 '06 62 64'     2 '01 12 63'     3 'a02 63'       4 'a04 d6'
 5 '05 52 23'     6 '06 a24'       7 'o 03'         8 'o a13 a40'    9 '14 d0 d3'
10 '02 24 d6'    11 '36 61 65'    12 'a15 13 35'   13 '01 34 d6'    14 '06 61 a23'
15 'o 60 d3'     16 '25 a50 d1'   17 '04 46 62'    18 'a03 36'      19 '12 45 o'
20 '03 14 d5'    21 '06 a51'      22 '23 34 60'    23 'a24 a51 d6'  24 '05 01 63'
25 'o a02 a35'   26 '13 36 65'    27 '02 35 d6'    28 'a14 d0 46'   29 '50 01 12 d3'
30 '36 a50 a12'  31 '04 15 d2'    32 'o 61 63 65'  33 'a05 d6'      34 '03 a12 a45'
35 '24 46 d0 d1' 36 '06 63 a42'   37 '12 23 34 d0' 38 'a30 61'      39 'o d0 d2 d4'
```

A syllable of the typed text (letters up to and with a vowel, at most three) picks its sign by a small hash, so the same word always shows the same signs. Station signs: Voice 3, Reactor 7, Amplifiers 16, Transmission 12, Abduction 33, Field 25, Waves 19, Envelopes 28.

## 10. Left open

- Not done from run 2's small list: more moulding on the right of the wide panel; the Lattice's Strike crystal stands beside its bay, not on its beam (the beam runs through the reactor).
- Morph and State B are placed (Field station) but nothing on the face shows a morph in progress yet.
- If Isotope gets more than about eight tables, AS4 may want its own menu instead of the pill that steps through them.
- Run 4 is kept for what AS4's log asks ('AS2 needs') or the user's notes.
