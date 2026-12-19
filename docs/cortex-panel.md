# Cortex panel (task CX-U1, page side, 15 Dec 2026)

Source: `tools/edits/cxu1/cxu1_block.js`, inserted by `python3 tools/edits/cxu1/cxu1_insert.py` (idempotent; after `end task GDB`). Test: `tools/ui-tests/taskCXU1.py`.

- Built on the physical panel kit (task PHY3): `phyReg` = the effect on audio tracks, `phiReg` = the instrument on MIDI tracks (`t.inst.preset==='cortex'`, controls `fx:cx:<id>`, automation `c:<track>:cx:<id>`). Browser: group Voice. No loop, timer or canvas of its own: the cached display is painted by the kit's `phiTick`/`phyDraw` only when a shown value or the ready state changed. Off: `UI.crxOn=false`.
- Tabs: Sound (Model A/B, Morph, Octave, Tune, Breath, Brightness, Body, Room, Output: Mix, Level, Input), Input (Sensitivity, Snap, Glide, Latency Live/Studio, Low notes, Dynamics, Loudness shift), Performer, Layers (layers, harmonics, wave/shaper, body, room), Map (Model C/D, Map X/Y), Train (shell, nothing active).
- Hook in the kit: `r.gI` = the Output box's knobs and switches (phiPanel). `fweIs('cortex')` is true so the kit adds no "plays in 421Thalamus only" notice; Cortex shows its own.
- **Engine interface (for CX-E1/E2):** the engine answers `cmd('caps')` with `{cortex:true}`; until then `CRX_HOOKS.ready()` is false, the picture says "sound engine is not ready", notes, the preview button and Render show one toast per 8 s and stay silent. The instrument object (all ids of docs/cortex-device.md section 3, plus `lat`, `low`) is sent as the scene's `inst` unchanged (niSmpInst returns it). Model ids are in `ma mb mc md` ('none' = empty). `CRX_HOOKS.setModels([{id,name,g}])` replaces the model list (g: 'Our devices', 'Shipped', 'Mine'); `CRX_HOOKS.store(id,{name,g,...})` keeps a project's own model in `S.crxModels` (saved with the project). `CRX_HOOKS.report` is empty: CX-U2 fills it with the engine's report. `UI.crxEng=true` pretends the engine is there (tests only).
- Models in the starter list: Proxima beam, Psy bass (Our devices), Base (Shipped), from tools/cortex-lab/models.

## CX-U2 (page side, 15 Dec 2026, v1.533)

Source `tools/edits/cxu2/cxu2_block.js` (insert: `python3 tools/edits/cxu1/cxu1_insert.py && python3 tools/edits/cxu2/cxu2_insert.py`), test `tools/ui-tests/taskCXU2.py`.

- **Report:** the device registers `rep:64`, so the kit keeps the newest 64-number report (docs/cortex-engine.md 'The display report', engine says `di` for the instrument, `dr` for the effect). `crxDecode(v)` unpacks it into `CRXD` in place (bytes 3 to a number); `CRX_HOOKS.report()` returns it. The picture repaints only when a report arrives (at most 30 a second, nothing when idle), from the kit's frame batch (`phiTick` / the device draw), never while scrolled away.
- **Views:** Map (weights of A to D from the report, or worked out from Morph / Map X,Y while idle; the blend dot at the weighted position; the 24 units as 3 x 8 dots) and Harmonics (64 bars, harmonics in use, 16 noise bands, badges v2 / performer / wave dB / shaper dB). Two tabs are drawn in the picture; a press in a tab sets `inst.dview` / `fx.p.dview` ('Map' | 'Harmonics', saved with the project). Hit boxes in `CRXTAB`.
- **Models:** `proxima-beam-v2`, `psy-bass-v2`, `base-v2` in the list (+ two v2 presets); with caps `cortexV2` false their names say "(needs a newer engine)".
- **Caps:** `CRX.cap` = {cortex, cortexIn, cortexV2, cortexBody} from `cmd('caps')`; `CRX_HOOKS.caps()`. Ready = `cortex`.
- **Dimmed, never hidden** (`crxDimSet`): without `cortexIn` the tracking controls; without `cortexV2` wavetable, shaper, wave offset, shaper drive, map; without `cortexBody` body and room; a v1 model A has no room, v1 models only have no wavetable or shaper. Instrument panel: classes put into the html in the `phiPanel` wrapper; effect: `vis`. The model header is not on the page, so the model id says v1 or v2 (unknown ids dim nothing).
- "Engine not built yet" texts are gone (device description, hint, toast, picture notice now say Cortex plays in 421Thalamus only).
- Gotcha found: the kit's `phiTick` calls `r.key(inst)` with the inst itself, `phyDraw` with `{p}`; the Cortex key accepts both.
- Not done: Train page (CX-U3), downloading NSynth models.

## CX-U3: the Train page (16 Dec 2026, v1.610)

- Block `task CX-U3` after `task CXS` (`tools/edits/cxu3/`, run cxu1, cxu2, cxs, cxu3 inserts in that order); test `tools/ui-tests/taskCXU3.py` (12/12, fake helper `window.CXT_FAKE`).
- Page: recordings (.wav, Add or drop; paths through `audiolabDesktop.files.pathOf`), name, minutes (5 to 60), "most like" (`--like`: talk, drone, swell, beam, saw, psyb), Train (first time: downloads the helper), Stop, Listen now (newest snapshot). Line + bar written in place per message; the page re-renders only on start/exit.
- Pause on Play: wraps `sclk` ('go' / 'stop' from the transport), so no observer or timer. Off switch `UI.cxtOn=false`.
- Trained ids `mine-<name>-<job>`. Shell (desktop/cortex-train.js): `al:crx-train-keep` (job snapshot or model -> `userData/cortex-train/mine/<id>-<n>.cortex`, a new file per version because the engine caches models by path; `<id>.json` names the newest), `al:crx-train-put` (a project's saved model written once), `fillScene` gives `mine-*` ids their `mafile`..`mdfile` (called in native-engine.js writeProject after the store's).
- In the project: `S.crxModels[id] = {name, g:'Mine', b64, p64}` (model + performer bytes). The page puts them to the shell on the first `nbSend` of a session, then sends the song again.
- Not done: clips of the song as recordings (files only for now); Listen now reloads the song in the engine (seamless reload) rather than a pointer swap without reload.

## Microphone box (task CXM, v1.697)
- Input tab, first box: Input device (= `UI.inDev`, the app's one input, same as Settings > Inputs), Channel (`UI.inCh`), Test, Listen, a level bar and a state line.
- Listen: `CXM.on` (per session, not saved) + src Audio; a `nbMonMode` wrapper returns 'in' for that Cortex track when the engine says `cortexIn`, so 421Thalamus hands the monitored input to Cortex (same path as the Sing device, task SNG3).
- Test: page `getUserMedia(inCons())` for 8 s, `mtrPeak`, one rAF chain at 30/s that stops by itself; the bar moves only `background-position`.
- Notice: in the desktop app the picture says why there is no sound (engine without Cortex: update the app; 421Thalamus not running).
- Updates window: a shell whose `nativeUpdateCheck` answers `nativeTest:false` (shells up to ~1.518 test the old name "Fortuan 4:2:1 Alpha") gets "Download the full app" (releases/latest).
- Block tools/edits/cxm/ (insert after end of CX-U3), test tools/ui-tests/taskCXM.py (Chrome fake microphone), off switch `UI.cxmX=true`.
- Not verified on a real Mac: the engine hearing the microphone through Cortex (needs alengine 1.51+, which stuck 1.518 apps do not have).

## Layout, microphone in one place, touchable picture (task CXL, 19 Dec 2026)
- Tabs are now Sound, Playing, Layers, Map, Train. The Microphone box is the first box of Sound; Listen on = microphone, Listen off = notes again.
- The picture takes presses: drag blends (Morph or Map X/Y), a corner press picks a model, Harmonics drag sets the harmonic count.
- Details: docs/lanes/cortex-layout-next.md; why this order: docs/design/parameter-placement.md.
