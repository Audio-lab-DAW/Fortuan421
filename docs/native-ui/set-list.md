# The set list: several songs in a row for a show

Ilja's pick of 25 December 2026 (LX7). A set is a list of songs, each with its parts. While Live is on, the song after the one that
plays is loaded beside it, so it takes over on the bar, like a part, without a gap. Task 6 of the new Live; the parts are in
[live-engine.md](live-engine.md), the row of parts in [live-screen.md](live-screen.md).

## What you see

- **The window** (`set.list`, Live > Set List…, or a right-click on the next song in the row of parts; `core/set_window.cpp`). A card for every
  song: its place, name, tempo, what it does now, and its parts as buttons in the colours of the row of parts. Click a card = play that song,
  click a part = play the song from there, drag a card = another place. A yellow edge = it plays, a dashed blue edge = it waits. The small
  arrow marks the part a song starts with (right-click a part to choose it).
- **Waits for you / Goes on by itself**, for every song. The first is Live as always: the part goes round until you choose. The second plays the
  song through, part after part with their own rules, then the next song follows.
- **Adding songs**: Add this song, Add songs…, or drop `.421` files on the window. A set keeps the paths of the files, not the songs.
- **Several sets**, each with a name, behind the button with the set's name. They are in `set-list.json` in the settings folder.
- **In the row of parts** the next song has a button at the right end, with how it stands. Click = it waits for its moment, again = it does not.
  Key 0 does the same; `set.next` and `set.prev` are commands. **On the Push**: Shift + Session on the Live page; the third line shows it.

A change is made when a part would take over (`live.when`: next bar, next beat, part end, now). Choosing a part of the playing song calls it off.
While it records there is no change of songs.

## How it works

- `SetList` (`core/set_list.h`) holds the sets and does the show, in `frame()`. 1.5 s after a change it gets the next song ready (`prepare`): read
  from its file on a thread of its own, with warped clips and clip devices rendered. A song that is open in a tab is taken from there, with its
  unsaved changes. Then it goes to the engine: `Engine::prepareNext(NextScene)`, `nextSong()` says how it stands.
- **The seam.** The change is a waiting part of the playing song that says "stop" and has the next song's number (`LivePlay::songNumber`,
  100000 above the parts' own; `launchSong`, `songNext`). The engine renders the first second of the next song beforehand (the head). Its audio
  thread starts that on the exact sample; within that second the next song's graph takes the place of the old one, which rings out beside it
  (`thalamus/parts/setlist.inc`, `bridge.inc`; the command is `setnext`).
- **On the screen.** When the engine says `Taken`, the app shows the song without loading it again (`ArrangeScreen::openSong` with `Adopted`)
  and calls `nextShown()`. Between the two, everything the app still says about the song before is left out. A tab the set opened is closed
  again when its song is over and nothing was changed in it.
- **A short stop** instead (`Look::Break`) when the songs can't be loaded side by side: both use the same plug-in instance (one is a copy of the
  other), or the next one could not be made ready. The window says so beforehand. The song then ends at its moment and the next one is opened
  the usual way (`breakTo`).

## What it costs

At rest nothing; the window is painted when something in the set changes. While Live is on, a second song is in memory, silent. Getting it
ready runs on threads of their own; the song that plays never waits for it. Without a set nothing of this runs.

## Tests

- `fortuan_native_set_list_test --out DIR [--theme NAME]`: the whole app on the test clock. `--engine 1`: with 421Thalamus,
  in real time; the recording has a note on every beat through both changes.
- `python3 tools/native-lab/nb_setlist_check.py build/alengine build/albus`: the seam, sample for sample, with one path and two buffers.
- `python3 tools/native-lab/nb_vst3_setlist_check.py build/alengine build/VST3/Release`: two songs with plug-ins beside each other.
