# BH3 (Black Hole display design) cheat sheet (at most 40 lines). At most 4 runs; run 1 done.

Owns: tools/bh-lab/display.html, docs/black-hole/ (notes and screenshots), later docs/black-hole-display.md.
Never index.html, desktop/, native/ (BH4 puts the drawing into the app). Contract: docs/black-hole-device.md 4 and 5.

## Done
- Run 1 (6 Dec): research with sources and the three looks A (lensed disk edge-on), B (map from above), C (funnel)
  in display.html; notes, numbers and screenshots in docs/black-hole/README.md.
  Physics checked: shadow 2.598 r_s, disk inner edge 3 r_s, photon sphere 1.5 r_s, sub-rings e^-pi.
  Lensing = exact light paths (bhRays, bhB, bhTable: 380 rays, table 112 radii x 72 angles, about 10 ms once).

## Run 2: finish look A (unless the scheduling chat names B or C in the log)
- Speed first (target under 0.3 ms at 3840x2160 zoom 1.5, also at 620 x 300): copy and redraw only the rectangle
  with lit lanes; read-outs only when their text changes (own small rectangles); fewer points on outer lanes;
  measure with bhBenchFrames (real frames; bhBench in a tight loop gives false spikes).
- Look: second images are too many and too strong under the shadow (hide what lies behind the near disk, keep 2 or 3);
  '3 RS' label collides with lanes (move to the equator scale); sub-ring gaps (real: e^-pi, say so);
  tracers should trail along the true inward spiral; Both direction; tiny size 220 x 140; White hole polish;
  Light theme when the display token is dark (themes Chart paper and Blueprint keep a dark display: take tokens as input).
- Read-outs: Horizon as a note when synced (set.hlabel), bands swallowed, redshift now.
- Check the two source links marked 'from memory' in README.md.
- Give the ONE line naming the three looks again only if the user has not picked.

## Run 3
- docs/black-hole-display.md: geometry and formulas, draw order, what is cached, colours as tokens, level-of-detail
  rule, the drop-in function (prefix bh: canvas, report array, settings), a headless test page.
- Decide: 10 ms table at first open, or a baked table.

## Notes
- Report layout used: 0..23 levels dB, 24..47 radii, 48 flash, 49 spin phase, 50 orbit phase, 51 orbit level,
  52 Hawking, 53 freeze, 54 redshift st, 55 triggers. BH2 note: drRead allows 8 numbers today, the report needs 56.
- Headless: ?look=a&theme=light&size=300x200&play=pad&t=1.62&still=1 gives a fixed frame; bhCheck() the physics numbers.
