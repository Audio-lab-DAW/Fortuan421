# Tutorials, the ? menu and pointing at things

Ilja's picks of 26 Dec 2026: HM3 HJ1 PT1 BX1 TX2 MK3 DM4 EN2 PR3 WH3 LS2 (the picker's codes) and ten new tutorials.
Code: `native/app/lessons/`, `native/app/arrange/tutorial.cpp` (pointing). Test: `fortuan_native_lessons_test`.

## What it is
- **? button** (`help.menu`, help_menu.cpp): a small menu under it. A search (tutorials and short films by name, then commands, then
  tutorials and films by what they teach; Enter takes the first), two doors (Point at things, Tutorials), and Keys / What is new.
- **Point at things** (`help.tutorial`, F1): the app keeps working. A card at the pointer names what is under it, with its key and its
  value now. Esc or the chip at the top ends it. The words are the tips themselves (`tip`, `View::helpAt`), so a new button needs only its tip.
- **Tutorials** (`help.lessons`): one window with all 14 tutorials by goal, and the short films (tips.md) under them. `help.tour` starts
  Look around.
- **A tutorial**: a box beside the thing, with an arrow, that never covers it. All steps are listed and can be clicked. The step has a
  title, one line, and a live line with the value it checks. A ring marks the thing, green shows the result, a chip says what the hand
  does if it is not a plain click (Double-click, Right-click, a key).
- **Show me** plays the step with a drawn hand and puts it back; **Do it for me** does it and keeps it. Both work in any open song, also
  an empty one: missing tracks, notes, loops and sections are added first. Each is one undo step.
- A step that is done gets a tick and waits for **Next**. At the end it asks to keep or take away the tracks it added.
- Progress is a setting (`lessons.progress`).

## How it is built
- `lessons.cpp` and `more_steps.cpp`: the texts (`LessonDef`, `StepDef`). `{file.export}` in a text becomes that command's key now.
- `runner.h`: the state of the running tutorial, the checks of the first four tutorials.
- `Work` (one per check name): `check` done or not, `live` the live line, `place` where and how the hand does it, `fix` does it,
  `prepare` adds what is missing, `enter` when the step begins. `first_steps.cpp` and `more_steps.cpp` fill them.
- `Place`: the ring `r`, `act` (Click, Twice, Drag, Draw, Right, Sweep, Keys), `by` for a drag, `hold` where to grip, `ghost` the green
  result, `type` text to type, `around` a menu it stands in, `first` what has to happen before ("First open the clip").
  `place` is asked again and again, so a step with several presses returns the next one each time.
- Helpers in `places.cpp`: a bar button, a track header, a device's dial, a clip, notes, an empty place, menu rows, adding a track or an
  effect; `helpPlace` for a command without a button. A place under the open note editor turns into closing the editor first.
- `guide.cpp`: the box and the marks, a whole-window layer that lets clicks through. `hand.cpp`: the hand.
- Checks run every 0.15 s through the box's `wakeAt`; nothing moves while nothing changes.

## A new tutorial
Add its texts, its `Work` entries and its goal. Rules: it works in an empty song, a song with one piano track and a normal song; the
ring stands where that very press does the step; one line of text per step, short. Then run:

`fortuan_native_lessons_test --only words,course,mouse,mouseEmpty,mousePiano,look,alone0 --out DIR`

- `mouse`, `mouseEmpty`, `mousePiano` do every step only by pressing where the ring stands.
- `alone0` to `alone5` do Show me and Do it for me in six different songs.
- `look` makes a picture of every step (`--tut melody`, `--theme light`, `--size 1100 700`) and checks that the box never covers the thing.
- `--engine` runs the levels with the real sound engine.
