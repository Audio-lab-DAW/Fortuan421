// Fortuan Native: two gestures on automation lanes (LaneHand, arrange/lane_hand.h):
//   - the piece of a curve inside a time range on one lane, for the handles around it (arrange/range_box.h)
//   - the random range of a dot (Cmd+Option-drag, song/auto_random.h): a bar from its lowest to its highest value
// Nothing here runs by itself: the lane redraws while something is held, and once a pass when random dots pick again.
#include "arrange/lane_box.h"

#include <algorithm>
#include <cmath>

#include "arrange/auto_shapes.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "include/core/SkRRect.h"
#include "song/auto_random.h"
#include "song/range_shape.h"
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

std::vector<Pt> boxPiece(const std::vector<Pt>& p, double a, double z) {
  if (p.empty()) return {};
  std::vector<Pt> r = pieceOf(p, a, z);
  for (Pt& q : r) q.b -= a;
  return r;
}

std::vector<Pt> boxLay(const std::vector<Pt>& p, std::vector<Pt> in, double a, double z, double a1, double z1, double from, double to) {
  if (p.empty() || in.empty()) return p;
  for (Pt& q : in) q.b += a1;
  std::vector<Pt> r = before(p, std::min(a, a1), from);
  // two dots in one place are one: the later one knows the line that goes on from there
  auto join = [&](Pt q) {
    if (!r.empty() && std::fabs(r.back().b - q.b) < kEps && std::fabs(r.back().v - q.v) < 1e-9 && std::fabs(r.back().r - q.r) < 1e-9) r.pop_back();
    r.push_back(std::move(q));
  };
  if (a1 > a + kEps) join(dotOf(a, in.front().v));
  const double end = in.back().v;
  for (Pt& q : in) join(std::move(q));
  if (z1 < z - kEps) join(dotOf(z, end));
  for (Pt& q : after(p, std::max(z, z1), to)) join(std::move(q));
  return r;
}

// ================================================================================================ the piece on screen

namespace {
constexpr float kRoom = 7;  // the box stands this far off the curve, so its corners do not cover the dots
}

// the line the box is around: a range on one automation lane, over a curve
bool LaneHand::boxAt(Line& l, Place& P, double& a, double& z) const {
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
  a = std::max(R.a - o, lo);
  z = std::min(R.b - o, hi);
  return z - a > 1e-3;
}

bool LaneHand::boxSpan(SkRect& r, float& unit, double& lo, double& hi) const {
  Line l;
  Place P;
  double a, z;
  if (!boxAt(l, P, a, z)) return false;
  lo = 1;
  hi = 0;
  for (const Pt& q : pieceOf(*points(l), a, z)) { lo = std::min(lo, q.v); hi = std::max(hi, q.v); }
  const double o = origin(l);
  const float t = P.top + inset(P.param) + 1.5f, b = P.top + P.h - 1.5f;
  r = SkRect::MakeLTRB(xOf(o + a), std::clamp(yOf(hi, P.top, P.h, P.param) - kRoom, t, b), xOf(o + z), std::clamp(yOf(lo, P.top, P.h, P.param) + kRoom, t, b));
  // a flat piece gets a box as well that has room for the dot in the middle
  if (const float want = std::min(40.f, b - t); r.height() < want) {
    r.fTop = std::clamp(r.centerY() - want / 2, t, b - want);
    r.fBottom = r.fTop + want;
  }
  unit = std::max(1.f, P.h - inset(P.param) - 8);
  return true;
}

SkRect LaneHand::boxRect() const {
  SkRect r;
  float unit;
  double lo, hi;
  return boxSpan(r, unit, lo, hi) ? r : SkRect::MakeEmpty();
}

// ---- a marquee on a clip envelope: the envelope is written here, the change comes from the handles
bool LaneHand::envLane() const {
  Line l;
  Place P;
  double a, z;
  return boxAt(l, P, a, z) && !l.param();
}

bool LaneHand::envOpen() {
  Place P;
  if (!envLane() || !boxAt(fLine, P, fEnvA, fEnvZ)) return false;
  fPT = fLine.track;
  fPK = fLine.key;
  fPts0 = *points(fLine);
  fOrg = origin(fLine);
  if (any()) clearSelection();
  return true;
}

void LaneHand::envRoom(double& lo, double& hi) const {
  range(fLine, lo, hi);
  lo += fOrg;
  hi += fOrg;
}

void LaneHand::envSpan(double& lo, double& hi) const {
  lo = 1;
  hi = 0;
  for (const Pt& q : pieceOf(fPts0, fEnvA, fEnvZ)) { lo = std::min(lo, q.v); hi = std::max(hi, q.v); }
}

void LaneHand::envPut(const song::RangeShape& s) {
  double lo, hi, from, to;
  envSpan(lo, hi);
  range(fLine, from, to);
  const double a1 = std::max(from, s.a1 - fOrg), z1 = std::min(to, s.b1 - fOrg);
  song::RangeShape q = s;
  q.a = fEnvA; q.b = fEnvZ; q.a1 = a1; q.b1 = z1;
  put(fLine, q.still() ? fPts0 : boxLay(fPts0, song::shapePts(boxPiece(fPts0, fEnvA, fEnvZ), q, lo, hi), fEnvA, fEnvZ, a1, z1, from, to));
}

void LaneHand::envDone(const char* label, bool keep) {
  if (keep) commit(fLine, label);
  else put(fLine, fPts0);
  touch(fPT, fPK);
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

// what the hand does now, beside the pointer (the random range)
void LaneHand::drawTip(SkCanvas* c, const Ctx& x) {
  if (fG != G::Random || fTip.empty()) return;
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
