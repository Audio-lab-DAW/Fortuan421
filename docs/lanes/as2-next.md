# AS2 (Proxima Centauri cockpit design) cheat sheet (at most 40 lines). At most 4 runs; runs 1 and 2 done.

Owns: tools/as-lab/cockpit.html (+ cockpit-concepts.html, cockpit_check.js, cockpit_numbers.json), docs/alpha-centauri/, later docs/alpha-centauri-cockpit.md.
Never index.html, desktop/, native/ (AS4 puts the cockpit into the app). Contract: docs/alpha-centauri-instrument.md 1 to 3.

## Done
- Run 1 (6 Dec): three working concepts (A Seat view, B Plan view, C Light bench), now in cockpit-concepts.html.
- Run 2 (6 Dec): A finished in cockpit.html: every contract id placed (face + tray of eight stations), wide 900 x 420 and its own
  compact 560 x 300, aims by drag or keyboard, sample drop, Omicron and Belly first shown, four layers (l0 still, l1 controls by
  dirty rectangle, l2 beams as stretched pictures, l3 light zones with signatures), automatic level of detail (asLod 0..2).
  Real frames at 3840x2160 zoom 1.5: median 0.1 to 0.3 ms, mean 0.1 to 0.5 ms; one control 0.02 ms; idle 0 draws.
  Notes, numbers, screenshots: docs/alpha-centauri/README.md. Check: node tools/as-lab/cockpit_check.js [measure].

## Run 3 (if the log's scheduling chat line names B or C, say so in the log and still document A unless the user insists)
- docs/alpha-centauri-cockpit.md: layout (both), each control's behaviour, draw order and caching, colours and materials,
  the glyph alphabet (AS_GL tokens), the level-of-detail rule, what the report must carry (syl, benv, env, mod).
- Drop-in code: wrap cockpit.html's parts 3 to 8 as asCockpit(container, settings, report, options) returning
  {draw(now), changed(id), resize(), setLod(n), destroy()}; no globals besides the as prefix; settings by the contract's ids
  (choices as words, Mode as its word: map from the lab's indexes); the caller owns the frame (PX_HOOKS), so no own
  requestAnimationFrame in the app; the lab's sound model (part 2) and tool buttons stay out.
- A headless test page (tools/as-lab/cockpit_test.html) that builds asCockpit twice (wide, compact) with a scripted report
  and prints pass or fail; cockpit_check.js runs it.
- Reduced motion: no twinkle, no wobble, hologram updated at most 10 times a second.
- Small look items left: more moulding on the right of the wide panel (empty between Belly first and Abduct), Element 115's
  critical state could tint the dome's rim, the Lattice bay's Strike crystal is not on its beam.

## Notes
- Measuring: headless timer steps 0.1 ms; 'lighter' blending and wide stroked paths are what cost under software drawing.
- Lab defaults differ from the contract (AS_LAB: Lattice and Beam open, emitters apart, Belly first off) so all beams show.
- Screenshots: playwright, element #dev, ?still=1&play=1&t=0.98; shrink with PIL quantize FASTOCTREE 256.
- Log each run in docs/backlog-log.md as 'task AS2 run N' with one summary line; after run 3 (or 4) log 'task AS2 complete'
  and switch the scheduled task off.
