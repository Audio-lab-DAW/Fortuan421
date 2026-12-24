// Fortuan Native: how selected notes light the edges of the notes around them (Ilja's pick LG1): canvas_look.cpp for plain
// notes, canvas_glide.cpp for the ones that glide.
#pragma once
#include <algorithm>
#include <cmath>

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

namespace fn::ui {

inline constexpr float kReach = 150;    // how far a selected note's light goes
inline constexpr float kLight = 0.6f;   // how strong it is on a note right beside it
inline constexpr float kBodyLight = 0.3f;  // the share of it a note's body takes: the light is mostly on the edges

inline float lightFall(float d, float reach) { const float t = 1 - d / reach; return t <= 0 ? 0 : t * std::sqrt(t); }

// the light at a point of a note; nx, ny = where its edge faces (0, 0 = its body)
inline float lightAt(const SkRect* lamps, int n, float px, float py, float nx, float ny, float reach) {
  float best = 0;
  for (int i = 0; i < n; ++i) {
    const SkRect& L = lamps[i];
    const float dx = std::clamp(px, L.left(), L.right()) - px, dy = std::clamp(py, L.top(), L.bottom()) - py, d = std::hypot(dx, dy);
    const float f = d < 0.5f ? 1 : std::max(0.f, (dx * nx + dy * ny) / d);
    best = std::max(best, lightFall(d, reach) * (nx == 0 && ny == 0 ? 1 : 0.3f + 0.7f * f));
  }
  return best * kLight;
}

inline SkColor lit(SkColor under, SkColor light, float w) {  // light with strength w over a see-through colour
  if (w <= 0.004f) return under;
  const float a = SkColorGetA(under) / 255.f, o = w + a * (1 - w), u = a * (1 - w) / o;
  auto one = [&](unsigned x, unsigned y) { return (U8CPU)std::lround(y * (1 - u) + x * u); };
  return SkColorSetARGB((U8CPU)std::lround(o * 255), one(SkColorGetR(under), SkColorGetR(light)), one(SkColorGetG(under), SkColorGetG(light)), one(SkColorGetB(under), SkColorGetB(light)));
}

}  // namespace fn::ui
