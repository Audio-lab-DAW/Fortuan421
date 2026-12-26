# Tips: every shortcut on the real thing

Ilja, 24 Dec 2026: "in the tutorial mode [...] have like a tips button where we have all these functions with the visualizations", and
"visualized with the actual real program. Mixed with your own visuals, so everything looks exactly like it does in the real program."

Where: the short films in the Tutorials window and in the search of the ? menu ([tutorials.md](tutorials.md)), Help > Tips…, command `help.tips`. A list of the
functions by area on the left; on the right the stage, the keys that light up while they are held, and one or two lines of text.
Arrow keys go through the list, Escape closes.

## How a tip works

- `native/app/tips/stage.*` holds a second `ui::Window` with the app's own `ArrangeScreen` (headers, timeline, note editor, Mixer), a small
  demo song (`demo_song.*`) and the silent engine. It never touches the open song.
- A tip is a list of steps (`Act`): go there, press, drag, hold keys. They are sent as real pointer events, so a tip shows what the app
  does, in the theme the user has. Ours are only the hand, the ring where it presses and the key line.
- After each round the song goes back by undo and the tip starts again.
- It costs nothing while the window is closed. Open, the stage asks for frames only while the hand or the picture moves.

## Add a tip (every new gesture or shortcut gets one)

One entry in the table of `native/app/tips/tips.cpp`:

    {"clip.stretch", "Clips", "Stretch a clip", "Hold Shift and drag an edge: ...",      // id, area, title, text
     {{kShift}, {0, Key::Unknown, "drag an edge"}}, kMid, {},                          // keys, size of the picture, set-up
     [](Act& a) { a.to(clip(kGuitar, 1, 1, 0.75f, -3)).hold(kShift).drag(by(8, 0), 1.8).hold(0); },  // what the hand does
     [](Screen& A) { return is(clipOf(A, kGuitar, 1).len, 16); }},                     // proof that it happened

- The id stays for good. `{Alt}` and `{Mod}` in the text are named as on this computer (Option and Command on a Mac).
- `clip(track, clip, x, y, dx, dy)` is a point of a clip (x and y from 0 to 1, plus points); `by(beats, rows)` and `moved(dx, dy)` start
  from where the hand is; `button`, `volume`, `strip` are the headers' and the Mixer's controls.
- The app's command registry isn't on the stage: a key step runs what its command does. Give the command's id as the last field, then the
  key line shows the key the user has set for it.
- A key that stays down while the mouse works: `keep(key, mods, what it does)` ... `let(what letting go does)`.
- The hand can only show what is in the picture. Choose a small size (`kSmall`) for something small, and keep the result inside it.

Test: `build/fortuan_native_tips_test --out DIR [--only ID] [--film ID]` plays every tip twice from the start, asks its proof, writes
one picture per tip, and checks the window and that the open song is untouched. A change to a gesture that breaks its tip fails here.
