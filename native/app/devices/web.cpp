// Fortuan Native: the Web modulator's picture (web.h).
#include "devices/web.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "core/ui/flat.h"
#include "devices/sigil.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;
namespace wb = al::web;

namespace {
SkPaint stroke(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeWidth(w);
  p.setColor(col);
  return p;
}
double num(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() ? v.num() : v.isBool() ? v.boolean() : d; }
// the spider: a body, a head and eight legs that reach for the threads
void spider(SkCanvas* c, SkPoint m, float s, float alpha) {
  SkPathBuilder b;
  for (int side : {-1, 1})
    for (int i = 0; i < 4; ++i) {
      const float a = (i - 1.5f) * .5f;
      const SkPoint k{m.x() + side * s * 1.5f, m.y() + s * (a * 1.6f - .8f)}, e{m.x() + side * s * (2.4f - std::fabs(a) * .5f), m.y() + s * a * 3};
      b.moveTo(m.x() + side * s * .5f, m.y() + s * a * .7f);
      b.quadTo(k, e);
    }
  c->drawPath(b.detach(), stroke(withAlpha(SK_ColorWHITE, .8f * alpha), .9f));
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(SK_ColorWHITE, alpha));
  c->drawOval(SkRect::MakeXYWH(m.x() - s * .75f, m.y() - s * .2f, s * 1.5f, s * 1.7f), f);
  c->drawCircle(m.x(), m.y() - s * .6f, s * .5f, f);
}
}  // namespace

WebField::WebField(float h) : fH(h) {
  screen = true;
  width(widthFor(h)).height(h);
  tip = "Grab a knot, pull it and let go: the others follow and swing back. Click a knot to pluck it. While the song records automation, a pull is written with it";
}
SkPoint WebField::toView(double x, double y) const { return {fH * .75f + (float)(x - .5) * fH, fH * .5f - (float)(y - .5) * fH}; }

void WebField::setMod(const Value& m) {
  if (!fMod.isNull() && fMod.sameNode(m)) return;
  const bool other = !fMod.isNull();
  fMod = m;
  fNet = song::wbNet(m.get("p"));
  fDesk = wb::desk(std::string(m.get("id").str()));
  fRun.use(fNet);
  if (fGrab >= fNet->n) fGrab = -1;
  if (other && window()) { fUntil = now() + 1.5; animate(); }  // shows what the change does
  invalidate();
}
wb::Place WebField::knot(int k) const { return k < 0 || k >= wb::MOST ? wb::Place() : wb::Place{fX[k], fY[k], 0, 0}; }
double WebField::value(int i) const {
  if (!fNet || (size_t)i >= fMod.get("routes").size()) return 0;
  const song::WbOut o = song::wbOut(fMod, (size_t)i);
  const wb::Place p = knot(std::min(o.kn, fNet->n - 1));
  return wb::value(p.x, p.y, o.at);
}

void WebField::setTime(double beat, double sec) {
  fBeat = beat;
  fSec = sec;
  fSetAt = now();
  step(fSetAt);
}
void WebField::step(double t) {
  if (!fNet || (fShown >= 0 && t - fShown < 1 / 31.0 && t >= fShown)) return;
  const double dt = fShown >= 0 ? std::clamp(t - fShown, 0.0, .1) : 0;
  fShown = t;
  if (fGrab >= 0 && fPluck >= 0 && t >= fPluck && fOut > 1) letGo();  // a slow picture never swallows the pluck
  if (fGrab >= 0) ++fOut;
  if (fGrab >= 0) {
    fDesk->hold(fGrab, fHx, fHy);
    if (onPull) onPull(fGrab, fHx, fHy, 1);
  }
  float X[wb::MOST] = {}, Y[wb::MOST] = {};
  if (fDesk->fresh() && fDesk->n.load(std::memory_order_relaxed) == fNet->n && !song::modOff(fMod)) {
    for (int k = 0; k < fNet->n; ++k) { X[k] = fDesk->x[k].load(std::memory_order_relaxed); Y[k] = fDesk->y[k].load(std::memory_order_relaxed); }
  } else {
    const Value p = fMod.get("p");
    const wb::Look L = song::wbLook(p);
    const bool syn = num(p, "syn", 1) != 0;
    const double b = syn ? fBeat : fSec;
    const double grid = p.get("by").str() == "n" || p.get("by").str() == "s" ? 0 : num(p, "pg", 0);
    const bool part = !song::modOff(fMod) && (grid > 0 || L.wind > 0);
    if (part) { fRun.on = true; fRun.song.read(*fNet, [&](double, wb::Look& l, wb::Hand& h) { l = L; h = {}; }, grid, (int)num(p, "pk", -1), b, 0); }
    else if (fRun.on) fRun.rest();
    wb::Hand h;
    if (fGrab >= 0) { const wb::Place s = part ? fRun.song.inside(*fNet, b, fGrab) : wb::Place(); h = {fGrab, fHx - s.x, fHy - s.y}; }
    fRun.out.go(*fNet, L, syn ? dt * 2 : dt, h);
    for (int k = 0; k < fNet->n; ++k) {
      const wb::Place o = wb::place(*fNet, fRun.out.q, k), s = part ? fRun.song.inside(*fNet, b, k) : wb::Place();
      X[k] = (float)(o.x + s.x);
      Y[k] = (float)(o.y + s.y);
    }
  }
  float most = 0;
  for (int k = 0; k < fNet->n; ++k) { most = std::max({most, std::fabs(X[k] - fX[k]), std::fabs(Y[k] - fY[k])}); fX[k] = X[k]; fY[k] = Y[k]; }
  if (most > 0) fMoves = most > 1e-5f;
  else if (dt > 0) fMoves = false;
  if (fMoves || fGrab >= 0) { invalidate(); if (onMove) onMove(); }
}
void WebField::letGo() {
  const int k = fGrab;
  fGrab = -1;
  fPluck = -1;
  fDesk->hold(-1, 0, 0);
  if (k >= 0 && onPull) onPull(k, fHx, fHy, 2);
  fUntil = now() + .3;
  animate();
}
void WebField::hoverChanged() {
  if (!hovered() && fOver >= 0) { fOver = -1; invalidate(); }
  if (hovered()) animate();
}
bool WebField::tick(double t) {
  const bool plays = fSetAt >= 0 && t - fSetAt < .25;
  const bool go = fGrab >= 0 || fMoves || hovered() || t < fUntil;
  if (!go) { fLast = -1; if (!plays) fShown = -1; return false; }
  if (!plays) {
    if (fLast >= 0 && (hovered() || t < fUntil)) { const double d = std::clamp(t - fLast, 0.0, .1); fSec += d; fBeat += d * 2; }
    fLast = t;
  } else fLast = -1;
  step(t);
  return true;
}

void WebField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(wellGround(0xff06070a));
  c->drawRRect(cornered(bounds(), 6), f);
  if (!fNet) return;
  const wb::Net& N = *fNet;
  const Value R = fMod.get("routes");
  const bool off = song::modOff(fMod);
  const float al = off ? .4f : 1;
  c->save();
  c->clipRRect(cornered(bounds(), 6), true);
  SkPoint at[wb::MOST];
  for (int k = 0; k < N.n; ++k) at[k] = toView(N.x[k] + fX[k], N.y[k] + fY[k]);
  // threads that hold the net outside the picture
  if (N.kind == wb::ORB || N.kind == wb::STAR) {
    for (int k = 0; k < N.n; ++k) {
      if (std::hypot(N.x[k] - .5, N.y[k] - .5) < .3) continue;
      const SkPoint o = toView(N.x[k] + N.ux[k] * .9, N.y[k] + N.uy[k] * .9);
      c->drawLine(at[k], o, stroke(withAlpha(SK_ColorWHITE, .14f * al), .8f));
    }
  }
  for (const wb::Edge& e : N.e) {
    const double rest = std::hypot(N.x[e.a] - N.x[e.b], N.y[e.a] - N.y[e.b]), len = std::hypot(N.x[e.a] + fX[e.a] - N.x[e.b] - fX[e.b], N.y[e.a] + fY[e.a] - N.y[e.b] - fY[e.b]);
    const float s = (float)std::clamp((len / std::max(.02, rest) - 1) * 1.2, -.12, .65);
    c->drawLine(at[e.a], at[e.b], stroke(withAlpha(SK_ColorWHITE, (.26f + s) * al), 1 + std::max(0.f, s)));
  }
  if (N.kind == wb::ORB) spider(c, at[0] + SkPoint{0, 1}, 4.2f, al);
  int of[wb::MOST];
  std::fill(of, of + wb::MOST, -1);
  for (size_t i = R.size(); i-- > 0;) of[std::min(song::wbOut(fMod, i).kn, N.n - 1)] = (int)i;  // the first one shows
  for (int k = 0; k < N.n; ++k) {
    const bool lit = k == fGrab || (fGrab < 0 && k == fOver);
    if (of[k] < 0) {
      if (N.kind == wb::ORB && k == 0 && !lit) continue;  // the spider sits there
      f.setColor(withAlpha(SK_ColorWHITE, (lit ? 1 : .55f) * al));
      c->drawCircle(at[k], lit ? 4.5f : 2.8f, f);
      continue;
    }
    const SkColor col = sigilColor(of[k]);
    const bool one = wb::oneWay(song::wbOut(fMod, (size_t)of[k]).at);
    const float r = lit ? 9 : 7.5f, v = (float)value(of[k]);
    f.setColor(wellGround(0xff06070a));
    c->drawCircle(at[k], r + 1.5f, f);
    const SkRect o = SkRect::MakeLTRB(at[k].x() - r, at[k].y() - r, at[k].x() + r, at[k].y() + r);
    SkPathBuilder ring, val;
    ring.arcTo(o, 135, 270, true);
    if (one) val.arcTo(o, 135, std::max(1.f, 270 * v), true); else val.arcTo(o, 270, std::copysign(std::max(1.f, 135 * std::fabs(v)), v), true);
    c->drawPath(ring.detach(), stroke(withAlpha(SK_ColorWHITE, .2f * al), 2));
    c->drawPath(val.detach(), stroke(withAlpha(col, al), 2.2f));
    auto n = x.text.paragraph(std::to_string(of[k] + 1), 8.5f, withAlpha(col, al), 20);
    n->paint(c, at[k].x() - n->getLongestLine() / 2, at[k].y() - n->getHeight() / 2);
    if ((size_t)of[k] < names.size() && (R.size() <= 8 || lit)) {
      auto t = x.text.paragraph(names[(size_t)of[k]], 8.5f, withAlpha(SK_ColorWHITE, (lit ? .95f : .6f) * al), 74);
      const float w = t->getLongestLine();
      t->paint(c, std::clamp(at[k].x() - w / 2, 3.f, bounds().width() - w - 3), std::clamp(at[k].y() + r + 1, 1.f, fH - 12));
    }
  }
  c->restore();
  if (off) x.text.paragraph("Switched off", 8.5f, withAlpha(SK_ColorWHITE, .45f), 100)->paint(c, 8, 4);
}

int WebField::hit(SkPoint p) const {
  int best = -1;
  float d = 16;
  for (int k = 0; fNet && k < fNet->n; ++k)
    if (const float q = SkPoint::Distance(p, toView(fNet->x[k] + fX[k], fNet->y[k] + fY[k])); q < d) { d = q; best = k; }
  return best;
}
Cursor WebField::cursorAt(SkPoint p, uint32_t) const { return fGrab >= 0 || hit(p) >= 0 ? Cursor::Grab : Cursor::None; }

bool WebField::pointer(const PointerEvent& e, SkPoint p) {
  if (!fNet) return false;
  auto pullTo = [&] {
    fHx = std::clamp((p.x() - fFrom.x()) / fH, -1.f, 1.f);
    fHy = std::clamp((fFrom.y() - p.y()) / fH, -1.f, 1.f);
  };
  if (e.kind == PointerEvent::Move && fGrab < 0) {
    if (const int k = hit(p); k != fOver) { fOver = k; invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (fGrab >= 0) letGo();
    const int k = hit(p);
    if (k < 0) return false;
    fFrom = p - (toView(fNet->x[k] + fX[k], fNet->y[k] + fY[k]) - toView(fNet->x[k], fNet->y[k]));  // the place in the hand, at rest
    pullTo();
    fGrab = k;
    fPulled = false;
    fPluck = -1;
    if (onPull) onPull(k, fHx, fHy, 0);
    fDesk->hold(k, fHx, fHy);
    animate();
    return true;
  }
  if (fGrab < 0 || fPluck >= 0) return fPluck >= 0;
  if (e.kind == PointerEvent::Move) {
    const double x = fHx, y = fHy;
    pullTo();
    fPulled = fPulled || std::hypot(fHx - x, fHy - y) > .004;
    if (!fPulled) { fHx = x; fHy = y; }
    animate();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fPulled) { pullTo(); letGo(); }
    else {  // a click plucks: out for a moment
      fHx = fNet->ux[fGrab] * .2;
      fHy = fNet->uy[fGrab] * .2;
      fPluck = now() + .07;
      fOut = 0;
      animate();
    }
    return true;
  }
  return false;
}

void drawWebMini(SkCanvas* c, const SkRect& r, const Value& m, SkColor col, float alpha) {
  const auto N = song::wbNet(m.get("p"));
  const auto D = wb::desk(std::string(m.get("id").str()));
  const bool live = D->fresh() && D->n.load(std::memory_order_relaxed) == N->n;
  const float h = r.height();
  SkPoint at[wb::MOST];
  for (int k = 0; k < N->n; ++k) at[k] = {r.centerX() + (N->x[k] - .5f + (live ? D->x[k].load(std::memory_order_relaxed) : 0)) * h * 2, r.centerY() - (N->y[k] - .5f + (live ? D->y[k].load(std::memory_order_relaxed) : 0)) * h * 1.05f};
  c->save();
  c->clipRect(r);
  SkPathBuilder b;
  for (const wb::Edge& e : N->e) { b.moveTo(at[e.a]); b.lineTo(at[e.b]); }
  c->drawPath(b.detach(), stroke(withAlpha(col, .5f * alpha), 1));
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(col, alpha));
  for (int k = 0; k < N->n; ++k) c->drawCircle(at[k], 1.6f, f);
  c->restore();
}

}  // namespace fn::dev
