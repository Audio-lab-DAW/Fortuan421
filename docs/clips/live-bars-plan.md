# Live: one playhead over a chosen number of bars (plan, Ilja 16 Dec 2026)

Planning only, nothing built. Follows `docs/clips/clip-view-plan.md` (task CLV), the loop dock (task ODK) and Clip only play (task CVP).

## 0. Ilja's answers (16 Dec 2026, 04:55 Brussels) — these win over the recommendations below

- Snap: as recommended (follows Snap, starts at 1 bar, finer allowed). Lengths: 1-64 plus ×2 / ÷2. Odd lengths: decided 05:01, see 3.3.
- Length change while playing: at the end of the pass. Longer page: new bars empty, "Double page" copies.
- Every clip plays from its own start. A clip longer than the page is cut at the end, the rest stays faded. Repeat tabs stop at the page end.
- A clip looping by itself: **not now**, maybe later (Option C).
- **Several pages: yes.** How Push switches pages: decided 05:01, the top button row (see 3.3).
- Play plays the view you are in. The loop dock shows the current page. Recording: MIDI adds to the clip each pass, audio keeps one take per pass. Music moves with Copy to Live (+ Place in song / Record to song as planned).
- **The CPU-saving "Live mode" is renamed "Latency"**, with a hover tooltip that says it is for live playing and lists what it turns off (task for a Sonnet thread; it is an app change, not part of this doc).
- Title: build as planned; Ilja changes it if he does not like it.
- Pad 2 bars, clip 1 bar: the clip repeats inside the pad. A tap turns on the track's last selected / last played clip. **Live opens on the pads.** Push session mode becomes the step view in Live.
- **Playing pads ramp up:** a pad that is on rises slowly from the Settings pad brightness to full while the playhead passes through it (not a jump), and you can see how many clips / loops are inside one pad (see 3.1).

### 3.1 Pads that show what is inside them (Ilja 04:55)
- **In the app:** a pad that holds several loops is drawn split into that many slices (thin dark seams; 2 loops = 2 halves, 4 = quarters); a pad half full shows only the filled part lit. While the playhead passes, the slice it is in ramps brighter and each next slice starts its own small ramp, so 2 loops in a pad read as two rising steps. Different clips in one pad keep their own clip colours per slice.
- **On Push 1:** one pad has one colour, so the count shows in time: the pad steps up in brightness once per loop inside it (2 loops = 2 steps, 4 = 4 steps, capped by the palette's brightness steps). The LCD's top line can show the selected pad as "2×" when it holds repeats.
- **Cost:** only the playing column changes, drawn inside the shared rAF behind a 30/s rate gate (Live mode cap applies), one small rectangle per track row; nothing when stopped. Push: at most one write per brightness step per lit pad (≤ 4 per pad per step), through the pad cache.

### 3.2 Switching pages on Push (open, proposals for Ilja)
1. **Scene buttons** (the 8 buttons right of the pads) = pages A-H; the current page lit, the next one blinking-free outlined (lit dim) until the switch at the end of the pass. My pick: simplest and where Push users expect scenes.
2. **Shift + top row**: hold Shift, the top pad row becomes 8 page pads.
3. **Page ◀ ▶ arrows** (Octave or Page buttons) step to the previous/next page at the pass end.

## 1. The system, restated

Ilja's words (16 Dec, 04:43 Brussels): the playhead in the clip view goes left to right; at the top you pick 1, 2, 4, 8, 16 or more bars and that is how it loops; clips of any length sit wherever you put them inside those bars (an 8 bar loop on one track, a 1 bar loop below it repeated with the repeat tabs, or a 1 bar clip on bar 1, nothing on bar 2, again on bar 3); it plays exactly those bars, not clips looping by themselves like Ableton. The view should say **Live** at the top in big, subtle grey letters.

Short spec:

1. **The view.** "Live" replaces today's Clips-only view (the loop dock stretched over the arrangement area, task CVD). Same track rows as the arrangement, same clip drawing, its own ruler starting at bar 1. A big grey **Live** title sits at the top.
2. **The page.** What you see is one *page*: a short timeline of N bars that belongs to the Live view, not to the song. N is picked at the top: 1, 2, 4, 8, 16, 32, 64, or a typed number (any whole number of bars, also odd ones like 3 or 6).
3. **One playhead.** Play sends one playhead from the page's bar 1 to its end, then back to bar 1, forever. Every track follows that one playhead. No clip loops by itself.
4. **Clips are placed, not launched.** You drag clips onto any track at any bar. A clip plays when the playhead crosses it, from its own start (a clip placed at bar 3 starts its content at bar 3, every pass). Empty bars are silent.
5. **Repeat tabs.** The existing corner-notch repeats (task CRP, `c.rg`) work the same as in the song: pull the top-right notch to repeat a 1 bar clip across bars 1-4. Repeats stop at the page end.
6. **The page end.** Anything past bar N does not play. A longer clip is cut at the page end (the cut part is drawn faded beyond the end line, so nothing is lost when you make the page longer again).
7. **The song stays separate.** The arrangement is never changed by the Live view. Copying between them is explicit: "Copy to Live" from a song range, and "Place in song" / "Record to song" from Live.
8. **Several pages (stage 3).** A page is like a scene that is a little arrangement: Page A (8 bars), Page B (4 bars)... Switching pages happens at the end of the current pass (or at the next bar, per setting), so the music never jumps.

In one line: **Live is a looping mini arrangement of N bars, one per page, with one playhead.**

## 2. How other DAWs do it (what we can learn)

| DAW | What it does | Lesson for Live |
|---|---|---|
| Ableton Live 12 | Session view: every clip loops on its own length, scenes launch rows. Arrangement: one loop brace over the whole song. Nothing in between. | Ilja's idea fills exactly this gap: arrangement-style placement, session-style separateness. |
| Bitwig Studio 5/6 | Clip launcher like Ableton (clips loop alone); arranger loop like Ableton. Clips can be dragged between both. | Keep drag between views; Bitwig's "continue" phase rule is not needed because one playhead owns the phase. |
| FL Studio | Patterns are placed on the Playlist; select bars on the Playlist and it loops just those bars. Performance mode turns playlist zones into launch areas. | Closest to Ilja's feel: "place patterns anywhere, loop a bar range". Fortuan's page is that loop range, but stored apart from the song. |
| Studio One 6/7 | Scratch Pads: a second timeline next to the song for trying ideas; Arranger sections can loop and be moved; Studio One 7 added a clip launcher. | A page is a Scratch Pad that loops. Copying a whole page into the song at a bar is the expected move. |
| Logic Pro Live Loops | Grid of cells, each loops alone, scenes in columns; cells can be dragged to the tracks area. | Shows the Ableton model; not the one Ilja wants. Good idea to borrow: a "record the performance into the song" button. |
| Maschine | Patterns live in Scenes/Sections; a section has a length and patterns inside it repeat to fill it. The Ideas view switches scenes at the end of the section. | Page switch at the end of the pass is how Maschine and MPC keep switching musical. |
| Akai MPC | A Sequence has a bar length (1-999); events sit anywhere in it; the whole sequence loops; Song mode chains sequences. Next Sequence switches at the end. | The MPC Sequence is the nearest match to a page: one length, one playhead, events anywhere. Its length change rule: takes effect at the loop end. |
| Reason | Pattern-based devices switch patterns at the bar; the sequencer has a loop range. | Same "switch on the boundary" rule. |
| Cubase | Arranger track: chain sections, loop a section, jump at the section end. | Option to jump "at end of page" vs "now, keep position". |
| Elektron boxes | Pattern length per pattern, plus per-track lengths (polymeter). | Per-track own loop length is a possible later option (Option C), not the core. |

Research was kept short (weekly usage is high): this table comes from the DAWs' own manuals and common knowledge of them; the NI Maschine arranger manual (native-instruments.com, "Working with the Arranger") was checked online.

## 3. Design options

### Option A: one page
One N-bar page in the Live view, nothing else. Data `S.live = {bars, tracks:{trackId:[clips]}}`; clips are ordinary clip objects positioned from 0.
- Playback: the track's clip list is swapped for the page's clips (421Thalamus `clips` command, already used by the launcher, no reload) and the loop range is set to 0..N bars. The song's clips and loop are restored when leaving.
- Cost: no new per-frame work. The page is drawn by the existing arrangement drawing on clip change only; the playhead is one more line in the shared playhead pass (`arrPH`). Engine cost the same as playing an N-bar song loop.
- Gap: no way to change sections while performing.

### Option B: pages (recommended)
Option A plus several pages, each with its own length. A thin page strip at the top (A, B, C... with their bar counts) next to the length picker; Push 1 / Launchpad session pads pick pages. Switching waits for the end of the pass (default) or the next bar.
- Pages replace scenes for the Live view. The old Ableton-style grid (`UI.clvGrid`) and `S.ses` stay for the loop dock and controllers until the loop dock moves onto pages (question 11).
- Cost: as A, plus a strip redrawn only when a page changes. Page switch = one `clips` swap at the boundary, scheduled ahead (the 0.15 s look-ahead) so 421Thalamus swaps it on the exact frame.

### Option C: pages + free loops per clip
Option B plus a per-clip switch "Loop by itself" (an Ableton-style clip inside the page that keeps looping on its own length, for polymeter like 3 bars over 4).
- Cost: per free clip a phase in the scheduler; tiny. UI cost: a second rule to explain.
- Recommended later, only if Ilja asks; it is the opposite of the main idea.

**Recommendation: B, built in stages so that stage 1 is A** (see Option D for the look).

### Option D: step pads (Ilja's 16 Dec 04:45 addition, recommended as the main look)
Every track row in Live is shown as **8 pads from left to right**, like a step sequencer on the Push. The pads always span the whole page, so one pad = N/8 bars: 1 bar = half a beat per pad, 2 bars = 1 beat, 4 bars = half a bar, 8 bars = 1 bar, 16 bars = 2 bars, 32 = 4, 64 = 8.
- **Lights.** Pads with music under them light in the track's (clip's) colour at the pad brightness from Settings; empty pads are dark. The column under the playhead goes to full brightness and moves one pad at a time left to right, so you see what is on, what is off and where you are.
- **The timeline is the truth.** Pads are a view of the page's clips, not a second data store. Pad on = a copy of the track's current clip placed at that step (a repeat in the `c.rg` chain if it touches its neighbour); pad off = that step removed (the clip split if needed). Undo works as for any clip edit.
- **Pressing a pad:** tap = on/off. Hold a pad and tap another on the same row (or drag along the row) = one clip from the first to the last pad. A clip longer than one pad lights all its pads with joined edges (the first one a little brighter, like a note head); a clip shorter than a pad lights the pad and shows a small fill mark of how much of the step it covers.
- **Which clip a pad turns on:** the track's last selected / last played clip; if none, the track's first song clip; if none, an empty MIDI clip of one step.
- **Detail view.** The pads sit over the normal Live timeline (clips at real lengths, drawn faint under the pads) so fine placement still works; a toggle switches Pads / Timeline.
- **Push 1 / Launchpad.** In Live, session mode shows the same thing: 8 columns = 8 steps, 8 rows = 8 tracks (the orange session box moves over tracks with the arrows), track colour dim = on, full = playing column, off = dark. Pressing a hardware pad = the same tap as in the app. The 8 scene buttons on the right pick pages A-H (stage 3). Push 1 has only a few brightness steps per colour, so dim and full use its palette's dim/bright pair.
- **Cost.** The app pads are one canvas; on each step change only the two columns that changed (leaving and entering) are redrawn, at most 8 times per pass, inside the shared rAF; no DOM lamps and no light-engine relight per step. Push/Launchpad: one MIDI write per pad that changes (at most 16 per step for 8 rows), through the existing pad cache that skips unchanged pads. Nothing runs when stopped.

**Recommendation now: B + D.** Pages for sections, the 8-pad step look as the main way to see and switch music on/off, the timeline underneath for fine work.


### The name
- View: **Live** (Ilja's pick), drawn as the big title. The two toggles in the Tracks row (`#clvTg`, task VTG) become **Live** | **Arrangement**.
- Clash: "Live mode" already names the CPU-saving setting (task LVM, grey LIVE button on the transport, `UI.lvm`, `body.lvmL`). Recommended: rename that setting to **Boost** (button "BOOST", panel "Boost: CPU saving"), and offer a Settings switch "Turn on Boost in Live" (off by default). Other ideas: Saver, Lean, Stage power.
- Pages: "Page A, B..." (other ideas: Part, Section, Loop).

### The title
"Live" in the top-left of the track area under the Live ruler, about 56 px tall, bold, letter-spaced, the theme's text colour at about 8 % opacity (dark and light themes), behind the clips, no clicks. Drawn once into the Live view's background canvas (no new layer, no CSS filter or shadow), so it costs nothing per frame. It slides with nothing; it is redrawn only on resize/theme change. Off in Lightest? Not needed (it is free), but `UI.lvbT=false` hides it.

### 3.3 Decided 16 Dec 05:01 Brussels: Push page row and odd lengths
- **Pages on Push 1 = the top button row** (the 8 small half-pads right under the display, the highest row). Button 1-8 = page A-H; the display's bottom line shows the letter above each button (only pages that exist; an empty slot shows "+" to make a new page). Current page lit full, the queued page lit dim until the switch at the end of the pass, empty slots off. The second button row and the scene buttons keep their current jobs. Replaces the proposals in 3.2.
- **Lengths:** the picker shows 1, 2, 4, 8, 16, 32 (the usual ones), with 3 and 6 as smaller extra buttons; ×2 / ÷2 walk 3 → 6 → 12 → 24 and 1 → 2 → 4 ... 64. Typed lengths are not offered (keeps the pads clean).
- **How odd lengths sit on the 8 pads:** one pad = the smallest power-of-two step (1/2, 1, 2, 4... bars) that fits the page into 8 pads or fewer; the pads left over at the right are dark and do nothing. So 3 bars = 6 pads of half a bar, 6 bars = 6 pads of 1 bar, 12 bars = 6 pads of 2 bars, 24 bars = 6 pads of 4 bars. Powers of two still fill all 8 pads exactly as before.

## 4. Staged build plan

Each stage its own PR, headless test, off switch `UI.lvbX=false`, `cpu_rules_check.py` passes, merged at once.

| Stage | What | Model |
|---|---|---|
| 1 | Page data `S.live`, Live view on the CVD framework, length picker (1/2/4/8/16/32/64/typed, ×2 and ÷2), play = one playhead looping 0..N, track clip swap in web engine **and** 421Thalamus, title, save/load, undo. | **Opus** (timing + engine) |
| 2 | Editing: drag clips in (from the browser, the song, the shelf), snap, repeat tabs stop at the page end, cut-at-end drawing, length change rules while playing. | Sonnet |
| 2b | Step pads (Option D): 8 pads per track row, playing column lit, tap / hold-drag editing, pad brightness from Settings. | Sonnet |
| 2c | Push 1 / Launchpad mirror of the step pads (box = 8 tracks x 8 steps, dim/full colours, one write per changed pad). | **Opus** (hardware timing) |
| 3 | Pages: page strip, switch at pass end / next bar / now-keep-position, Push 1 + Launchpad pads pick pages, keyboard. | **Opus** (boundary timing) |
| 4 | Recording into the page: MIDI overdub per pass, audio takes per pass, count-in, Record to song. | **Opus** |
| 5 | Between views: Copy to Live from a song range, Place page in song at a bar, loop dock moves onto pages (if Ilja agrees). | Sonnet |
| 6 | Names: CPU setting renamed, toggles say Live, docs/help text. | Sonnet |

Stages 1-2 give Ilja the whole idea to try; stage 3 makes it a performance tool.

## 5. Questions for Ilja (my recommended answer after each)

1. **Do clips snap to whole bars?** Recommended: they follow the top Snap menu, which starts at 1 bar in Live; finer snap (1/4, 1/16) is allowed when you pick it.
2. **What can the length be?** Recommended: 1, 2, 4, 8, 16, 32, 64 on buttons, any whole number of bars by typing (3, 6, 12...), plus ×2 / ÷2. No half bars.
3. **Changing the length while playing: when does it take effect?** Recommended: at the end of the current pass (like MPC), with a small "next: 16" mark on the picker. If the playhead is already past the new end when you shorten, it wraps at the next bar.
4. **Making the page longer: what fills the new bars?** Recommended: empty (silent). A right-click "Double page" copies the content into the new half, like Ableton's Duplicate loop.
5. **Does every clip play from its own start where it sits?** Recommended: yes, always; a clip at bar 3 starts its content at bar 3 on every pass. Slip editing (moving the content inside the clip) still works.
6. **A clip longer than the page?** Recommended: it is cut at the page end, the rest drawn faded past the end line, kept for when the page grows. Not shortened for real.
7. **Repeat tabs past the page end?** Recommended: repeats stop at the end; pulling past it does nothing.
8. **Should a clip be able to loop by itself (Ableton style) inside the page?** Recommended: not now (Option C later if you want polymeter).
9. **Several pages (A, B, C) like scenes, or just one?** Recommended: several pages, each with its own length; switch at the end of the pass by default, or at the next bar / right away keeping the position (setting).
10. **What plays when you press Play?** Recommended: the view you are in decides. In Live the page plays (tracks with nothing in the page are silent); in Arrangement the song plays. Switching views while playing keeps playing what was playing until you press Stop.
11. **The loop dock left of the song start: keep it, or make it show the current page?** Recommended: make it show the current page, small, on the same one start line you picked on 13 Dec; one model instead of two.
12. **Recording into the page?** Recommended: MIDI = overdub each pass into one clip (Overdub off = replace); audio = one take per pass, last one shown, earlier ones in the take list.
13. **Moving music between Live and the song?** Recommended: right-click "Copy to Live" on a song range; "Place page in song" at a bar; "Record to song" records the performance (page switches included).
14. **Name clash: the CPU-saving "Live mode" button.** Recommended: rename it to "Boost"; the view is "Live".
15. **The title.** Recommended: big bold "Live", about 56 px, theme text colour at 8 %, top-left under the Live ruler, behind the clips.
16. **Lengths that are not 8-friendly (3, 6, 12 bars) with 8 pads?** Recommended: 8 pads only for powers of two (1-64); other lengths show one pad per bar and scroll in groups of 8, like Push step pages.
17. **A pad is 2 bars wide and the clip is 1 bar: does it repeat inside the pad?** Recommended: yes, the clip repeats to fill the pad (repeat tabs made for you); a longer clip spans several pads.
18. **Which clip does a tap turn on?** Recommended: the track's last selected or last played clip; none = an empty MIDI clip of one step.
19. **Pads or timeline as the default look in Live?** Recommended: pads on top with the timeline faint underneath; one toggle switches to the plain timeline.
20. **Push: in Live, does session mode always become this step view?** Recommended: yes while Live is open; the old clip grid comes back in Arrangement.
21. **The playing column: whole column lit, or only pads that are on?** Recommended: only pads that are on go to full brightness; empty pads in that column get a faint white so you still see the position.
