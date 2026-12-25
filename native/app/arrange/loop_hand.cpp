// See loop_hand.h.
#include "arrange/loop_hand.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

LoopSpan loopSpan(const ArrangeScreen* A, double beat0, double ppb) {
  LoopSpan L;
  L.has = A->loopNow(L.on, L.a, L.b) && L.b > L.a;
  L.on = L.on && L.has;
  if (L.has) { L.x1 = float((L.a - beat0) * ppb); L.x2 = float((L.b - beat0) * ppb); }
  return L;
}

void drawLoopHatch(SkCanvas* c, float left, float right, float top, float height, double beat0, double ppb) {
  if (right <= left) return;
  double st = 1;
  while (st * ppb > 20 && st > 1 / 16.0) st /= 2;
  while (st * ppb < 10) st *= 2;
  st *= 1.24;  // each stripe 0.62 of the step
  const float hw = float(st * ppb) / 4;
  c->save();
  c->clipRect(SkRect::MakeLTRB(left, top, right, top + height));
  SkPath path;
  const double last = beat0 + (right + height) / ppb;
  int n = 0;
  for (double g = std::floor((beat0 + left / ppb) / st) * st; g <= last && n < 4000; g += st, ++n) {
    const float gx = float((g - beat0) * ppb);
    path.moveTo(gx - hw, top);
    path.lineTo(gx + hw, top);
    path.lineTo(gx + hw - height, top + height);
    path.lineTo(gx - hw - height, top + height);
    path.close();
  }
  SkPaint p = fillP(pageC(SkColorSetARGB(12, 255, 255, 255)));
  p.setAntiAlias(true);
  c->drawPath(path, p);
  c->restore();
}

void drawLoopBand(SkCanvas* c, const Theme& th, const SkRect& band, bool on, int hot) {
  const float r = std::min(markCorner(3), band.width() / 2);
  SkPaint p = fillP(on ? ArrRuler::kLoop : th.flat ? withAlpha(th.ink, 0.16f) : pageC(SkColorSetARGB(110, 150, 153, 162)));
  p.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(band, r, r), p);
  if (on && !th.flat && band.width() > 2 * r) c->drawRect(SkRect::MakeLTRB(band.left() + r, band.top(), band.right() - r, band.top() + 1), fillP(ArrRuler::kLoopHi));
  if (!hot || band.width() < 12) return;  // the ends show that they can be dragged only under the mouse
  const float ex = hot == 1 ? band.left() + 3 : band.right() - 6;
  for (int q = 0; q < 2; ++q)
    c->drawRect(SkRect::MakeXYWH(ex + q * 2, band.top() + 3.5f, 1, band.height() - 7), fillP(on ? withAlpha(ArrRuler::kLoopInk, 0.7f) : withAlpha(SK_ColorWHITE, 0.6f)));
}

int LoopHand::edgeAt(const LoopSpan& L, float x) {
  if (!L.has) return 0;
  if (std::fabs(x - L.x1) <= kReach) return 1;
  return std::fabs(x - L.x2) <= kReach ? 2 : 0;
}

void LoopHand::down(const LoopSpan& L, float x, double beat, bool row, bool edges) {
  x0 = x;
  beat0 = beat;
  moved = false;
  fOn = L.on; fA = L.a; fB = L.b;
  const int e = edges ? edgeAt(L, x) : 0;
  d = e == 1 ? D::EdgeA : e == 2 ? D::EdgeB : row && inBand(L, x) ? D::Band : D::Pending;
}

void LoopHand::newLoop(ArrangeScreen* A) {
  d = D::NewLoop;
  A->snapHold(true, false);
}

void LoopHand::drag(ArrangeScreen* A, float x, double ppb, double beat, const std::function<double(double)>& snap, double least) {
  if (d == D::None || d == D::Pending) return;
  if (d == D::NewLoop) {
    const double p = snap(beat0), q = snap(beat), lo = std::max(0.0, std::min(p, q)), hi = std::max(p, q);
    if (hi - lo >= least - 1e-9) { A->setLoopNow(true, lo, hi); moved = true; }
    return;
  }
  if (!moved && std::fabs(x - x0) < 4) return;
  if (!moved) A->snapHold(true, false);  // clip edges pull, the loop does not pull at itself
  moved = true;
  const double by = (x - x0) / ppb;
  if (d == D::EdgeA) A->setLoopNow(fOn, std::clamp(snap(fA + by), 0.0, std::max(0.0, fB - least)), fB);
  else if (d == D::EdgeB) A->setLoopNow(fOn, fA, std::max(fA + least, snap(fB + by)));
  else { const double a = std::max(0.0, snap(fA + by)); A->setLoopNow(fOn, a, a + (fB - fA)); }
}

LoopHand::D LoopHand::up(ArrangeScreen* A) {
  const D was = d;
  d = D::None;
  if (was == D::None || was == D::Pending) return was;
  A->snapHold(false);
  if (!moved && was == D::Band) { A->setLoopNow(!fOn, fA, fB); moved = true; }  // a click on the band: looping on / off
  if (moved) { A->loopDone(); return was; }
  return D::Pending;  // an end pressed and let go: a click
}

void LoopHand::off(ArrangeScreen* A) {
  bool on = false;
  double a = 0, b = 0;
  A->loopNow(on, a, b);
  if (on) A->setLoopNow(false, a, b); else A->setLoopNow(false, 0, 0);
  A->loopDone();
}

}  // namespace fn::ui
