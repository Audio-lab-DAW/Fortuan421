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
