// Fortuan Native: two gestures on automation lanes (LaneHand, arrange/lane_hand.h):
//   - the box around the piece of a curve inside a time range on one lane (lane_box.h)
//   - the random range of a dot (Cmd+Option-drag, song/auto_random.h): a bar from its lowest to its highest value
// Nothing here runs by itself: the lane redraws while something is held, and once a pass when random dots pick again.
#include "arrange/lane_box.h"

#include <algorithm>
#include <cmath>

#include "arrange/auto_shapes.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "song/auto_random.h"
#include "song/shape.h"

namespace fn::ui {
using song::Pt;

// ================================================================================================ the sum

namespace {
constexpr double kEps = 1e-6;
Pt dotOf(double b, double v) { Pt q; q.b = b; q.v = v; return q; }

// the piece itself, with a dot on each end. Two dots on one beat are a jump: only the side of it that lies in the piece counts
std::vector<Pt> pieceOf(const std::vector<Pt>& p, double a, double z) {
  std::vector<Pt> r = autoSlice(p, a, z);
  while (r.size() > 2 && r[1].b <= a + kEps) r.erase(r.begin());
  while (r.size() > 2 && r[r.size() - 2].b >= z - kEps) r.pop_back();
  if (!r.empty()) { r.back().s.clear(); r.back().c = 0; }
  return r;
}
std::vector<Pt> before(const std::vector<Pt>& p, double at, double from) {
  if (p.front().b >= at - kEps) return at <= from + kEps ? std::vector<Pt>{} : std::vector<Pt>{dotOf(at, p.front().v)};
  std::vector<Pt> r = autoSlice(p, p.front().b, at);
  if (r.size() > 2 && r[r.size() - 2].b >= at - kEps) r.pop_back();  // the far side of a jump belongs to the piece
  return r;
}
std::vector<Pt> after(const std::vector<Pt>& p, double at, double to) {
  if (p.back().b <= at + kEps) return at >= to - kEps ? std::vector<Pt>{} : std::vector<Pt>{dotOf(at, p.back().v)};
  std::vector<Pt> r = autoSlice(p, at, p.back().b);
  if (r.size() > 2 && r[1].b <= at + kEps) r.erase(r.begin());
  return r;
}
}  // namespace

bool boxOf(const std::vector<Pt>& p, double a, double z, BoxShape& s) {
  if (p.empty() || z - a < 1e-3) return false;
  const std::vector<Pt> in = pieceOf(p, a, z);
  const auto [lo, hi] = std::minmax_element(in.begin(), in.end(), [](const Pt& x, const Pt& y) { return x.v < y.v; });
  s = BoxShape();
  s.a = s.a1 = a;
  s.z = s.z1 = z;
  s.lo = s.b0 = s.b1 = lo->v;
  s.hi = s.t0 = s.t1 = hi->v;
  return true;
}

std::vector<Pt> boxApply(const std::vector<Pt>& p, const BoxShape& s, double from, double to) {
  if (p.empty() || s.still()) return p;
  std::vector<Pt> in = pieceOf(p, s.a, s.z);
  for (Pt& q : in) {
    const double u = std::clamp((q.b - s.a) / (s.z - s.a), 0.0, 1.0);
    const double T = s.t0 + (s.t1 - s.t0) * u, B = s.b0 + (s.b1 - s.b0) * u;
    const double f = s.flat() ? (s.fromTop ? 1.0 : 0.0) : (q.v - s.lo) / (s.hi - s.lo);
    q.v = std::clamp(B + f * (T - B), 0.0, 1.0);
    if (q.r > 0 && !s.flat()) q.r = std::min(1.0, q.r * std::fabs(T - B) / (s.hi - s.lo));
    q.b = s.a1 + (s.z1 - s.a1) * u;
  }
  std::vector<Pt> r = before(p, std::min(s.a, s.a1), from);
  // two dots in one place are one: the later one knows the line that goes on from there
  auto join = [&](Pt q) {
    if (!r.empty() && std::fabs(r.back().b - q.b) < kEps && std::fabs(r.back().v - q.v) < 1e-9 && std::fabs(r.back().r - q.r) < 1e-9) r.pop_back();
    r.push_back(std::move(q));
  };
  if (s.a1 > s.a + kEps) join(dotOf(s.a, in.front().v));
  const double end = in.back().v;
  for (Pt& q : in) join(std::move(q));
  if (s.z1 < s.z - kEps) join(dotOf(s.z, end));
  for (Pt& q : after(p, std::max(s.z, s.z1), to)) join(std::move(q));
  return r;
}

// ================================================================================================ the box on screen

namespace {
constexpr float kRoom = 7;      // the box stands this far off the curve, so its corners do not cover the dots
constexpr float kHandle = 3.5f; // half a handle
enum { kTop = 1, kBottom = 2, kLeft = 4, kRight = 8 };
}  // namespace

// the line the box is around: a range on one automation lane, over a curve
bool LaneHand::boxAt(Line& l, Place& P, BoxShape& s) const {
  const ArrangeScreen::Range& R = fS->range;
  const size_t bar = R.top.find('|');
  if (!R.on() || R.top != R.bottom || bar == std::string::npos || bar + 1 >= R.top.size()) return false;
  P = place(R.top.substr(0, bar), R.top.substr(bar + 1));
  if (!P.L || P.h < 30) return false;
  l = lineAt(P, (R.a + R.b) / 2, false);
  const std::vector<Pt>* p = l.ok() ? points(l) : nullptr;
  if (!p || p->empty()) return false;
  double lo, hi;
  range(l, lo, hi);
  const double o = origin(l);
  return boxOf(*p, std::max(R.a - o, lo), std::min(R.b - o, hi), s);
}

void LaneHand::boxCorners(const Line& l, const Place& P, const BoxShape& s, SkPoint q[4]) const {
  const double o = origin(l);
  const float x0 = xOf(o + s.a1), x1 = xOf(o + s.z1), t = P.top + inset(P.param) + 1.5f, b = P.top + P.h - 1.5f;
  auto y = [&](double v, float d) { return std::clamp(yOf(v, P.top, P.h, P.param) + d, t, b); };
  const float up = s.t0 + s.t1 >= s.b0 + s.b1 ? kRoom : -kRoom;  // pulled through itself: the top is below
  q[0] = {x0, y(s.t0, -up)};
  q[1] = {x1, y(s.t1, -up)};
  q[2] = {x1, y(s.b1, up)};
  q[3] = {x0, y(s.b0, up)};
}

int LaneHand::boxPart(SkPoint p) const {
  Line l;
  Place P;
  BoxShape s;
  if (fG != G::None || !boxAt(l, P, s)) return 0;
  SkPoint q[4];
  boxCorners(l, P, s, q);
  const SkRect r = SkRect::MakeLTRB(q[0].x(), q[0].y(), q[1].x(), q[2].y());
  if (r.width() < 24 || !r.makeOutset(6, 5).contains(p.x(), p.y())) return 0;
  auto on = [&](float x, float y) { return std::fabs(p.x() - x) <= 6 && std::fabs(p.y() - y) <= 5; };
  if (on(r.left(), r.top())) return kTop | kLeft;
  if (on(r.right(), r.top())) return kTop | kRight;
  if (on(r.left(), r.bottom())) return kBottom | kLeft;
  if (on(r.right(), r.bottom())) return kBottom | kRight;
  if (on(r.left(), r.centerY())) return kLeft;
  if (on(r.right(), r.centerY())) return kRight;
  if (p.x() > r.left() + 6 && p.x() < r.right() - 6) {
    if (std::fabs(p.y() - r.top()) <= 4) return kTop;
    if (std::fabs(p.y() - r.bottom()) <= 4) return kBottom;
  }
  return 0;
}

SkRect LaneHand::boxRect() const {
  Line l;
  Place P;
  BoxShape s;
  if (!boxAt(l, P, s)) return SkRect::MakeEmpty();
  SkPoint q[4];
  boxCorners(l, P, s, q);
  return SkRect::MakeLTRB(q[0].x(), q[0].y(), q[1].x(), q[2].y());
}

bool LaneHand::boxPress(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  const int part = boxPart(p);
  if (!part) return false;
  Place P;
  boxAt(fLine, P, fShape);
  fPT = fLine.track;
  fPK = fLine.key;
  fPts0 = *points(fLine);
  fOrg = origin(fLine);
  fP0 = fPN = fBoxP = p;
  fMoved = false;
  fBoxPart = part;
  fShape.fromTop = part & kTop;
  if (any()) clearSelection();
  fG = G::Shape;
  touch(fPT, fPK);
  return true;
}

void LaneHand::boxDrag(const PointerEvent& e, SkPoint p) {
  const Place P = place(fPT, fPK);
  if (!P.L) return;
  BoxShape& s = fShape;
  const bool both = e.mods & kAlt, fine = e.mods & kShift;
  double lo, hi;
  range(fLine, lo, hi);
  char t[32];
  if (fBoxPart == kLeft || fBoxPart == kRight) {  // a side: time, on the grid (Shift: off it)
    const double least = 1 / 16.0, at = fS->snapBeat(beatAt(p.x()), fine) - fOrg;
    const double d = fBoxPart == kLeft ? s.a - at : at - s.z;  // how much longer on this side
    s.a1 = s.a;
    s.z1 = s.z;
    if (fBoxPart == kLeft || both) s.a1 = std::max(lo, s.a - d);
    if (fBoxPart == kRight || both) s.z1 = std::min(hi, s.z + d);
    if (both && s.z1 - s.a1 < least) { const double m = (s.a + s.z) / 2; s.a1 = m - least / 2; s.z1 = m + least / 2; }
    else if (fBoxPart == kLeft) s.a1 = std::min(s.a1, s.z1 - least);
    else s.z1 = std::max(s.z1, s.a1 + least);
    std::snprintf(t, sizeof t, "%d%%", (int)std::lround(100 * (s.z1 - s.a1) / (s.z - s.a)));
    ArrangeScreen::Range r = fS->range;
    r.a = fOrg + s.a1;
    r.b = fOrg + s.z1;
    fS->setRange(r, true);
  } else {  // up and down (Shift: ten times finer)
    const float span = std::max(1.f, P.h - inset(P.param) - 8);
    const double d = (fBoxP.y() - p.y()) / span * (fine ? 0.1 : 1);
    double &l = fBoxPart & kTop ? s.t0 : s.b0, &r = fBoxPart & kTop ? s.t1 : s.b1;    // the side that is held
    double &ol = fBoxPart & kTop ? s.b0 : s.t0, &o2 = fBoxPart & kTop ? s.b1 : s.t1;  // and the one across
    auto add = [](double& v, double by) { v = std::clamp(v + by, 0.0, 1.0); };
    if (fBoxPart & kLeft) { add(l, d); if (both) add(r, -d); }
    else if (fBoxPart & kRight) { add(r, d); if (both) add(l, -d); }
    else { add(l, d); add(r, d); if (both) { add(ol, -d); add(o2, -d); } }
    const double was = fBoxPart & kTop ? s.hi : s.lo;
    if (!(fBoxPart & (kLeft | kRight)) && !s.flat()) std::snprintf(t, sizeof t, "\xC3\x97%.2f", (s.t0 - s.b0) / (s.hi - s.lo));
    else std::snprintf(t, sizeof t, "%+d%%", (int)std::lround(((fBoxPart & kLeft ? l : r) - was) * 100));
  }
  fBoxP = p;
  fTip = t;
  put(fLine, boxApply(fPts0, s, lo, hi));
}

void LaneHand::boxDrop() {
  const bool side = fBoxPart == kLeft || fBoxPart == kRight, corner = !side && (fBoxPart & (kLeft | kRight));
  fBoxPart = 0;
  if (fMoved && !fShape.still()) commit(fLine, side ? "Stretch automation" : corner ? "Tilt automation" : "Scale automation");
  else put(fLine, fPts0);
  touch(fPT, fPK);
}

bool LaneHand::boxDo(const std::string& op) {
  Line l;
  Place P;
  BoxShape s;
  auto say = [&](const char* t) { if (fT->window()) fT->window()->notify(t, 2); return false; };
  if (fG != G::None) return false;
  if (!boxAt(l, P, s)) return say("Select a time range on one automation lane first: right-drag in the lane with Shift held.");
  double lo, hi;
  range(l, lo, hi);
  const double h = s.hi - s.lo;
  const char* label = "Scale automation";
  if (op == "stronger" || op == "weaker") {
    if (s.flat()) return say("This piece is flat: there is nothing to make stronger or weaker.");
    const double d = h * (op == "stronger" ? 0.1 : -0.1);
    s.t0 = s.t1 = std::min(1.0, s.hi + d);
    s.b0 = s.b1 = std::max(0.0, s.lo - d);
  } else if (op == "tiltUp" || op == "tiltDown") {  // the right end goes up or down, the left one the other way
    const double d = op == "tiltUp" ? 0.05 : -0.05;
    auto v = [](double x) { return std::clamp(x, 0.0, 1.0); };
    s.t0 = v(s.hi - d); s.b0 = v(s.lo - d);
    s.t1 = v(s.hi + d); s.b1 = v(s.lo + d);
    label = "Tilt automation";
  } else if (op == "longer" || op == "shorter") {
    s.z1 = std::min(hi, s.a + std::max(1 / 16.0, (s.z - s.a) * (op == "longer" ? 2 : 0.5)));
    label = "Stretch automation";
  } else return false;
  if (s.still()) return false;
  if (any()) clearSelection();
  put(l, boxApply(*points(l), s, lo, hi));
  commit(l, label);
  if (s.z1 != s.z) { ArrangeScreen::Range r = fS->range; r.a = origin(l) + s.a1; r.b = origin(l) + s.z1; fS->setRange(r, true); }
  return true;
}

bool LaneHand::boxSelected() {
  const std::vector<int> d = dots();
  const std::vector<Pt>* p = d.empty() ? nullptr : points(fSelLine);
  if (!p || (*p)[(size_t)d.back()].b - (*p)[(size_t)d.front()].b < 1e-3) {
    if (fT->window()) fT->window()->notify("Select two or more automation dots first: Shift-click them.", 2);
    return false;
  }
  const double o = origin(fSelLine);
  const std::string row = fSelLine.track + "|" + fSelLine.key;
  const ArrangeScreen::Range r{o + (*p)[(size_t)d.front()].b, o + (*p)[(size_t)d.back()].b, row, row};
  clearSelection();
  fS->dropClipSelection();
  fS->setRange(r);
  return true;
}

void LaneHand::drawBox(SkCanvas* c, const Ctx& x) {
  Line l;
  Place P;
  BoxShape s;
  if (fG == G::Shape) { l = fLine; P = place(fPT, fPK); s = fShape; if (!P.L) return; }
  else if (!boxAt(l, P, s)) return;
  SkPoint q[4];
  boxCorners(l, P, s, q);
  if (q[1].x() - q[0].x() < 24) return;
  const SkColor col = x.th.accent, in = x.th.flat ? x.th.well : x.th.chrome;
  SkPaint line = lineP(col, 1.2f);
  line.setAntiAlias(true);
  c->drawPath(SkPath::Polygon({q, 4}, true), line);
  auto knob = [&](float px, float py, bool held) {
    const SkRect r = SkRect::MakeLTRB(px - kHandle, py - kHandle, px + kHandle, py + kHandle);
    c->drawRect(r, fillP(held ? col : in));
    c->drawRect(r, line);
  };
  const int h = fG == G::Shape ? fBoxPart : 0;
  knob(q[0].x(), q[0].y(), h == (kTop | kLeft));
  knob(q[1].x(), q[1].y(), h == (kTop | kRight));
  knob(q[2].x(), q[2].y(), h == (kBottom | kRight));
  knob(q[3].x(), q[3].y(), h == (kBottom | kLeft));
  knob((q[0].x() + q[1].x()) / 2, (q[0].y() + q[1].y()) / 2, h == kTop);
  knob((q[2].x() + q[3].x()) / 2, (q[2].y() + q[3].y()) / 2, h == kBottom);
  knob(q[0].x(), (q[0].y() + q[3].y()) / 2, h == kLeft);
  knob(q[1].x(), (q[1].y() + q[2].y()) / 2, h == kRight);
}

// what the hand does now, beside the pointer (box and random range)
void LaneHand::drawTip(SkCanvas* c, const Ctx& x) {
  if ((fG != G::Shape && fG != G::Random) || fTip.empty()) return;
  const Place P = place(fPT, fPK);
  if (!P.L) return;
  const float w = textW(x, fTip, 10) + 8, px = fPN.x() + 12 + w < fT->area().right() ? fPN.x() + 12 : fPN.x() - 12 - w;
  const float py = std::clamp(fPN.y() - 7, P.top + 1, std::max(P.top + 1, P.top + P.h - 15));
  c->drawRect(SkRect::MakeXYWH(px, py, w, 14), fillP(x.th.flat ? x.th.tip : 0xeb0e0f14));  // colour: the trim handle's tip
  textAt(c, x, fTip, px + 4, py + 10.5f, 10, x.th.flat ? x.th.tipInk : 0xffffffff);
}

// ================================================================================================ the random range of a dot

void LaneHand::randomPress(int dot) {
  std::vector<int> d = fLine == fSelLine ? dots() : std::vector<int>{};
  if (std::find(d.begin(), d.end(), dot) == d.end()) { fEnv.clear(); select(fLine, {dot}); d = {dot}; }
  fTrIdx = d;
  fIdx = dot;
  fG = G::Random;
  fS->dropClipSelection();
}

void LaneHand::randomDrag(SkPoint p) {
  const Place P = place(fPT, fPK);
  if (!P.L || fIdx < 0 || fIdx >= (int)fPts0.size()) return;
  const double by = (fP0.y() - p.y()) / std::max(1.f, P.h - inset(P.param) - 8);
  std::vector<Pt> q = fPts0;
  for (int i : fTrIdx) {
    double r = std::clamp(q[(size_t)i].r + by, 0.0, 1.0);
    q[(size_t)i].r = r < 0.01 ? 0 : r;
  }
  char t[32];
  const double r = q[(size_t)fIdx].r;
  if (r > 0) std::snprintf(t, sizeof t, "\xC2\xB1%d%%", (int)std::lround(r * 100)); else std::snprintf(t, sizeof t, "not random");
  fTip = t;
  put(fLine, std::move(q));
}

bool LaneHand::randomDots(double r) {
  const std::vector<int> d = dots();
  if (d.empty()) {
    if (fT->window()) fT->window()->notify("Select one or more automation dots first: click them, Shift adds.", 2);
    return false;
  }
  Line l = fSelLine;
  std::vector<Pt> q = *points(l);
  for (int i : d) q[(size_t)i].r = std::clamp(r, 0.0, 1.0);
  put(l, std::move(q));
  commit(l, r > 0 ? "Random range" : "Random range off");
  select(l, d);
  return true;
}

std::vector<MenuItem> LaneHand::randomItems() {
  double now = -1;
  if (const std::vector<int> d = dots(); !d.empty()) now = (*points(fSelLine))[(size_t)d[0]].r;
  std::vector<MenuItem> r;
  for (int pc : {0, 5, 10, 25, 50, 100}) {
    MenuItem m;
    m.label = pc ? "\xC2\xB1" + std::to_string(pc) + " %" : "Off";
    m.check = true;
    m.checked = std::fabs(now - pc / 100.0) < 0.005;
    m.run = [this, pc] { randomDots(pc / 100.0); };
    r.push_back(std::move(m));
  }
  return r;
}

std::vector<Pt> LaneHand::shown(const std::vector<Pt>& p, const std::string& key) const {
  const uint32_t pass = fS->song()->pass;
  return pass && key.rfind("p:", 0) == 0 ? song::pickedPts(p, pass, song::rndSalt(key.substr(2))) : p;
}

void LaneHand::randomBars(SkCanvas* c, const std::vector<Pt>& p, double o, double a, double b, SkColor col, float y, float h, bool param) const {
  if (dotA() < 0.15f) return;
  auto it = std::lower_bound(p.begin(), p.end(), a - o - 1e-9, [](const Pt& q, double z) { return q.b < z; });
  for (; it != p.end() && o + it->b <= b + 1e-9; ++it) {
    if (!(it->r > 0) || it->edge) continue;
    const float x = xOf(o + it->b), y0 = yOf(song::rndHigh(*it), y, h, param), y1 = yOf(song::rndLow(*it), y, h, param);
    const SkRRect r = SkRRect::MakeRectXY(SkRect::MakeLTRB(x - 6, y0 - 1, x + 6, y1 + 1), ctlCorner(3), ctlCorner(3));
    c->drawRRect(r, fillP(withAlpha(col, 0.28f)));
    SkPaint edge = lineP(withAlpha(col, 0.8f));
    edge.setAntiAlias(true);
    c->drawRRect(r, edge);
  }
}

}  // namespace fn::ui
