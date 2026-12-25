// Fortuan Native: the Vector Map modulator's picture and outputs (vector_map.h).
#include "devices/vector_map.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::dev {
using namespace fn::ui;
using al::vmap::Dot;
using fm::Value;

namespace {
constexpr int kNS = al::vmap::NS, kTrail = 13;
constexpr double kTrailDt = .025;
constexpr SkColor kTeal = 0xff3ee0c0;
double clip1(double v) { return std::clamp(v, -1.0, 1.0); }

// the particles with their trails. pos(q, k): particle k, q moments ago
template <class Pos>
void dots(SkCanvas* c, const SkRect& sq, const al::vmap::Par& P, int trail, float size, const std::vector<bool>& used, float alpha, Pos pos) {
  SkPaint line, fill;
  line.setAntiAlias(true);
  line.setStyle(SkPaint::kStroke_Style);
  line.setBlendMode(SkBlendMode::kPlus);
  fill.setAntiAlias(true);
  auto X = [&](const Dot& d) { return SkPoint{sq.left() + (float)(clip1(d.x * P.sc) + 1) * .5f * sq.width(), sq.bottom() - (float)(clip1(d.y * P.sc) + 1) * .5f * sq.height()}; };
  for (int k = 0; k < P.n; ++k) {
    const float al = alpha * (used.empty() || used[(size_t)k] ? .9f : .45f), rad = 2.8f * size;
    const SkColor col = particleColor(k);
    const SkPoint a = X(pos(0, k));
    SkPoint p = a;
    for (int q = 1; q <= trail; ++q) {
      const SkPoint n = X(pos(q, k));
      if (std::abs(n.x() - p.x()) + std::abs(n.y() - p.y()) > sq.width() * .3f) break;
      line.setColor(withAlpha(col, al * (1 - q / (trail + 1.f)) * .5f));
      line.setStrokeWidth(rad * (1 - q / (trail + 3.f)));
      c->drawLine(p, n, line);
      p = n;
    }
    fill.setColor(withAlpha(col, al * .2f));
    c->drawCircle(a, rad * 2.6f, fill);
    fill.setColor(withAlpha(col, al));
    c->drawCircle(a, rad, fill);
    fill.setColor(withAlpha(SK_ColorWHITE, al * .9f));
    c->drawCircle(a, rad * .45f, fill);
  }
}
}  // namespace

SkColor particleColor(int i) {  // the web app's hsl(165 + 47 i, 85 %, 66 %)
  const SkScalar hsv[] = {(float)((165 + i * 47) % 360), 0.61f, 0.949f};
  return SkHSVToColor(hsv);
}

// ---------------------------------------------------------------- the field
VectorField::VectorField(float side) : fSide(side) {
  screen = true;
  width(20 + side + 6).height(side + 24);
  tip = "The particle field. Every numbered dot is a particle. Drag the ends of the two bars to set how far the particles may move left to right and bottom to top";
  fTrail.assign((kTrail + 1) * kNS, Dot{});
}

void VectorField::setMod(const Value& m) {
  const al::vmap::Par P = song::vmPar(m);
  const bool other = fMod.isNull() || !(P == fP);
  fMod = m;
  if (other) {
    if (fMod.isNull() || P.seed != fP.seed || !fTrack) fF = al::vmap::Field(P.seed);
    fP = P;
    fTrack = al::vmap::find(fP);
    fF.step(fP, 0);
    for (int q = 0; q <= kTrail; ++q) for (int k = 0; k < kNS; ++k) fTrail[(size_t)(q * kNS + k)] = fF.dot(k);
    if (window()) { fUntil = now() + 1.5; animate(); }  // shows what the change does
  }
  invalidate();
}

Dot VectorField::dot(int k) const {
  k = std::clamp(k, 0, fP.n - 1);
  return follows() && fTrack ? fTrack->at(fSec, k) : fF.dot(k);
}

void VectorField::setSec(double sec) {
  const double dt = fSetAt < 0 ? 0 : now() - fSetAt;
  fSetAt = now();
  if (!fTrack) fTrack = al::vmap::find(fP);  // the engine has it as soon as an output moves a knob
  if (fTrack) fSec = sec;
  else { fSec = -1; freeRun(std::clamp(dt, 0.0, .1)); }
  moved();
}

void VectorField::freeRun(double dt) {
  while (dt > 1e-4) {
    const double d = std::min(dt, 1 / 120.0);
    fF.step(fP, d);
    dt -= d;
    if ((fTrailT += d) >= kTrailDt) {
      fTrailT = 0;
      std::copy_backward(fTrail.begin(), fTrail.end() - kNS, fTrail.end());
      for (int k = 0; k < kNS; ++k) fTrail[(size_t)k] = fF.dot(k);
    }
  }
}

void VectorField::moved(bool force) {
  if (!force && now() - fShown < 1 / 31.0 && now() >= fShown) return;
  fShown = now();
  invalidate();
  if (onMove) onMove();
}

void VectorField::hoverChanged() { if (hovered()) animate(); }

bool VectorField::tick(double t) {
  const bool plays = fSetAt >= 0 && t - fSetAt < .25;
  if (plays) { fLast = -1; return hovered() || t < fUntil; }  // setSec moves it
  if (!hovered() && t >= fUntil) { fLast = -1; return false; }
  if (fSec >= 0) {  // the song stopped: go on from where the particles are
    for (int q = 0; q <= kTrail; ++q)
      for (int k = 0; k < kNS; ++k) fTrail[(size_t)(q * kNS + k)] = fTrack && k < fP.n ? fTrack->at(std::max(0.0, fSec - q * kTrailDt), k) : Dot{};
    for (int k = 0; k < fP.n && fTrack; ++k) { const Dot d = fTrack->at(fSec, k); fF.x[k] = d.x; fF.y[k] = d.y; fF.vx[k] = d.vx; fF.vy[k] = d.vy; }
    fSec = -1;
  }
  if (fLast >= 0) freeRun(std::clamp(t - fLast, 0.0, .1));
  fLast = t;
  moved();
  return true;
}

void VectorField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(wellGround(0xff04060a));
  c->drawRRect(cornered(bounds(), 6), p);
  const SkRect sq = square();
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(withAlpha(SK_ColorWHITE, .07f));
  for (float r : {.25f, .5f, .75f, 1.f}) c->drawCircle(sq.centerX(), sq.centerY(), sq.width() * .5f * r, p);
  c->drawLine(sq.left(), sq.centerY(), sq.right(), sq.centerY(), p);
  c->drawLine(sq.centerX(), sq.top(), sq.centerX(), sq.bottom(), p);
  // the box the particles stay in
  auto X = [&](double v) { return sq.left() + (float)(clip1(v * fP.sc) + 1) * .5f * sq.width(); };
  auto Y = [&](double v) { return sq.bottom() - (float)(clip1(v * fP.sc) + 1) * .5f * sq.height(); };
  const SkRect box = SkRect::MakeLTRB(X(fP.x0), Y(fP.y1), X(fP.x1), Y(fP.y0));
  p.setStyle(SkPaint::kFill_Style);
  p.setColor(withAlpha(kTeal, .045f));
  c->drawRect(box, p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(withAlpha(kTeal, .28f));
  const SkScalar dash[] = {3, 4};
  p.setPathEffect(SkDashPathEffect::Make(dash, 0));
  c->drawRect(box, p);
  p.setPathEffect(nullptr);
  // the two range bars
  for (char bar : {'x', 'y'}) {
    double lo, hi;
    range(&lo, &hi, bar);
    const bool h = bar == 'x';
    auto pt = [&](double f) { return h ? SkPoint{sq.left() + (float)f * sq.width(), sq.bottom() + 11} : SkPoint{9, sq.bottom() - (float)f * sq.height()}; };
    p.setStrokeWidth(4);
    p.setColor(withAlpha(SK_ColorWHITE, .08f));
    c->drawLine(pt(0), pt(1), p);
    p.setColor(kTeal);
    c->drawLine(pt(lo), pt(hi), p);
    p.setStrokeWidth(1.5f);
    for (double f : {lo, hi}) {
      SkPaint k;
      k.setAntiAlias(true);
      k.setColor(flatPage(0xffeafffa));
      c->drawCircle(pt(f), 4.5f, k);
      c->drawCircle(pt(f), 4.5f, p);
    }
  }
  std::vector<bool> used;
  const size_t outs = fMod.get("routes").size();
  if (outs) {
    used.assign(kNS, false);
    for (size_t i = 0; i < outs; ++i) used[(size_t)std::min(fP.n - 1, song::vmOut(fMod, i).pt)] = true;
  }
  c->save();
  c->clipRect(sq.makeOutset(5, 3));
  const bool off = fMod.get("off").isBool() && fMod.get("off").boolean();
  dots(c, sq, fP, kTrail, 1, used, off ? .4f : 1, [&](int q, int k) {
    if (follows() && fTrack) return fTrack->at(std::max(0.0, fSec - q * kTrailDt), k);
    return q ? fTrail[(size_t)((q - 1) * kNS + k)] : fF.dot(k);
  });
  c->restore();
  for (int k = 0; k < fP.n; ++k) {
    const Dot d = dot(k);
    const bool on = used.empty() || used[(size_t)k];
    auto t = x.text.paragraph(std::to_string(k + 1), 8.5f, withAlpha(SK_ColorWHITE, on ? .85f : .4f), 20);
    t->paint(c, std::clamp(X(d.x) + 7, sq.left() + 2, sq.right() - 10), std::clamp(Y(d.y) - 6, sq.top(), sq.bottom() - 12));
  }
  const bool plays = fSetAt >= 0 && now() - fSetAt < .25;
  x.text.paragraph(off ? "Switched off" : follows() && plays ? "Follows the song" : "Runs freely", 8.5f, withAlpha(SK_ColorWHITE, .4f), sq.width())->paint(c, sq.left() + 3, sq.top() + 1);
}

void VectorField::range(double* lo, double* hi, char bar) const {
  *lo = ((bar == 'x' ? fP.x0 : fP.y0) + 1) / 2;
  *hi = ((bar == 'x' ? fP.x1 : fP.y1) + 1) / 2;
}
double VectorField::at(char bar, SkPoint p) const {
  const SkRect sq = square();
  return bar == 'x' ? (p.x() - sq.left()) / sq.width() : (sq.bottom() - p.y()) / sq.height();
}
VectorField::Hit VectorField::hit(SkPoint p) const {
  const SkRect sq = square();
  Hit h;
  if (std::abs(p.y() - (sq.bottom() + 11)) < 9 && p.x() > sq.left() - 8 && p.x() < sq.right() + 8) h.bar = 'x';
  else if (std::abs(p.x() - 9) < 9 && p.y() > sq.top() - 8 && p.y() < sq.bottom() + 8) h.bar = 'y';
  if (!h.bar) return h;
  double lo, hi;
  range(&lo, &hi, h.bar);
  const double f = at(h.bar, p), d0 = std::abs(f - lo) * fSide, d1 = std::abs(f - hi) * fSide;
  h.part = d0 < 8 && d0 <= d1 ? 0 : d1 < 8 ? 1 : f > lo && f < hi ? 2 : f < lo ? 0 : 1;
  return h;
}
Cursor VectorField::cursorAt(SkPoint p, uint32_t) const {
  const Hit h = fDrag.bar ? fDrag : hit(p);
  return !h.bar ? Cursor::None : h.part == 2 ? Cursor::Grab : h.bar == 'x' ? Cursor::SizeH : Cursor::SizeV;
}

bool VectorField::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fDrag = hit(p);
    if (!fDrag.bar) return false;
    fFrom = at(fDrag.bar, p);
    range(&fLo, &fHi, fDrag.bar);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag.bar) { fDrag = {}; return true; }
  if (e.kind != PointerEvent::Move || !fDrag.bar) return false;
  const double f = at(fDrag.bar, p);
  double lo = fLo, hi = fHi;
  if (fDrag.part == 0) lo = std::clamp(f, 0.0, hi - .04);
  else if (fDrag.part == 1) hi = std::clamp(f, lo + .04, 1.0);
  else { lo = std::clamp(fLo + f - fFrom, 0.0, 1 - (fHi - fLo)); hi = lo + (fHi - fLo); }
  double x0, x1, y0, y1;
  range(&x0, &x1, 'x');
  range(&y0, &y1, 'y');
  (fDrag.bar == 'x' ? x0 : y0) = lo;
  (fDrag.bar == 'x' ? x1 : y1) = hi;
  if (onRange) onRange(x0, x1, y0, y1);
  return true;
}

void drawVectorMini(SkCanvas* c, const SkRect& r, const Value& m, double sec, float alpha) {
  const al::vmap::Par P = song::vmPar(m);
  auto t = al::vmap::find(P);
  al::vmap::Field F(P.seed);
  if (!t) F.step(P, 0);
  c->save();
  c->clipRect(r);
  dots(c, r.makeInset(3, 3), P, t ? 6 : 0, .6f, {}, alpha, [&](int q, int k) { return t ? t->at(std::max(0.0, sec - q * kTrailDt * 2), k) : F.dot(k); });
  c->restore();
}

// ---------------------------------------------------------------- one output's depth
DepthBar::DepthBar(std::string name, float d, SkColor col) : fName(std::move(name)), fColor(col) {
  fV = (d + 1) / 2;
  defaultValue = .5f + .35f / 2;
  height(20).grow(1).shrink(1);
  cursor = Cursor::SizeH;
  tip = fName + ". Drag sideways to set how far it moves the control, double-click to flip the direction";
}

void DepthBar::setNow(double v, bool two) {
  const float n = (float)std::round(v * 100) / 100;
  if (n == fNow && two == fTwo) return;
  fNow = n;
  fTwo = two;
  invalidate(SkRect::MakeXYWH(0, bounds().height() - 4, bounds().width(), 4));
}

void DepthBar::setMoved(bool on, float lo, float hi) {
  if (on == fMoved && lo == fLo && hi == fHi) return;
  fMoved = on;
  fLo = lo;
  fHi = hi;
  invalidate();
}

void DepthBar::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(withAlpha(x.th.ink, hovered() || fDragging ? .1f : .06f));
  c->drawRRect(cornered(b, 4), p);
  const float d = fOneWay ? fV : depth(), h = b.height() - 4;
  p.setColor(withAlpha(d < 0 ? 0xffff8a8a : fColor, .28f));
  c->drawRRect(cornered(SkRect::MakeWH(std::abs(d) * b.width(), h), 4), p);
  auto v = x.text.paragraph(std::to_string((int)std::lround(d * 100)) + " %", x.th.fs1, x.th.ink, 60);
  const float w = v->getLongestLine();
  v->paint(c, b.right() - w - 5, (h - v->getHeight()) / 2);
  c->save();
  c->clipRect(SkRect::MakeWH(b.width() - w - 9, b.height()));
  auto n = x.text.paragraph(fName, x.th.fs1, x.th.lab, 1000);
  n->paint(c, 5, (h - n->getHeight()) / 2);
  c->restore();
  p.setColor(fColor);
  if (fMoved) {  // its own ring: how far something moves it, along the top
    const float w0 = std::clamp(fV + fLo, 0.f, 1.f) * b.width(), w1 = std::clamp(fV + fHi, 0.f, 1.f) * b.width();
    p.setColor(x.th.accent);
    c->drawRect(SkRect::MakeLTRB(w0, 0, std::max(w1, w0 + 2), 2), p);
    p.setColor(fColor);
  }
  if (fPlain) return;
  const float y = b.height() - 3, mid = fTwo ? b.width() / 2 : 0, to = mid + fNow * (fTwo ? b.width() / 2 : b.width());
  c->drawRect(SkRect::MakeLTRB(std::min(mid, to), y, std::max(mid, to), y + 2), p);
}

bool DepthBar::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) { onMenu({e.x, e.y}); return true; }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) { fDragging = false; if (onPress) onPress(); setValue(fPlain ? defaultValue : 1 - fV, true); if (onRelease) onRelease(); return true; }
    fDragging = true;
    fDragStart = p.x();
    fV0 = fV;
    if (onPress) onPress();
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragging) {
    setValue(fV0 + (p.x() - fDragStart) / std::max(1.f, bounds().width()) * ((e.mods & kShift) ? fine : 1.f), true);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDragging) { fDragging = false; if (onRelease) onRelease(); invalidate(); return true; }
  return false;
}

bool DepthBar::scroll(const ScrollEvent&, SkPoint) { return false; }  // the wheel moves the list

}  // namespace fn::dev
