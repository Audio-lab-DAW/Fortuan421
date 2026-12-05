# Lane E (task IN, prefix `in`/`INS`) cheat sheet (28 Nov 2026)
Rules: CLAUDE.md, docs/streamline-2026-11-28.md. Plan and picks: docs/design-round-4-instruments.md. One run a day, no self-firing.

## Done (all on main)
IN-A base `INS` (v0.241), IN-M meters, IN-L loudness history `INL`/`INS.lhist`, IN-S spectrum `INS.spec`, IN-E EQ calipers, IN-G dynamics (`INS.grh`, `ingBar`), IN-O stereo (`inoCorr`, `inoMaster`), IN-V Visualizer, IN-C/IN-D (v0.330: `INC`, `IND`; `INC.tc` adds the budget tick to lane A's default CPU line), IN-X19 (v0.333: `INX`, LOW beside the master Stereo value). IN-X25 = the green target band IN-L already draws: nothing to build.

## Left
- Nothing. IN-X17 band listen done (v0.364, `INB`). 'instruments complete' is logged; only the heavy item H11 was run again (v0.398, below).

## Anchors
- Blocks sit before `function askChoice(`; edit scripts in tools/design-lab/in/ (assert unique anchors, re-run after a rebase); tests tools/ui-tests/taskIN_*.py (use `tools/remake/alab.py`).
- Lint: `npm install --prefix tools/release-gate/.deps acorn@8.14.0` once, then `node tools/release-gate/lint.js`.
- Push: this session's proxy only allowed the old name (`https://github.com/Audio-lab-DAW/audio-lab-beta.git`) for push; clone with the new name works. Others push at the same time: pull --rebase and retry; check VERSION on main just before choosing yours.
- Never `rm *.png` in the repo (tracked icons live in the root); tests drop their screenshots in the working directory, delete only `inC_*`, `inD_*`.

## H11 mixer selection as light (v0.398, 30 Nov): research and numbers
What hardware and good interfaces do: (1) a raised console key or glass card is lit from above: a specular hairline on the top edge, a lighter face at the top, a shadow below; (2) a rim light is thin and brightest at the middle of an edge, fading to the corners (Fresnel falloff), never a uniform thick outline; (3) a glowing lamp throws a faint wash on what is next to it, strongest at the facing edge, so neighbours get a reflection, not a glow of their own; (4) calm: glow stays low and soft, selection is marked by edge light, not by filling the face with colour (that fights the meters).
Rules taken: raised face + hairline + shadow; rim fades to the ends; neighbours reflect only on the facing edge (1px core, 16px wash at .09); static CSS, no animation.
Numbers (dark mixer in all eight themes, `--lfsel3` is the selection colour): face #181b24 to #0f1219 (was #0e1016 flat); ring .62; side rim 1px, 1.0 at the middle, 0 at the ends (30% ramps); specular hairline white .20, 3px under the colour bar, centred; glow 7px at .5 plus 22px at .2, masked fading to the bottom; shadow 0 7px 14px -6px black .6; neighbour edge 1px at .9 at the middle, .4 at 22/78%, 0 at the ends; wash .09. All in tokens `--mx-*` on `#mixWin`. The mixer is dark glass in Light themes too, so no Light variant is needed.
Anchors: CSS block starts "task IN H11" near the other `#mixWin .mx.sel` rules; `lfPrev` (class on the left neighbour) is set in the drawMixer wrapper of lane A's live fix. Script: tools/design-lab/in/h11.py (already applied; do not re-run).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
