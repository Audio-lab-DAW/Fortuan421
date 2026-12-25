// The loop on a ruler: one look and one hand for the arrangement's ruler and the note editor's (Ilja, 25 Dec 2026: looping in
// the note editor works "the same as looping inside of the arrangement with the yellow"). A new thing the loop can do goes here.
#pragma once
#include <functional>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {
class ArrangeScreen;

// the loop as shown and played now, and where it stands on a ruler
struct LoopSpan {
  bool has = false, on = false;
  double a = 0, b = 0;      // song beats
  float x1 = 0, x2 = 0;
};
LoopSpan loopSpan(const ArrangeScreen* A, double beat0, double ppb);  // beat0 = the song beat at x 0

// faint diagonal lines beside the loop, light and dark equally wide (Ilja, 23 Dec 2026)
void drawLoopHatch(SkCanvas* c, float left, float right, float top, float height, double beat0, double ppb);
// the solid band; hot 1 / 2 = the pointer is on its start / end
void drawLoopBand(SkCanvas* c, const Theme& th, const SkRect& band, bool on, int hot);

struct LoopHand {
  // what a press became: undecided (a click there is the ruler's own), a new loop, an end of the loop, the band
  enum class D { None, Pending, NewLoop, EdgeA, EdgeB, Band } d = D::None;
  bool moved = false;
  double beat0 = 0;         // the song beat pressed
  float x0 = 0;
  static constexpr float kReach = 8;

  static int edgeAt(const LoopSpan& L, float x);  // 1 / 2 = on its start / end, 0 = neither
  static bool inBand(const LoopSpan& L, float x) { return L.has && x > L.x1 && x < L.x2; }
  // row: the press is in the loop's own row (the band answers); edges: its ends answer here
  void down(const LoopSpan& L, float x, double beat, bool row, bool edges);
  // the pointer went on; snap = the ruler's grid. A pending press turns into a new loop only through newLoop()
  void drag(ArrangeScreen* A, float x, double ppb, double beat, const std::function<double(double)>& snap, double least);
  void newLoop(ArrangeScreen* A);
  D up(ArrangeScreen* A);   // what it was; Pending = nothing of the loop's, a click
  static void off(ArrangeScreen* A);  // a right-click on the band: looping off, the next one takes the loop away

 private:
  bool fOn = false;
  double fA = 0, fB = 0;    // the loop at the press
};

}  // namespace fn::ui
