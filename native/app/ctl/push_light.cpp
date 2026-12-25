// Fortuan Native: how bright the Push 1's pads are (see push_light.h).
#include "ctl/push_light.h"

#include <algorithm>
#include <cmath>

namespace fn::ctl {

double LightEye::value(double step) const {
  if (step <= 0) return 0;
  const double c = a / b;
  return std::min(255.0, c * (std::pow(1 + 255 / c, step / kLightTop) - 1));
}
double LightEye::stepOf(double v) const {
  const double c = a / b;
  return kLightTop * std::log(1 + std::clamp(v, 0.0, 255.0) / c) / std::log(1 + 255 / c);
}
int LightEye::steps() const { return (int)std::lround(std::log(1 + 255 * b / a) / b); }

namespace {
double lin(int v) { return std::pow(v / 255.0, 2.2); }
}  // namespace

uint32_t padDrive(const PadLight& p, const LightEye& eye) {
  if (p.step <= 0) return 0;
  double c[3] = {lin((p.rgb >> 16) & 255), lin((p.rgb >> 8) & 255), lin(p.rgb & 255)};
  const double top = std::max({c[0], c[1], c[2]});
  if (top <= 0) return 0;
  const double sum = (c[0] + c[1] + c[2]) / top, u = std::min(1.0, p.step / kLightTop);
  // three lamps at once are brighter than one: white is taken back, except at the very top
  const double even = 1 / (.55 + .45 * sum), k = even + (1 - even) * std::pow(u, 5);
  uint32_t r = 0;
  for (int i = 0; i < 3; i++) {
    const double v = eye.value(p.step) * k * c[i] / top;
    r = r << 8 | (uint32_t)std::clamp((int)std::lround(v), c[i] / top > .25 ? 1 : 0, 255);  // a main lamp never drops out
  }
  return r;
}

uint32_t padShown(const PadLight& p) {
  if (p.step <= 0) return 0;
  const double top = std::max({(p.rgb >> 16) & 255u, (p.rgb >> 8) & 255u, p.rgb & 255u, 1u});
  const double k = (.16 + .84 * std::min(1.0, p.step / kLightTop)) * 255 / top;
  uint32_t r = 0;
  for (int s : {16, 8, 0}) r = r << 8 | (uint32_t)std::min(255.0, ((p.rgb >> s) & 255) * k);
  return r;
}

std::array<uint8_t, 16> padMessage(int led, uint32_t d) {
  const auto hi = [&](int s) { return (uint8_t)(d >> (s + 4) & 15); };
  const auto lo = [&](int s) { return (uint8_t)(d >> s & 15); };
  return {0xF0, 0x47, 0x7F, 0x15, 0x04, 0x00, 0x08, (uint8_t)led, 0x00, hi(16), lo(16), hi(8), lo(8), hi(0), lo(0), 0xF7};
}

std::array<uint8_t, 16> stripMessage(const std::array<uint8_t, 24>& led) {
  std::array<uint8_t, 16> m = {0xF0, 0x47, 0x7F, 0x15, 0x64, 0x00, 0x08};
  for (int i = 0; i < 8; i++) m[(size_t)(7 + i)] = (uint8_t)(led[(size_t)(i * 3)] | led[(size_t)(i * 3 + 1)] << 2 | led[(size_t)(i * 3 + 2)] << 4);
  m[15] = 0xF7;
  return m;
}

// ================================================================ the light check
namespace {
constexpr double kBase[3] = {8, 45, 170};  // the lower of the two lights
}

void LightCheck::start(uint32_t seed) {
  *this = {};
  fOn = true;
  fSeed = seed | 1;
  fGap = {1.2, .5, .35};
  next();
}

void LightCheck::next() {
  fSeed = fSeed * 1664525u + 1013904223u;
  fRight = fSeed >> 16 & 1;
}

std::array<double, 2> LightCheck::lights() const {
  const int k = fRound % 3;
  const double lo = kBase[k], hi = std::min(255.0, lo * (1 + fGap[(size_t)k]));
  return fRight ? std::array<double, 2>{lo, hi} : std::array<double, 2>{hi, lo};
}

// two right answers in a row: closer. One wrong: further apart. Where it turns is what can just be seen
void LightCheck::answer(bool right) {
  if (!fOn || done()) return;
  const size_t k = (size_t)(fRound % 3);
  auto turn = [&](int dir) {
    if (fDir[k] && fDir[k] != dir) fSeen[k].push_back(fGap[k]);
    fDir[k] = dir;
    fGap[k] = std::clamp(fGap[k] * (dir < 0 ? .55 : 1.5), .02, k == 2 ? .5 : 3.0);
    fRow[k] = 0;
  };
  if (right != fRight) turn(1);
  else if (++fRow[k] >= (fSeen[k].empty() ? 1 : 2)) turn(-1);
  fRound++;
  next();
}

LightEye LightCheck::eye() const {
  double sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (size_t k = 0; k < 3; k++) {
    double g = fGap[k];
    if (!fSeen[k].empty()) {
      g = 0;
      for (double s : fSeen[k]) g += s / (double)fSeen[k].size();
    }
    const double x = kBase[k], y = std::max(.5, g * kBase[k]);
    sx += x; sy += y; sxx += x * x; sxy += x * y;
  }
  LightEye e;
  const double b = (3 * sxy - sx * sy) / (3 * sxx - sx * sx);
  e.b = std::clamp(b, .015, .4);
  e.a = std::clamp((sy - e.b * sx) / 3, .3, 6.0);
  return e;
}

}  // namespace fn::ctl
