// Fortuan Native: keys that mean more while they are held (Ilja, 24 Dec 2026).
//   a tool's key: tapped it switches the tool as always; held (half a second, or any use of the mouse while it is down) it lends
//     the tool, and letting go brings the one before back. In the arrangement and in the note editor
//   zoom to the selection (Z, in the arrangement): a tap zooms as always, on letting go; held, the mouse draws a box to zoom to.
//     A tap right after a box goes back
//   split (Cmd/Ctrl+E): the cut at the playhead as always; while it is held, Up and Down or a drag chop into 2, 3, 4, 6, 8 ...
//     equal pieces: the clips, or the selected notes while the note editor has the keyboard
// It goes by the command a key runs, so it works with own keys and with the shortcuts of other DAWs.
#pragma once

namespace fn { class AppCore; }

namespace fn::ease {

void installHolds(AppCore& app);
void chopInto(AppCore* app, int n);  // the selected clips (or notes) at once, one undo step
extern double (*holdClock)();  // seconds; tests set their own

}  // namespace fn::ease
