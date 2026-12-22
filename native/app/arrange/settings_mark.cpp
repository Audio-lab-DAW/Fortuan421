#include "arrange/settings_mark.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kOrbit[3] = {3, 5, 7}, kMoon[3] = {0.5f, 0.56f, 0.72f}, kSun = 0.9f;  // in units of the mark
constexpr float kFlat = 0.42f, kLean = 18;  // tilted: the orbits' height to their width, and their turn in degrees
constexpr double kLap = 0.8;

SkColor blend(SkColor a, SkColor b, float t) {
  auto m = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}
}  // namespace

SettingsMark::SettingsMark(std::function<void()> onClick) : WebButton("", nullptr, std::move(onClick)) {
  clock = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
}

bool SettingsMark::moves() const {
  if (!window() || Tween::instant || (front && !front())) return false;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

void SettingsMark::arm(double in) {
  const double t = clock();
  if (!later || fDue > t) return;  // an earlier call comes anyway
  fDue = t + in;
  later(in);
}

void SettingsMark::turn() {
  const double t = clock();
  if (!moves()) {  // it stands; paint(), hoverChanged() or the next turn() start it again
    fLast = -1;
    if (Tween::instant && (fTilt.to || fLight.to || fNear.to || fLap >= 0)) {
      fTilt.jump(0); fLight.jump(0); fNear.jump(0);
      fLap = -1;
      overlayMoved();
    }
    return;
  }
  if (fDue > t + 0.002) return;  // somebody else's call
  if (fLast >= 0) fPhi = std::fmod(fPhi + std::clamp(t - fLast, 0.0, 0.1) * kDegrees, 360.0);
  fLast = t;
  aim();
  overlayMoved();
  arm(kStep);
}

void SettingsMark::aim() {
  if (!moves()) return;
  const bool open = settingsOpen && settingsOpen();
  const float tilt = open || hovered() ? 1.f : 0.f, on = open ? 1.f : 0.f;
  const double t = now();
  bool go = false;
  auto to = [&](Tween& w, float v, double d) { if (w.to != v) { w.start(w.at(t), v, t, d); go = true; } };
  to(fTilt, tilt, 0.25);
  to(fLight, on, open ? 0.4 : 0.3);
  to(fNear, on, open ? 0.45 : 0.35);
  if (fOpen && !open && fLap < 0) { fLap = t; go = true; }  // Settings closed: once round
  fOpen = open;
  if (go) animate();
}

void SettingsMark::hoverChanged() {
  WebButton::hoverChanged();
  if (!moves()) return;
  if (hovered() && fLap < 0) { fLap = now(); animate(); }
  aim();
}

bool SettingsMark::tick(double t) {
  fNow = t;
  if (fLap >= 0 && t >= fLap + kLap) fLap = -1;
  overlayMoved();
  return fLap >= 0 || fTilt.running(t) || fLight.running(t) || fNear.running(t);
}

void SettingsMark::stilled() {
  fLap = -1;
  fTilt.jump(fTilt.to); fLight.jump(fLight.to); fNear.jump(fNear.to);
}

void SettingsMark::paint(SkCanvas* c, const Ctx& x) {
  WebButton::paint(c, x);
  useOverlay();
  if (moves()) arm(kStep);  // the first picture, or shown again
}

void SettingsMark::paintOverlay(SkCanvas* c, const Ctx&) {
  const float k = fTilt.at(fNow), L = fLight.at(fNow), near = fNear.at(fNow);
  double phi = fPhi;
  if (fLap >= 0) { const double u = std::clamp((fNow - fLap) / kLap, 0.0, 1.0); phi += 360 * (1 - std::pow(1 - u, 4)); }
  const float flat = 1 + (kFlat - 1) * k, up = std::sqrt(std::max(0.f, 1 - flat * flat)), lean = kLean * kPi / 180;
  const SkRect b = bounds();
  // far away the flat mark fits the button, close by the tilted one does
  const float u0 = (std::min(b.width(), b.height()) - 3) / 2 / (kOrbit[2] + 2 * kMoon[2]);
  const float w = kOrbit[2] * std::hypot(std::cos(lean), kFlat * std::sin(lean)), h = kOrbit[2] * std::hypot(std::sin(lean), kFlat * std::cos(lean));
  const float u1 = std::max(u0, std::min((b.width() / 2 - 1.5f) / (w + kMoon[2]), (b.height() / 2 - 1.5f) / (h + kMoon[2])));
  const float u = u0 * std::pow(u1 / u0, near), moonK = 2 - near, sunR = kSun * u * (1.5f - 0.5f * near);

  const SkColor gold = pageC(0xfff5c84c), ice = pageC(0xff8fb4ff), dark = pageC(0xff17191c);
  const SkColor moonC[3] = {gold, ice, gold};
  const SkPaint ring = [&] { SkPaint p = lineP(pageC(0xff6f86b8), 1.1f); p.setAntiAlias(true); return p; }();
  const float at[3] = {float(4 * phi), float(240 + 2 * phi), float(120 + phi)};

  c->save();
  c->translate(b.centerX(), b.centerY());
  c->rotate(-kLean * k);
  auto half = [&](bool front) {
    for (float R : kOrbit) c->drawArc(SkRect::MakeLTRB(-R * u, -R * u * flat, R * u, R * u * flat), front ? 0 : 180, 180, false, ring);
  };
  auto moons = [&](bool front) {
    for (int m = 0; m < 3; ++m) {
      const float t = std::fmod(at[m], 360.f) * kPi / 180, st = std::sin(t), ct = std::cos(t);
      if ((st <= 0) != front) continue;
      const float r = kMoon[m] * u * moonK;
      const SkPoint p{kOrbit[m] * u * ct, -kOrbit[m] * u * flat * st};
      if (L < 0.004f) { c->drawCircle(p, r, fillP(moonC[m])); continue; }
      c->drawCircle(p, r, fillP(blend(moonC[m], dark, 0.82f * L)));  // its night side, and the day side towards the sun
      SkPathBuilder day;
      const float edge = st * up;  // how much of the day side is seen
      for (int i = 0; i <= 12; ++i) { const float a = -kPi / 2 + kPi * i / 12; const SkPoint q{r * std::cos(a), r * std::sin(a)}; i ? day.lineTo(q) : day.moveTo(q); }
      for (int i = 1; i < 12; ++i) { const float a = kPi / 2 - kPi * i / 12; day.lineTo({-r * edge * std::cos(a), r * std::sin(a)}); }
      day.close();
      c->save();
      c->translate(p.x(), p.y());
      c->rotate(std::atan2(flat * st, -ct) * 180 / kPi);
      c->drawPath(day.detach(), fillP(moonC[m]));
      c->restore();
    }
  };
  half(false);
  moons(false);
  if (L > 0.004f) {
    const SkColor cs[2] = {withAlpha(gold, 0.45f * L), withAlpha(gold, 0)};
    SkPaint halo;
    halo.setShader(SkGradientShader::MakeRadial({0, 0}, sunR * 2.4f, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawCircle(0, 0, sunR * 2.4f, halo);
  }
  c->drawCircle(0, 0, sunR, fillP(blend(pageC(0xffc8a24a), pageC(0xfffff1b8), L)));
  half(true);
  moons(true);
  c->restore();
}

}  // namespace fn::ui
