# AS2 (Proxima Centauri cockpit design) cheat sheet (at most 40 lines). At most 4 runs; run 1 done.

Owns: tools/as-lab/cockpit.html, docs/alpha-centauri/ (notes, screenshots), later docs/alpha-centauri-cockpit.md.
Never index.html, desktop/, native/ (AS4 puts the cockpit into the app). Contract: docs/alpha-centauri-instrument.md 1 to 3.

## Done
- Run 1 (6 Dec): three working concepts in cockpit.html (?c=a|b|c): A Seat view, B Plan view, C Light bench;
  shared kit (asSkin, asWell, asDome, asCry, asArc, asKnob, bay controls, 40 glyphs AS_GL, sound model asTick/asModel,
  report asRep), three layers (l0 still console, l1 controls on change, l2 lights while sounding), hidden inputs for
  names and keys, asBench. Notes, numbers and screenshots: docs/alpha-centauri/README.md.

## Run 2: finish A (unless the log's scheduling chat line names B or C)
- Take from C what reads best: each bay's control and crystal sit on the beam's own path.
- Place every control of the contract (list of the missing ones in the README, 'Known gaps'): small knobs in the skin,
  switches as moulded pills, Config Omicron/Delta, Spread shape, Belly first (emitters snap under the reactor),
  the sample drop on the reactor, Waves and envelopes as a fold-out tray, Morph.
- Its own compact layout (560 x 300): reactor, hologram, 7 crystals, modes, emitters; the rest in the tray.
- Speed: lights layer clears and draws only rectangles with light; glow from kept pictures, not wide strokes;
  controls layer redraws one control's rectangle; measure real frames (not a tight loop) at 3840x2160 zoom 1.5;
  automatic cheaper level (asLod) when a frame runs over 0.5 ms.
- Look: the console needs more moulding (three seat hollows, a lip), skipped emissions clearer, hologram larger,
  crystals blue when modulated, Element 115 above 100 % visibly critical, Talk: vowel shown in the reactor light.
- Check words against WCAG AA at the compact size; focus ring on every control; reduced motion.
- Give the ONE line naming the three concepts again only if the user has not picked.

## Run 3
- docs/alpha-centauri-cockpit.md: layout, each control, draw order and caching, colours and materials, the glyph
  alphabet, level-of-detail rule, drop-in code (prefix as; container, settings, report), a headless test page.

## Notes
- Asked of AS3's report: syl (syllable being spoken), benv (Beam sweep position 0..1), later modulation amounts.
- Lab defaults differ from the contract (Lattice and Beam open, emitters apart) so all beams show.
- Screenshots: playwright, element #dev, ?still=1&play=1&t=0.98; shrink with PIL quantize FASTOCTREE 256.
