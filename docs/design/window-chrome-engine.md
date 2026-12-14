# Window chrome engine (task WCE): design round 0

Ilja, 14 Dec 2026, 17:31 Brussels: one central window engine so every window's grab handle, X and pin are the same.
Windowless: only a small grab tab, normally top right (top left only with a good reason), noticeably smaller than
today's. Several designs for grips, X, pins, a dynamic tab that appears when the pointer is near, slim headers, and
other ways to move and manage windows. Ilja picks one or a mix. **Nothing in index.html changes in this round.**

Mock page (live, all variants): `tools/design-lab/wce/window-chrome-mock.html`. Test: `tools/design-lab/wce/wce0_check.py`.

## 1. Inventory: what draws window chrome today

| Family | Windows | Grip | X | Pin | Drag code |
|---|---|---|---|---|---|
| `fwin()` plain bar | 22 of the 26 `fwin` windows: Automation editor, Shapes, Audio devices, Bounce, Strip silence, Chord memory, Controllers, Envelopes, Fit to headroom, VCA faders, Send and notes, Phrases, Mix snapshots, Grid, Gain staging, High-pass hints, Level journey, Frequency map, Mono loss, Visualizer, Venom, Wavetable editor, Workshop | whole 36 px `.fwh` bar (title left) | `.fwc` ✕ button | none | `fwin()` (one pointerdown per window, plus three window-level pointermove/up/cancel listeners **per window**) |
| `fwin()` corner tab | Mixer, Devices, Ableton Push | 22 × 14 dot grid (`::before`) in a 34 px tab above the top-right corner | `.fwc` ✕ 26-28 px | Push only: `.p1pPin` (= shrink to the screen) | same, plus per-window CSS overrides (`#mixWin>.fwh`, `#devWin>.fwh`, `#p1pWin>.fwh`, about 40 rules) |
| `fwin()` plug-in window `.pw` | Plug-in windows (`pwOpen`) | 14 px pull tab top centre, title on hover | hidden | none | same |
| Pinned devices `.pinw` | Any device popped out with its pin | 16 × 12 dots + name in `.pinh` | none | `.pinun` (= put back in the panel) | own code |
| Keyboard piano `#kbov` | Keyboard | `.kbgrip` 10 × 16 dots | `.kbc` | `.kbpin` (= see-through glass, no frame) | own code |
| Piano roll float `#pr.float` | Floating piano roll | `.prgrip` 22 × 14 dots in `.prbar` | piano roll's own | none | own code |
| Browser drawer `#ib` | Instrument test piano | `⠿` glyph (`.ibgrip`) | own | none | own code (sheet translate) |
| Spectrum overlay `.spov` | Spectrum overlay | `.sph` bar | own | `.lmpin` (= stays open as glass) | own code |
| Modal sheets | Settings (`#setX`), Update (`.uywx`), dialogs | none (Settings sheet resizes, moves by `RZSEL`) | ✕ or × | none | none / resize only |
| Pop-up panels | Capture (`.c3x`), Clipping map (`.clgx`), Quantize/Feel `#feelP`, about 15 more small × buttons (`tmx`, `lmx`, `vzx`, `dsmx`, `mgx`, `aix`, ...) | none (anchored) | × (U+00D7) | none | none |
| Mixer master | `.mxpin` in the master strip | - | - | = keeps the master in view | - |

Findings:
- **Six different grips** (two dot sizes, ⠿ glyph, pull tab, whole bar, none), **two X glyphs** (✕ and ×) in about 25 classes,
  and **"pin" means four different things** (shrink to screen, see-through glass, own floating window, stay in view).
- `fwin()` adds three `pointermove`/`pointerup`/`pointercancel` listeners on `window` **per window** (26 windows = 78 listeners that run on
  every pointer move in the app, each returning early). The engine needs one.
- `rzScan()` runs every 1.4 s (`setInterval`) to add resize handles to new windows. The engine adds them when the window
  is created and drops the timer.
- Each tab window has its own copy of the tab CSS (Mixer, Devices, Push), with paper/leather texture variants for the Mixer.

## 2. Research (what others do)

- **visionOS**: the window bar is a small pill *under* the window, the close button a dot beside it; resize controls
  appear at the corners when you look there. ([Apple HIG, Windows](https://developer.apple.com/design/human-interface-guidelines/windows.md))
- **iPadOS 26**: tiny traffic lights in the corner grow bigger when touched; the green one, held, opens a menu of window
  placements; resize grabber bottom right. ([AppleInsider](https://forums.appleinsider.com/discussion/240676), [WWDC25 208](https://developer.apple.com/videos/play/wwdc2025/208))
- **Zen browser compact mode**: bars hidden until the pointer reaches the edge; a shortcut keeps them out.
  ([Zen docs](https://docs.zen-browser.app/user-manual/compact-mode)) Vivaldi 7.9 and Brave went the same "chrome disappears" way.
- **Windows 11 snap layouts** (hover maximise: a grid of places) and **macOS tiling** (drag to an edge): ideas for the
  hold-for-grid and edge dock. **niri / PaperWM**: windows as columns on a strip, keyboard first.
  ([niri](https://github.com/YaLTeR/niri), [PaperWM](https://github.com/paperwm/PaperWM))
- **Bitwig**: floating windows with a thin header and pin. ([Bitwig user guide](https://bitwig.com/userguide/latest/anatomy_of_the_bitwig_studio_window))

## 3. Options in the mock (ids as on the page)

- Grips: G1 dots 3 × 2, G2 two lines, G3 pill, G4 braille 2 × 3, G5 ribs, G6 lit seam, G7 dot line, G8 name as grip.
- X: X1 thin cross, X2 cross in a well, X3 dot → X on hover, X4 dash → X, X5 ring, X6 corner cut, X7 hold to close.
- Pin: P1 push pin, P2 thumbtack, P3 lamp, P4 pin in the grip (no button), P5 keep on top, P6 lock.
- Tab place: D1 ear, D2 inside chip, D3 notch, D4 dynamic, D5 dog-ear, D6 spine, D7 pill under, D8 frame only.
- Slim headers: E1 hairline 16 px, E2 name in the border, E3 joined to the toolbar, E4 header on hover, E5 side title.
- Managing: magnetic snap with guides, edge dock (side stubs), roll-up on double-click, hold-for-grid, keyboard
  (Ctrl+` cycle, Esc close, Ctrl+Alt+arrows halves), window list strip, layouts on Ctrl+1-3.

Size: S = 18 px tab, M = 22 px (today 34 px tab / 36 px bar). Hit area never under 18 px.

## 4. Ranking

1. **D4 dynamic tab + G1 dots + X1 thin cross + P4 pin in the grip, size S** (recommended). 0 px most of the time, a seam
   shows where to reach, all three jobs in an 18 × 44 px tab.
2. D3 notch + G6 seam + X2 well + P3 lamp: always visible, one outline with the frame, lit by the light engine.
3. D1 ear at size S: today's layout at half the height.
4. D6 spine for very wide windows (Mixer, Devices).
5. D8 frame only for small pop-up tools (Capture, Quantize).

Managing: 1 snap + guides, 2 keyboard, 3 window list, 4 roll-up, 5 edge dock, 6 layouts, 7 hold-for-grid.

## 5. Engine plan (after Ilja's pick)

Prefix `wce` / `WCE`, hooks `WCE_HOOKS`, switch `UI.wceX=false` restores today's chrome.

- **One registry** `WCE.reg(el,{kind,name,pin,x,onClose,onPin,mini})`. `fwin()` calls it; pinned devices, keyboard,
  piano roll float, spectrum overlay and the pop-up panels are moved onto it one by one (stages below).
- **One template** `wceTab(o)` draws grip · pin · X with the picked G/X/P. Shared CSS, one rule set with `--wce-tb`;
  per-window CSS only for what is really special (Mixer's texture follows the tab via the same class).
- **One set of listeners** on `document`: pointerdown (delegated on `[data-wce]`), pointermove/up only **while a drag
  is running** (added on start, removed on end). Replaces the 78 per-window listeners.
- **Drag cost**: rects of other windows and the viewport read once at drag start; while moving only `translate` is written
  (as today); snap is a lookup in those cached numbers; guides are two fixed 1 px elements moved by `transform`. No
  layout reads during the drag, full screen rate (dragging is never capped, cpu-rules).
- **Dynamic tab**: pure CSS. An invisible halo element above the corner and `:hover` slide the tab in with `transform`
  and `opacity` only. No pointermove handler, no timer, zero idle cost. Touch: first tap on the seam shows the tab.
- **Light**: the tab registers once per kind with `LSP_HOOKS.material('.wceTab','matte')` and the X well / lamp via
  `LSP_HOOKS.relief`; the pin lamp is a light-engine lamp (`lit:'.wceTab .on'`). No new box-shadows (ratchet stays level).
- **Resize handles**: added in `WCE.reg`; `rzScan`'s 1.4 s `setInterval` goes.
- **Pin, one meaning**: "stay open and above the others" (z band above normal windows, not closed by Esc or by opening
  another tool). A window with a mini look (Push screen, see-through keyboard, glass spectrum) gets it as a second
  state: right-click the pin, or double-click the grip (roll-up).
- **Keyboard**: one keydown handler (Ctrl+` cycle, Esc close front unpinned, Ctrl+Alt+arrows halves).
- **Window list**: reads the registry; drawn only when it changes (open/close/front), no loop.
- **Lightest / Live**: `body.fxmin` and `body.lvmL` drop the slide animation (tab simply shows) and guides; behaviour stays.

Stages (one PR each): WCE 1 engine + `fwin` windows (26) · WCE 2 pinned devices, keyboard, piano roll float, spectrum
overlay · WCE 3 pop-up panels (Capture, Clipping map, Quantize, small ×) · WCE 4 management extras Ilja picks.
Every stage: `cpu_rules_check.py` (expect fewer listeners and one interval less), frame_budget A/B while dragging the Mixer.

## 6. Open for Ilja
- Which tab (D), grip (G), X, pin, size S or M; a mix is fine.
- Which managing extras to build.
- Should Esc close the front window? (Today Esc is used by menus and the piano roll.)

---

# Round 0.2 (14 Dec 2026, evening): notch, chip, spine, lit wells, and where the tab fits

Ilja 18:56: keep the **notch**, the **chip** that appears near the corner and the **spine**, one of them per kind of window
(maybe only one in the end); the grip is the **name** (G8), sideways on the spine; the name and the X each sit in a **well**
that belongs to the light engine; a normal pin; pinning sends the tab into a hide mode. 19:04: many windows will still need
the tab **coming out** (Push); inside may get complex; the Mixer could make the channels under the tab less tall; the Push tab
could be lower and carry the top-row information "as a thickness", basically a header; a spine could carry information sideways.
Analyse all windows; research how the designs work and how to build them correctly.

Mock page: `tools/design-lab/wce/window-chrome-mock-2.html` (check: `wce02_check.py`). Real-app measurements and trials:
`wce02_window_probe.py`, `wce02_fit_trial_tools.py`, `wce02_fit_trial.py` (headless, v1.457, 1728 x 1000).

## 7. What is on the page

- Tab = `name well · pin · X well`, 18 px tall (S), 74 to 173 px wide depending on the name (82 px for "Mixer"; today 34 x 104).
- Places: N notch, C chip (CSS hover on a halo), S spine. Wells W1 two wells, W2 one trough, W3 small screen + round well, W4 engraved.
- Pinned H1 tucks inside and returns as a chip, H2 goes flat (no X), H3 lamp only (locked), H4 the window tucks into the screen edge.
- Ideas I1 growing notch, I2 the name is also a menu, I3 wakes up when near, I4 the spine picks its side, I5 one spine for a group of windows.
- Fits F1 to F6 (section 8).

## 8. Does the tab fit inside? Measured

Method: open each `fwin()` window, hide `.fwh`, add the tab at `right:-1px;top:-1px`, list the controls it lands on; for F1 give the
first row (`first flex/block row within 16 px of the top that reaches the right edge`) `padding-right = tab width + 4` and look again.

| Fit | Windows | Result |
|---|---|---|
| **F1** inside, first row makes room | Chord memory, Fit to headroom, Send and notes, VCA faders, Mix snapshots, Shapes, Frequency map, Mono loss, Level journey, Workshop, Grid | clean with the general rule, no per-window work, 36 px of height back each |
| F1, nothing to move | Bounce, Audio devices, Venom | corner already empty |
| F1 + fix | High-pass hints, Gain staging | status text wraps (+23 px): give it `min-width:0;overflow:hidden;text-overflow:ellipsis` |
| F1 + fix | Phrases and DJ check, Wavetable editor | a fixed-width field / the Delete button stay under the tab: first row must become flexible |
| **F2** inside, what is under the tab steps down | Mixer | tab 78 px over the 129 px sticky Master strip (`.mx.master`); `padding-top:19px` on that strip works; its fader gives up 19 px |
| **F3** out, slim header band | Ableton Push, Automation editor | Push: `.p1pTop` (24 px status row) is the band, tab appended as its last flex child, 34 px tab gone. Automation editor: the chips and undo/redo of its `.fwh` are the band's info |
| **F4** out, short tab with one fact | plug-in windows (track), pinned devices (device name) | not run |
| **F5** spine with info | Devices (track name, Back to panel `.fwx`), keyboard piano | Devices works with `padding-right:20px` on `.wrap`; inside the corner fails when the chain is long (a device's title, eye and pin sit there) |
| **F6** out, plain small tab | Grid canvas if F1 is not wanted, plug-in pictures | as today at 18 px |
| Chip | Capture, Quantize, Clipping map | not run |
| to check | Envelopes, Strip silence, Visualizer, Controllers | did not open headless (need a clip / live in Settings) |

Conclusion: inside is the right default (15 of 19 tool windows took it with one rule), outside is right where the inside is a
picture, a canvas or a full control row, and there the tab should earn its room by carrying the window's own top-row info.

## 9. How to build each one correctly

**One element, one template, a fit word per window.** `WCE.reg(el,{name,short,fit:'row'|'step'|'band'|'ear'|'spine'|'chip',info:[nodes],pin,onClose})`.
The tab is always the same flex box; the fit is one class on the window (`wceN`, `wceB`, `wceE`, `wceS`, `wceC`).

- **Published sizes.** The engine writes `--wce-h` (tab height) and `--wce-w` (this window's tab width + 4) on the window once at
  `reg` and when the name changes (the shared `ResizeObserver`, not a new one). All fits are CSS on those two numbers; no code per frame.
- **F1 row.** `.wceRow{padding-inline-end:var(--wce-w);box-sizing:border-box}` on the window's first row. Found automatically at
  `reg` with the rule above, or named by the window (`row:'.cmbTop'`). The row's flexible item needs `min-width:0`; status text gets the ellipsis.
- **F2 step.** The window names what is under the corner (`step:'.mx.master'`): `padding-top:var(--wce-h)`. If the tab is wider than
  that part (long name), the engine falls back to the short name; never step two different things.
- **F3 band / F4 short.** `info` nodes are **moved** into the tab (`append`, so their listeners and ids stay), never copied. Band:
  `left:-1px;right:-1px;bottom:100%`, height `--wce-h + 2`. The whole band is the grab area except its controls. Windows must be
  clamped to `top >= --wce-h` so an outside tab never leaves the screen.
- **F5 spine.** `writing-mode:vertical-rl` (Latin text turns clockwise, read top to bottom; no transform, so hit boxes and focus
  rings are right). Order X, pin, name, info. Side is a class set at drag end from numbers already known (`x + w >= viewport`);
  nothing is read while moving. Content gets `padding-inline-end:var(--wce-h)`.
- **Chip and every "near" effect (I1, I3, H1).** CSS only: an invisible halo element and `:hover`; reveal with `opacity` and
  `transform`. Rules that make it correct: (a) the halo lies **outside** the window plus only the tab's own box inside, so it never
  eats a click on content; inside the window the trigger is the window's own `:hover` (faint) and the tab's (full); (b) show
  within 100 ms, hide after a 300 ms `transition-delay` so a slip does not close it (NN/g timing, WCAG 1.4.13: hoverable,
  persistent, dismissable); (c) `:focus-within` shows it for the keyboard; (d) `@media (hover:none)` shows it always (touch);
  (e) while a drag runs the tab has `.mv` and stays.
- **Name as grip and as menu (I2).** One delegated `pointerdown` on `[data-wce]`; `setPointerCapture`; `pointermove`/`pointerup`
  are added then and removed at the end (today: 78 permanent window listeners). Under 4 px of travel = a click (menu), more = a
  drag. `touch-action:none` on the tab. Moving writes `translate` only; `left/top` are committed at the end.
- **Wells in the light engine.** Each window is a room (`LSP_HOOKS.room({sel})`), the wells are sunk-in relief
  (`LSP_HOOKS.relief`, registered as sunk-in like the track screens; exact arguments to be read from the engine in WCE 1) so `band()` lights their far wall, the static walls come from the shared `::after` rule of the
  track screens, the lit pin is a lamp (`lit:'.wcePin.on'`). No box-shadow, no blur. `LSP_HOOKS.touch()` on pin, front change and
  drop, not during the drag (the room moves as a whole, so the light inside it does not change).
- **Whole pixels.** Tab height, well height and border are snapped to device pixels (body zoom 1.5 on the 4K screen), as the
  light engine does since LSP 33; otherwise the 1 px walls blur.
- **Pinned.** A class only. H1: a clipping wrapper with `transform:translateY(-100%)` on the tab (compositor only). H2: wells and X
  fade, the X gets `pointer-events:none`. H3: the tab gets `pointer-events:none`; the lamp is the only control. H4: `transform`
  on the window to a number computed once at pin time, a hit strip beyond its edge and the same 300 ms leave delay so it does not flutter.
- **Short names.** A table next to the mixer slot short names (Phrases, Wavetable, Headroom, Snapshots ...), cap 12 letters, full name in the tooltip.
- **Cost.** Nothing runs at rest; no loop, timer, canvas or observer of its own. Expected in `cpu_rules_check.py`: 78 pointer
  listeners and one `setInterval` (rzScan) fewer, about 40 per-window tab CSS rules replaced by one set.

References: [NN/g, timing for exposing hidden content](https://www.nngroup.com/articles/timing-exposing-content),
[WCAG 1.4.13 content on hover or focus](https://www.w3.org/WAI/WCAG22/Understanding/content-on-hover-or-focus),
[Baymard, hover flicker and the hover tunnel](https://baymard.com/blog/dropdown-menu-flickering-issue),
[MDN text-orientation](https://developer.mozilla.org/docs/Web/CSS/text-orientation),
[Chrome, CSS anchor positioning](https://developer.chrome.com/docs/css-ui/anchor-positioning-api) (available in the app's
Electron 45, not needed: the tab is a child of its window).

## 10. Recommended and open

Recommended: one tab with two states (notch when free, H1 chip when pinned), fit per window from the table, wells W1.
Open for Ilja: one tab or three kinds; F2 for the Mixer, F3 for Push, F5 for Devices; W1 to W4; H1 to H4; which of I1 to I5; S or M.

## 11. The name is a menu (Ilja, 14 Dec 19:25)

Ilja picked I2 for right-click, and wants the Mixer's top (today: grip, Push mixer mode, channel view dropdown, Spectrum
overlay, Cables, Mixer settings, X in a 34 px tab) and other windows' top rows cleaned up the same way: a gear for the
settings and simple settings changed straight from the menu. Mock: section 8 of `window-chrome-mock-2.html`.

- Tab = name · pin · X only. Drag the name = move; right-click (hold on touch) = name menu; plain left-click does nothing.
- Menu: header with the window name and a gear (opens the window's full settings, e.g. today's `#mxsPop`), then the window's
  simple settings as rows with an on/off switch or a small segmented choice, then the same window items everywhere
  (Pin, Roll up, Place › Left half / Right half / Edge, Close the others, Close).
- ☆ on a setting row puts it back on the tab as a small icon (per window, saved with the layout), so a setting used every
  minute can stay one click away. Defaults per window are Ilja's pick.
- Per window (first proposal): Mixer = channel view, size, cables, spectrum overlay, Push mixer mode, Master LUFS/Peak, gear;
  Push = Open by itself, Push settings, connection status line; Devices = Back to panel, device pictures, gear; Chord memory =
  On the Push, Favourite, set commands; Workshop = Advanced; analysis windows = Measure again + status line.
- Build: the existing menu (`ovMenuHTML` command rows, hover submenus from PR 512, Esc closes) gets two row kinds, switch and
  segmented. `WCE.reg(el,{menu:()=>items})`; the items are built only when the menu opens, each row calls the window's existing
  setter (Mixer: the same functions its buttons call today, e.g. `msqSetMode` for size) so there is one source of truth.
  Nothing is drawn or measured at rest.
