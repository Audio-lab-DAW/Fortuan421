# Names, notes, screens and "do that again"

Ilja, 24 Dec 2026, picks 37, 45, 46 and 47 of the advanced gestures.

## Rename several (37)

With two or more tracks or clips selected, Rename (Cmd+R, the right-click menus, the menu bar) opens one window for all of
them. "One name" gives every one that name with a number behind it; a name that ends in a number goes on from there
("Vocal 3": Vocal 3, Vocal 4 ...), and the numbers can be switched off. "Replace a word" changes one word in every name that
has it, capitals or not; nothing in the second field takes the word out. The names change on the headers and clips while
typing (`ArrangeScreen::namePreview`), the song changes once: one undo step. Escape, Cancel or a click beside the window
leaves the old names. Clips count in the order of the tracks and of time; a clip with its repeats counts once.

Code: `arrange/rename_many.*`. `newNames()` is the rule for the names, without a window.

## Notes (46)

"Add a note…" in the right-click menu of a track or a clip, or the commands `track.note` and `clip.note`. A yellow mark
shows there is one: a folded corner on a track's header, a small sheet at the right of a clip's name (left of the corner that
repeats the clip; a repeated clip has one for all its repeats). The text stands beside it while the pointer is on it, a click
edits it.

- A clip's note is `note` on the clip in the song, so every copy has it. Linked copies each have their own.
- A track's note is `t.note`, the one its Mixer channel shows.

Code: `arrange/notes_mark.*`.

## Screens (45)

Alt+Shift+1 to 9 keeps what the window shows, Alt+1 to 9 brings it back: the view (Arrangement, Clips, Live), the Mixer, the
devices, the Browser and its tab, the Map, the note editor, the zoom and the place. View > Screens lists them; "Keep, name or
remove a screen" gives them names. They are kept in the settings (`view.screens`), not in the song, so they work in every song.
The note editor opens for the selected clip, else for the first clip with notes on the selected track. In the key set of
Pro Tools Alt+1, 2 and 4 stay its edit modes.

Code: `ease/screens.cpp`, commands `view.screen1` to `9`, `view.screenKeep1` to `9`, `view.screens`.

## Do that again (47)

Alt+R (`edit.again`) runs the last edit once more on what is selected now, and a line says what it did ("Again: Transpose +2").
The last edit is the newest step of the undo history.

- A command or an entry of the clip menu runs again: Reverse, Normalize, Quantize, Transpose, Duplicate ...
- A drag or a field is read from the step: the song before and after it (`read()` in `ease/again.cpp`). Fades, colours, mute,
  names, a track's volume and pan are set to the same value. Gain, moves, lengths and changes of notes happen by the same amount.
- Mute and Solo set what they set, they do not turn over.
- In the note editor it works on the selected notes.
- Not yet: knobs of instruments and effects, automation lines, drawing or deleting clips by hand, recordings. The line says so.

A new kind of edit is repeatable when it is a command that works on the selection, or when its value on the clip or track is
listed in `readClip()` or `read()`.
