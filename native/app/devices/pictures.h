// Fortuan Native (task NUI stage 9): device pictures, the left side of every device panel.
// A picture is a pure function of the device's values: one drawing per family (a compressor's curve, a filter's
// response, echo taps, a reverb tail, an LFO, a drive curve, a stereo field, notes, a synth's wave and envelope, the
// physical models' modes...), coloured by the device's group. No timers, no own canvas: the panel repaints the picture
// only when a value changes. Live data (meters, spectra) joins later through the window's meter pass.
#pragma once
#include "devices/catalog.h"
#include <cstdint>
#include <vector>

#include "include/core/SkRect.h"

class SkCanvas;
namespace fn { class TextKit; }
namespace fn::ui { struct Theme; }
#include "devices/voice.h"

namespace fn::dev {

// live levels of the track the device sits on (stage 9b: analysis pictures). Filled by the dock from the engine's
// meters, at most 30 times a second; hist = the last levels (newest last), scope = interleaved L R bytes when the
// engine sends them (only while the Mixer shows scopes).
struct Heard;
struct LiveLevels {
  float l = 0, r = 0, corr = 0;
  std::vector<float> hist;
  std::vector<int8_t> scope;
  bool on = false;  // the transport plays (or the levels still fall)
};

class EqGraph;
class DuckGraph;

struct PicArgs {
  const DeviceDef& d;
  const DeviceState& s;
  SkColor col;             // the device's colour (its group's)
  const ui::Theme& th;
  bool thumb = false;      // a browser card thumbnail: fewer details
  const LiveLevels* live = nullptr;  // analysis pictures draw these when given
  const VoiceLive* voice = nullptr;  // an instrument that listens to the microphone: what it hears
  const TextKit* text = nullptr;    // small numbers in the picture (none in thumbnails)
  EqGraph* eq = nullptr;             // the Pro EQ's own graph (eq.h); without it (a thumbnail) the sum of the bands
  DuckGraph* duck = nullptr;         // the Ducker's (duck.h); without it one beat of its curve
  SkRect r = SkRect::MakeEmpty();    // set by drawPicture: the whole picture
  bool under = false;                // the still picture under moving parts: leave out what the moving parts draw
  const Heard* heard = nullptr;      // an instrument's moving parts: the notes it plays now
};

// the Arpeggiator's 16 steps in its picture: loudness bars, under them the transpose numbers
namespace stepmap {
SkRect inner(const SkRect& r);
SkRect bars(const SkRect& in);
int step(const SkRect& in, float x);  // 0..15
}

// draws the picture of a device into r (screen, grid and the family's drawing)
void drawPicture(SkCanvas* c, const SkRect& r, const PicArgs& a);

// a note effect's notes alone, without the screen (Harmonize's own picture); nothing is drawn for other devices
void drawNotePicture(SkCanvas* c, const SkRect& b, const PicArgs& a);

// the summed curve of Pro EQ bands alone, small (the Mixer's EQ picture); no bands = the flat line
void drawEqCurve(SkCanvas* c, const SkRect& r, const std::vector<Band>& bands, SkColor col, const ui::Theme& th);

// The touch engine's pair: dragging on the picture moves x (left/right) and y (up/down). Either may be null.
struct TouchPair {
  const ParamDef* x = nullptr;
  const ParamDef* y = nullptr;
};
TouchPair touchPair(const DeviceDef& d);

// Pro EQ display mapping (20 Hz .. 20 kHz log, -24 .. +24 dB) inside the picture's inner area
namespace eqmap {
SkRect inner(const SkRect& picture);
float x(const SkRect& in, double hz);
double hz(const SkRect& in, float x);
// half = the gain the top edge stands for (the display range: 6, 12, 24 or 30 dB)
float y(const SkRect& in, double db, double half = 24);
float yFree(const SkRect& in, double db, double half = 24);  // not held inside the picture (curves)
double db(const SkRect& in, float y, double half = 24);
SkColor bandColor(int i);  // the page's EQC12
}  // namespace eqmap

}  // namespace fn::dev
