# Task CET: repeat tab + resize hairline (Ilja's picks, 13 Dec 2026, 23:08 Brussels)
Pick pages: round 1 https://claude.ai/artifact/2fVCZTMuLbrbfTwuLba6FL, round 2 https://claude.ai/artifact/EyXftRoTZq4cZFuETfueru (sources in project files clip-edge-handles/).
- Ilja: tab = round 1's small rounded tab with a loop arrow, on the edge but mostly outside, top-aligned, filled like the clip ("one with the clip"); hairline below it resizes (round 2's C); while pulling the tab shows the count and the pointer stays; tab small on thin/narrow clips, medium otherwise, large only when zoomed in very far; repeat and resize must work on each other.
- Source: tools/edits/cet/cet_block.js + cet_edit.py (`python3 tools/edits/cet/cet_edit.py index.html <version>`; block right after task CHL's). Test: `python3 tools/ui-tests/taskCET.py index.html [shot-prefix]` (port 8811).
- Drawing: cetOver runs once per redraw from a drawXfades wrapper (after all clips, so a tab lies over a touching neighbour); only the hovered or dragged chain. chlEdges (CHL/SWV pads) is skipped. Clip picture cache untouched.
- Sizes: CET.sz s/m/l; small if clip h<44 or chain width<70 px, large if V.ppb>=160 and h>=80.
- Hits: arrHit wrapper checks the hovered chain's tab rects first (they stick out), then edge band 9 px: above tab bottom = loopn/loopl (task CRP drag), below = res/resl (single clip, app's own) or cetr/cetl (repeat group).
- Group resize (cetStart/cetLay): crpStart template, count r kept, new repeat length L snapped at the first seam; left side trims the start of every repeat (O grows). One undo step.
- Hover redraw: CET.k = 'clipid|side|rep|res', dirty only when it changes. Off: UI.cetX=false (v1.359 edges).
## Next (not built)
- Tab auto-moving inside when a neighbour touches (round 2 "Auto") was not picked; Ilja chose on-the-edge-mostly-outside.
- Pull of the left tab shows the count on the left; no ghost of the next copy.
