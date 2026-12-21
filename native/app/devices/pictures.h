// Fortuan Native (task NUI stage 9): device pictures, the left side of every device panel.
// A picture is a pure function of the device's values: one drawing per family (a compressor's curve, a filter's
// response, echo taps, a reverb tail, an LFO, a drive curve, a stereo field, notes, a synth's wave and envelope, the
// physical models' modes...), coloured by the device's group. No timers, no own canvas: the panel repaints the picture
// only when a value changes. Live data (meters, spectra) joins later through the window's meter pass.
#pragma once
#include "devices/catalog.h"
#include "include/core/SkRect.h"

class SkCanvas;
namespace fn::ui { struct Theme; }

namespace fn::dev {

struct PicArgs {
  const DeviceDef& d;
  const DeviceState& s;
  SkColor col;             // the device's colour (its group's)
  const ui::Theme& th;
  bool small = false;      // a browser card thumbnail: fewer details
};

// draws the picture of a device into r (screen, grid and the family's drawing)
void drawPicture(SkCanvas* c, const SkRect& r, const PicArgs& a);

// The touch engine's pair: dragging on the picture moves x (left/right) and y (up/down). Either may be null.
struct TouchPair {
  const ParamDef* x = nullptr;
  const ParamDef* y = nullptr;
};
TouchPair touchPair(const DeviceDef& d);

// Pro EQ display mapping (20 Hz .. 20 kHz log, -18 .. +18 dB) inside the picture's inner area
namespace eqmap {
SkRect inner(const SkRect& picture);
float x(const SkRect& in, double hz);
double hz(const SkRect& in, float x);
float y(const SkRect& in, double db);
double db(const SkRect& in, float y);
SkColor bandColor(int i);  // the page's EQC12
}  // namespace eqmap

}  // namespace fn::dev
