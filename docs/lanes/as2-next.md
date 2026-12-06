# AS2 (Proxima Centauri cockpit design) cheat sheet (at most 40 lines). At most 4 runs; runs 1 to 3 done, 'task AS2 complete' logged.

Owns: tools/as-lab/as_cockpit.js (the drop-in), cockpit_test.html, cockpit.html (lab), cockpit-concepts.html, cockpit_check.js,
cockpit_numbers.json, cockpit_dropin_numbers.json, docs/alpha-centauri/, docs/alpha-centauri-cockpit.md.
Never index.html, desktop/, native/ (AS4 puts the cockpit into the app). Contract: docs/alpha-centauri-instrument.md 1 to 3.

## Done
- Run 1 (6 Dec): three working concepts (A Seat view, B Plan view, C Light bench), in cockpit-concepts.html.
- Run 2 (6 Dec): A finished in cockpit.html (lab with its own sound model): every id placed, wide and compact, four layers.
- Run 3 (6 Dec): as_cockpit.js = asCockpit(container, settings, report, options) returning draw(now), changed(id), resize(),
  setLod(n), setCalm(b), report(r), wake(), destroy(); settings in the contract's values (words for choices, mode as its word);
  the caller owns the frame (options.kick); reduced motion; AS1's notes taken in (Focus leaves Bend's beam, the pull draws the
  emitter lights up or down, rests in the text, the vowel clamped); docs/alpha-centauri-cockpit.md; cockpit_test.html (50 checks).
  draw() at 3840x2160 zoom 1.5: median 0.1 to 0.2 ms, mean 0.16 to 0.61 (worst case 0.25 at level 1).

## Run 4 (only if AS4's log says 'AS2 needs' or the user leaves notes; the scheduled task is switched off, the scheduling chat
## switches it on again for that)
- Change as_cockpit.js directly (it was first built from cockpit.html; the lab file is not kept in step any more).
- Open look items: moulding on the right of the wide panel; Strike crystal not on its beam; nothing shows a Morph in progress.
- If the engine's report has other names or ranges than section 1 of the cockpit doc, map them in asTrack (one function).

## Notes
- Check: node tools/as-lab/cockpit_check.js [measure] (lab checks, then the test page; measure writes cockpit_dropin_numbers.json).
- Look at it: tools/as-lab/cockpit_test.html?show=1&scene=pulse|hover|talk|worst (&t=0.5 for a fixed frame).
- A zone's signature must never be NaN (it would redraw every frame): guard missing report fields.
- Measuring: headless timer steps 0.1 ms; wide soft strokes are what cost under software drawing.
- The app already has as* names from the Assistant (task AS): keep everything inside asCockpit.
