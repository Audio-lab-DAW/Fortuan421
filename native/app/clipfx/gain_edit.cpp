// Fortuan Native: see gain_edit.h.
#include "clipfx/gain_edit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/draw_util.h"
#include "clipfx/pipeline.h"
#include "include/core/SkPath.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::clipfx {
using namespace ui;

float GainGeo::y(double db) const { return (float)(y0 + (1 - (db >= 0 ? .75 + db / 48 : .75 * std::exp(db / 14))) * h); }
double GainGeo::db(float py) const {
  const double n = 1 - (py - y0) / h;
  return std::round(std::clamp(n >= .75 ? (n - .75) * 48 : 14 * std::log(std::max(n, 1e-4) / .75), -60.0, 12.0) * 10) / 10;
}

namespace {
void sorted(std::vector<GainPt>& g) { std::stable_sort(g.begin(), g.end(), [](auto& a, auto& b) { return a.x < b.x; }); }
int nearest(const std::vector<GainPt>& g, double x) {
  int b = -1;
  for (int i = 0; i < (int)g.size(); ++i) if (b < 0 || std::fabs(g[(size_t)i].x - x) < std::fabs(g[(size_t)b].x - x)) b = i;
  return b;
}
SkPaint line(SkColor c, float w) { SkPaint p = lineP(c, w); p.setAntiAlias(true); return p; }
}  // namespace

int GainEdit::dotAt(const std::vector<GainPt>& g, const GainGeo& G, SkPoint p) {
  int at = -1;
  for (int i = 0; i < (int)g.size(); ++i) if (std::fabs(G.x(g[(size_t)i].x) - p.x()) < 7 && std::fabs(G.y(g[(size_t)i].v) - p.y()) < 8) at = i;
  return at;
}

// on a dot: move it (Alt or a double-click takes it away). On the line: a new dot, or bend with Shift / Ctrl / Cmd. Elsewhere: draw
bool GainEdit::press(std::vector<GainPt> g, const GainGeo& G, SkPoint p, uint32_t mods, int clicks, const Put& put) {
  release();
  const double b = G.beat(p.x());
  fDot = dotAt(g, G, p);
  if (fDot >= 0 && ((mods & kAlt) || clicks >= 2)) { erase(g, fDot); fDot = -1; put(g, false); return true; }
  fHow = Dot;
  if (fDot >= 0) return true;
  const double v = gainLineAt(g, b);
  const bool isNear = std::fabs(p.y() - G.y(v)) < 9;
  if (isNear && g.size() > 1 && (mods & (kShift | kPrimary | kCtrl)))
    for (int i = 0; i + 1 < (int)g.size(); ++i)
      if (g[(size_t)i].x <= b && g[(size_t)i + 1].x > b) { fHow = Bend; fDot = i; fBend = g[(size_t)i].c; fY = p.y(); return true; }
  g.push_back({b, isNear ? std::round(v * 10) / 10 : G.db(p.y()), 0});
  if (!isNear) { fHow = Draw; fX = p.x(); }
  sorted(g);
  fDot = nearest(g, b);
  put(g, true);
  return true;
}

void GainEdit::drag(std::vector<GainPt> g, const GainGeo& G, SkPoint p, uint32_t mods, const Put& put) {
  if (fHow == None || fDot < 0 || fDot >= (int)g.size()) return;
  const double b = G.beat(p.x());
  GainPt& q = g[(size_t)fDot];
  if (fHow == Bend) {
    if (fDot + 1 >= (int)g.size()) return;
    const double s = g[(size_t)fDot + 1].v >= q.v ? 1 : -1, k = std::clamp(fBend + s * (fY - p.y()) / 70, -1.0, 1.0);
    q.c = std::fabs(k) < .04 ? 0 : k;
  } else if (fHow == Dot) {
    const double lo = fDot ? g[(size_t)fDot - 1].x + 1e-3 : G.b0, hi = fDot + 1 < (int)g.size() ? g[(size_t)fDot + 1].x - 1e-3 : G.b1;
    q.x = std::clamp(b, lo, std::max(lo, hi));
    if (!(mods & kShift)) q.v = G.db(p.y());
  } else {
    if (std::fabs(p.x() - fX) < 8) return;
    const double a = std::min(G.beat(fX), b), z = std::max(G.beat(fX), b);
    std::erase_if(g, [&](auto& t) { return t.x > a + 1e-4 && t.x < z - 1e-4; });
    g.push_back({b, G.db(p.y()), 0});
    sorted(g);
    fX = p.x();
    fDot = nearest(g, b);
  }
  put(g, true);
}

void drawGainLine(SkCanvas* c, const Ctx& x, const std::vector<GainPt>& g, const GainGeo& G, float xa, float xb, bool dots, int held) {
  if (xb <= xa) return;
  SkPaint zero = line(0x47ffffff, 1);
  const SkScalar dash[2] = {3, 4};
  zero.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
  c->drawLine(xa, G.y(0), xb, G.y(0), zero);
  SkPath p;
  for (float q = xa;; q = std::min(q + 2, xb)) {
    const float y = G.y(gainLineAt(g, G.b0 + (q - G.x0) / G.ppb));
    q > xa ? p.lineTo(q, y) : p.moveTo(q, y);
    if (q >= xb) break;
  }
  c->drawPath(p, line(0x8c000000, 3.5f));
  c->drawPath(p, line(0xffffffff, 1.6f));
  if (!dots) return;
  for (int i = 0; i < (int)g.size(); ++i) {
    const SkPoint q{G.x(g[(size_t)i].x), G.y(g[(size_t)i].v)};
    if (q.x() < xa - 5 || q.x() > xb + 5) continue;
    c->drawCircle(q, i == held ? 5 : 3.2f, fillP(0xffffffff));
    if (i != held) continue;
    c->drawCircle(q, 2, fillP(0xff17130a));
    char s[24];
    const double v = g[(size_t)i].v;
    std::snprintf(s, sizeof s, "%s%.1f dB", v > 0 ? "+" : "", v);
    const float w = textW(x, s, 11), lx = std::clamp(q.x() + 11, xa + 4, std::max(xa + 4, xb - w - 4)), ly = std::clamp(q.y() - 7, (float)G.y0 + 11, (float)(G.y0 + G.h) - 3);
    c->drawRect(SkRect::MakeXYWH(lx - 4, ly - 11, w + 8, 15), fillP(0x99000000));
    textAt(c, x, s, lx, ly, 11, 0xffffffff, false, true);
  }
}

}  // namespace fn::clipfx
