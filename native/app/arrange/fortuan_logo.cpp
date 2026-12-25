#include "arrange/fortuan_logo.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "include/core/SkBlendMode.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
// the logo's own measures (docs/brand/fortuan-logo.svg, a 1024 square): the pill, the end line, the wave inside the pill
constexpr float kPillL = 131, kPillR = 773, kTop = 317, kBot = 707, kBarL = 829, kBarW = 38, kMidY = 512;
constexpr float kWaveL = 232, kWaveR = 672, kWaveA = 96;
// the dots of docs/brand/fortuan-logo-dots.svg in the same units: their line, radii, the gap in a group and between groups
constexpr float kDotY = 844, kDotR[3] = {27.7f, 40.1f, 58.1f}, kDotGap = 16.6f, kGroupGap = 44.3f, kDotMid = 474;
constexpr int kDotN[3] = {4, 2, 1};
constexpr float kPi = 3.14159265f;

float groupWidth(int g) { return kDotN[g] * 2 * kDotR[g] + (kDotN[g] - 1) * kDotGap; }
// the dots start so far left that the middle of the pair of dots is on kDotMid
float dotsLeft() { return kDotMid - groupWidth(1) / 2 - kGroupGap - groupWidth(0); }
float dotsRight() { return kDotMid + groupWidth(1) / 2 + kGroupGap + groupWidth(2); }

// the wave from its left end to the part `upTo` of its length: half a wave, one wave, two waves, each third half as tall
// `run` mixes it with a wave of one height that travels to the right
SkPath wave(float upTo, float run, float at) {
  constexpr int kN = 72;
  constexpr float kCycles[3] = {0.5f, 1, 2}, kTall[3] = {1, 0.5f, 0.25f};
  SkPathBuilder b;
  float phase = 0;
  const int n = std::clamp((int)std::lround(kN * upTo), 1, kN);
  for (int i = 0; i <= n; ++i) {
    const int third = std::min(2, i * 3 / kN);
    const float u = (float)i / kN, still = kTall[third] * std::sin(phase);
    const SkPoint p{kWaveL + (kWaveR - kWaveL) * u, kMidY - kWaveA * (run > 0 ? still + (0.85f * std::sin(u * kPi) * std::sin(u * 9 - at) - still) * run : still)};
    i ? b.lineTo(p) : b.moveTo(p);
    phase += 2 * kPi * kCycles[third] * 3 / kN;
  }
  return b.detach();
}
}  // namespace

LogoLook logoLook(SkColor surface, bool dots) {
  LogoLook k;
  k.pill = k.bar = k.dot = pageC(0xfff4f6ff);
  k.one = pageC(0xfff5c84c);
  k.cut = surface;
  k.dots = dots;
  return k;
}

void drawFortuanLogo(SkCanvas* c, const SkRect& box, const LogoLook& k) {
  const float left = k.dots ? std::min(kPillL, dotsLeft()) : kPillL;
  const float right = std::max(kBarL + kBarW + k.room, k.dots ? dotsRight() : 0.f);
  const float bottom = k.dots ? kDotY + kDotR[2] : kBot;
  const float half = std::max(k.mid - left, right - k.mid), tall = bottom - kTop;
  if (half <= 0 || box.isEmpty()) return;
  const float u = (k.unit > 0 ? k.unit : std::min(box.width() / (2 * half), box.height() / tall)) * k.scale;

  c->save();
  c->translate(box.centerX(), box.centerY());
  c->scale(u, u);
  c->translate(-k.mid, -(kTop + bottom) / 2);
  const float r = (kBot - kTop) / 2;
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(kPillL, kTop, kPillR, kBot), r, r), fillP(k.pill));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(kBarL + k.barOut, kTop, kBarL + kBarW + k.barOut, kBot), kBarW / 2, kBarW / 2), fillP(k.bar));
  SkPaint line = lineP(k.cut, k.waveWidth);
  line.setAntiAlias(true);
  line.setStrokeCap(SkPaint::kRound_Cap);
  line.setStrokeJoin(SkPaint::kRound_Join);
  if (k.punch) line.setBlendMode(SkBlendMode::kClear);
  c->drawPath(wave(k.drawn, k.run, k.phase), line);
  if (k.dots) {
    float x = dotsLeft();
    for (int g = 0; g < 3; ++g) {
      for (int i = 0; i < kDotN[g]; ++i) { c->drawCircle(x + kDotR[g], kDotY, kDotR[g], fillP(g == 2 ? k.one : k.dot)); x += 2 * kDotR[g] + kDotGap; }
      x += kGroupGap - kDotGap;
    }
  }
  c->restore();
}

}  // namespace fn::ui
