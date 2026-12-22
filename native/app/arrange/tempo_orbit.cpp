// Fortuan Native: the tempo orbit (see tempo_orbit.h). Sizes, colours and texts are the web app's.
#include "arrange/tempo_orbit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kR = 40, kIn = kR * .42f, kTurn = 6.2831853f;
constexpr double kInBeats = 16, kOutBeats = 64;  // once round: 4 and 16 bars
SkColor blue(float a) { return SkColorSetARGB((U8CPU)(a * 255), 110, 160, 255); }
}  // namespace

TempoOrbit::TempoOrbit() {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(kW);
  height(kH);
  outset = 0;
  tip = "Tempo orbit: the inner body goes round once per 4 bars, the outer once per 16. Drag to move it, right-click for more.";
  setHidden(true);
}

void TempoOrbit::show(bool on) {
  setHidden(!on);
  if (!on) return;
  if (ask) ask();
  animate();
}

void TempoOrbit::setCorner(const std::string& c) {
  fCorner = c == "tl" || c == "bl" || c == "br" ? c : "tr";
  animate();
}

SkPoint TempoOrbit::home() const {
  View* a = area ? area() : nullptr;
  if (!a || !parent()) return {frame().left(), frame().top()};
  const SkRect r = a->winRect(), p = parent()->winRect();
  const float x = fCorner[1] == 'l' ? r.left() + 10 : r.right() - 10 - kW, y = fCorner[0] == 't' ? r.top() + 10 : r.bottom() - 10 - kH;
  return {std::round(x - p.left()), std::round(std::max(r.top(), y) - p.top())};
}

void TempoOrbit::moveTo(SkPoint p) {
  invalidate();
  YGNodeStyleSetPosition(node(), YGEdgeLeft, p.x());
  YGNodeStyleSetPosition(node(), YGEdgeTop, p.y());
  relayout();
}

bool TempoOrbit::tick(double) {
  if (fDrag == Dragged || hidden()) return false;
  const SkPoint h = home();
  if (h.x() != frame().left() || h.y() != frame().top()) moveTo(h);
  return false;
}

static std::string label(double beat, const song::Song* S) {
  char t[64], bpm[24];
  std::snprintf(bpm, sizeof bpm, "%.1f", S ? S->tempo.bpmAt(beat) : 120.0);
  std::string b = bpm;
  if (b.size() > 2 && b.substr(b.size() - 2) == ".0") b.resize(b.size() - 2);
  int bar = (int)(beat / 4), in = (int)std::fmod(beat, 4);
  if (S && !S->sigs.flat()) {
    const song::SigMap::Pos p = S->sigs.pos(beat);
    bar = p.bar;
    in = int(p.in * p.sig->d / 4);
  }
  std::snprintf(t, sizeof t, "BAR %d.%d  %s BPM", bar + 1, in + 1, b.c_str());
  return t;
}

void TempoOrbit::beat(double b, const song::Song* S) {
  fBeat = std::max(0.0, b);
  std::string t = hidden() ? fText : label(fBeat, S);
  const bool moved = std::fabs(fBeat - fDrawn) * kTurn * std::max(kIn / kInBeats, kR / kOutBeats) >= 0.5;
  if (hidden()) return;
  if (moved || t != fText) invalidate();
  fText = std::move(t);
}

void TempoOrbit::paint(SkCanvas* c, const Ctx& x) {
  const SkPoint h = home();
  if (fDrag != Dragged && (h.x() != frame().left() || h.y() != frame().top())) animate();  // the arrangement changed its size
  ++frames;
  fDrawn = fBeat;
  const float cx = kW / 2, cy = kR + 10;
  auto stroke = [](SkColor col, float w = 1) { SkPaint p = lineP(col, w); p.setAntiAlias(true); return p; };
  // the dashed cross
  SkPathBuilder cross;
  for (float d = -kR * 1.5f; d < kR * 1.5f; d += 7) {
    const float e = std::min(d + 3, kR * 1.5f);
    cross.moveTo(cx + d, cy).lineTo(cx + e, cy);
    if (cy + d > 0) cross.moveTo(cx, cy + d).lineTo(cx, cy + e);
  }
  c->drawPath(cross.detach(), stroke(SkColorSetARGB(64, 255, 182, 39)));
  // the ring of 72 marks
  SkPathBuilder ticks;
  for (int i = 0; i < 72; ++i) {
    const float a = i / 72.f * kTurn, r0 = kR * 1.16f, r1 = r0 + (i % 6 ? 2.5f : 6);
    ticks.moveTo(cx + std::cos(a) * r0, cy + std::sin(a) * r0).lineTo(cx + std::cos(a) * r1, cy + std::sin(a) * r1);
  }
  c->drawPath(ticks.detach(), stroke(blue(.4f)));
  // the two paths, each with its body and a short tail
  const std::pair<float, double> bodies[2] = {{kIn, kInBeats}, {kR, kOutBeats}};
  for (auto& [r, beats] : bodies) {
    c->drawCircle(cx, cy, r, stroke(blue(.38f)));
    const float a = float(std::fmod(fBeat / beats, 1.0)) * kTurn - kTurn / 4;
    c->drawArc(SkRect::MakeLTRB(cx - r, cy - r, cx + r, cy + r), (a - .6f) * 360 / kTurn, .6f * 360 / kTurn, false, stroke(SkColorSetARGB(204, 76, 201, 240), 1.4f));
    c->drawCircle(cx + std::cos(a) * r, cy + std::sin(a) * r, 2, fillP(0xffffc43c));
  }
  c->drawCircle(cx, cy, 2.4f, fillP(SkColorSetARGB(230, 255, 196, 60)));
  // the bar and the tempo
  const std::string& t = fText;
  const float w = textW(x, t, 9, true);
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - w / 2 - 7, kH - 18, w + 14, 17), 8, 8), fillP(SkColorSetARGB(199, 5, 7, 13)));
  textAt(c, x, t, cx - w / 2, kH - 6, 9, 0xffcfd8ea, true);
}

bool TempoOrbit::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1) {
    if (e.kind != PointerEvent::Up) return e.kind == PointerEvent::Down;
    std::vector<MenuItem> o(1);
    o[0].label = "Tempo orbit";
    o[0].disabled = true;
    const std::pair<const char*, const char*> places[] = {{"tl", "Top left"}, {"tr", "Top right"}, {"bl", "Bottom left"}, {"br", "Bottom right"}};
    for (auto& [k, l] : places) {
      MenuItem m;
      m.label = l;
      m.check = true;
      m.checked = fCorner == k;
      m.run = [this, k = std::string(k)] { setCorner(k); if (onCorner) onCorner(k); };
      o.push_back(std::move(m));
    }
    MenuItem line, hide;
    line.label = "-";
    hide.label = "Hide the tempo orbit";
    hide.run = [this] { if (onHide) onHide(); };
    o.push_back(std::move(line));
    o.push_back(std::move(hide));
    const SkRect r = winRect();
    openMenu(*window(), std::move(o), {r.left() + p.x(), r.top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) { fDrag = Pressed; fGrab = p; return true; }
  if (e.kind == PointerEvent::Move && fDrag != Rest) {
    if (fDrag == Pressed && std::fabs(p.x() - fGrab.x()) + std::fabs(p.y() - fGrab.y()) > 3) fDrag = Dragged;
    if (fDrag == Dragged) moveTo({frame().left() + p.x() - fGrab.x(), frame().top() + p.y() - fGrab.y()});
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag != Rest) {  // it lands on the nearest corner
    const bool moved = fDrag == Dragged;
    fDrag = Rest;
    View* a = area ? area() : nullptr;
    if (!moved || !a) return true;
    const SkRect r = winRect(), b = a->winRect();
    setCorner(std::string(r.centerY() < b.centerY() ? "t" : "b") + (r.centerX() < b.centerX() ? "l" : "r"));
    if (onCorner) onCorner(fCorner);
    return true;
  }
  return false;
}

}  // namespace fn::ui
