#include "arrange/mini_mixer.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/safe_text.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"

namespace fn::ui {
namespace {
constexpr float kCol = 40, kPad = 5, kTop = 11, kHigh = 110, kGap = 5, kRise = 22;
constexpr double kStay = 0.14;  // the way from the button to here

std::string volText(double g) {
  if (g < 0.001) return "-\u221e";
  char t[24];
  const double db = 20 * std::log10(g);
  std::snprintf(t, sizeof t, "%s%.1f", db > 0.04 ? "+" : "", std::fabs(db) < 0.05 ? 0.0 : db);
  return t;
}
std::string cutTo(const SkFont& f, const std::string& s, float w) {
  if (utf8::width(f, s) <= w) return s;
  std::string t = s;
  while (!t.empty() && utf8::width(f, t + "\u2026") > w) {
    while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back();  // a whole letter
    if (!t.empty()) t.pop_back();
  }
  while (!t.empty() && t.back() == ' ') t.pop_back();
  return t + "\u2026";
}
}  // namespace

MiniMixer::MiniMixer(ArrangeScreen* s, View* button) : fS(s), fButton(button) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  clips = true;
  coversMeters = true;
  outset = 0;
  alpha = 0;
  setHidden(true);
}

void MiniMixer::button(bool over) { over ? come() : leave(); }
void MiniMixer::hoverChanged() { if (!hovered()) { fHot = -1; invalidate(); leave(); } }

void MiniMixer::come() {
  const song::Song* S = fS->song();
  if (!S || S->tracks.empty() || !window() || !fS->mixer()->hidden() || fS->mixer()->blind() || window()->menuOpen(fButton)) return;
  if (hidden()) {
    fCount = std::min(3, (int)S->tracks.size());
    const float w = 2 * kPad + fCount * kCol;
    const SkRect b = fButton->winRect(), room = parent()->winRect();
    const float x = std::clamp(std::round(b.centerX() - w / 2), room.left() + 4, std::max(room.left() + 4, room.right() - w - 4));
    const float y = b.top() - kGap - kHigh >= room.top() ? b.top() - kGap - kHigh : b.bottom() + kGap;
    const SkPoint at = parent()->toLocal({x, y});
    setHidden(false);
    placeNow(SkRect::MakeXYWH(at.x(), at.y(), w, kHigh));
    fTip = std::exchange(fButton->tip, std::string());
    levels();
  }
  show(1, 0.07);
}

void MiniMixer::leave() {
  if (hidden() || fHeld >= 0 || !window()) return;
  wakeAt(window()->now() + kStay);
}

void MiniMixer::wake(double) {
  if (!hidden() && fHeld < 0 && !hovered() && !fButton->hovered()) show(0, 0.09);
}

void MiniMixer::show(float to, double sec) {
  if (!fUp.aim(to, sec)) return;
  if (Tween::instant) { stilled(); return; }
  animate();
}

bool MiniMixer::tick(double now) {
  fNow = now;
  const bool run = fUp.step(now);
  alpha = std::clamp(fUp.at(now) * 1.6f, 0.f, 1.f);
  invalidate();
  if (!run && fUp.to == 0) drop();
  return run;
}

void MiniMixer::stilled() {
  fUp.end();
  alpha = fUp.to;
  if (fUp.to == 0) drop(); else invalidate();
}

void MiniMixer::drop() {
  letGo();
  if (hidden()) return;
  fUp.to = 0;
  fUp.end();
  alpha = 0;
  fHot = -1;
  fButton->tip = std::move(fTip);
  setHidden(true);
}

std::string MiniMixer::pid(int i) const {
  const int t = fS->faderTrack(i);
  return t < 0 ? std::string() : "t:" + fS->song()->tracks[(size_t)t].id + ":vol";
}

double MiniMixer::gain(int i) const {
  const std::string p = pid(i);
  const double n = p.empty() ? 0 : fS->knobNow(p);
  return n <= 0.001 ? 0 : std::pow(10, song::taperDb(n) / 20);
}

void MiniMixer::set(int i, float pos) {
  pos = std::clamp(pos, 0.f, 1.f);
  const int t = fS->faderTrack(i);
  if (t < 0) return;
  const double g = faderGain(pos);
  fS->turnKnob(pid(i), g < 0.001 ? 0 : song::taperPos(20 * std::log10(g)));
  fS->mixerFader(t, pos);
  invalidate();
}

void MiniMixer::letGo() {
  if (fHeld < 0) return;
  fHeld = -1;
  fS->holdKnob(fHeldPid, false);
  fS->mixerFaderDone();
  invalidate();
}

int MiniMixer::column(SkPoint p) const {
  const int i = (int)std::floor((p.x() - kPad) / kCol);
  return p.y() < 0 || p.y() > kHigh || i < 0 || i >= fCount ? -1 : i;
}

SkPoint MiniMixer::cap(int i) const { return {kPad + (i + 0.5f) * kCol, kTop + (1 - faderPos(gain(i))) * kFaderH}; }

bool MiniMixer::pointer(const PointerEvent& e, SkPoint p) {
  if (!fS->song()) return false;
  if (e.kind == PointerEvent::Down) {
    const int i = column(p);
    if (e.button != 0 || i < 0 || pid(i).empty()) return true;
    fHeld = fHot = i;
    fHeldPid = pid(i);
    fHeldTrack = fS->faderTrack(i);
    fS->holdKnob(fHeldPid, true);
    fY0 = p.y();
    fPos0 = faderPos(gain(i));
    if (e.clicks >= 2) { set(i, faderPos(1)); letGo(); }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fHeld < 0) {
      if (const int i = column(p); i != fHot) { fHot = i; invalidate(); }
      return false;
    }
    if (fS->faderTrack(fHeld) != fHeldTrack) { letGo(); return true; }  // the song changed under it
    if (p.y() != fY0) set(fHeld, fPos0 + (fY0 - p.y()) / kFaderH * ((e.mods & kShift) ? 0.1f : 1.f));
    return true;
  }
  if (e.kind == PointerEvent::Up && fHeld >= 0) {
    letGo();
    if (!hovered()) leave();
    return true;
  }
  return false;
}

bool MiniMixer::scroll(const ScrollEvent& e, SkPoint p) {
  const int i = column(p);
  if (i < 0 || fHeld >= 0 || pid(i).empty()) return true;
  set(i, faderPos(gain(i)) + e.dy * 0.002f);  // as the wheel on the button turns the master
  fS->mixerFaderDone();
  return true;
}

void MiniMixer::faders() {
  if (hidden()) return;
  bool moved = false;
  for (int i = 0; i < fCount; ++i) moved = moved || std::fabs(cap(i).y() - fDrawn[i]) >= 0.2f;
  if (moved) invalidate();
}

void MiniMixer::levels() {
  if (hidden()) return;
  bool moved = false;
  for (int i = 0; i < fCount; ++i) {
    const int t = fS->faderTrack(i);
    const bool has = t >= 0 && t < (int)fS->meters().size();
    const int h = !has ? 0 : (int)std::lround(faderPos(std::max(fS->meters()[(size_t)t].l, fS->meters()[(size_t)t].r)) * kFaderH);
    moved = moved || h != fLv[i];
    fLv[i] = h;
  }
  if (moved) invalidate();
}

void MiniMixer::covers(std::vector<SkRRect>& out) const {
  if (alpha >= 1) View::covers(out);
}

void MiniMixer::paint(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->song();
  if (!S) return;
  const float up = std::clamp(fUp.at(fNow), 0.f, 1.f), q = ctlCorner(4);
  SkAutoCanvasRestore ar(c, true);
  c->translate(0, (1 - up) * kRise);  // out from behind the bar
  const SkRect b = bounds();
  c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(x.th.tipEdge));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(1, 1), q, q), fillP(x.th.panel2));
  const float zero = kTop + (1 - faderPos(1)) * kFaderH;
  const SkFont name = x.text.inter(400, 9.5f), val = x.text.inter(600, 9.5f);
  for (int i = 0; i < fCount; ++i) {
    const int t = fS->faderTrack(i);
    if (t < 0) continue;
    const song::Track& k = S->tracks[(size_t)t];
    const SkPoint at = cap(i);
    fDrawn[i] = at.y();
    const float mx = at.x();
    c->drawRect(SkRect::MakeXYWH(mx - 4, kTop, 8, kFaderH), fillP(x.th.well));
    if (fLv[i] > 0) c->drawRect(SkRect::MakeXYWH(mx - 4, kTop + kFaderH - fLv[i], 8, (float)fLv[i]), fillP(x.th.trackCol(k.color)));
    c->drawRect(SkRect::MakeXYWH(mx - 15, std::round(zero) - 0.5f, 5, 1), fillP(x.th.mut));  // 0 dB
    const bool hot = fHeld >= 0 ? fHeld == i : fHot == i;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(mx - 11, at.y() - 3.5f, 22, 7), ctlCorner(2), ctlCorner(2)), fillP(x.th.panel2));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(mx - 10, at.y() - 2.5f, 20, 5), ctlCorner(1.5f), ctlCorner(1.5f)), fillP(hot ? x.th.accent : x.th.ink));
    const std::string n = cutTo(name, k.name, kCol - 3), v = volText(gain(i));
    utf8::draw(c, n, mx - utf8::width(name, n) / 2, kTop + kFaderH + 14, name, fillP(x.th.lab));
    utf8::draw(c, v, mx - utf8::width(val, v) / 2, kTop + kFaderH + 27, val, fillP(x.th.ink));
  }
}

}  // namespace fn::ui
