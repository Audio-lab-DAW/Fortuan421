// Fortuan Native: the shapes of the Automation editor (arrange/auto_editor.h): the generator, and the shapes the user saved.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::ui {

// what the Automation editor's controls say
struct AutoControls {
  enum Unit { InRange, PerBar, Hz };
  std::string gen;          // a shape's id ("" none, "mine" = the dots in `mine`)
  std::vector<song::Pt> mine;  // a saved shape: time and value 0..1
  double cycles = 4;        // how many, as `unit` says
  int unit = InRange;
  int seed = 0;             // Random and Smooth random: which one
  double lo = 0, hi = 1;    // the generator's range
  double curve = 0;         // -1..1: bends the shape's lines
  double speed = 0;         // -1..1: the cycles start fast and slow down (right) or the other way round
  double phase = 0;         // -180..180 degrees, 360 = one bar: the dots slide along the range and wrap round
  double shift = 0;         // -1..1: the dots crowd to the left or the right, the range's ends stay
  double scale = 0, offset = 0, ramp = 0;  // scale -1..1 around the middle of what is there, offset -0.5..0.5, ramp -1..1
  double bend = 0, bendAt = 0, narrow = 0;  // the bend box: how much (up / down), where its peak is (left / right), Focus 0..1
  double simplify = 0;      // 0..1
  bool flip = false, reverse = false;
  bool idle() const { return gen.empty() && !phase && !shift && !scale && !offset && !ramp && !bend && !simplify && !flip && !reverse; }
};

struct AutoShape {
  const char *id, *name;
  bool cycles;    // repeats (else it fills the range once)
  bool curve;     // Curve changes it
  bool button;    // has a button in the editor (the others are in the Shapes window)
};
const std::vector<AutoShape>& autoShapes();
const AutoShape* autoShape(const std::string& id);

// the shape's dots from beat a to b, n cycles
std::vector<song::Pt> autoGenerate(const AutoControls& c, double a, double b, double n);
// the part of a lane from a to b, with a dot on each edge. A bent line that an edge cuts turns into short straight ones
std::vector<song::Pt> autoSlice(const std::vector<song::Pt>& p, double a, double b);

// saved shapes (setting auto.shapes), the oldest goes when there are more than 12
struct SavedShape { std::string name; std::vector<song::Pt> pts; };
std::vector<SavedShape> readShapes(const std::string& text);
std::string writeShapes(const std::vector<SavedShape>& s);

}  // namespace fn::ui
