// Fortuan Native: the Tide modulator's picture (tide_mod.h).
#include "devices/tide_mod.h"

#include <algorithm>
#include <cmath>

#include "../engine/core/mod_watch.h"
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
namespace tm = al::tidemod;

namespace {
constexpr SkColor kWater = 0xff5fd0e6;  // colour: Tide's own, as in the list of modulators and the effect
constexpr float kPad = 10;
constexpr double kReach = 1.45;         // so high the picture goes

double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double round3(double v) { return std::round(v * 1000) / 1000; }

template <class F> void surface(SkCanvas* c, const SkRect& r, SkColor col, float alpha, float w, F&& y) {
  SkPathBuilder b;
  const int n = std::max(16, (int)(r.width() / 2));
  for (int i = 0; i <= n; ++i) {
    const SkPoint q{r.left() + r.width() * (float)i / (float)n, y((double)i / n)};
    i ? b.lineTo(q) : b.moveTo(q);
  }
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setStrokeWidth(w);
  p.setColor(withAlpha(col, alpha));
  const SkPath line = b.snapshot();
  b.lineTo(r.right(), r.bottom());
  b.lineTo(r.left(), r.bottom());
  b.close();
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(col, .2f * alpha));
  c->drawPath(b.detach(), f);
  c->drawPath(line, p);
}
}  // namespace

TideField::TideField(float w, float h) : fW(w), fH(h) {
  screen = true;
  width(w).height(h);
  tip = "Every numbered float moves one knob. Drag a float to its place, or drag the water: sideways where it starts, up and down its level";
}

SkPoint TideField::toView(double u, double h) const {
  return {kPad + (fW - 2 * kPad) * (float)u, fH / 2 - (fH / 2 - 4) * (float)(std::clamp(h, -kReach, kReach) / kReach)};
}

void TideField::setMod(const Value& m) {
  if (!fMod.isNull() && fMod.sameNode(m)) return;
  const bool other = !fMod.isNull();
  fMod = m;
  if (other && window() && fGrab == -2) { fUntil = now() + 1.5; animate(); }  // shows what the change does
  invalidate();
}

TideField::Now TideField::water() const {
  Now n;
  const Value p = fMod.get("p"), R = fMod.get("routes");
  n.sea = song::tmSea(p);
  n.at = song::tmCycles(p, fBeat, fSec);
  if (song::modOff(fMod)) return n;
  for (size_t i = 0; i < R.size(); ++i)
    if (auto w = al::modWatch(std::string(R.at(i).get("pid").str()) + "#" + std::string(fMod.get("id").str()), false); w && w->fresh()) {
      auto v = [&](int k) { return w->v[k].load(std::memory_order_relaxed); };
      n.at = v(0);
      n.sea.w.waves = v(1); n.sea.w.ripple = v(2); n.sea.w.deep = v(3); n.sea.w.reflect = v(4); n.sea.level = v(5);
      n.sea.w.ready();
      for (int s = 0; s < al::water::Stones::kN; ++s) n.stones.s[s] = {v(8 + 3 * s), v(9 + 3 * s), v(10 + 3 * s)};
      n.heard = true;
      break;
    }
  return n;
}
double TideField::heightAt(const Now& n, double u) const { return n.sea.w.at(u, n.at) + n.stones.at(u, n.sea.w.reflect) + n.sea.level; }
double TideField::value(int i) const {
  if (i < 0 || (size_t)i >= fMod.get("routes").size()) return 0;
  const song::TmOut o = song::tmOut(fMod, (size_t)i);
  const Now n = water();
  return tm::value(n.sea, o.s, n.at, n.stones.at(o.s, n.sea.w.reflect), o.at);
}
SkPoint TideField::floatAt(int i) const {
  const song::TmOut o = song::tmOut(fMod, (size_t)i);
  return toView(o.s, heightAt(water(), o.s));
}

void TideField::setTime(double beat, double sec) {
  fBeat = beat;
  fSec = sec;
  fSetAt = now();
  moved();
}
void TideField::moved() {
  if (now() - fShown < 1 / 31.0 && now() >= fShown) return;
  fShown = now();
  invalidate();
  if (onMove) onMove();
}
void TideField::hoverChanged() { if (hovered()) animate(); }
bool TideField::tick(double t) {
  const bool plays = fSetAt >= 0 && t - fSetAt < .25;
  if (plays) { fLast = -1; return hovered() || t < fUntil; }  // setTime moves it
  if (fGrab != -2 || (!hovered() && t >= fUntil)) { fLast = -1; return false; }
  if (fLast >= 0) { const double d = std::clamp(t - fLast, 0.0, .1); fSec += d; fBeat += d * 2; }
  fLast = t;
  moved();
  return true;
}

int TideField::hitFloat(SkPoint p) const {
  int best = -1;
  float dist = 13;
  for (int i = (int)fMod.get("routes").size() - 1; i >= 0; --i)
    if (const float d = SkPoint::Distance(p, floatAt(i)); d < dist) { dist = d; best = i; }
  return best;
}
Cursor TideField::cursorAt(SkPoint p, uint32_t) const { return fGrab >= 0 || (fGrab == -2 && hitFloat(p) >= 0) ? Cursor::SizeH : Cursor::Hand; }

bool TideField::pointer(const PointerEvent& e, SkPoint q) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fGrab = hitFloat(q);
    fFrom = q;
    const Value p = fMod.get("p");
    fWas[0] = fGrab >= 0 ? song::tmOut(fMod, (size_t)fGrab).s : num(p, "ph", 0);
    fWas[1] = num(p, "lv", 0);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fGrab != -2) {
    const double k = (e.mods & kShift) ? .1 : 1, dx = (q.x() - fFrom.x()) / (fW - 2 * kPad) * k, dy = (fFrom.y() - q.y()) / (fH / 2 - 4) * kReach * k;
    if (fGrab >= 0) { if (onPlace) onPlace(fGrab, round3(std::clamp(fWas[0] + dx, 0.0, 1.0))); }
    else if (onWater && std::hypot(q.x() - fFrom.x(), q.y() - fFrom.y()) > 2) {
      double ph = fWas[0] + dx * song::tmSea(fMod.get("p")).w.waves;  // the water goes along with the hand
      ph -= std::floor(ph);
      onWater(round3(ph), round3(std::clamp(fWas[1] + dy, -1.0, 1.0)));
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fGrab != -2) {
    fGrab = -2;
    if (hovered()) animate();
    invalidate();
    return true;
  }
  return false;
}

void TideField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(wellGround(0xff04060a));
  c->drawRRect(cornered(bounds(), 6), p);
  if (fMod.isNull()) return;
  const Now n = water();
  const float a = song::modOff(fMod) ? .35f : 1;
  const Value P = fMod.get("p"), R = fMod.get("routes");
  c->save();
  c->clipRRect(cornered(bounds(), 6), true);
  p.setColor(withAlpha(SK_ColorWHITE, .1f));
  const float zero = toView(0, 0).y();
  c->drawRect(SkRect::MakeXYWH(kPad, zero, fW - 2 * kPad, 1), p);
  surface(c, SkRect::MakeLTRB(kPad, 0, fW - kPad, fH), kWater, a, 2, [&](double u) { return toView(u, heightAt(n, u)).y(); });
  if (num(P, "st", 0) > 0) {  // where the stones fall
    const float sx = toView(num(P, "wh", .5), 0).x();
    SkPathBuilder b;
    b.moveTo(sx - 4, 3).lineTo(sx + 4, 3).lineTo(sx, 9).close();
    p.setColor(withAlpha(SK_ColorWHITE, .7f * a));
    c->drawPath(b.detach(), p);
  }
  for (size_t i = 0; i < R.size(); ++i) {
    const song::TmOut o = song::tmOut(fMod, i);
    const SkPoint q = toView(o.s, heightAt(n, o.s));
    const SkColor col = sigilColor((int)i);
    p.setColor(withAlpha(col, .35f * a));
    c->drawRect(SkRect::MakeXYWH(q.x() - .5f, std::min(q.y(), zero), 1, std::fabs(q.y() - zero)), p);
    p.setColor(withAlpha(col, a));
    c->drawCircle(q, (int)i == fGrab ? 8.f : 7.f, p);
    auto t = x.text.paragraph(std::to_string(i + 1), 9, SK_ColorBLACK, 16, true);
    t->paint(c, q.x() - t->getLongestLine() / 2, q.y() - t->getHeight() / 2);
  }
  c->restore();
}

void drawTideMini(SkCanvas* c, const SkRect& r, const Value& m, double beat, double sec, SkColor col, float alpha) {
  const Value p = m.get("p");
  const tm::Sea S = song::tmSea(p);
  const double at = song::tmCycles(p, beat, sec);
  c->save();
  c->clipRect(r);
  surface(c, r, col, alpha, 1.2f, [&](double u) { return r.centerY() - (r.height() / 2 - 3) * (float)std::clamp(S.w.at(u, at) + S.level, -1.0, 1.0); });
  c->restore();
}

}  // namespace fn::dev
