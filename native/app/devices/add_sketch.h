// The faint drawings behind "+ Add effect" at the end of a device chain (Settings > Look > Sketch drawings).
// Rules (Ilja, 23 Dec 2026): one line weight, centred on the box, simple and quiet. Every drawing is ONE path that is
// stroked once, so lines that cross or touch never look thicker, and it is built once per size (nothing is computed
// while the slot stands still).
#pragma once
#include "include/core/SkPath.h"
#include "include/core/SkRect.h"

namespace fn::dev {
constexpr int kAddSketches = 8;
// kind wraps around; the drawing is centred in box and keeps 14 pt free at every side
SkPath addSketch(int kind, SkRect box);
const char* addSketchName(int kind);
}  // namespace fn::dev
