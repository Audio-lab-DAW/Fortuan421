# BH3 (Black Hole display design) cheat sheet (at most 40 lines). At most 4 runs; runs 1 and 2 done.

Owns: tools/bh-lab/display.html (+ display_shot.js, display_bench.js, display_run2_numbers.json), docs/black-hole/,
later docs/black-hole-display.md. Never index.html, desktop/, native/ (BH4 puts the drawing into the app).
Contract: docs/black-hole-device.md 4 and 5.

## Done
- Run 1 (6 Dec): research with sources, three looks A (lensed disk edge-on), B (map from above), C (funnel).
- Run 2 (6 Dec): chose A and finished it (docs/black-hole/README.md section 4). Functions bha* in display.html:
  bhaMake(canvas), bhaLayout(S,w,h,dpr,set) (still picture, veil, kept lane paths; only when size, theme or a setting
  changes), bhaDraw(S,report,set,nowMs) returns 0 nothing drawn, 1 drawn, 2 drawn and call again next frame.
  Needs from part 1: bhRays, bhB, bhTable, bhPhi, BH_TINV, bhRow; helpers rgb, mix, bhRgb, BH_THEMES, BH_FONT.
  All drawing in device pixels, 1 pixel plain lines (10 times cheaper than 1 pt or shaded lines), Doppler as a veil,
  only the touched rectangle restored, read-outs outside it at most 11 times a second.
  Cost: script 0.15 to 0.27 ms a frame; with software drawing 0.21 to 0.31 warm at 300 x 200, 0.43 at 620 x 300.

## Run 3
- docs/black-hole-display.md: geometry and formulas, draw order, what is cached, colours as tokens (set.tok: bg, ink, mut,
  unit, red, blue, hole, grid; set.font), the level-of-detail rule, the drop-in function (prefix bh: canvas, report array,
  settings; fold bhaMake/bhaLayout/bhaDraw behind one call that keeps its state on the canvas), a headless test page.
- Decide: 10 ms table at first open, or a baked table (T1/T2 are 2 x 112 x 96 x 2 floats for one view angle).
- Light theme: lanes in front of the dark shadow do not show (draw that part in the background colour?).
- BH4's log (P2): the display gets 560 x about 230 points. Checked: it draws well, but the box is height-limited, so the
  sides stay empty; try a flatter view (incl 83 to 84) for boxes wider than 2.2 : 1, and smooth the shadow's top edge
  where fading inner lanes touch it (looks faceted).
- Remove looks B and C from the drop-in (they stay in the lab page only).
- Then log 'task BH3 complete' unless BH4's log has a 'BH3 needs' line, and switch the scheduled task off.

## Notes
- Report layout: 0..23 levels dB, 24..47 radii, 48 flash, 49 spin phase, 50 orbit phase, 51 orbit level, 52 Hawking,
  53 freeze, 54 redshift st, 55 triggers. BH2 note: drRead allows 8 numbers today, the report needs 56.
- Settings read: mass, hor, hlabel, shift, bend, blue, sdir, dopp, orbits, pgap, pfade, pol, incl (80), lod, theme or tok, font.
- Headless: node tools/bh-lab/display_shot.js out.png "look=a&theme=light&size=300x200&play=pad&t=1.3" (plays the 2 s
  before t first); node tools/bh-lab/display_bench.js 2560 1440 1.5 (script, with drawing work in real frames, warm).
- Measuring trap: time inside the draw call does not count Chromium's drawing work; read one pixel back to count it,
  and stop every other loop on the page while measuring.
