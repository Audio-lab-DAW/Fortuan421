// The pictures come from Ilja's design pages (docs/native-ui/design-language.md, "Moving buttons" and "The picture on a
// button"). Each is drawn on a field 24 high, in a layer of its own: `ink` for its lines, `kCut` for what is cut out of it. t = 0 is its look at rest.
#include "arrange/bar_pics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "arrange/arrange.h"
#include "arrange/bar_buttons.h"
#include "arrange/bar_parts.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "arrange/live_icons.h"
#include "arrange/settings_mark.h"
#include "core/ui/anim.h"
#include "core/ui/label_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/utils/SkParsePath.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

constexpr float kPi = 3.14159265f, kBps = 2;  // the pictures' own time: two beats a second
constexpr SkColor kRed = 0xffff6961, kAmber = 0xffe8b64a, kGreen = 0xff3ecf8e;  // colour: red, amber and green mean the same in every theme
constexpr SkColor kCut = 0x01010101;  // colour: none; no colour: this part of the picture is taken away again

float clamp01(float x, float a = 0, float b = 1) { return std::clamp(x, a, b); }
float ease(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
float frac(float x) { return x - std::floor(x); }
float mixf(float a, float b, float p) { return a + (b - a) * p; }
float hit(float t) { return std::exp(-5 * frac(t * kBps)); }
float swing(float t) { return t > 0 ? std::sin(t * kPi * kBps) : -0.55f; }
float level(float t, int i = 0) {
  static constexpr float rest[4] = {0.55f, 0.8f, 0.4f, 0.65f}, late[4] = {0, 0.5f, 0.25f, 0.75f}, size[4] = {1, 0.75f, 0.9f, 0.65f};
  i %= 4;
  return t > 0 ? clamp01(0.18f + 0.75f * std::exp(-2.6f * frac(t * kBps + late[i])) * size[i] + 0.06f * std::sin(t * 13 + i)) : rest[i];
}

struct Pen {
  SkCanvas* c;
  SkColor ink, face;
  float t;

  static SkPaint in(SkColor col) {
    SkPaint p = fillP(col == kCut ? SK_ColorBLACK : col);
    p.setAntiAlias(true);
    if (col == kCut) p.setBlendMode(SkBlendMode::kDstOut);
    return p;
  }
  SkPaint line(float w, SkColor col, bool butt = false) const {
    SkPaint p = in(col);
    p.setStroke(true);
    p.setStrokeWidth(w);
    p.setStrokeCap(butt ? SkPaint::kButt_Cap : SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    return p;
  }
  SkColor faint(float a, SkColor col) const { return withAlpha(col, a); }
  static const SkPath& path(const char* d) {  // read once: the texts are constants
    static std::map<const char*, SkPath> known;
    auto it = known.find(d);
    if (it == known.end()) {
      SkPath p;
      if (auto got = SkParsePath::FromSVGString(d)) p = *got;
      it = known.emplace(d, p).first;
    }
    return it->second;
  }
  void draw(const char* d, float w = 2, SkColor col = 0, bool butt = false) const { c->drawPath(path(d), line(w, col ? col : ink, butt)); }
  void fill(const char* d, SkColor col = 0) const { c->drawPath(path(d), in(col ? col : ink)); }
  void solid(const char* d, SkColor col = 0) const { fill(d, col); draw(d, 2, col); }  // filled with its outline, as the pages draw it
  void cut(const char* d, float w = 2) const { draw(d, w, face, true); }
  void seg(float x0, float y0, float x1, float y1, float w = 2, SkColor col = 0, bool butt = false) const { c->drawLine(x0, y0, x1, y1, line(w, col ? col : ink, butt)); }
  void dot(float x, float y, float r, SkColor col = 0) const { c->drawCircle(x, y, r, in(col ? col : ink)); }
  void ring(float x, float y, float r, float w = 2, SkColor col = 0) const { c->drawCircle(x, y, r, line(w, col ? col : ink)); }
  void bar(float x, float y, float w, float h, float r = 0, SkColor col = 0) const { if (w > 0 && h > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, y, w, h), r, r), in(col ? col : ink)); }
  void frame(float x, float y, float w, float h, float r, float s = 2) const { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, y, w, h), r, r), line(s, ink)); }
  void arc(float x, float y, float r, float from, float to, float w = 2, SkColor col = 0) const {  // radians
    c->drawArc(SkRect::MakeLTRB(x - r, y - r, x + r, y + r), from * 180 / kPi, (to - from) * 180 / kPi, false, line(w, col ? col : ink));
  }
  template <class F> void curve(float a, float b, F f, float w = 2, SkColor col = 0, bool butt = false) const {
    SkPathBuilder p;
    for (float x = a; x <= b + 0.01f; x += 0.5f) { if (x == a) p.moveTo(x, f(x)); else p.lineTo(x, f(x)); }
    c->drawPath(p.detach(), line(w, col ? col : ink, butt));
  }
  void shape(std::initializer_list<SkPoint> pts, SkColor col = 0) const { c->drawPath(SkPath::Polygon({pts.begin(), pts.size()}, true), in(col ? col : ink)); }
  template <class F> void at(float x, float y, float turn, F f) const {
    SkAutoCanvasRestore ar(c, true);
    c->translate(x, y);
    c->rotate(turn);
    f();
  }
};

SkPath gearPath(float R, float r, int n) {
  SkPathBuilder p;
  static constexpr float at[4] = {-0.62f, -0.34f, 0.34f, 0.62f};
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < 4; ++j) {
      const float a = i * 2 * kPi / n + at[j] * kPi / n, q = j == 1 || j == 2 ? R : r;
      const SkPoint pt{q * std::cos(a), q * std::sin(a)};
      if (i || j) p.lineTo(pt); else p.moveTo(pt);
    }
  p.close();
  return p.detach();
}

#define PIC(name) void name(SkCanvas* c, SkColor ink, float t) { [[maybe_unused]] constexpr SkColor face = kCut; [[maybe_unused]] const Pen p{c, ink, face, t};

// ---- the Fortuan menu

void wave(const Pen& p, float x0, float x1, float w, float t) {
  p.curve(x0, x1, [&](float x) {
    const float u = clamp01((x - x0) / (x1 - x0)), k = std::min(2.f, std::floor(u * 3)), v = u * 3 - k;
    static constexpr float size[3] = {1, 0.55f, 0.3f}, runs[3] = {1, 2, 4};
    const float rest = size[(int)k] * std::sin(v * kPi * runs[(int)k]), run = 0.8f * std::sin(u * kPi) * std::sin(u * 9 - t * 5);
    return 12 - 4.6f * (t > 0 ? mixf(rest, run, ease(t * 2)) : rest);
  }, w, p.face);
}
PIC(logoLiving) p.bar(1, 4, 25, 16, 8); wave(p, 5, 22, 2.1f, t); p.seg(30, 4.5f, 30, 19.5f); }
PIC(logoPlain) p.bar(1, 4, 24, 16, 8); wave(p, 5, 21, 2, 0); }
PIC(logoGears)
  static const SkPath big = gearPath(9.6f, 7.3f, 9), small = gearPath(6.1f, 4.2f, 6);
  p.at(9.8f, 13.6f, t * 40, [&] { c->drawPath(big, Pen::in(ink)); p.dot(0, 0, 3.1f, face); });
  p.at(22.6f, 6.6f, -t * 60 + 12, [&] { c->drawPath(small, Pen::in(ink)); p.dot(0, 0, 1.7f, face); });
}
PIC(logoKnob)
  for (int i = 0; i < 9; ++i) { const float a = (135 + i * 33.75f) * kPi / 180, x = std::cos(a), y = std::sin(a); p.seg(13 + 10.3f * x, 13 + 10.3f * y, 13 + 11.7f * x, 13 + 11.7f * y, 1.6f); }
  p.at(13, 13, -50 + 95 * std::sin(t * 1.5f), [&] { p.dot(0, 0, 8.6f); p.seg(2.2f, 0, 8, 0, 2.2f, face, true); });
}
PIC(logoSwitches)
  auto go = [](float u) { u = frac(u); return ease(u < 0.5f ? u * 7 : 1 - (u - 0.5f) * 7); };
  p.frame(1.5f, 2.5f, 25, 8, 4); p.frame(1.5f, 13.5f, 25, 8, 4);
  p.dot(mixf(5.7f, 22.3f, t > 0 ? go(t * 0.4f) : 0), 6.5f, 2.9f);
  p.dot(mixf(22.3f, 5.7f, t > 0 ? go(t * 0.4f - 0.25f) : 0), 17.5f, 2.9f);
}
PIC(logoScrew)
  const float n = std::floor(t / 0.9f);
  p.at(12, 12, 20 + (t > 0 ? (n + ease((t / 0.9f - n) * 2)) * 90 : 0), [&] { p.dot(0, 0, 11.2f); p.seg(-6.5f, 0, 6.5f, 0, 3, face, true); p.seg(0, -6.5f, 0, 6.5f, 3, face, true); });
}

// ---- the assistant

void axolotl(const Pen& p, float t) {
  SkAutoCanvasRestore ar(p.c, true);
  p.c->scale(1.2f, 1.2f);
  const float a = t > 0 ? 8 * std::sin(t * 2.6f) : 0, b = frac(t / 2.6f), open = t > 0 && b > 0.9f ? std::fabs(1 - (b - 0.9f) * 20) : 1;
  const float look = t > 0 ? 0.7f * ease(std::sin(t * 0.9f) * 3) - 0.7f * ease(-std::sin(t * 0.9f) * 3) : 0;
  for (int s = 0; s < 2; ++s) {
    SkAutoCanvasRestore side(p.c, true);
    p.c->rotate(s ? -a : a, s ? 14.7f : 5.3f, 11.4f);
    p.draw(s ? "M14.7 9.6Q16.5 8.3 16.6 6.1M15.2 11.3Q17.3 10.9 18.3 9.2M14.7 13.2Q16.7 13.9 18 13" : "M5.3 9.6Q3.5 8.3 3.4 6.1M4.8 11.3Q2.7 10.9 1.7 9.2M5.3 13.2Q3.3 13.9 2 13", 1.4f);
  }
  p.draw("M15.2 11.4a5.2 3.9 0 1 1-10.4 0a5.2 3.9 0 1 1 10.4 0z", 1.6f);
  for (float x : {7.9f, 12.1f}) { const float r = 0.95f * std::max(0.15f, open); p.c->drawOval(SkRect::MakeLTRB(x + look - 0.95f, 10.9f - r, x + look + 0.95f, 10.9f + r), Pen::in(p.ink)); }
  p.c->translate(look * 0.7f, 0);
  p.draw("M8.8 12.9q1.2 .7 2.4 0", 1.1f);
}
PIC(askLiving) axolotl(p, t); }
PIC(askPlain) axolotl(p, 0); }
PIC(askSwimming)
  auto y = [&](float x) { return 12 + (22 - x) / 20 * 4.4f * std::sin(t * 6 + (22 - x) * 0.3f + 0.4f); };
  p.curve(9, 22, y, 5); p.curve(2, 10, y, 2.6f);
  const float a = 1.1f * std::sin(t * 6);
  p.seg(24, 7.8f, 21.5f + a, 3.5f, 1.6f); p.seg(22.3f, 9, 18.3f + a, 5.8f, 1.6f); p.seg(24, 16.2f, 21.5f - a, 20.5f, 1.6f); p.seg(22.3f, 15, 18.3f - a, 18.2f, 1.6f);
  c->drawOval(SkRect::MakeLTRB(20, 6.7f, 32, 17.3f), Pen::in(ink));
  p.dot(28.3f, 10, 1, face); p.dot(28.3f, 14, 1, face);
}
PIC(askTalking)
  p.fill("M3 1h21a3 3 0 0 1 3 3v12a3 3 0 0 1-3 3H12.4L5 24.4V19H3a3 3 0 0 1-3-3V4a3 3 0 0 1 3-3z");
  static constexpr float x[5] = {6, 9.8f, 13.5f, 17.3f, 21}, rest[5] = {1.2f, 3.4f, 4.5f, 2.6f, 1.4f};
  for (int i = 0; i < 5; ++i) { const float h = t > 0 ? 1 + 3.6f * std::fabs(std::sin(t * 4.5f - i * 0.9f)) : rest[i]; p.seg(x[i], 10 - h, x[i], 10 + h, 2, face); }
}
PIC(askEar)
  p.draw("M5.5 9.5C5.5 5 8.5 2 12.5 2S19.5 5 19.5 9C19.5 13 15.8 13.8 15.5 17.5C15.3 20.5 13.5 22 11.3 22C9 22 7.8 20.5 7.5 18.8");
  p.draw("M9.3 9.8C9.3 7.3 10.7 5.8 12.5 5.8S15.7 7.1 15.7 9.2C15.7 11.5 13 11.7 12.7 14.5", 1.7f);
  for (int i = 0; i < 2; ++i) {
    const float u = t > 0 ? frac(t * 0.9f + i * 0.5f) : i ? 0.8f : 0.25f, r = 9.2f - 6 * u;
    p.arc(27.3f - 5 * u + r * 0.785f, 9, r, kPi - 0.669f, kPi + 0.669f, 1.7f, p.faint(t > 0 ? clamp01(std::min(u * 5, (1 - u) * 4)) : 1, ink));
  }
}
PIC(askBall)
  p.ring(12, 9.8f, 8.5f);
  p.solid("M5.5 23L7.3 18.7Q12 21.3 16.7 18.7L18.5 23z");
  p.curve(6.5f, 17.5f, [&](float x) { return 9.8f - 4 * std::sin((x - 6.5f) / 11 * kPi) * std::sin(x * 1.05f - t * 5); }, 1.7f);
}

// ---- the Mixer

PIC(mixSliders)
  static constexpr float rest[3] = {15, 7, 12};
  for (int i = 0; i < 3; ++i) {
    const float x = 4.5f + 9.5f * i, y = t > 0 ? 18 - 12 * (0.5f + 0.5f * std::sin(t * (0.9f + i * 0.35f) + i * 2.1f)) : rest[i];
    if (y - 3 > 1.6f) p.seg(x, 1.5f, x, y - 3, 1.8f);
    if (y + 3 < 22.4f) p.seg(x, y + 3, x, 22.5f, 1.8f);
    p.ring(x, y, 3, 1.8f);
  }
}
PIC(mixCartouche)
  p.frame(1.5f, 3, 26, 18, 9); p.seg(32, 3.5f, 32, 20.5f);
  for (int i = 0; i < 3; ++i) p.seg(8.5f, 8.7f + 3.3f * i, 9.5f + 11 * level(t, i), 8.7f + 3.3f * i, 2.2f);
}
PIC(mixStreams)
  static constexpr float ys[4] = {2.5f, 8.8f, 15.2f, 21.5f}, late[4] = {0, 0.55f, 0.3f, 0.8f}, rest[4] = {0.1f, 0.35f, 0.2f, 0.5f};
  p.draw("M1.5 2.5C13 2.5 12 12 22 12M1.5 8.8C13 8.8 12 12 22 12M1.5 15.2C13 15.2 12 12 22 12M1.5 21.5C13 21.5 12 12 22 12", 1.7f);
  p.seg(22, 12, 34.5f, 12, 3);
  for (int i = 0; i < 4; ++i) {
    const float u = t > 0 ? frac(t * 0.7f + late[i]) : rest[i], q = 1 - u, x = q * q * q * 1.5f + 3 * q * q * u * 13 + 3 * q * u * u * 12 + u * u * u * 22;
    p.dot(x, ys[i] * (q * q * q + 3 * q * q * u) + 12 * (3 * q * u * u + u * u * u), 2.8f, p.faint(t > 0 ? clamp01(std::min(u * 7, (1 - u) * 7)) : 1, ink));
  }
}
PIC(mixDials)
  for (int i = 0; i < 2; ++i) {
    const float x = i ? 25.5f : 8.5f, a = (-130 + 260 * level(t, i)) / 180 * kPi;
    p.ring(x, 12, 7);
    p.seg(x + 2.2f * std::sin(a), 12 - 2.2f * std::cos(a), x + 4.8f * std::sin(a), 12 - 4.8f * std::cos(a), 2.2f);
  }
}
PIC(mixNeedle)
  p.draw("M2 19.5A13 13 0 0 1 28 19.5"); p.draw("M7.3 15.2l1.7 1M15 10.8v2M22.7 15.2l-1.7 1", 1.6f);
  const float a = (-58 + 116 * level(t)) / 180 * kPi;
  p.seg(15, 20, 15 + 15 * std::sin(a), 20 - 15 * std::cos(a), 2.2f);
  p.dot(15, 20, 3.2f);
}
PIC(mixRings)
  static constexpr float r[3] = {10.7f, 7, 3.3f};
  for (int i = 0; i < 3; ++i) { p.ring(12, 12, r[i], 2, p.faint(0.22f, ink)); p.arc(12, 12, r[i], -kPi / 2, -kPi / 2 + 2 * kPi * std::min(0.97f, level(t, i))); }
}
PIC(mixPyramid)
  p.draw("M1.5 21.5V16H7.5V10.5H13V5H21V10.5H26.5V16H32.5V21.5z");
  static constexpr float at[3][3] = {{4.5f, 18.7f, 25}, {10.5f, 13.2f, 13}, {15.5f, 7.7f, 3}};
  const float v = level(t);
  for (int i = 0; i < 3; ++i) p.seg(at[i][0], at[i][1], at[i][0] + at[i][2], at[i][1], 2.4f, p.faint(clamp01((v - 0.12f - i * 0.26f) * 7, 0.12f), ink), true);
}
PIC(mixWaves)
  for (int i = 0; i < 3; ++i) p.curve(1.5f, 32.5f, [&](float x) { return 12 - (3 + 6 * level(t, i)) * std::sin((x - 1.5f) / 31 * kPi) * std::sin(x * 0.42f + i * 2.1f - t * (2 + i * 0.5f)); }, 1.9f);
}
PIC(mixBridge)
  for (int i = 0; i < 4; ++i) for (int j = 0; j < 5; ++j) p.seg(1.5f + i * 6.7f, 21 - j * 4.5f, 6.5f + i * 6.7f, 21 - j * 4.5f, 3, p.faint(level(t, i) * 5 > j + 0.2f ? 1 : 0.22f, j > 3 ? kRed : j > 2 ? kAmber : kGreen), true);
}
PIC(mixConsole)
  p.solid("M5.5 3h21L31 21H1z");
  static constexpr float at[4] = {-7.5f, -2.5f, 2.5f, 7.5f}, rest[4] = {0.35f, 0.7f, 0.5f, 0.85f};
  for (int i = 0; i < 4; ++i) {
    auto X = [&](float y) { return 16 + at[i] * (0.82f + (y - 6) / 12 * 0.36f); };
    const float v = t > 0 ? 0.5f + 0.42f * std::sin(t * (1.1f + i * 0.37f) + i * 2) : rest[i], y = 17.5f - 11 * v;
    p.seg(X(6), 6, X(18), 18, 1.4f, face, true); p.seg(X(y) - 1.9f, y, X(y) + 1.9f, y, 2.8f, face, true);
  }
}
PIC(mixBalance)
  p.seg(15, 3, 15, 21); p.seg(9.5f, 21.5f, 20.5f, 21.5f);
  const float a = t > 0 ? 0.384f * (level(t, 0) - level(t, 1)) : 0.12f, x = 11 * std::cos(a), y = 11 * std::sin(a);
  p.seg(15 - x, 5 - y, 15 + x, 5 + y);
  for (int s : {-1, 1}) {
    const float X = 15 + s * x, Y = 5 + s * y;
    p.seg(X, Y, X - 3.5f, Y + 9, 1.3f); p.seg(X, Y, X + 3.5f, Y + 9, 1.3f);
    p.at(X, Y + 9, 0, [&] { p.solid("M-4 0h8a4 4 0 0 1-8 0z"); });
  }
}
PIC(mixShaker)
  const float s = t > 0 ? std::sin(t * 4 * kPi) : 0;
  p.at(12 + 1.2f * s, 12 - 1.2f * std::fabs(s), 18 + 9 * s, [&] { p.fill("M-2.9-11h5.800v3h-5.800zM-5.600-7.300h11.200l1.300 4.200h-13.800zM-6.300-2.300h12.600L4.500 11h-9z"); });
}
PIC(mixBlend)
  static constexpr SkColor col[3] = {0xff4d82e6, 0xffee5955, 0xff3fbf82};  // colour: three lights that mix
  static constexpr float at[3][2] = {{10.5f, 9}, {19.5f, 9}, {15, 15.5f}};
  for (int i = 0; i < 3; ++i) { SkPaint q = Pen::in(col[i]); q.setBlendMode(SkBlendMode::kScreen); c->drawCircle(at[i][0], at[i][1], 5.6f + 2.6f * (t > 0 ? level(t, i) : 0.5f), q); }
}

// ---- Capture

constexpr float kTurn = 180;  // degrees a second
void hub(const Pen& p, float x, float y, float r, float w, float turn, SkColor on, SkColor off) { p.at(x, y, turn, [&] { p.dot(0, 0, r, on); p.seg(-r - 0.2f, 0, r + 0.2f, 0, w, off, true); }); }
void reel(const Pen& p, float x, float y, float r, float hole, float turn) {  // three holes and a middle one
  p.at(x, y, turn, [&] { p.dot(0, 0, 1.6f, p.face); p.dot(0, -r, hole, p.face); p.dot(r * 0.867f, r * 0.5f, hole, p.face); p.dot(-r * 0.867f, r * 0.5f, hole, p.face); });
}
void pack(const Pen& p, float x, float y, float r, float turn) { p.dot(x, y, r); p.at(x, y, turn, [&] { p.seg(0, 0, r + 0.3f, 0, 1.5f, p.face, true); p.dot(0, 0, 1.2f, p.face); }); }
PIC(capRoller)
  p.seg(12.93f, 3.96f, 29.7f, 9.03f, 1.8f); p.seg(12.93f, 20.04f, 29.7f, 14.97f, 1.8f);
  p.dot(10.5f, 12, 9.8f); reel(p, 10.5f, 12, 5.4f, 2.4f, t * kTurn * 0.7f);
  p.at(28.8f, 12, t * kTurn * 1.63f, [&] { p.dot(0, 0, 4.4f); p.seg(0, 0, 4.4f, 0, 1.6f, face, true); });
}
PIC(capLoop) p.frame(1.5f, 4, 24, 16, 8); hub(p, 9.3f, 12, 3.7f, 1.7f, t * kTurn, ink, face); hub(p, 17.7f, 12, 3.7f, 1.7f, t * kTurn + 90, ink, face); }
PIC(capReels)
  p.draw("M1.85 12.8L7.9 21.5H24.1L30.15 12.8"); p.bar(14, 16.4f, 4, 4.1f);
  for (int i = 0; i < 2; ++i) p.at(i ? 24 : 8, 8.5f, t * kTurn + i * 60, [&] { p.ring(0, 0, 6.5f); p.draw("M0 0V-6.5M0 0L5.63 3.25M0 0L-5.63 3.25", 1.7f); p.dot(0, 0, 2.2f); });
}
PIC(capCassette)
  p.frame(1.5f, 3.5f, 29, 17, 1); p.draw("M10 20.5l1.6-3.4h8.8l1.6 3.4", 1.6f);
  hub(p, 10.5f, 10.3f, 3.4f, 1.7f, t * kTurn, ink, face); hub(p, 21.5f, 10.3f, 3.4f, 1.7f, t * kTurn + 90, ink, face);
}
PIC(capCartouche)
  p.frame(1.5f, 3.5f, 26, 17, 8.5f); p.seg(31.5f, 4, 31.5f, 20);
  const float u = t > 0 ? frac(t * 0.12f + 0.3f) : 0.3f, a = std::sqrt(mixf(27.04f, 5.76f, u)), b = std::sqrt(mixf(5.76f, 27.04f, u));
  pack(p, 9.7f, 12, a, 200 + t * kTurn * 4 / a); pack(p, 19.3f, 12, b, 320 + t * kTurn * 4 / b);
}
PIC(capReel) p.seg(11.5f, 21, 27, 21); p.dot(11.5f, 11.5f, 11); reel(p, 11.5f, 11.5f, 6, 2.8f, t * kTurn); }
PIC(capRecord)
  p.dot(11.5f, 12, 11);
  p.at(11.5f, 12, t * kTurn, [&] { for (float r : {7.45f, 4.83f}) for (float m : {0.f, kPi}) p.arc(0, 0, r, m - 0.35f, m + 0.35f, 1.7f, face); p.dot(0, 0, 1.6f, face); });
  p.cut("M26 6.5v7l-6.5 5.2", 5); p.draw("M26 6v7.5l-6.8 5.4"); p.dot(26, 4, 2.8f);
}
PIC(capPen)
  p.bar(1, 3, 29, 18, 1.5f);
  auto y = [&](float x) { const float u = t - (22 - x) * 0.09f, b = frac(u * 1.6f); return 12 - 6 * std::sin(u * 15) * (0.18f + 0.8f * std::exp(-3.2f * b)); };
  p.curve(3.5f, 22, y, 2, face);
  p.shape({{21.5f, y(22)}, {28.3f, y(22) - 2.6f}, {28.3f, y(22) + 2.6f}}, face);
}
PIC(capHead)
  p.solid("M10 2h10v5l-2.6 4h-4.8L10 7z"); p.cut("M15 6v5.4", 1.5f); p.bar(1, 13.5f, 28, 7.5f);
  for (int i = 0; i < 4; ++i) { const float x = frac((i * 8 - t * 10) / 32) * 32 - 1; if (x > 1.6f && x < 28.4f) p.seg(x, 15, x, 19.5f, 2.2f, face, true); }
}
PIC(capPocket)
  for (float x : {4.f, 10.1f, 16.2f}) p.bar(x, 0.6f, 3.8f, 3.4f);
  p.bar(0.5f, 4.6f, 23, 19, 1.8f); p.bar(3.5f, 8.5f, 17, 9, 1, face);
  hub(p, 8, 13, 3, 1.6f, t * kTurn, ink, face); hub(p, 16, 13, 3, 1.6f, t * kTurn + 90, ink, face);
}
PIC(capMic)
  p.frame(6, 1.5f, 10, 13, 5); p.draw("M2.5 10.5a8.5 8.5 0 0 0 17 0M11 19v3.5M7 22.5h8");
  p.seg(11, 11.3f, 11, 11.2f - 6.3f * level(t), 5.6f);
}

// ---- the metronome

PIC(metroOut)
  const float a = (t > 0 ? 38 * swing(t) : 28) * kPi / 180;
  p.draw("M9.5 3h7L21.5 22h-17z"); p.solid("M5.8 16h14.4l1.5 5.8H4.3z");
  auto on = [&](float l) { return SkPoint{13 + l * std::sin(a), 17 - l * std::cos(a)}; };
  c->drawLine(on(2), on(15), p.line(5, face)); c->drawLine(on(0), on(15.5f), p.line(2, ink)); p.dot(on(10).x(), on(10).y(), 3.2f);
}
PIC(metroPlain) p.draw("M9 3.7h6l4 16.6H5z"); p.at(12, 16, t > 0 ? 28 * swing(t) : 30, [&] { p.seg(0, 0, 0, -10.5f); }); }
PIC(metroPendulum)
  const float s = swing(t);
  p.seg(8, 2, 20, 2); p.at(14, 2.5f, -34 * s, [&] { p.seg(0, 0, 0, 13, 1.6f); p.dot(0, 15.5f, 4.4f); });
  p.seg(2, 15, 2, 20, 2.4f, p.faint(clamp01((-s - 0.5f) * 2, 0.2f), ink)); p.seg(26, 15, 26, 20, 2.4f, p.faint(clamp01((s - 0.5f) * 2, 0.2f), ink));
}
PIC(metroBall)
  const float u = frac(t * kBps), h = t > 0 ? 4 * u * (1 - u) : 0.62f, q = t > 0 ? std::exp(-14 * std::min(u, 1 - u)) : 0, y = 16.9f + 1.3f * q - 12 * h;
  p.seg(3, 22.3f, 21, 22.3f); c->drawOval(SkRect::MakeLTRB(7.6f - 1.4f * q, y - 4.4f + 1.3f * q, 16.4f + 1.4f * q, y + 4.4f - 1.3f * q), Pen::in(ink));
}
PIC(metroBell)
  p.at(10, 10.5f, t > 0 ? 7 * hit(t) * std::sin(t * 45) : 0, [&] { p.solid("M-7.500 7.500C-5.500 5-6-6 0-6S5.500 5 7.500 7.500z"); });
  p.dot(10, 20.8f, 2.2f);
  p.at(25, 22.5f, t > 0 ? mixf(-4, 26, std::sin(frac(t * kBps) * kPi)) : 18, [&] { p.seg(0, 0, 0, -13); p.solid("M-5-17h7v5h-7z"); });
}
PIC(metroPecker)
  const float u = frac(t * kBps), k = t > 0 ? std::exp(-9 * u) + std::exp(-9 * (1 - u)) * 0.6f : 0.35f;
  p.bar(22.5f, 0, 5, 24);
  p.at(10.5f, 13, mixf(-17, 4, clamp01(k)), [&] { p.solid("M-9.500 5C-8.500-1-5-6.500-.5-8L-3-11.500L3.500-9.500C5.500-8.700 6.300-7.200 6.300-5.700L12-4.500L5.800-3C5 1 1 4.500-4 5.500L-8 11.500L-10.500 10.500z"); p.dot(2.3f, -6, 1.1f, face); });
  p.seg(16, 17.5f, 22, 15.5f, 1.8f);
}

// ---- Record automation

PIC(autoDot)
  auto y = [&](float x) { return 12 - 6 * std::sin((x - 26) * 0.36f + t * 2.6f + 1) * (0.7f + 0.3f * std::sin((x - 26) * 0.13f + t)); };
  p.curve(2, 26, y); p.dot(27, y(27), 4, kRed);
}
PIC(autoPlain) p.draw("M2 17c4 0 4.5-10.5 8.5-10.5c2.3 0 3.2 2.5 4.5 4.8"); p.ring(19, 14, 4, 2, kRed); }
PIC(autoKnob)
  const float a = t > 0 ? mixf(-3.9f, 0.55f, 0.5f + 0.5f * std::sin(t * 1.7f) * std::cos(t * 0.6f)) : -1.3f;
  p.arc(13, 13.5f, 10.5f, -3.9f, std::max(-3.8f, a), 2.4f, kRed);
  p.at(13, 13.5f, a * 180 / kPi, [&] { p.dot(0, 0, 7.2f); p.seg(1.5f, 0, 7, 0, 2.2f, face, true); });
}
PIC(autoFader)
  auto y = [&](float x) { return 12 - 6.5f * std::sin((x - 20) * 0.33f + t * 2.2f + 0.7f); };
  p.seg(26, 2, 26, 22); p.bar(20.5f, y(20) - 3, 11, 6, 1, kRed); p.curve(1.5f, 18, y);
}
PIC(autoPen)
  const float x = mixf(3, 17, clamp01((t > 0 ? frac(t * 0.4f) : 0.72f) / 0.85f));
  auto y = [](float v) { return 17.5f - 4.5f * std::sin((v - 3) * 0.62f); };
  p.curve(2, x, y); p.at(x + 0.3f, y(x), 0, [&] { p.solid("M0 0L1-5.500L9.500-14L13-10.500L4.500-2z", kRed); });
}
PIC(autoToy)
  p.bar(0.5f, 1, 27, 22, 2.8f, kRed); p.bar(4.5f, 4.5f, 19, 11.5f, 0.8f, face); p.dot(6.5f, 19.3f, 2.2f, face); p.dot(21.5f, 19.3f, 2.2f, face);
  static constexpr SkPoint way[9] = {{6.5f, 14}, {6.5f, 9}, {10.5f, 9}, {10.5f, 12}, {14, 12}, {14, 6.5f}, {18, 6.5f}, {18, 11}, {21.5f, 11}};
  float left = (t > 0 ? frac(t * 0.25f) : 0.75f) * 9.2f;
  for (int i = 1; i < 9 && left > 0; ++i, --left) { const float k = std::min(1.f, left); p.seg(way[i - 1].x(), way[i - 1].y(), mixf(way[i - 1].x(), way[i].x(), k), mixf(way[i - 1].y(), way[i].y(), k), 1.7f); }
}

// ---- the keyboard

PIC(keysPlaying)
  static constexpr int order[4] = {0, 2, 1, 3};
  for (int i = 0; i < 4; ++i) { const float on = t > 0 && order[(int)std::floor(t * kBps) % 4] == i ? hit(t) : 0; p.bar(1 + i * 7.f, 2 + 1.2f * on, 6, 18.5f + 1.4f * on, 0.6f, on > 0.25f ? SkColor(0xff4c8dff) : ink); }  // colour: the key that sounds
  for (int i = 0; i < 3; ++i) { p.bar(5 + i * 7.f, 0, 5.2f, 13.5f, 0, face); p.bar(6 + i * 7.f, 2, 3.2f, 10); }
}
PIC(keysPlain) p.frame(2, 3.7f, 20, 16.5f, 2.4f); p.draw("M8.7 4.5V19.5M15.3 4.5V19.5", 1.6f); p.bar(6.7f, 4.5f, 3.9f, 8.4f); p.bar(13.3f, 4.5f, 3.9f, 8.4f); }
PIC(keysRising)
  const float u = frac(t * 0.36f), k = t > 0 ? (u < 0.22f ? 1 - ease(u / 0.18f) : u < 0.5f ? ease((u - 0.24f) / 0.18f) : 1) : 0.62f;
  p.seg(1.5f, 21.5f, 28.5f, 21.5f);
  SkAutoCanvasRestore ar(c, true);
  c->clipRect(SkRect::MakeWH(30, 20), true);
  c->translate(0, mixf(20, 4, k));
  p.bar(4, 0, 22, 18);
  for (float x : {9.5f, 15.f, 20.5f}) { p.seg(x, 0, x, 18, 1.5f, face, true); p.seg(x, 0, x, 9, 3.4f, face, true); }
}
PIC(keysFalling)
  p.bar(1, 15.5f, 27, 7);
  for (float x : {7.75f, 14.5f, 21.25f}) p.seg(x, 15, x, 23, 1.5f, face, true);
  static constexpr float at[4][4] = {{2.5f, 0, 5, 0.75f}, {9.25f, 0.55f, 3.5f, 0.55f}, {16, 0.25f, 6, 0.45f}, {22.75f, 0.8f, 4, 0.3f}};
  for (auto& n : at) { const float y = mixf(-n[2], 13.8f, t > 0 ? frac(t * 0.55f + n[1]) : n[3]), a = std::max(0.f, y); p.bar(n[0], a, 3.8f, std::min(13.8f, y + n[2]) - a, 0.8f); }
}
PIC(keysGrand)
  p.solid("M2 23V8C2 4 5 1.5 8.5 1.5S14.5 4 15 8S19 12 21.5 13.5S25 17 25 19V23z"); p.cut("M2 18H25M6.6 18V23.5M11.2 18V23.5M15.8 18V23.5M20.4 18V23.5", 1.5f);
  static constexpr float at[3][2] = {{5.5f, 6.5f}, {8.5f, 5}, {11.5f, 7}};
  for (int i = 0; i < 3; ++i) {
    const float a = t > 0 ? 0.7f * std::exp(-3 * frac(t * kBps / 2 - i / 3.f)) * std::sin(t * 40 + i) : 0;
    SkPathBuilder b; b.moveTo(at[i][0], at[i][1]); b.quadTo(at[i][0] + a * 2, 10.5f, at[i][0], 15); c->drawPath(b.detach(), p.line(1.5f, face, true));
  }
}
PIC(keysAccordion)
  const float g = t > 0 ? mixf(9, 18, 0.5f + 0.5f * std::sin(t * 2.4f)) : 14, a = 16 - g / 2, b = 16 + g / 2;
  p.bar(a - 6.8f, 2.8f, 6.3f, 18.5f, 0.8f); p.bar(b + 0.5f, 2.8f, 6.3f, 18.5f, 0.8f);
  SkPathBuilder d;
  for (int i = 0; i <= 6; ++i) { const SkPoint q{mixf(a, b, i / 6.f), i % 2 ? 6 : 3.8f}; if (i) d.lineTo(q); else d.moveTo(q); }
  for (int i = 6; i >= 0; --i) d.lineTo(mixf(a, b, i / 6.f), i % 2 ? 18 : 20.2f);
  d.close();
  c->drawPath(d.detach(), p.line(1.9f, ink));
}

// ---- Low latency

PIC(lowBolt)
  { SkAutoCanvasRestore ar(c, true); c->translate(7, 0); p.solid("M13.6 1.5L4.6 13.4H11L9.4 22.5L19 10H12.7z"); }
  static constexpr float at[3][3] = {{5, 0, 8}, {12, 0.4f, 6}, {19, 0.7f, 9}};
  for (int i = 0; i < 3; ++i) { const float u = t > 0 ? frac(t * 1.7f + at[i][1]) : 0.45f, x = 10 - 10 * u, b = std::min(10 - i * 1.5f, x + at[i][2] * (1 - u) * 0.8f); if (b > x + 0.3f) p.seg(x, at[i][0], b, at[i][0], 1.8f); }
}
PIC(lowPlain) p.draw("M14 2.7L5.7 13.5H11.6L10.1 21.3L18.3 10.5H12.5z"); }
PIC(lowWatch) p.ring(11, 13.5f, 8.8f); p.draw("M11 4.5V1.5M8 1.5H14M18 6L19.8 4.2"); p.at(11, 13.5f, 40 + t * 420, [&] { p.seg(0, 1.5f, 0, -5.2f); }); }
PIC(lowComet)
  static constexpr float len[3] = {10, 18, 8};
  p.dot(27.5f, 12 + (t > 0 ? 0.8f * std::sin(t * 9) : 0), 5.6f);
  for (int i = 0; i < 3; ++i) { const float x = i == 1 ? 20.5f : 21.5f, y = 12 + (i - 1) * 3.7f; p.seg(x - len[i] * (t > 0 ? 0.72f + 0.28f * std::sin(t * 17 + i * 2.2f) : 0.9f), y, x, y); }
}
PIC(lowPath)
  const float u = t > 0 ? frac(t * kBps * 0.75f) : 0.3f;
  p.seg(3, 5, 3, 19, 3);
  p.draw("M22 6.5a7.5 7.5 0 0 1 0 11M26 3a12.5 12.5 0 0 1 0 18", 2, p.faint(t > 0 ? (u < 0.2f ? 0.3f : clamp01(1.2f - (u - 0.2f) * 1.3f, 0.3f)) : 1, ink));
  p.dot(mixf(8, 17, ease(u / 0.22f)), 12, 3.4f, p.faint(t > 0 ? (u < 0.22f ? 1 : clamp01(1 - (u - 0.22f) * 5, 0.25f)) : 1, ink));
}
PIC(lowSpeed)
  p.draw("M4.2 20A11.5 11.5 0 1 1 23.8 20");
  p.at(14, 14, t > 0 ? mixf(-150, -12 + 4 * std::sin(t * 23), ease(t * 2.5f)) : -125, [&] { p.seg(0, 0, 8, 0); });
  p.dot(14, 14, 3);
}

// ---- the sign before the song's time

PIC(timeMoon)
  const float a = t * kPi / 4 + 0.6f, x = 13 * std::cos(a), y = 5.5f * std::sin(a), r = -18 * kPi / 180, X = 15 + x * std::cos(r) - y * std::sin(r), Y = 12 + x * std::sin(r) + y * std::cos(r);
  p.at(15, 12, -18, [&] { c->drawOval(SkRect::MakeLTRB(-13, -5.5f, 13, 5.5f), p.line(1.4f, p.faint(0.45f, ink))); });
  if (std::sin(a) <= 0) p.dot(X, Y, 3, kAmber);
  p.dot(15, 12, 6);
  if (std::sin(a) > 0) p.dot(X, Y, 3, kAmber);
}
PIC(timePlain) p.draw("M2 6H12M7 6V18M16 12.5H24M20 8.5V16.5", 2.4f, kAmber); }
PIC(timeRocket)
  p.solid("M12 .5C16 3 17 8 16.3 13.5H7.7C7 8 8 3 12 .5zM6.7 9L3 14.5V18L7.5 15zM17.3 9L21 14.5V18L16.5 15z"); p.dot(12, 7.2f, 2, face);
  if (const float h = t > 0 ? 4.5f + 2.2f * std::sin(t * 31) + 1.5f * std::sin(t * 19) : 0; h > 0) {
    SkPathBuilder b; b.moveTo(8.8f, 15); b.lineTo(15.2f, 15); b.quadTo(15, 17 + h * 0.4f, 12, 16 + h); b.quadTo(9, 17 + h * 0.4f, 8.8f, 15); b.close(); c->drawPath(b.detach(), Pen::in(kAmber));
  }
}
PIC(timeWatch)
  const float s = t > 0 ? std::floor(t) + ease(frac(t) * 6) : 9, a = s * 6;
  c->drawArc(SkRect::MakeLTRB(4, 6.5f, 18, 20.5f), -90, std::fmod(a, 360.f), true, Pen::in(p.faint(0.55f, kAmber)));
  p.ring(11, 13.5f, 8.8f); p.draw("M11 4.5V1.5M8 1.5H14"); p.at(11, 13.5f, a, [&] { p.seg(0, 0, 0, -5.5f); });
}
PIC(timeObelisk)
  const float u = t > 0 ? frac(t / 9 + 0.25f) : 0.22f, a = kPi * (1 - u), L = -std::cos(a) * 13;
  p.shape({{14.2f, 20}, {17.8f, 20}, {16 + L, 23.5f}}, p.faint(0.4f, ink)); p.solid("M14.2 20L14.8 6L16 3.5L17.2 6L17.8 20z"); p.seg(2, 21, 30, 21);
  p.dot(16 + 13 * std::cos(a), 17 - 14 * std::sin(a), 3, p.faint(clamp01(std::min(u, 1 - u) * 12), kAmber));
}
PIC(timeSand)
  const float u = t > 0 ? frac(t / 6) : 0.35f, k = clamp01(u / 0.88f), y = -8 + 6 * k, w = y < -6 ? 4.4f : clamp01(4.4f - (y + 6) * 0.85f, 0.4f, 4.4f), h = 6 * k;
  p.at(10, 12, 180 * ease((u - 0.88f) / 0.12f), [&] {
    p.draw("M-7.500-10.200H7.500M-7.500 10.200H7.500"); p.draw("M-6-10V-6.500C-6-3-1.300-2-1.300 0S-6 3-6 6.500V10M6-10V-6.500C6-3 1.300-2 1.300 0S6 3 6 6.500V10", 1.7f);
    if (k < 0.98f) p.shape({{-w, y}, {w, y}, {0, -0.8f}}, kAmber);
    if (h > 0.2f) p.shape({{-4.7f, 8.8f}, {4.7f, 8.8f}, {4.7f, 8.8f - h * 0.55f}, {0, 8.8f - h}, {-4.7f, 8.8f - h * 0.55f}}, kAmber);
  });
}
#undef PIC

}  // namespace

const std::vector<BarPicture>& barPictures(const std::string& control) {
  static const std::map<std::string, std::vector<BarPicture>> all = {
      {"transport.logo", {{"living", "Living cartouche", 32, logoLiving}, {"plain", "Still cartouche", 26, logoPlain}, {"gears", "Two gears", 29, logoGears}, {"knob", "Hardware knob", 26, logoKnob},
                          {"switches", "Switches", 28, logoSwitches}, {"screw", "Rack screw", 24, logoScrew}}},
      {"transport.assistant", {{"living", "Living axolotl", 24, askLiving}, {"plain", "Still axolotl", 24, askPlain}, {"swimming", "Swimming axolotl", 34, askSwimming}, {"talking", "Talking wave", 27, askTalking},
                               {"ear", "Listening ear", 28, askEar}, {"ball", "Crystal ball", 24, askBall}}},
      {"transport.mixer", {{"sliders", "Three sliders", 28, mixSliders}, {"cartouche", "Cartouche mixer", 34, mixCartouche}, {"streams", "Streams into one", 36, mixStreams}, {"dials", "Two dials", 34, mixDials},
                           {"needle", "Needle", 30, mixNeedle}, {"rings", "Level rings", 24, mixRings}, {"pyramid", "Step pyramid", 34, mixPyramid}, {"waves", "Woven waves", 34, mixWaves},
                           {"bridge", "Meter bridge", 28, mixBridge}, {"console", "Console", 32, mixConsole}, {"balance", "Balance", 30, mixBalance}, {"shaker", "Cocktail shaker", 24, mixShaker},
                           {"blend", "Blending colours", 30, mixBlend}}},
      {"transport.capture", {{"roller", "Reel and roller", 34, capRoller}, {"loop", "Tape loop", 27, capLoop}, {"reels", "Open reels", 32, capReels}, {"cassette", "Cassette", 32, capCassette},
                             {"cartouche", "Winding cartouche", 33, capCartouche}, {"reel", "Single reel", 28, capReel}, {"record", "Record player", 29, capRecord}, {"pen", "Pen recorder", 31, capPen},
                             {"head", "Tape head", 30, capHead}, {"pocket", "Pocket player", 24, capPocket}, {"mic", "Microphone", 22, capMic}}},
      {"transport.metronome", {{"out", "Swinging out", 26, metroOut}, {"plain", "Plain", 24, metroPlain}, {"pendulum", "Pendulum", 28, metroPendulum}, {"ball", "Bouncing ball", 24, metroBall},
                               {"bell", "Hammer and bell", 28, metroBell}, {"pecker", "Woodpecker", 28, metroPecker}}},
      {"track.recordAutomation", {{"dot", "Drawing dot", 32, autoDot}, {"plain", "Curve and dot", 26, autoPlain}, {"knob", "Knob on its own", 26, autoKnob}, {"fader", "Riding fader", 32, autoFader},
                                  {"pen", "Red pen", 30, autoPen}, {"toy", "Drawing toy", 28, autoToy}}},
      {"transport.keyboard", {{"playing", "Playing keys", 29, keysPlaying}, {"plain", "Two black keys", 24, keysPlain}, {"rising", "Rising keyboard", 30, keysRising}, {"falling", "Falling notes", 29, keysFalling},
                              {"grand", "Grand piano", 27, keysGrand}, {"accordion", "Accordion", 32, keysAccordion}}},
      {"transport.latency", {{"bolt", "Charged bolt", 30, lowBolt}, {"plain", "Hollow bolt", 24, lowPlain}, {"watch", "Fast stopwatch", 22, lowWatch}, {"comet", "Comet", 34, lowComet},
                             {"path", "Short path", 32, lowPath}, {"speed", "Speedometer", 28, lowSpeed}}},
      {"transport.clock", {{"moon", "Moon in orbit", 30, timeMoon}, {"plain", "T+", 26, timePlain}, {"rocket", "Rocket", 24, timeRocket}, {"watch", "Stopwatch", 22, timeWatch},
                           {"obelisk", "Obelisk", 32, timeObelisk}, {"sand", "Sand clock", 20, timeSand}}}};
  static const std::vector<BarPicture> none;
  auto it = all.find(control);
  return it == all.end() ? none : it->second;
}

const BarPicture* barPicture(const std::string& control, const std::string& id) {
  for (auto& p : barPictures(control)) if (id == p.id) return &p;
  return nullptr;
}

void drawBarPicture(SkCanvas* c, const BarPicture& p, const SkRect& box, SkColor ink, float t) {
  SkAutoCanvasRestore ar(c, true);
  const float k = std::min(box.height() / 24, box.width() / p.width);
  c->translate(box.centerX() - p.width * k / 2, box.centerY() - 12 * k);
  c->scale(k, k);
  const SkRect all = SkRect::MakeLTRB(-3, -3, p.width + 3, 27);
  c->saveLayer(&all, nullptr);
  p.draw(c, ink, t);
}

// ============================================================================================ choosing one

namespace {

// All pictures of one button, side by side; the one under the pointer moves. A click takes it, and the list stays open
class PictureList : public View {
 public:
  PictureList(ArrangeScreen* s, const std::string& id, std::function<void()> changed) : fS(s), fId(id), fPics(barPictures(id)), fChanged(std::move(changed)) {
    movable = false;
    outset = 12;
    width(kPad * 2 + kCols * kW + (kCols - 1) * kGap);
    height(kHead + kPad + rows() * kH + (rows() - 1) * kGap);
  }
  static constexpr float kPad = 10, kHead = 34, kW = 88, kH = 72, kGap = 5;
  static constexpr int kCols = 4;
  int rows() const { return ((int)fPics.size() + kCols - 1) / kCols; }
  std::string describe() const override { return "Pictures of a button"; }
  std::string helpAt(SkPoint p, SkRect* area) const override {
    const int i = at(p);
    if (area) *area = i < 0 ? bounds() : cell(i);
    return i < 0 ? "The pictures this button can have" : fPics[(size_t)i].name;
  }
  SkRect cell(int i) const { return SkRect::MakeXYWH(kPad + (i % kCols) * (kW + kGap), kHead + (i / kCols) * (kH + kGap), kW, kH); }
  int at(SkPoint p) const {
    for (int i = 0; i < (int)fPics.size(); ++i) if (cell(i).contains(p.x(), p.y())) return i;
    return -1;
  }
  int chosen() const {
    const std::string now = fS->pref ? fS->pref("ui.picture." + fId) : "";
    for (int i = 0; i < (int)fPics.size(); ++i) if (now == fPics[(size_t)i].id) return i;
    return 0;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = e.kind == PointerEvent::Leave ? -1 : at(p);
    if (i != fHot) { fHot = i; fFrom = -1; fT = 0; invalidate(); if (i >= 0 && !Tween::instant) animate(); }
    if (e.kind == PointerEvent::Up && e.button == 0 && i >= 0 && i == fDown) {
      fS->setPref("ui.picture." + fId, i ? fPics[(size_t)i].id : "");
      invalidate();
      if (fChanged) fChanged();
    }
    if (e.kind == PointerEvent::Down) fDown = i;
    return true;
  }
  void hoverChanged() override { if (!hovered()) { fHot = -1; invalidate(); } }
  Cursor cursorAt(SkPoint p, uint32_t) const override { return at(p) >= 0 ? Cursor::Point : Cursor::None; }
  bool tick(double now) override {
    if (fHot < 0) return false;
    if (fFrom < 0) fFrom = now;
    fT = (float)(now - fFrom);
    invalidate(cell(fHot));
    return true;
  }
  void stilled() override { fHot = -1; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const float rad = cardCorner(8);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), rad, rad), fillP(th.panel2));
    SkPaint edge = lineP(th.line, 1);
    edge.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), edge);
    const BarControl* k = fS->findControl(fId);
    textAt(c, x, "Picture for the " + (k ? k->name : fId), kPad + 2, 22, 12, th.lab);
    const int on = chosen();
    for (int i = 0; i < (int)fPics.size(); ++i) {
      const SkRect r = cell(i);
      const SkColor face = i == fHot ? faceBody(th.strip) : th.well;
      const float q = ctlCorner(4);
      c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillP(face));
      if (i == on || i == fHot) {
        SkPaint p = lineP(i == on ? th.accent : th.dis, i == on ? 2 : 1);
        p.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), q, q), p);
      }
      drawBarPicture(c, fPics[(size_t)i], SkRect::MakeXYWH(r.left() + 8, r.top() + 11, r.width() - 16, 26), th.ink, i == fHot ? fT : 0);
      const std::string name = fPics[(size_t)i].name;
      textAt(c, x, name, r.centerX() - textW(x, name, 10.5f) / 2, r.bottom() - 11, 10.5f, i == on ? th.ink : th.lab);
    }
  }

 private:
  ArrangeScreen* fS;
  std::string fId;
  const std::vector<BarPicture>& fPics;
  std::function<void()> fChanged;
  int fHot = -1, fDown = -1;
  double fFrom = -1;
  float fT = 0;
};

}  // namespace

void ArrangeScreen::choosePicture(const std::string& id, SkRect near_, std::function<void()> changed) {
  Window* w = window();
  if (!w || !setPref || barPictures(id).empty()) return;
  auto v = std::make_unique<PictureList>(this, id, std::move(changed));
  const float W = PictureList::kPad * 2 + PictureList::kCols * PictureList::kW + (PictureList::kCols - 1) * PictureList::kGap;
  const float H = PictureList::kHead + PictureList::kPad + v->rows() * PictureList::kH + (v->rows() - 1) * PictureList::kGap;
  const float x = std::clamp(near_.centerX() - W / 2, 6.f, std::max(6.f, w->size().width() - W - 6));
  w->openLayer(std::move(v), {x, near_.centerY() < w->size().height() / 2 ? near_.bottom() + 8 : std::max(6.f, near_.top() - H - 8)});
}

// ============================================================================================ on the buttons

bool drawWorn(SkCanvas* c, const BarLook& l, const SkRect& box, SkColor ink) {
  if (l.picture) drawBarPicture(c, *l.picture, box, ink, l.t);
  return l.picture != nullptr;
}

namespace {
// the one view that keeps the chosen pictures moving, 30 times a second and only while one of them has a reason to
class PictureClock : public View {
 public:
  explicit PictureClock(std::function<bool(double)> step) : fStep(std::move(step)) {
    width(0);
    height(0);
    outset = 0;
  }
  bool hitSelf(SkPoint) const override { return false; }
  bool tick(double now) override { return fStep(now); }

 private:
  std::function<bool(double)> fStep;
};
}  // namespace

void ArrangeScreen::applyPictures() {
  bool any = false;
  for (auto& k : fBarControls) {
    if (barPictures(k.id).empty()) continue;
    BarLook* l = lookOf(k);
    if (!l) continue;
    const BarPicture* p = barPicture(k.id, pref("ui.picture." + k.id));
    if (p == &barPictures(k.id)[0]) p = nullptr;  // the button draws that one itself
    any |= p != nullptr;
    if (l->picture == p) continue;
    l->picture = p;
    l->t = 0;
    k.view->invalidate();
    if (k.id == "transport.logo") k.view->overlayMoved();
  }
  fPictures = any;
  if (any && !fPictureClock) {
    fPictureClock = add<PictureClock>([this](double now) { return stepPictures(now); });
    YGNodeStyleSetPositionType(fPictureClock->node(), YGPositionTypeAbsolute);
  }
}

BarLook* ArrangeScreen::lookOf(const BarControl& k) const {
  if (k.id == "transport.clock") return &fClock->worn;
  if (k.id == "transport.keyboard") return &fKeysLit->worn;
  return k.button ? &static_cast<WebButton*>(k.button)->worn : nullptr;
}

// Why a picture moves: the pointer is on it, or the reason the button always had (the beat, what plays, what comes in)
bool ArrangeScreen::pictureMoves(const BarControl& k) const {
  const std::string& id = k.id;
  if (Tween::instant) return false;
  if (id == "transport.keyboard" ? fKeysLit->hovered() : k.view->hovered()) return true;
  if (id == "transport.metronome") return playing() && fMetro && fMetro->onFn && fMetro->onFn();
  if (id == "transport.clock") return playing();
  if (id == "track.recordAutomation") return playing() && (fRec.active || !fCurvePid.empty());
  if (id == "transport.capture") return fCapture->turns();
  if (id == "transport.latency") return fBolt->ran() >= 0;
  if (id == "transport.assistant") return fAsk->stirs();
  if (id == "transport.logo") return fMark->waves();
  if (id == "transport.keyboard") return fKeysLit->shown() != 0;
  if (id == "transport.mixer") return static_cast<MixerButton*>(fMixerBtn)->move() != SlidersMove::None;
  return false;
}

bool ArrangeScreen::stepPictures(double now) {
  if (!fPictures) return false;
  const double d = now - fPictureAt;
  const bool due = fPictureAt < 0 || d >= 0.030 || d < 0;
  bool run = false;
  for (auto& k : fBarControls) {
    BarLook* l = barPictures(k.id).empty() ? nullptr : lookOf(k);
    if (!l || !l->picture || k.view->hidden()) continue;
    const bool go = pictureMoves(k);
    run |= go;
    if (!due) continue;
    float t = 0;
    if (go) t = playing() && (k.id == "transport.metronome" || k.id == "transport.clock") ? (float)std::fmod(beatNow() / kBps, 720) + 0.001f  // with the song's beat
                                                                                         : l->t + (float)std::clamp(d, 0.001, 0.1);
    if (t == l->t) continue;
    l->t = t;
    if (k.id == "transport.logo") k.view->overlayMoved(); else k.view->invalidate();
  }
  if (due) fPictureAt = now;
  if (!run) fPictureAt = -1;
  return run;
}

void ArrangeScreen::wakePictures() {
  if (!fPictures || !fPictureClock || fPictureAt >= 0) return;
  for (auto& k : fBarControls)
    if (!barPictures(k.id).empty() && lookOf(k) && lookOf(k)->picture && !k.view->hidden() && pictureMoves(k)) return fPictureClock->animate();
}

}  // namespace fn::ui
