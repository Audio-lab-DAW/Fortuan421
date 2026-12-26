// Fortuan Native: keys that mean more while they are held (Ilja, 24 Dec 2026).
//   a tool's key: tapped it switches the tool as always; held (half a second, or any use of the mouse while it is down) it lends
//     the tool, and letting go brings the one before back. In the arrangement and in the note editor
//   zoom to the selection (Z, in the arrangement): a tap zooms as always, on letting go; held, the mouse draws a box to zoom to.
//     A tap right after a box goes back
//   split (Cmd/Ctrl+E): the cut at the playhead as always; while it is held, Up and Down or a drag chop into 2, 3, 4, 6, 8 ...
//     equal pieces: the clips, or the selected notes while the note editor has the keyboard
// These go by the command a key runs, so they work with own keys and with the shortcuts of other DAWs.
//   a hold key of the mouse tools (arrange/mouse_tools.h, "hold.Z=eraser"): the left button has that tool while the key is down.
//     No command, no timing; the last key pressed wins
// Nothing here may stay on when a release does not come. It ends when the window loses the keyboard, when a menu, a question or
// a text field takes it, when Command goes down or up (the Mac keeps the release of a letter to itself then), and when the key
// goes down a second time. A press of the mouse keeps the tool it began with until the button is up.
#pragma once

namespace fn { class AppCore; }

namespace fn::ease {

void installHolds(AppCore& app);
// Once: until 26 Dec 2026 the mouse page gave a tool's command an ordinary shortcut when a tool was put on a letter. The keys the
// user gave to those commands become hold keys and the commands get their first keys back. After workshop::install
void toolKeysToHolds(AppCore& app);
void chopInto(AppCore* app, int n);  // the selected clips (or notes) at once, one undo step
extern double (*holdClock)();  // seconds; tests set their own

}  // namespace fn::ease
