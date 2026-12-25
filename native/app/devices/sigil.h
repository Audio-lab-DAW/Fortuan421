// Fortuan Native: what a Sigil modulator shows (song/sigil.h): its shape as a glowing line and a numbered dot for every knob it
// moves, each with a trail. While the engine plays, the dots stand where the engine has them (core/mod_watch.h), also when other
// modulators, notes or sound move the Sigil itself. While the song stands it moves only under the pointer or right after a
// change, so an open Sigil that nobody touches draws nothing.
// Drawing: the shape as it is, with its points. A drag on the empty ground draws a new one, a drag on a point moves it, a
// double-click on the line adds one, a double-click on a point takes it away.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/sigil.h"
#include "song/vector_map.h"

namespace fn::dev {

SkColor sigilColor(int output);

class SigilField : public ui::View {
 public:
  explicit SigilField(float side = 154);
  void setMod(const fm::Value& m);
  void setTime(double beat, double sec);        // the song plays and is here
  struct Dot { double laps = 0, turned = 0, rate = 0, v = 0; al::sigil::Look look; al::sigil::Pos at; bool heard = false; };
  Dot dot(int output) const;                    // heard: from the engine
  void setDrawing(char which);                  // 'a' or 'b': that shape is drawn on; 0: it moves
  char drawing() const { return fDraw; }
  std::vector<double> points() const;           // of the shape that is drawn on, x, y ... -1..1
  std::function<void(char which, const std::vector<double>& xy, bool done)> onDraw;
  std::function<void()> onMove;                 // the dots moved
  uint64_t drawn = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return "sigil"; }
  SkPoint toView(double x, double y) const;     // a point of the shape in the view

 private:
  int hitPoint(SkPoint p) const;
  int hitLine(SkPoint p, double* x, double* y) const;  // the point after which a new one would stand, -1 none
  void fromView(SkPoint p, double* x, double* y) const;
  void moved(bool force = false);
  float fSide;
  fm::Value fMod;
  double fBeat = 0, fSec = 0, fSetAt = -1, fLast = -1, fShown = -1, fUntil = -1;
  char fDraw = 0;
  int fGrab = -1;
  bool fMovedPoint = false;
  bool fPen = false;
  std::vector<double> fLine;                    // the line under the hand; while a point is dragged: all points
};

// a small still of it for a slot
void drawSigilMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, double beat, double sec, SkColor col, float alpha);

}  // namespace fn::dev
