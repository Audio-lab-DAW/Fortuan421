// Fortuan Native: the own pictures of FX, Percussion, Plant, Sampler, Wavetable, Venom and Bounce (see inst_pics.h), drawn
// after the web app's.
#include <cstdlib>
#include <cstring>

#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"
#include "value.h"

namespace fn::dev {
using namespace pic;
using fm::Value;

namespace {
std::function<const std::vector<int16_t>*(const std::string&)> gSample;
constexpr SkColor kCyan = 0xff4cc9f0, kPink = 0xffff6bb5, kGreen = 0xff3ecf8e, kYellow = 0xfff5c84c, kViolet = 0xffb583ff;

constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner

// a card inside a picture: its frame, faint grid, name and numbers
void card(SkCanvas* c, const PicArgs& a, SkRect r, SkColor col, const char* name, const std::string& sub, float right = 6) {
  c->drawRect(r, fill(0xff0c0d12));
  c->drawRect(r, down(r.top(), r.bottom(), withAlpha(col, .035f), 0));
  for (int i = 1; i < 8; ++i) vline(c, r.left() + r.width() * i / 8, r.top(), r.bottom(), stroke(white(.04f), 1));
  hline(c, r.centerY(), r.left(), r.right(), stroke(white(.04f), 1));
  text(c, a, name, r.left() + 6, r.top() + 11, col, 8.5f, 0, true);
  if (!sub.empty()) text(c, a, sub, r.right() - right, r.top() + 11, white(.45f), 8.5f, 2);
}
void glow(SkCanvas* c, const SkPath& p, SkColor col, float w) {  // a line with a soft edge, without a blur
  c->drawPath(p, stroke(withAlpha(col, .22f), w + 3));
  c->drawPath(p, stroke(col, w));
}

// ================================================================================================= FX: two curves
struct Curve { double y0, xm, ym, y1; };
struct Kind { const char *key, *name; SkColor c; Curve pc, ac; };
constexpr SkColor kRise = kCyan, kFall = kViolet, kSweep = kGreen, kLaser = kPink, kHit = 0xffff9a3c, kPerc = kYellow;
const Kind kKinds[] = {
    {"riser", "Noise riser", kRise, {0, .7, .2, 1}, {0, .75, .25, 1}}, {"uplift", "Saw uplifter", kRise, {0, .6, .15, 1}, {.05, .7, .3, 1}},
    {"tension", "Tension", kRise, {0, .5, .5, 1}, {0, .9, .1, 1}}, {"whoosh", "Whoosh", kRise, {0, .5, 1.1, 0}, {0, .5, 1.15, 0}},
    {"downer", "Downlifter", kFall, {1, .25, .3, 0}, {1, .3, .25, 0}}, {"dive", "Saw dive", kFall, {1, .3, .2, 0}, {1, .6, .8, 0}},
    {"revcrash", "Reverse crash", kFall, {0, .5, .5, 1}, {0, .92, .05, 1}}, {"sweep", "Filter sweep", kSweep, {0, .5, .5, 1}, {.7, .5, .8, .7}},
    {"vowel", "Vowel sweep", kSweep, {0, .5, 1.2, 0}, {.8, .5, .9, .8}}, {"wind", "Wind", kSweep, {.3, .5, .9, .2}, {0, .5, .9, 0}},
    {"zap", "Laser zap", kLaser, {1, .12, .15, 0}, {1, .4, .2, 0}}, {"pew", "Pew", kLaser, {1, .2, .1, 0}, {1, .6, .6, 0}},
    {"laser", "FM laser", kLaser, {1, .35, .35, 0}, {1, .6, .7, 0}}, {"blaster", "Blaster", kLaser, {1, .06, .1, 0}, {1, .25, .15, 0}},
    {"bubble", "Bubble", kLaser, {0, .4, 1.1, .2}, {1, .5, .7, 0}}, {"impact", "Impact", kHit, {1, .08, .1, 0}, {1, .12, .25, 0}},
    {"boom", "Sub boom", kHit, {1, .15, .12, 0}, {1, .3, .45, 0}}, {"slam", "Slam", kHit, {1, .05, .08, 0}, {1, .08, .2, 0}},
    {"thud", "Thud", kHit, {1, .1, .1, 0}, {1, .2, .25, 0}}, {"tom", "Tom drop", kPerc, {1, .15, .2, 0}, {1, .3, .25, 0}},
    {"snap", "Snap", kPerc, {1, .2, .4, .3}, {1, .08, .08, 0}}, {"shaker", "Shaker", kPerc, {.5, .5, .5, .5}, {0, .25, 1.2, 0}},
    {"rim", "Rim", kPerc, {1, .1, .1, 0}, {1, .05, .08, 0}}, {"metal", "Metal hit", kPerc, {1, .5, .5, 0}, {1, .15, .25, 0}},
    {"cowbell", "Cowbell", kPerc, {.5, .5, .5, .5}, {1, .15, .3, 0}}};
const Kind& kindOf(const DeviceState& s) {
  auto it = s.s.find("kind");
  if (it != s.s.end()) for (auto& k : kKinds) if (it->second == k.key) return k;
  return kKinds[0];
}
bool multi(const DeviceState& s) { auto it = s.s.find("kind"); return it != s.s.end() && it->second == "multi"; }
Curve curveOf(const DeviceState& s, bool amp) {  // the user's own ([y0, [x, y], y1] in the song) or the kind's
  auto it = s.nest.find(amp ? "ac" : "pc");
  if (it != s.nest.end() && it->second.size() == 3 && it->second.at(1).size() == 2)
    return {it->second.at(0).num(), it->second.at(1).at(0).num(), it->second.at(1).at(1).num(), it->second.at(2).num()};
  const Kind& k = kindOf(s);
  return amp ? k.ac : k.pc;
}
void keepCurve(DeviceState& s, bool amp, const Curve& c) {
  s.nest[amp ? "ac" : "pc"] = fm::makeArr({Value::num(c.y0), fm::makeArr({Value::num(c.xm), Value::num(c.ym)}), Value::num(c.y1)});
}
struct FxBox {
  float x0 = 8, x1, y0 = 20, y1;
  explicit FxBox(SkSize z) : x1(z.width() - kTwin - 6), y1(z.height() - 12) {}
  float x(double u) const { return x0 + (float)u * (x1 - x0); }
  float y(double v) const { return y1 - (float)v * (y1 - y0); }
};
SkPathBuilder curvePath(const FxBox& G, const Curve& q) {
  SkPathBuilder p;
  for (int i = 0; i <= 80; ++i) {
    const double t = i / 80., x = 2 * (1 - t) * t * q.xm + t * t, y = (1 - t) * (1 - t) * q.y0 + 2 * (1 - t) * t * q.ym + t * t * q.y1;
    if (i) p.lineTo(G.x(x), G.y(clampd(y, -.05, 1.2))); else p.moveTo(G.x(x), G.y(y));
  }
  return p;
}
void fxPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Kind& K = kindOf(a.s);
  const bool m = multi(a.s);
  FxBox G(z);
  c->drawRect(SkRect::MakeWH(z.width(), z.height()), down(0, z.height(), withAlpha(K.c, .07f), 0));
  for (int i = 1; i < 8; ++i) vline(c, G.x(i / 8.), G.y0, G.y1, stroke(white(.04f), 1));
  for (int i = 1; i < 4; ++i) hline(c, G.y(i / 4.), G.x0, G.x1, stroke(white(.04f), 1));
  area(c, curvePath(G, curveOf(a.s, true)), G.x0, G.x1, G.y1, down(G.y0, G.y1, 0x38dce1f0, 0x05dce1f0), stroke(0x99e6e8f5, 1.3f));
  glow(c, curvePath(G, curveOf(a.s, false)).detach(), K.c, 2);
  text(c, a, m ? "By note (multi)" : K.name, 8, 13, K.c, 10, 0, true);
  text(c, a, m ? "each key its own effect" : "colour: pitch / filter · white: level · double-click resets", z.width() - kTwin, 13, white(.45f), 8.5f, 2);
}
void fxMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // where the effect is, on both curves
  const auto* n = a.heard->last();
  if (!n) return;
  FxBox G(z);
  const double u = a.heard->age(*n) / std::max(.05, a.heard->dur(*n, 2));
  if (u < 0 || u > 1.02) return;
  playline(c, G.x(std::min(1., u)), G.y0, G.y1, .7f);
  if (multi(a.s)) return;
  for (bool amp : {true, false}) {
    const Curve q = curveOf(a.s, amp);
    double t0 = 0, t1 = 1;  // the point of the curve above u
    for (int i = 0; i < 14; ++i) { const double t = (t0 + t1) / 2; (2 * (1 - t) * t * q.xm + t * t < u ? t0 : t1) = t; }
    spot(c, G.x(std::min(1., u)), G.y(clampd((1 - t0) * (1 - t0) * q.y0 + 2 * (1 - t0) * t0 * q.ym + t0 * t0 * q.y1, -.05, 1.2)), 3.2f, amp ? 0xffe6e8f5 : kindOf(a.s).c, 1);
  }
}
void fxHandles(const DeviceDef&, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  if (multi(s)) return;
  FxBox G(z);
  for (bool amp : {true, false}) {
    const Curve C = curveOf(s, amp);
    const double px[3] = {0, C.xm, 1}, py[3] = {C.y0, C.ym, C.y1};
    for (int i = 0; i < 3; ++i) {
      auto h = handle((amp ? "ac" : "pc") + std::to_string(i), G.x(px[i]), G.y(py[i]), amp ? 0xffe6e8f5 : kindOf(s).c,
                      (amp ? "Level " : "Pitch / filter ") + pct(py[i] * 100) + (i == 1 ? " at " + pct(px[i] * 100) : ""), {},
                      [G, amp, i, C](DeviceState& s, SkPoint p, SkPoint) {
                        Curve q = C;
                        const double u = clampd((p.x() - G.x0) / (G.x1 - G.x0), .02, .98), v = clampd((G.y1 - p.y()) / (G.y1 - G.y0), 0, amp ? 1.25 : 1.2);
                        if (i == 0) q.y0 = v; else if (i == 2) q.y1 = v; else { q.xm = u; q.ym = v; }
                        keepCurve(s, amp, q);
                      });
      h.part = amp ? "ac" : "pc";
      o.push_back(std::move(h));
    }
  }
}
bool fxTwice(const DeviceDef&, DeviceState& s, SkSize, SkPoint, std::vector<std::string>& keys) {  // the kind's own curves again
  if (!s.nest.count("pc") && !s.nest.count("ac")) return false;
  s.nest["pc"] = s.nest["ac"] = Value();
  keys = {"pc", "ac"};
  return true;
}

// ================================================================================================= Percussion: what is struck
SkColor percColor(const V& v) {
  const float mat = (float)v("mat", 30), hsv[3] = {30 + mat * 1.6f, .75f, .62f + mat * .002f};
  return SkHSVToColor(hsv);
}
double percWake(const V& v, int k) {  // how much this hit point and mallet wake overtone k
  return std::fabs(std::sin(3.14159265 * (k + 1) * v("pos", .3))) * std::exp(-k * (1 - v("stiff", 45) / 100) * .55) / std::pow(k + 1, .35);
}
void percBody(SkCanvas* c, SkSize z, const V& v) {
  const std::string rt = v.text("rt", "beam");
  const float w = z.width(), h = z.height(), mx = 20, MW = w - 40, yc = h * .55f;
  const SkColor col = percColor(v);
  if (rt == "membrane" || rt == "plate") {
    const float cx = w / 2, cy = h * .56f, R = h * .36f;
    for (int i = 6; i >= 1; --i) {
      const float r = R * i / 6;
      const SkRect q = rt == "membrane" ? SkRect::MakeLTRB(cx - r * 1.5f, cy - r, cx + r * 1.5f, cy + r) : SkRect::MakeLTRB(cx - r * 1.8f, cy - r, cx + r * 1.8f, cy + r);
      const SkPaint f = fill(i == 6 ? col : 0x1f000000), l = stroke(white(.08f), 1);
      if (rt == "membrane") { c->drawOval(q, f); c->drawOval(q, l); } else { c->drawRect(q, f); c->drawRect(q, l); }
    }
  } else {
    const float th = rt == "string" ? 2 : rt == "pipe" || rt == "tube" ? 26 : 16;
    c->drawRect(SkRect::MakeLTRB(mx, yc - th / 2, mx + MW, yc + th / 2), fill(col));
    if (rt == "marimba") c->drawRect(SkRect::MakeXYWH(mx + MW * .3f, yc + th / 2 - 3, MW * .4f, 3), fill(0x59000000));
    if (rt == "pipe" || rt == "tube") for (int i = 0; i < 8; ++i) c->drawRect(SkRect::MakeXYWH(mx + MW * (i + .5f) / 8, yc - 1, 2, 2), fill(white(.25f)));
    if (rt != "string") c->drawRect(SkRect::MakeXYWH(mx, yc - th / 2, MW, 1), fill(white(.25f)));
  }
}
void percPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const float w = z.width(), h = z.height(), mx = 20, MW = w - 40, yc = h * .55f;
  const SkColor col = percColor(v);
  if (!a.under) percBody(c, z, v);
  // the overtones this hit point and mallet wake
  const float px = mx + (float)v("pos", .3) * MW, st = (float)v("stiff", 45), by = h - 10;
  for (int k = 0; k < 6; ++k) {
    const double A = percWake(v, k);
    c->drawRect(SkRect::MakeLTRB(w - 62 + k * 9.f, by - (float)A * 26, w - 56 + k * 9.f, by), fill(withAlpha(col, .55f)));
  }
  const float py = yc - 42 + (1 - st / 100) * 8, grey = 77 + st * 1.5f;
  c->drawLine(px + 18, py - 24, px + 2, py - 2, stroke(0xffcccccc, 2));
  c->drawCircle(px, py, 7, fill(SkColorSetRGB((U8CPU)grey, (U8CPU)grey, (U8CPU)grey)));
  text(c, a, "drag the mallet: left / right hit point, up / down hardness · click to strike", 6, 12, white(.4f), 9);
}
double percTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("decay", 1), .5, 5); }
void percMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // what was struck swings, each overtone fading in its own time
  V v{a.d, a.s};
  const auto* n = a.heard->last();
  const double t = n ? std::max(0., a.heard->age(*n)) : 9, len = std::max(.05, v("decay", 1) / 2);
  const std::string rt = v.text("rt", "beam");
  const float w = z.width(), h = z.height(), mx = 20, MW = w - 40, yc = h * .55f;
  const SkColor col = percColor(v);
  double m[6];
  for (int k = 0; k < 6; ++k) m[k] = percWake(v, k) * std::exp(-t * (1 + k * .8) / len) * std::cos(a.heard->now * (40 + k * 23)) * (n ? .4 + .6 * n->vel : 0);
  if (rt == "membrane" || rt == "plate") {
    const float cx = w / 2, cy = h * .56f, R = h * .36f;
    for (int i = 6; i >= 1; --i) {
      const float r = R * i / 6, up = (float)((m[0] * std::cos(i / 6. * 1.5708) + m[1] * std::sin(i / 6. * 3.1416) + m[2] * std::cos(i / 6. * 4.712)) * 14);
      const float sx = rt == "membrane" ? 1.5f : 1.8f;
      const SkRect q = SkRect::MakeLTRB(cx - r * sx, cy - r + up, cx + r * sx, cy + r + up);
      const SkPaint f = fill(i == 6 ? col : 0x1f000000), l = stroke(white(.08f + .3f * (float)std::exp(-t / len)), 1);
      if (rt == "membrane") { c->drawOval(q, f); c->drawOval(q, l); } else { c->drawRect(q, f); c->drawRect(q, l); }
    }
  } else {
    const float th = rt == "string" ? 2 : rt == "pipe" || rt == "tube" ? 26 : 16;
    SkPathBuilder p;
    for (int i = 0; i <= 60; ++i) {
      double y = 0;
      for (int k = 0; k < 6; ++k) y += m[k] * std::sin(3.14159265 * (k + 1) * i / 60.);
      const SkPoint q{mx + MW * i / 60, yc + (float)y * 14};
      i ? p.lineTo(q) : p.moveTo(q);
    }
    SkPaint b = stroke(col, th);
    b.setStrokeCap(SkPaint::kButt_Cap);
    c->drawPath(p.detach(), b);
  }
  if (t < .25) c->drawCircle(mx + (float)v("pos", .3) * MW, yc, 4 + (float)t * 90, stroke(white(1 - (float)t * 4), 2));
}
void percHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const float MW = z.width() - 40;
  const double pos = v("pos", .3), st = v("stiff", 45);
  o.push_back(handle("m", 20 + (float)pos * MW, z.height() * .55f - 42 + (float)(1 - st / 100) * 8, SK_ColorWHITE,
                     "Hit point " + pct(pos * 100) + " · hardness " + pct(st), {"pos", "stiff"}, [MW, st](DeviceState& s, SkPoint p, SkPoint q) {
                       s.v["pos"] = clampd((p.x() - 20) / MW, .03, .97);
                       s.v["stiff"] = clampd(st - q.y(), 0, 100);
                     }));
}

// ================================================================================================= the amp envelope of Plant and the Sampler
struct Env {
  double a, d, s, r, sc;
  float x0, ax, dx, sx, rx, yt, yb, sy;
  Env(const V& v, SkRect q) {
    a = v("a", .02); d = v("d", .4); s = v("s", .7); r = v("r", .5);
    const double tot = std::max(1.2, (a + d) * 1.15 + .35 + r);
    sc = (q.width() - 16) / tot;
    x0 = q.left() + 8;
    ax = x0 + (float)(a * sc);
    dx = ax + (float)(d * sc);
    sx = dx + (float)(.35 * sc + (tot - (a + d + .35 + r)) * sc * .5);
    rx = std::min(q.right() - 8, sx + (float)(r * sc));
    yt = q.top() + 20;
    yb = q.bottom() - 10;
    sy = yb - (yb - yt) * (float)s;
  }
};
void envMove(SkCanvas* c, const PicArgs& a, SkRect q) {  // where each note is on it
  V v{a.d, a.s};
  Env P(v, q);
  for (const auto& n : a.heard->notes) {
    const double t = a.heard->age(n), l = a.heard->dur(n);
    if (t < 0 || t > l + P.r) continue;
    const double x = t > l ? P.sx + (P.rx - P.sx) * (t - l) / std::max(.001, P.r) : t < P.a ? P.x0 + t * P.sc : t < P.a + P.d ? P.ax + (t - P.a) * P.sc
                   : P.dx + (P.sx - P.dx) * (1 - std::exp(-(t - P.a - P.d)));
    spot(c, (float)x, P.yb - (P.yb - P.yt) * (float)clampd(a.heard->env(n, P.a, P.d, P.s, P.r), 0, 1), 3.4f, SK_ColorWHITE, 1);
  }
}
void envPaint(SkCanvas* c, const PicArgs& a, SkRect q) {
  V v{a.d, a.s};
  Env P(v, q);
  card(c, a, q, kYellow, "AMP", "A" + msText(P.a) + " D" + msText(P.d) + " S" + pct(P.s * 100) + " R" + msText(P.r), kTwin);
  SkPathBuilder p;
  p.moveTo(P.x0, P.yb).cubicTo(P.x0 + (P.ax - P.x0) * .6f, P.yb, P.ax - (P.ax - P.x0) * .1f, P.yt, P.ax, P.yt)
      .cubicTo(P.ax + (P.dx - P.ax) * .15f, P.sy, P.ax + (P.dx - P.ax) * .4f, P.sy, P.dx, P.sy).lineTo(P.sx, P.sy)
      .cubicTo(P.sx + (P.rx - P.sx) * .15f, P.yb, P.sx + (P.rx - P.sx) * .4f, P.yb, P.rx, P.yb);
  area(c, p, P.x0, P.rx, P.yb, down(P.yt, P.yb, withAlpha(kYellow, .31f), withAlpha(kYellow, .02f)), stroke(kYellow, 1.8f));
  vline(c, P.sx, P.yt, P.yb, stroke(white(.12f), 1, true, 2, 3));
}
void envHandles(const V& v, SkRect q, std::vector<PicHandle>& o) {
  Env P(v, q);
  o.push_back(handle("a", P.ax, P.yt, kYellow, "Attack " + msText(P.a), {"a"},
                     [P](DeviceState& s, SkPoint, SkPoint q) { s.v["a"] = clampd(P.a + q.x() / P.sc, .001, 4); }));
  o.push_back(handle("d", P.dx, P.sy, kYellow, "Decay " + msText(P.d) + " · sustain " + pct(P.s * 100), {"d", "s"}, [P](DeviceState& s, SkPoint, SkPoint q) {
    s.v["d"] = clampd(P.d + q.x() / P.sc, .01, 4);
    s.v["s"] = clampd(P.s - q.y() / (P.yb - P.yt), 0, 1);
  }));
  o.push_back(handle("r", P.rx, P.yb, kYellow, "Release " + msText(P.r), {"r"},
                     [P](DeviceState& s, SkPoint, SkPoint q) { s.v["r"] = clampd(P.r + q.x() / P.sc, .01, 6); }));
}

// ================================================================================================= Plant: two waves, filter, LFO, envelope
struct PlantBox {
  SkRect a, b, f, l, e;
  explicit PlantBox(SkSize z) {
    const float g = 4, h = z.height(), x1 = 150, x2 = 336, m = h / 2;
    a = SkRect::MakeLTRB(0, 0, x1, m - g / 2);
    b = SkRect::MakeLTRB(0, m + g / 2, x1, h);
    f = SkRect::MakeLTRB(x1 + g, 0, x2, h * .62f - g / 2);
    l = SkRect::MakeLTRB(x1 + g, h * .62f + g / 2, x2, h);
    e = SkRect::MakeLTRB(x2 + g, 0, z.width(), h);
  }
  float fx(double hz) const { return f.left() + (float)(std::log(hz / 20) / std::log(1000.)) * f.width(); }
  double hz(float x) const { return 20 * std::pow(1000., (x - f.left()) / f.width()); }
  float fy(double db) const { return f.top() + f.height() * (.55f - (float)db / 24 * .45f); }
  float lx(double r) const { return l.left() + 10 + (float)(std::log(r / .05) / std::log(240.)) * (l.width() - 20); }
  float ly(double amt) const { return l.bottom() - 8 - (float)amt / 100 * (l.height() - 24); }
};
double shape(const std::string& w, double x) {
  x -= std::floor(x);
  return w == "sine" ? std::sin(x * 2 * 3.14159265358979) : w == "triangle" ? 1 - 4 * std::fabs(x - .5) : w == "square" ? (x < .5 ? 1 : -1) : 1 - 2 * x;
}
void plantPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  PlantBox G(z);
  const double morph = v("morph", .3), det = v("det", 18), cut = v("cut", 2400), res = v("res", 1.2), fenv = v("fenv", 40);
  const int nv = std::max(1, (int)std::lround(v("uni", 5)));
  for (int k = 0; k < 2; ++k) {
    const SkRect r = k ? G.b : G.a;
    const SkColor col = k ? kPink : kCyan;
    const double lv = k ? morph : 1 - morph;
    const std::string wv = v.text(k ? "w2" : "w1", "sawtooth");
    card(c, a, r, col, k ? "OSC B" : "OSC A", (wv == "sawtooth" ? "saw" : wv) + "  " + pct(lv * 100));
    const float A = r.height() * .3f * (.25f + .75f * (float)lv), yc = r.top() + r.height() * .58f;
    for (int u = nv - 1; u >= 0; --u) {
      const double off = nv == 1 ? 0 : (u / (nv - 1.) * 2 - 1) * det / 60 * .12;
      SkPathBuilder p;
      for (float x = 0; x <= r.width() - 6; x += 1.5f) {
        const float y = yc - (float)shape(wv, x / r.width() * 2 + off) * A;
        if (x > 0) p.lineTo(r.left() + x, y); else p.moveTo(r.left(), y);
      }
      if (u) c->drawPath(p.detach(), stroke(withAlpha(col, .22f), 1)); else glow(c, p.detach(), col, 1.6f);
    }
    if (!k && v("fm", 0) > 0) text(c, a, "FM " + pct(v("fm", 0)) + " x " + fmt("%.1f", v("ratio", 2)), r.left() + 6, r.bottom() - 4, withAlpha(col, .7f), 8);
    c->drawRect(SkRect::MakeLTRB(r.right() - 4, r.bottom() - (r.height() - 16) * (float)lv, r.right() - 1, r.bottom()), fill(withAlpha(col, .85f)));
  }
  {
    card(c, a, G.f, kGreen, "FILTER", hzText(cut) + " · Q " + fmt("%.1f", res));
    c->save();
    c->clipRect(G.f);
    auto line = [&](double fc) {
      SkPathBuilder p;
      for (float x = G.f.left(); x <= G.f.right(); x += 2) {
        const double q = G.hz(x) / fc, m = 1 / std::sqrt((1 - q * q) * (1 - q * q) + (q / res) * (q / res));
        const float y = std::clamp(G.fy(20 * std::log10(std::max(1e-6, m))), G.f.top() + 4, G.f.bottom() + 4);
        if (x > G.f.left()) p.lineTo(x, y); else p.moveTo(x, y);
      }
      return p;
    };
    const double top = std::min(18000., cut * std::pow(2., fenv / 100 * 5));
    if (fenv > 0) {  // Bloom: where the filter opens to when a note starts
      c->drawPath(line(top).detach(), stroke(withAlpha(kGreen, .28f), 1, true));
      c->drawRect(SkRect::MakeLTRB(G.fx(cut), G.f.bottom() - 6, G.fx(top), G.f.bottom() - 3), fill(withAlpha(kGreen, .3f)));
    }
    area(c, line(cut), G.f.left(), G.f.right(), G.f.bottom(), down(G.f.top(), G.f.bottom(), withAlpha(kGreen, .33f), withAlpha(kGreen, .02f)), stroke(kGreen, 1.7f));
    c->restore();
  }
  {
    const double rate = v("lfo", .3), amt = v("lamt", 15);
    card(c, a, G.l, kViolet, "LFO > TONE", fmt("%.2f Hz · ", rate) + pct(amt));
    SkPathBuilder p;
    const float yc = G.l.top() + G.l.height() * .62f, A = (float)amt / 100 * G.l.height() * .3f;
    for (float x = 0; x <= G.l.width(); x += 1.5f) {
      const float y = yc - (float)std::sin(x / G.l.width() * clampd(rate, .25, 6) * 2 * 3.14159265) * A;
      if (x > 0) p.lineTo(G.l.left() + x, y); else p.moveTo(G.l.left(), y);
    }
    glow(c, p.detach(), kViolet, 1.5f);
  }
  envPaint(c, a, G.e);
}
void plantMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  PlantBox G(z);
  const double t = std::max(0., a.heard->age(*n)), lfo = std::sin(a.heard->now * v("lfo", .3) * 2 * 3.14159265), amt = v("lamt", 15) / 100, res = v("res", 1.2);
  const float l = (float)a.heard->env(v("a", .02), v("d", .4), v("s", .7), v("r", .5));
  // the filter as it is now
  const double fc = clampd(v("cut", 2400) * std::pow(2., v("fenv", 40) / 100 * 5 * std::exp(-t / std::max(.03, v("d", .4) / 2)) + lfo * amt * 2), 20, 18000);
  SkPathBuilder p;
  for (float x = G.f.left(); x <= G.f.right(); x += 3) {
    const double q = G.hz(x) / fc, m = 1 / std::sqrt((1 - q * q) * (1 - q * q) + (q / res) * (q / res));
    const float y = std::clamp(G.fy(20 * std::log10(std::max(1e-6, m))), G.f.top() + 4, G.f.bottom() + 4);
    if (x > G.f.left()) p.lineTo(x, y); else p.moveTo(x, y);
  }
  c->save();
  c->clipRect(G.f);
  c->drawPath(p.detach(), stroke(white(.25f + .65f * l), 1.6f));
  c->restore();
  // the slow wave, and how loud both oscillators are
  const double turn = a.heard->now * v("lfo", .3), f = turn - std::floor(turn), cyc = clampd(v("lfo", .3), .25, 6);
  const float A = (float)amt * G.l.height() * .3f;
  spot(c, G.l.left() + G.l.width() * (float)(f / std::max(1., cyc)), G.l.top() + G.l.height() * .62f - (float)std::sin(f * 2 * 3.14159265 * std::min(1., cyc)) * A, 3, kViolet, 1);
  for (int k = 0; k < 2; ++k) {
    const SkRect r = k ? G.b : G.a;
    c->drawRect(r, fill(withAlpha(k ? kPink : kCyan, .1f * l * (float)(k ? v("morph", .3) : 1 - v("morph", .3)))));
  }
  envMove(c, a, G.e);
}
void plantHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  PlantBox G(z);
  const double morph = v("morph", .3), det = v("det", 18), cut = v("cut", 2400), res = v("res", 1.2);
  for (int k = 0; k < 2; ++k) {
    const SkRect r = k ? G.b : G.a;
    const float top = r.top() + 18, H = r.height() - 26, W = r.width() - 26;
    o.push_back(handle(k ? "oscB" : "oscA", r.left() + 9 + (float)(det / 60) * W, top + (float)(1 - (k ? morph : 1 - morph)) * H, k ? kPink : kCyan,
                       (k ? "B " : "A ") + pct((k ? morph : 1 - morph) * 100) + " · width " + fmt("%.0f ct", det), {"morph", "det"},
                       [=](DeviceState& s, SkPoint p, SkPoint) {
                         const double lv = clampd(1 - (p.y() - top) / H, 0, 1);
                         s.v["morph"] = k ? lv : 1 - lv;
                         s.v["det"] = clampd((p.x() - r.left() - 9) / W * 60, 0, 60);
                       }));
  }
  o.push_back(handle("f", G.fx(cut), std::clamp(G.fy(20 * std::log10(res)), G.f.top() + 8, G.f.bottom() - 8), kGreen,
                     hzText(cut) + " · reso " + fmt("%.1f", res), {"cut", "res"}, [G](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["cut"] = clampd(G.hz(p.x()), 60, 18000);
                       s.v["res"] = clampd(std::pow(10., (.55 - (p.y() - G.f.top()) / G.f.height()) * 24 / .45 / 20), .1, 15);
                     }));
  o.push_back(handle("l", G.lx(clampd(v("lfo", .3), .05, 12)), G.ly(v("lamt", 15)), kViolet, "LFO " + fmt("%.2f Hz · ", v("lfo", .3)) + pct(v("lamt", 15)),
                     {"lfo", "lamt"}, [G](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["lfo"] = clampd(.05 * std::pow(240., (p.x() - G.l.left() - 10) / (G.l.width() - 20)), .05, 12);
                       s.v["lamt"] = clampd((G.l.bottom() - 8 - p.y()) / (G.l.height() - 24) * 100, 0, 100);
                     }));
  envHandles(v, G.e, o);
}
// the wheel, as in the web app: Bloom on the filter, Sustain on the envelope, depth on the LFO, Voices on the waves
bool plantWheel(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, float dy, std::vector<std::string>& keys) {
  PlantBox G(z);
  const char* k = G.f.contains(p.x(), p.y()) ? "fenv" : G.e.contains(p.x(), p.y()) ? "s" : G.l.contains(p.x(), p.y()) ? "lamt" : "uni";
  const double was = V{d, s}(k, 0), u = dy * .003;
  const double now = !std::strcmp(k, "uni") ? clampd(std::lround(was) + (dy > 0 ? 1 : -1), 1, 7) : !std::strcmp(k, "s") ? clampd(was + u, 0, 1) : clampd(was + u * 100, 0, 100);
  if (now == was) return false;
  s.v[k] = now;
  keys = {k};
  return true;
}
bool plantTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {  // the next wave
  PlantBox G(z);
  const char* k = G.a.contains(p.x(), p.y()) ? "w1" : G.b.contains(p.x(), p.y()) ? "w2" : nullptr;
  if (!k) return false;
  static const char* L[4] = {"sine", "triangle", "sawtooth", "square"};
  const std::string was = V{d, s}.text(k, "sawtooth");
  int i = 2;
  for (int j = 0; j < 4; ++j) if (was == L[j]) i = j;
  s.s[k] = L[(i + 1) % 4];
  keys = {std::string("c:") + k};
  return true;
}

// ================================================================================================= Sampler: the sample and the amp envelope
constexpr float kSampleW = 300;
struct SampleBox {
  SkRect w, e;
  explicit SampleBox(SkSize z) : w(SkRect::MakeWH(kSampleW, z.height())), e(SkRect::MakeLTRB(kSampleW + 4, 0, z.width(), z.height())) {}
  float x(double u) const { return w.left() + 6 + (float)u * (w.width() - 12); }
  double u(float x) const { return clampd((x - w.left() - 6) / (w.width() - 12), 0, 1); }
};
// one low / high pair per column
const std::vector<float>& sampleShape(const std::string& id, int cols) {
  const std::vector<int16_t>* mm = !id.empty() && id[0] != '@' && gSample ? gSample(id) : nullptr;
  const std::string key = "smp|" + id + fmt("|%d|%d", cols, mm ? (int)mm->size() : -1);
  return memo<std::vector<float>>(key, [&] {
    std::vector<float> o((size_t)cols * 2, 0.f);
    if (mm && mm->size() >= 2) {
      const size_t n = mm->size() / 2;
      for (int i = 0; i < cols; ++i)
        for (size_t k = i * n / cols, e = std::max(k + 1, (i + 1) * n / cols); k < e && k < n; ++k) {
          o[i * 2] = std::min(o[i * 2], (*mm)[k * 2] / 32767.f);
          o[i * 2 + 1] = std::max(o[i * 2 + 1], (*mm)[k * 2 + 1] / 32767.f);
        }
    } else if (!id.empty() && id[0] == '@') {
      const auto d = sound::builtInSample(id, 11025);
      for (size_t i = 0; i < d.size(); ++i) {
        const size_t q = std::min<size_t>(cols - 1, i * cols / d.size());
        o[q * 2] = std::min(o[q * 2], d[i]);
        o[q * 2 + 1] = std::max(o[q * 2 + 1], d[i]);
      }
    }
    return o;
  });
}
bool grains(const V& v) { return v.text("mode", "classic") == "grain"; }
void samplerPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SampleBox G(z);
  const std::string mode = v.text("mode", "classic"), id = v.text("buf", "@choir");
  const int cols = (int)(G.w.width() - 12);
  const auto& m = sampleShape(id, cols);
  const float mid = G.w.centerY(), A = (G.w.height() / 2 - 18);
  SkPathBuilder p;
  float peak = 0;
  for (int i = 0; i < cols; ++i) {
    peak = std::max({peak, m[i * 2 + 1], -m[i * 2]});
    p.moveTo(G.w.left() + 6.5f + i, mid - m[i * 2 + 1] * A - .4f).lineTo(G.w.left() + 6.5f + i, mid - m[i * 2] * A + .4f);
  }
  c->drawPath(p.detach(), stroke(withAlpha(kGreen, .85f), 1));
  if (peak <= 0) text(c, a, "no sound in this sample", G.w.centerX(), mid - 6, white(.45f), 9, 1);
  if (grains(v)) {
    const float x = G.x(v("pos", .3)), sw = (float)v("spray", 15) / 100 * .4f * (G.w.width() - 12);
    c->drawRect(SkRect::MakeLTRB(std::max(G.x(0), x - sw / 2), 0, std::min(G.x(1), x + sw / 2), G.w.height()), fill(0x334cc9f0));
    const int n = std::min(40, (int)v("dens", 18));  // the grains: how many, how long, how far around the position
    for (int i = 0; i < n; ++i) {
      const double r = std::fmod(std::fabs(std::sin(i * 12.9898 + 4.1) * 43758.5453), 1.);
      c->drawCircle((float)clampd(x + (r - .5) * sw, G.x(0), G.x(1)), G.w.height() * (.18f + std::fmod(i * .37f, .66f)), 1.5f + (float)v("size", .09) * 14, fill(withAlpha(0xff8fe3ff, .35f + .4f * (float)r)));
    }
    text(c, a, "position · spray", 8, 12, kCyan, 9, 0, true);
  } else {
    const float x0 = G.x(std::min(v("start", 0), v("end", 1))), x1 = G.x(std::max(v("start", 0), v("end", 1)));
    c->drawRect(SkRect::MakeLTRB(0, 0, x0, G.w.height()), fill(0x8c000000));
    c->drawRect(SkRect::MakeLTRB(x1, 0, G.w.right(), G.w.height()), fill(0x8c000000));
    const bool loop = mode == "classic" && v.text("loop", "1") != "0";
    c->drawRect(SkRect::MakeLTRB(x0, 0, x1, G.w.height()), fill(loop ? 0x1af5c84c : 0x0affffff));
    text(c, a, loop ? "loops between the markers" : "plays from start to end", G.w.centerX(), G.w.height() - 5, white(.5f), 9, 1);
    if (v("rev", 0) >= .5 || v.text("rev", "0") == "1") text(c, a, "backwards", G.w.centerX(), 12, white(.5f), 9, 1);
  }
  envPaint(c, a, G.e);
}
double samplerTail(const DeviceDef& d, const DeviceState& s) {
  V v{d, s};
  return clampd(std::max(v("r", .5) + .1, v.text("mode", "classic") == "oneshot" ? picSeconds(v.text("buf", "@choir")) : 0), .25, 8);
}
void samplerMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // where each note is in the sample; the grains
  V v{a.d, a.s};
  SampleBox G(z);
  const std::string mode = v.text("mode", "classic");
  const double D = picSeconds(v.text("buf", "@choir")), s0 = std::min(v("start", 0), v("end", 1)), s1 = std::max(v("start", 0), v("end", 1));
  const bool back = v("rev", 0) >= .5 || v.text("rev", "0") == "1", loop = mode == "classic" && v.text("loop", "1") != "0";
  for (const auto& n : a.heard->notes) {
    const double t = a.heard->age(n), len = a.heard->dur(n), l = mode == "oneshot" ? 1 : a.heard->env(n, v("a", .02), v("d", .4), v("s", .7), v("r", .5));
    if (t < 0 || l < .01) continue;
    if (grains(v)) {
      if (&n != a.heard->last()) continue;
      const double dens = std::max(1., v("dens", 18)), pos = v("pos", .3) + v("scan", 0) / 100 * t * .1;
      const float sw = (float)v("spray", 15) / 100 * .4f * (G.w.width() - 12);
      for (int i = 0; i < std::min(40, (int)dens); ++i) {
        const double r = std::sin(i * 12.9898 + std::floor(a.heard->now * dens / 4) * 78.233) * 43758.5453, q = r - std::floor(r);
        c->drawCircle((float)clampd(G.x(pos) + (q - .5) * sw, G.x(0), G.x(1)), G.w.height() * (.18f + std::fmod(i * .37f, .66f)), 2 + (float)v("size", .09) * 14, fill(withAlpha(0xffd8f6ff, (.35f + .6f * (float)q) * (float)l)));
      }
      continue;
    }
    if (D <= 0 || s1 - s0 < 1e-4) continue;
    double u = t * std::pow(2., (n.pitch - 60 + v("tune", 0)) / 12) / D;
    if (loop) u = std::fmod(u, s1 - s0);
    if (u > s1 - s0 || (mode != "oneshot" && t > len + v("r", .5))) continue;
    playline(c, G.x(back ? s1 - u : s0 + u), 0, G.w.height(), .3f + .6f * (float)std::min(1., l * 1.5));
  }
  if (mode != "oneshot" || a.heard->last()) envMove(c, a, G.e);
}
void samplerHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SampleBox G(z);
  auto mark = [&](const char* id, double at, float y, const char* name, SkColor col) {
    const std::string k = id;
    auto set = [G, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = G.u(p.x()); };
    PicHandle l = handle(k + "-line", G.x(at), 0, col, name + pct(at * 100), {k}, set);
    l.look = PicHandle::Line;
    l.y1 = z.height();
    l.reach = 6;
    o.push_back(l);
    PicHandle h = handle(k, G.x(at), y, col, name + pct(at * 100), {k}, set);
    h.look = PicHandle::Bright;
    o.push_back(h);
  };
  if (grains(v)) {
    const double pos = v("pos", .3), spray = v("spray", 15);
    o.push_back(handle("p", G.x(pos), z.height() / 2, kCyan, "Position " + pct(pos * 100) + " · spray " + pct(spray), {"pos", "spray"},
                       [G, spray](DeviceState& s, SkPoint p, SkPoint q) {
                         s.v["pos"] = G.u(p.x());
                         s.v["spray"] = clampd(spray - q.y(), 0, 100);
                       }));
  } else {
    mark("start", v("start", 0), 8, "Start ", kYellow);
    mark("end", v("end", 1), z.height() - 8, "End ", kYellow);
  }
  envHandles(v, G.e, o);
}

// ================================================================================================= Wavetable: the frames, the wave now, its overtones
struct WaveBox {
  float WL, H0 = 16, Hb, w, h;
  explicit WaveBox(SkSize z) : WL(z.width() * .62f), Hb(z.height() - 14), w(z.width()), h(z.height()) {}
  float x(double pos) const { return 8 + (float)pos * (WL - 16); }
  float y(double cut) const { return h - 14 - (float)(std::log(cut / 60) / std::log(300.)) * (h - 34); }
};
SkPathBuilder wavePath(const std::vector<float>& W, float x, float y, float w, float amp) {
  SkPathBuilder p;
  const int n = (int)W.size();
  for (int k = 0; k <= n; k += 2) {
    const float X = x + w * k / n, Y = y - W[k % n] * amp;
    if (k) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  return p;
}
const char* tableName(const std::string& k) {
  static const std::map<std::string, const char*> N = {{"basic", "Basic shapes"}, {"pwm", "Analog PWM"}, {"vowel", "Vowels"}, {"sweep", "Filter sweep"},
      {"bell", "Digital bells"}, {"organ", "Drawbar organ"}, {"metal", "Metal"}, {"growl", "Growl"}, {"glass", "Glass"}, {"strings", "Strings"},
      {"sync", "Hard sync"}, {"digital", "Digital edge"}};
  auto it = N.find(k);
  return it == N.end() ? "Your own table" : it->second;
}
void wavePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  WaveBox G(z);
  const std::string wt = v.text("wt", "basic");
  const auto& T = sound::wavetable(wt);
  const int F = (int)T.w.size();
  const double pos = clampd(v("pos", .2), 0, 1), fp = pos * (F - 1), cut = v("cut", 6000);
  const float dx = (G.WL - 70) / (F - 1) * .45f, dy = (G.Hb - G.H0 - 58) / (F - 1), W = G.WL - 16 - dx * (F - 1);
  for (int i = F - 1; i >= 0; --i) {
    const float isNear = (float)std::max(0., 1 - std::fabs(fp - i)), ox = 8 + i * dx, oy = G.Hb - 8 - i * dy;
    SkPath p = wavePath(T.w[i], ox, oy, W, 22).detach();
    SkPathBuilder under(p);
    under.lineTo(ox + W, oy + 3).lineTo(ox, oy + 3).close();
    c->drawPath(under.detach(), fill(0xe007080c));
    const float hsv[3] = {(float)(215 + i * 8), isNear > 0 ? .7f : .35f, isNear > 0 ? .95f : .6f};
    const SkColor col = SkHSVToColor(hsv);
    if (isNear > 0) glow(c, p, withAlpha(col, .45f + isNear * .55f), 1.2f + isNear * 1.3f); else c->drawPath(p, stroke(withAlpha(col, .4f), 1));
  }
  // how far the LFO and the envelope move it
  const double l0 = clampd(pos - v("lamt", 0) / 200 + std::min(0., v("penv", 0) / 100), 0, 1), l1 = clampd(pos + v("lamt", 0) / 200 + std::max(0., v("penv", 0) / 100), 0, 1);
  c->drawRect(SkRect::MakeLTRB(G.x(l0), G.H0 - 1, std::max(G.x(l1), G.x(l0) + 2), G.H0 + 2), fill(0x664cc9f0));
  const int i0 = (int)fp, i1 = std::min(F - 1, i0 + 1);
  const float fr = (float)(fp - i0), rx = G.WL + 6, rw = G.w - rx - 8;
  std::vector<float> now(T.w[i0].size());
  for (size_t k = 0; k < now.size(); ++k) now[k] = T.w[i0][k] * (1 - fr) + T.w[i1][k] * fr;
  c->drawRect(SkRect::MakeXYWH(rx + .5f, G.H0 + .5f, rw, 56), stroke(white(.1f), 1));
  hline(c, G.H0 + 28, rx, rx + rw, stroke(white(.07f), 1));
  if (!a.under) glow(c, wavePath(now, rx, G.H0 + 28, rw, 24).detach(), kCyan, 2);
  const float top = G.H0 + 64, room = G.Hb - top - 14;
  c->drawRect(SkRect::MakeLTRB(rx + .5f, top + .5f, rx + rw, G.Hb), stroke(white(.1f), 1));
  text(c, a, "HARMONICS", rx + 3, top + 10, white(.35f), 8);
  for (int n = 1; n <= 28; ++n) {
    const float A = std::fabs(T.a[i0][n]) * (1 - fr) + std::fabs(T.a[i1][n]) * fr, hh = std::min(1.f, A * 2.6f) * room;
    const float hsv[3] = {200.f + n * 3, .65f, .9f};
    c->drawRect(SkRect::MakeLTRB(rx + (n - 1) * rw / 28 + 1, G.Hb - hh, rx + n * rw / 28 - 1, G.Hb), fill(SkHSVToColor(hsv)));
  }
  vline(c, G.x(pos), G.H0, G.Hb, stroke(white(.18f), 1, true));
  hline(c, std::clamp(G.y(cut), 10.f, G.h - 8), 8, G.WL, stroke(white(.18f), 1, true));
  text(c, a, std::string(tableName(wt)) + " · position " + pct(pos * 100), 8, 11, white(.6f), 9);
  text(c, a, "drag: left / right position, up / down cutoff · " + hzText(cut), 8, G.h - 3, white(.4f), 8);
}
void waveMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the wave as the LFO and the envelope move it
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  WaveBox G(z);
  const auto& T = sound::wavetable(v.text("wt", "basic"));
  const int F = (int)T.w.size();
  const double t = std::max(0., a.heard->age(*n));
  const double pos = clampd(v("pos", .2) + v("lamt", 0) / 200 * std::sin(2 * 3.14159265 * v("lfoRate", .4) * t) + v("penv", 0) / 100 * std::exp(-t * 3 / std::max(.02, v("pd", .5))), 0, 1), fp = pos * (F - 1);
  const int i0 = (int)fp, i1 = std::min(F - 1, i0 + 1);
  const float fr = (float)(fp - i0), rx = G.WL + 6, rw = G.w - rx - 8, l = (float)a.heard->env(v("a", .01), v("d", .3), v("s", .7), v("r", .3));
  std::vector<float> now(T.w[i0].size());
  for (size_t k = 0; k < now.size(); ++k) now[k] = T.w[i0][k] * (1 - fr) + T.w[i1][k] * fr;
  glow(c, wavePath(now, rx, G.H0 + 28, rw, 6 + 18 * l).detach(), kCyan, 2);
  const float dx = (G.WL - 70) / (F - 1) * .45f, dy = (G.Hb - G.H0 - 58) / (F - 1), W = G.WL - 16 - dx * (F - 1);
  c->drawPath(wavePath(now, 8 + (float)fp * dx, G.Hb - 8 - (float)fp * dy, W, 22).detach(), stroke(white(.25f + .7f * l), 2));
  spot(c, G.x(pos), G.H0 + .5f, 3, kCyan, 1);
}
void waveHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  WaveBox G(z);
  const double pos = clampd(v("pos", .2), 0, 1), cut = v("cut", 6000);
  o.push_back(handle("p", G.x(pos), std::clamp(G.y(cut), 10.f, G.h - 8), kCyan, "Position " + pct(pos * 100) + " · tone " + hzText(cut), {"pos", "cut"},
                     [G](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["pos"] = clampd((p.x() - 8) / (G.WL - 16), 0, 1);
                       s.v["cut"] = clampd(60 * std::pow(300., (G.h - 14 - p.y()) / (G.h - 34)), 60, 18000);
                     }));
}

// ================================================================================================= Venom: two tables and the filter
constexpr SkColor kLime = 0xffb6ff3c, kHot = 0xffff4fa3;
struct VenomBox {
  SkRect osc[2], f;
  explicit VenomBox(SkSize z) {
    const float w = z.width() * .32f, h = z.height();
    osc[0] = SkRect::MakeXYWH(4, 0, w - 8, h);
    osc[1] = SkRect::MakeXYWH(w + 4, 0, w - 8, h);
    f = SkRect::MakeLTRB(2 * w + 2, 0, z.width(), h);
  }
  float px(int k, double pos) const { return osc[k].left() + 4 + (float)pos * (osc[k].width() - 8); }
  float fx(double hz) const { return f.left() + (float)(std::log(hz / 20) / std::log(1000.)) * f.width(); }
  double hz(float x) const { return 20 * std::pow(1000., (x - f.left()) / f.width()); }
  float fy(double r) const { return 14 + (float)(1 - r) * (f.height() - 28); }
};
const char* const kVenomTables[16] = {"Basic Shapes", "Analog PWM", "Dubstep Growl", "Reese Comb", "Hoover Sync", "FM Digital", "Wavefold", "Metal Bell",
                                      "Vowels AEIOU", "Saw Stack", "Grit Noise", "Screech", "Bite", "Talk Box", "Sub Bass", "Square Pulse"};
const char* const kVenomFilters[7] = {"Ladder 24", "Low-pass 12", "High-pass 12", "Band-pass", "Notch", "Comb", "Formant"};
int pick(const V& v, const char* k, int d) {  // a choice kept as a number
  auto it = v.s.s.find(k);
  return it != v.s.s.end() && !it->second.empty() ? std::atoi(it->second.c_str()) : (int)v(k, d);
}
double venomGain(int ft, double x, double fc, double res) {
  const double r = x / fc, q = std::max(.55, res * 9 + .55), lp = 1 / std::sqrt((1 - r * r) * (1 - r * r) + (r / q) * (r / q));
  switch (ft) {
    case 0: return 1 / std::sqrt(1 + std::pow(r, 8)) * (1 + res * 3.9 * std::exp(-std::pow(std::log(r) / .18, 2))) * .9;
    case 1: return lp;
    case 2: return lp * r * r;
    case 3: return lp * r / q;
    case 4: return std::fabs(1 - r * r) * lp;
    case 5: return .35 + .9 * std::pow(std::fabs(std::cos(3.14159265 * r)), 1 + res * 3);
    default: {
      const double p = std::exp(-std::pow(std::log(r * 1.3) / .45, 2)), k = std::exp(-std::pow(std::log(r * .55) / .4, 2));
      return .08 + p * (.8 + res) + k * (.6 + res * .6);
    }
  }
}
void venomPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  VenomBox G(z);
  for (int k = 0; k < 2; ++k) {
    const SkRect r = G.osc[k];
    const SkColor col = k ? kHot : kLime;
    const int ti = std::max(0, pick(v, k ? "bw" : "aw", 0));  // 16 and up: the song's own
    const double pos = clampd(v(k ? "bp" : "ap", .5), 0, 1);
    const bool on = !k || v("bl", 0) > 0 || pick(v, "awm", 0) == 1;
    const auto& T = sound::venomTable(ti);
    const int F = (int)T.w.size();
    const float dx = (r.width() - 34) / (F - 1) * .55f, W = r.width() - dx * (F - 1) - 2, dy = (r.height() - 62) / (F - 1), amp = std::min(20.f, r.height() * .13f);
    for (int i = F - 1; i >= 0; --i) {
      const float isNear = (float)std::max(0., 1 - std::fabs(pos * (F - 1) - i)), ox = r.left() + i * dx, oy = r.bottom() - 24 - i * dy, dim = on ? 1 : .4f;
      SkPath p = wavePath(T.w[i], ox, oy, W, amp).detach();
      SkPathBuilder under(p);
      under.lineTo(ox + W, oy + 3).lineTo(ox, oy + 3).close();
      c->drawPath(under.detach(), fill(0xe607080c));
      if (isNear > 0) glow(c, p, withAlpha(col, dim * (.55f + isNear * .45f)), 1 + isNear); else c->drawPath(p, stroke(white(.16f * dim), 1));
    }
    vline(c, G.px(k, pos), 16, r.bottom(), stroke(white(.22f), 1, true));
    text(c, a, std::string(k ? "OSC B · " : "OSC A · ") + (ti < 16 ? kVenomTables[ti] : "Your own table"), r.left() + 2, 11, withAlpha(col, on ? 1 : .5f), 9);
    if (!on) text(c, a, "level 0", r.right() - 2, 24, white(.35f), 8, 2);
  }
  vline(c, G.osc[1].left() - 4, 6, z.height() - 6, stroke(white(.08f), 1));
  const int ft = std::clamp(pick(v, "ft", 0), 0, 6);
  const double fc = v("fc", 2000), res = v("fr", .2);
  for (double f : {100., 1000., 10000.}) {
    vline(c, G.fx(f), 0, z.height(), stroke(white(.05f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.fx(f) + 2, z.height() - 3, white(.25f), 8);
  }
  SkPathBuilder p;
  for (float x = G.f.left(); x <= G.f.right(); x += 2) {
    const double db = clampd(20 * std::log10(std::max(1e-4, venomGain(ft, G.hz(x), fc, res))), -30, 18);
    const float y = std::clamp(z.height() * .82f - (float)db / 48 * z.height() * .9f, 16.f, z.height());
    if (x > G.f.left()) p.lineTo(x, y); else p.moveTo(x, y);
  }
  area(c, p, G.f.left(), G.f.right(), z.height(), down(0, z.height(), withAlpha(kCyan, .5f), withAlpha(kCyan, .03f)), stroke(kCyan, 2));
  vline(c, G.fx(fc), 16, z.height(), stroke(white(.2f), 1, true));
  hline(c, G.fy(res), G.f.left(), G.f.right(), stroke(white(.2f), 1, true));
  text(c, a, std::string(kVenomFilters[ft]) + " · " + hzText(fc), G.f.left() + 4, 11, white(.6f), 9);
}
double venomTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("r1", .2) + .1, .25, 5); }
void venomMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // both waves and the filter glow as loud as the sound is
  V v{a.d, a.s};
  VenomBox G(z);
  const float l = (float)a.heard->env(v("a1", .003), v("d1", .3), v("s1", .8), v("r1", .15));
  if (l < .01f) return;
  const int ft = std::clamp(pick(v, "ft", 0), 0, 6);
  const double fc = v("fc", 2000), res = v("fr", .2);
  for (int k = 0; k < 2; ++k) {
    if (k && !(v("bl", 0) > 0 || pick(v, "awm", 0) == 1)) continue;
    const double pos = clampd(v(k ? "bp" : "ap", .5), 0, 1);
    const auto& T = sound::venomTable(std::max(0, pick(v, k ? "bw" : "aw", 0)));
    const int F = (int)T.w.size(), i = (int)std::lround(pos * (F - 1));
    const SkRect r = G.osc[k];
    const float dx = (r.width() - 34) / (F - 1) * .55f, W = r.width() - dx * (F - 1) - 2, dy = (r.height() - 62) / (F - 1), amp = std::min(20.f, r.height() * .13f);
    c->drawPath(wavePath(T.w[i], r.left() + i * dx, r.bottom() - 24 - i * dy, W, amp * (1 + .35f * l)).detach(), stroke(white(.8f * l), 2));
  }
  SkPathBuilder p;
  for (float x = G.f.left(); x <= G.f.right(); x += 3) {
    const double db = clampd(20 * std::log10(std::max(1e-4, venomGain(ft, G.hz(x), fc, res))), -30, 18);
    const float y = std::clamp(z.height() * .82f - (float)db / 48 * z.height() * .9f, 16.f, z.height());
    if (x > G.f.left()) p.lineTo(x, y); else p.moveTo(x, y);
  }
  area(c, p, G.f.left(), G.f.right(), z.height(), fill(withAlpha(kCyan, .3f * l)), stroke(white(.75f * l), 2));
}
void venomHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  VenomBox G(z);
  for (int k = 0; k < 2; ++k) {
    const std::string key = k ? "bp" : "ap";
    const double pos = clampd(v(key.c_str(), .5), 0, 1);
    auto set = [G, k, key](DeviceState& s, SkPoint p, SkPoint) { s.v[key] = clampd((p.x() - G.osc[k].left() - 4) / (G.osc[k].width() - 8), 0, 1); };
    const std::string tag = std::string("Wave ") + (k ? "B" : "A") + " position " + pct(pos * 100);
    PicHandle l = handle(key + "-line", G.px(k, pos), 16, k ? kHot : kLime, tag, {key}, set);
    l.look = PicHandle::Line;
    l.y1 = z.height();
    l.reach = 8;
    o.push_back(l);
    PicHandle h = handle(key, G.px(k, pos), z.height() - 9, k ? kHot : kLime, tag, {key}, set);
    h.look = PicHandle::Bright;
    o.push_back(h);
  }
  const double fc = v("fc", 2000), res = v("fr", .2);
  o.push_back(handle("f", G.fx(fc), G.fy(res), kCyan, hzText(fc) + " · reso " + pct(res * 100), {"fc", "fr"}, [G](DeviceState& s, SkPoint p, SkPoint) {
    s.v["fc"] = clampd(G.hz(p.x()), 20, 20000);
    s.v["fr"] = clampd(1 - (p.y() - 14) / (G.f.height() - 28), 0, 1);
  }));
}

// ================================================================================================= Bounce: the ball's way and what it strikes
struct BallBox {
  float L = 16, R, T = 24, K, gx, y0, y1;
  explicit BallBox(SkSize z) : R(z.width() - 34), K(z.height() - 26), gx(z.width() - 16), y0(T + 12), y1(K - 16) {}
  float x(double u) const { return L + (float)u * (R - L); }
  float y(double h) const { return K - 4 - (float)h * (K - 14 - T); }
};
const char* const kMats[5] = {"w", "g", "m", "s", "d"};
const char* const kMatNames[5] = {"Wood", "Glass", "Metal", "String", "Drum"};
void ballPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  BallBox G(z);
  static const SkColor C[5][2] = {{0xffd98b4a, 0xff6b3d1c}, {0xff8fe3ff, 0xff2b6f87}, {0xffd8dde6, 0xff5d6470}, {0xffffe08a, 0xff8a6a1c}, {0xffff8f7a, 0xff7a2d22}};
  int mi = 0;
  const std::string mat = v.text("mat", "w"), sync = v.text("sync", "off"), mode = v.text("bmode", "free");
  for (int i = 0; i < 5; ++i) if (mat == kMats[i]) mi = i;
  const auto B = sound::ball(a.s.v, sync, mode, picTempo());
  // time runs to the right: the first bounces, at least two seconds, at most six
  const double span = clampd(B.end / B.sp, 1, 6), beat = 60 / picTempo();
  for (double t = beat; t < span; t += beat) vline(c, G.x(t / span), G.T, G.K, stroke(white(.05f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 260; ++i) {
    const double t = i / 260. * span * B.sp;
    if (t > B.end) break;
    const float X = G.x(i / 260.), Y = G.y(B.y(t));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  glow(c, p.detach(), withAlpha(0xffffd27a, .8f), 1.4f);
  // the struck thing: bars, a string or a skin; each landing with a ring as big as the impact
  const float KH = 10;
  if (mi == 3) c->drawLine(G.L, G.K + KH / 2, G.R, G.K + KH / 2, stroke(withAlpha(C[3][0], .75f), 1.4f));
  else if (mi == 4) {
    c->drawRect(SkRect::MakeLTRB(G.L, G.K, G.R, G.K + KH), fill(withAlpha(C[4][1], .55f)));
    c->drawRect(SkRect::MakeLTRB(G.L, G.K, G.R, G.K + 2), fill(C[4][0]));
  } else for (int k = 0; k < 24; ++k) {
    const float hh = KH * (mi == 0 ? 1 - k / 24.f * .35f : 1);
    c->drawRect(SkRect::MakeLTRB(G.x(k / 24.) + .5f, G.K + KH - hh, G.x((k + 1) / 24.) - .5f, G.K + KH), fill(withAlpha(C[mi][1], mi == 1 ? .5f : .75f)));
  }
  for (size_t k = 0; k < B.tk.size(); ++k) {
    const double t = B.tk[k] / B.sp / span;
    if (t > 1) break;
    const float imp = (float)(B.vk[k] / B.vk[0]), r = 3 + 12 * std::min(1.f, imp);
    c->drawOval(SkRect::MakeLTRB(G.x(t) - r, G.K - r * .28f, G.x(t) + r, G.K + r * .28f), stroke(withAlpha(C[mi][0], .25f + .7f * std::min(1.f, imp)), 1.3f));
  }
  const float br = (float)clampd(3 + 2.4 * std::sqrt(v("mass", 1)), 3.5, 8);
  c->drawCircle(G.x(0), G.y(B.h0) - 1, br + 3, fill(0x33ffd27a));
  c->drawCircle(G.x(0), G.y(B.h0) - 1, br, fill(0xffffd27a));
  std::string how = "free fall";
  if (sync != "off") how = sync + " · " + (mode == "steady" ? "steady" : mode == "half" ? "halving" : mode == "third" ? "two thirds" : mode == "round" ? "whole round" : "by friction");
  text(c, a, std::string(kMatNames[mi]) + " · " + how + (v.text("hold", "r") == "n" ? " · stops at note end" : ""), G.L, 13, white(.5f), 9);
  text(c, a, "click to drop a ball", G.R, 13, white(.3f), 8.5f, 2);
  text(c, a, fmt("%.1f s", span), G.R, z.height() - 4, white(.35f), 8, 2);
  const double u = std::log(v("grav", 1) / .2) / std::log(20.);
  const float gy = G.y0 + (float)u * (G.y1 - G.y0);
  const SkPaint g = stroke(0x80ffd27a, 1.2f);
  c->drawLine(G.gx, G.y0 - 6, G.gx, gy + 12, g);
  c->drawLine(G.gx - 4, gy + 7, G.gx, gy + 12, g);
  c->drawLine(G.gx + 4, gy + 7, G.gx, gy + 12, g);
}
sound::BallPath ballOf(const DeviceState& s, const V& v) { return sound::ball(s.v, v.text("sync", "off"), v.text("bmode", "free"), picTempo()); }
double ballTail(const DeviceDef& d, const DeviceState& s) {
  V v{d, s};
  const auto B = ballOf(s, v);
  return v.text("hold", "r") == "n" ? .3 : clampd(B.end / B.sp + .3, .3, 6);
}
void ballMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // a ball for every note, and a ring where it lands
  V v{a.d, a.s};
  BallBox G(z);
  const auto B = ballOf(a.s, v);
  const double span = clampd(B.end / B.sp, 1, 6);
  const float br = (float)clampd(3 + 2.4 * std::sqrt(v("mass", 1)), 3.5, 8);
  const bool cut = v.text("hold", "r") == "n";
  for (const auto& n : a.heard->notes) {
    const double t = a.heard->age(n);
    if (t < 0 || t > span || (cut && t > a.heard->dur(n))) continue;
    const float hsv[3] = {(float)((n.pitch * 30 + 40) % 360), .6f, 1};
    const SkColor col = SkHSVToColor(hsv);
    for (size_t k = B.tk.size(); k-- > 0;) {
      const double d = t - B.tk[k] / B.sp;
      if (d < 0) continue;
      if (d < .45) {
        const float imp = std::min(1.f, (float)(B.vk[k] / B.vk[0])), r = 4 + (float)d * 60 * (.3f + imp), x = G.x(B.tk[k] / B.sp / span);
        c->drawOval(SkRect::MakeLTRB(x - r, G.K - r * .28f, x + r, G.K + r * .28f), stroke(withAlpha(col, (float)(1 - d / .45) * std::min(1.f, .25f + imp)), 1.5f));
      }
      break;
    }
    if (t * B.sp > B.end) continue;
    for (int j = 4; j >= 1; --j)
      if (const double q = t - j * .02; q > 0) c->drawCircle(G.x(q / span), G.y(B.y(q * B.sp)) - 1, br * (1 - j * .14f), fill(withAlpha(col, .16f)));
    spot(c, G.x(t / span), G.y(B.y(t * B.sp)) - 1, br, col, 1);
  }
}
void ballHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  BallBox G(z);
  const double grav = clampd(v("grav", 1), .2, 4), spr = v("spr", 30);
  o.push_back(handle("grav", G.gx, G.y0 + (float)(std::log(grav / .2) / std::log(20.)) * (G.y1 - G.y0), 0xffffd27a, "Gravity " + fmt("%.2fx", grav), {"grav"},
                     [G](DeviceState& s, SkPoint p, SkPoint) { s.v["grav"] = clampd(.2 * std::pow(20., clampd((p.y() - G.y0) / (G.y1 - G.y0), 0, 1)), .2, 4); }));
  o.push_back(handle("spr", G.x(.5 + spr / 200), G.K + 5, SK_ColorWHITE, "Key spread " + pct(spr), {"spr"}, [G](DeviceState& s, SkPoint p, SkPoint) {
    s.v["spr"] = clampd(std::round(((p.x() - G.L) / (G.R - G.L) - .5) * 200), 0, 100);
  }));
}
}  // namespace

void setPicSample(std::function<const std::vector<int16_t>*(const std::string&)> f) { gSample = std::move(f); }

std::string builtInTableName(bool venom, const std::string& id) {
  return venom ? kVenomTables[std::clamp(std::atoi(id.c_str()), 0, 15)] : tableName(id);
}

void addPics2(std::map<std::string, InstPic>& o) {
  auto put = [&](const char* t, float w, auto* paint, auto* handles) -> InstPic& {
    InstPic& p = o[t];
    p.width = w;
    p.paint = paint;
    p.handles = handles;
    p.hearPitch = 60;
    return p;
  };
  auto& fx = put("sfx", 340, fxPaint, fxHandles);
  fx.hear = fx.after = true;
  fx.twice = fxTwice;
  fx.move = fxMove;
  fx.tail = [](const DeviceDef&, const DeviceState&) { return .1; };
  auto& pc = put("perc", 340, percPaint, percHandles);
  pc.hear = pc.after = true;
  pc.jump = InstPic::Across;
  pc.move = percMove;
  pc.tail = percTail;
  auto& pl = put("plant", 540, plantPaint, plantHandles);
  pl.jump = InstPic::Near;
  pl.wheel = plantWheel;
  pl.twice = plantTwice;
  pl.during = true;
  pl.move = plantMove;
  auto& sm = put("sampler", 520, samplerPaint, samplerHandles);
  sm.jump = InstPic::There;
  sm.move = samplerMove;
  sm.tail = samplerTail;
  auto& wt = put("wtab", 440, wavePaint, waveHandles);
  wt.jump = InstPic::There;
  wt.during = true;
  wt.move = waveMove;
  auto& vn = put("venom", 500, venomPaint, venomHandles);
  vn.jump = InstPic::There;
  vn.move = venomMove;
  vn.tail = venomTail;
  auto& bb = put("bball", 440, ballPaint, ballHandles);
  bb.hear = true;
  bb.move = ballMove;
  bb.tail = ballTail;
}

}  // namespace fn::dev
