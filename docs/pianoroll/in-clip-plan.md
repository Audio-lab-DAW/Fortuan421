# Piano roll inside the clip: plan (task PIC)

Plan only, nothing built. Written 16 Dec 2026 against index.html at 79,473 lines (main 385de8d).
Ilja, 16 Dec 00:49: double-clicking a MIDI clip opens the full piano roll right inside the clip, zoomed like warp; tools, grid, Quantize/Feel and the rest float around the clip; the piano keys sit on the left with the same note names (A6, G6, D5 ...); a button goes to the piano roll window and the window has a button back; the app remembers which one was used last.
Ilja, 16 Dec 00:52-00:53: the mode stays open while moving around (grab/drag the arrangement, scroll, zoom, click empty space). Only the X button or Escape leaves it. The same rule is being asked for the warp view. Clicking another MIDI clip while in the mode switches editing to that clip, like warp.

Design pictures: `docs/pianoroll/in-clip-designs.png` (A, B, C side by side; also in the project files under `pianoroll-in-clip/`).
New prefix: `pic` / `PIC` (free). Off switch: `UI.picX=false` (double-click opens the window as today).

## 1. How the piano roll is built today (code map)

| Part | Where (index.html) | Notes |
|---|---|---|
| State | `const PR={open,tid,cid,x,ppb,y,rh,tool,snap,root,scale,chord,ghost,ghostOff,len,vel}` (line ~4905) | One global. `PR.x` is a clip-internal beat (`c.off` based), `PR.ppb` px per beat, `PR.y`/`PR.rh` pitch scroll and row height. 593 uses. |
| DOM | `<section id="pr">` (~4318): `.prbar` (title, `#prTools`, `#prFx`, `#prSnapL`, `#prScaleL`, `#prChordL`, `#prGhost`, `.prwin` with `#prFull`/`#prClose`) and `.cv > canvas#prc` | Window modes by class: docked (none), `float`, `full`; `prMode(m)` (~10669), `UI.prMode`. |
| Open / close | `openPR(t,c)` (~10451), `closePR()` (~10458), `prClip()` (~10447) | openPR fits `PR.ppb` after a 230 ms timeout. Callers: arrangement dblclick on a MIDI clip (~9982), clip menu "Open in piano roll" (~7798), "Add MIDI clip here", command `pianoroll` (~41239), FT sequencer, Generate. |
| Geometry | consts `KEYW=56, PRUL=20` and `let VELH` (~4721); `py(p)`, `bAt(x)`, `pAt(y)`, `clampPR`, `zoomPR` | Everything reads the global canvas `prc` and these constants: 30 functions use `prc`, 32 `KEYW`, 16 `PRUL`, 18 `VELH`. |
| Drawing | `drawPR()` (~10465): full repaint of `prc` with `fit(prc)`; helpers `dsP1Begin/Keys/Labels/Root/Ruler` (lane A design), `dsP2Vel`, `prvVel/prvVelSel/prvWave*` (velocity views, wave ghost), `pqzView` (quantize ghost), `pnfBands`, `prtSliceDraw`, `ccDraw` | Wrapped 3 times (LT playhead ~33126, ~45286, ~45357). Called from the main frame (~47061) whenever the global `dirty` is set, so every arrangement change also repaints the piano roll and vice versa. |
| Input | `prc` listeners: contextmenu/pointerdown/move/up/wheel (~10515-10578), gestures (~10689), hover (~29541, ~39263), velocity double-click reset (~71903) | Tools via `setPRTool` (`PR.tool`, buttons are direct children of `#prTools`). Keys: `prKeys(e,mod)` when `PR.open&&focusArea==='pr'` (~41140). |
| Panels | Feel/Quantize window `#feelP` (`feelOpen/feelDraw` ~13274, quantize settings `PQZ`, docs: quantize-window), velocity view menu bottom-left (`#prvSel`, `#prvHideB`, `#prvWvB`), ghost menu, tool menus (task PRT) | Top bar grouping by task PTB: `PTB.G` groups tools / grid / time / notes / make / view, `ptbSync()` moves the existing elements into `.ptbG` holders, ids and handlers untouched. |
| Window fitting | `prAll()` -> `prHeadSync, prDockFit, prClampW, prCmpSync` (~20547-20595) | All assume docked / float / full. |
| Playhead | `ltPrPh()` (~33121, task LT) draws the piano roll playhead | |

**Reuse vs refactor.** Almost all of the piano roll (tools, notes, quantize, feel, ghosts, velocity views, scale highlighting, key labels, shortcuts, undo) works on `PR` + `prc` + the three constants and does not care where `#pr` sits on screen. So the cheapest and safest way to get "the full piano roll, literally inside the clip" is **not** a second renderer: it is a **third host mode for the same `#pr` element**, `prMode('clip')`, where `#pr` is placed exactly over the zoomed clip and its top bar groups are moved into floating panels (the same trick `ptbSync` already uses). One engine, two hosts, zero copies of the tools.

What must change (small, all behind `UI.picX`):
1. `prMode('clip')` + CSS `#pr.clip` (no frame, transparent bar, canvas sized to the clip box).
2. Guards so `prDockFit/prClampW/prCmpSync/prHeadSync` skip clip mode.
3. Time sync: in clip mode `PR.ppb = V.ppb` and `PR.x` follows `V.x` so notes line up with the arrangement grid and the other tracks (`PR.x = c.off + (V.x - c.start) + (left_of_grid - X0)/V.ppb`). One function `picSync()` called from a `clampV` wrapper (the same place WZ hooks).
4. Split the redraw flag: a `prDirty` that repaints only `prc`, so note edits stop repainting the arrangement and the map (today `dirty=true` repaints all three). This also speeds up the window mode.
5. `PRUL` stays (the 20 px piano roll ruler doubles as the clip's title strip). `KEYW` stays 56.

What is NOT refactored: drawPR's helpers, tools, quantize, feel, ghosts, velocity views. A full "render into any canvas" refactor (passing a host object through 45 functions and 3 wrappers owned by lanes A, LT and PRV) is possible later, but it is the risky part and gives nothing Ilja can see.

## 2. The in-clip mode

### Design directions (pictures in `in-clip-designs.png`)

| | A. Clip window (recommended) | B. Focus stage | C. Lens |
|---|---|---|---|
| Look | The clip's track grows tall (most of the visible height), the clip fits the width; keys inside the clip's left edge, velocity lane along the clip's bottom; one floating bar just above the clip with all groups as icons (Tools, Snap/Scale/Chord, Quantize/Feel, X; Window button separate, see section 6). Other tracks stay at normal height above and below. | Other tracks fold to thin coloured lines (with tiny note marks) so the clip takes almost the full arrangement; tools as a vertical rail left of the keys, a small bar on top. Most room to edit. | The old warp magnifier: clip zoomed in the middle, song squeezed left and right; small pill panels on the clip corners that open on hover (like the quiet warp view). Most song context. |
| Feels like | Editing in place, the song around it still readable | A piano roll window that grew out of the clip | A magnifying glass over the song |
| Cost while editing | Same as the window today (one canvas). Arrangement repaints only on scroll/zoom. | Cheapest: fewer rows to draw. | Highest: two cached side pictures, rebuilt after each scroll or edit elsewhere (measured for warp: ~1 ms each, plus glide snapshots on enter/leave). |
| Cost idle | 0 (no loop, no timer) | 0 | 0 |
| Risk | Low (reuses WZ's taller track `wzTall`/`lgzTh`) | Medium (new folded-track drawing in lane A) | Medium-high (magnifier code is off by default since WZN; sides must hide behind the keys) |

**Recommendation: A**, with an option later to fold the other tracks (B) by a button on the bar. Since 15 Dec the warp view no longer zooms (task WZN), so "zoom like warp" now means: the track grows, the view scrolls so the clip is in view. For MIDI, A additionally fits the clip to the width (notes need horizontal room) and restores the zoom on leave.

### Behaviour (for A)

- **Enter:** double-click a MIDI clip (arrangement handler ~9982 routes to `picOpen` when `UI.prHost!=='win'`), clip menu "Edit in the clip", command `pic.open`. Leaves warp view (`wzLeave`) and overview (`ovwLeave`) first; they leave clip mode when they open.
- **Leave:** only the X button on the floating bar or Escape (Ilja 00:52). Grabbing/dragging the arrangement, scrolling, zooming and clicking empty space keep it open. A single click on another MIDI clip (any track) switches editing to that clip without leaving the mode (Ilja 00:53), the same as warp's `wzEnter` switch.
- **Window <-> clip:** a "Window" button on the floating bar closes clip mode and opens the window (`openPR` as today, `UI.prHost='win'`). The window gets a "Back to clip" button in `.prwin` (`UI.prHost='clip'`). Double-click opens whichever host was used last; the window stays the choice until the user presses "Back to clip".
- **Zoom/fit:** on enter, save `{V.x,V.ppb,V.y}` (as `WZ.sv`), set `V.ppb` so the clip fills ~92% of `arrW` (clamped so a 1-bar clip is not absurdly wide), scroll so its start sits a little right of the grid edge (room for the keys). Restore on leave. The user may zoom and scroll freely afterwards; the mode follows.
- **Track height:** `lgzTh` wrapper (as WZ and CPT do) gives the clip's track `max(320, visible height - 2 normal tracks)`; the lane trim handle at the bottom lets Ilja change it, remembered in `UI.picH`. Header sizing via the `lgzHdr` gap that CPT already fixed.
- **Other tracks:** stay visible at normal height. Clicking one of their MIDI clips moves the piano roll there (that track grows, the previous one shrinks back, view keeps its zoom). Clicking an audio clip only selects it.
- **Pitch scroll:** plain wheel over the clip scrolls pitch (`PR.y`); Shift/trackpad sideways scrolls the arrangement (lane O's `zsWheel`, then `picSync`); Cmd/Ctrl or pinch zooms the arrangement around the pointer (`zoomAround`), `PR.rh` unchanged; Alt+wheel zooms the rows.
- **Playhead:** the arrangement's playhead layer (`PHL`, compositor-glided) runs over the clip; the piano roll's own playhead (`ltPrPh`) is off in clip mode, so playing causes no piano roll repaints. Follow scrolling works as in the arrangement.
- **Loop:** like warp (`wzLoop`): while open, the loop is set to the clip and restored on leave; switch `UI.picLoop=false`.
- **Selection / undo:** the piano roll's own note selection; `pushUndo` exactly as the window. No Apply step (unlike warp): edits are live. Undo of the enter/leave is not recorded.
- **Multi-clip MIDI:** first version edits one clip. Other MIDI clips on the same track draw as ghosts inside the zoomed track (existing ghost code, `PR.ghostOff`); click one to switch. Editing several clips at once is a later stage.
- **Shift-click = ghost of another clip (Ilja 00:53):** while editing one clip, Shift-clicking another MIDI clip (any track, above, below or beside) does not switch editing; its notes appear as ghost notes in the piano roll at their real song timing and proportions (same mapping as today's ghost loop in `drawPR` ~10476: song beat = `c2.start + n.s - c2.off`, then into the edited clip's beats). Shift-click it again to remove it. Data: `PR.ghostPick` (Set of clip ids, kept per edited clip while the mode is open). How it fits the existing Ghost button (`PR.ghost`, per-track `PR.ghostOff`): when at least one clip is picked, the ghost shows only the picked clips (calm, exactly what Ilja chose); with nothing picked, the Ghost button works as today (all overlapping instrument tracks). The Ghost menu gets a "Picked clips" section listing them with a Clear row. Picked clips get a thin ghost-coloured outline in the arrangement so it is clear which ones are shown. Same ghost colour/alpha settings (`UI.ghostGrey`, `UI.ghostA`); a picked clip's ghost is drawn into the cached background picture of stage PIC5, so it costs nothing per note drag. Works in the window too (Shift-click in the arrangement while the window is open).
- **Hit testing:** `#pr` sits above `#arr` only over the clip box, so pointer events inside go to `prc` and outside go to the arrangement with no shared code. The arrangement skips drawing that clip's body (a `drawClip` guard like `wqHide`). Keyboard: `focusArea='pr'` while the pointer was last in the clip box, otherwise arrangement keys; Space/undo/transport are global as today. Conflicts to handle: the arrangement's own dblclick on the clip (blocked by the overlay), drags that start outside and end inside (arrangement keeps the capture), the clip edge handles (hidden in clip mode: resize from the clip menu or the bar).
- **Panels:** the floating bar is placed above the clip with WZ's `wzBarPlace` logic (clamped into view); the Quantize/Feel window opens beside the bar; the velocity view / wave ghost menu stays bottom-left inside the clip (Ilja's rule: everything that changes what is visible goes bottom-left). Panels join the light engine via `LSP_HOOKS.room`, no new glass.

## 3. Performance (docs/perf/cpu-rules.md)

- No new loop, timer, canvas or observer: the existing `prc` canvas and the one frame batch. `cpu_rules_check.py` should stay flat (accept only the CSS for `#pr.clip`).
- `#pr` is positioned once per geometry change (enter, resize, track height drag), never per frame. Horizontal scroll and zoom only redraw `prc` (cheap canvas work); `left/top/width/height` changes are avoided during scroll (they rebuild the layer list). Vertical arrangement scroll moves `#pr` with a `transform` on a held animation (the PR 62 trick), or is limited while the mode is open (see question 4).
- `prDirty` split: a note drag repaints only `prc`; the arrangement repaints only when the clip's mini picture must change (on pointer up, through the `CLC` cache).
- Dirty-rect drawing in `drawPR` (stage 5): keys, grid and scale bands into one offscreen picture keyed on `PR.x|ppb|y|rh|scale|w|h`, copied with one `drawImage`; a note drag clips the repaint to the old+new note boxes and their velocity stems.
- Playing: zero piano roll repaints (PHL playhead). Lightest (`body.fxmin`): clip mode works, without glow/ghost extras. Live mode (`body.lvmL`): wave ghost and glow off.
- Measure every stage: `frame_budget.py --ab` (window vs clip, small size), editing a note, scrolling while open, playing while open.

## 4. Build stages (one PR each, with a UI test `tools/ui-tests/taskPIC<N>.py`, `# for: task PIC<N>`)

| Stage | What | Test | Model |
|---|---|---|---|
| PIC1 | Host: `prMode('clip')`, `#pr.clip` CSS, guards in the four fit functions, `prDirty` split, `UI.picX`, `UI.prHost`. Window mode unchanged. | existing pr/ptb/prv tests pass; dirty split counted (`drawArr` not called on a note drag) | Opus |
| PIC2 | Enter/leave: double-click, menu, command; save/restore view, fit, taller track, loop; `picSync` time mapping; arrangement skips the clip body; X/Escape only, drag/scroll/zoom keep it open; leaves warp/overview | notes line up with arrangement grid at 3 zooms; view restored; grab-drag keeps mode | Opus |
| PIC3 | Floating panels: move PTB groups into the floating bar, Window / Back to clip buttons, remember host, Quantize/Feel placement, velocity menu bottom-left, light engine room | screenshots; every top bar button still works in clip mode | Opus (Sonnet for icon/tooltips polish) |
| PIC4 | Input routing + Shift-click ghost picks (`PR.ghostPick`, Ghost menu section, arrangement outline): wheel/pinch rules, keys focus, PHL playhead + ltPrPh off, follow, clip switch by a click on another MIDI clip, ghosts of neighbour clips, edge cases (drag across the border) | scripted wheel/zoom/keys; playing = 0 prc repaints | Opus |
| PIC5 | Perf: offscreen keys/grid picture + dirty-rect note repaint in `drawPR`, Lightest / Live mode, numbers in the PR | `frame_budget.py --ab`, `cpu_rules_check.py` | Fable for the design of the cached layers (touches drawPR helpers of lanes A, LT, PRV), Opus builds |
| PIC6 (later) | Design B "fold the other tracks" button; multi-clip editing | | Opus |

Fable: only PIC5's caching design. Everything else is Opus (the work is careful wiring, not new architecture). Sonnet: icon/tooltip/menu text polish.

## 5. Questions for Ilja (recommended answer first)

1. **Which design?** Recommended: A (clip window), with a later button to fold the other tracks (B).
2. **Zoom on enter:** fit the clip to the width (recommended for MIDI), or keep the current zoom like the warp view now does?
3. **Track height:** fill the visible height minus two normal tracks (recommended), with the height handle remembered; or a fixed height?
4. **Scrolling up/down the arrangement while open:** allow it, the clip moves with the song (recommended), or lock the view on the clip?
5. **Loop the clip while open** like warp does (recommended), or leave the loop alone?
6. **Several MIDI clips:** first version edits one clip (click another to switch, Shift-click to ghost it) (recommended); editing several clips at once later.
7. **When switching to another clip:** keep the current zoom and scroll only if the new clip is out of view (recommended), or fit the new clip to the width again?
8. **Shift-picked ghosts:** show only the picked clips while any are picked (recommended), or show them on top of the normal Ghost tracks?

## 6. Ilja's answers (16 Dec 2026, 02:13 Brussels) - these win over the recommendations above

- Design **A, clip window**.
- On enter the clip **fills the width and the height** (track = visible height minus the tracks around it). After that he can move, zoom in/out, scroll up and down and select other clips freely; the mode stays (X / Escape only).
- The grown track can be **resized** by hand (height handle).
- **Loop the clip** while open, like warp.
- **Switching to another clip re-fits**: the new clip fills the width and the height again (not "keep the zoom").
- **Shift-click ghosts:** show only the Shift-picked clips; several can be picked at once.
- **No Ghost tracks button in the clip piano roll** (the per-track Ghost menu stays in the window piano roll only). In clip mode the ghost comes only from Shift-picked clips.
- The **Window button** sits on its own, apart from the floating tool bar, clearly visible but out of the way (plan: a small separate button at the clip's top-right corner, outside the note area).
