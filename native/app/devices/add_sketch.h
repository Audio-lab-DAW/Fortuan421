// The drawing on the "+ Add effect" strip after a track's last device (Settings > Look > Sketch drawings).
// Rules (Ilja, 23 and 25 Dec 2026): one line weight, simple and quiet, always in its true shape: it repeats or stops where
// its room ends and is never pulled to a height. Nothing stands on top of it. It works on the whole strip and on each half
// when the strip has two buttons. ONE path that is stroked once, so lines that cross never look thicker; built once per
// size (nothing is computed while the strip stands still).
#pragma once
#include "include/core/SkPath.h"

namespace fn::dev {
constexpr float kSketchHalf = 11;  // it goes this far to both sides of the middle at most
// A plain wave comes in at the top and is changed on its way down to the "+". x = 0 is the middle, y = 0 the end beside the
// words, it goes up (negative y) for at most `room` points; scale makes the whole drawing smaller, for a short room
SkPath addSketch(float room, float scale = 1);
}  // namespace fn::dev
