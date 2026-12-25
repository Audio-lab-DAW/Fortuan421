// Fortuan Native: the curve of the one Type dial (25 Dec 2026), for the pictures of the Filter, the Auto Filter and the Grid's Type
// filter: low-pass, band-pass at 1/3, high-pass at 2/3, notch at 1, mixed as vfilt::Morph mixes them (native/engine/core/filter_models.h).
#pragma once
#include <algorithm>
#include <cmath>

namespace fn::dev {

struct PassMix {
  float l = 1, b = 0, h = 0, notch = 0;
  float gain(float w, float q) const {  // w: the pitch over the cutoff
    const float w2 = w * w, re = 1 - w2, im = w / q, x = l - h * w2, y = b * w;
    const float sharp = q + (.7071f - q) * notch, tame = sharp > .7071f ? std::pow(sharp * 1.4142f, -.35f) : 1;
    return tame * std::sqrt((x * x + y * y) / (re * re + im * im));
  }
};
inline PassMix passMix(float type) {
  const float z = std::clamp(type, 0.f, 1.f) * 3, a = 1.5708f;
  if (z < 1) return {std::cos(a * z), std::sin(a * z), 0, 0};
  if (z < 2) return {0, std::cos(a * (z - 1)), std::sin(a * (z - 1)), 0};
  return {z - 2, 0, 1, z - 2};
}

}  // namespace fn::dev
