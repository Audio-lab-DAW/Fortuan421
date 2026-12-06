# NB (native engine 421Brain) cheat sheet — at most 40 lines
Owns native/ (also native/instruments/ since lane J finished) and native/engine/core/dev_md.h with its 'task MD native' blocks. Keeps
packaging, bridge, build for everyone; reviews other lanes' native changes when ci_local.sh breaks. index.html: only marked NB blocks
(source native/bridge/page-nb.js; NOT nb_page_insert.py: patch index.html's NB lines directly, before "end of task NB's block").

## Done (details in docs/backlog-log.md 'task NB' and docs/native-mac-build.md)
- Runs 7-47: bridge, packaging, params, automation, bounce, record R1-R8, live notes, meters, VST3 (RL1 fixed in 0.21), H20, bend/mod,
  clip fades, H25 updater, H26 two buffers, H29 nudge, Acid v2, Psy Bass v2, H31 b, H30 Echo Tape, workgroup, RL2, RL3, build machine
  (Mac mini runner), rename ready, every effect (50 of 50, 0.44), lane J's instruments (33 of 33), 421Brain step 1 (visible name); 0.45-0.48 sends, Clouds, EQ dynamic/linear.
- N0 (0.50, v0.585): exactly the chosen output: AK's block (akNbDev, akNbOut) matches and follows; block 'task NB N0' wraps them:
  strict open, nbOutSure, missing = plays nowhere + one sentence, Mac default only when chosen. Check nb_output_check (12). P1F (0.51): bend/mod/pressure to VST3 (host/ctl_params.h).
- N1 parts 2+3 (0.52, v0.592): in-app panel (plug_ui_mac.mm ALPlugPanel, plug/plug_frame.h, editor open inapp / frame / app), shell nbPageToScreen + follow (desktop/native-engine.js), page block 'task NB N1 parts 2 and 3' (nbPfShow, NBF);
  task VF (0.59, 5 Dec): one unit, page px (nbVfPut/nbVfClamp, tab inside, nbVfBack), 'size' + resizable; vf_frame_check.js. Scopes (0.63, v0.701, UF3's 'NB needs'): meter line "ts" (256 frames per sounding track, 20/s), page nbMIn/nbMTD (NBM.ts); nb_meters_check 26. native-app-81 = first Windows installer.
- N2 (v0.602, block 'task NB N2', nbN2*; choices A-E logged). N1 part 1 (0.49): plug_keys.h. N2 rest (0.53, 4 Dec): FT-F17 Multi Shaper 'ftms' + FT-F19 Step FX 'ftsf' (core/dev_ftseq.h; fx_check 13 new lines). No tag for v0.592/v0.602 requests; native-app-68 = N2 rest (0.53). Build retry: ci_retry.sh, publish_from_run. 
## Next (the user's new direction, 3 Dec 22:51: fully native, Electron only the UI); N0 done 4 Dec, await his Zoom test
0a. native-app-94 = QS2 G3 (0.75); PW 5 asked 0.76 (6 Dec 02:39 UTC). 6 Dec 03:58: wt_tables.h shared by wtab+quasar, nb_quasar_check in ci_local (37). 0.79: Instrument::drRead -> meter line "di":{trackId:[n,v..]} (Quasar: voices, peak; nb_instdr_check). 0.81: display reports up to 64 numbers (DR_MAX, caps drMax). 0.84 (6 Dec 06:00 UTC): device second outputs (Processor::auxOutL/R, scene inputs {"from","dev":fx id}, caps devOut2; alauxcheck/nb_aux_check) for Hawking's hout: BH2 writes it, lane K/BH4 route it. GEM lane uses the Mac mini runner (gem-lane.yml, gem-check.yml): native builds queue behind it; logged for the scheduling chat. 6 Dec 02:50: hidden checks on macOS (main.js AL_HIDDEN: env AL_HIDDEN/AL_TEST_APPDATA/selfcheck or unpackaged+remote-debugging; Mac job sets AL_HIDDEN=1, pkills its own processes). Next build request carries it. fx_check: python3 tools/native-lab/fx_check.py build/albus (rerun once on a timesRealTime flake). Windows check: tools/native-lab/win_mingw_check.sh. Visible text: 421Thalamus. 0.92: devlatency (relatency on a device latency knob, nb_devlat_check).
0. Each run: git ls-remote --tags origin 'native-app-*'; no new tag and the last request (native/app-build-request.txt) > 60 min old:
   ci_local.sh --app, then the retry rules (3 retries per version, then one line for the scheduling chat).
1. N1 part 4 (after the user's test of 0.52): page overlays over a frame hide its panel, overlapping panels raise with their
   frame, resizable plug-ins (corner grip), Spaces/full screen checks; then drop the old floating window.
2. N2 rest: no worklets in the page once 421Brain runs: now lane PW's (PW 1 v0.702, PW 2b next); NB only answers its 'NB needs'.
3. N3 Windows (docs/native-windows-build.md W1-W8, all 4 Dec): W1 core clang-cl, alengine+aldoc (plat_win.*); W2 wasapi.cpp
   (alengine_null = null device for checks); W3 exclusive via setHog. gh api cannot read runs from here: if a log
   line reports the 'windows' job failing, fix that first. Local check: apt mingw-w64 + rustup target x86_64-pc-windows-gnu
   (no wine; mingw: -D_USE_MATH_DEFINES -DNOMINMAX -include common/win_mathfix.h). W4 part 1 (4 Dec): VST3 host on Windows
   (host/proc_win.*, windows job 'W4' steps, for information). W4 part 2 (4 Dec): plug_ui_win.cpp (windows, panels, keys by scan
   code plugKeyFromWinScan; shell dipToScreenPoint). W6 part 1 (4 Dec): shell runs alengine.exe on win32, Native Test NSIS
   (make_native_test_pkg.js b.win/b.nsis), native-ci windows job builds it (artifact native-windows-installer). W6 part 2 (4 Dec):
   win_app_check.sh (silent install, self-check, uninstall); native-app.yml 'windows' job + release asset. W7 (4 Dec): manifest 'win'
   (native_manifest.js --win), native-update.js isWin/forPlat/winScript (silent installer after quit). W8 (4 Dec): 'Test on Windows' list
   in docs/native-windows-build.md. W9 (v0.655): page switch Exclusive (WASAPI / hog mode), block 'task NB W9'. W5 ASIO waits for his yes.
4. Then: new effects from lanes ('NB needs'), fixes from the user's Mac tests (RL1 first), builds. FT-F8b launch done (0.56, v0.662: 'clips' cmd,
   BusGraph::swapClips, block 'task NB launch' nbLTry; nb_launch_check). FT-F32b done (v0.665, page: block 'task NB dawproject' nbDp*,
   .vstpreset -> ALV3; CLAP not hosted). Tempo done (0.58, v0.675: 'tmap', nbTmTable, ThreadTempo, tempoHere; nb_tempo_check). NP 15 did Reference A/B (FT-F25c) in 421Brain. Slice pads done (0.64, 5 Dec: drumkit 'smp' pads, setPadSample, nb_slicepad_check). Next: CLAP host if asked. Costs 0.54;
   defaults 0.55 (core/fx_defaults.h from make_fx_defaults.js: re-run when lanes add knobs; nb_defaults_check). NOT Quick Look.
## Anchors
- Devices: engine/core/devices.cpp, core/device.h. Keys: mix/scene_load.h keyNames. Plug-in windows: engine/plug/plug_ui* (mac, win). Lint: node tools/release-gate/lint.js.
- Checks: tools/native-lab/ci_local.sh --app (46 checks + packaged app 3/3; background, several minutes), fx_check.py, alengine selftest (lane V also bumps alengine: take the next number). Smoke: node tools/release-gate/smoke_electron.js (scenario none).
- Push: audio-lab-beta URL if refused; Windows configure: win_cmake.sh al_win_cmake (builds 79/80 failed there; 5 Dec); repo renamed: gh api refused, git works; gh api refused (ls-remote works). Lint deps: npm i --prefix tools/release-gate/.deps acorn@8.14.0. ci_local retries nb_twobuf/nb_live once (timing, said out loud). Task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded. 6 Dec: build 11 = native-app-99 (numpy fix). build 12 = native-app-100; 10:15 UTC BH2 E4 requested build 13 (alengine 0.91, carries AS3 0.88, NP 25 0.89); as3_acen_check in ci_local (43). native-app-101 = build 13 (BH2 E4); native-app-102 = build 14 (QS2 T4); build 15 (AS3 R2, 0.95) requested 12:22 UTC; native-app-103 = build 15; build 16 = QS2 T5 (0.99, carries 0.96-0.98) 14:04 UTC = native-app-104. nb_record_check in RETRY_TIMING (6 Dec). Open: N1 part 4 waits for his test; W5 ASIO and CLAP wait for his yes.
- Start-up output (6 Dec 16:37): DONE alengine 1.03 / v0.803: engine waits for a missing chosen output (250 ms for 10 s, then device changes; nbPendWorker, ev chosen-output waiting/open/missing), name match on a changed uid (nbDeviceByName: exact or label extras, never a part); page block 'task NB 1.03' (nb102*: name from enumerateDevices, UI.nbOutName). Check nb_startout_check (46).
