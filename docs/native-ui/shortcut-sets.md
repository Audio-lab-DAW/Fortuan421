# The shortcuts of other DAWs

Ilja, 24 Dec 2026: "for people that come from other programs, it might be easier to use shortcuts that are based from
FL Studio or Pro Tools or Logic. So you should be able to turn it on in the settings, and it has to work flawlessly."

**Settings > General > Help on screen > Shortcuts like** (`keys.set`), and the same choice at the top of the Keyboard
shortcuts window. Fortuan (the start), Ableton Live, Bitwig Studio, Cubase, FL Studio, Logic Pro, Pro Tools, REAPER, Reason,
Studio One. Fortuan's own keys are in [shortcuts.md](shortcuts.md).

## How a set works

- The tables are text in `native/app/ease/key_sets.cpp`; the grammar stands at the top of that file. Cmd is Ctrl on Windows;
  `mac:` and `win:` mark the keys that differ, `Ctl` is the Mac's Control key.
- A command that a set names has the keys of the set and no others. Every other command keeps Fortuan's key where the set
  leaves that key free. The palette and this list of keys never go without a key.
- A key that does something in that DAW and nothing in Fortuan is **quiet** (`?` in the table): a short message says what is
  missing. It never runs Fortuan's own command on that key, which would surprise the hands. The shortcuts window lists the
  quiet keys at the end, under "In Logic Pro, not in Fortuan".
- Keys a person changed by hand lie on top (`workshop::rebase`). They stay when the set changes. "Reset all" goes back to the
  keys of the set that is on.
- Menus and tooltips show the key that works now: a menu entry names its command (`shortcut = "=clip.split"`,
  `Window::menuKey`), never a key in its text.
- `area` in a table: `*` everywhere, `a` the arrangement, `n` the note editor. The note editor's keys win while it has the
  keyboard, and the arrangement's edit keys then do nothing.

## What works in another way while a set is on

| What | Fortuan | With another DAW's keys |
|---|---|---|
| Tool keys | the same key again goes back to the pointer | the tool stays, a key of its own is the pointer |
| T in Logic | - | opens the tool menu, the next letter picks the tool (T T is the pointer) |
| Cmd+Z in FL Studio | undo | undo, and again: redo (Cmd+Alt+Z goes further back) |
| Shuffle, F1 in Pro Tools | on and off | on; Slip or Grid leave it |
| Enter | presses the button that was clicked last | is a transport key where that DAW has one; a button reached with Tab keeps it |
| Number pad | the same as the digits | keys of their own (locators, transport, markers) |
| Cmd+H on the Mac | hides the app | belongs to the set where that DAW uses it (Pro Tools, FL Studio) |

The functions that Fortuan did not have are commands in `native/app/ease/set_commands.cpp`. They are in the palette for
everyone, and anybody can give them a key.

## Where the keys come from

| DAW | Source |
|---|---|
| Ableton Live | <https://www.ableton.com/en/manual/live-keyboard-shortcuts/> |
| Bitwig Studio | <https://tutorialtactic.com/blog/bitwig-studio-shortcuts/>, <https://www.muted.io/bitwig-keyboard-shortcuts/> |
| Cubase | <https://archive.steinberg.help/cubase_pro_artist/v9/en/cubase_nuendo/topics/key_commands/key_commands_default_c.html>, <https://www.steinberg.help/r/cubase-pro/14.0/en/cubase_nuendo/topics/key_commands/key_commands_zoom_category_c.html> |
| FL Studio | <https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_shortcuts.htm> |
| Logic Pro | <https://support.apple.com/guide/logicpro/lgcp02bf31b6/mac> and the key command lists at <https://www.oreilly.com/library/view/logic-pro/9780137904389/app02.xhtml> |
| Pro Tools | <https://resources.avid.com/SupportFiles/PT/Pro_Tools_Shortcuts_2025.10.pdf> (Keyboard Focus on, as it starts) |
| REAPER | <https://user.cockos.com/%7Eglazfolk/ReaperKeyboardShortcuts.pdf>, <https://tutorialtactic.com/blog/reaper-shortcuts/> |
| Reason | <https://docs.reasonstudios.com/reason13/key-commands> |
| Studio One | <https://pae-web.presonusmusic.com/downloads/products/pdf/Studio_One_Pro_7_Key_Command_Sheet.pdf> |

Not found in a source, from general knowledge: Shift+S, M, R and I in Pro Tools (solo, mute, arm, monitor) and Cmd+M in REAPER
(the Mixer). Logic runs on the Mac only: on Windows its Cmd keys are Ctrl and its Control keys are left out.

## Adding a key or a DAW

Write the line in the table; `fortuan_native_keysets_test` does the rest: every line names a command, no key does two jobs,
every key of every set is pressed with the table of the Mac and with that of Windows and has to reach its command, and the new
commands are run on a song. A new DAW is a new table and a line in `kTables`; Settings and the window take it from there.
