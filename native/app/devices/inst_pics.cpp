// Fortuan Native: the instruments' own pictures and grab points (see inst_pics.h). Drawn after the web app's pictures.
#include "devices/inst_pics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>

#include "devices/drum_pads.h"
#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"

#define al fn_pic_al  // the Fractal's pattern from the engine, under the app's own names (see inst_sound.cpp)
#include "../../engine/core/dev_crk.h"
#undef al

namespace fn::dev {
using namespace pic;
namespace crk = fn_pic_al::crk;

namespace {
double gBpm = 145;

// ================================================================================================= the basic synths
// filter on top (dashed: where it starts when a note begins), envelope below
constexpr SkColor kGreen = 0xff3ecf8e, kBlue = 0xff6ea3ff;

struct FilterBox {
  float L, R, T, B;
  explicit FilterBox(SkSize z) : L(8), R(z.width() - 8), T(20), B(z.height() / 2 - 10) {}
  float x(double f) const { return L + (R - L) * (float)(std::log(f / 30) / std::log(20000 / 30.)); }
  double hz(float x) const { return 30 * std::pow(20000 / 30., (x - L) / (R - L)); }
  float y(double db) const { return T + (B - T) * (float)((18 - clampd(db, -42, 18)) / 60); }
};
struct EnvBox {  // times on a scale that gives short ones room: t^0.45
  double a, d, s, r, wa, wd, wr, sx;
  float L, R, T, B, xa, xd, xh, ys;
  static double inv(double u) { return std::pow(std::max(0.0, u), 1 / .45); }
  EnvBox(const V& v, SkSize z) {
    a = v("a", .01); d = v("d", .2); s = v("s", .6); r = v("r", .3);
    L = 8; R = z.width() - 8; T = z.height() / 2 + 22; B = z.height() - 10;
    wa = std::pow(a, .45); wd = std::pow(d, .45); wr = std::pow(r, .45);
    sx = (R - L) / (wa + wd + .55 + wr);
    xa = L + (float)(wa * sx); xd = xa + (float)(wd * sx); xh = xd + (float)(.55 * sx);
    ys = B - (B - T) * (float)s;
  }
};

void basicPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const float W = z.width();
  {
    FilterBox G(z);
    const double fc = v("cutoff", 3000), q = std::pow(10.0, v("res", 1) / 20), fs = std::min(18000.0, fc * 2.5);
    for (double f : {100., 1000., 10000.}) {
      vline(c, G.x(f), G.T - 4, G.B, stroke(white(.06f), 1));
      text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.x(f) + 3, G.B - 1, white(.28f), 8);
    }
    auto line = [&](double f0, double qq) {
      SkPathBuilder p;
      for (int i = 0; i <= 96; ++i) {
        const double f = 30 * std::pow(20000 / 30., i / 96.), r = f / f0;
        const double m = 1 / std::sqrt((1 - r * r) * (1 - r * r) + (r / qq) * (r / qq));
        const float X = G.x(f), Y = G.y(20 * std::log10(std::max(m, 1e-4)));
        if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
      }
      return p;
    };
    if (fs > fc * 1.05) c->drawPath(line(fs, q).detach(), stroke(withAlpha(kGreen, .3f), 1, true));
    area(c, line(fc, q), G.L, G.R, G.B, down(G.T, G.B, withAlpha(kGreen, .34f), withAlpha(kGreen, .02f)), stroke(kGreen, 1.8f));
    text(c, a, "Filter", 8, 12, kGreen, 9.5f, 0, true);
  }
  EnvBox E(v, z);
  c->drawLine(6, z.height() / 2 + .5f, W - 6, z.height() / 2 + .5f, stroke(white(.07f), 1));
  SkPathBuilder p;
  p.moveTo(E.L, E.B).lineTo(E.xa, E.T).quadTo(E.xa + (E.xd - E.xa) * .25f, E.ys, E.xd, E.ys).lineTo(E.xh, E.ys)
      .quadTo(E.xh + (E.R - E.xh) * .25f, E.B, E.R, E.B);
  area(c, p, E.L, E.R, E.B, down(E.T, E.B, 0x5c4c8dff, 0x084c8dff), stroke(kBlue, 1.8f));
  text(c, a, "Envelope", 8, z.height() / 2 + 12, kBlue, 9.5f, 0, true);
  text(c, a, msText(E.a) + " up, " + msText(E.r) + " down", W - 8, z.height() / 2 + 12, white(.5f), 9, 2);
}

void basicHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  FilterBox G(z);
  o.push_back(handle("flt", G.x(v("cutoff", 3000)), G.y(v("res", 1)), kGreen,
                     hzText(v("cutoff", 3000)) + " · reso " + fmt("%.1f", v("res", 1)), {"cutoff", "res"},
                     [G](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["cutoff"] = clampd(G.hz(p.x()), 60, 18000);
                       s.v["res"] = clampd(18 - (p.y() - G.T) / (G.B - G.T) * 60, .1, 18);
                     }));
  EnvBox E(v, z);
  o.push_back(handle("a", E.xa, E.T, kBlue, "Attack " + msText(E.a), {"a"}, [E](DeviceState& s, SkPoint, SkPoint q) {
    s.v["a"] = clampd(EnvBox::inv(E.wa + q.x() / E.sx), .001, 2);
  }));
  o.push_back(handle("d", E.xd, E.ys, kBlue, "Decay " + msText(E.d) + " · sustain " + pct(E.s * 100), {"d", "s"},
                     [E](DeviceState& s, SkPoint, SkPoint q) {
                       s.v["d"] = clampd(EnvBox::inv(E.wd + q.x() / E.sx), .01, 2);
                       s.v["s"] = clampd(E.s - q.y() / (E.B - E.T), 0, 1);
                     }));
  o.push_back(handle("r", E.xh + (E.R - E.xh) * .375f, E.ys + (E.B - E.ys) * .75f, kBlue, "Release " + msText(E.r), {"r"},
                     [E](DeviceState& s, SkPoint, SkPoint q) { s.v["r"] = clampd(EnvBox::inv(E.wr + q.x() / E.sx), .01, 4); }));
}

void basicMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // where each note is on the envelope
  V v{a.d, a.s};
  EnvBox E(v, z);
  for (const auto& n : a.heard->notes) {
    const double t = a.heard->age(n), l = a.heard->dur(n);
    if (t < 0 || t > l + E.r) continue;
    float x;
    double y;
    if (t < std::min(E.a, l)) { x = E.L + (E.xa - E.L) * (float)(t / E.a); y = t / E.a; }
    else if (t < l) {
      const double u = std::min(1., (t - E.a) / E.d);
      x = E.xa + (E.xd - E.xa) * (float)u;
      if (u >= 1) x += (E.xh - E.xd) * (float)(n.held() ? 1 - std::exp(-(t - E.a - E.d)) : std::min(1., (t - E.a - E.d) / std::max(.01, l - E.a - E.d)));
      y = 1 - (1 - E.s) * (1 - (1 - u) * (1 - u));
    } else {
      const double u = (t - l) / std::max(.01, E.r);
      x = E.xh + (E.R - E.xh) * (float)u;
      y = E.s * (1 - u) * (1 - u);
    }
    spot(c, x, E.B - (E.B - E.T) * (float)clampd(y, 0, 1), 3.6f, SK_ColorWHITE, 1);
  }
}

// ================================================================================================= Acid: the 303's filter
constexpr SkColor kOrange = 0xffff9a3c;
struct AcidBox {
  float w, h;
  explicit AcidBox(SkSize z) : w(z.width()), h(z.height()) {}
  float x(double f) const { return (float)(std::log(f / 30) / std::log(700.)) * w; }
  double hz(float x) const { return 30 * std::pow(700., x / w); }
  float k() const { return 2.2f * h / 112; }  // points per dB: the web picture was 112 high
  float y(double db) const { return h / 2 - (float)clampd(db, -40, 24) * k(); }
};
void acidPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  AcidBox G(z);
  for (double f : {100., 1000., 10000.}) {
    vline(c, G.x(f), 0, G.h, stroke(white(.06f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.x(f) + 3, G.h - 14, white(.28f), 8);
  }
  const double q = std::max(.7, v("res", 18) / 2.2), fc = v("cut", 380);
  auto line = [&](double f0) {
    SkPathBuilder p;
    for (float x = 0; x <= G.w; x += 2) {
      const double r = G.hz(x) / f0, m = 1 / std::sqrt((1 - r * r) * (1 - r * r) + (r / q) * (r / q));
      const float y = G.y(20 * std::log10(std::max(1e-9, m * m)));
      if (x > 0) p.lineTo(x, y); else p.moveTo(x, y);
    }
    return p;
  };
  c->drawPath(line(fc * std::pow(2.0, v("env", 70) / 100 * 5)).detach(), stroke(withAlpha(kOrange, .3f), 1, true));
  area(c, line(fc), 0, G.w, G.h, down(0, G.h, withAlpha(kOrange, .55f), withAlpha(kOrange, .04f)), stroke(kOrange, 2));
  text(c, a, "303 filter · resonance " + fmt("%.0f", v("res", 18)), 6, G.h - 4, white(.5f), 9);
  const float ey = G.h - 26;
  const float ex = clampd(G.x(fc * std::pow(2.0, v("env", 70) / 100 * 5)), G.x(fc) + 2, G.w - 8);
  c->drawLine(G.x(fc), ey, ex, ey, stroke(0x73ffd27a, 1, true, 2, 3));
}
void acidMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the filter as it closes after a hit
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  AcidBox G(z);
  const double q = std::max(.7, v("res", 18) / 2.2), fc = v("cut", 380) * std::pow(2., v("env", 70) / 100 * 5 * std::exp(-std::max(0., a.heard->age(*n)) / std::max(.02, v("dec", .3))));
  SkPathBuilder p;
  for (float x = 0; x <= G.w; x += 3) {
    const double r = G.hz(x) / fc, m = 1 / std::sqrt((1 - r * r) * (1 - r * r) + (r / q) * (r / q));
    const float y = G.y(20 * std::log10(std::max(1e-9, m * m)));
    if (x > 0) p.lineTo(x, y); else p.moveTo(x, y);
  }
  area(c, p, 0, G.w, G.h, fill(withAlpha(kOrange, .2f)), stroke(0xffffe0b0, 2));
}
void acidHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  AcidBox G(z);
  const double cut = v("cut", 380), env = v("env", 70), res = v("res", 18);
  const float px = G.x(cut);
  o.push_back(handle("env", (float)clampd(G.x(cut * std::pow(2.0, env / 100 * 5)), px + 2, G.w - 8), G.h - 26, 0xffffd27a,
                     "Env mod " + pct(env), {"env"}, [G, cut](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["env"] = clampd(std::log2(std::max(1.0, G.hz(p.x()) / cut)) / 5 * 100, 0, 100);
                     }));
  o.push_back(handle("cut", px, G.y(40 * std::log10(std::max(.7, res / 2.2))), kOrange, hzText(cut) + " · reso " + fmt("%.1f", res),
                     {"cut", "res"}, [G](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["cut"] = clampd(G.hz(p.x()), 60, 8000);
                       s.v["res"] = clampd(std::pow(10.0, (G.h / 2 - p.y()) / (40 * G.k())) * 2.2, 0, 30);
                     }));
}

// ================================================================================================= Growl: the mouth
struct GrowlBox {
  float L = 8, R, T = 20, B;
  double q, va, vb, depth;
  GrowlBox(const V& v, SkSize z) : R(z.width() - 8), B(z.height() - 18) {
    q = v("q", 8);
    va = v("va", 15) / 100;
    depth = v("depth", 100) / 100;
    vb = va + (v("vb", 75) / 100 - va) * depth;
  }
  float x(double f) const { return L + (float)(std::log(f / 80) / std::log(100.)) * (R - L); }
  static void vowel(double p, double* o) {  // OO, OH, AH, ER, EH, EE as three resonances
    static const double W[6][3] = {{310, 780, 2300}, {460, 820, 2700}, {780, 1180, 2800}, {490, 1350, 1700}, {560, 1750, 2550}, {280, 2200, 2950}};
    const double x = clampd(p, 0, 1) * 5;
    const int i = std::min(4, (int)x);
    for (int k = 0; k < 3; ++k) o[k] = W[i][k] + (W[i + 1][k] - W[i][k]) * (x - i);
  }
  double level(const double* F, double hz) const {
    double a = .06;
    for (int b = 0; b < 3; ++b) {
      const double d = std::log2(hz / F[b]) * q * .55;
      a += (b == 0 ? 1 : b == 1 ? .85 : .55) / (1 + d * d);
    }
    return a;
  }
  float y(double a) const { return B - (float)std::min(1.0, a * .62) * (B - T); }
  static const char* name(double p) {
    static const char* N[6] = {"OO", "OH", "AH", "ER", "EH", "EE"};
    return N[(int)std::lround(clampd(p, 0, 1) * 5)];
  }
};
constexpr SkColor kFrom = 0xff4cc9f0, kTo = 0xffb583ff;
void growlPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  GrowlBox G(v, z);
  for (double f : {100., 300., 1000., 3000.}) {
    vline(c, G.x(f), G.T, G.B, stroke(white(.06f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.x(f) + 3, z.height() - 6, white(.3f), 8);
  }
  const double sq = v("sq", 0), sq1 = v("sq1", 500);
  auto line = [&](double pos, SkColor col) {
    double F[3];
    GrowlBox::vowel(pos, F);
    SkPathBuilder p;
    for (float x = G.L; x <= G.R; x += 1.5f) {
      const double hz = 80 * std::pow(100., (x - G.L) / (G.R - G.L));
      double m = G.level(F, hz);
      if (sq > 0) { const double d = std::log2(hz / sq1) * 30; m += sq / 100 * .8 / (1 + d * d); }
      if (x == G.L) p.moveTo(x, G.y(m)); else p.lineTo(x, G.y(m));
    }
    area(c, p, G.L, G.R, G.B, down(G.T, G.B, withAlpha(col, .16f), withAlpha(col, 0)), stroke(withAlpha(col, .8f), 1.5f));
  };
  line(G.vb, kTo);
  line(G.va, kFrom);
  static const std::map<std::string, const char*> shape = {{"sine", "sine"}, {"tri", "triangle"}, {"down", "ramp down"}, {"up", "ramp up"},
                                                           {"sq", "square"}, {"yoi", "yoi"}, {"rise", "once over the note"}, {"rnd", "random steps"}};
  auto sh = shape.find(v.text("lsh", "sine"));
  text(c, a, std::string(GrowlBox::name(G.va)) + "  →  " + GrowlBox::name(G.vb) + "   ·   " + v.text("rate", "1/8") + " " + (sh == shape.end() ? "" : sh->second),
       8, 13, white(.65f), 9);
  if (const double scr = v("scr", 0); scr > 0) {  // the stick-slip bursts as ticks along the bottom
    const int n = std::min(40, (int)std::lround(v("scrR", 40) * .25));
    for (int i = 0; i < n; ++i)
      c->drawRect(SkRect::MakeXYWH(G.L + (i + ((i * 7919) % 13) / 26.f) / n * (G.R - G.L), G.B + 1, 1.5f, 4), fill(withAlpha(kOrange, (float)(.25 + scr / 100 * .6))));
  }
}
double growlLfo(const std::string& sh, double x) {  // 0 = From, 1 = To
  x -= std::floor(x);
  if (sh == "sine") return .5 - .5 * std::cos(x * 2 * M_PI);
  if (sh == "tri") return 1 - std::fabs(1 - 2 * x);
  if (sh == "down") return 1 - x;
  if (sh == "up") return x;
  if (sh == "sq") return x < .5 ? 1 : 0;
  if (sh == "yoi") return std::pow(std::sin(M_PI * std::pow(x, .6)), 1.5);
  return .5 - .5 * std::cos(x * 2 * M_PI);
}
double beatsOf(const std::string& r) {  // "1/8" = half a beat; T a third shorter, D or . half longer
  double n = 1, d = 8;
  if (std::sscanf(r.c_str(), "%lf/%lf", &n, &d) < 1) return .5;
  const char e = r.empty() ? 0 : r.back();
  return std::max(.03, 4 * n / std::max(1., d) * (e == 'T' || e == 't' ? 2 / 3. : e == 'D' || e == 'd' || e == '.' ? 1.5 : 1));
}
void growlMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the mouth now
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  GrowlBox G(v, z);
  const double t = std::max(0., a.heard->age(*n)), turn = t * gBpm / 60 / beatsOf(v.text("rate", "1/8"));
  const std::string sh = v.text("lsh", "sine");
  double l = sh == "rise" ? std::min(1., t / .8) : growlLfo(sh, turn);
  if (sh == "rnd") { const double r = std::sin(std::floor(turn) * 91.7 + 3) * 43758.5; l = r - std::floor(r); }
  double F[3];
  GrowlBox::vowel(G.va + (G.vb - G.va) * l, F);
  SkPathBuilder p;
  for (float x = G.L; x <= G.R; x += 2) {
    const float y = G.y(G.level(F, 80 * std::pow(100., (x - G.L) / (G.R - G.L))));
    if (x == G.L) p.moveTo(x, y); else p.lineTo(x, y);
  }
  const float al = (float)(n->held() || t < a.heard->dur(*n) ? 1 : std::max(0., 1 - (t - a.heard->dur(*n)) / .3));
  SkColor cs[2] = {withAlpha(kFrom, .5f * al), withAlpha(kTo, .5f * al)};
  SkPoint q[2] = {{G.L, 0}, {G.R, 0}};
  SkPaint f;
  if (ui::flatLook()) f = fill(ui::flatRun(cs[0], cs[1]));
  else f.setShader(SkGradientShader::MakeLinear(q, cs, nullptr, 2, SkTileMode::kClamp));
  area(c, p, G.L, G.R, G.B, f, stroke(white(al), 1.8f));
}
void growlHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  GrowlBox G(v, z);
  auto mk = [&](const char* k, double pos, double dflt, SkColor col, const char* lab) {
    double F[3];
    GrowlBox::vowel(pos, F);
    const double v0 = v(k, dflt), q0 = G.q;
    const std::string key = k;
    o.push_back(handle(k, G.x(F[1]), G.y(G.level(F, F[1])), col, std::string(lab) + " " + GrowlBox::name(v0 / 100) + " " + pct(v0) + " · sharp " + fmt("%.1f", q0),
                       {key, "q"}, [G, key, v0, q0](DeviceState& s, SkPoint, SkPoint m) {
                         s.v[key] = clampd(v0 + m.x() / (G.R - G.L) * 250, 0, 100);
                         s.v["q"] = clampd(q0 - m.y() / (G.B - G.T) * 30, 1, 24);
                       }));
  };
  mk("vb", G.vb, 75, kTo, "To");
  mk("va", G.va, 15, kFrom, "From");
}

// ================================================================================================= FM6: six operators
struct Fm6Alg { const char* name; bool heard[6]; std::vector<int> mod[6]; };  // mod[k]: who bends k
const Fm6Alg& fm6Alg(int i) {
  static const Fm6Alg A[8] = {
      {"Stack", {1, 0, 0, 0, 0, 0}, {{1}, {2}, {3}, {4}, {5}, {}}},
      {"Pairs", {1, 0, 1, 0, 1, 0}, {{1}, {}, {3}, {}, {5}, {}}},
      {"Two towers", {1, 0, 0, 1, 0, 0}, {{1}, {2}, {}, {4}, {5}, {}}},
      {"Fan out", {1, 1, 1, 1, 1, 0}, {{5}, {5}, {5}, {5}, {5}, {}}},
      {"Fan in", {1, 0, 0, 0, 0, 0}, {{1, 2, 3, 4, 5}, {}, {}, {}, {}, {}}},
      {"Organ", {1, 1, 1, 1, 1, 1}, {{}, {}, {}, {}, {}, {}}},
      {"Bell", {1, 1, 0, 0, 0, 0}, {{2}, {4}, {3}, {}, {5}, {}}},
      {"Twin fans", {1, 1, 0, 1, 1, 0}, {{2}, {2}, {}, {5}, {5}, {}}}};
  return A[std::clamp(i, 0, 7)];
}
SkColor fm6Color(int k) {
  const SkScalar hsv[3] = {(float)((252 + k * 43) % 360), .47f, .97f};  // the web's hsl(h, 90%, 70%)
  return SkHSVToColor(hsv);
}
struct Fm6Box {
  float bw, bh, x[6], y[6];
  Fm6Box(const Fm6Alg& A, float w, float h) {
    int dep[6] = {0}, R = 0;
    for (int k = 0; k < 6; ++k) {
      if (!A.heard[k])
        for (int j = 0; j < k; ++j)
          if (std::count(A.mod[j].begin(), A.mod[j].end(), k)) dep[k] = std::max(dep[k], dep[j] + 1);
      R = std::max(R, dep[k] + 1);
    }
    bw = std::min(66.f, std::max(34.f, (w - 24) / 6.6f));
    bh = std::min(46.f, std::max(24.f, (h - 40) / (R + .5f) - 10));
    const float x0 = bw / 2 + 12, x1 = w - bw / 2 - 12;
    std::vector<std::vector<int>> rows(R);
    for (int k = 0; k < 6; ++k) rows[dep[k]].push_back(k);
    for (size_t i = 0; i < rows[0].size(); ++i) x[rows[0][i]] = rows[0].size() > 1 ? x0 + (x1 - x0) * i / (rows[0].size() - 1) : (x0 + x1) / 2;
    for (int d = 1; d < R; ++d) {
      auto r = rows[d];
      for (int k : r) {  // above the ones it bends
        float sum = 0;
        int n = 0;
        for (int j = 0; j < k; ++j)
          if (std::count(A.mod[j].begin(), A.mod[j].end(), k)) { sum += x[j]; ++n; }
        x[k] = n ? sum / n : (x0 + x1) / 2;
      }
      std::stable_sort(r.begin(), r.end(), [&](int a, int b) { return x[a] < x[b]; });
      for (size_t i = 1; i < r.size(); ++i) x[r[i]] = std::max(x[r[i]], x[r[i - 1]] + bw + 8);
      if (const float over = x[r.back()] - x1; over > 0) for (int k : r) x[k] -= over;
    }
    const float top = 28, bot = h - bh / 2 - 26;
    for (int k = 0; k < 6; ++k) y[k] = R > 1 ? bot - (bot - top - bh / 2) * dep[k] / (R - 1) : (top + bot) / 2 + 4;
  }
};
double fm6Level(const V& v, int k) { return v(("l" + std::to_string(k + 1)).c_str(), k ? 0 : 100); }
double fm6Ratio(const V& v, int k) { return v(("r" + std::to_string(k + 1)).c_str(), 1); }
void fm6Paint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Fm6Alg& A = fm6Alg((int)v("alg", 0));
  Fm6Box G(A, z.width(), z.height());
  const float oy = z.height() - 18;
  for (int j = 0; j < 6; ++j)
    for (int s : A.mod[j]) {
      const float al = (float)(.3 + .5 * fm6Level(v, s) / 100);
      c->drawLine(G.x[s], G.y[s] + G.bh / 2, G.x[j], G.y[j] - G.bh / 2, stroke(withAlpha(fm6Color(s), al), 1.4f));
      SkPathBuilder p;
      p.moveTo(G.x[j], G.y[j] - G.bh / 2).lineTo(G.x[j] - 3.5f, G.y[j] - G.bh / 2 - 6).lineTo(G.x[j] + 3.5f, G.y[j] - G.bh / 2 - 6).close();
      c->drawPath(p.detach(), fill(withAlpha(fm6Color(s), al)));
    }
  c->drawRect(SkRect::MakeXYWH(10, oy, z.width() - 20, 1), fill(white(.25f)));
  for (int k = 0; k < 6; ++k) {
    const SkColor col = fm6Color(k);
    if (A.heard[k]) c->drawLine(G.x[k], G.y[k] + G.bh / 2, G.x[k], oy, stroke(withAlpha(col, .4f), 1.4f));
    SkRRect box = cornered(SkRect::MakeXYWH(G.x[k] - G.bw / 2, G.y[k] - G.bh / 2, G.bw, G.bh), 6);
    c->drawRRect(box, fill(white(.04f)));
    c->drawRRect(box, stroke(withAlpha(col, .8f), A.heard[k] ? 2 : 1.2f));
    const float lev = (float)fm6Level(v, k) / 100;
    c->drawRRect(cornered(SkRect::MakeXYWH(G.x[k] - G.bw / 2 + 2, G.y[k] + G.bh / 2 - 5, std::max(2.f, (G.bw - 4) * lev), 3), 1.5f),
                 fill(withAlpha(col, .2f + .45f * lev)));
    text(c, a, std::to_string(k + 1), G.x[k], G.y[k] - (G.bh > 30 ? 1 : -3), SK_ColorWHITE, 13, 1, true);
    if (G.bh > 30) text(c, a, "x" + fmt("%.4g", std::round(fm6Ratio(v, k) * 100) / 100), G.x[k], G.y[k] + 11, white(.6f), 10, 1);
    if (const double fb = v("fb", 0) / 100; k == 5 && fb > 0) {
      const float r = 5 + 4 * (float)fb;
      SkPathBuilder p;
      p.addArc(SkRect::MakeXYWH(G.x[k] + G.bw / 2 - r, G.y[k] - G.bh / 4 - r, 2 * r, 2 * r), -69, 201);
      c->drawPath(p.detach(), stroke(withAlpha(col, (float)(.4 + .5 * fb)), 1.3f));
    }
  }
  text(c, a, A.name, 12, 16, white(.55f), 11);
  text(c, a, "Out", 12, z.height() - 4, white(.55f), 11);
}
void fm6Move(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the operators light up, as loud as they are
  V v{a.d, a.s};
  const Fm6Alg& A = fm6Alg((int)v("alg", 0));
  Fm6Box G(A, z.width(), z.height());
  float on[6];
  for (int k = 0; k < 6; ++k) {
    auto e = [&](const char* p, double d) { const std::string own = p + std::to_string(k + 1); return a.d.param(own) || a.s.v.count(own) ? v(own.c_str(), d) : v(p, d); };
    on[k] = (float)std::min(1., a.heard->env(e("a", .005), e("d", .8), e("s", .5), e("r", .4)) * fm6Level(v, k) / 100 * 1.4);
  }
  for (int j = 0; j < 6; ++j)
    for (int s : A.mod[j])
      if (on[s] > .01f) c->drawLine(G.x[s], G.y[s] + G.bh / 2, G.x[j], G.y[j] - G.bh / 2, stroke(withAlpha(fm6Color(s), on[s]), 2.2f));
  for (int k = 0; k < 6; ++k) {
    if (on[k] <= .01f) continue;
    const SkRRect box = cornered(SkRect::MakeXYWH(G.x[k] - G.bw / 2, G.y[k] - G.bh / 2, G.bw, G.bh), 6);
    c->drawRRect(box, fill(withAlpha(fm6Color(k), .08f + .34f * on[k])));
    c->drawRRect(box, stroke(withAlpha(fm6Color(k), .4f + .6f * on[k]), 2));
  }
}
void fm6Handles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  Fm6Box G(fm6Alg((int)v("alg", 0)), z.width(), z.height());
  for (int k = 0; k < 6; ++k) {
    const float x0 = G.x[k] - G.bw / 2 + 2, bw = G.bw - 4;
    const std::string key = "l" + std::to_string(k + 1);
    const double lev = fm6Level(v, k);
    o.push_back(handle(key, x0 + std::max(2.f, bw * (float)lev / 100), G.y[k] + G.bh / 2 - 3.5f, fm6Color(k),
                       "Operator " + std::to_string(k + 1) + " level " + pct(lev) + " · x" + fmt("%.4g", std::round(fm6Ratio(v, k) * 100) / 100), {key},
                       [x0, bw, key](DeviceState& s, SkPoint p, SkPoint) { s.v[key] = clampd(std::round((p.x() - x0) / bw * 100), 0, 100); }));
  }
}

// ================================================================================================= the drum designers
SkColor drumColor(const std::string& t) { return t == "zsnare" ? kOrange : t == "zclap" ? 0xfff5c84c : t == "zhat" ? kGreen : kTo; }
void drumPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const double sr = 24000;
  sound::Vals vals;
  V v{a.d, a.s};
  for (auto& p : a.d.params) vals[p.k] = v(p.k.c_str());
  const auto& d = memo<std::vector<float>>(keyOf(a.s), [&] { return sound::drum(a.s.type, vals, sr); });
  const float w = z.width(), h = z.height();
  const SkColor col = drumColor(a.s.type);
  c->drawLine(0, h / 2, w, h / 2, stroke(white(.08f), 1));
  const double T = d.size() / sr;
  double st = .01;
  while (st / T * w < 46) st *= st < .015 ? 2 : 2.5;
  for (double t = st; t < T; t += st) {
    vline(c, (float)(t / T) * w, 0, h, stroke(white(.05f), 1));
    text(c, a, msText(t), (float)(t / T) * w + 3, 10, white(.3f), 8);
  }
  wave(c, d, d.size() / (double)w, 0, w, h / 2, h / 2 - 20, stroke(col, 1));
}
double drumTail(const DeviceDef&, const DeviceState&) { return 2.5; }  // the sound plays out whatever the key does; the line stops at its end
void drumMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  sound::Vals vals;
  V v{a.d, a.s};
  for (auto& p : a.d.params) vals[p.k] = v(p.k.c_str());
  const auto& d = memo<std::vector<float>>(keyOf(a.s), [&] { return sound::drum(a.s.type, vals, 24000); });
  if (const auto* n = a.heard->last())
    if (const double u = a.heard->age(*n) / (d.size() / 24000.); u >= 0 && u < 1) playline(c, (float)u * z.width(), 0, z.height());
}
void drumHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const char* len = d.param("dec") ? "dec" : "tail";
  const char* pit = d.param("tune") ? "tune" : d.param("freq") ? "freq" : "pitch";
  const float h = z.height();
  if (const ParamDef* q = d.param(len)) {
    const double v0 = v(len);
    o.push_back(handle(len, z.width() - 14, h / 2, drumColor(d.type), q->label + " " + msText(v0), {len}, [q, v0](DeviceState& s, SkPoint, SkPoint m) {
      s.v[q->k] = clampd(v0 * std::exp(m.x() / 110), q->lo, q->hi);
    }));
  }
  if (const ParamDef* q = d.param(pit)) {
    const double v0 = v(pit), u = std::log(v0 / q->lo) / std::log(q->hi / q->lo);
    o.push_back(handle(pit, 14, h - 16 - (float)u * (h - 36), SK_ColorWHITE, q->label + " " + (q->unit == "Hz" ? hzText(v0) : fmt("%.1f", v0)), {pit},
                       [q, h](DeviceState& s, SkPoint p, SkPoint) {
                         s.v[q->k] = q->lo * std::pow(q->hi / q->lo, clampd((h - 16 - p.y()) / (h - 36), 0, 1));
                       }));
  }
}

// ================================================================================================= Kick designer
struct KickBox {
  static constexpr float kR = 38, kTop = 14, kBot = 16;
  double tune, start, sweep, bend, len, tail, T;
  const sound::Curve *pc = nullptr, *ac = nullptr;
  float pw, h;
  KickBox(const V& v, SkSize z, const PicUi& u) : pw(z.width() - kR), h(z.height()) {
    tune = v("tune", 30); start = v("start", 900); sweep = v("sweep", .045); bend = v("bend", 55); len = v("len", .32); tail = v("tail", 35);
    T = u.span > 0 ? u.span : std::max(.12, len * 1.08);
    auto get = [&](const char* k) -> const sound::Curve* {
      auto it = v.s.curves.find(k);
      return it != v.s.curves.end() && it->second.size() >= 2 ? &it->second : nullptr;
    };
    pc = get("pc");
    ac = get("ac");
  }
  float x(double s) const { return (float)(s / T) * pw; }
  double t(float x) const { return x / pw * T; }
  float y(double f) const { return h - kBot - (float)(std::log(f / 20) / std::log(250.)) * (h - kTop - kBot); }
  double hz(float y) const { return 20 * std::pow(250., (h - kBot - y) / (h - kTop - kBot)); }
  float a(double l) const { return h - kBot - (float)l * (h - kTop - kBot); }
  static double at(const sound::Curve& c, double x) {
    if (x <= c.front().first) return c.front().second;
    if (x >= c.back().first) return c.back().second;
    auto i = std::upper_bound(c.begin(), c.end(), x, [](double v, const std::pair<double, double>& q) { return v < q.first; });
    auto p = i - 1;
    return p->second + (i->second - p->second) * (x - p->first) / std::max(1e-9, i->first - p->first);
  }
  double freq(double s) const {
    const double fE = hzOf(tune);
    if (pc) return fE * std::pow(2.0, at(*pc, s) / 12);
    const double fS = std::max(fE * 1.02, start), u = std::min(1.0, s / sweep);
    return std::exp(std::log(fE) + (std::log(fS) - std::log(fE)) * std::pow(1 - u, 1 + bend / 100 * 5));
  }
  double level(double s) const {
    if (ac) return std::max(0.0, at(*ac, s / len));
    const double hold = len * (.04 + .22 * tail / 100);
    return std::pow(1 - clampd((s - hold) / std::max(1e-4, len - hold), 0, 1), 2.8 - 2.4 * tail / 100);
  }
};
void kickPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  KickBox G(v, z, u);
  const float h = z.height();
  double st = .025;
  for (int q = 0; q < 20 && G.x(st) < 40; ++q) st *= 2;
  for (double s = 0; s <= G.T && G.x(s) < G.pw - 36; s += st) {
    vline(c, G.x(s), 0, h, stroke(white(.05f), 1));
    if (G.x(s) >= u.tools) text(c, a, s < 1 ? fmt("%.0fms", s * 1000) : fmt("%.2fs", s), G.x(s) + 3, 10, white(.3f), 9);  // not under the picture's buttons
  }
  auto scale = [&](float y, const std::string& t) {
    hline(c, y, 0, G.pw, stroke(white(.05f), 1));
    text(c, a, t, G.pw + 5, y + 3, white(.3f), 9);
  };
  if (!u.amp) { for (double f : {50., 100., 200., 500., 1000., 2000., 5000.}) scale(G.y(f), f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f)); }
  else for (double l : {.25, .5, .75, 1.}) scale(G.a(l), pct(l * 100));
  // the kick itself, as the engine makes it
  const double sr = 22050;
  static const sound::Curve none;
  const auto& d = memo<std::vector<float>>(keyOf(a.s), [&] { return sound::kick(a.s.v, v.text("ctype", "tick"), G.pc ? *G.pc : none, G.ac ? *G.ac : none, sr); });
  SkPoint gp[2] = {{0, 0}, {G.pw, 0}};
  SkColor gc[3] = {0xff6aa8ff, 0xff5b8def, 0xff9aa6c4};
  SkScalar gs[3] = {0, (float)std::min(.99, G.sweep / G.T * 1.4), 1};
  SkPaint wp = stroke(gc[1], 1);
  wp.setAlphaf(.92f);
  if (!ui::flatLook()) wp.setShader(SkGradientShader::MakeLinear(gp, gc, gs, 3, SkTileMode::kClamp));
  wave(c, d, sr * G.T / G.pw, 0, G.pw, (KickBox::kTop + h - KickBox::kBot) / 2, (h - KickBox::kTop - KickBox::kBot) / 2 - 2, wp);
  SkPathBuilder p;
  for (float x = 0; x <= G.pw; x += .5f) {
    const double s = G.t(x);
    if (s > G.len) break;
    const float y = u.amp ? G.a(G.level(s)) : G.y(G.freq(s));
    if (x > 0) p.lineTo(x, y); else p.moveTo(x, y);
  }
  c->drawPath(p.detach(), stroke(u.amp ? 0xffffb454 : SK_ColorWHITE, 1.6f));
  if (G.x(G.len) < G.pw) c->drawRect(SkRect::MakeLTRB(G.x(G.len), KickBox::kTop - 4, G.pw, h), fill(0x73000000));
  if (!u.amp) {
    const double end = G.pc ? G.pc->back().first : G.sweep;
    text(c, a, noteName((int)std::lround(G.tune)) + " · " + fmt("%.0f Hz", hzOf(G.tune)), std::min(G.pw - 80, G.x(end) + 8), G.y(hzOf(G.tune)) - 7, SK_ColorWHITE, 10, 0, true);
    if (!G.pc) {
      const double f = std::max(hzOf(G.tune) * 1.02, G.start);
      text(c, a, hzText(f), 14, std::max(24.f, G.y(f) + 4), SK_ColorWHITE, 10, 0, true);
    }
  } else text(c, a, msText(G.len), std::min(G.pw - 44, G.x(G.len) - 44), h - KickBox::kBot - 6, SK_ColorWHITE, 10, 0, true);
  text(c, a, u.amp ? "Amp" : "Pitch", 6, h - 4, white(.4f), 10);
}
void kickMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  KickBox G(v, z, u);
  const auto* n = a.heard->last();
  if (!n) return;
  const double t = a.heard->age(*n);
  if (t < 0 || t > G.len) return;
  playline(c, G.x(t), KickBox::kTop - 4, z.height(), .6f);
  spot(c, G.x(t), u.amp ? G.a(G.level(t)) : G.y(G.freq(t)), 3.6f, u.amp ? 0xffffb454 : SK_ColorWHITE, 1);
}
void kickHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi& u, std::vector<PicHandle>& o) {
  if (u.draw) return;
  V v{d, s};
  KickBox G(v, z, u);
  auto add = [&](const char* id, float x, float y, std::string tag, std::vector<std::string> keys, std::function<void(DeviceState&, SkPoint, SkPoint)> f) {
    o.push_back(handle(id, x, y, SK_ColorWHITE, std::move(tag), std::move(keys), std::move(f)));
    o.back().reach = 12;
  };
  const float pw = G.pw, h = G.h;
  const double T = G.T;
  auto hz = [h](float y) { return 20 * std::pow(250., (h - KickBox::kBot - y) / (h - KickBox::kTop - KickBox::kBot)); };
  if (!u.amp) {
    if (G.pc) return;  // a drawn curve has no dots
    const double tc = G.sweep * .3, bend = G.bend;
    add("A", 5, G.y(std::max(hzOf(G.tune) * 1.02, G.start)), "Punch " + hzText(G.start), {"start"},
        [hz](DeviceState& s, SkPoint p, SkPoint) { s.v["start"] = clampd(hz(p.y()), 80, 4000); });
    add("C", G.x(tc), G.y(G.freq(tc)), "Curve " + pct(bend), {"bend"},
        [bend, h](DeviceState& s, SkPoint, SkPoint m) { s.v["bend"] = clampd(bend + m.y() / h * 220, 0, 100); });
    add("B", G.x(G.sweep), G.y(hzOf(G.tune)), "Sweep " + msText(G.sweep) + " · " + noteName((int)std::lround(G.tune)), {"sweep", "tune"},
        [hz, pw, T](DeviceState& s, SkPoint p, SkPoint) {
          s.v["sweep"] = clampd(p.x() / pw * T, .008, .3);
          s.v["tune"] = clampd(std::round(69 + 12 * std::log2(hz(p.y()) / 440)), 21, 45);
        });
    return;
  }
  if (!G.ac) {
    const double hold = G.len * (.04 + .22 * G.tail / 100), tb = hold + (G.len - hold) * .4, tail = G.tail;
    add("D", G.x(tb), G.a(G.level(tb)), "Body " + pct(tail), {"tail"},
        [tail, h](DeviceState& s, SkPoint, SkPoint m) { s.v["tail"] = clampd(tail - m.y() / h * 180, 0, 100); });
  }
  add("L", G.x(G.len), G.a(0), "Length " + msText(G.len), {"len"},
      [pw, T](DeviceState& s, SkPoint p, SkPoint) { s.v["len"] = clampd(p.x() / pw * T, .08, 2); });
}

// ================================================================================================= Fractal
constexpr SkColor kPink = 0xffff5fa2, kCyan = 0xff7fe7ff;
struct FractalBox {
  float x0 = 14, x1, y0 = 24, y1;
  crk::PatP P;
  bool sy = true;
  double hz = 2, bps = 0;
  FractalBox(const V& v, SkSize z) : x1(z.width() - 14), y1(std::round(z.height() * .6f)) {
    P.n = (int)std::lround(clampd(v("ns", 3), 2, 8));
    static const double L[8] = {35, 100, 65, 100, 50, 100, 75, 100};
    const double len = v("len", 45), shp = v("shp", 15);
    for (int i = 0; i < 8; ++i) {
      const std::string n = std::to_string(i + 1);
      P.lv[i] = clampd(v(("l" + n).c_str(), L[i]) / 100, 0, 1);
      P.dd[i] = clampd(v(("d" + n).c_str(), len) / 100, .02, 1);
      P.hh[i] = clampd(v(("h" + n).c_str(), shp) / 100, 0, 1);
    }
    P.cd = v("cd", 0) >= .5;
    P.d = clampd(len / 100, .02, 1);
    P.sh = clampd(shp / 100, 0, 1);
    P.sw = v("sw", 0) / 100;
    P.rl = v("rl", 0) / 100;
    P.rt = v("rt", 0) / 100;
    P.seed = (int)std::lround(v("seed", 1));
    P.md = v.text("md", "p") == "s";
    P.spr = v("spr", 0) / 100;
    P.nw = crk::fdDecode(v.text("fd", ""), P.n, P.fw);
    crk::rate(v("spd", 35), gBpm, sy, hz);
    bps = sy ? gBpm / 60 / hz : 0;  // beats per step
    P.esS = v("sm", .6) / 1000 * hz;
  }
  float x(double ph) const { return x0 + (float)(ph / P.n) * (x1 - x0); }
  float y(double l) const { return y1 - (float)l * (y1 - y0); }
};
// the overtones of one round of the pattern: one round is one period, sampled 2048 times
std::vector<double> fractalTone(const FractalBox& G) {
  crk::Pat Pt;
  Pt.P = G.P;
  Pt.P.rl = Pt.P.rt = 0;
  const int M = 2048, H = 512, n = G.P.n;
  std::vector<double> x(M), o(H, 0.0), cs(M), sn(M);
  for (int i = 0; i < M; ++i) {
    const double ph = (double)i * n / M;
    x[i] = Pt.val(Pt.at(ph), ph, (double)n / M);
    cs[i] = std::cos(2 * M_PI * i / M);
    sn[i] = std::sin(2 * M_PI * i / M);
  }
  for (int m = 1; m < H; ++m) {
    double a = 0, b = 0;
    for (int i = 0; i < M; ++i) { const int k = (int)((long)m * i % M); a += x[i] * cs[k]; b += x[i] * sn[k]; }
    o[m] = std::hypot(a, b) / M * 2;
  }
  return o;
}
void fractalPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  FractalBox G(v, z);
  crk::Pat Pt;
  Pt.P = G.P;
  const int n = G.P.n, Nx = std::max(64, (int)((G.x1 - G.x0) * 2));
  const double dps = (double)n / Nx * .5;
  for (float f : {0.f, .5f, 1.f}) {
    hline(c, G.y(f), G.x0, G.x1, stroke(white(f > 0 ? .07f : .22f), 1));
    if (f > 0) text(c, a, f == 1 ? "100%" : "50%", G.x1, G.y(f) - 2, white(.28f), 8, 2);
  }
  for (int k = 0; k < n; ++k) {
    const crk::Pulse q = Pt.get(k);
    vline(c, G.x(q.s), G.y0 - 4, G.y1, stroke(white(.05f), 1));
    text(c, a, std::string(1, "ABCDEFGH"[q.j]), G.x(q.s + std::min(q.L > 0 ? q.L : q.gap, q.gap) / 2), G.y1 + 13, white(.7f), 10, 1, true);
  }
  if (u.draw) {  // the pen's grid: quarter steps faint, steps stronger, beats and bars strongest
    for (int i = 0; i <= n * 4; ++i) {
      const double ph = i / 4.;
      float al = i % 4 == 0 ? .14f : .06f;
      if (G.bps > 0 && v.text("kf", "off") == "off")
        if (const double b = ph * G.bps; std::fabs(b - std::round(b)) < 1e-9) al = (long)std::lround(b) % 4 == 0 ? .4f : .26f;
      vline(c, G.x(ph), G.y0 - 4, G.y1, stroke(withAlpha(kCyan, al), 1));
    }
    for (float f : {.25f, .5f, .75f}) hline(c, G.y(f), G.x0, G.x1, stroke(withAlpha(kCyan, f == .5f ? .08f : .05f), 1));
  }
  SkPathBuilder p;
  for (int i = 0; i <= Nx; ++i) {
    const double ph = (double)n * i / Nx;
    const float X = G.x0 + (G.x1 - G.x0) * i / Nx, Y = G.y(Pt.val(Pt.at(ph), ph, dps));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  area(c, p, G.x0, G.x1, G.y1, down(G.y0, G.y1, withAlpha(kPink, .55f), withAlpha(kPink, .08f)), stroke(kPink, 1.4f));
  const float tx = std::max(G.x0, u.tools + 4);  // beside the picture's buttons
  if (u.draw) text(c, a, "Draw left to right, over any part to change it", tx, 14, withAlpha(kCyan, .95f), 9.5f, 0, true);
  else {
    const double per = n / G.hz;
    std::string lab = G.hz >= 100 ? fmt("%.0f Hz pulses", G.hz) : fmt("%.1f pulses a second", G.hz);
    if (G.sy) {
      static const std::pair<double, const char*> N[] = {{4, "1/1"}, {2, "1/2"}, {4 / 3., "1/2T"}, {1, "1/4"}, {2 / 3., "1/4T"}, {.5, "1/8"}, {1 / 3., "1/8T"},
                                                         {.25, "1/16"}, {1 / 6., "1/16T"}, {.125, "1/32"}, {1 / 12., "1/32T"}, {.0625, "1/64"}};
      for (auto& [b, t] : N) if (std::fabs(b - G.bps) < 1e-6) lab = std::string(t) + " per step";
    }
    text(c, a, (v.text("kf", "off") != "off" ? "pulses follow the key · " : "") + std::string(G.P.md ? "Pump · " : "") + lab + " · one round " +
                   (per >= 1 ? fmt("%.2f s", per) : fmt(per >= .01 ? "%.0f ms" : "%.2f ms", per * 1000)), tx, 14, white(.6f), 9.5f);
  }
  // below: slow, one bar at the real speed; fast, the tone the pattern makes
  const float ly0 = G.y1 + 30, ly1 = z.height() - 16;
  if (G.hz < 20) {
    const double cnt = 4 * 60 / gBpm * G.hz;
    for (int b = 0; b <= 4; ++b) vline(c, G.x0 + (G.x1 - G.x0) * b / 4, ly0, ly1, stroke(white(.12f), 1));
    SkPathBuilder q;
    q.moveTo(G.x0, ly1);
    const int N = (int)(G.x1 - G.x0);
    for (int i = 0; i <= N; ++i) {
      const double ph = cnt * i / N;
      q.lineTo(G.x0 + i, ly1 - (float)Pt.val(Pt.at(ph), ph, cnt / N * .5) * (ly1 - ly0));
    }
    q.lineTo(G.x1, ly1).close();
    c->drawPath(q.detach(), fill(withAlpha(kPink, .35f)));
    text(c, a, "one bar", G.x1, ly0 - 4, white(.35f), 8.5f, 2);
    return;
  }
  const auto& A = memo<std::vector<double>>(keyOf(a.s, "tone"), [&] { return fractalTone(G); });
  auto xf = [&](double f) { return G.x0 + (float)(std::log(f / 20) / std::log(1000.)) * (G.x1 - G.x0); };
  for (double f : {20., 50., 100., 200., 500., 1000., 2000., 5000., 10000., 20000.}) {
    vline(c, xf(f), ly0, ly1, stroke(white(.07f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), xf(f), ly1 + 11, white(.35f), 8, f == 20 ? 0 : f == 20000 ? 2 : 1);
  }
  const double fs = G.hz / n;
  double mx = 1e-9;
  for (size_t m = 1; m < A.size(); ++m) if (m * fs <= 20000) mx = std::max(mx, A[m]);
  float last = -9;
  for (size_t m = 1; m < A.size() && m * fs <= 20000; ++m) {
    const bool main = m % n == 0;
    const float X = m * fs < 20 ? -1 : xf(m * fs);
    if (X < 0 || A[m] < mx * 1e-3 || (X - last < 1 && !main)) continue;
    last = X;
    const float Y = ly0 + (float)clampd(-20 * std::log10(A[m] / mx) / 60, 0, 1) * (ly1 - ly0);
    c->drawRect(SkRect::MakeLTRB(X - (main ? 1.5f : 1), Y, X + (main ? 1.5f : 1), ly1), fill(main ? kPink : 0xbfffc8e1));
  }
  text(c, a, "the tone it makes: " + fmt(G.hz < 100 ? "%.1f" : "%.0f", G.hz) + " pulses a second", G.x0, ly0 - 4, white(.45f), 8.5f);
}
void fractalMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // where the pattern is
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  FractalBox G(v, z);
  const double t = std::max(0., a.heard->age(*n));
  const float ly0 = G.y1 + 30, ly1 = z.height() - 16;
  const bool key = v.text("kf", "off") != "off";
  if (!key && G.hz < 20) {
    crk::Pat Pt;
    Pt.P = G.P;
    const double ph = std::fmod(t * G.hz, (double)G.P.n);
    playline(c, G.x(ph), G.y0 - 4, G.y1, .5f);
    spot(c, G.x(ph), G.y(Pt.val(Pt.at(ph), ph, .02)), 3.4f, SK_ColorWHITE, 1);
    const double bar = 4 * 60 / gBpm;
    playline(c, G.x0 + (G.x1 - G.x0) * (float)(std::fmod(t, bar) / bar), ly0, ly1, .7f);
    return;
  }
  // too fast to follow with the eye: the pattern glows as loud as it sounds
  const float l = (float)a.heard->env(.005, .2, .8, v("rel", .1));
  c->drawRect(SkRect::MakeLTRB(G.x0, G.y0, G.x1, G.y1), fill(withAlpha(kPink, .16f * l)));
  c->drawRect(SkRect::MakeLTRB(G.x0, ly0, G.x1, ly1), fill(withAlpha(kPink, .12f * l)));
}
double fractalTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("rel", .1) + .1, .15, 6); }
// the first drag of a length or an edge starts from the dials, so nothing jumps
void fractalSeed(DeviceState& s, double len, double shp) {
  if (auto it = s.v.find("cd"); it != s.v.end() && it->second >= .5) return;
  for (int i = 1; i <= 8; ++i) {
    s.v["d" + std::to_string(i)] = len;
    s.v["h" + std::to_string(i)] = shp;
  }
  s.v["cd"] = 1;
}
void fractalHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi& u, std::vector<PicHandle>& o) {
  V v{d, s};
  FractalBox G(v, z);
  if (u.draw || G.P.nw) return;  // a drawing has no handles
  crk::Pat Pt;
  Pt.P = G.P;
  const double len = v("len", 45), shp = v("shp", 15);
  std::vector<std::string> own;
  if (!G.P.cd) {  // what the seed moves goes out with the first drag
    own.push_back("cd");
    for (int i = 1; i <= 8; ++i) { own.push_back("d" + std::to_string(i)); own.push_back("h" + std::to_string(i)); }
  }
  for (int k = 0; k < G.P.n; ++k) {
    const crk::Pulse q = Pt.get(k);
    const std::string n = std::to_string(q.j + 1), step(1, "ABCDEFGH"[q.j]);
    const float xs = G.x(q.s), xe = G.x(q.s + std::min(q.L, q.gap)), sw = G.x(q.s + q.gap) - xs, y = G.y(G.P.lv[q.j]);
    auto keys = [&](const std::string& k) { auto l = own; if (std::find(l.begin(), l.end(), k) == l.end()) l.push_back(k); return l; };
    PicHandle h = handle("len" + n, xe, G.y0 - 4, kCyan, step + " length " + pct((G.P.cd ? G.P.dd[q.j] : G.P.d) * 100), keys("d" + n),
                         [=](DeviceState& s, SkPoint p, SkPoint) {
                           fractalSeed(s, len, shp);
                           s.v["d" + n] = std::round(clampd((p.x() - xs) / sw * 100, 2, 100));
                         });
    h.look = PicHandle::Line;
    h.reach = 5;
    h.y1 = G.y1;
    o.push_back(h);
    if (!G.P.md) {
      const double r = G.P.cd ? G.P.hh[q.j] : G.P.sh;
      h = handle("rd" + n, G.x(q.s + q.e), y, kCyan, step + (r < .02 ? " sharp" : " round " + pct(r * 100)), keys("h" + n), [=](DeviceState& s, SkPoint p, SkPoint) {
        fractalSeed(s, len, shp);
        s.v["h" + n] = std::round(clampd(xe > xs ? (p.x() - xs) / ((xe - xs) / 2) : 0, 0, 1) * 100);
      });
      h.look = PicHandle::Ring;
      h.reach = 10;
      o.push_back(h);
    }
    const float y0 = G.y0, y1 = G.y1;
    h = handle("lv" + n, (xs + xe) / 2, y, 0xffd4faff, step + " " + pct(G.P.lv[q.j] * 100), {"l" + n},
               [=](DeviceState& s, SkPoint p, SkPoint) { s.v["l" + n] = std::round(clampd((y1 - p.y()) / (y1 - y0), 0, 1) * 100); });
    h.look = PicHandle::Bright;
    h.reach = 10;
    o.push_back(h);
  }
}

// ================================================================================================= Sub: one cycle, its overtones
constexpr SkColor kLime = 0xffb8f24a;
constexpr int kSubNote = 31;
struct SubBox {
  float x0 = 14, x1, yb, wy0 = 10, wy1, sy0;
  explicit SubBox(SkSize z) : x1(z.width() - 14), yb(z.height() - 22), wy1(std::round(z.height() * .33f)), sy0(wy1 + 24) {}
  float x(double f) const { return x0 + (float)(std::log(f / 20) / std::log(100.)) * (x1 - x0); }
  double hz(float x) const { return 20 * std::pow(100., (x - x0) / (x1 - x0)); }
  float y(double db) const { return sy0 + (float)clampd(-db / 60, 0, 1) * (yb - sy0); }
};
const sound::Overtones& subTones(const DeviceState& s) {
  return memo<sound::Overtones>(keyOf(s), [&] {
    auto w = s.s.find("wv");
    return sound::sub(s.v, w == s.s.end() ? "t" : w->second, kSubNote);
  });
}
bool subSameStart(const V& v) { auto it = v.s.s.find("rt"); return it != v.s.s.end() ? it->second != "0" : v("rt", 1) >= .5; }
void subPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SubBox G(z);
  const auto& S = subTones(a.s);
  {  // one cycle of the wave
    const int N = (int)(G.x1 - G.x0);
    std::vector<double> ys(N + 1);
    double pk = 0;
    for (int i = 0; i <= N; ++i) {
      double y = 0;
      for (int k = 1; k <= S.n; ++k) y += S.a[k] * std::sin(2 * M_PI * i * k / N) + S.b[k] * std::cos(2 * M_PI * i * k / N);
      ys[i] = y;
      pk = std::max(pk, std::fabs(y));
    }
    const float my = (G.wy0 + G.wy1) / 2, am = (G.wy1 - G.wy0) / 2 - 2;
    hline(c, my, G.x0, G.x1, stroke(white(.09f), 1));
    SkPathBuilder p;
    for (int i = 0; i <= N; ++i) {
      const float y = my - (float)(ys[i] / std::max(1.0, pk)) * am;
      if (i) p.lineTo(G.x0 + i, y); else p.moveTo(G.x0, y);
    }
    area(c, p, G.x0, G.x1, my, fill(withAlpha(kLime, .07f)), stroke(withAlpha(kLime, .85f), 1.5f));
    if (subSameStart(v)) {
      const float px = G.x0 + (G.x1 - G.x0) * (float)(std::fmod(v("ph", 0) + 360, 360) / 360);
      c->drawLine(px + .5f, G.wy0, px + .5f, G.wy1, stroke(white(.5f), 1, true, 2, 3));
      text(c, a, "start", px + 4, G.wy0 + 8, white(.5f), 8.5f);
    }
  }
  {  // what small speakers cannot play
    const float xb = G.x(120);
    SkPoint q[2] = {{G.x0, 0}, {xb + 14, 0}};
    SkColor cs[3] = {0x21ff6b6b, 0x1aff6b6b, 0x00ff6b6b};
    SkScalar st[3] = {0, .85f, 1};
    SkPaint p;
    if (!ui::flatLook()) p.setShader(SkGradientShader::MakeLinear(q, cs, st, 3, SkTileMode::kClamp));
    else p = fill(cs[1]);
    c->drawRect(SkRect::MakeLTRB(G.x0, G.sy0, ui::flatLook() ? xb : xb + 14, G.yb), p);
    text(c, a, "Small speakers cannot play this", G.x0 + 4, G.sy0 + 11, 0xbfff8c8c, 9);
  }
  for (double d : {-20., -40.}) {
    hline(c, G.y(d), G.x0, G.x1, stroke(white(.06f), 1));
    text(c, a, fmt("%.0f dB", d), G.x1, G.y(d) - 2, white(.28f), 8, 2);
  }
  for (double f : {20., 30., 40., 60., 100., 200., 500., 1000., 2000.}) {
    const bool mk = f == 30 || f == 40 || f == 60;
    vline(c, G.x(f), G.sy0, G.yb, stroke(white(mk ? .3f : .08f), 1, mk));
    text(c, a, f == 2000 ? "2k Hz" : f >= 1000 ? "1k" : fmt("%.0f", f), G.x(f), G.yb + 11, white(mk ? .85f : .4f), mk ? 9.5f : 8.5f, f == 20 ? 0 : f == 2000 ? 2 : 1);
  }
  for (int p = 16; p <= 96; ++p) {  // the keys above the scale
    const double f = hzOf(p);
    const bool C = p % 12 == 0;
    if (f < 20 || f > 2000 || (!C && f > 270)) continue;
    vline(c, G.x(f), G.sy0 - (C ? 6 : 3), G.sy0, stroke(white(C ? .4f : .14f), 1));
    if (C) text(c, a, noteName(p), G.x(f), G.sy0 - 8, white(.45f), 8.5f, 1);
  }
  hline(c, G.sy0, G.x0, G.x1, stroke(white(.14f), 1));
  hline(c, G.yb, G.x0, G.x1, stroke(white(.14f), 1));
  for (int k = S.n; k >= 1; --k) {
    const double f = k * S.f, m = std::hypot(S.a[k], S.b[k]);
    if (f > 2000 || f < 20 || m < 1e-3) continue;
    const float w = k == 1 ? 7 : 3, y = G.y(20 * std::log10(m));
    c->drawRect(SkRect::MakeLTRB(G.x(f) - w / 2, y, G.x(f) + w / 2, G.yb), fill(withAlpha(kLime, k == 1 ? .9f : .6f)));
    if (k >= 2 && k <= 9 && m >= .004) text(c, a, std::to_string(k), G.x(f), y - 3, white(.55f), 8, 1);
  }
  if (S.n) {
    const float fx = G.x(clampd(S.f, 20, 2000)), y = std::max(G.sy0 + 27, G.y(20 * std::log10(std::max(1e-6, std::hypot(S.a[1], S.b[1])))) + 12);
    const std::string lab = noteName(kSubNote + 12 * (int)std::lround(v("oc", 0))) + "  " + fmt(S.f < 100 ? "%.1f Hz" : "%.0f Hz", S.f);
    text(c, a, lab, fx + 9, y, kLime, 11, 0, true);
  }
}
void subMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the overtones of the key that plays
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  SubBox G(z);
  const auto& S = subTones(a.s);
  const float l = (float)a.heard->env(*n, .005, .1, 1, v("rel", .1));
  const double f0 = S.f * std::pow(2., (n->pitch - kSubNote) / 12.);
  for (int k = 1; k <= S.n; ++k) {
    const double f = k * f0, m = std::hypot(S.a[k], S.b[k]) * l;
    if (f > 2000) break;
    if (f < 20 || m < 1e-3) continue;
    const float w = k == 1 ? 7 : 3;
    c->drawRect(SkRect::MakeLTRB(G.x(f) - w / 2, G.y(20 * std::log10(m)), G.x(f) + w / 2, G.yb), fill(white(k == 1 ? .9f : .55f)));
  }
  text(c, a, noteName(n->pitch + 12 * (int)std::lround(v("oc", 0))) + fmt("  %.1f Hz", f0), G.x1 - 24, G.sy0 + 11, white(.4f + .6f * l), 11, 2, true);
}
double subTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("rel", .1) + .1, .15, 6); }
void subHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SubBox G(z);
  const auto& S = subTones(s);
  for (int k : {2, 3}) {
    const double f = k * S.f, m = k <= S.n ? std::hypot(S.a[k], S.b[k]) : 0;
    if (f > 2000) continue;
    const std::string key = "h" + std::to_string(k);
    const double v0 = v(key.c_str());
    o.push_back(handle(key, G.x(f), m > 1e-3 ? G.y(20 * std::log10(m)) : G.yb - 5, kLime, std::string(k == 2 ? "2nd" : "3rd") + " overtone " + pct(v0), {key},
                       [G, key, v0](DeviceState& s, SkPoint, SkPoint q) { s.v[key] = clampd(v0 - q.y() / (G.yb - G.sy0) * 140, 0, 100); }));
  }
  const double cut = v("cut", 20000);
  o.push_back(handle("cut", cut >= 19500 ? G.x1 : G.x(clampd(cut, 20, 2000)), G.sy0, 0xffffd27a, cut >= 19500 ? "Low pass open" : "Low pass " + hzText(cut), {"cut"},
                     [G](DeviceState& s, SkPoint p, SkPoint) { s.v["cut"] = p.x() >= G.x1 - 3 ? 20000 : clampd(G.hz(p.x()), 40, 20000); }));
  if (subSameStart(v)) {
    const double ph = v("ph", 0);
    o.push_back(handle("ph", G.x0 + (G.x1 - G.x0) * (float)(std::fmod(ph + 360, 360) / 360), G.wy1 - 5, SK_ColorWHITE, fmt("Start %.0f°", ph), {"ph"},
                       [G](DeviceState& s, SkPoint p, SkPoint) { s.v["ph"] = clampd(std::round((p.x() - G.x0) / (G.x1 - G.x0) * 360), 0, 360); }));
  }
}

// ================================================================================================= Psy Bass: one beat between two kicks
constexpr SkColor kMagenta = 0xffff5ec8, kGold = 0xffffd666;
constexpr int kPsyNote = 33;
// a switch or choice of Psy Bass: kept as text once the panel has read it, a number in an older state
double psySw(const DeviceState& s, const char* k, double dflt) {
  auto t = s.s.find(k);
  if (t != s.s.end() && !t->second.empty()) return t->second == "true" ? 1 : std::atof(t->second.c_str());
  auto n = s.v.find(k);
  return n == s.v.end() ? dflt : n->second;
}
// the ready-made rolls: 0 silent, 1 on, 2 accent; the octave of each step; steps in a beat
struct PsyRoll { const char *id, *pat, *poc; int pdv; };
constexpr PsyRoll kPsyRolls[] = {
    {"kbbb", "0111011101110111", "0000000000000000", 4}, {"soft", "0122012201220122", "0000000000000000", 4},
    {"gal", "0011001100110011", "0000000000000000", 4},  {"off", "0010001000100010", "0000000000000000", 4},
    {"trip", "011011011011", "000000000000", 3},         {"oct", "0111011101110111", "0000000+0000000+", 4},
    {"run", "1111111111111111", "0000000000000000", 4},  {"bar", "0111011101110110", "0000000000000000", 4}};
struct PsyStep { int at = 0, len = 1, oct = 0; bool accent = false; };  // len: steps to the next one that sounds, or the next beat
struct PsyBox {
  float x0 = 14, x1, wy0 = 22, wy1, sy0, yb;
  double beat, stp;
  int pdv = 4;
  bool roll;
  std::string pat, poc;         // one bar
  std::vector<PsyStep> steps;   // the ones of the first beat that sound
  PsyBox(const V& v, SkSize z) : x1(z.width() - 14), yb(z.height() - 20), beat(60 / gBpm), roll(psySw(v.s, "pon", 0) >= .5) {
    wy1 = std::round(z.height() * (roll ? .56f : .6f));
    sy0 = wy1 + 20;
    if (roll) pdv = std::lround(psySw(v.s, "pdv", 4)) == 3 ? 3 : 4;
    stp = beat / pdv;
    pat = v.text("pat", kPsyRolls[0].pat);
    poc = v.text("poc", kPsyRolls[0].poc);
    pat.resize(bar(), '0');
    poc.resize(bar(), '0');
    for (int s = 0; s < pdv; ++s) {
      if (roll ? pat[s] == '0' : s == 0) continue;
      PsyStep q{s};
      if (roll) {
        while (pat[(s + q.len) % bar()] == '0' && (s + q.len) % pdv) ++q.len;
        q.oct = poc[s] == '+' ? 1 : poc[s] == '-' ? -1 : 0;
        q.accent = pat[s] == '2';
      }
      steps.push_back(q);
    }
  }
  int bar() const { return pdv * 4; }
  // the steps of the bar under the note: on, off or accent above, the octave below
  SkRect cell(int i, bool oct) const {
    const float w = (x1 - x0) / bar(), h = yb - sy0, x = x0 + i * w;
    return oct ? SkRect::MakeLTRB(x + 1.5f, sy0 + h * .66f, x + w - 1.5f, yb) : SkRect::MakeLTRB(x + 1.5f, sy0, x + w - 1.5f, sy0 + h * .66f - 3);
  }
  float x(double t) const { return x0 + (float)((t / beat + .04) / 1.08) * (x1 - x0); }
  double t(float x) const { return ((x - x0) / (x1 - x0) * 1.08 - .04) * beat; }
  float xf(double f) const { return x0 + (float)(std::log(f / 20) / std::log(250.)) * (x1 - x0); }
  double hz(float x) const { return 20 * std::pow(250., (x - x0) / (x1 - x0)); }
};
struct PsyLook { sound::PsyNote n; std::vector<double> tones; };
const PsyLook& psyNote(const DeviceState& s, int pdv = 4, const PsyStep& at = {}) {
  return memo<PsyLook>(keyOf(s, fmt("%.2f %d %d %d", gBpm, pdv, at.len, at.oct)), [&] {
    PsyLook o;
    auto ft = s.s.find("ft");
    auto v = s.v;
    for (auto [k, d] : {std::pair{"go", 1}, {"rt", 1}, {"snap", 0}, {"so", 0}, {"oc", 0}}) v[k] = psySw(s, k, d);
    o.n = sound::psy(v, ft == s.s.end() ? "" : ft->second, kPsyNote + 12 * at.oct, gBpm * pdv / 4 / at.len);
    const int L = o.n.last + 1;  // its overtones, through a Hann window
    double sum = 0;
    std::vector<double> w(L);
    for (int i = 0; i < L; ++i) sum += w[i] = .5 - .5 * std::cos(2 * M_PI * (i + .5) / L);
    for (int k = 1; k * o.n.f < 5000 && k <= 120; ++k) {
      double re = 0, im = 0;
      const double om = 2 * M_PI * k * o.n.f / o.n.sr, cw = std::cos(om), sw = std::sin(om);
      double cs = 1, sn = 0;  // turned on by a fixed step: no sine per sample
      for (int i = 0; i < L; ++i) {
        const double x = o.n.x[i] * w[i], c2 = cs * cw - sn * sw;
        re += x * cs;
        im += x * sn;
        sn = sn * cw + cs * sw;
        cs = c2;
      }
      o.tones.push_back(std::hypot(re, im) * 2 / std::max(1e-9, sum));
    }
    return o;
  });
}
void psySteps(SkCanvas* c, const PicArgs& a, const PsyBox& G) {
  for (int i = 0; i < G.bar(); ++i) {
    const SkRect r = G.cell(i, false), o = G.cell(i, true);
    const char p = G.pat[i], q = G.poc[i];
    c->drawRRect(cornered(r, 3), fill(white(i / G.pdv % 2 ? .05f : .09f)));
    if (p != '0') {
      const SkRect on = SkRect::MakeLTRB(r.left(), p == '2' ? r.top() : r.top() + r.height() * .38f, r.right(), r.bottom());
      c->drawRRect(cornered(on, 3), fill(p == '2' ? kGold : withAlpha(kMagenta, .8f)));
    }
    if (i % G.pdv == 0) c->drawRect(SkRect::MakeXYWH(r.left(), r.top() - 4, r.width(), 1.5f), fill(0xd9ff7878));  // a kick
    c->drawRRect(cornered(o, 3), fill(q == '0' ? white(.05f) : withAlpha(kMagenta, p == '0' ? .15f : .4f)));
    text(c, a, q == '+' ? "+8" : q == '-' ? "-8" : "0", o.centerX(), o.centerY() + 3, white(q == '0' || p == '0' ? .3f : .95f), 8.5f, 1, q != '0');
  }
  text(c, a, "Click a step: on, accent, off", G.x0, G.yb + 12, white(.45f), 8.5f);
  text(c, a, "Below it: an octave up or down", G.x1, G.yb + 12, white(.45f), 8.5f, 2);
}
// a click on a step: silent, on, accent; on the row below it: as played, an octave up, one down
bool psyTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  PsyBox G(V{d, s}, z);
  if (!G.roll) return false;
  for (int i = 0; i < G.bar(); ++i)
    for (bool oct : {false, true}) {
      if (!G.cell(i, oct).makeOutset(1.5f, 1.5f).contains(p.x(), p.y())) continue;
      char& x = oct ? G.poc[i] : G.pat[i];
      const std::string turn = oct ? "0+-" : "012";
      x = turn[(turn.find(x) + 1) % 3];
      s.s["pat"] = G.pat;
      s.s["poc"] = G.poc;
      s.s["ppk"] = "own";
      for (auto& r : kPsyRolls) if (r.pdv == G.pdv && G.pat == r.pat && G.poc == r.poc) s.s["ppk"] = r.id;
      keys = {"c:pat"};
      return true;
    }
  return false;
}
void psyPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  PsyBox G(v, z);
  const PsyLook R = psyNote(a.s, G.pdv, G.steps.empty() ? PsyStep{} : G.steps[0]);  // a copy: the memory of sounds may make room for the next ones
  const double sr = R.n.sr;
  const float my = (G.wy0 + G.wy1) / 2, am = (G.wy1 - G.wy0) / 2 - 3;
  for (int s = 1; s < G.pdv; ++s) vline(c, G.x(s * G.stp), G.wy0, G.wy1, stroke(white(.08f), 1));
  for (int k : {0, 1}) {
    const float x = G.x(k * G.beat), kw = std::max(3.f, G.x(G.beat * .2) - G.x(0));
    SkPoint q[2] = {{x, 0}, {x + kw, 0}};
    SkColor cs[2] = {0x52ff6b6b, 0x00ff6b6b};
    SkPaint p;
    if (ui::flatLook()) p = fill(ui::flatRun(cs[0], cs[1]));
    else p.setShader(SkGradientShader::MakeLinear(q, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(SkRect::MakeXYWH(x, G.wy0, kw, G.wy1 - G.wy0), p);
    vline(c, x, G.wy0 - 2, G.wy1 + 2, stroke(0xd9ff7878, 1.5f));
    text(c, a, k ? "Next kick" : "Kick", x + (k ? -4 : 4), G.wy0 + (k ? 9 : -6), 0xe6ff9696, 9, k ? 2 : 0, true);
  }
  hline(c, my, G.x0, G.x1, stroke(white(.1f), 1));
  const double acc = std::pow(10.0, v("acc", 4) / 20);
  double pk = 1e-6;
  double end = 0;
  for (auto& q : G.steps) {
    const PsyLook& S = psyNote(a.s, G.pdv, q);
    for (float x : S.n.x) pk = std::max(pk, std::fabs(x) * (q.accent ? acc : 1));
    end = q.at * G.stp + S.n.last / sr;
  }
  for (auto& q : G.steps) {
    const PsyLook& S = psyNote(a.s, G.pdv, q);
    const bool ac = q.accent;
    const double ts = q.at * G.stp;
    const float px0 = std::floor(G.x(ts)), px1 = std::ceil(G.x(ts + S.n.last / sr));
    SkPathBuilder w, e, f;
    bool first = true;
    for (float px = px0; px <= px1; ++px) {
      const int i0 = std::max(0, (int)((G.t(px) - ts) * sr)), i1 = std::min((int)S.n.x.size(), std::max(i0 + 1, (int)((G.t(px + 1) - ts) * sr)));
      if (i0 >= i1) continue;
      float l = 0, h = 0;
      for (int i = i0; i < i1; ++i) { l = std::min(l, S.n.x[i]); h = std::max(h, S.n.x[i]); }
      const float g = (float)((ac ? acc : 1) / pk) * am;
      w.moveTo(px + .5f, my - h * g - .3f).lineTo(px + .5f, my - l * g + .3f);
      auto y = [&](float v) { return G.wy0 + 2 + (1 - v) * (G.wy1 - G.wy0 - 4); };
      if (first) { e.moveTo(px, y(S.n.amp[i0])); f.moveTo(px, y(S.n.flt[i0])); first = false; }
      else { e.lineTo(px, y(S.n.amp[i0])); f.lineTo(px, y(S.n.flt[i0])); }
    }
    c->drawPath(w.detach(), stroke(withAlpha(kMagenta, .85f), 1));
    c->drawPath(e.detach(), stroke(white(.75f), 1));
    c->drawPath(f.detach(), stroke(withAlpha(kGold, .85f), 1, true, 3, 2));
  }
  if (!G.steps.empty()) {  // the gap before the next kick
    const double te = end;
    const float xa = G.x(te), xb = G.x(G.beat);
    if (te < G.beat) {
      c->drawRect(SkRect::MakeLTRB(xa, G.wy1 - 12, xb, G.wy1), fill(0x1a78dca0));
      c->drawLine(xa, G.wy1 - 6.5f, xb, G.wy1 - 6.5f, stroke(0x9978dca0, 1));
      text(c, a, fmt("silent %.0f ms", (G.beat - te) * 1000), (xa + xb) / 2, G.wy1 - 15, 0xf296ebb4, 9, 1, true);
    } else text(c, a, "rings into the kick", xb - 4, G.wy1 - 15, 0xffff6b6b, 9, 2, true);
  }
  text(c, a, fmt("%.4g BPM · %s %.0f ms · sounds %.0f ms", gBpm, G.pdv == 3 ? "triplet" : "16th", G.stp * 1000, R.n.last / sr * 1000), (G.x0 + G.x1) / 2, G.wy0 - 6, white(.5f), 9, 1);
  text(c, a, "level", G.x0 + 2, G.wy1 + 11, white(.55f), 8.5f);
  c->drawRect(SkRect::MakeXYWH(G.x0 + 28, G.wy1 + 7, 10, 1.5f), fill(white(.75f)));
  text(c, a, "filter", G.x0 + 44, G.wy1 + 11, withAlpha(kGold, .85f), 8.5f);
  c->drawRect(SkRect::MakeXYWH(G.x0 + 70, G.wy1 + 7, 10, 1.5f), fill(withAlpha(kGold, .85f)));
  if (G.roll) return psySteps(c, a, G);
  // the overtones of one note
  hline(c, G.sy0, G.x0, G.x1, stroke(white(.14f), 1));
  hline(c, G.yb, G.x0, G.x1, stroke(white(.14f), 1));
  for (double f : {30., 50., 100., 200., 500., 1000., 2000., 5000.}) {
    vline(c, G.xf(f), G.sy0, G.yb, stroke(white(.07f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.xf(f), G.yb + 12, white(.4f), 8.5f, f == 5000 ? 2 : 1);
  }
  double mx = 1e-9;
  for (double t : R.tones) mx = std::max(mx, t);
  for (int k = (int)R.tones.size(); k >= 1; --k) {
    const double d = 20 * std::log10(R.tones[k - 1] / mx + 1e-12);
    if (d < -60) continue;
    const float X = G.xf(k * R.n.f), w = k == 1 ? 7 : 2.5f;
    c->drawRect(SkRect::MakeLTRB(X - w / 2, G.sy0 + (float)clampd(-d / 60, 0, 1) * (G.yb - G.sy0), X + w / 2, G.yb), fill(withAlpha(kMagenta, k == 1 ? 1 : .55f)));
  }
  text(c, a, noteName(kPsyNote + 12 * (int)std::lround(psySw(a.s, "oc", 0))) + "  " + fmt(R.n.f < 100 ? "%.1f Hz" : "%.0f Hz", R.n.f), G.xf(R.n.f) + 9, G.sy0 + 12, kMagenta, 11, 0, true);
  const float cx = G.xf(clampd(v("cut", 420), 20, 5000));
  c->drawLine(cx + .5f, G.sy0, cx + .5f, G.yb, stroke(withAlpha(kGold, .4f), 1, true));
}
void psyMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // through the note that plays, step by step
  const auto* n = a.heard->last();
  if (!n) return;
  V v{a.d, a.s};
  PsyBox G(v, z);
  const double t = a.heard->age(*n), l = std::min(a.heard->dur(*n) + v("ar", .02), G.stp);
  if (G.roll) {  // its own pattern: one beat, again and again
    if (t < a.heard->dur(*n) + .05) playline(c, G.x(std::fmod(t, G.beat)), G.wy0, G.wy1);
    return;
  }
  if (t < 0 || t > l) return;
  playline(c, G.x(G.steps[(size_t)n->seq % G.steps.size()].at * G.stp + t), G.wy0, G.wy1);
}
void psyHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  PsyBox G(v, z);
  if (!G.steps.empty() && psySw(s, "go", 1) >= .5) {
    const PsyStep& q = G.steps.back();
    const PsyLook& R = psyNote(s, G.pdv, q);
    const double g0 = v("gt", 62);
    const float sw = G.x(G.stp * q.len) - G.x(0);
    o.push_back(handle("gt", G.x(q.at * G.stp + R.n.last / R.n.sr), G.wy1 - 6.5f, 0xff96ebb4, "Gate " + pct(g0), {"gt"},
                       [g0, sw](DeviceState& s, SkPoint, SkPoint q) { s.v["gt"] = clampd(g0 + q.x() / sw * 100, 20, 95); }));
  }
  if (G.roll) return;
  const float ya = G.sy0 + 4, yr = (G.yb - G.sy0) * .55f;
  const double cut = v("cut", 420), res = v("res", 10);
  o.push_back(handle("cut", G.xf(clampd(cut, 20, 5000)), ya + (float)(1 - res / 95) * yr, kGold, hzText(cut) + " · reso " + pct(res), {"cut", "res"},
                     [G, ya, yr](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["cut"] = clampd(G.hz(p.x()), 40, 8000);
                       s.v["res"] = clampd((1 - (p.y() - ya) / yr) * 95, 0, 95);
                     }));
}

}  // namespace

bool psyRollPicked(DeviceState& s, const std::string& key) {
  const int pdv = std::lround(psySw(s, "pdv", 4)) == 3 ? 3 : 4;
  const PsyRoll* to = nullptr;
  for (auto& r : kPsyRolls) {
    if (key == "c:ppk" && s.s["ppk"] == r.id) to = &r;
    if (key == "c:pdv" && !to && r.pdv == pdv) to = &r;
  }
  if (key == "c:pdv") for (auto& r : kPsyRolls) if (s.s["ppk"] == r.id && r.pdv == pdv) return false;
  if (!to) return false;
  s.s["ppk"] = to->id;
  s.s["pat"] = to->pat;
  s.s["poc"] = to->poc;
  s.s["pdv"] = std::to_string(to->pdv);
  return true;
}

const InstPic* instPic(const std::string& type) {
  static const std::map<std::string, InstPic> m = [] {
    std::map<std::string, InstPic> o;
    for (const char* t : {"saw", "square", "sub", "bass", "reese", "pad", "strings", "pluck", "keys"}) o[t] = {240, basicPaint, basicHandles};
    o["acid"] = {260, acidPaint, acidHandles};
    o["growl"] = {300, growlPaint, growlHandles, false, false, true};
    o["fm6"] = {420, fm6Paint, fm6Handles};
    for (const char* t : {"zsnare", "zclap", "zhat", "ztom"}) o[t] = {300, drumPaint, drumHandles, false, false, true, 60};
    o["kick"] = {400, kickPaint, kickHandles, true, true, true};
    o["crk"] = {420, fractalPaint, fractalHandles, true};
    o["sbass"] = {420, subPaint, subHandles};
    o["psyb"] = {440, psyPaint, psyHandles};
    o["drums"] = {pads::kWidth, [](SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) { pads::paint(c, z, a, u.hover); },
                  [](const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}, false, false, true, 36, true};
    for (const char* t : {"saw", "square", "sub", "bass", "reese", "pad", "strings", "pluck", "keys"}) o[t].move = basicMove;
    o["acid"].move = acidMove;
    o["acid"].tail = [](const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("dec", .3) * 2, .3, 3); };
    o["growl"].move = growlMove;
    o["fm6"].move = fm6Move;
    for (const char* t : {"zsnare", "zclap", "zhat", "ztom"}) { o[t].move = drumMove; o[t].tail = drumTail; }
    o["kick"].move = kickMove;
    o["kick"].tail = drumTail;
    o["crk"].move = fractalMove;
    o["crk"].tail = fractalTail;
    o["sbass"].move = subMove;
    o["sbass"].tail = subTail;
    o["psyb"].move = psyMove;
    o["psyb"].tap = psyTap;
    o["drums"].move = [](SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { pads::light(c, z, a); };
    o["drums"].tail = [](const DeviceDef&, const DeviceState&) { return .35; };
    addPics2(o);
    addPics3(o);
    addPics4(o);
    addPics5(o);
    addPics6(o);
    addPics7(o);
    addPics8(o);
    addPics9(o);
    addPicsMeldo(o);
    addPicsEtrum(o);
    return o;
  }();
  auto it = m.find(type);
  return it == m.end() ? nullptr : &it->second;
}

// ------------------------------------------------------------------------------------------------- handles
int handleAt(const std::vector<PicHandle>& hs, SkPoint p) {
  int best = -1;
  float bd = 1e9f;
  for (int i = 0; i < (int)hs.size(); ++i) {
    if (hs[i].look == PicHandle::Line || hs[i].look == PicHandle::Box) continue;
    const float d = SkPoint::Distance({hs[i].x, hs[i].y}, p);
    if (d < hs[i].reach && (d < bd || (d == bd && hs[i].look == PicHandle::Bright))) { bd = d; best = i; }
  }
  if (best >= 0) return best;
  for (int i = 0; i < (int)hs.size(); ++i)  // the hairlines come after the dots
    if (hs[i].look == PicHandle::Line && std::fabs(hs[i].x - p.x()) < hs[i].reach && p.y() >= hs[i].y && p.y() <= hs[i].y1) return i;
  for (int i = 0; i < (int)hs.size(); ++i)
    if (hs[i].look == PicHandle::Box && hs[i].box.contains(p.x(), p.y())) return i;
  return -1;
}

void paintHandles(SkCanvas* c, SkSize z, const PicArgs& a, const std::vector<PicHandle>& hs, const std::string& hot, bool drag) {
  const PicHandle* H = nullptr;
  for (auto& q : hs) {
    const bool on = q.id == hot;
    if (on) H = &q;
    if (q.look == PicHandle::Line) { vline(c, q.x, q.y, q.y1, stroke(withAlpha(q.c, on ? .7f : .2f), 1)); continue; }
    if (q.look == PicHandle::Thumb) {
      const float w = on ? 2.5f : 1.5f;
      c->drawRect(SkRect::MakeLTRB(q.x - w, q.y - 8, q.x + w, q.y + 8), fill(on ? SK_ColorWHITE : white(.88f)));
      continue;
    }
    if (q.look == PicHandle::Box) { if (on) c->drawRect(q.box, fill(withAlpha(q.c, drag ? .3f : .18f))); continue; }
    if (on) {
      c->drawCircle(q.x, q.y, 11.5f, fill(withAlpha(q.c, drag ? .3f : .2f)));
      c->drawCircle(q.x, q.y, 6.5f, fill(q.c));
      c->drawCircle(q.x, q.y, 6.5f, stroke(SK_ColorWHITE, 1.6f));
    } else if (q.look == PicHandle::Ring) c->drawCircle(q.x, q.y, 2.5f, stroke(withAlpha(q.c, .65f), 1));
    else if (q.look == PicHandle::Bright) c->drawCircle(q.x, q.y, 3.4f, fill(q.c));
    else {
      c->drawCircle(q.x, q.y, 3.4f, fill(wellGround(0xff0b0c11)));
      c->drawCircle(q.x, q.y, 3.4f, stroke(q.c, 1.5f));
      c->drawCircle(q.x, q.y, 1.2f, fill(q.c));
    }
  }
  if (!H || H->tag.empty() || H->look == PicHandle::Thumb || !a.text) return;  // a slider's number stands in its bar
  auto p = a.text->paragraph(H->tag, 9, SK_ColorWHITE, 1000, true);
  const float w = p->getMaxIntrinsicWidth() + 10, y = H->look == PicHandle::Line ? H->y + 4 : H->y - 24 < 2 ? H->y + 10 : H->y - 24;
  const float x = std::clamp(H->x + 11, 2.f, std::max(2.f, z.width() - w - 2));
  SkRRect b = cornered(SkRect::MakeXYWH(x, y, w, 15), 4);
  c->drawRRect(b, fill(withAlpha(wellGround(0xff08090d), 0.90f)));
  c->drawRRect(b, stroke(withAlpha(H->c, .55f), 1));
  p->paint(c, x + 5, y + (15 - p->getHeight()) / 2);
}

// ------------------------------------------------------------------------------------------------- the pen
namespace {
// the Kick designer: the stroke changes the curve only where the pen passes
void kickStroke(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p) {
  KickBox G(V{d, s}, z, u);
  const int n = (int)u.cols.size(), xi = std::clamp((int)std::lround(p.x()), 0, n - 1);
  const float y = std::clamp(p.y(), (float)KickBox::kTop, G.a(0));
  if (u.pts.empty()) u.cols[xi] = y;
  else {
    const int a = (int)u.pts.back().x(), step = xi >= a ? 1 : -1;
    const float ya = u.pts.back().y();
    for (int i = a;; i += step) {
      u.cols[i] = xi == a ? y : ya + (y - ya) * (i - a) / (float)(xi - a);
      if (i == xi) break;
    }
  }
  u.pts = {{(float)xi, y}};
  sound::Curve o;
  auto put = [&](int i) {
    if (!u.amp) o.push_back({G.t((float)i), 12 * std::log2(G.hz(u.cols[i]) / hzOf(G.tune))});
    else o.push_back({std::min(1.0, G.t((float)i) / G.len), clampd((G.a(0) - u.cols[i]) / (G.a(0) - G.a(1)), 0, 1)});
  };
  int last = 0;
  for (int i = 0; i < n; i += 4) put(last = i);
  if (last != n - 1) put(n - 1);
  s.curves[u.amp ? "ac" : "pc"] = std::move(o);
}
// Fractal: 128 levels over one round as two hex digits each; outside the stroke the drawing stays as it was
void fractalStroke(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p) {
  if (u.pts.empty() || p.x() > u.pts.back().x()) u.pts.push_back(p);
  else u.pts.back().fY = p.y();  // never backwards
  FractalBox G(V{d, s}, z);
  const float W = G.x1 - G.x0;
  auto lev = [&](float y) { return (int)std::lround(clampd((G.y1 - y) / (G.y1 - G.y0), 0, 1) * 100); };
  int A[128];
  const float a = u.pts.front().x(), b = u.pts.back().x();
  const float a0 = a < G.x0 + 12 ? -1e9f : a, b0 = b > G.x1 - 12 ? 1e9f : b;
  size_t k = 0;
  for (int i = 0; i < 128; ++i) {
    const float x = G.x0 + i / 128.f * W;
    A[i] = u.base.size() == 256 ? std::min(100, (int)std::strtol(u.base.substr(2 * i, 2).c_str(), nullptr, 16)) : 0;
    if (x < a0 || x > b0) continue;
    float y;
    if (x <= a) y = u.pts.front().y();
    else if (x >= b) y = u.pts.back().y();
    else {
      while (k + 2 < u.pts.size() && u.pts[k + 1].x() < x) ++k;
      const SkPoint p0 = u.pts[k], p1 = u.pts[k + 1];
      y = p0.y() + (p1.y() - p0.y()) * std::clamp((x - p0.x()) / std::max(1e-3f, p1.x() - p0.x()), 0.f, 1.f);
    }
    A[i] = lev(y);
  }
  auto bin = [&](float x) { return std::clamp((int)std::lround((x - G.x0) / W * 128), 0, 127); };
  A[bin(a)] = lev(u.pts.front().y());  // a click alone moves the line to where it was clicked
  A[bin(b)] = lev(u.pts.back().y());
  std::string fd;
  for (int v : A) fd += fmt("%02x", v);
  s.s["fd"] = fd;
}
}  // namespace

bool penDown(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  u.pts.clear();
  if (d.type == "kick") {
    KickBox G(V{d, s}, z, u);
    u.span = G.T;
    const int n = (int)std::ceil(G.x(G.len)) + 1;
    u.cols.resize(n);
    for (int i = 0; i < n; ++i) u.cols[i] = u.amp ? G.a(G.level(G.t((float)i))) : G.y(G.freq(G.t((float)i)));
  } else u.base = s.s.count("fd") ? s.s["fd"] : "";
  return penMove(d, s, u, z, p, keys);
}
bool penMove(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  if (d.type == "kick") { kickStroke(d, s, u, z, p); keys.push_back(u.amp ? "ac" : "pc"); }
  else { fractalStroke(d, s, u, z, p); keys.push_back("fd"); }
  return true;
}
bool penUp(const DeviceDef& d, DeviceState& s, PicUi& u, std::vector<std::string>& keys) {
  u.pts.clear();
  u.cols.clear();
  u.span = 0;
  if (d.type != "kick" || u.amp) return false;
  auto it = s.curves.find("pc");
  if (it == s.curves.end() || it->second.size() < 2) return false;
  // where the drawing ends is the kick's note: Pitch follows it
  const double tune = V{d, s}("tune", 30), nt = clampd(std::round(tune + it->second.back().second), 21, 45);
  for (auto& q : it->second) q.second += tune - nt;
  it->second.back().second = 0;
  s.v["tune"] = nt;
  keys.push_back("tune");
  return true;
}
bool penReset(const DeviceDef& d, DeviceState& s, const PicUi& u, std::vector<std::string>& keys) {
  if (d.type == "kick") {
    const char* k = u.amp ? "ac" : "pc";
    if (!s.curves.erase(k)) return false;
    keys.push_back(k);
    return true;
  }
  const bool drawn = s.s.count("fd") && !s.s["fd"].empty(), cd = s.v.count("cd") && s.v["cd"] >= .5;
  if (!drawn && !cd) return false;
  s.s["fd"] = "";
  s.v["cd"] = 0;
  keys.push_back("fd");
  keys.push_back("cd");
  return true;
}

static bool gBpmMoves = false;
void setPicTempo(double bpm, bool moves) { if (bpm > 1) gBpm = bpm; gBpmMoves = moves; }
double picTempo() { return gBpm; }
bool picTempoMoves() { return gBpmMoves; }

}  // namespace fn::dev
