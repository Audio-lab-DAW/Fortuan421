# Lane K (task MX, mixing engine): cheat sheet

Long plan: docs/mixing-build.md (open only the step's section). Owns `syncGraph`, `busRoute`, `fxLat`, `trkLat`, `pdcMap`, `renderMix` (graph part), sends, outputs, sidechain sources, the Ducker's focus. Prefix `mx`, hooks in `window.MX_HOOKS`.

## Done (all on main)
- MX-1 v0.294: pre or post per send, Output to any bus, one loop check, `MX_HOOKS` links, canLink, outOf, setOut, tap.
- MX-2 v0.349: one compensation plan for every path (`mxSolve` behind `pdcMap(sr,live)`), fades on latency changes, read-out in the track's first device, `S.pauto` rendered in exports; hooks lat, devLat, pathLat, pdcPlan.
- MX-3 v0.350: Sidechain row (Compressor, Gate, Multiband, OTT, dynamic EQ bands) with tap points; Duck under the kick; hooks scBadge, scSet, scPick, kick, duckTails.
- MX-4 v0.351: the Ducker's Spectral focus (32 bands), Bass mono on tracks and master; hooks bandFilter, bassMono, setBassMono, specBands, specEdges.
- MX-5 v0.352: Dual Path Latency (AudioLab Pro Technology tag, never "original"), off by default, Settings, Audio (`audio.dualPath`, `UI.mxDpl`, command `mx.dualPath`); hook dpl.
- **Mixing engine complete.** No steps left this week.

## Anchors
- New JS before `function askChoice(title,text,btns,icon){`, new CSS before `.dacv{display:flex;`.
- Edit scripts `tools/engine-lab/mx/mx<step>.py` (re-runnable, asserted anchors); tests `tools/ui-tests/taskMX_<step>.py` (load Fractals through `tools/test-songs/alsong.py`).

## Open notes (for other lanes or a later week)
- Not in exports yet: automation of Venom's settings (`i:`), instruments' device controls (`c:`), macros (`x:`).
- Dual Path Latency does not cover the browser Compressor's fixed 6 ms (Compressor, OTT, Multiband) or the 2048-sample devices without a Mix knob (Pitch & Formant, Pitch Correction, Resonance Suppressor).
- Lane I: `MX_HOOKS.devLat(t,f).text` on device hover, `MX_HOOKS.scBadge` in the title strip. Lane C: `pathLat()`, `links()[].lat` for the routing map. Lane E: band listen (X17) with `MX_HOOKS.bandFilter`.
- taskMX_2's no-click check fails about one run in three in headless Chromium (recorder block edges, not the engine).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
