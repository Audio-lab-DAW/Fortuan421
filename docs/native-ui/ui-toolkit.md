# Fortuan Native, stage 4: the UI toolkit (task NUI4)

The retained view system every later screen is built from. Code: `native/app/core/ui/`. Plan and rules: README.md here.

## Parts

| Part | Files | What it does |
| --- | --- | --- |
| View tree | `view.h/.cpp` (`View`) | Children, Yoga flexbox layout in points (`row()`, `grow()`, `padding()`, `gap()`...), `paint()` in local points, `paintOver()`, hit test (`hitSelf`), `clips`, `scrollOff`, `alpha`, tooltip text `tip`. |
| Window | `view.h/.cpp` (`Window`) | Owns the tree and the overlay layers (menus, tooltips, notifications, dialogs), theme, interface size, input routing (hit test, pointer capture, hover, focus, Tab, shortcuts, Escape), the frame clock, dirty areas. |
| Frame clock | `View::invalidate / relayout / animate / wakeAt` | No view owns a timer, loop or canvas. `animate()` = `tick(now)` each display frame until it returns false; `wakeAt(t)` = one call at time t (tooltip delay, caret blink, notification timeout). Nothing pending = `needsFrame()` false = no frames. |
| Dirty areas | `Window::draw` | Invalidated rectangles (merged, max 24) are redrawn into one retained backing surface, clipped and snapped to device pixels; the backing is then copied to the window's GPU surface. Layout changes dirty only views whose window rectangle moved. |
| Moving lines | `View::paintOverlay`, `overlayMoved` | A playhead or progress line is drawn on the window's surface after the copy, on each presented frame, clipped to what is visible of its view (the Mixer, bars, menus and dialogs stay on top, a dialog dims it). A view on top that is not a plain rectangle gives its real shape in `View::covers` (the Mixer with its tab, the floating panels), so the line runs down to its edge. Moving it paints no view. Use `LinePos` to ask for a frame only when the line lands on another device pixel. |
| Unchanged frames | `Window::prepare` | The first half of a frame (wakes, ticks, layout). false = nothing changed: the platform takes no drawable, copies nothing and presents nothing (`DrawStats::framesSkipped`). |
| Text | `core/text.*` | Inter 400/600/700 + JetBrains Mono compiled into the program (`cmake/Embed.cmake`, fonts from `tools/native-app/fetch_fonts.sh`), Skia paragraph + HarfBuzz + ICU, system fonts as fallback (CJK, Arabic, emoji). `Label` caches its paragraph. |
| Theme | `theme.*` | The page's `themes/*.tokens.json` compiled in; Orbit night default; page sizes `--fs1..4`, button literals (`button`, `button.on`). `Window::setTheme(id)`, `setZoom(0.75..1.5)` (Cmd/Ctrl + = / - / 0). |
| Widgets | `widgets.*` | `Label`, `Box`, `Button` (+ toggling), `Toggle`, `Dial` (shape only), `Slider`, `NumberField` (unit in amber, drag / arrows / type), `TextField` (caret, selection, word moves, clipboard, IME composing + caret rect to the platform), `openMenu` (checks, shortcuts, danger, disabled, hover submenus, keyboard), `ScrollView`, `Tabs`, `openDialog` (modal), notifications (`Window::notify`), tooltips. |
| Animation | `anim.h` | `Tween` + easing read with the frame time. |
| Gallery | `gallery.*` | The app's window content for now: every widget, a Text tab, a 60-row list, and stage 3's shape test as a tab (View > Shapes Test, Cmd/Ctrl+2). |

## Tests

`fortuan_native_headless --out DIR [--golden native/app/tests/golden] [--update-golden]` drives the gallery (about 70 checks):
hover redraws only the button (well under 1 % of the window), idle = no frames after every interaction, tooltip timing,
dial drag / fine drag / double-click reset, number typing, Tab focus, menus by mouse and keyboard with hover submenus,
modal dialog, notification fade, text editing with IME and UTF-8 selection, scrolling, themes, interface size, and that
the window after hundreds of partial frames equals a full redraw. Golden PNGs (1x, Latin text only) are compared on
Linux CI, where Skia and the embedded fonts make them stable. Screenshots of every step are written at 2x.

## Text and room (task CTX)

- A one-line text in a control is a `Label` with `oneLine()`: its box is rounded up to whole pixels, so it never wraps.
- `view->fit(1)` on a row: when its children need more width than there is, the whole row is drawn smaller. `fit(2)` on a bar
  directly in the window's root: the bars together are drawn smaller when they would leave the main view under 130 points.
  A window (layer) bigger than the screen is always drawn smaller as a whole. Give a pane that may shrink a `minWidth`.
- `view->scrolls` (1 sideways, 2 up and down, 4 names may be shortened) tells the layout test what may leave its box.
- `fortuan_native_layout_test --out DIR [--part controls|app|devices] [--only NAME] [--png 1]` opens every command's window,
  menu and device at three window sizes and 50 to 200 %, and fails on text that is cut, breaks, overlaps or is shortened.

## Not yet (later stage 4 tasks or the stage that needs them)

- Side-by-side pictures against the Electron page (Ilja: the app must work, not match bit for bit; the look comes in stage 5).
- Accessibility tree (VoiceOver, UI Automation) from `View::describe()`; right-to-left layout; text field undo.
- `Host::requestFrameAt(t)`: until the platforms have it, a pending wake keeps the clock running with frames that only copy the
  backing (`DrawStats::framesBlitOnly`), e.g. 0.53 s caret blinks while a text field has focus.
- Several windows (the code is per window).

## Text drawn without a paragraph, and cutting names

`core/safe_text.h`. Skia's Mac fonts end the app on text that is not whole UTF-8 (1.821: a long track name with a "·",
cut one byte at a time). So text goes to an SkFont through `utf8::draw()` and `utf8::width()`, and a name is cut with
`utf8::cut()` or `utf8::pop()`, never with `substr()` or `pop_back()`. `fortuan_native_names_test` opens every window with
names full of special characters and fails when half a character is drawn.

## The window pill (task WCN)
One design language for every window (Ilja, 22 Dec 2026). `core/ui/win_tab.h`.
- A pill 18 points high holds the window's name, the gear and the X. A window's own buttons (the Mixer's Level meters,
  Cables) are a pill of their own beside it: `WinTab::addTool`.
- Inside where there is room: `addWinTab(window, firstRow, name, close, ownMenuItems)` puts the pill in the upper right
  corner, 4 points from the edges, and keeps its room free at the end of the window's first row.
- Floating where there is none: `addFloatPill(window, name, close, ownMenuItems)` puts two pills above the upper edge,
  the name at the left end and the buttons at the right end. They slide behind the window while the pointer is away and
  come out when it is near the upper edge (a new window shows them for a moment first). The window keeps no room for them.
- Every window has the pill's curve on all four corners: `kWindowCorner` (13 = half the pill + its inset). `addWinTab`
  and `addFloatPill` set it; a window drawn by hand uses the constant.
- The gear, and a right-click on a pill, open the window's menu: its own entries, then "Back to its first place",
  "Close the other windows", "Close". A window with a settings pop-up of its own sets `WinTab::onGear`.
- Moving: a press no control uses moves the window (every empty place), a pill does, and so do the 6 points around the
  window (`Window::ringLayer`). The Mixer is not a layer and does the same itself (`MixerPanel::pointer`, `hitPad`).
- Questions and notices with their own answer buttons have no pill (`View::question`).
- A new window needs one of the two calls and its command in the list of `tests/wintab_test.cpp`
  (`fortuan_native_wintab_test --scan 1` finds windows without a pill).
- CPU: the pill animates only while it slides (`animate()`), wakes once to hide, and has no timer of its own.

## Menus with pictures (task VMN, 22 Dec 2026)

Ilja: every menu more visual, easier to find your way in, a little movement where it helps. All menus are `ui::openMenu`, so
the look lives in one place (`MenuView` / `MenuRow` in core/ui/widgets.cpp) and no call site changed.

- **Pictures by words.** `core/ui/menu_icons.*` holds one table of 16 x 16 line pictures and a list of first words
  ("delete" = bin, "add" = plus). `menuGlyph(label)` finds the picture; an entry that sets `MenuItem::icon` keeps its own.
  A new verb: one line in `kWords`; a new picture: one line in `kPics`. Never draw an icon at a call site for a common verb.
- **Families.** Each picture has a family with a quiet colour (`familyColor`): removing red, adding green, time amber, sound
  the accent, view violet, files the unit colour. The words stay the first thing read.
- **One column.** A menu in which any entry has a picture keeps a column for them (`MenuView::lead`), so all words start on
  one line. A plain list of choices (all entries with `check`) gets no pictures and looks as before. A ticked entry with a
  picture shows its tick at the right end.
- **Movement.** The highlight is one shape drawn by the menu that glides between rows (60 ms); the menu fades in from 35 %
  (85 ms), so it is there on the first frame. Both end at once with `Tween::instant` (Fewer animations, Reduce motion). Only
  the menu's own area is redrawn, and only while it moves. A test that takes a picture of a menu settles a few frames first.
- **Typing finds.** Letters typed while a menu is open go to the first entry that starts with them (`Window::text` asks the
  top layer first). Arrows, Enter, Escape and live preview are as before.
- Shortcuts stand on key caps, submenus have a drawn arrow, headings open a group with a hairline.

Settings (frame/settings_look.*): every page has a colour (`tabColor`) and picture (`drawTabIcon`), used by the tab list,
the page title (`addPageHead`) and section marks (`addSectionHead`). A page fades in when it is chosen. A part of the app
can draw its own things under the rows of a tab with `settingsExtra()[tabId]` (Settings > Chord sets: midiwin/chord_sets_page.cpp).
A new tab needs its lines in `iconOf`, `tabColor` and `tabAbout`.
