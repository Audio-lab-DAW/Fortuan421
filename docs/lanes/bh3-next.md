# BH3 (Black Hole display design) cheat sheet (at most 40 lines). At most 4 runs; runs 1 to 3 done; COMPLETE.

Owns: tools/bh-lab/display.html (+ bh-display.js, make_dropin.js, display_test.html/.js, display_shot.js, display_bench.js,
display_run2/3_numbers.json), docs/black-hole/, docs/black-hole-display.md. Never index.html, desktop/, native/ (BH4 puts
the drawing into the app). Contract: docs/black-hole-device.md 4 and 5.

## Done
- Run 1 (6 Dec): research with sources, three looks A (lensed disk edge-on), B (map from above), C (funnel).
- Run 2 (6 Dec): chose A and finished it (docs/black-hole/README.md section 4): 1 pixel plain lanes in device pixels,
  Doppler veil, touched rectangle only, ring echoes, spiral tails, second images, tokens, cheap detail.
- Run 3 (6 Dec): docs/black-hole-display.md (for BH4: the call, geometry, draw order, what is kept, tokens, detail rule,
  numbers) and the drop-in tools/bh-lab/bh-display.js: k = bhDisplay(canvas, report or null, set, nowMs), one name on the
  page, state kept on the canvas, works on an OffscreenCanvas. Checks: node tools/bh-lab/display_test.js (34).
  Drawing changes: radii read as r' (shown q = 1 - (1 - r') / max(Mass, 60 %)), orbit and Hawking levels in dB (set.lin
  for 0..1), Light: lanes in front of the shadow in the paper colour, flatter view for boxes wider than 2.2 : 1 (82 degrees
  at 560 x 230), smooth shadow top (second image has its own samples; table 112 x 128), a waiting read-out costs nothing.
  Table computed at first open (5.9 ms once + 2.9 ms per view angle), not baked.
  Cost: script 0.13 to 0.24 ms a frame; with software drawing warm 0.22 to 0.34 at 300 x 200, 0.35 to 0.47 at 560 x 230.

## If somebody continues (a run 4 only on the user's or BH4's request)
- Change look A only in display.html between the dropin marks, then: node make_dropin.js; node display_test.js.
- Not measured: the cost on the Mac's graphics card. White hole keeps the red ramp (blue only with Blueshift).
- The user may still pick look B or C (both stay in display.html, as run 1 left them; they read raw radii).

## Notes
- Report layout: 0..23 levels dB, 24..47 radii r', 48 flash, 49 spin phase, 50 orbit phase, 51 orbit level dB, 52 Hawking dB,
  53 freeze, 54 redshift st, 55 triggers.
- Settings read: w, h, dpr, mass, hor, hlabel, shift, bend, blue, sdir, dopp, orbits, pgap, pfade, pol, incl (0 = by the box),
  lod, theme or tok {bg, ink, mut, unit, red, blue, hole, grid}, font, lin, css.
- Headless: node tools/bh-lab/display_shot.js out.png "look=a&theme=light&size=300x200&play=pad&t=1.3" 2 (plays the 2 s
  before t first); node tools/bh-lab/display_bench.js 2560 1440 1.5 (script, with drawing work in real frames, warm).
- Measuring trap: time inside the draw call does not count Chromium's drawing work; read one pixel back to count it,
  and stop every other loop on the page while measuring.
