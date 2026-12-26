// Fortuan Native: a stack of single cycles standing in a room that is turned by hand (Ballistic's oscillators, later the
// windows that edit recorded sounds). Every cycle stands on the ground at its own place, the first in front, and hides what is
// behind it. Pure drawing: nothing here keeps time or asks for a frame.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "include/core/SkColor.h"
#include "include/core/SkPath.h"
#include "include/core/SkPoint.h"
#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::dev {

// how one looks at it: kept while the app runs, never part of the song
struct StackView {
  static constexpr float kYaw = .34f, kTilt = .5f, kYawMax = 1.45f, kTiltMax = 1.4f;
  float yaw = kYaw, tilt = kTilt;  // radians; yaw > 0: the back stands to the right. tilt 0: from the side, more: from above
  bool three = true;               // off: only the cycle that sounds, large and flat
  bool level = true;               // each cycle as high as it is loud (only where the levels are known)
  bool both = true;                // Ballistic: both wavetables beside each other; off: the tab's own, large, with the wave it makes
  // the hand moved by d points since the press, which found the view at `from`: the front of the stack follows it
  static StackView turned(StackView from, SkPoint d) {
    from.yaw = std::clamp(from.yaw - d.x() * .008f, -kYawMax, kYawMax);
    from.tilt = std::clamp(from.tilt + d.y() * .008f, 0.f, kTiltMax);
    return from;
  }
  void back() { yaw = kYaw; tilt = kTilt; }
  bool operator==(const StackView&) const = default;
};

using CycleWave = std::vector<float>;  // one turn of the wave, -1..1, without the point that closes it

struct StackCycles {
  const std::vector<CycleWave>* w = nullptr;
  std::vector<float> pos;     // where each stands, 0 (front) to 1 (back), ascending
  std::vector<float> height;  // 0..1 for each; empty: all 1
  size_t size() const { return w ? std::min(w->size(), pos.size()) : 0; }
  // the two cycles around a place and how far it is between them
  void around(float place, size_t& i, size_t& j, float& t) const;
  CycleWave at(float place) const;     // the cycle there, mixed from the two around it as the engine does
  float heightAt(float place) const;
};

// the room: from its own coordinates (x -1..1 across the cycle, y 0..1 up, z 0..1 the place) onto the picture
class StackRoom {
 public:
  StackRoom(const SkRect& box, const StackView& v);
  SkPoint at(float x, float y, float z) const;
  SkPath line(const CycleWave& w, float place, float height, size_t points = 128) const;  // a cycle's own line
  SkPath curtain(const SkPath& line, float place) const;                                  // from that line down to the ground
  // the rail beside the waves on the side one can see: its inner and outer edge at a place
  std::pair<SkPoint, SkPoint> rail(float place) const;
  SkPoint onRail(float place) const { const auto [a, b] = rail(place); return {(a.x() + b.x()) / 2, (a.y() + b.y()) / 2}; }
  double along(SkPoint p) const;   // the place on the rail beside a point
  bool byRail(SkPoint p) const;    // on the rail or its numbers; false too while the rail is seen from its end, too short to slide on
  float side() const { return fSide; }  // 1: the free side is the right one, -1: the left one
  static constexpr float kRail0 = 1.03f, kRail1 = 1.11f;

 private:
  SkPoint flat(float x, float y, float z) const;
  float fCy, fSy, fCt, fSt, fSide, fWide;
  float fK = 1, fX = 0, fY = 0;
};

struct StackLook {
  SkColor colour = SK_ColorWHITE;
  float dim = 1;             // the whole stack darker: the oscillator is silent
  float sounding = -1;       // the place whose cycle is lit; below 0: none (what moves draws it)
  float from = 0, to = 1;    // cycles outside this stretch are not played: darker
  float attack = 0;          // the first stretch of the rail is shaded up to here
  float loop0 = -1, loop1 = -1;  // a stretch of the rail that repeats
  float reach0 = -1, reach1 = -1;  // a stretch the matrix carries the place through
};

void drawStack(SkCanvas* c, const StackRoom& r, const StackCycles& s, const StackLook& k);
// the cycle at one place over the finished stack: what moves while a note sounds
void drawStackLine(SkCanvas* c, const StackRoom& r, const StackCycles& s, float place, float lift, SkColor colour, float width);

}  // namespace fn::dev
