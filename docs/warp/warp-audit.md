# Warp audit (15 Dec 2026, v1.566)

Ilja, 15 Dec: "sometimes when you warp, there are multiple warp lines over each other, so you have to right-click to remove them like 5 times", "when you press quantize ... you have multiple warp markers over each other", "when you choose a different mode, like beats or complex ... the WAV file changes", right-click Warp does not always start, Find hits should be live. "Analyze the whole warp system and see what's going wrong."

Analysis only: no app code was changed. Every finding below was reproduced headless with `tools/edits/wau/wau_repro.py` (prints what happens, asserts nothing; `python3 tools/edits/wau/wau_repro.py index.html [test name]`). Line numbers are `index.html` at v1.566.

## Short answer

The warp system has no rule that says "two markers may not sit on the same spot". Five different pieces of code each push a marker up against its neighbour and leave it 0.001 to 0.002 beat away (a fraction of a pixel). Quantize is the worst: it puts a marker on every hit it can find and sends each one to the nearest grid line, so all hits of one beat end up on one line. That is the pile of lines, and it also destroys audio (the sound between piled markers is squeezed into nothing). The other reports come from four more root causes: each warp mode is a different renderer and two of them are not faithful, every edit re-renders the whole clip with no cancelling, right-clicks get lost, and the menu's switch turns warp on without opening the view.

## What Ilja reported, and why it happens

| Report | Reproduced | Root cause |
|---|---|---|
| Several warp lines on top of each other, up to 5 right-clicks to clear | Yes: 4 markers on every beat after Quantize 1/4, 3 after 1/8; 4 right-clicks to clear one line | R1 |
| Quantize "doesn't do it correctly" | Yes: 63 markers made although Find hits showed 13; 5.4 s of an 8 s loop squeezed away | R1, R2 |
| Piles also "sometimes when you warp" (no Quantize) | Yes: 5 short drags on the wave made 4 markers in 2 piles; a marker dragged onto its neighbour stays 0.001 beat next to it | R1 |
| A marker (yellow line) does not react | Yes: the lower marker of a pile cannot move right at all; long clips answer after many seconds | R1, R4 |
| Another mode changes the WAV | Yes: the picture differs 24 to 63 % between modes; Smooth moves hits about 9 ms and doubles two; Complex comes out 2.4 dB louder at the peak | R3 |
| Right-click Warp does not start at once | Yes: a click on the switch at the right of the Warp row turns warp on and leaves the view closed; a right-click that slips 5 px is read as a drag | R5, R6 |
| Find hits should be live | Partly there: the slider changes the shown hits at once, but only Find hits uses it; Quantize and Beats ignore it | R2 |

## Root causes

### R1. Nothing keeps markers apart (the piles)

A marker is `{s, b}` in `c.warp.pts` (source seconds, clip beats). The only rule anywhere is "b must grow", enforced by nudging 0.001 or 0.002 beat. At the warp view's zoom that is under half a pixel, so the markers draw as one line. Places that make piles:

1. `warpQuantize` (line 5958). `nb = round(b/grid)*grid` for every marker, then `if(P[i].b<=P[i-1].b+.002)P[i].b=P[i-1].b+.002`. Every hit that rounds to the same grid line lands on it. Test A: 63 hits, Quantize 1/4 gives 16 lines with 4 markers each; 1/8 gives 3 each; 1/16 none (one hit per line in the test loop).
2. The marker drag (line 9936): `clamp(snap, P[i-1].b+.001, P[i+1].b-.001)`. Drag a marker onto or past its neighbour and it parks 0.001 beat away. Test B: markers at 3 and 3.5, first one dragged to 4, ends at 3.499.
3. `wrpGrab` (line 5920) with snap on. Every press-drag on the wave makes a new marker under the pointer, then the drag snaps it to the grid. Two grabs between the same two grid lines snap to the same line. Test C: 5 short drags inside one beat with snap 1/4 gave markers at 6, 6.001, 7, 7.001.
4. `wzGroup` and `wzSlMove` (moving several markers, sliding a piece): same 0.001 clamp.
5. `warpTransients` (line 5954), `wzAddHits`, `wzAddAt`, `wgDerive` (linked clips): same 0.001 nudge.

Why a pile then feels broken:

- `warpMarkerAt` (line 5932) returns the first marker within 6 px, always the lowest one of a pile. Its right neighbour is 0.001 beat away, so it cannot move right at all (test B: drag right, nothing moves). To the user the line "does not react".
- The right-click remove (line 9859) deletes one marker per click, so a pile of 4 needs 4 clicks.
- The audio between piled markers is squeezed into 0.002 beat. Test A, Quantize 1/4: 5.4 s of the 8 s loop sits inside piles, so those hits are cut away (Beats) or smeared (Complex).

### R2. Quantize does not use the hits you see

- `warpQuantize` calls `warpTransients` when the clip has no marker with `hit` set. That puts a marker on every hit the detector found, not on the hits Find hits shows. Test G: sensitivity 20 % shows 13 of 63 hits and "Make markers on all" makes 13, but Quantize makes 63.
- One hand-made marker (double-click on the top rail has no `hit` flag) is enough to trigger that.
- Every marker moves to the nearest line however far away it is, hand-made ones too. There is no "only if closer than" window.
- `warpTransients` runs the detector a second time on the page (`audioOnsets`) instead of using the worker's result in `WRPON`; the two lists can differ in what they skip (30 ms against 4 ms).
- Beats mode cuts at every detected hit (`wrpBeats` gets the full list from the worker, line 5875), so the slider does not change what Beats does either.

### R3. Each mode is a different renderer; two are not faithful

All modes render the whole clip once in the warp worker and the clip draws that render, so the picture changes with the mode. Part of that is right (Beats really does play each piece at its own speed), part is a defect:

| Mode | Warp on, nothing moved (difference to the source) | Hits against their markers (32 hits quantized) | Peak (source 0.786) |
|---|---|---|---|
| Re-Pitch | identical (-120 dB) | 3 ms median, 4 ms worst | 0.786 |
| Complex | -53 dB, no shift | 2 ms median, 16 ms worst | 1.041 |
| Complex High | not measured | 3 ms median, 16 ms worst | 0.899 |
| Beats | -22 dB, no shift | 3 ms median, 3 ms worst | 0.786 |
| Smooth | +3 dB (a different wave), 5 ms late | 9 ms median, 18 ms worst, 2 hits doubled | 0.786 |

(About 3 ms of every figure is the detector's own bias.)

- Smooth (`warpRender`, line 5823): the read position `anaPos` is only ever added up (`anaPos += H*rate`); it is never set back onto a marker, and the search may move each grain 256 samples. So the timing drifts between markers and the wave is different even when nothing was moved. This is the mode where "the WAV sits in a different place" is literally true.
- Beats (`wrpBeats`): at each cut the old piece fades out over 4 ms while the new one fades in over 0.8 ms. The two do not add up to 1, so there is a small bump at every hit even at original speed.
- Complex (`wseCx`): no level guard. The test loop came out 2.4 dB over its source peak and above full scale (1.041).
- Auto and Quantize change the mode by themselves (`wseAuto`, and `warpQuantize` sets Beats when no mode was picked), so the wave can change without the user touching Mode.
- While a marker is dragged the picture is a straight stretch of the source (`wzPrev`); on release it is replaced by the real render, which in Beats and Smooth looks different. That jump is visible each time.

### R4. Every edit renders the whole clip, and nothing is cancelled

- `warpRun` posts the full source to the worker for each new marker state (`warpKey` holds every marker). `WARPQ.jobs` only stops the same key being queued twice. The one worker runs every queued job to the end, in order.
- Test I, a 3-minute stereo clip: 5 marker edits 0.4 s apart ran 5 full renders. The last edit was heard after 21 s in Complex and 2.8 s in Beats (cloud CPU; a Mac is faster but the shape is the same). Until then the clip plays and shows the previous render.
- Opening: `wzEnter` asks for the hits of every audio clip within 16 beats before the first render of the opened clip can start, all in the same worker queue. With 7 long clips nearby the first render came after 5.2 s.

### R5. Right-clicks get lost (arrangement code, line 9858 to 9941)

- A right press starts a range drag (`RS`). If the pointer moves 5 px before release it counts as a drag: no menu, no marker removed. Test F: a right-click with a 6 px slip removed nothing.
- After such a drag every right-click is ignored for 450 ms (`RSEND`). Test F: the clean second click 0.2 s later also did nothing; 1 s later it worked.
- Together with R1 this is where "like 5 times" comes from.

### R6. The Warp row in the clip menu has two targets

`smhWarpItem` (wrapped at line 70413): a click on the row opens the warp view, a click on the switch at its right end only turns warp on and keeps the menu open (test J). After that the clip shows grey marker lines in the normal view, where only the bottom 14 px of the clip grab markers. This matches "right-click Warp does not start, the lines do not react".

## Other things found on the way

- With a left-click tool other than the pointer, a click on the clip in the warp view runs that tool. Test H: Scissors cut the clip in two inside the warp view. `lgtAct`'s listener (line 48819) runs before the warp view's.
- Open the view on an unwarped clip and close it without touching anything: `wzPark` sees "warp was off, now on", stores a draft and shows "Warp not applied".
- Leaving without Apply puts every edit back. That was Ilja's pick on 13 Dec, but together with slow renders it can read as "my warp is gone".
- `warpReset` (clear all markers of a clip) exists but is not on the bar; Ilja asked for a "clear all warps" button there.
- "Make markers on all" lives inside the Find hits panel, which is inside the row that only shows on hover.

## Fixes, ranked

1. **One rule for markers (fixes R1 everywhere).** A single `wrpNorm(c)` that every edit path calls before `changed()`: sort, then merge markers closer than a minimum (proposed: 10 ms of song time, and never under 3 px on screen while in the view). On merge keep the one the user is holding, else the one with `hit`, else the first. Run it once on project load too, so existing piles vanish. Replace the five 0.001 nudges with it.
2. **Quantize rewritten (R1, R2).** Work from the hits shown by Find hits (the slider), from `WRPON`, never a second detection. For each grid line take one hit (the strongest inside a window of half a grid step); only that hit gets a marker and moves. Hits without a line get no marker, so the audio between follows smoothly. Hand-made markers stay where they are. Add strength (exists) and say in the toast how many hits moved.
3. **Dragging onto a neighbour.** Stop at the minimum distance and show it; if released inside it, merge (rule 1). `warpMarkerAt` picks the nearest marker, not the first. Right-click on a line removes every marker within 3 px.
4. **Grab (`wrpGrab`).** Before making a marker, look for one within 8 px and take that. After the snap, if it lands on an existing marker, cancel the new one.
5. **Renders: newest wins (R4).** Per clip at most one job running and one waiting; a new edit replaces the waiting one. Stale results are dropped. Hits of other clips are asked for after the opened clip's first render, not before.
6. **Right-click in the warp view (R5).** While the view is open a right press on a marker removes it at once (no drag test), and the 450 ms block does not apply to marker lines.
7. **Menu (R6).** The whole Warp row opens the view; the switch moves into the view's bar (A/B is already there) or becomes its own row "Warp on/off".
8. **Modes (R3).** Smooth: set the read position back onto each marker (two-line change, removes the drift). Beats: equal fades at the cuts and use the slider's hits. Complex: one gain so the render never passes the source peak. Tell the user in the bar when Auto or Quantize picked the mode. Keep the drag picture until the real render is back, then cross-fade.
9. **Small ones.** In the warp view only pointer and Warp tool act on the clip. No draft when nothing was edited. "Clear all" and "Make markers on all" as plain buttons on the bar; the hit lines stay visible while the slider moves (they already follow it).
10. **Later, bigger.** Render only the pieces between changed markers instead of the whole clip (Beats is already piece by piece; Complex needs overlap). This is what makes long clips feel instant.

## Proposed design for the fix thread

- **Order:** 1, 2, 3, 4 first (one PR: they share `wrpNorm` and end the piles). Then 5 and 6 (reaction). Then 7 and 9 (menu and bar). Then 8 (sound), each mode with a before/after number from test D and E. 10 only after Ilja has tried the rest.
- **Where:** lane A owns `warpQuantize`, `wrpGrab`, the drag and `warpMarkerAt`; fix them there (they are plain bugs), not by wrappers. View-only parts go in the WZ block (`tools/edits/wz/`), look in WQ, linked clips in WG (`wgDerive` must call `wrpNorm` too).
- **Data:** no format change. `wrpNorm` on load cleans old projects. Marker keeps `hit`; add nothing.
- **Tests:** turn tests A, B, C, F, G, H, J of `wau_repro.py` into a gate test (`tools/ui-tests/taskWAU.py`): after any Quantize, drag or grab no two markers are closer than the minimum; Quantize at 20 % makes at most 13 markers; one right-click clears a line; Scissors does nothing in the view; the Warp row opens the view.
- **Research to do first (Ableton):** how Ableton quantizes audio (which transients get markers, what happens to the ones between), its transient sensitivity and "Preserve" setting in Beats, pseudo markers on hover, what Shift-drag and double-click do, and which settings Fortuan still lacks (Ilja asked for this list).

## Fixed (task WFX, 15 Dec 2026)

| Stage | PR | Version | What |
|---|---|---|---|
| 1 | 790 | 1.569 | One gap rule (`wrpNorm`, 10 ms / 4 px), Quantize from the shown hits, one marker per grid line, drag/grab stop at the gap, one right-click clears a line |
| 2 | 791 | 1.570 | One render per clip in the worker (newest wins), neighbours' hits after the open clip, right press removes a marker at once, Warp row switch opens the view, other tools leave the warped clip alone, untouched close says nothing |
| 3 | 792 | 1.571 | Bar: Markers on hits, Find hits shows its sensitivity live |
| 4 | 793 | 1.572 | Smooth anchored on the map (sample-exact with nothing moved), Beats equal crossfades, Complex limited at the source peak |
| 5 | 794 | 1.573 | Ableton settings below |

Gate test: `tools/ui-tests/taskWFX.py`. Edit scripts: `tools/edits/wfx/wfx1..5_edit.py` (run in order). Off switch for all of it: `UI.wfxX=false`.

## Ableton settings: what Fortuan has, what was added, what is left

Source: [Live 12 manual, chapter 9](https://www.ableton.com/en/live-manual/12/audio-clips-tempo-and-warping).

| Ableton | Fortuan before | Now |
|---|---|---|
| Warp modes Beats, Tones, Texture, Re-Pitch, Complex, Complex Pro | Beats, Smooth (WSOLA, close to Tones), Re-Pitch, Complex Light/Normal/High, Auto | **Texture** added (overlapping grains, no alignment search) |
| Beats: Preserve (transients or a grid division) | cut at every detected hit | **Preserve: Hits** (the hits Find hits shows) **/ 1/16 / 1/8 / 1/4** |
| Beats: Transient Loop Mode (Off, Forward, Back-and-Forth) | Forward only | **Off / Forward / Back and forth** |
| Beats: Transient Envelope 0-100 | none | **100 / 75 / 50 / 25 / 0** |
| Tones: Grain Size | fixed 23 ms | **Grain size 12 / 23 / 46 / 93 ms** on Smooth |
| Texture: Grain Size, Fluctuation | none | **Grain size 20-250 ms, Flux 0-100 %** |
| Quantize: grid incl. triplets, Amount % | 1/4-1/32, 50 % on two items | **1/8 and 1/16 triplets, strength 25/50/75/100 % (kept)** |
| Transients shown, pseudo markers on hover, double-click to make | hits rail, double-click, sensitivity slider | unchanged (already there) |
| Shift-drag moves the audio under a marker | yes | unchanged |
| Insert warp markers on the transients in a selection (Cmd+I) | Markers on hits (all), picked hits | unchanged |
| Complex Pro: Formants, Envelope | Complex High; formants in the Audio Clip device's Transpose | not added (only matter with transposing) |
| Warp From Here / Straight / Set 1.1.1 Here / Warp as x-bar loop | Warp to beats (auto), warp from a tempo | left for later: these set the tempo map of a clip from one marker |
| Tempo Leader / Follower | no | left for later (changes the song tempo from a clip) |
| Save default warp markers with the sample | no | left for later |
