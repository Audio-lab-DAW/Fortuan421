// Fortuan Native: the field that the particles of Vector Grain, Vector FM and Vector Delay fly in, for their pictures: its
// rings, the box they may move in, and the two bars at its edges that set the box (inst_pics3.cpp, fx_pics5.cpp).
#pragma once
#include <string>
#include <vector>

#include "devices/inst_pics_kit.h"

namespace fn::dev {

constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner

struct Field {
  float fx0 = 22, fx1, fy0 = 10, fy1, bx = 10, by, wy0, wy1;  // the field, the two bars, the strip under it
  explicit Field(SkSize z) : fx1(z.width() - kTwin - 4), fy1(z.height() - 54), by(z.height() - 45), wy0(z.height() - 34), wy1(z.height() - 8) {}
  float x(double v) const { return fx0 + (float)(v + 1) * .5f * (fx1 - fx0); }  // -1..1
  float y(double v) const { return fy1 - (float)(v + 1) * .5f * (fy1 - fy0); }
};
struct Range { double x0, x1, y0, y1; };  // 0..1
Range rangeOf(const pic::V& v);
void fieldPaint(SkCanvas* c, SkSize z, const Field& G, const pic::V& v, SkColor ac, SkColor bg);
void rangeHandles(const pic::V& v, const Field& G, SkColor ac, std::vector<PicHandle>& o);

}  // namespace fn::dev
