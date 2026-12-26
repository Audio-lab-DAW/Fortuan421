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
| Text | `core/text.*` | Inter 400/600/700 (words and numbers) + JetBrains Mono (tables made with spaces, code) compiled into the program (`cmake/Embed.cmake`, fonts from `tools/native-app/fetch_fonts.sh`), Skia paragraph + HarfBuzz + ICU, system fonts as fallback (CJK, Arabic, emoji). `Label` caches its paragraph. |
| Theme | `theme.*` | The colours in use; made from five sliders by `theme_maker.*` (themes.md); `Theme::kDefault` (Dark) is the one the app starts in; page sizes `--fs1..4`, button literals (`button`, `button.on`). `Window::setTheme(id)`, `setZoom(0.75..1.5)` (Cmd/Ctrl + = / - / 0). |
| Widgets | `widgets.*` | `Label`, `Box`, `Button` (+ toggling), `Toggle` (a tick box of 14 points), `Dial` (shape only), `Slider`, `NumberField` (unit in amber, drag / arrows / type), `TextField` (caret, selection, word moves, clipboard, IME composing + caret rect to the platform), `openMenu` (checks, shortcuts, danger, disabled, hover submenus, keyboard), `ScrollView`, `Tabs`, `openDialog` (modal), notifications (`Window::notify`), tooltips. |
| Animation | `anim.h` | `Tween` + easing read with the frame time. |
| Gallery | `gallery.*` | The app's window content for now: every widget, a Text tab, a 60-row list, and stage 3's shape test as a tab (View > Shapes Test, Cmd/Ctrl+Alt+Shift+2 in test builds). |

## Tests

`fortuan_native_headless --out DIR [--golden native/app/tests/golden] [--update-golden]` drives the gallery (about 70 checks):
hover redraws only the button (well under 1 % of the window), idle = no frames after every interaction, tooltip timing,
dial drag / fine drag / double-click reset, number typing, Tab focus, menus by mouse and keyboard with hover submenus,
modal dialog, notification fade, text editing with IME and UTF-8 selection, scrolling, themes, interface size, and that
the window after hundreds of partial frames equals a full redraw. Golden PNGs (1x, Latin text only) are compared on
Linux CI, where Skia and the embedded fonts make them stable. Screenshots of every step are written at 2x.

## Numbers, tables and labels (24 Dec 2026)

- **A number or a value**: `Label::mono()`, `TextStyle::mono`, `TextKit::mono()`. It is Inter under a typeface id of its
  own; `utf8::draw()` and `utf8::width()` see the id and give every digit, and every space before the first sign, the
  width of the widest digit. Always measure and draw it with those two, never with `SkFont::measureText`, and never
  count signs to know a width.
- **Columns made with spaces in one text, and code**: `Label::table()`, `TextStyle::typewriter`, `TextKit::typewriter()`
  (JetBrains Mono). New tables are laid out in views and do not need it.
- **Names and values as lines of text** (a report that is also copied): `ui::ValueTable` in `core/ui/value_table.h` makes a
  row of each line; the value stands after two or more spaces.
- **A small label that is drawn**: `labelAt()` and `labelFont()` in `core/ui/label_text.h`. No capitals, no letter spacing.
- The looks behind this are in design-language.md, "Tick boxes, values, numbers and labels".

## Text and room (task CTX)

- A one-line text in a control is a `Label` with `oneLine()`: its box is rounded up to whole pixels, so it never wraps.
- `view->fit(1)` on a row: when its children need more width than there is, the whole row is drawn smaller. `fit(2)` on a bar
  directly in the window's root: the bars together are drawn smaller when they would leave the main view under 130 points.
  A window (layer) bigger than the screen is always drawn smaller as a whole, with the title above it (`View::headRoom`) counted in. Give a pane that may shrink a `minWidth`.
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

## The window's title (task WCN)
One design language for every window (Ilja, 22 Dec 2026); flat, without pills, since 25 Dec 2026 (Ilja's picks WI5, WO3, WH0).
`core/ui/win_tab.h`.
- Inside, where the window's first row has room: `addWinTab(window, firstRow, name, close, ownMenuItems)`. The name is the
  first thing in that row, in quiet grey (`WinTab::lead`); the X stands at the row's right end in line with it, 4 points from the
  window's edge, and the row keeps its room free. The gear beside the X shows only while the pointer is over the window or its
  menu is open; its room stays, so nothing moves. The window's own buttons (`WinTab::addTool`) stand before the gear.
- In the line, where there is no such row: `addFloatPill(window, name, close, ownMenuItems)`. Pieces 18 points high (the name
  left, the buttons right) are centred on the window's upper line, on the window's own ground (`WinTab::ground` where that is
  not the theme's panel), and interrupt it. They hang 9 points into the window, so it needs that much padding on top. They
  fade while the pointer is away and come back when it is near the upper edge (a new window shows them for a moment
  first). `aboveLine()`: they stand on the line instead (a plug-in fills its window).
- While on, a word has an accent line under it, a sign a filled accent square with the theme's control corner.
- Every window has the same corner on all four sides: the theme's `radiusW`, read with `windowCorner()` or
  `WinTab::corner()`. `addWinTab` and `addFloatPill` set it: a Box given `kWindowCorner` follows the theme by itself; a
  window drawn by hand asks `windowCorner()` when it paints, never the constant.
- A window narrower than its title: `WinTab::fit` (by itself in every layout) shortens the name; tools with a step
  (`TabTool::goes`, `comes`, `briefAt`) go into a "…" menu first. The gear and the X always stay. The Mixer is the example.
- The gear, and a right-click on the title, open the window's menu: its own entries, then "Back to its first place",
  "Close the other windows", "Close". A window with a settings pop-up of its own sets `WinTab::onGear`.
- Moving: a press no control uses moves the window (every empty place), the title does, and so do the 6 points around the
  window (`Window::ringLayer`). The Mixer is not a layer and does the same itself (`MixerPanel::pointer`, `hitPad`).
- Questions and notices with their own answer buttons have no title (`View::question`).
- A new window needs one of the two calls and its command in the list of `tests/wintab_test.cpp`
  (`fortuan_native_wintab_test --scan 1` finds windows without one).
- CPU: it animates only while it or the gear fades (`animate()`), wakes once to hide, and has no timer of its own.

## Press again to close (Ilja, 26 Dec 2026)

Ilja: "When you press the assistant button and the assistant shows up, you should be able to press it again and hide the
assistant again. And let's have that with a lot of other function where it makes sense." One rule for the whole app: **the
button, the key or the menu entry that opened something closes it the second time.** Other software does the same: in Bitwig
the panel icons "toggle the visibility of each panel" and are orange while it is open, in Ableton Live every view has one
Hide/Show key.

- Nothing to do for a new window that a command opens. `frame::Registry::tap(id)` is what buttons (`runCmd`), keys and menus
  call: it closes the window this command opened, by the window's own way out (its X). `Registry::run(id)` never closes
  anything: that is for the palette, the assistant, tests and code that needs the window there.
- Behind the Mixer, the first press brings the window to the front, the next one closes it.
- Another clip, track or device selected meanwhile (commands `clip.` `audio.` `track.` `fx.` `inst.` `auto.`): the window
  opens for that one instead.
- A yes or no question ("Delete this track?") stays and does not open twice; a dialog that asks for a text does close.
  A held key does not flicker. A name that is being written
  in its place is left alone.
- A dialog dims the bar, its button still closes it: the window knows the small button that was pressed for it
  (`Window::againModal`).
- Something that is no window (the Browser, the note editor): `CommandDef::shut`. A command that does its work every time
  and only sometimes shows a window (the flip to the reference): `CommandDef::acts`. A command with a tick (`checked`)
  switches by itself.
- A button that opens a window without a command: `Window::again(window)` first, then open.
- While its window is open, a button that reads `cmdOn(id)` is lit, and the menu entry has a tick (`Registry::isOpen`).
- Test: `tests/again_test.cpp` presses the main buttons by hand, then runs every command twice.

## Glass windows (Ilja, 25 Dec 2026)

Ilja: every window can be glass, each switched on by itself, all off as standard. Settings > Look > Theme, at the foot of
the page: "Glass windows", folded (`frame/settings_glass.cpp`). Three big ticks (Everything glass, A reasonable amount,
All off), a line that says glass costs speed, then a tick for each group of windows, which unfolds to the single ones.

- One list: `ui::glassGroups()` in `core/ui/glass_windows.cpp` (id, name, the pill names it goes by, whether it is in the
  reasonable amount). The settings `glass.<id>`, the ticks and the search all come from it.
- A window with a pill is found by its pill's name. Any other says `setGlass("id")` once.
- The glass is painted for the window, under it. Its own ground then has to stay away: `winBody()` and `Box` do it by
  themselves; a window that fills its ground by hand checks `ui::glassBody` first.
- One picture for all of them: what is behind (the song without any glass window), softened once, taken again only after
  something behind has changed, at most 30 times a second (8 for a small change). A window that is moved uses a picture of
  the whole screen. Nothing on: no picture, no cost. A glass window over another one shows the song, not that window.
- The note editor has its own glass (`Window::Sheet`, pianoroll.md): its frame always, all of it with `glass.notes`.
- Test: `tests/glass_test.cpp`. A new window: one line in the list.

### The main window as glass (Ilja, 26 Dec 2026)

Ilja: with Everything glass on "everything should be glass": the devices, the channel strip before them, the transport bar, the
tracks, the Browser. The group "Main window" of the same list has a tick for each (`glass.tracks`, `glass.devices`, `glass.bar`);
the Browser keeps the one it had. Who had every window as glass before gets these too, once (`look.glassParts`).

- A part says `setGlass("id", true)` and names its panes in `glassPanes()` (the tracks: every header; the devices: every card).
  While it is painted `glassCard` is true: `cardBody()` leaves the ground of a card out. Buttons, read-outs and pictures stay solid.
  In a track's header the track's colour is a wash over the glass.
- The parts share a picture of their own: the arrangement alone (`View::overGlass` = floats over it, never in the picture), painted
  only where the panes stand, at half size on a Retina screen. It follows a scroll in every frame, small changes 20 times a second.
- `glassKeeps` (the devices, the bar): a finished picture of all that stands on the glass, so a scroll behind it paints no control.
- A glass window over the main view shows these parts as they look (its picture is taken with them in it).
- The Browser's panel as glass stands in `SideOver` (app_core.cpp), left or right over the tracks and the devices, down to the transport
  bar, and slides in from its side.
  Nothing moves aside for it but the Mixer, which would hide it. Solid it stands beside the song as before.
- Lightest look: none of it, all solid (`ui::glassPart()` asks for that too).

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

## A button that opens a list (Ilja's pick DD2, 26 Dec 2026)

A `Button` whose press opens a list shows one small arrow after its words. The button draws it (`drawListArrow`,
6 by 3 points, in the words' colour a little fainter); nobody types a sign for it.

- New code says `add<Button>("Quantise: 1 bar", ...)->drop()`.
- A text that ends in " ▾" switches the arrow on by itself and the sign is taken out of the shown words, so the
  older places and their `setText` calls keep working. `describe()` still gives the text as it was set, sign and all:
  a test that looks for "Pluck ▾" finds the button as before.
- A button with three dots, and one that asks before it does something, takes no arrow.
- A view that draws itself and opens a list calls `drawListArrow`, so that there is one arrow in the app.

## Settings pages in the shape of a channel (23 Dec 2026)

Ilja, 23 Dec 2026: the picture tiles of the round before (task SVT) were "too many squares", took too much room and did
not look professional; he asked for the look of a Mixer channel: "one visual on one side and all the toggles on the other
side". What was looked at first: the settings guidance of Windows 11, Apple and Android, Unity's preferences, Primer's
segmented control, Logic's and Live's settings, and the options screen of Gears Tactics.

- Every tab but Plug-ins is built from the schema, row by row (`addVisualPage`, frame/settings_visual.cpp). A `Header`
  row starts a section (how a section and a row look: "The rows" below). One line per setting (`kRowH`).
- One kind of control per kind of setting, chosen by `RowView` in frame/settings.cpp: a switch; two to five short
  options side by side in one sunk-in row (`SegRow`, when `SegRow::fits`); a longer or a live list as a drop-down that
  shows the pictures in its menu; an amount as a bar with its number inside; a number field; a text field; a button.
  A click anywhere on a switch's line turns it.
- What a setting does is said in **one place, the foot of the window** (`InfoLine`), while the pointer is on its row:
  name, default, hint. Only a line that is worked out now (`settingLive` hint, `settingNotes`) still stands on the
  row: right of the control, and under the row where the window is narrow. So a new setting needs no thought about
  room for its hint.
- Short sections stand **side by side in two columns**; a long section with no neighbour stands beside itself. A row
  fits half a page when `rowNeeds()` says so (name on up to two lines + control). In a narrow window the second
  column goes under the first by itself (flex wrap), nothing is rebuilt.
- **Pages inside a tab** ("tabs inside tabs"): the table `subDefs()` in settings_visual.cpp names them by the section
  titles they hold, for every tab, and the order of the sections on a page (see the next section). A section nobody
  lists goes onto the last page of its tab.
  The page's name stands in the window's fixed head, beside the tab's title and "Reset this page" (which resets the
  whole tab). Settings opens on the page last looked at, for as long as the app runs (kept in `Prefs::run`, which is never saved).
- A changed row draws a small ↺ between its picture and its name: a click there, or a right-click anywhere on the
  row, puts the default back. No button appears or goes, so nothing jumps while a value is dragged.
- The pictures are one table in frame/settings_pics.cpp, keyed by the setting's id (`general.splash`), by an option
  (`look.density=roomy`) or by an action's id, with a short name (about 16 letters) that the row shows; tests and the
  foot of the window use the whole label (`describe()` gives the label, for an option side by side "label: option").
  **A new setting needs nothing**: without a line in the table it gets the picture of its kind and its whole label.
  Mixer rows use the Mixer's own pictures (`drawMixerLook`, the id-to-look table in `pictogram()`).
- Settings > Mixer (frame/settings_mixer.cpp) keeps what is a picture to click: the channel and the Master with their
  parts, the pictures above the fader, the fader designs. Every plain switch, choice and size is a line in a strip
  beside the channel (`addStripSection`).
- The theme has its own page (`frame/settings_theme.cpp`, themes.md). In a search it is one drop-down (`ThemeDrop`): the closed menu shows the theme in use as a picture of itself, the list has
  a picture beside every name, and the app wears a theme while the pointer or the arrow keys are on its row; leaving
  without a click brings the old theme back.
- Layout (frame/settings_layout.cpp): the picture of the window has a handle in each block's own colour (drag), an up
  and a down arrow per block, a lock on the top bar (it stays), a two-way handle on the track headers and an eye on the
  Map. Blocks glide to their place; `Tween::instant` ends that. The line under it explains the signs, the presets are
  small pictures in the same colours.
- Cost: a section draws only when a value or the pointer changes; the foot is three small texts, a new row under the
  pointer costs no layout; nothing on these pages has a clock except the glide of the Layout picture while a block
  moves. `fortuan_native_settings_test` checks that every page comes to rest.
- Test: `fortuan_native_settings_test --pages 1 --out DIR` runs only the page checks and writes `page-<tab>-N.png`
  at 2x (the pages inside a tab one after the other), `page-light-*.png` and `page-small-*.png`: every schema row must
  have a place on a page of its tab, nothing may be wider than its page or cut short, also in a small window.

## Settings: where things stand, and the column of names (24 Dec 2026)

Ilja, 24 Dec 2026: "put the interface size on the top", "go through everything", "a lot of things can be rearranged to
make more sense", look at Ableton and Bitwig, keep the pictures; and of a page whose drop-downs stood at the right edge:
"way too far from the text on the left", "a lot of work for your eye", "fix that throughout the whole settings".
Looked at: Live 12's Settings (Display & Input begins with the language and the zoom; Theme & Colors; Audio; Link,
Tempo & MIDI; File & Folder; Library; Plug-Ins; Record, Warp & Launch; Licenses & Updates) and Bitwig's Dashboard
(Behavior, Audio, Controllers, Synchronization, Shortcuts, User Interface with the scaling, Recording, Locations,
Plug-ins). Both have a column of names with the control right beside it.

- **The column of names.** All sections that stand in one column of a page share one column of names (`NameGroup`,
  `NameLabel`; `Section::took` joins them). It is as wide as its longest name and never wider than `kNameMost`
  (176 points); the control begins right behind it, so every control of a column begins on one line and none is more
  than a few points from its name. `fortuan_native_settings_test` checks every row for that, and that no name of a row
  breaks over two lines at the full window.
- **A long name gets a short one**: `briefs()` in frame/settings_pics.cpp (a name only, the row keeps the picture of
  its kind), or the name of its line in the picture table. The whole label still stands in the foot of the window and
  is what the search and the tests read. A long name makes the whole column wide, so keep row names to about 20 letters.
- A bar gives way where a column is short of room (down to 96 points), the name does not. A line that is worked out
  now stands right of the control and goes under the row in a narrow window.
- **The order of the tabs** is by job, with a small gap between the groups in the list at the left: the app (General,
  Look, Layout), the song on screen (Arrange, Mixer), sound in and out (Audio, Record and MIDI, Chord sets, Plug-ins),
  files (Project, Export), the machine (Performance, Developer). `build()` in settings_schema.cpp sorts the tabs by
  that list at its end, so a tab added by settings_more.cpp falls into its place.
- **Interface size is the first row of the first tab** (General > Size and motion, with Density and the two motion
  switches), on a long bar. A test holds it there. What somebody looks for first comes first on its tab.
- **One table says what stands where**: `subDefs()` in settings_visual.cpp lists, for every tab, its pages and the
  sections of each page in their order. The schema only says which tab a row is on and under which `Header`; two
  `Header` rows with the same title on one tab are one section (so settings_more.cpp can add rows to a section of the
  schema). A new section must be added to the table, or it goes to the end of its tab's last page.
- To put a row somewhere, settings_more.cpp has `front(tabs, tabId, rows)` and `after(tabs, id, row)`. A row's id is
  its storage key and never changes when the row moves; its tab is part of its shown name ("General › Interface
  size" in What is changed), so moving a row to another tab changes that text, nothing else.
- What moved on 24 Dec: size, density and motion from Look and Developer to General; What is new, Keyboard
  shortcuts, What is changed and Reset every setting from Developer to General; the top bar and transport bar buttons
  from Look to Layout ("Top bar and transport bar"); the grid outside the song into Look's Arrangement grid; the
  recording input and the recording delay onto Audio's first page; Processing threads and the CPU box to Performance;
  the ARA switch to Plug-ins; Follow onto the Playhead page; count-in and metronome to the top of Record and MIDI.
- **The search** shows what it finds as the same sections of rows, one per page ("Look › Theme and colours"),
  with the controls behind the names (`addStripSection`).
- Pages that are not built from the schema: Plug-ins, Mixer and Playhead (`addStripSection`, which joins the column of
  names by itself).

## Settings: the rows (25 Dec 2026)

Ilja, 25 Dec 2026: "it's hard to see at which height everything is. So because you have a box around every icon together
as a group, it's hard to see which icon is which with what text and what toggle box or button." The strip of 23 Dec tied
the pictures of a section to each other. What belongs together is the row, so the row is what is drawn:

- **A section** is its title and its rows, with no box around it (`Section` in settings_visual.cpp). Between any two rows
  stands a hair-thin line (5.5 % of the ink) from the name to the right edge. The first design of the day had an outline and
  full lines; Ilja, the same day: "let's get maybe a more cleaner design for each line and have it more subtle."
- **A row** (`kRowH` = 30 points): picture, name and control stand on the row's middle, also in a row that is taller
  because of a line that is worked out now. The picture has `kStripW` points of room, the ↺ of a changed row stands
  between it and the name. The row under the pointer has a faint grey veil and its picture its full colours; at rest a
  picture is drawn at 76 %.
- **A control in a row is quiet**: `quiet = true` on a Button, NumberField, TextField, Slider or SegRow draws one and the
  same faint tint (`ui::quietFace`) instead of a button's face, a dark well or an outline. Only a value that is chosen has
  the accent. A field gets its well and outline while it is typed in. New rows of one's own set `quiet` too.
- **Down the page** every section that begins at the left edge shares one column of names, whether it has the whole width
  or half of it, so the controls begin on one line. Two columns get room for their widest name with their widest control
  behind it, as far as the page has it (`want` in `VisualPage`).
- **"As fast as the screen" says how fast that is** (Ilja, 25 Dec 2026: "In my case, it's 240 frames a second"): the
  option `display` of any choice is shown through `optionText` (settings.h), which adds the rate of the screen the window
  is on, "(240 a second)", in the closed button, the open list and the CPU menu. The open page reads it twice a second.
- **A picture says which row it is.** settings_pics.cpp takes a picture under the plain id of any row (a number, a bar, a
  list, a text, a read-out too); the pictures by kind (an arrow for a button, a gauge for a bar) are only what a new row
  gets until it has one. Under a number stands its unit when that is short, never words: they were too small to read.
- Plug-ins' rows are such rows too (`addStripSection`), and cards on these pages have a faint outline (`Card`) and a
  white title (`lookHead(..., strong)`).
- `fortuan_native_settings_test --pages 1` holds that name and control of every row stand at one height.

## Settings > Shortcuts, and the rows only menus had (25 Dec 2026)

Ilja, 25 Dec 2026: "we do not have a shortcuts tab in the settings. I think that's probably very important." The Keyboard
shortcuts window is gone; `help.shortcuts` (Cmd/Ctrl + /, and ? ) opens this tab.

- `frame/settings_keys.{h,cpp}`: `KeysPage` = the user's own keyboard (`KeyboardPic`, frame/keyboard_pic.h) with what is on
  every key, then the rows "Shortcuts like", "Keyboard" and "Macros and my own toolbar", then `KeyList`: every command
  with its keys right behind its name.
- The keyboard shows the keys for what is held: hold or click Shift, Cmd and so on. A click on a key lists everything on
  it with any modifier, a right-click changes or removes it. The colour of a key is the colour of the kind of command
  (`chapters()`: a new registry group goes into that table, else it stands under "More").
- The list: a search field (a name, a word, or a key such as "cmd e"), "Press a key" (the next keys are looked up and run
  nothing), one kind only, and With a key / Yours / All. A click on a line waits for the new keys (`Window::keyCapture`),
  Esc leaves it; a click into something else ends the waiting. ↺ puts a changed key back, ✕ takes a key away.
- While it waits, keys go to the list first: `SettingsView::key` asks `KeyList::key` before its own Esc.
- The search of Settings lists the matching shortcuts too, under "Shortcuts › Keys" (`addKeyHits`, at most twelve).
- The page takes the commands and the computer from `settingsKeys()`, which the AppFrame sets. Without them (a test that
  opens Settings alone) the page has its three rows.

All of Settings was held against the settings of Live, Bitwig, Logic, Cubase, FL Studio and REAPER again. What Fortuan could do
already but only a menu or a small window showed has a row now: a new song starts from (Project), snap to clip edges and the
loop, the offset from the grid and automation points (Arrange), the selected track opens tall (Arrange), the tempo lane and the
section strip (Layout > Over the tracks), loop recording into one take, punch, stop by itself and its length, Write / Touch /
Latch with the glide and the simplifying (Record and MIDI > Recording), what sound Capture keeps, MIDI clock and OSC (Record
and MIDI > Capture and controllers), play a clicked sample (Audio > Listening) and the Assistant (General). The menus and
windows write the same settings; `AppCore::wireSettings` passes a change of a row on.
MPE input, Pad and key pressure and MIDI In / Out lights came after them, once they did something (controllers.md).

## The look of every menu (Ilja's picks, 26 Dec 2026)

Ilja picked the look of the drop-down and right-click menus on a page of drawings (WD3 EX1 ES3 MW4 VA2 CS2 TG3 IC1 HL2 GR1
RH2 KY3 PN3 DD2). What `MenuView` / `MenuRow` (core/ui/widgets.cpp) do since then, for every `ui::openMenu`:

- The panel is the controls' grey with a soft shadow and no line around it. The row in use has a grey highlight that
  glides; the accent stays for what is switched on. A row keeps its own colours on the highlight.
- On or off (`check`, `onOff`) is a tick box at the right end, also in a list of choices. No tick at the left: the words
  start in line with the headings, or after the pictures.
- The grey line (`sub`) is two points under the smallest size (`Label` size -1). It never makes a menu wider than 220
  points (`MenuView::kWidest`): the menu is as wide as its longest name, the grey lines may widen it up to 220 and then
  wrap (`MenuView::fitWidth`, before the first frame). A grey line is never cut; keep it to five words.
- What a submenu has chosen goes into `value` (at the right end, before the arrow), not into `sub`.
- A shortcut stands with every key on a cap of its own ("Ctrl+Shift+D" and "⌘⇧D" both give three caps).
- A heading right after a line draws no line of its own.
- The words themselves (shortest names, Every Word With a Capital in menus) follow docs/design/wording.md.
