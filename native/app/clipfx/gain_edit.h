// Fortuan Native: drawing and editing a clip's gain line (c.cd.gl), the same on the Gain Line device's picture and right on
// the clips in the arrangement ("Draw on clips"), as in the old web app (cdgDrawClip, cdgDown).
#pragma once
#include <functional>
#include <vector>

#include "clipfx/settings.h"
#include "core/ui/view.h"

class SkCanvas;

namespace fn::clipfx {

// where the line is: x = x0 + (beat - b0) * ppb, and 0 dB at a quarter from the top of y0 .. y0 + h
struct GainGeo {
  double x0 = 0, ppb = 1, b0 = 0, b1 = 1, y0 = 0, h = 1;
  float x(double beat) const { return (float)(x0 + (beat - b0) * ppb); }
  double beat(float px) const { return std::clamp(b0 + (px - x0) / ppb, b0, b1); }
  float y(double db) const;
  double db(float py) const;  // in tenths
};

class GainEdit {
 public:
  using Put = std::function<void(const std::vector<GainPt>& line, bool live)>;  // live = more follows, end() closes the undo step
  bool press(std::vector<GainPt> g, const GainGeo& G, SkPoint p, uint32_t mods, int clicks, const Put& put);
  void drag(std::vector<GainPt> g, const GainGeo& G, SkPoint p, uint32_t mods, const Put& put);
  void release() { fHow = None; fDot = -1; }
  bool held() const { return fHow != None; }
  int dot() const { return fHow == None || fHow == Bend ? -1 : fDot; }  // the dot being moved
  static void erase(std::vector<GainPt>& g, int i) { g.erase(g.begin() + i); }
  static int dotAt(const std::vector<GainPt>& g, const GainGeo& G, SkPoint p);

 private:
  enum { None, Dot, Draw, Bend } fHow = None;
  int fDot = -1;
  float fX = 0, fY = 0;
  double fBend = 0;
};

// the line between xa and xb, dark edge under white; dots: with its dots, `held` = the one being moved (with its level)
void drawGainLine(SkCanvas* c, const ui::Ctx& x, const std::vector<GainPt>& g, const GainGeo& G, float xa, float xb, bool dots, int held);

}  // namespace fn::clipfx
