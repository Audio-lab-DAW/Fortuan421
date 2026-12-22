#include "arrange/settings_mark.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "arrange/fortuan_logo.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

namespace {
constexpr float kBarOut = 22;  // how far the end line goes out under the pointer, in the logo's units

SkColor blend(SkColor a, SkColor b, float t) {
  auto m = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}
}  // namespace

SettingsMark::SettingsMark(std::function<void()> onClick) : WebButton("", nullptr, std::move(onClick)) {}

bool SettingsMark::moves() const {
  if (!window() || Tween::instant || (front && !front())) return false;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

void SettingsMark::turn() {
  if (moves() || (fRun < 0 && !fHover.running(fNow) && !fPress.running(fNow))) return;
  stilled();  // it may not move any more: what was moving ends where it was going
  overlayMoved();
}

// The window's clock is the time of the last frame, and at rest there was none for a long while. So what starts here starts
// at that old time (fStamp) and the first tick moves it to the real one.
void SettingsMark::go(Tween& w, float to, double d, bool again) {
  if (!fPend) { fPend = true; fStamp = now(); }
  const double t = fStamp;
  if (w.to != to) w.start(w.at(std::max(fNow, t)), to, t, moves() ? d : 0);
  if (again && moves()) fRun = t;
  if (fRun >= 0 || w.running(t)) { animate(); return; }
  fPend = false;
  overlayMoved();
}

void SettingsMark::hoverChanged() {
  WebButton::hoverChanged();
  go(fHover, hovered() ? 1.f : 0.f, hovered() ? 0.18 : 0.26, hovered() && fRun < 0);
}

bool SettingsMark::pointer(const PointerEvent& e, SkPoint p) {
  const bool was = fPressed;
  const bool used = WebButton::pointer(e, p);
  if (fPressed != was) go(fPress, fPressed ? 1.f : 0.f, fPressed ? 0.07 : 0.24, !fPressed);
  return used;
}

bool SettingsMark::tick(double t) {
  if (fPend) {
    const double late = t - fStamp;
    for (Tween* w : {&fHover, &fPress}) if (w->t0 == fStamp && w->dur > 0) w->t0 += late;
    if (fRun == fStamp) fRun += late;
    fPend = false;
  }
  fNow = t;
  if (fRun >= 0 && t >= fRun + kRun) fRun = -1;
  overlayMoved();
  return fRun >= 0 || fHover.running(t) || fPress.running(t);
}

void SettingsMark::stilled() {
  fRun = -1;
  fPend = false;
  fHover.jump(fHover.to);
  fPress.jump(fPress.to);
}

void SettingsMark::paint(SkCanvas* c, const Ctx& x) {
  WebButton::paint(c, x);
  useOverlay();
}

void SettingsMark::paintOverlay(SkCanvas* c, const Ctx&) {
  const float h = fHover.at(fNow), press = fPress.at(fNow);
  const SkColor rest = pageC(0xffc3cae4), bright = pageC(0xfff4f6ff), gold = pageC(0xfff5c84c);
  LogoLook k;
  k.pill = blend(rest, bright, h);
  k.bar = blend(rest, gold, h);
  k.cut = pageC(0xff17191c);
  if (fRun >= 0) { const float u = (float)std::clamp((fNow - fRun) / kRun, 0.0, 1.0); k.drawn = 1 - (1 - u) * (1 - u); }
  k.barOut = kBarOut * h;
  k.room = kBarOut;
  k.scale = (1 + 0.05f * h) * (1 - 0.12f * press);  // the pointer makes it a little bigger, a press smaller
  k.waveWidth = 48;
  k.mid = 499 + kBarOut / 2;  // in this small button the pill and its line are centred as one shape
  drawFortuanLogo(c, bounds().makeInset(3.5f, 4), k);
}

}  // namespace fn::ui
