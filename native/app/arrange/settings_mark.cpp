#include "arrange/settings_mark.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "arrange/fortuan_logo.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

namespace {
// the logo's own measures: the pill's left end and height, how far the line comes from
constexpr float kPillLeft = 131, kPillTall = 390, kLineFrom = 70;
constexpr float kNudge = 2;  // points the pill goes sideways under the pointer

SkColor blend(SkColor a, SkColor b, float t) {
  auto m = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}
float ease(float t) { return t * t * (3 - 2 * t); }
}  // namespace

SettingsMark::SettingsMark(std::function<void()> onClick) : WebButton("", nullptr, std::move(onClick)) {}

bool SettingsMark::moves() const {
  if (!window() || Tween::instant || (front && !front())) return false;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

void SettingsMark::turn() {
  if (moves() || !(moving() || fWaves)) return;
  stilled();  // it may not move any more: what was moving ends where it was going
  overlayMoved();
}

// The window's clock is the time of the last frame, and at rest there was none for a long while. So what starts here starts
// at that old time (fStamp) and the first tick moves it to the real one.
void SettingsMark::go(Tween& w, float to, double d) {
  if (w.to == to) return;
  if (!fPend) { fPend = true; fStamp = now(); }
  const double t = fStamp;
  w.start(w.at(std::max(fNow, t)), to, t, moves() ? d : 0);
  if (fHover.running(t) || fPress.running(t)) { animate(); return; }
  fPend = false;
  overlayMoved();
}

void SettingsMark::aim() {
  const bool out = hovered() || fOpen;
  go(fHover, out ? 1.f : 0.f, out ? 0.2 : 0.28);
}

void SettingsMark::hoverChanged() {
  WebButton::hoverChanged();
  aim();
  if (hovered() ? !moves() : !fWaves) return;
  if (!fWaves) { fRun.jump(0); fPhase.rest(); }
  fWaves = true;
  fSoft = false;
  fRun.start(running(), hovered() ? 1.f : 0.f, -1, 0.45);  // its first tick knows the time
  animate();
}

void SettingsMark::stir() {
  if (fWaves || moving() || !moves()) return;
  fWaves = fSoft = true;
  fSoftAt = -1;
  fPhase.rest();
  animate();
}

float SettingsMark::running() const {
  if (!fWaves) return 0;
  if (!fSoft) return ease(fRun.t0 < 0 ? fRun.from : fRun.at(fNow));
  return fSoftAt < 0 ? 0 : 0.6f * std::sin((float)std::clamp((fNow - fSoftAt) / kStir, 0.0, 1.0) * 3.14159265f);
}

// Opening and closing a window lays the window out again: that is when Settings may have come or gone. Nothing asks in between.
void SettingsMark::laidOut() {
  WebButton::laidOut();
  const bool open = settingsOpen && settingsOpen();
  if (open == fOpen) return;
  fOpen = open;
  aim();
}

bool SettingsMark::pointer(const PointerEvent& e, SkPoint p) {
  const bool was = fPressed;
  const bool used = WebButton::pointer(e, p);
  if (fPressed != was) go(fPress, fPressed ? 1.f : 0.f, fPressed ? 0.07 : 0.24);
  return used;
}

bool SettingsMark::tick(double t) {
  if (fPend) {
    const double late = t - fStamp;
    for (Tween* w : {&fHover, &fPress}) if (w->t0 == fStamp && w->dur > 0) w->t0 += late;
    fPend = false;
  }
  const bool lifts = moving();
  fNow = t;
  const bool still = !fHover.running(t) && !fPress.running(t);
  bool step = false;
  if (fWaves) {
    if (fSoft && fSoftAt < 0) fSoftAt = t;
    if (!fSoft && fRun.t0 < 0) fRun.t0 = t;
    step = fPhase.step(t);
    if (!moves() || (fSoft ? t >= fSoftAt + kStir : fRun.to == 0 && !fRun.running(t))) { fWaves = fSoft = false; step = true; }
  }
  if (lifts || step) overlayMoved();  // the wave alone: 30 pictures a second
  return !still || fWaves;
}

void SettingsMark::stilled() {
  fPend = fWaves = fSoft = false;
  fHover.jump(fHover.to);
  fPress.jump(fPress.to);
}

// no button face: the pill is the button
void SettingsMark::paint(SkCanvas*, const Ctx&) { useOverlay(); }

void SettingsMark::paintOverlay(SkCanvas* c, const Ctx&) {
  const float h = ease(std::clamp(fHover.at(fNow), 0.f, 1.f)), press = fPress.at(fNow);
  const SkColor rest = pageC(0xffc9cfe6), bright = pageC(0xfff4f6ff), gold = pageC(0xfff5c84c);
  LogoLook k;
  k.pill = blend(rest, bright, h);
  k.bar = SkColorSetA(gold, (U8CPU)std::lround(255 * h));
  k.cut = flatLook() ? shaded(pageTheme().panel) : pageC(0xff17191c);
  k.barOut = -kLineFrom * (1 - h);                 // the line comes out from the pill's end
  k.unit = (bounds().height() - 14) / kPillTall;   // the pill: about half of the bar's height
  // the pill stands at the button's left end and goes a little to the right under the pointer
  k.mid = kPillLeft + (bounds().width() / 2 - 1 - kNudge * h) / k.unit;
  k.scale = 1 - 0.06f * press;
  k.waveWidth = 40;
  k.run = running();
  k.phase = (float)std::fmod(fPhase.turned() * 5, 2 * 3.14159265358979);
  if (worn.picture) {
    SkAutoCanvasRestore ar(c, true);
    c->translate(kNudge * h, 0);
    drawWorn(c, worn, SkRect::MakeXYWH(1, 6, bounds().width() - kNudge - 2, bounds().height() - 12), k.pill);
  } else {
    drawFortuanLogo(c, bounds(), k);
  }
  // Low latency mode (Ilja, 23 Dec 2026): a blue dot on the pill's upper right corner. A ring: on Auto, waiting. In a dark
  // ring of its own, so it reads on the pill and beside it.
  const int low = lowLatency ? lowLatency() : 0;
  if (low == 0) return;
  const float tall = bounds().height() - 14, wide = (773 - 131) * k.unit;  // the pill, as the logo measures it
  const SkPoint at{1 + kNudge * h + wide - 2, bounds().centerY() - tall / 2 + 1.5f};
  c->drawCircle(at.x(), at.y(), 4.6f, fillP(k.cut));
  SkPaint dot = fillP(pageC(0xff4c8dff));
  if (low == 1) { dot.setStroke(true); dot.setStrokeWidth(1.5f); }
  c->drawCircle(at.x(), at.y(), low == 1 ? 2.4f : 3.2f, dot);
}

}  // namespace fn::ui
