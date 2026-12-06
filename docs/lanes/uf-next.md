# Lane U, task UP: the polish pass (the user 4 Dec 14:47 "yes speed up"): cheat sheet
Prefix `up` (functions `up<n>...`; `upd*` names belong to task UPD). Earlier UF1 to UF8 and H31 steps 1 to 6 are complete: keep them.
Each run: next area, screenshots at 2194x1139 at 1.75x dark + Light (light: `lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')`),
fix in a block, release. Block: tools/feature-lab/up/up<n>_block.js, `python3 tools/feature-lab/up/up_edit.py <n> [index.html] [version]`
(goes after task UF8's block / the last UP block, re-runnable, bumps VERSION). Contrast + cut-off finder: tools/feature-lab/up/up_contrast.js
(page.evaluate(js, 'selectors') -> rows under AA or clipped). Test tools/ui-tests/taskUP_<n>.py ('# for: task UP').
Lint: `npm install --prefix tools/release-gate/.deps acorn@8.14.0` first. Smoke (electron needs `node node_modules/electron/install.js`): electron@45.4.1 in a scratch dir, `cd desktop && node scripts/sync-app.js`, NODE_PATH=<scratch>/node_modules:/opt/npm-tools/node_modules ELECTRON=.../dist/electron xvfb-run ... smoke_electron.js --secs 20 --scen none,keyboard (over 2 min: background).
Areas: 1 transport+top bar, Settings mark, Performance; 2 headers/arrangement/clips; 3 mixer; 4 devices; 5 piano roll, Sing to notes, launcher,
takes, spectral; 6 Settings tabs; 7 About, start screen, update window, notifications, dialogs, menus, palette; 8 mastering, export, racks.

## Checked
- 1 v0.634 (UP1): clock sub-line cut by 5 px, dsBeat 4.4:1, bell count 4.0:1, MIXER 3.1:1 in Light, compact tempo cut to "14" at 1280 wide,  Performance: Copy report 3.2:1, red numbers 2.3:1 and link 4.2:1 in Light. All CSS in #upCss1. Test taskUP_1.py. No AudioLab text, focus rings ok.
- 2 v0.638 (UP2): Light clip names 1.3:1 (dsClipName light tint, now upClipInk), empty-lane hint #55555f 2.3:1 in dark (upHint: TH.hint or LOOK.tm.mut), group fold arrow on yellow, cut names get a tooltip. Headers 46 to 160 px ok. up2_edit.py. Test taskUP_2.py.
- 3 v0.641 (UP3): Master strip 8 px short of the right edge (strips showed past it), instrument names cut mid-letter (flex box: no ellipsis), Sends 4.3:1, fader scale 3.5:1, white names on grey/yellow slots 4.4:1, "10 in" 4.1:1. CSS #upCss3. Test taskUP_3.py. Light: mixer stays dark (left).
- 4 v0.647 (UP4): all FXDEF effects + all PRESETS instruments swept (ex: sweep script = taskUP_4.py cases). Bass mono cut, blue seg .on 4.2:1 (#fxin --blu1 #326cd4), drum pad notes 3.4:1, Sampler Loop 2.8:1, One-shot wrapped. CSS #upCss4. Devices stay dark in Light (fine).
- 5 v0.651 (UP5): clip launcher scene names cut (arrow span got flex:1, now 14 px), columns 96 px fixed (now share free width up to 132),
  clip second line cut / 4.3:1 on red. CSS #upCss5 + up5Cols after ftF8Paint (lane I2 code untouched). PR, Sing to notes, spectral clean.
- 6 v0.659 (UP6): 13 tabs + Assistant settings: navh heads, Project/Export chosen row (dark ink on orange), .seg/.zsseg .on blue deeper,
  sck em, .ml small, ctlpg h4, st19n, wsdr (lane Q's body.lite colours hit the dark sheet), navVer (tm ink); outSel/ifdIn/st8Lufs cut, About row,
  Quick routes labels, AS Touch ID box. CSS #upCss6. Test taskUP_6.py. Theme cards' tiny 'Kick' previews ignored (drawings).
- 7 v0.667 (UP7): start screen name cut (date under numbers), hints 4.1:1, "4 : 2 : 1" per header ink (up7WsInk, class up7dk),
  update window 4:2:1 in Light, menu kbd chips/chevrons, .ovkh hint, palette names cut (680 px, sentence kbd shrinks). CSS #upCss7. Test taskUP_7.py.
- 8 v0.672 (UP8): export preset row wrapped Delete, 7 px under format cards, export pill (#exTop) over the status line and ruler,
  Mastering page number heads misaligned (lane I2), rack chain names cut without tooltip (up8RkTip). CSS #upCss8. Test taskUP_8.py.
- R2 area 1 v0.679 (UP9): "(task FT-F37)" in the Performance screen head (wrap of ftF37Costs), gate fix: .pmoff slider .45 -> .82 (#upCss9), taskUP_7 screenshot timeout 120 s. lfMv ticks faint until hover: by design. R2 area 2 v0.686 (UP10): Light header pan/knob read-outs #cfd3db on cream (1.3:1) now follow uvink like the name (#upCss10). Test taskUP_10.py. bHcz 'Controls' fades by proximity (live fix lfCtlFade): by design.
- R2 area 3 v0.689 (UP11): master .fhrow unstyled until fhOpen (stacked 26 px buttons) now a wrapping 18 px row; .mxlu LUFS/Peak numbers shrank under units (140 px in 124). #upCss11, taskUP_11.py. Cable labels 7.5 px (live fix) left.
- R2 area 4 v0.696 (UP12): all 90 devices swept; knob names ran together in the 8-col .emk grid (10.5 px, 1 px gap, fixed panel), Growl cols, fader names (.vb width auto +4 px), cut preset names get a tooltip (up12PreTip). #upCss12, taskUP_12.py.
- R2 area 5 v0.699 (UP13): PR lane picker (#prLane) covered the velocity lane's right end, now in the PR tool bar (wrap of prLanePos); Light: take/automation lane
  headers (.lhd) 3.5:1 now white, header lanes button .lnb.on 1.3:1 now a dark chip. #upCss13, taskUP_13.py. Launcher, Sing to notes, spectral clean.
- R2 area 6 v0.704 (UP14): Glass rows (.glr, 3 cells in the 4-col .pmr grid) overlapped labels, #layVizDock cut, Light: .hczM mini header kept #hdrin's navy ink on #17181d (Settings preview + Track controls window), hczEd chosen preset 3.2:1. #upCss14, taskUP_14.py.
- R2 area 7 v0.711 (UP15): bell list cut messages at 90 chars (wrap of ovnLog fills OVN.log text), times 2.8:1 / read rows 1.7:1 (lfSeen), #ib cut descriptions no tooltip (pointerover title), #ib chosen count, #mset .seg .on blue. #upCss15, taskUP_15.py. Clip menu, New project, keys sheet clean.
- R2 area 8 v0.718 (UP16): rack chain Pan chip on the centre tick (now right end), .ftrk-kn rows 2 px apart (now 7), Light .ftrk button.on 3.8:1 (white). #upCss16, taskUP_16.py. Mastering/export clean.
- R3 area 1 v0.755 (UP17): Performance Frames "7 of ? fps" before the rate is measured (also in the report), now "7 fps" (wrap of ufpFill/ufpReportText). Test taskUP_17.py. Bottom lfMv option row (.lfwb op .3) faint until hover: live fix, by design; #phFlag 0:00 in the top bar is the playhead time flag. R3 area 2 v0.778 (UP18): return track name hidden by the RETURN ::before badge (dropped), cut names: full-name tooltip (upNmTip), focus below the rows scrolled #hdrclip 1324 px off the lanes (upHdrScroll -> V.y). taskUP_18.py. Focused bottom row can sit under the device dock (hdrclip runs under it). R3 area 3 v0.799 (UP19): master .mxmon Mono/L<->R cut (equal flex, 0 padding), .mxout names cut at 52 of 62 px, .cl2 legend 4.45:1. #upCss19, taskUP_19.py. Send value hides the knob below ~35 % (by design, z-index); per-strip pictures blank headless (no audio).
- R3 area 4 (API, 6 Dec, no app change): contrast and cut-off sweep of all 55 effects and 38 instruments (dark): nothing real. Finder hits are by design: dimmed off EQ bands, hidden pad M (opacity 0 until hover), disabled Move in, dropdown arrows 3.3:1 (symbols). R3 area 5 quick check (piano roll, headers, Light): clean; Light header hits are finder background artifacts (fixed in UP10). Script idea: sweep loop in docs of this entry = taskUP_12 CASES over Object.keys(FXDEF)/PRESETS + up_contrast.js on '#fxin'.
## Left / for other lanes
- Light: top bar (#ptabs) stays dark, transport and ruler cream (lane S: --gtr2 not themed).
- Idle redraws: arrangement fine; rAF loops lfMvTick, s1Loop, loop, frame run at 60 fps while idle (early returns?): check in their areas.
- Light: bottom strip under the transport and the mixer stay dark (K/S); take lanes a dark band (ltTkDraw, J); spectral map blue/brown on cream (I2).
- The Assistant panel's glass shows clip names through its text (task AS / GL engine).
- Export file name default 'Fortuan Pro mix' (not 4:2:1; ':' is not file-safe): ask the user. Lane F: some palette commands put a sentence in their key field (ovKeyTx). Lane A: group lane hint runs across summary bars. Lane E: Auto Filter corner read-out doubled, Limiter ceiling label under its dot.
## Next: round 3 area 6 (Settings tabs). Check the gate's newest 'task RG' entry for taskUP_* first. Names: task RN (CLAUDE.md, desktop/rn-rename.js) are final.
