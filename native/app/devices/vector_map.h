// Fortuan Native: what a Vector Map modulator shows (song/vector_map.h): the field with its particles and the two range bars,
// and one row per output (which particle, which of its values, how far it moves the knob, where it stands now).
// The field follows the song while it plays. While the song stands it runs only under the pointer or right after a change,
// so an open modulator that nobody touches draws nothing.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/vector_map.h"

namespace fn::dev {

SkColor particleColor(int i);

class VectorField : public ui::View {
 public:
  explicit VectorField(float side = 140);
  void setMod(const fm::Value& m);
  void setSec(double sec);                    // the song plays and is here
  al::vmap::Dot dot(int i) const;             // where a particle stands now
  const al::vmap::Par& par() const { return fP; }
  bool follows() const { return fSec >= 0; }  // the picture is the engine's movement (else it runs freely)
  std::function<void()> onMove;               // the particles moved
  std::function<void(double x0, double x1, double y0, double y1)> onRange;
  uint64_t drawn = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return "vector map field"; }
  SkRect square() const { return SkRect::MakeXYWH(20, 4, fSide, fSide); }

 private:
  struct Hit { char bar = 0; int part = 0; };  // part: 0 the low end, 1 the high end, 2 the middle
  Hit hit(SkPoint p) const;
  double at(char bar, SkPoint p) const;
  void range(double* lo, double* hi, char bar) const;
  void freeRun(double dt);
  void moved(bool force = false);
  float fSide;
  fm::Value fMod;
  al::vmap::Par fP;
  al::vmap::Field fF;
  std::shared_ptr<const al::vmap::Track> fTrack;
  std::vector<al::vmap::Dot> fTrail;          // of the free run: fTrailN moments x 16, the newest first
  double fSec = -1, fSetAt = -1, fLast = -1, fShown = -1, fUntil = -1, fTrailT = 0;
  Hit fDrag;
  double fFrom = 0, fLo = 0, fHi = 1;
};

// a small still of the field for a slot
void drawVectorMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, double sec, float alpha);

// how far an output moves its knob, -100 to 100 %: drag sideways, double-click turns it round; a line under it shows the value now
class DepthBar : public ui::ValueView {
 public:
  DepthBar(std::string name, float depth, SkColor color);
  float depth() const { return fV * 2 - 1; }
  void setNow(double v, bool twoWays);
  // another value than a depth: double-click brings its default back; oneWay: 0 to 100 %
  void setPlain(bool oneWay, float def) { fPlain = true; fOneWay = oneWay; defaultValue = def; invalidate(); }
  void setMoved(bool on, float lo, float hi);           // a lane or a modulator moves it: a line shows how far
  std::function<void(SkPoint at)> onMenu;               // right click, window coordinates
  std::function<void()> onPress, onRelease;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override { invalidate(); }
  void valueChanged() override { invalidate(); }
  std::string describe() const override { return "depth on " + fName; }

 private:
  std::string fName;
  SkColor fColor;
  float fNow = 0, fLo = 0, fHi = 0;
  bool fTwo = true, fPlain = false, fOneWay = false, fMoved = false;
};

}  // namespace fn::dev
