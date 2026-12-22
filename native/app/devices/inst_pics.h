// Fortuan Native: the instruments' own pictures and their grab points, as in the web app (its task IVT touch engine).
// Each picture says how wide it is, how it is drawn and where its handles sit. PictureView (panel.cpp) does the rest for
// all of them: a handle lights up under the mouse with its number, a drag moves the same values as the dials. Both are pure
// functions of the device's values: no timers, nothing is drawn while nothing changes.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "devices/pictures.h"
#include "include/core/SkPoint.h"
#include "include/core/SkSize.h"

namespace fn::dev {

// one thing you can grab. set() gets the pointer and the way it went since the press; the geometry stays as it was at the
// press, so a picture that rescales while it changes does not run away from the hand.
struct PicHandle {
  enum Look { Dot, Line, Ring, Bright };  // Line: a vertical hairline (from y down to y1)
  std::string id;
  float x = 0, y = 0;
  SkColor c = SK_ColorWHITE;
  std::string tag;                 // what shows beside it: "Cutoff 2.4 kHz"
  std::vector<std::string> keys;   // the values it moves
  std::function<void(DeviceState&, SkPoint p, SkPoint d)> set;
  Look look = Dot;
  float reach = 13, y1 = 0;
  std::string part;                // set() changes this part of the instrument instead of numbers (an FX curve); told on release
};

// what the picture's own buttons and the pen keep between two paints (not in the song)
struct PicUi {
  bool amp = false;                    // Kick designer: the level curve instead of the pitch curve
  bool draw = false;                   // the Draw button is on
  int hover = -1;                      // Drum kit: the pad under the mouse
  double span = 0;                     // Kick designer: the time axis is held during a drag (seconds, 0 = free)
  std::vector<SkPoint> pts;            // the pen's stroke
  std::vector<float> cols;             // Kick designer: the curve under the pen, one height per point
  std::string base;                    // Fractal: the drawing before this stroke
};

struct InstPic {
  float width = 196;
  void (*paint)(SkCanvas*, SkSize, const PicArgs&, const PicUi&) = nullptr;
  void (*handles)(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) = nullptr;
  bool pen = false;      // has Draw and Reset buttons
  bool modes = false;    // has Pitch and Amp buttons
  bool hear = false;     // a click beside the handles plays the instrument
  int hearPitch = 36;
  bool pads = false;     // the Drum kit: 16 pads to click (drum_pads.h)
  bool after = false;    // letting go of a grab point plays the instrument
  bool during = false;   // the instrument plays while a grab point is held
  // a press beside the grab points takes the nearest one: it comes to the pointer (Across: only left / right) or moves with it
  enum Jump { No, There, Across, Near } jump = No;
  // the wheel and a double-click over the picture; true: the state changed, keys: what
  bool (*wheel)(const DeviceDef&, DeviceState&, SkSize, SkPoint, float dy, std::vector<std::string>& keys) = nullptr;
  bool (*twice)(const DeviceDef&, DeviceState&, SkSize, SkPoint, std::vector<std::string>& keys) = nullptr;
};
void addPics2(std::map<std::string, InstPic>& o);  // FX, Percussion, Plant, Sampler, Wavetable, Venom, Bounce (inst_pics2.cpp)
const InstPic* instPic(const std::string& type);  // null: the device has its family's picture

void paintHandles(SkCanvas* c, SkSize s, const PicArgs& a, const std::vector<PicHandle>& hs, const std::string& hot, bool drag);
int handleAt(const std::vector<PicHandle>& hs, SkPoint p);  // the handle under the pointer, -1 = none

// the pen (Kick designer, Fractal): a press, its moves and its end. true: the state changed. keys: what it moved.
bool penDown(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys);
bool penMove(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys);
bool penUp(const DeviceDef& d, DeviceState& s, PicUi& u, std::vector<std::string>& keys);
bool penReset(const DeviceDef& d, DeviceState& s, const PicUi& u, std::vector<std::string>& keys);

// the song's tempo, for pictures drawn in note lengths (Psy Bass, Fractal)
void setPicTempo(double bpm);
double picTempo();
// the song's own audio as low / high pairs (the Sampler's picture); null: no such audio
void setPicSample(std::function<const std::vector<int16_t>*(const std::string& id)> f);

}  // namespace fn::dev
