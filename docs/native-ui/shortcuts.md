# Keyboard shortcuts: the keys of Ableton Live and Bitwig Studio

Ilja, 24 Dec 2026: "make them exactly or very close to like Ableton and Bitwig, and add functions that aren't in the DAW
that should be there because it's a shortcut that Ableton has."

The table is `kKeys` and `kSecond` in `native/app/ease/keys.cpp`; the commands that came with it are in
`native/app/ease/daw_keys.cpp`. `docs/commands.md` (made by the test program) lists every command with its key.

The shortcuts of other DAWs (FL Studio, Logic, Pro Tools and more) can be chosen in Settings > Shortcuts, where every
key is shown on the picture of the keyboard and in a list and can be changed with a click ([ui-toolkit.md](ui-toolkit.md), last
section): [shortcut-sets.md](shortcut-sets.md).

## The rule

1. A function Ableton Live has gets Live's key.
2. A function only Bitwig has a key for gets Bitwig's key. Where both have one and they differ, Live's is the first key
   and Bitwig's a second key, when it is free.
3. A key Fortuan had before stays as a second key where Live and Bitwig leave it free.
4. Cmd on the Mac is Ctrl on Windows. Two keys differ by computer, as in Live: Follow and Full screen.

Sources: the Live 12 manual, chapter "Live Keyboard Shortcuts", and Ableton's article "New Keyboard Shortcuts in Live 12";
the Bitwig Studio user guide and its shortcut lists.

## Everywhere

| Key | Does | From |
|---|---|---|
| Space | Play / stop | Live, Bitwig |
| Shift+Space | Play on from where it stopped | Live |
| Home | Go to start | Live |
| F9 (also Shift+R) | Record | Live |
| F10 | Back to arrangement | Live |
| O | Metronome | Live |
| L | Loop on / off | Fortuan |
| Shift+L | Live on / off | Fortuan |
| Alt+. and Alt+, | Next, previous section of the song: the playhead goes to its start and it is selected | Fortuan |
| 1 to 9 while Live is on | The parts of the song (in the note editor they stay its tools) | Fortuan |
| Cmd+L | Loop the selection (nothing selected: loop on / off) | Live, Bitwig |
| Cmd+Shift+L | Select what is in the loop | Live |
| Cmd+Shift+C | Capture what you just played | Live |
| Cmd+M | MIDI learn | Live (MIDI map) |
| M | Play notes with the computer keyboard | Live |
| Cmd+N, Cmd+O, Cmd+S, Cmd+Shift+S, Cmd+Q, Cmd+, | Start screen, open, save, save as, quit, settings | Live |
| Cmd+W | Close the song | Bitwig |
| Cmd+Shift+R | Export | Live |
| Alt+R | Do that again: the last edit on what is selected now | Fortuan |
| Alt+1 to 9 | Bring back a screen | Fortuan |
| Alt+Shift+1 to 9 | Keep what is shown now as that screen | Fortuan |
| Cmd+Shift+E | Export MIDI | Live |
| Cmd+Z, Cmd+Shift+Z, Cmd+Y | Undo, redo | Live |
| Cmd+R | Rename (the clips, else the tracks; several selected: all of them) | Live, Bitwig |
| Cmd+E (also Shift+S) | Split (with a time range: at its edges) | Live, Bitwig |
| Cmd+T (also Cmd+Shift+A) | New audio track | Live |
| Cmd+Shift+T (also Cmd+Shift+I) | New instrument track | Live |
| Cmd+Alt+T | New return track | Live |
| Cmd+G, Cmd+Shift+G | Group, ungroup | Live |
| Cmd+Alt+Shift+F | Freeze | Live |
| S | Solo the selected track | Live |
| C | Arm the selected track | Live |
| A | Automation mode: every track's lanes | Live |
| Cmd+1, Cmd+2 (also , and .) | Narrower, wider grid | Live (Bitwig: , and .) |
| Cmd+3 | Triplet grid | Live |
| Cmd+4 | Snap on / off | Live |
| Cmd+5 (also /) | Adaptive or fixed grid | Live (Bitwig: /) |
| Cmd+Alt+M (also Shift+M) | Mixer | Live |
| Cmd+Alt+B (also Cmd+Alt+5) | Browser | Live |
| Cmd+F | Search in the browser | Live |
| Cmd+Alt+O (also Shift+O) | Song overview | Live |
| F12, Cmd+Alt+4, D, Shift+D | Devices | Live (D: Bitwig) |
| Cmd+Alt+3 | Note editor | Live (clip view) |
| Option+Shift+F on the Mac, Ctrl+Shift+F on Windows | Follow the playhead | Live |
| Ctrl+Cmd+F on the Mac, F11 on Windows | Full screen | Live |
| Cmd+K (also Cmd+Enter) | Command palette | Fortuan (Bitwig: Ctrl+Enter) |
| Cmd+/, Shift+/, F1, F6 | Shortcuts window, key sheet, Point at things, next area | Fortuan |

## In the arrangement

| Key | Does | From |
|---|---|---|
| Cmd+C, X, V, A, D, Delete | Copy, cut, paste, select all, duplicate, delete | Live, Bitwig |
| 0 | Deactivate the selection (the range, the clips, else the track) | Live |
| Shift+G | Tie the selected clips together; again: untie | Bitwig, Reaper have groups of clips |
| Cmd+J | Join clips and fill the gaps (consolidate, glue) | Live, Bitwig |
| Cmd+Shift+J | Crop the clips to the time range | Live |
| Cmd+B | Bounce | Live 12.2, Bitwig |
| Cmd+Alt+V | Paste as audio | Live (paste bounced audio) |
| Cmd+Alt+F | Create fade or crossfade | Live |
| Cmd+Alt+Backspace | Delete the fades | Live |
| F | Fade tool | Live (fade handles) |
| B (also 3) | Draw tool | Live (Bitwig: 3) |
| 1, 2, 4, 5 | Pointer, time range, eraser, scissors | Bitwig |
| T | Mouse tools menu | Fortuan |
| Cmd+T with a marquee or selected clips (or double-click in a marquee) | Transform: its handles on or off, or a marquee with handles around the clips. With neither: a new audio track. Cmd+Shift+A and the Track menu still make an audio track | Photoshop |
| Cmd held on a handle | Slant a side, the top or the bottom; squeeze a corner (the diamonds do it without a key) | Photoshop |
| Shift held on a handle or a side of the marquee | Finer and off the grid | Photoshop |
| Alt held on a handle or a side of the marquee | Both sides at once | Photoshop |
| Alt+D | Marquee: copy it and change it again | Photoshop (Transform Again) |
| Alt+Space | Marquee: play only what is in it | - |
| Space held while a marquee is drawn | Move it instead of growing it | Photoshop |
| Shift+W | Warp tool | Fortuan (W is Fit width in Live) |
| Hold a tool's key | That tool only while the key is down: for a short move, or longer than half a second. A tap switches | Bitwig |
| Hold a key you put a tool on (Settings > Shortcuts > Mouse tools) | That tool only while the key is down, without any timing; a tap does nothing, and the key's command waits until the tool is off it | Fortuan |
| Y | Listen tool: press on a clip to hear only it; on the ruler or empty ground, pull the song's sound back and forth | Fortuan |
| Cmd+E held, then Up or Down (or drag) | Chop into 2, 3, 4, 6, 8 ... equal pieces | Live 12 |
| R | Reverse the selected audio clips | Live |
| Cmd+U (also Q) | Quantize the clip | Live (Bitwig: Q) |
| Cmd+Shift+M | Insert an empty MIDI clip | Live |
| Cmd+I (also Cmd+Shift+P) | Insert silence (as long as the range; without one a window asks how much) | Live (Bitwig) |
| Cmd+Shift+Delete (also Shift+Backspace) | Delete time | Live (Bitwig) |
| Cmd+Shift+D | Duplicate time | Live, Bitwig |
| Cmd+Shift+X, Cmd+Shift+V | Cut time, paste time | Live, Bitwig |
| U, Alt+U | Fold or unfold the track, every group | Live |
| Up, Down | Select the track above, below | Live |
| Cmd+Down, Cmd+Up | The next, previous take in the time range (without one: at the cursor) | Live |
| Enter | Rename the selected section (click one under the ruler) | Fortuan |
| Alt+L | Loop the selected section; again: the loop ends | Fortuan |
| Alt+Up, Alt+Down | Move the selected clips a track up, down | Fortuan |
| Left, Right | Move the selected clips by a grid step (Shift: 4; snap off: 1/64 note) | Live, Bitwig |
| Alt+Left, Alt+Right (Windows also Ctrl+Left, Right) | Playhead to the previous or next hit (transient), clip edge or marker | Live |
| with Shift | Select back or on to that hit | Live |
| Shift and drag a clip's edge | Stretch it with everything in it, audio and MIDI on the grid (all selected clips as one block; Cmd / Ctrl with it: off the grid) | Live |
| Shift+Alt and drag on a clip | Slip: what is in it moves in grid steps, the clip stays, audio and MIDI (with a time range: only the part in it; Cmd / Ctrl added on the way: off the grid) | Live |
| Shift+Alt+Cmd / Ctrl held at the press, and drag on a clip | Rotate: what leaves it on one side comes back on the other, audio and MIDI (with a time range: only the part in it) | - |
| Drag an edge, a fade, its bend or the gain of one of several selected clips | The same change on all of them, each up to its own limit | Live, Pro Tools |
| Drag the dot on the border of two audio clips | Crossfade over the border; its ends, middle and dot change it, a double-click on an end removes it | Live, Bitwig |
| Shift+Cmd / Ctrl and drag a clip | A linked copy (was Shift+Alt) | |
| Cmd / Ctrl and drag a time range | Copy it (was Shift+Alt) | |
| Z, X | Zoom to the selection, zoom back | Live |
| Z held and a drag | Zoom to the box, in time and height. X, or a tap on Z right after it, goes back | Fortuan |
| W, H | Fit the song's width, all tracks in the height | Live |
| +, - | Zoom in, out on time | Live |
| Alt++, Alt+- | Taller, lower tracks | Live |
| Tab | Clips view | Live |
| Shift+Tab | Devices | Live |
| E (also P) | Note editor | Bitwig |

## In the note editor

| Key | Does | From |
|---|---|---|
| Cmd+U (also Q) | Quantize | Live (Bitwig: Q) |
| Cmd+Shift+U (also Alt+Q, Shift+Q) | Quantize window | Live (Bitwig) |
| 0 | Deactivate (mute) the selected notes | Live |
| B | Draw mode on / off | Live |
| 1, 3, 4, 5 | Select, Draw, Erase, Slice | Bitwig |
| 2, 6, 7, 8, 9, Y | Paint, Velocity, Mute, Hand, Zoom, Listen | Fortuan |
| P, D, C, T | Draw, Erase, Slice, Mute | Fortuan |
| Hold a tool's key | That tool only while the key is down | Bitwig |
| Cmd+E held, then Up or Down (or drag) | Chop the selected notes into equal pieces | Live 12 |
| F | Fold | Bitwig |
| W, H, Z, X | Fit width, fit height, zoom to the selected notes, zoom back | Live |
| Cmd+Shift+A | Invert the selection | Live |
| Alt+Left, Alt+Right | Select the previous, next note (the same key first) | Live, Bitwig |
| Alt+Up, Alt+Down | Select the nearest higher, lower note | Live, Bitwig |
| Cmd+Up, Cmd+Down | Louder, softer | Live |
| Cmd+Alt and drag a note up or down | Its velocity, and that of all selected notes | Fortuan |
| Cmd+Alt+V | Type the velocity of the selected notes | Fortuan |
| Up, Down, Shift+Up, Shift+Down | Semitone, octave | Live, Bitwig |
| Cmd+D | Duplicate | Live, Bitwig |
| E, Shift+Tab | Close the editor, devices | Bitwig, Live |

## What changed for someone who knew the old keys

| Old key | Was | Now |
|---|---|---|
| C | Metronome | Arm the track. The metronome is O |
| R | Record | Reverse the clip. Record is F9 or Shift+R |
| X | Mixer | Zoom back. The Mixer is Cmd+Alt+M or Shift+M |
| W | Warp tool | Fit the song's width. The warp tool is Shift+W |
| Shift+Space | Stop | Play on from where it stopped. Space stops |
| Cmd+E | Export | Split. Export is Cmd+Shift+R |
| Cmd+U | Loop the selected clips | Quantize. Loop the selection is Cmd+L |
| Cmd+L | MIDI learn | Loop the selection. MIDI learn is Cmd+M |
| Cmd+3 | Arrangement | Triplet grid |
| Cmd+Shift+T, Cmd+Shift+L | Next theme, Light mode | New instrument track, Select what is in the loop |
| Cmd+Shift+F | Full screen | Follow (Windows). Full screen is F11, on the Mac Ctrl+Cmd+F |
| Shift+Tab | Live view | Devices |
| Up, Down | Move the clips a track | Select the track. Alt+Up, Alt+Down move the clips |
| Alt+Left, Alt+Right | Move the clips by 1/64 note | Jump to the hit. Fine steps: switch snap off (Cmd+4) |
| Note editor: M, E, B, H, Z | Mute, Select, Paint, Hand, Zoom | 0, 1, 2, 8, 9 (B is Draw mode, H and Z fit and zoom) |
| Note editor: Cmd+B | Duplicate | Cmd+D |

Every key can still be changed in Help > Keyboard Shortcuts.

## Left out

- F1 to F8 as track activators (Live): F1 is Point at things and F6 the next area.
- Cmd+Alt+P, plug-in windows (Live): no command for it yet.
- Cmd+E and Cmd+J on notes (chop, join), K (highlight scale): the note editor has no such commands yet.
- Copy time has no key: Cmd+Shift+C is Capture, as in Live 12.
