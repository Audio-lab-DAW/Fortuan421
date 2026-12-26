// Fortuan Native: the loops kept by name in the arrangement's ruler (Ilja's pick LN3, 26 Dec 2026; the song's side is
// song/kept_loops.cpp). Each is a thin bracket along the ruler's top edge, behind the numbers and the loop itself: a click makes
// it the loop, a right-click has its menu. Drawn with the ruler, so a playing song repaints nothing of it.
#pragma once
#include <string>

#include "core/ui/view.h"

namespace fn::ui {
class ArrangeScreen;
class ArrRuler;

constexpr float kKeptH = 7;  // how far a bracket's ends reach down

SkRect keptRect(const ArrangeScreen* A, int i);   // on the ruler
int keptAt(const ArrangeScreen* A, SkPoint p);    // the one under this place of the ruler, -1 = none. The loop's ends go first
bool keptIsLoop(const ArrangeScreen* A, int i);   // it is the loop now: what is done to it there is done to the loop
void drawKept(SkCanvas* c, const ArrRuler* v, const ArrangeScreen* A, const std::string& hot);
void drawKeptName(SkCanvas* c, const Ctx& x, const ArrangeScreen* A, const std::string& hot);  // over the numbers

// the ruler's hand on them
struct KeptHand {
  std::string hot;            // the one under the pointer: its full colour and its name
  void hover(ArrRuler* r, const ArrangeScreen* A, int i);  // -1 = none
  // a left press: on a bracket, or with Cmd / Ctrl on the loop itself (it gets a name). They count when nothing was dragged
  void down(const ArrangeScreen* A, SkPoint p, bool names);
  bool up(ArrangeScreen* A, bool moved);  // true = the click was for a kept loop

 private:
  std::string fDown;
  bool fNames = false;
};

}  // namespace fn::ui
