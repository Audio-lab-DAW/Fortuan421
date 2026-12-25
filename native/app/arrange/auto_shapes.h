// Fortuan Native: the shapes of the Automation editor (arrange/auto_editor.h): the generator, and the shapes the user saved.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::ui {

// one dot of the Bend band: it pulls the line up or down around its place, as a band of an equalizer does with the sound
struct AutoBend {
  enum Kind { Hill, Spike, Start, End, Swing, Kinds };  // round, pointed, all before it, all after it, bigger or smaller moves
  int kind = Hill;
  double at = 0.5;      // where in the range, 0..1
  double amt = 0;       // -1..1
  double width = 0.35;  // how far it reaches on each side (Start, End: how long the way there is), in parts of the range
};
double autoBendWeight(const AutoBend& d, double u);  // 0..1: how much of it is felt at u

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
  double form = -1;         // 0..1: what only this shape has (its peak, its width ...); below 0 = as the shape is by itself
  int count = 0;            // how many stairs, bounces ...; 0 = as the shape is by itself
  double speed = 0;         // -1..1: the cycles start fast and slow down (right) or the other way round
  double slide = 0;         // beats: the dots slide along the range and wrap round
  double shift = 0;         // -1..1: everything comes later or earlier, the range's ends stay
  double scale = 0, offset = 0, ramp = 0;  // scale: the moves times 1 + scale around the middle of what is there; offset, ramp -1..1
  std::vector<AutoBend> bends;
  double simplify = 0;      // 0..1
  bool flip = false, reverse = false;
  bool bent() const { for (const AutoBend& b : bends) if (b.amt != 0) return true; return false; }
  bool idle() const { return gen.empty() && !slide && !shift && !scale && !offset && !ramp && !bent() && !simplify && !flip && !reverse; }
};

// a control that belongs to one shape
struct ShapeParam {
  enum K { Form, Count, Curve } k;
  const char *name, *tip;
  double lo, hi, rest;
};
struct AutoShape {
  const char *id, *name, *group;
  const char* rate;    // what repeats ("Cycles", "Steps"), nullptr = it fills the range once
  double usual;        // how many to begin with
  std::vector<ShapeParam> params;
  const ShapeParam* param(ShapeParam::K k) const { for (const ShapeParam& p : params) if (p.k == k) return &p; return nullptr; }
};
const std::vector<AutoShape>& autoShapes();
const AutoShape* autoShape(const std::string& id);  // also "mine"

// the shape's dots from beat a to b, n cycles
std::vector<song::Pt> autoGenerate(const AutoControls& c, double a, double b, double n);
// what every control after the shape does to the dots from a to b
std::vector<song::Pt> autoWork(const AutoControls& c, std::vector<song::Pt> dots, double a, double b);
// the part of a lane from a to b, with a dot on each edge. A bent line that an edge cuts turns into short straight ones
std::vector<song::Pt> autoSlice(const std::vector<song::Pt>& p, double a, double b);

// saved shapes (setting auto.shapes), the oldest goes when there are more than 12
struct SavedShape { std::string name; std::vector<song::Pt> pts; };
std::vector<SavedShape> readShapes(const std::string& text);
std::string writeShapes(const std::vector<SavedShape>& s);

}  // namespace fn::ui
