# Lane I2 / task FT2 (features from the end of lane I's list): cheat sheet
Card list 1 COMPLETE (F8, F7, F33, F28, F22, F39; details in git history of this file and docs/backlog-log.md '(lane I2)').
Card list 2 (the user, 4 Dec 14:47, until Sat 03:45): F37, F34, F32, F23, then the next from the END of lane I's list (docs/lanes/ft-next.md).
Never: F35, F40, F36, Push or controllers, extensions. Never fire a scheduled task. Native direction: write 'NB needs'.
## Anchors of list 1 (still used)
- Blocks sit at the END of the main block, each after the previous one's last line (F7b, F33a/b, F28a/b, F22a/b, F39a/b, F37).
  Names there are block-scoped. Commands go next to {id:'osc.panel', in SCA. Scripts tools/feature-lab/ft2/ftXX.py + ftXX_block.js.
- Hooks: FT_HOOKS.clipSlots, takes, racks, album, spectral, midiSync, osc, cpu.
## Done (list 2)
- F37 (v0.635): `FT37`, `ftF37*` after F39b's `setTimeout(...ftF39bStart...,2500);` line. UI.ftCpu; badges .ftcpu (header after .nm,
  mixer .mx absolute, device .devh before .x). Numbers: LTP.snd per worklet id -> ftF37Map {t,f|'i'|'u'}; 421Brain via NBE.st.costs (NB needs).
  UF_HOOKS.costs wrapped (ftF37Costs first). ufpBuild wrapped (Show on tracks). Command view.cpuPer. Test taskFT_F37.py.
- F34 (v0.639): `FT34`, `ftF34*` after F37's start-up line. FT34.G = psy/full/prog/techno specs; ftF34Make(g) builds S without touching
  the open one (S.ftGenre=g); start screen: wsBuild wrapped (Genre starters row, .ftg34, data-a="ftgen"), wsAct wrapped; command
  file.genreStarter; FT_HOOKS.genres. .421 files in templates/genre/ (taskFT_F34.py --write remakes them).
- F32a (v0.642): `FT32`, `ftF32*` after F34's `FT_HOOKS.genres=` line. ftF32Build -> {xml,meta,files,report}; ftF32Pack (zip); ftF32Export;
  command file.exportDawproject; FT_HOOKS.dawproject. Fortuan devices: BuiltinDevice deviceID 'fortuan.<type>' / 'fortuan.inst.<preset>', State devices/NNN.json
  ({type,on,p} or {inst}). XSDs in tools/feature-lab/ft2/dawproject/ (lxml validates in taskFT_F32a.py).
- F32b (v0.648): `FT32B`, `ftF32b*`, `ftF32Import*` after F32a's `FT_HOOKS.dawproject=` line. ftF32Import(file) -> {S,name,report} (reads every file first,
  then builds with S swapped); ftF32ImportFile opens it as a new project; command file.importDawproject; FT_HOOKS.dawproject.import/pick/read/importReport. Test taskFT_F32b.py.
- X11 (v0.653): `FTX11`, `ftX11*` after F32b's `Object.assign(FT_HOOKS.dawproject,` line. Graph from MX_HOOKS.links (columns by depth), drag -> MX_HOOKS.setOut,
  canLink refuses loops; command mix.routing after view.cpuPer; button [data-ftx11] in the master's .fhrow; FT_HOOKS.routing. Test taskFT_X11.py.
- F27b (v0.663): `FT27B`, `ftF27b*` after X11's `FT_HOOKS.routing=` line; lane id vca:<vcaId> (dbN scale); ftF27G(t,b)/ftF27Gid(id,b) read the lane at beat b;
  one marked edit in mxPaPlan's volume curve; wraps paEnum, mxPaPlan, nbAutoList, nbAutoSync, paDrawLane (grey line), ftF27Paint/Open. Test taskFT_F27b.py.
- X11b (v0.668): `FTX11B`, `ftX11b*` after F27b's `Object.assign(FT_HOOKS.vca,` line; wraps ftX11Down/Move/Up/Draw/Msg/Ctx; Alt drag adds a send, drag a send moves it
  (level, pre, sd- lane), Remove send; FT_HOOKS.routing.addSend/moveSend/removeSend/canSend. Test taskFT_X11b.py.
- F25c (v0.673): `FTF25C`, `ftF25c*` after X11b's `Object.assign(FT_HOOKS.routing,` line; wraps ftr2Build/Step/Paint; punch needle (.ftp25), Loop the loudest 8 bars
  (MAP.d.ms, ref cue); command ref.loopLoud; FT_HOOKS.reference.punch/loopLoudest. Test taskFT_F25c.py.
- F3b (v0.682): `FTF3B`, `ftF3b*` after F25c's `Object.assign(FT_HOOKS.reference,` line; FT_SHAPES gets {k:'s',c:'s'}; wraps ftcApply (c==='s') and fts4Draw (shape 's'); middle point, c .5 / -.5. Test taskFT_F3b.py.
- F32c (v0.688): `FTF32C`, `ftF32c*` after F3b's `Object.assign(FT_HOOKS.curveShapes,` line; wraps importFiles (.dawproject opens new, other files first), document drop listener; FT_HOOKS.dawproject.drop/isFile. Test taskFT_F32c.py. F32d (v0.692): `FTF32D`, `ftF32dPath` after F32c's hook line; wraps pfOpenPath, openProjectBlob; desktop main.js/pf-files.js/package.json (Mac Alternate, no Windows assoc). Test taskFT_F32d.py.
- F23n (v0.695): `FTF23N`, `ftF23n*` after F32d's `Object.assign(FT_HOOKS.dawproject,{openPath:` line; wraps niSmpInst (slices -> 128 npz zones, drum 'smp' pads get f). Test taskFT_F23n.py; engine check ftF23n_engine_check.py (albus).
- F32e (v0.700): `FTF32E`, `ftF32e*` after F23n's `FT_HOOKS.slicer.nb=` line; hook lines in ftF32Build (o.song/o.ext) and ftF32Import (FT32B.ext); fortuan/vca.json. Test taskFT_F32e.py. F32f (v0.706): `FTF32F`, `ftF32f*` after F32e's `Object.assign(FT_HOOKS.dawproject,{report:...vca:` line; FT32.pts hook in ftF32Build's points, hold read in ftF32Import, PM in FT32B.ext; fortuan/curves.json. Test taskFT_F32f.py. F32g (v0.714): `FTF32G`, `ftF32g*` after F32f's `Object.assign(FT_HOOKS.dawproject,{report:...curves:` line; FT32.sends/sendId hooks in chan, send PM in ftF32Import's sendQ; fortuan/lanes.json (i:, c:). Test taskFT_F32g.py.
- F32h (v0.719): `FTF32H`, `ftF32h*` after F32g's `Object.assign(FT_HOOKS.dawproject,{report:...lanes:` line; pid passed to o.ext, F32e folds o.song; fortuan/macros.json (panels, links by param id, lanes, baked). Test taskFT_F32h.py. F32i (v0.727): `FTF32I`, `ftF32i*` after F32h's `Object.assign(FT_HOOKS.dawproject,{report:...macros:` line; no hook lines (wraps ftF32Build, FT32B.ext, reports); fortuan/mods.json (routes by param id, i:/c:/x: by Track id, side src 'T:<id>'). Test taskFT_F32i.py (holds modTick still for the compare). F32j (v0.748): `FTF32J`, `ftF32j*` after F32i's hook line; hook lines FT32.scenes in ftF32Build (Scenes after Arrangement), FT32B.scenes in ftF32Import (after markers); fortuan/scenes.json (fa by Track id, q). Test taskFT_F32j.py.
## Next
- 6 Dec 06:30: gate v0.755 failures of taskFT_F32j/F22b not reproducible (pass on v0.755 and main, one core too); if the next gate repeats them, read the run's log tail.
- Lane I's list is used up (all cards built or forbidden); F3 S-curve done. Next: ask the scheduling chat for cards (log it once); meanwhile only small follow-ups. Never F35, F40, F36, Push, extensions. Dropped and Finder-opened .dawproject done (F32c, F32d). Macro panels done (F32h); modulators done (F32i); launcher scenes done (F32j).
## Rules (with lane I's in ft-next.md)
- Lint: `NODE_PATH=tools/release-gate/.deps/node_modules node tools/release-gate/lint.js index.html`. Smoke: `python3 tools/release-gate/gate.py --here --quick --skip-ui --only c --scen none,keyboard --ref <desktop/app-version.json version>` (about 3 min; run with a long timeout).
- Tests reuse taskFT_F25a.py's head (boot; run from tools/ui-tests). Light screenshots: emulate_media light + `UI.tmFollow=true;tmApply('blueprint')`. - .421 round trip in tests: `pfPack(curP())` then `unpackProject(new File([blob],'x.421')).project`.
- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
