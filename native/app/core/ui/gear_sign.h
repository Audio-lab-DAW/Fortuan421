// Fortuan Native: the gear that leads to settings, one shape for the whole app (Ilja, 26 Dec 2026: "a great gear icon for
// settings, not like a light or a sun"): a solid ring with eight broad teeth that belong to it, no loose rays.
#pragma once
#include <cmath>

#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkScalar.h"

namespace fn::ui {

// R = from its middle to the end of a tooth; turn = degrees
inline SkPath gearSign(float cx, float cy, float R, float turn = 0) {
  static constexpr float at[4] = {-15.5f, -9.5f, 9.5f, 15.5f};  // a tooth: its foot, its two corners, its foot
  SkPathBuilder g;
  for (int i = 0; i < 8; ++i)
    for (int k = 0; k < 4; ++k) {
      const float a = (i * 45 + at[k] + turn) * SK_FloatPI / 180, r = R * (k == 1 || k == 2 ? 1 : 0.74f);
      const SkPoint q{cx + r * std::cos(a), cy + r * std::sin(a)};
      if (i || k) g.lineTo(q); else g.moveTo(q);
    }
  g.close();
  g.addCircle(cx, cy, R * 0.38f);
  g.setFillType(SkPathFillType::kEvenOdd);
  return g.detach();
}

}  // namespace fn::ui
