// The drawing on the "+ Add effect" strip: see add_sketch.h for the rules.
#include "devices/add_sketch.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkPathBuilder.h"

namespace fn::dev {
SkPath addSketch(float room, float scale) {
  constexpr float kPi = 3.14159265358979f, kWave = 15, kSwing = 10;  // points of one wave, how far it swings
  const int waves = std::max(1, (int)(room / scale / kWave));
  const float len = (float)waves * kWave;
  SkPathBuilder p;
  const int steps = waves * 80;
  for (int i = 0; i <= steps; ++i) {
    const float y = len * (float)i / (float)steps;
    const float hard = 0.2f + 11 * std::pow(1 - y / len, 1.7f);  // from a sine at the top to nearly a square at the words
    const SkPoint q{scale * kSwing * std::tanh(hard * std::sin(2 * kPi * y / kWave)) / std::tanh(hard), -scale * y};
    if (i) p.lineTo(q); else p.moveTo(q);
  }
  return p.detach();
}
}  // namespace fn::dev
