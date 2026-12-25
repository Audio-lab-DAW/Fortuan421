// Fortuan Native: a marked piece of time as something elastic (the handles of the Marquee, arrange/range_box.h). One shape says
// what became of the box; every row in it follows in its own way: a curve moves its dots, a MIDI clip its notes (velocity and
// time), an audio clip its loudness and its warp. This is the sum alone, worked out from what was there when the first handle
// was taken, so nothing wears out on the way. The song's side is Song::shapeRange (song/range_shape.cpp).
#pragma once
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "song/arrange_range.h"
#include "song/song.h"

namespace fn::song {

struct RangeShape {
  double a = 0, b = 0;              // the piece, in song beats
  double a1 = 0, b1 = 0;            // where it lies now
  double t0 = 1, t1 = 1;            // its top edge at the left and the right end: 0 = where the bottom was, 1 = where the top was
  double b0 = 0, b1y = 0;           // its bottom edge
  double slant = 0;                 // one side up and the other down (the right end goes up by this much)
  double up = 0;                    // all of it up or down (curves only)
  double leanT = 0, leanB = 0;      // the top and the bottom edge pushed sideways, beats
  double bend = 0;                  // the middle pulled up or down, the ends stay
  double mid = 0.5;                 // rubber time: where the middle of the piece lies now, 0..1
  double soft = 0;                  // the change fades in and out over this part of the length at each end, 0..0.5
  bool back = false;                // backwards
  bool room = false;                // what comes after moves along: nothing is covered, no gap is left
  bool fill = false;                // the contents repeat as they are instead of being stretched
  bool heldTop = true;              // a flat piece of a curve goes with the top edge (else with the bottom)

  double len() const { return b - a; }
  double len1() const { return b1 - a1; }
  double length() const { return b > a ? (b1 - a1) / (b - a) : 1; }          // 1 = as long as it was
  double strength() const { return ((t0 - b0) + (t1 - b1y)) / 2; }           // 1 = as strong, below 0 = upside down
  bool level() const { return t0 == 1 && t1 == 1 && b0 == 0 && b1y == 0 && !slant && !up && !bend; }  // nothing up or down
  bool timed() const { return leanT || leanB || mid != 0.5 || back; }        // more than longer or shorter
  bool still() const { return a1 == a && b1 == b && level() && !timed(); }

  double soften(double u) const;                       // how much of the change counts at u (0..1 along the piece)
  double curve(double u, double f) const;              // where the height f (0..1) of a curve lies at u
  double gain(double u) const;                         // sound and velocity: 1 = as loud
  double place(double u) const;                        // where the moment u lies now, 0..1 of the new piece (backwards and rubber time)
  double lean(double f) const { return leanB + (leanT - leanB) * f; }        // how far the height f goes sideways, beats
  // where a side of the box lies at u, for drawing: the change without the soft edges
  double top(double u) const { return t0 + (t1 - t0) * u + slant * (2 * u - 1) + up; }
  double bottom(double u) const { return b0 + (b1y - b0) * u + slant * (2 * u - 1) + up; }
};

// the dots of a piece (beats from its start, 0..len) put into the shape: beats from the new start. lo..hi: the values that are
// the box's bottom and top; rowLo..rowHi: which part of the box's height this lane takes (for the lean)
std::vector<Pt> shapePts(const std::vector<Pt>& piece, const RangeShape& s, double lo, double hi, double rowLo = 0, double rowHi = 1);
bool flatPiece(double lo, double hi);

// a range as it was when its first handle was taken, split at its edges
struct RangeHold {
  RangeStretch s;
  fm::Value root;                                            // the song then
  std::unordered_map<std::string, std::vector<Pt>> all;      // and its automation
  std::map<int, std::pair<double, double>> rowOf;            // by track: which part of the box's height it takes, 0 = the bottom
  std::map<std::string, std::pair<double, double>> laneOf;   // by pid; a lane that is not here is not on the screen: only its time follows
  bool sound = false, notes = false, curves = false;         // what is in it
  // the Lasso: only these dots (by pid) and notes (by clip), by their place in the list. Nothing is split or covered then
  struct Pick {
    std::map<std::string, std::vector<int>> dots, notes;
    bool on() const { return !dots.empty() || !notes.empty(); }
  } pick;
  mutable Pick now;                                          // where they are in the lists after the last change
  bool ok() const { return pick.on() || s.ok(); }
};

}  // namespace fn::song
