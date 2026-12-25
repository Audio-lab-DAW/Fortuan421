# The Push 1: lights, pictures, quick access, its window and the tutorial

Ilja, 25 Dec 2026. Picks of round one: LV 3-7-10-12, LC1, ST on M2 / page M3 / held M4 / wait M6 / rec M5, PR3, MO3 quick, PI all, NU5,
WH1-5, SC1 2 4 5 6 7 10, QA1-7 9 12, LD3, SL4, CM4, CH1 2 3 6 7 8 9. Later the same day: a tutorial inside, a window that helps to
find your way, and in it the live setup. Tests: `fortuan_native_ctl_test --out DIR` (`tests/ctl_test.cpp` on a made-up song and clock,
`push_app_test.cpp` and `push_window_test.cpp` on the whole app; pictures in DIR/app).

## Lights (`ctl/push_light.*`)

- **Pads** have twelve even steps to the eye (`padShown`: a colour and a step, turned into what the Push needs). They are sent exactly:
  `F0 47 7F 15 04 00 08 <0-63> 00 Rhi Rlo Ghi Glo Bhi Blo F7`. Four levels are used: **3** rests (large, lit for long), **7** marks (roots, what
  plays, chosen), **10** informs (pictures, numbers, what waits), **12** flashes. Use these names, never a number of your own.
- **Light check** (LC1): two pads, press the brighter one, 21 times. It finds how the steps must be spread on this Push and for these
  eyes (`midi.pushLight`). `eye().steps()` says how many can be told apart.
- **Buttons** have off, half and full. They stay at full and speak by rhythm: on = wave, page = dip, held = heartbeat, waits = fast blink, records =
  on the beat. The Push editor offers every rhythm for every button.
- Few messages: a light is sent only when it changes, a movement has at most twelve steps, nothing runs on a clock of its own
  (`Push1::nextDue`, driven by the app's frame).

## Pictures (`ctl/push_pics.*`)

Every function has one picture and one colour, the same on the pads, on the map of pages, in the window and in the tutorial. `PushPics::show`
plays it for 0.3 s; off = the same picture, drained. Numbers are 5 x 7, roll in, and may have a ladder. A new function: one entry in the
table and one `draw`. Tests set `Push1::still` to see the pads without them.

## Second screen and quick access (`ctl/push1_second.cpp`)

Views that lie over the pads while something is held: map of pages (Select), history (Undo), what can go (Delete, red), song map (Session), notes
(Clip), loop (Shift + Play), left dial (song position; with Undo history, Duplicate copies, Metronome loudness). A view takes the pads' presses
as long as it stands. A page's button held for longer than the hold time only visits the page. User held explains (`push_help.*`, the one table
that says what each control does, for the display, the window and the tutorial).

## Chord Match in three zones (`midiwin/chord_zones.cpp`)

Two rows of chords, one row of tools (Bass, 7, 9, Sus, two inversions, Strum, Hold), five rows of melody whose bright columns fit the chord. Hold latches;
hold it and tap chords = a progression, a bar each; the strip strums; four dials: Spice, Width, Strum, Bass. `cmb.zones` off = the old layout.

## The window (`ctl/push_view.*`, command `view.push`)

- Top: picture and name of the page, track, key, octave, what is switched on, and the sixteen pages to click.
- Left: the Push as it stands (`PushPicture` with `live`): exact lights, what is written on pads and buttons now, display, strip. Everything works:
  pads, buttons, dials (drag or wheel), strip. Right-click a button = Push editor, a chord pad = its menu.
- Right: **Now** (what the last touched control does: tap, hold, Shift, left dial; Teach me this; Change it; four switches), **Learn**, **Live setup**.
- It draws only when the Push's lights or display changed (`Hub::pushPaint`).
- No Push there: "Practise on the picture" (`Hub::practise`), a Push whose messages go nowhere. A real one takes over by itself, closing the window ends it.

## The tutorial (`ctl/push_learn.*`, command `push.learn`)

What the research says and what it became: people skip reading and forget tours, they keep what they did themselves (Nielsen Norman Group on
onboarding; Andersen et al., CHI 2012), and what they had to recall. So:

- One thing to do per step, on the Push itself. What to press blinks there and is outlined in the window, the display's last line says it.
- The step waits until it was done, then a tick over the pads, then the next. Nothing is blocked: play, skip, go back, leave.
- "Show me" sends the same messages a hand would send, then it is your turn.
- Lessons are under a minute, in seven chapters. Go on where you were, or start any single one. Ticks are kept (`midi.pushLearn`).
- "From memory" asks for the same things without lights; they come after 8 seconds or when asked.
- A new function gets a line in `push_help.cpp` and a step or a lesson in `push_learn.cpp`. The test plays every step as its words ask, with
  the Push's own messages, so a lesson that no longer fits the Push fails there.

## Live setup (`core/live_setup.*`, command `push.liveSetup`)

Songs of the set (open, drag, start part, goes on), the parts of the song on screen (add, build a whole song of empty parts ahead: beside the song, or as
the song when it is empty), and the eight dials of the chosen part with Map and Copy to all. These are the dials over the Push's display in Live. Nothing is
kept here: the set is `core/set_list.h`, parts and macros belong to the song (docs `set-list.md`, `live-stage.md`).

## Not known yet

Brightness was never measured on a real Push; the light check is there for that. Whether the strip's lights can be set while it bends notes is taken from
the protocol and from Live's own scripts.
