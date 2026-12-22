// Fortuan Native: MIDI learn on the screen, as the old app had it. While it is on, a click on any knob or fader chooses it (it
// does not move), the next control moved on a controller is linked to it, and every linked knob is outlined. Shift-click =
// linked in this project only, Alt-click = the link is removed, Esc = done.
#pragma once
#include <string>

#include "core/ui/view.h"

namespace fn::ctl {

class Maps;

// Keeps the window's outlines and press filter in step with maps.learnOn(). Call it whenever the maps changed.
void syncLearnMarks(ui::Window& w, Maps& maps);
// the song knob under a window point ("" = none)
std::string knobAt(ui::Window& w, SkPoint p);

}  // namespace fn::ctl
