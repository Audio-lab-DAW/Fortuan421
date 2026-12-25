// Fortuan Native: the Sigil modulator's picture (sigil.h).
#include "devices/sigil.h"

#include <algorithm>
#include <cmath>

#include "../engine/core/mod_watch.h"
#include "core/text.h"
#include "core/ui/flat.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;
namespace sg = al::sigil;

namespace {
constexpr SkColor kGold = 0xfff2b35e;  // colour: Sigil's own, as in the list of modulators
constexpr int kTrail = 16;
constexpr float kPad = 9;

SkPath outline(const sg::Path& A, const sg::Path* B, const sg::Look& L, double turned, const SkRect& sq) {
  // (at its rest: neither waiting nor shaken, that is the dot's)
  sg::Look l = L;
  l.re = l.sk = 0;
  SkPathBuilder b;
  constexpr int N = 192;
  for (int i = 0; i < N; ++i) {
    const sg::Pos p = sg::place(A, B, l, (double)i / N, turned, sg::FORWARD);
    const SkPoint q{sq.centerX() + (float)p.x * sq.width() / 2, sq.centerY() - (float)p.y * sq.height() / 2};
    i ? b.lineTo(q) : b.moveTo(q);
  }
  b.close();
  return b.detach();
}
void line(SkCanvas* c, const SkPath& p, SkColor col, float alpha, float w) {
  SkPaint s;
  s.setAntiAlias(true);
  s.setStyle(SkPaint::kStroke_Style);
  s.setStrokeJoin(SkPaint::kRound_Join);
  s.setColor(withAlpha(col, .13f * alpha));
  s.setStrokeWidth(w * 5);
  c->drawPath(p, s);
  s.setColor(withAlpha(col, .75f * alpha));
  s.setStrokeWidth(w);
  c->drawPath(p, s);
}
void spot(SkCanvas* c, SkPoint a, SkColor col, float rad, float alpha) {
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(col, alpha * .22f));
  c->drawCircle(a, rad * 2.4f, f);
  f.setColor(withAlpha(col, alpha));
  c->drawCircle(a, rad, f);
  f.setColor(withAlpha(SK_ColorWHITE, alpha * .9f));
  c->drawCircle(a, rad * .45f, f);
}
}  // namespace

SkColor sigilColor(int i) {
  const SkScalar hsv[] = {(float)((36 + i * 47) % 360), 0.58f, 0.96f};
  return SkHSVToColor(hsv);
}

SigilField::SigilField(float side) : fSide(side) {
  screen = true;
  width(side).height(side);
  tip = "The shape and the dots that travel on it. Every numbered dot is one knob it moves";
}

SkPoint SigilField::toView(double x, double y) const {
  const float r = fSide / 2 - kPad;
  return {fSide / 2 + (float)x * r, fSide / 2 - (float)y * r};
}
void SigilField::fromView(SkPoint p, double* x, double* y) const {
  const float r = fSide / 2 - kPad;
  *x = std::clamp((p.x() - fSide / 2) / r, -1.f, 1.f);
  *y = std::clamp((fSide / 2 - p.y()) / r, -1.f, 1.f);
}

void SigilField::setMod(const Value& m) {
  if (!fMod.isNull() && fMod.sameNode(m)) return;
  const bool other = !fMod.isNull();
  fMod = m;
  if (other && window() && !fDraw) { fUntil = now() + 1.5; animate(); }  // shows what the change does
  invalidate();
}

void SigilField::setDrawing(char w) {
  fDraw = w;
  fGrab = -1;
  fPen = false;
  fLine.clear();
  tip = w ? "Draw a shape in one line. Drag a point to move it, double-click the line to add a point, double-click a point to remove it"
          : "The shape and the dots that travel on it. Every numbered dot is one knob it moves";
  invalidate();
}

std::vector<double> SigilField::points() const {
  const Value p = fMod.get("p");
  if (p.get(fDraw == 'b' ? "sb" : "sa").str() == "own") return song::sgPoints(p, fDraw);
  const auto P = song::sgPath(p, fDraw == 'b' ? 'b' : 'a');
  std::vector<double> xy;
  if (!P) return xy;
  if (P->stops.size() > 4 || (P->stops.size() > 2 && P->stops[0] == 0 && std::fabs(P->stops[1] - .25) > 1e-6)) {  // corners and straight lines: those are its points
    bool straight = true;
    for (size_t i = 0; i < P->stops.size() && straight; ++i) {
      const double a = P->stops[i], b = i + 1 < P->stops.size() ? P->stops[i + 1] : P->stops[0] + 1;
      const sg::Pos A = P->at(a, 0), M = P->at(std::fmod((a + b) / 2, 1.0), 0), B = P->at(std::fmod(b, 1.0), 0);
      straight = std::hypot(M.x - (A.x + B.x) / 2, M.y - (A.y + B.y) / 2) < .03;
    }
    if (straight) { for (double s : P->stops) { const sg::Pos q = P->at(s, 0); xy.push_back(q.x); xy.push_back(q.y); } return xy; }
  }
  for (int i = 0; i <= sg::Path::N; ++i) { xy.push_back(P->raw[i][0]); xy.push_back(P->raw[i][1]); }
  return song::sgSimple(xy);
}

SigilField::Dot SigilField::dot(int i) const {
  Dot d;
  const Value R = fMod.get("routes"), p = fMod.get("p");
  const bool has = i >= 0 && (size_t)i < R.size();
  const song::SgOut o = has ? song::sgOut(fMod, (size_t)i) : song::SgOut();
  d.look = song::sgLook(p);
  song::sgWay(fMod, has ? &o : nullptr, fBeat, fSec, &d.laps, &d.turned);
  double l1, t1;
  song::sgWay(fMod, has ? &o : nullptr, fBeat + 2 * .02, fSec + .02, &l1, &t1);
  d.rate = (l1 - d.laps) / .02;
  if (has && !song::modOff(fMod))
    if (auto w = al::modWatch(std::string(R.at((size_t)i).get("pid").str()) + "#" + std::string(fMod.get("id").str()), false); w && w->fresh()) {
      auto v = [&](int k) { return w->v[k].load(std::memory_order_relaxed); };
      d.laps = v(0); d.turned = v(1); d.look = {v(2), v(3), v(4), v(5), v(6), v(7), v(8)}; d.rate = v(9);
      d.heard = true;
    }
  const auto A = song::sgPath(p, 'a'), B = song::sgPath(p, 'b');
  d.at = sg::place(*A, B.get(), d.look, d.laps, d.turned, song::sgDir(p));
  d.v = sg::value(d.at, o.at);
  return d;
}

void SigilField::setTime(double beat, double sec) {
  fBeat = beat;
  fSec = sec;
  fSetAt = now();
  moved();
}

void SigilField::moved(bool force) {
  if (!force && now() - fShown < 1 / 31.0 && now() >= fShown) return;
  fShown = now();
  if (!fDraw) invalidate();
  if (onMove) onMove();
}

void SigilField::hoverChanged() { if (hovered()) animate(); }

bool SigilField::tick(double t) {
  const bool plays = fSetAt >= 0 && t - fSetAt < .25;
  if (plays) { fLast = -1; return hovered() || t < fUntil; }  // setTime moves it
  if (fDraw || (!hovered() && t >= fUntil)) { fLast = -1; return false; }
  if (fLast >= 0) { const double d = std::clamp(t - fLast, 0.0, .1); fSec += d; fBeat += d * 2; }
  fLast = t;
  moved();
  return true;
}

void SigilField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(wellGround(0xff04060a));
  c->drawRRect(cornered(bounds(), 6), p);
  const SkRect sq = SkRect::MakeLTRB(kPad, kPad, fSide - kPad, fSide - kPad);
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(withAlpha(SK_ColorWHITE, .07f));
  c->drawLine(sq.left(), sq.centerY(), sq.right(), sq.centerY(), p);
  c->drawLine(sq.centerX(), sq.top(), sq.centerX(), sq.bottom(), p);
  c->drawRect(sq, p);
  if (fMod.isNull()) return;
  const Value P = fMod.get("p");
  const bool off = song::modOff(fMod);
  c->save();
  c->clipRRect(cornered(bounds(), 6), true);
  if (fDraw) {
    const std::vector<double> xy = !fLine.empty() ? fLine : points();
    SkPathBuilder b;
    for (size_t i = 0; i + 1 < xy.size(); i += 2) i ? b.lineTo(toView(xy[i], xy[i + 1])) : b.moveTo(toView(xy[i], xy[i + 1]));
    if (!fPen) b.close();
    line(c, b.detach(), kGold, 1, 1.6f);
    p.setStyle(SkPaint::kFill_Style);
    for (size_t i = 0; !fPen && i + 1 < xy.size(); i += 2) {
      p.setColor(i / 2 == (size_t)std::max(0, fGrab) && fGrab >= 0 ? SK_ColorWHITE : kGold);
      c->drawCircle(toView(xy[i], xy[i + 1]), i ? 3.2f : 4.4f, p);  // the larger one: where a lap starts
    }
    x.text.paragraph("Draw a line, or drag a point", 8.5f, withAlpha(SK_ColorWHITE, .45f), fSide)->paint(c, 8, fSide - 15);
    c->restore();
    return;
  }
  const auto A = song::sgPath(P, 'a'), B = song::sgPath(P, 'b');
  const int outs = (int)std::min<size_t>(song::kVmOutputs, fMod.get("routes").size()), dir = song::sgDir(P);
  std::vector<Dot> D;
  for (int i = 0; i < std::max(1, outs); ++i) D.push_back(dot(i));
  line(c, outline(*A, B.get(), D[0].look, D[0].turned, sq), kGold, off ? .35f : 1, 1.4f);
  auto at = [&](const sg::Pos& q) { return SkPoint{sq.centerX() + (float)q.x * sq.width() / 2, sq.centerY() - (float)q.y * sq.height() / 2}; };
  p.setStyle(SkPaint::kStroke_Style);
  p.setBlendMode(SkBlendMode::kPlus);
  p.setStrokeCap(SkPaint::kRound_Cap);
  for (int i = 0; i < (int)D.size(); ++i) {
    const SkColor col = outs ? sigilColor(i) : SK_ColorWHITE;
    const float al = off ? .4f : .95f;
    SkPoint a = at(D[i].at);
    const double back = std::clamp(D[i].rate * .3, -.45, .45) / kTrail;  // the last 0.3 seconds
    for (int q = 1; q <= kTrail; ++q) {
      const SkPoint b = at(sg::place(*A, B.get(), D[i].look, D[i].laps - back * q, D[i].turned, dir));
      p.setColor(withAlpha(col, al * .55f * (1 - q / (kTrail + 1.f))));
      p.setStrokeWidth(3.4f * (1 - q / (kTrail + 4.f)));
      c->drawLine(a, b, p);
      a = b;
    }
  }
  for (int i = 0; i < (int)D.size(); ++i) {
    const SkPoint a = at(D[i].at);
    spot(c, a, outs ? sigilColor(i) : SK_ColorWHITE, 3.2f, off ? .4f : 1);
    bool top = outs > 1;  // dots at one place: one number, the last one's
    for (int j = i + 1; j < outs && top; ++j) top = SkPoint::Distance(a, at(D[j].at)) > 9;
    if (top) x.text.paragraph(std::to_string(i + 1), 8.5f, withAlpha(SK_ColorWHITE, .85f), 20)->paint(c, std::clamp(a.x() + 6, 2.f, fSide - 12), std::clamp(a.y() - 12, 1.f, fSide - 13));
  }
  c->restore();
  if (off) x.text.paragraph("Switched off", 8.5f, withAlpha(SK_ColorWHITE, .45f), fSide)->paint(c, 8, 4);
}

int SigilField::hitPoint(SkPoint p) const {
  const std::vector<double> xy = points();
  int best = -1;
  float d = 8;
  for (size_t i = 0; i + 1 < xy.size(); i += 2)
    if (const float q = SkPoint::Distance(p, toView(xy[i], xy[i + 1])); q < d) { d = q; best = (int)(i / 2); }
  return best;
}
int SigilField::hitLine(SkPoint p, double* x, double* y) const {
  const std::vector<double> xy = points();
  const int n = (int)xy.size() / 2;
  int best = -1;
  float d = 7;
  for (int i = 0; i < n; ++i) {
    const SkPoint a = toView(xy[(size_t)i * 2], xy[(size_t)i * 2 + 1]), b = toView(xy[(size_t)((i + 1) % n) * 2], xy[(size_t)((i + 1) % n) * 2 + 1]), v = b - a;
    const float t = std::clamp(((p.x() - a.x()) * v.x() + (p.y() - a.y()) * v.y()) / std::max(1e-3f, v.x() * v.x() + v.y() * v.y()), 0.f, 1.f);
    const SkPoint q{a.x() + v.x() * t, a.y() + v.y() * t};
    if (const float e = SkPoint::Distance(p, q); e < d) { d = e; best = i; fromView(q, x, y); }
  }
  return best;
}
Cursor SigilField::cursorAt(SkPoint p, uint32_t) const { return !fDraw ? Cursor::None : fGrab >= 0 || (!fPen && hitPoint(p) >= 0) ? Cursor::Grab : Cursor::Cross; }

bool SigilField::pointer(const PointerEvent& e, SkPoint p) {
  if (!fDraw) return false;
  double x, y;
  fromView(p, &x, &y);
  auto tell = [this](const std::vector<double>& xy, bool done) { if (onDraw) onDraw(fDraw, xy, done); };
  if (e.kind == PointerEvent::Down && e.button == 0) {
    std::vector<double> xy = points();
    const int at = hitPoint(p);
    if (e.clicks >= 2) {
      fPen = false;
      fGrab = -1;
      fLine.clear();
      if (at >= 0) {
        if (xy.size() <= 6) return true;  // three points at least
        xy.erase(xy.begin() + at * 2, xy.begin() + at * 2 + 2);
        tell(xy, true);
      } else if (const int l = hitLine(p, &x, &y); l >= 0 && xy.size() < 2 * sg::MAXPTS) {
        xy.insert(xy.begin() + (l + 1) * 2, {x, y});
        tell(xy, true);
      }
      invalidate();
      return true;
    }
    fGrab = at;
    fMovedPoint = false;
    fPen = at < 0;
    fLine = at < 0 ? std::vector<double>{x, y} : xy;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fGrab >= 0) {
    fLine[(size_t)fGrab * 2] = std::round(x * 1000) / 1000;
    fLine[(size_t)fGrab * 2 + 1] = std::round(y * 1000) / 1000;
    fMovedPoint = true;
    tell(fLine, false);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fPen) {
    if (std::hypot(x - fLine[fLine.size() - 2], y - fLine.back()) > .02) { fLine.push_back(x); fLine.push_back(y); invalidate(); }
    return true;
  }
  if (e.kind == PointerEvent::Up && (fPen || fGrab >= 0)) {
    const std::vector<double> got = fPen ? song::sgSimple(fLine) : fLine;
    const bool pen = fPen;
    fPen = false;
    fGrab = -1;
    fLine.clear();
    if (pen ? got.size() >= 6 : fMovedPoint) tell(got, true);  // (a click draws nothing)
    invalidate();
    return true;
  }
  return false;
}

void drawSigilMini(SkCanvas* c, const SkRect& r, const Value& m, double beat, double sec, SkColor col, float alpha) {
  const Value p = m.get("p");
  const auto A = song::sgPath(p, 'a'), B = song::sgPath(p, 'b');
  const float h = r.height() - 4;
  const SkRect sq = SkRect::MakeXYWH(r.centerX() - h / 2, r.top() + 2, h, h);
  double laps, turned;
  song::sgWay(m, nullptr, beat, sec, &laps, &turned);
  c->save();
  c->clipRect(r);
  line(c, outline(*A, B.get(), song::sgLook(p), turned, sq), col, alpha, 1);
  const sg::Pos q = sg::place(*A, B.get(), song::sgLook(p), laps, turned, song::sgDir(p));
  spot(c, {sq.centerX() + (float)q.x * h / 2, sq.centerY() - (float)q.y * h / 2}, SK_ColorWHITE, 1.8f, alpha);
  c->restore();
}

}  // namespace fn::dev
