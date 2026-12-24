// Fortuan Native: the box around a piece of an automation curve (a time range on one lane): its top and bottom make the curve
// stronger or weaker, a corner tilts it, a side stretches it in time. This is the sum alone; the gestures are in lane_box.cpp.
#pragma once
#include <vector>

#include "song/song.h"

namespace fn::ui {

struct BoxShape {
  double a = 0, z = 0;            // the piece, in the line's beats
  double lo = 0, hi = 0;          // the lowest and highest value in it
  double a1 = 0, z1 = 0;          // where it lies now
  double t0 = 0, t1 = 0, b0 = 0, b1 = 0;  // the box's top and bottom now, at its left and right end
  bool fromTop = true;            // a flat piece: it goes with the top (else with the bottom)
  bool flat() const { return hi - lo < 0.005; }
  bool still() const { return a1 == a && z1 == z && t0 == hi && t1 == hi && b0 == lo && b1 == lo; }
};

// the box of the dots from a to z, untouched; false = there is nothing to put a box around
bool boxOf(const std::vector<song::Pt>& p, double a, double z, BoxShape& s);
// the line with its piece put into the box as it is now. What lies outside keeps its values (from: where the line can start,
// to: where it ends), a longer piece covers what comes after it, a shorter one holds its end value up to its old end
std::vector<song::Pt> boxApply(const std::vector<song::Pt>& p, const BoxShape& s, double from, double to);

}  // namespace fn::ui
