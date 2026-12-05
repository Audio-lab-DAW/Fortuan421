# Lane O, task PF (H37, project file v2 `.421`): cheat sheet

Spec: docs/project-file-v2-spec.md (the "Opus review" section at its top wins). Research: docs/research-project-file.md.
Edit scripts: tools/engine-lab/pf/ (re-runnable, asserted anchors; run p0_edit.py to p5_edit.py in order). Tests: tools/ui-tests/taskPF_*.py, tools/engine-lab/pf/p1_*.js, `# for: task H37`.
Prefix `pf` / `PF_`. Lane O's UV and MD work is finished: do not touch it.
Smoke here: `cd desktop && node scripts/sync-app.js` first, Electron 45.4.1 + playwright via npm in a scratch folder, ELECTRON and NODE_PATH set;
lint needs `npm i --prefix tools/release-gate/.deps acorn@8.14.0`. UI tests: run with a long timeout (each 3 to 8 min); close finished browser contexts.

## Defaults until the user answers spec section 19 (keep easy to switch)
1 pictures inside the file + app fallback first, Quick Look / Windows DLL last (P7); 2 autosave = journal only, "also save the file every 10 min" off;
3 WavPack float only if a small BSD WASM fits, else f32z; 4 backups: last 3 in "<song> backups" next to the song, `UI.pfBakApp` for the app folder;
5 samples "smart".

## Done (blocks `/* pf-pN begin/end */` from pN_page.js)
- Review (3 Dec, 15 changes in the spec). P0 v0.545 container, desktop opens by path. P1 v0.547 .421 save/open, safe save, backups, associations.
- P2 v0.550 FLAC + f32z in a worker pool, stored peaks (no WavPack; lazy open waits for lanes K/A to read through pfBuf).
- P3 v0.553 journal in IndexedDB 'fortuan-journal', recovery sheet, Save a copy, Open a backup, UI.pfAsFile off, UI.pfBakApp.
- P4 v0.556 history/index.json, PF_HOOKS.forkOnPush, objFromFile, pruning; spec Opus review 18.
- P5a v0.558 (p5_page.js, p5_edit.py; doors in p1_page.js: pfPreviewPack after mimetype, pfInfoJson, pfCoverPack, pfCoverUnpack, pfNoRaw, J.pfRep;
  openProjectBlob calls pfRepairOpened). S.info, Song info sheet (#pfInfo), cover (PF_COV, idb 'audio' 'pfcov:<sha>'), pfDrawIcon/pfDrawWide
  (PNG tEXt 'Fortuan'), pfPreviewOf(src), Check file (pfCheckFile), repair sheet (#pfRep: backups + journal, Replace with a file), UI.pfPics.
  Test taskPF_P5.py 22/22 (PF_REP.delay=0 and PF_REP.pick are test hooks).

- P5b v0.561 (p5b_page.js, p5b_edit.py: also refreshes the p1/p3/p4 blocks from their .js; the older pN_edit.py are not re-runnable on today's file).
  S.pfSrc[bufId] {n,size,mt,fp,sr,ch,len,abs,lib,emb}; UI.pfSamples smart|embed|link; pfWantLink, pfLinkRows, pfLinksOpen (pfUnpack), stand-in E.pfMissing,
  #pfLinks sheet, pfCollectAll; desktop pf-files.js link-stat/read/locate/search/ask + pf-links.json; hooks importFiles->pfSrcNote, ftsbFile wrapped.
  Test taskPF_P5b.py 20/20 (PF_LK.pick/dir/delay hooks), p5b_links_node.js. Run UI tests one or two at a time (4 at once crash or slow).
- P6 v0.563 (p6_page.js, p6_edit.py: block + .421 texts; main.js File menu, Open Recent, addRecentDocument in openFileInApp). wsFill wrapped (pfWsRows: key, cover).
  Tests taskPF_P6.py 6/6, p6_electron_open.js (2 GB sparse .421 by path, second start, menu).
- P7 v0.565 (p7_page.js, p7_edit.py refreshes p1): desktop/native/pf-thumb (pf_zip.h, mac/*.swift, win/pf_thumb.cpp), scripts/build-mac-thumb.sh,
  afterPack adds appex/DLL when built, build/installer.nsh, desktop/pf-thumb.js (Finder icon fallback, <song>.png), UI.pfFicon/pfPngNext;
  pf-files.js + pf-thumb.js now in build.files (were missing). Tests taskPF_P7.py 10/10 + p7_thumb_node.js 20/20; workflow pf-thumb.yml (Mac, Windows).
- P8 v0.567 (p8_page.js, p8_edit.py refreshes p0): PF_HOOKS zipWriter/zipReader/zipPath/xml/audioOf/encodeAudio/decodeAudio/addAudio/packStems/
  songInfo/coverOf/quantize; pfNameLoose for other apps' ZIPs. Test taskPF_P8.py 27/27.
## Next
- project file v2 complete (logged 3 Dec). Lane O has nothing left: only fix a regression of mine if one is logged.

## Anchors
packProject, unpackProject, writeProject, openProjectFile, openProjectBlob, autosaveOne (index.html ~10040-10330); audiolabHost (~10990);
desktop/main.js findAudiolabArg, openFileInApp (~370), pfFiles.setup (~628).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
