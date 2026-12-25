// Fortuan Native: a changed piece of an automation curve put back into its line (the handles: arrange/range_box.h, the change
// itself: song/range_shape.h). This is the sum alone.
#pragma once
#include <vector>

#include "song/song.h"

namespace fn::ui {

// the dots from a to z of the line, from beat 0, one on each end. Of a jump on an edge only the side inside counts
std::vector<song::Pt> boxPiece(const std::vector<song::Pt>& p, double a, double z);
// the line with `piece` (beats from 0) lying from a1 to z1, where a..z was. What lies outside keeps its values (from: where the
// line can start, to: where it ends), a longer piece covers what comes after it, a shorter one holds its end value up to its old end
std::vector<song::Pt> boxLay(const std::vector<song::Pt>& p, std::vector<song::Pt> piece, double a, double z, double a1, double z1, double from, double to);

}  // namespace fn::ui
