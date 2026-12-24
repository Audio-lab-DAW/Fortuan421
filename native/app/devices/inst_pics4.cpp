// Fortuan Native: the own pictures of Resonant Matter, Filament, Monolith, Lattice, Topograph and the Piano (see inst_pics.h),
// drawn after the web app's. Each shows the instrument at rest, from its values.
#include <array>
#include <cstdlib>

#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr double kPi = 3.14159265358979;
constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner
constexpr SkColor kInk = 0xffececf1, kMut = 0xff9f9fab, kOr = 0xffe8a255, kHi = 0xffffd68a, kBack = 0xff07080c;

void paper(SkCanvas* c, SkSize z) { c->drawRect(SkRect::MakeSize(z), fill(wellGround(kBack))); }
void line(SkCanvas* c, float x0, float y0, float x1, float y1, const SkPaint& p) { c->drawLine(x0, y0, x1, y1, p); }
SkRect oval(float cx, float cy, float rx, float ry) { return SkRect::MakeLTRB(cx - rx, cy - ry, cx + rx, cy + ry); }
template <class F>
SkPath curve(int n, F at) {  // a line through at(0), at(1/n) .. at(1)
  SkPathBuilder b;
  for (int i = 0; i <= n; ++i) { const SkPoint q = at(i / (double)n); i ? b.lineTo(q) : b.moveTo(q); }
  return b.detach();
}
std::string secs(double s) { return s < 1 ? fmt("%.0f ms", s * 1000) : fmt("%.1f s", s); }
std::function<void(DeviceState&, SkPoint, SkPoint)> slide(const char* k, double from, double perPt, double a, double b) {  // left / right
  return [=](DeviceState& s, SkPoint, SkPoint q) { s.v[k] = clampd(std::round(from + q.x() * perPt), a, b); };
}

// ================================================================================================= Resonant Matter: the object and its mode shapes
struct Body {
  float cx, cy, W, H, x0;
  explicit Body(SkSize z) : cx(z.width() / 2), cy(z.height() / 2 - 4), W(z.width() * .78f), H(z.height() * .5f), x0(cx - W / 2) {}
};
void matterPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Body B(z);
  const std::string s = v.text("shape", "Bar");
  const int modes = (int)clampd(std::lround(v("modes", 32)), 4, 64);
  auto lvl = [](int i) { return i ? (float)std::max(.1, .6 - i * .08) : .9f; };
  auto tone = [&](int k) { return k ? kOr : kHi; };
  const SkPaint edge = stroke(withAlpha(kInk, .7f), 1.2f);
  if (s == "Bar" || s == "Tube" || s == "Free") {
    c->drawRect(SkRect::MakeXYWH(B.x0, B.cy - 8, B.W, 16), edge);
    for (int k = 0; k < 5; ++k) {
      const float l = lvl(k);
      c->drawPath(curve(60, [&](double u) { return SkPoint{B.x0 + (float)u * B.W, B.cy + (float)std::sin(u * kPi * (k + 1)) * (6 + l * 10) * (1 - .12f * k)}; }),
                  stroke(withAlpha(tone(k), .15f + .75f * l), 1 + l * 1.5f));
    }
  } else if (s == "Plate") {
    const SkRect r = SkRect::MakeXYWH(B.cx - B.H * .8f, B.cy - B.H * .55f, B.H * 1.6f, B.H * 1.1f);
    c->drawRect(r, edge);
    for (int k = 0; k < 4; ++k) {
      const int m = 1 + k % 2, q = 1 + k / 2;
      const SkPaint p = stroke(withAlpha(tone(k), .2f + .7f * lvl(k)), 1);
      for (int i = 1; i < m; ++i) line(c, r.left() + r.width() * i / m, r.top(), r.left() + r.width() * i / m, r.bottom(), p);
      for (int i = 1; i < q; ++i) line(c, r.left(), r.top() + r.height() * i / q, r.right(), r.top() + r.height() * i / q, p);
    }
  } else if (s == "Bell" || s == "Glass bowl") {
    const bool bell = s == "Bell";
    const float R = B.H * .7f, x = B.cx, y = B.cy;
    SkPathBuilder b;
    if (bell) b.moveTo(x - R * .35f, y - R * .9f).quadTo(x - R * .45f, y, x - R, y + R * .75f).lineTo(x + R, y + R * .75f).quadTo(x + R * .45f, y, x + R * .35f, y - R * .9f).close();
    else {
      b.addOval(oval(x, y - R * .5f, R, R * .28f));
      b.moveTo(x - R, y - R * .5f).quadTo(x - R * .9f, y + R * .7f, x, y + R * .75f).quadTo(x + R * .9f, y + R * .7f, x + R, y - R * .5f);
    }
    c->drawPath(b.detach(), edge);
    for (int k = 0; k < 4; ++k)
      c->drawOval(oval(x, y + R * (.15f + .18f * k) * (bell ? 1 : .6f), R * (.55f + .12f * k), R * .1f), stroke(withAlpha(tone(k), .2f + .7f * lvl(k)), 1.2f));
  } else {
    const float R = B.H * .8f;
    c->drawCircle(B.cx, B.cy, R, edge);
    for (int k = 1; k < 4; ++k) {
      const SkPaint p = stroke(withAlpha(kOr, .2f + .7f * lvl(k)), 1.2f);
      c->drawCircle(B.cx, B.cy, R * k / 4, p);
      for (int i = 0; k > 1 && i < k; ++i) line(c, B.cx, B.cy, B.cx + R * (float)std::cos(i * kPi / k), B.cy + R * (float)std::sin(i * kPi / k), p);
    }
  }
  const float bloom = (float)v("bloom") / 100;
  if (bloom > .04f)
    for (int i = 0; i < 8; ++i) c->drawCircle(B.x0 + B.W * (i + .5f) / 8, z.height() - 24 - bloom * 5, 2 + bloom * 1.5f, fill(withAlpha(kOr, .15f + .3f * bloom)));
  // where it is hit, and where it is heard
  for (auto [k, d, up, col] : {std::tuple{"strike", 36., true, kHi}, {"pick", 50., false, kOr}}) {
    const float x = B.x0 + B.W * (float)v(k, d) / 100;
    line(c, x, B.cy + (up ? -B.H * .6f + 4 : B.H * .6f - 4), x, B.cy, stroke(withAlpha(col, .5f), 1, true));
  }
  text(c, a, s + "  " + std::to_string(modes) + " modes", 10, 14, kInk, 10);
  text(c, a, "Decay " + secs(v("damp", 1.5)), z.width() - kTwin - 8, 14, kMut, 9, 2);
}
double physTail(const DeviceDef& d, const DeviceState& s) {  // these ring on by themselves: until the track is silent
  (void)d; (void)s;
  return 6;
}
// how loud a level in dB looks: 0 at -60, 1 at 0
float lit(double db) { return (float)clampd(1 + db / 60, 0, 1); }
void matterMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the modes swing as loud as the instrument says they are
  V v{a.d, a.s};
  const Body B(z);
  const Heard& H = *a.heard;
  const std::string s = v.text("shape", "Bar");
  float l[5];
  for (int k = 0; k < 5; ++k) l[k] = H.report.size() > 20 ? lit(H.rep(16 + k, -200) + 12) : (float)H.env(.002, .3 / (k + 1), .2, .4);
  if (s == "Bar" || s == "Tube" || s == "Free") {
    c->drawPath(curve(60, [&](double u) {
      double y = 0;
      for (int k = 0; k < 5; ++k) y += std::sin(u * kPi * (k + 1)) * l[k] * std::cos(H.now * (22 + 17 * k)) * (1 - .15 * k);
      return SkPoint{B.x0 + (float)u * B.W, B.cy + (float)y * 15};
    }), stroke(white(.3f + .6f * l[0]), 2.2f));
    return;
  }
  const float R = s == "Plate" ? B.H * .62f : B.H * .75f;
  for (int k = 0; k < 4; ++k) {
    const float g = l[k];
    if (g < .03f) continue;
    const float r = R * (.3f + .23f * k) * (1 + .05f * g * (float)std::cos(H.now * (20 + 13 * k))), y = B.cy + (s == "Bell" || s == "Glass bowl" ? R * (.1f + .16f * k) : 0);
    if (s == "Plate") c->drawRect(SkRect::MakeLTRB(B.cx - r * 1.25f, y - r * .85f, B.cx + r * 1.25f, y + r * .85f), stroke(withAlpha(k ? kOr : kHi, .8f * g), 1 + 2 * g));
    else c->drawOval(oval(B.cx, y, r, s == "Bell" || s == "Glass bowl" ? r * .16f : r), stroke(withAlpha(k ? kOr : kHi, .8f * g), 1 + 2 * g));
  }
}
void matterHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Body B(z);
  const double st = v("strike", 36), pk = v("pick", 50), sz = v("size", 1);
  o.push_back(handle("strike", B.x0 + B.W * (float)st / 100, B.cy - B.H * .6f, kHi, "Strike at " + pct(st), {"strike"}, slide("strike", st, 100 / B.W, 0, 100)));
  o.push_back(handle("pick", B.x0 + B.W * (float)pk / 100, B.cy + B.H * .6f, kOr, "Pick-up at " + pct(pk), {"pick"}, slide("pick", pk, 100 / B.W, 0, 100)));
  o.push_back(handle("size", std::min(z.width() - 8, B.cx + B.W / 2 + 10), B.cy, SK_ColorWHITE, fmt("Size %.2fx", sz), {"size"},
                     [sz](DeviceState& s, SkPoint, SkPoint q) { s.v["size"] = clampd(sz * std::exp(q.x() / 70), .25, 4); }));
}

// ================================================================================================= Filament: the string or tube
double folded(double x) { x = std::fmod(std::fmod(x, 2) + 2, 2); return x > 1 ? 2 - x : x; }
struct Wire {
  float x0 = 18, W, cy, my;
  double len;
  Wire(const V& v, SkSize z) : W(z.width() - 36), cy(z.height() / 2 - 6), my(cy + z.height() * .22f) {
    const std::string l = v.text("len", "Real");
    len = l == "Real" ? 1 : std::max(.25, std::atof(l.c_str()));
  }
  float at(double part) const { return x0 + W * (float)clampd(folded(part * len), .02, .98); }  // a place on the string, 0..1
};
void wirePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Wire G(v, z);
  const std::string body = v.text("body", "String");
  const float x1 = G.x0 + G.W, h = z.height();
  const double st = v("strike", 23) / 100;
  if (body.rfind("Tube", 0) == 0) {
    const float r = h * .16f;
    const SkPaint p = stroke(withAlpha(kInk, .8f), 1.4f);
    line(c, G.x0, G.cy - r, x1, G.cy - r, p);
    line(c, G.x0, G.cy + r, x1, G.cy + r, p);
    const bool reed = body == "Tube (reed)";
    if (reed) line(c, G.x0, G.cy - r, G.x0, G.cy + r, p);
    if (!a.under) c->drawPath(curve(64, [&](double u) { return SkPoint{G.x0 + (float)u * G.W, G.cy + (float)std::sin(u * kPi * (reed ? 1.5 : 2)) * r * .48f}; }), stroke(kOr, 1.5f));
  } else {
    if (v("symp", -90) > -89.95)
      for (int k = 0; k < 6; ++k) hline(c, G.cy + (k + 1) * h * .07f * (k % 2 ? 1 : -1), G.x0, x1, stroke(withAlpha(kMut, .3f), .8f));
    SkPathBuilder b;
    b.moveTo(G.x0, G.cy).lineTo(G.at(st), G.cy - h * .1f * (1 - .3f * (float)v("stiff") / 100)).lineTo(x1, G.cy);
    if (!a.under) c->drawPath(b.detach(), stroke(kInk, 1.8f));
    for (float x : {G.x0 - 2, x1 - 1}) c->drawRect(SkRect::MakeXYWH(x, G.cy - 9, 3, 18), fill(kInk));
  }
  const double pk = v("pick", 20) / 100, w = v("pwid", 50) / 100 * .2;
  for (double q : {pk - w, pk + w}) c->drawCircle(G.at(q), G.my + 10, 3, stroke(kInk, 1));
  text(c, a, "strike", G.at(st), G.my - 7, kOr, 8, 1);
  text(c, a, "listen", G.at(pk), G.my + 25, kMut, 8, 1);
  text(c, a, body, 10, 14, kInk, 10);
  text(c, a, "Sustain " + secs(v("loss", 4)), z.width() - kTwin - 8, 14, kMut, 9, 2);
  if (G.len != 1) text(c, a, fmt("Length %g x", G.len), 10, h - 8, kMut, 9);
}
void wireMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the string (or the air in the tube) as it swings now
  V v{a.d, a.s};
  const Wire G(v, z);
  const Heard& H = *a.heard;
  const bool tube = v.text("body", "String").rfind("Tube", 0) == 0;
  const float x1 = G.x0 + G.W, room = z.height() * (tube ? .13f : .2f);
  if (H.report.size() < 48) return;
  float pk = 1e-6f;
  for (int i = 16; i < 48; ++i) pk = std::max(pk, std::fabs(H.report[i]));
  const float loud = lit(H.rep(14, -200) + 6), k = pk > 1e-5f ? room * loud / pk : 0;
  if (!tube && v("symp", -90) > -89.95)
    for (int q = 0; q < 6; ++q)
      if (const float s = lit(H.rep(8 + q, -200)); s > .02f) hline(c, G.cy + (q + 1) * z.height() * .07f * (q % 2 ? 1 : -1), G.x0, x1, stroke(withAlpha(kOr, .8f * s), 1.4f));
  c->drawPath(curve(31, [&](double u) { return SkPoint{G.x0 + (float)u * G.W, G.cy - H.report[16 + (size_t)std::lround(u * 31)] * k}; }), stroke(withAlpha(kHi, .35f + .65f * loud), 2));
}
void wireHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Wire G(v, z);
  const double st = v("strike", 23), pk = v("pick", 20), w = v("pwid", 50), per = 100 / G.W / G.len;
  auto put = [&](const char* id, float x, float y, SkColor col, std::string tag, const char* k, double from, double by) {
    o.push_back(handle(id, x, y, col, std::move(tag), {k}, slide(k, from, by, 0, 100)));
    o.back().reach = 11;
  };
  put("width", G.at((pk + w * .2) / 100), G.my + 10, 0xff9fd8ff, "Width " + pct(w), "pwid", w, per * 5);
  put("pick", G.at(pk / 100), G.my + 10, SK_ColorWHITE, "Pick-up " + pct(pk), "pick", pk, per);
  put("strike", G.at(st / 100), G.my, kOr, "Strike " + pct(st), "strike", st, per);
}

// ================================================================================================= Monolith: exciter, bands, object
const char* const kTuned[] = {"Bells", "Chimes", "Tines", "Harp", "Metal bar", "Marimba", "Glass", "Gong"};
constexpr float kRatio[8][8] = {{.5f, 1, 1.183f, 1.506f, 2, 2.514f, 2.662f, 3.011f}, {1, 2.756f, 5.404f, 8.933f, 13.345f, 2, 3, 4}, {1, 2, 3, 4.01f, 5.02f, 7.03f, 14, 6.97f},
                                {1, 2, 3, 4, 5, 6, 7, 8}, {1, 1.003f, 2.756f, 2.765f, 5.404f, 5.42f, 8.933f, 13.345f}, {1, 3.99f, 9.95f, 15.8f, 2.01f, 5, 7.9f, 12.1f},
                                {1, 2.32f, 4.25f, 6.63f, 9.38f, 12.6f, 1.002f, 2.325f}, {1, 1.52f, 1.97f, 2.43f, 2.98f, 3.43f, 4.12f, 5.27f}};
constexpr float kLevel[8][8] = {{70, 100, 75, 55, 80, 45, 40, 35}, {60, 80, 100, 70, 50, 35, 30, 25}, {100, 35, 18, 10, 6, 30, 14, 12}, {100, 60, 42, 30, 22, 16, 12, 9},
                                {100, 70, 70, 50, 45, 30, 25, 18}, {100, 45, 20, 8, 10, 6, 4, 3}, {100, 70, 50, 35, 25, 15, 60, 40}, {100, 80, 75, 65, 60, 55, 45, 35}};
struct Mono {
  float ex0 = 10, ex1 = 58, mx0 = 72, mx1, my0 = 26, my1 = 96, oy0 = 110, oy1;
  int tuned = -1;  // which template, -1 = its own bands
  std::array<float, 8> r, g;
  Mono(const V& v, SkSize z) : mx1(z.width() - 10), oy1(z.height() - 12) {
    const std::string t = v.text("mtpl", "Metal bar");
    for (int i = 0; i < 8; ++i) if (t == kTuned[i]) tuned = i;
    for (int k = 0; k < 8; ++k) {
      r[k] = std::max(.25f, tuned >= 0 ? kRatio[tuned][k] : (float)v(("r" + std::to_string(k + 1)).c_str(), k + 1));
      g[k] = tuned >= 0 ? kLevel[tuned][k] : (float)v(("g" + std::to_string(k + 1)).c_str(), 0);
    }
  }
  float x(int k) const { return mx0 + (mx1 - mx0) / 8 * (k + .5f); }
  float len(int k) const { return std::max(10.f, (my1 - my0 - 12) * std::min(1.f, 1.05f / std::sqrt(r[k]))); }
};
void arrow(SkCanvas* c, float x0, float y0, float x1, float y1) {
  line(c, x0, y0, x1, y1, stroke(withAlpha(kMut, .55f), 1));
  const float a = std::atan2(y1 - y0, x1 - x0);
  SkPathBuilder b;
  b.moveTo(x1, y1).lineTo(x1 - 5 * std::cos(a - .5f), y1 - 5 * std::sin(a - .5f)).lineTo(x1 - 5 * std::cos(a + .5f), y1 - 5 * std::sin(a + .5f)).close();
  c->drawPath(b.detach(), fill(withAlpha(kMut, .55f)));
}
void monoPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Mono G(v, z);
  const std::string obj = v.text("otype", "Plate"), route = v.text("route", "Parallel"), noise = v.text("ntype", "White");
  text(c, a, (G.tuned >= 0 ? kTuned[G.tuned] : "Custom bands") + std::string("  ") + obj, 10, 14, kInk, 10);
  text(c, a, route == "Parallel" ? "Parallel" : route == "Modal into Object" ? "Bands into object" : "Object into bands", z.width() - kTwin - 8, 14, kMut, 9, 2);
  // the exciter: a mallet, softer = bigger; the noise's envelope under it
  const float hard = (float)v("ihard", 50) / 100, imp = (float)v("imp", 80) / 100, cx = (G.ex0 + G.ex1) / 2, hy = G.my0 + 20, hr = 4 + 5 * (1 - hard);
  line(c, cx - 12, hy + 16, cx + 2, hy + 2, stroke(withAlpha(kInk, .35f + .55f * imp), 1.6f));
  c->drawCircle(cx + 4, hy, hr, fill(withAlpha(kOr, (.3f + .6f * imp) * .8f)));
  if (const float df = (float)v("idiff") / 100; df > 0)
    for (int i = 0; i < 9; ++i) c->drawCircle(cx + 4 + std::cos(i * 2.4f) * (hr + 3 + (i * 7) % 5), hy + std::sin(i * 2.4f) * (hr + 3 + (i * 7) % 5), .7f, fill(withAlpha(kInk, .25f + .5f * df)));
  text(c, a, "Impact", cx, G.my1 - 10, kMut, 8, 1);
  if (const float nl = (float)v("nlev") / 100; nl > 0) {
    const double at = v("natt", 2), dc = v("ndec", 300), su = v("nsus") / 100, rl = v("nrel", 200), dl = v("ndel"), all = dl + at + dc + 300 + rl;
    const float y0 = G.oy0 + 6, y1 = G.oy1 - 14;
    auto P = [&](double t, double e) { return SkPoint{G.ex0 + (G.ex1 - G.ex0) * (float)(t / all), y1 - (y1 - y0) * (float)e}; };
    SkPathBuilder b;
    b.moveTo(P(0, 0)).lineTo(P(dl, 0)).lineTo(P(dl + at, 1)).lineTo(P(dl + at + dc, su)).lineTo(P(dl + at + dc + 300, su)).lineTo(P(all, 0));
    c->drawPath(b.detach(), stroke(withAlpha(kOr, .35f + .55f * nl), 1.3f));
    text(c, a, noise + " noise", cx, G.oy1, kMut, 8, 1);
  } else text(c, a, "No noise", cx, G.oy1, kMut, 8, 1);
  // the bands hang like chimes, longer = lower, brighter = louder
  const bool bands = v("mlev", 70) > 0;
  hline(c, G.my0, G.mx0, G.mx1, stroke(withAlpha(kMut, .5f), 1));
  for (int k = 0; k < 8; ++k) {
    c->drawRect(SkRect::MakeXYWH(G.x(k) - 3, G.my0 + 2, 6, G.len(k)), fill(withAlpha(kOr, bands && G.g[k] > 0 ? .18f + .44f * G.g[k] / 100 : .12f)));
    text(c, a, G.r[k] >= 10 ? fmt("%.1f", G.r[k]) : fmt("%.3g", G.r[k]), G.x(k), G.my1 + 4, kMut, 7, 1);
  }
  // the object
  const float ox = G.mx0, ow = G.mx1 - G.mx0, oc = (G.oy0 + G.oy1) / 2, oh = G.oy1 - G.oy0 - 4;
  const SkPaint edge = stroke(withAlpha(kInk, .35f + .5f * (float)v("olev", 50) / 100), 1.2f);
  SkPathBuilder b;
  if (obj == "String") b.moveTo(ox, oc).lineTo(ox + ow, oc).moveTo(ox, oc - 7).lineTo(ox, oc + 7).moveTo(ox + ow, oc - 7).lineTo(ox + ow, oc + 7);
  else if (obj == "Tube") b.addRect(SkRect::MakeXYWH(ox, oc - oh * .28f, ow, oh * .56f));
  else if (obj == "Plate") b.moveTo(ox + 14, oc - oh * .42f).lineTo(ox + ow, oc - oh * .42f).lineTo(ox + ow - 14, oc + oh * .42f).lineTo(ox, oc + oh * .42f).close();
  else if (obj == "Membrane") b.addOval(oval(ox + ow / 2, oc, ow / 2, oh * .42f));
  else if (obj == "Box") {
    const float d = 12, t = oc - oh * .35f, e = oc + oh * .35f;
    b.addRect(SkRect::MakeLTRB(ox, t + d / 2, ox + ow - d, e));
    b.moveTo(ox, t + d / 2).lineTo(ox + d, t).lineTo(ox + ow, t).lineTo(ox + ow - d, t + d / 2).moveTo(ox + ow, t).lineTo(ox + ow, e - d / 2).lineTo(ox + ow - d, e);
  } else for (int i = 0; i <= 120; ++i) { const SkPoint q{ox + ow * i / 120, oc + (float)std::sin(i / 120. * kPi * 28) * oh * .22f}; i ? b.lineTo(q) : b.moveTo(q); }
  c->drawPath(b.detach(), edge);
  const float amp = obj == "Tube" ? oh * .26f : obj == "Spring" ? oh * .2f : oh * .38f, pos = (float)v("opos", 20) / 100;
  c->drawPath(curve(32, [&](double u) {
    double q = std::sin(u * kPi) * (.25 + .5 * pos) * (obj == "Tube" ? std::cos(u * kPi * .5) : 1);
    if (obj == "Membrane" || obj == "Plate") q *= std::sin(u * kPi);
    return SkPoint{ox + (float)u * ow, oc - (float)q * amp};
  }), stroke(withAlpha(kOr, .5f), 1.2f));
  if (const float co = (float)v("ocoll") / 100; co > 0)
    for (float t : {-1.f, 1.f}) line(c, ox, oc + t * (amp * (1 - .95f * co) * .9f + 3), ox + ow, oc + t * (amp * (1 - .95f * co) * .9f + 3), stroke(withAlpha(kMut, .6f), 1, true, 2, 3));
  if (route != "Object into Modal") arrow(c, G.ex1 - 2, hy, G.mx0 - 3, (G.my0 + G.my1) / 2);
  if (route != "Modal into Object") arrow(c, G.ex1 - 2, hy + 10, G.mx0 - 3, oc);
  if (route == "Modal into Object") arrow(c, G.x(0) - 10, G.my1 + 2, G.x(0) - 10, G.oy0 + 4);
  if (route == "Object into Modal") arrow(c, G.x(0) - 10, G.oy0 + 4, G.x(0) - 10, G.my1 + 2);
}
void monoMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the mallet, the bands and the object
  V v{a.d, a.s};
  const Mono G(v, z);
  const Heard& H = *a.heard;
  const float cx = (G.ex0 + G.ex1) / 2;
  if (const auto* n = H.last())
    if (const float f = H.flash(*n, .2); f > 0) spot(c, cx + 4, G.my0 + 20, 5, kHi, f);
  if (const float nl = (float)clampd(H.rep(2), 0, 1); nl > .01f && v("nlev") > 0) c->drawRect(SkRect::MakeLTRB(G.ex0, G.oy0 + 2, G.ex1, G.oy1 - 12), fill(withAlpha(kOr, .22f * nl)));
  for (int k = 0; k < 8; ++k) {
    const float l = lit(H.rep(8 + k, -200) + 6);
    if (l < .02f) continue;
    const float x = G.x(k) + (float)std::sin(H.now * (18 + 5 * k)) * 2.5f * l;
    c->drawRect(SkRect::MakeXYWH(x - 3, G.my0 + 2, 6, G.len(k)), fill(withAlpha(kHi, .9f * l)));
  }
  if (H.report.size() < 48) return;
  const float oc = (G.oy0 + G.oy1) / 2, oh = G.oy1 - G.oy0 - 4;
  float pk = 1e-6f;
  for (int i = 16; i < 48; ++i) pk = std::max(pk, std::fabs(H.report[i]));
  const float loud = lit(std::max({H.rep(48, -200), H.rep(49, -200), H.rep(50, -200), H.rep(51, -200)}) + 6), k = pk > 1e-6f ? oh * .34f * loud / pk : 0;
  if (loud > .02f) c->drawPath(curve(31, [&](double u) { return SkPoint{G.mx0 + (float)u * (G.mx1 - G.mx0), oc - H.report[16 + (size_t)std::lround(u * 31)] * k}; }), stroke(withAlpha(kHi, .3f + .6f * loud), 1.8f));
}
void monoHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Mono G(v, z);
  const double imp = v("imp", 80), hard = v("ihard", 50), pos = v("opos", 20), lev = v("olev", 50);
  const float ow = G.mx1 - G.mx0;
  o.push_back(handle("mallet", (G.ex0 + G.ex1) / 2 + 4, G.my0 + 20, kOr, "Impact " + pct(imp) + "  hardness " + pct(hard), {"imp", "ihard"}, [imp, hard](DeviceState& s, SkPoint, SkPoint q) {
    s.v["imp"] = clampd(std::round(imp - q.y()), 0, 100);
    s.v["ihard"] = clampd(std::round(hard + q.x()), 0, 100);
  }));
  o.push_back(handle("object", G.mx0 + ow * .5f * (float)pos / 100, (G.oy0 + G.oy1) / 2, SK_ColorWHITE, "Hit at " + pct(pos) + "  level " + pct(lev), {"opos", "olev"},
                     [pos, lev, ow](DeviceState& s, SkPoint, SkPoint q) {
                       s.v["opos"] = clampd(std::round(pos + q.x() * 200 / ow), 0, 100);
                       s.v["olev"] = clampd(std::round(lev - q.y()), 0, 100);
                     }));
  for (int k = 0; G.tuned < 0 && k < 8; ++k) {  // its own bands: down = lower, right = louder
    const std::string rk = "r" + std::to_string(k + 1), gk = "g" + std::to_string(k + 1);
    const double r = G.r[k], g = G.g[k];
    o.push_back(handle("band" + std::to_string(k), G.x(k), G.my0 + 2 + G.len(k), kHi, fmt("Band %d  x%.3g  ", k + 1, r) + pct(g), {rk, gk}, [=](DeviceState& s, SkPoint, SkPoint q) {
      s.v[rk] = clampd(r * std::exp(-q.y() / 30), .25, 16);
      s.v[gk] = clampd(std::round(g + q.x()), 0, 100);
    }));
    o.back().reach = 9;
  }
}

// ================================================================================================= Lattice: the surface at a slant
struct Sheet {
  bool line1, round, rattles;
  float cx, y0, depth, wd, sk, bot;
  Sheet(const V& v, SkSize z) {
    const std::string s = v.text("gshape", "Square");
    line1 = s == "String (1D)"; round = s == "Circle"; rattles = v("rattle") > 0;
    const float top = 30, w = z.width();
    bot = z.height() - (rattles ? 34 : 22);
    cx = w / 2;
    depth = line1 ? 0 : std::min(bot - top - 20, (w - 60) * .42f) * (s == "Rectangle 2:1" ? .5f : 1);
    wd = std::min(w - 80, (bot - top) * 1.9f);
    sk = wd * .22f;
    y0 = top + (bot - top - depth) * .55f;
  }
  SkPoint at(double u, double q) const { return {cx - wd / 2 + (float)u * wd - sk * (1 - (float)q) + sk * .5f, y0 + (float)q * depth}; }
};
void sheetPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Sheet G(v, z);
  const std::string shape = v.text("gshape", "Square"), edge = v.text("edge", "Fixed"), rt = v.text("rtype", "Snare wires"), grid = v.text("grid", "12x12");
  const float rat = (float)v("rattle") / 100, gap = (float)v("gap", 30) / 100;
  text(c, a, (G.line1 ? "String  1 x " + std::to_string(2 * std::max(8, std::atoi(grid.c_str()))) : shape + "  " + grid) + "  " + edge, 10, 14, kInk, 10);
  const bool hit = a.d.param("sx") != nullptr;  // an effect has no stick: the track's sound shakes the surface
  text(c, a, hit ? v.text("exc", "Mallet") : "Decay " + secs(v("loss", .8)), z.width() - kTwin - 8, 14, kMut, 9, 2);
  if (rat > 0) {  // what rattles under it, nearer with a small Gap
    const float yb = G.bot + 6 - gap * 8;
    const SkPaint p = stroke(withAlpha(kMut, .35f + .5f * rat), 1);
    if (rt == "Snare wires") {
      const int n = 3 + (int)std::lround(rat * 7);
      for (int k = 0; k < n; ++k) { const double u = .15 + .7 * k / std::max(1, n - 1); line(c, G.at(u, 1).x(), yb + 4, G.at(u, 0).x() + 8, yb - 6, p); }
    } else if (rt == "Loose plate") {
      const float l = G.at(0, 1).x(), r = G.at(1, 1).x();
      SkPathBuilder b;
      b.moveTo(l + 6, yb + 2).lineTo(r - 6, yb + 2).lineTo(r - G.sk * .5f, yb - 8).lineTo(l - G.sk * .5f + 12, yb - 8).close();
      c->drawPath(b.detach(), stroke(withAlpha(kMut, .35f + .5f * rat), 1, true, 4, 3));
    } else if (rt == "Sitar buzz") {
      const float x = G.at(.08, 1).x();
      line(c, x, yb, x + G.wd * .12f, yb, stroke(withAlpha(kMut, .35f + .5f * rat), 2.2f));
      text(c, a, "bridge", x + G.wd * .06f, yb + 10, kMut, 8, 1);
    } else {
      const int n = 4 + (int)std::lround(rat * 8);
      for (int k = 0; k < n; ++k) c->drawOval(oval(G.at(.1 + .8 * k / std::max(1, n - 1), 1).x(), yb + (k % 2 ? 2 : -2), 4, 2.2f), p);
    }
    text(c, a, rt, 10, z.height() - 6, kMut, 8);
  }
  const SkPaint ink = stroke(withAlpha(kInk, .75f), 1.3f, edge == "Free", 3, 4), bar = stroke(kMut, 4);
  if (G.line1) {
    const SkPoint l = G.at(0, .5), r = G.at(1, .5);
    c->drawLine(l, r, stroke(withAlpha(kOr, .7f), 1.4f));
    if (edge != "Free") line(c, l.x(), l.y() - 8, l.x(), l.y() + 8, stroke(withAlpha(kInk, .8f), 2));
    if (edge == "Fixed") line(c, r.x(), r.y() - 8, r.x(), r.y() + 8, stroke(withAlpha(kInk, .8f), 2));
  } else {
    auto rim = [&](double from, double to) { return curve(48, [&](double t) { const double w = from + (to - from) * t; return G.at(.5 + .5 * std::cos(w), .5 + .5 * std::sin(w)); }); };
    SkPathBuilder box;
    box.moveTo(G.at(0, 0)).lineTo(G.at(1, 0)).lineTo(G.at(1, 1)).lineTo(G.at(0, 1)).close();
    const SkPath outline = G.round ? rim(0, 2 * kPi) : box.detach();
    c->save();
    if (G.round) c->clipPath(outline, true);
    for (int i = 0; i < 7; ++i) {
      c->drawLine(G.at(i / 6., 0), G.at(i / 6., 1), stroke(withAlpha(kOr, .42f), 1.1f));
      c->drawLine(G.at(0, i / 6.), G.at(1, i / 6.), stroke(withAlpha(kOr, .42f), 1.1f));
    }
    c->restore();
    c->drawPath(outline, ink);
    if (edge == "Clamped one side") {
      if (G.round) c->drawPath(rim(kPi / 2, 1.5 * kPi), bar);
      else c->drawLine(G.at(0, 0), G.at(0, 1), bar);
    }
  }
  const double sy = G.line1 ? .5 : v("sy", 40) / 100, py = G.line1 ? .5 : v("py", 60) / 100, px = v("px", 70) / 100, pw = v("pwid", 50) / 100 * .15;
  const SkPoint S = G.at(v("sx", 30) / 100, sy);
  if (hit) line(c, S.x() - 9, S.y() - 16, S.x() - 2, S.y() - 4, stroke(withAlpha(kOr, .6f), 1.4f));
  for (int k = 0; k < 2; ++k) {
    const SkPoint q = G.at(clampd(px + (k ? pw : -pw), 0, 1), py);
    c->drawCircle(q, 3, stroke(kInk, 1));
    text(c, a, k ? "R" : "L", q.x(), q.y() - 7, kMut, 7, 1);
  }
}
void sheetMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the grid as it bends now, 7 x 7 points of it
  V v{a.d, a.s};
  const Sheet G(v, z);
  const Heard& H = *a.heard;
  if (H.report.size() < 58) return;
  const float pk = std::max(1e-9f, H.report[57]), loud = std::min(1.f, .15f + std::sqrt(std::min(1.f, pk * 20))), k = pk > 1e-7f ? 22 * loud / pk : 0;
  auto p = [&](int i, int j) { const float h = H.report[8 + j * 7 + i]; const SkPoint q = G.at(i / 6., G.line1 ? .5 : j / 6.); return SkPoint{q.x(), q.y() - (h < -8 ? 0 : h * k)}; };
  auto in = [&](int i, int j) { return H.report[8 + j * 7 + i] > -8; };
  SkPathBuilder b;
  if (G.line1) { for (int i = 0; i < 7; ++i) i ? b.lineTo(p(i, 3)) : b.moveTo(p(i, 3)); }
  else for (int j = 0; j < 7; ++j)
    for (int i = 0; i < 7; ++i) {
      if (!in(i, j)) continue;
      if (i < 6 && in(i + 1, j)) b.moveTo(p(i, j)).lineTo(p(i + 1, j));
      if (j < 6 && in(i, j + 1)) b.moveTo(p(i, j)).lineTo(p(i, j + 1));
    }
  c->drawPath(b.detach(), stroke(withAlpha(kHi, .25f + .6f * loud), 1.4f));
  if (const float hits = (float)std::min(1., H.rep(6) / 6); G.rattles && hits > 0) c->drawRect(SkRect::MakeLTRB(G.at(0, 1).x(), G.bot + 2, G.at(1, 1).x(), G.bot + 8), fill(withAlpha(kOr, .45f * hits)));
}
void sheetHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Sheet G(v, z);
  auto spot = [&](const char* id, const char* kx, const char* ky, double dx, double dy, SkColor col, const char* what) {
    const double x = v(kx, dx), y = v(ky, dy);
    const SkPoint q = G.at(x / 100, G.line1 ? .5 : y / 100);
    o.push_back(handle(id, q.x(), q.y(), col, fmt("%s %.0f, %.0f", what, x, y), {kx, ky}, [=](DeviceState& s, SkPoint, SkPoint m) {
      const double q = G.depth > 1 ? m.y() / G.depth : 0;
      s.v[ky] = clampd(std::round(y + q * 100), 0, 100);
      s.v[kx] = clampd(std::round(x + (m.x() - q * G.sk) / G.wd * 100), 0, 100);
    }));
  };
  const double pw = v("pwid", 50);
  const SkPoint r = G.at(clampd(v("px", 70) / 100 + pw * .0015, 0, 1), G.line1 ? .5 : v("py", 60) / 100);
  spot("pick", "px", "py", 70, 60, SK_ColorWHITE, "Pick-up");
  if (d.param("sx")) spot("strike", "sx", "sy", 30, 40, kOr, "Strike");
  o.push_back(handle("width", r.x(), r.y(), 0xff9fd8ff, "Width " + pct(pw), {"pwid"}, slide("pwid", pw, 100 / (G.wd * .15), 0, 100)));
  o.back().reach = 8;
}

// ================================================================================================= Topograph: the map and the orbit
constexpr int kLand = 64;
using Land = std::vector<double>;
const Land& landOf(const V& v) {
  const std::string a = v.text("ta", "Hills"), b = v.text("tb", "Crater");
  const double d = std::round(v("det", 40)) / 100, m = std::round(v("morph") / 5) / 20;
  return memo<Land>("land|" + a + b + fmt("|%g|%g", d, m), [&] {
    Land A = sound::landscape(a, d);
    if (m > 0) { const Land B = sound::landscape(b, d); for (size_t i = 0; i < A.size(); ++i) A[i] = A[i] * (1 - m) + B[i] * m; }
    return A;
  });
}
double height(const Land& M, double x, double y) {
  auto wrap = [](double q) { return std::fmod(std::fmod((q + 1) * 32, kLand) + kLand, kLand); };
  const double u = wrap(x), w = wrap(y);
  const int i = (int)u % kLand, j = (int)w % kLand, i1 = (i + 1) % kLand, j1 = (j + 1) % kLand;
  const double f = u - std::floor(u), g = w - std::floor(w);
  return (M[j * kLand + i] * (1 - f) + M[j * kLand + i1] * f) * (1 - g) + (M[j1 * kLand + i] * (1 - f) + M[j1 * kLand + i1] * f) * g;
}
double tile(double x) { return std::fmod(std::fmod(x + 1, 2) + 2, 2) - 1; }  // the country repeats: back onto this piece of it
struct Map {
  float pad = 10, sk, W, H, top = 22;
  explicit Map(SkSize z) : sk(z.width() * .14f), W(z.width() - 20 - sk), H(z.height() - 40) {}
  SkPoint at(double x, double y, double h) const { return {pad + (float)(x + 1) / 2 * W + (float)(y + 1) / 2 * sk, top + H * .16f + (1 - (float)(y + 1) / 2) * H * .78f - (float)h * H * .15f}; }
};
struct Contours { std::array<SkPath, 7> p; };
const Contours& contours(const Land& M, const std::string& key, SkSize z) {  // the lines of equal height, seven of them
  return memo<Contours>("cont|" + key + fmt("|%.0f|%.0f", z.width(), z.height()), [&] {
    Contours o;
    const Map P(z);
    constexpr int N = 32;
    auto h = [&](int i, int j) { return M[(j * 2 % kLand) * kLand + i * 2 % kLand]; };
    auto g = [](double i) { return -1 + 2. * i / N; };
    static const int S[16][4] = {{-1}, {3, 2, -1}, {1, 2, -1}, {3, 1, -1}, {0, 1, -1}, {3, 0, 1, 2}, {0, 2, -1}, {3, 0, -1}, {3, 0, -1}, {0, 2, -1}, {0, 1, 3, 2}, {0, 1, -1}, {3, 1, -1}, {1, 2, -1}, {3, 2, -1}, {-1}};
    for (int k = 0; k < 7; ++k) {
      const double lv = (k - 3) * .24;
      SkPathBuilder b;
      for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
          const double q[4] = {h(i, j), h(i + 1, j), h(i + 1, j + 1), h(i, j + 1)};
          const int cs = (q[0] > lv ? 8 : 0) | (q[1] > lv ? 4 : 0) | (q[2] > lv ? 2 : 0) | (q[3] > lv ? 1 : 0);
          auto t = [&](int m, int n) { return (lv - q[m]) / (q[n] - q[m]); };
          auto side = [&](int e) {
            return e == 0 ? P.at(g(i + t(0, 1)), g(j), lv) : e == 1 ? P.at(g(i + 1), g(j + t(1, 2)), lv) : e == 2 ? P.at(g(i + t(3, 2)), g(j + 1), lv) : P.at(g(i), g(j + t(0, 3)), lv);
          };
          for (int e = 0; e < 4 && S[cs][e] >= 0; e += 2) b.moveTo(side(S[cs][e])).lineTo(side(S[cs][e + 1]));
        }
      o.p[k] = b.detach();
    }
    return o;
  });
}
std::string landKey(const V& v) { return v.text("ta", "Hills") + v.text("tb", "Crater") + fmt("|%g|%g", std::round(v("det", 40)), std::round(v("morph") / 5)); }
void mapPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Map P(z);
  const Land& M = landOf(v);
  const std::string ta = v.text("ta", "Hills"), tb = v.text("tb", "Crater"), sh = v.text("oshape", "Ellipse"), ratio = v.text("ratio", "2:3");
  const double m = v("morph") / 100, size = v("size", 55) / 100, rip = v("rip", 25) / 100, tl = v("tilt") * kPi / 180, cx = v("cx", 25) / 100, cy = v("cy", -15) / 100;
  text(c, a, (m < .03 ? ta : m > .97 ? tb : ta + " to " + tb + " " + pct(m * 100)) + "  " + sh, 10, 14, kInk, 10);
  text(c, a, (sh == "Attractor" ? "Chaos " + pct(v("chaos", 40)) : sh == "Ellipse" ? "" : "Ratio " + ratio) + (v.text("hifi", "Standard") == "Hi-Fi" ? "  Hi-Fi" : ""), z.width() - kTwin - 8, 14, kMut, 9, 2);
  SkPathBuilder t;
  t.moveTo(P.at(-1, -1, 0)).lineTo(P.at(1, -1, 0)).lineTo(P.at(1, 1, 0)).lineTo(P.at(-1, 1, 0)).close();
  c->drawPath(t.detach(), stroke(withAlpha(kMut, .22f), 1));
  static const SkColor CC[7] = {0xff4d6a8a, 0xff56789a, 0xff6f8aa0, 0xff9a9a92, 0xffc19a6a, 0xffd99c5a, kOr};
  const Contours& C = contours(M, landKey(v), z);
  for (int k = 0; k < 7; ++k) c->drawPath(C.p[k], stroke(withAlpha(CC[k], .32f + .45f * k / 6), k > 4 ? 1.3f : 1));
  if (rip > 0)  // glints on the water
    for (int j = 0; j < 8; ++j)
      for (int i = 0; i < 10; ++i) {
        const double x = -1 + (i + .5) / 5, y = -1 + (j + .5) / 4, r = ((i * 7 + j * 3) % 5 - 2) * .08, al = std::min(1., std::fabs(r) * rip * 1.6);
        if (al < .04) continue;
        const SkPoint q = P.at(x, y, height(M, x, y) + r * rip * .6);
        c->drawRect(SkRect::MakeXYWH(q.x() - 2, q.y() - .5f, 4, 1), fill(withAlpha(0xff7fd4ff, .15f + .65f * (float)al)));
      }
  using Path = std::vector<std::pair<double, double>>;
  const Path& orbit = memo<Path>("orbit|" + sh + ratio + fmt("|%g|%g", v("sq"), std::round(v("chaos", 40))), [&] { return sound::orbitPath(sh, ratio, v("sq") / 100, std::round(v("chaos", 40)) / 100); });
  SkPathBuilder b;
  double lx = 9, ly = 9;
  for (auto& q : orbit) {
    const double x = tile(cx + size * (q.first * std::cos(tl) - q.second * std::sin(tl))), y = tile(cy + size * (q.first * std::sin(tl) + q.second * std::cos(tl)));
    const SkPoint s = P.at(x, y, height(M, x, y) + .04);
    if (std::fabs(x - lx) > 1 || std::fabs(y - ly) > 1) b.moveTo(s); else b.lineTo(s);
    lx = x; ly = y;
  }
  c->drawPath(b.detach(), stroke(withAlpha(kHi, .85f), 1.5f));
  text(c, a, "Ripple " + pct(rip * 100) + (v("rain") > 0 ? "  rain" : "") + "  size " + pct(size * 100), 10, z.height() - 6, kMut, 8);
}
void mapMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the way the sound reads the land: its trail and where it is
  V v{a.d, a.s};
  const Heard& H = *a.heard;
  if (H.report.size() < 42) return;
  const Map P(z);
  const Land& M = landOf(v);
  const float l = (float)clampd(H.rep(2), 0, 1);
  auto at = [&](int i) { const double x = tile(H.report[i]), y = tile(H.report[i + 1]); return P.at(x, y, height(M, x, y) + .04); };
  SkPoint was = at(8);
  for (int i = 1; i < 16; ++i) {
    const SkPoint q = at(8 + i * 2);
    if (std::fabs(H.report[8 + i * 2] - H.report[6 + i * 2]) < 1 && std::fabs(H.report[9 + i * 2] - H.report[7 + i * 2]) < 1) c->drawLine(was, q, stroke(white((.1f + .8f * i / 15) * (.3f + .7f * l)), 2));
    was = q;
  }
  const SkPoint q = at(40);
  spot(c, q.x(), q.y(), 4, kHi, .4f + .6f * l);
}
void mapHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Map P(z);
  const Land& M = landOf(v);
  const double x0 = v("cx", 25), y0 = v("cy", -15), s0 = v("size", 55), tl = v("tilt") * kPi / 180;
  auto at = [&](double x, double y) { x = tile(x); y = tile(y); return P.at(x, y, height(M, x, y)); };
  const SkPoint c = at(x0 / 100, y0 / 100), e = at(x0 / 100 + s0 / 100 * std::cos(tl), y0 / 100 + s0 / 100 * std::sin(tl));
  o.push_back(handle("ctr", c.x(), c.y(), kHi, fmt("Centre %.0f, %.0f", x0, y0), {"cx", "cy"}, [=](DeviceState& s, SkPoint, SkPoint q) {
    const double y = -q.y() / (P.H * .78) * 2, x = (q.x() - y / 2 * P.sk) / P.W * 2;
    s.v["cx"] = clampd(std::round(x0 + x * 100), -100, 100);
    s.v["cy"] = clampd(std::round(y0 + y * 100), -100, 100);
  }));
  o.push_back(handle("size", e.x(), e.y(), 0xff7fd4ff, "Size " + pct(s0), {"size"}, slide("size", s0, 200 / P.W, 0, 100)));
}

// ================================================================================================= Piano: seen from above, its keys play
struct Keys {
  float x0 = 10, W, hy = 118, ky0 = 132, ky1;
  explicit Keys(SkSize z) : W(z.width() - 20), ky1(z.height() - 8) {}
  static bool black(int k) { const int p = k % 12; return p == 1 || p == 4 || p == 6 || p == 9 || p == 11; }  // from A
  static int whites(int k) { int n = 0; for (int i = 0; i < k; ++i) n += !black(i); return n; }
  float str(int k) const { return x0 + W * (k + .5f) / 88; }
  SkRect key(int k) const {
    const float w = W / 52;
    if (black(k)) return SkRect::MakeXYWH(x0 + whites(k - 1) * w + w * .68f, ky0, w * .64f, (ky1 - ky0) * .62f);
    return SkRect::MakeXYWH(x0 + whites(k) * w + .3f, ky0, w - .6f, ky1 - ky0);
  }
  float strikeY(double st, float top) const { return hy - 2 - (hy - 2 - top) * (float)st * 1.6f; }
};
float stringTop(const Keys& G, bool grand, int k) { return grand ? 28 + (G.hy - 44) * std::pow(k / 87.f, .85f) : 36 + (G.hy - 60) * (k / 87.f) * .35f; }
void pianoPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  paper(c, z);
  const Keys G(z);
  const double size = v("size", 100) / 100, felt = v("felt") / 100;
  const bool grand = size >= .45;
  const float x0 = G.x0, x1 = x0 + G.W, hy = G.hy;
  text(c, a, std::string(grand ? size > .85 ? "Concert grand" : "Grand" : "Upright") + (felt > 0 ? "  felt" : "") + (v("age") > 30 ? "  old" : ""), 10, 14, kInk, 10);
  text(c, a, "click the keys to play", z.width() - kTwin - 8, 14, kMut, 9, 2);
  SkPathBuilder f;
  if (grand) f.moveTo(x0 - 2, hy + 4).lineTo(x0 - 2, 24).cubicTo(x0 + G.W * .5f, 24, x1 - G.W * .12f, hy - 60, x1 + 2, hy - 12).lineTo(x1 + 2, hy + 4);
  else f.addRect(SkRect::MakeXYWH(x0 - 2, 30, G.W + 4, hy - 26));
  c->drawPath(f.detach(), stroke(withAlpha(kMut, .28f), 1));
  SkPathBuilder bass, steel, st, ham, damp;
  for (int k = 0; k < 88; ++k) {
    const float x = G.str(k), y = stringTop(G, grand, k);
    (k < 28 ? bass : steel).moveTo(grand ? x : x - 6 + 12 * (k / 87.f), y).lineTo(x, hy - 2);
    ham.addRect(SkRect::MakeXYWH(x - 1, hy, std::max(1.2f, G.W / 88 - .6f), 5));
    if (k < 68 && k % 2 == 0) damp.addRect(SkRect::MakeXYWH(x - 1.5f, hy - 22, G.W / 44 - 1, 4));
    if (k % 3 == 0) { const SkPoint q{x, G.strikeY(v("strike", 12) / 100, y)}; k ? st.lineTo(q) : st.moveTo(q); }
  }
  c->drawPath(bass.detach(), stroke(withAlpha(0xffc98d52, .3f), 1.1f));
  c->drawPath(steel.detach(), stroke(withAlpha(kInk, .22f), .6f));
  c->drawPath(st.detach(), stroke(withAlpha(kOr, .5f), 1, true, 2, 3));
  if (felt > 0) c->drawRect(SkRect::MakeXYWH(x0, hy - 12, G.W, 5), fill(withAlpha(0xff8f7b63, .15f + .45f * (float)felt)));
  c->drawPath(damp.detach(), fill(withAlpha(flatPage(0xff5d5a55), .6f)));
  c->drawPath(ham.detach(), fill(withAlpha(flatPage(0xffb9b2a6), .35f)));
  SkPathBuilder w, b;
  for (int k = 0; k < 88; ++k) (Keys::black(k) ? b : w).addRect(G.key(k));
  c->drawPath(w.detach(), fill(flatPage(0xffe9e4da)));
  c->drawPath(b.detach(), fill(flatPage(0xff16161a)));
  float x = x0 + 2;
  for (auto [k, name, d, step] : {std::tuple{"hnoise", "hammer", 45., 48.f}, {"knoise", "keys", 30., 36.f}, {"dnoise", "dampers", 30., 0.f}}) {
    c->drawCircle(x, G.ky0 - 5, 2.2f, fill(withAlpha(kOr, .3f + .7f * (float)v(k, d) / 100)));
    text(c, a, name, x + 5, G.ky0 - 2, kMut, 7);
    x += step;
  }
}
void pianoMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the keys that are down, their strings and hammers
  const Keys G(z);
  const Heard& H = *a.heard;
  const bool grand = V{a.d, a.s}("size", 100) / 100 >= .45;
  float level[88] = {0};
  bool down[88] = {false};
  if (H.report.size() >= 52)
    for (int i = 0; i < 44; ++i) {
      const int q = (int)std::lround(H.report[8 + i]), v2[2] = {q / 256, q % 256};
      for (int j = 0; j < 2; ++j) { down[i * 2 + j] = v2[j] >= 100; level[i * 2 + j] = (v2[j] % 100) / 99.f; }
    }
  for (const auto& n : H.notes)
    if (const int k = n.pitch - 21; k >= 0 && k < 88) {
      if (n.off > H.now) down[k] = true;
      if (const float f = H.flash(n, .2); f > 0) c->drawRect(SkRect::MakeXYWH(G.str(k) - 1.5f, G.hy - 5 * f, 3, 8), fill(withAlpha(kHi, f)));
    }
  for (int pass = 0; pass < 2; ++pass)
    for (int k = 0; k < 88; ++k) {
      if (level[k] > .02f && !pass) {
        const float x = G.str(k), y = stringTop(G, grand, k), w = (float)std::sin(H.now * (30 + k)) * 1.6f * level[k];
        c->drawLine(grand ? x : x - 6 + 12 * (k / 87.f), y, x + w, G.hy - 2, stroke(withAlpha(kHi, .9f * level[k]), 1.4f));
      }
      if (down[k] && Keys::black(k) == (pass == 1)) c->drawRect(G.key(k), fill(kOr));
      if (!pass && down[k] && !Keys::black(k))
        for (int q : {k - 1, k + 1}) if (q >= 0 && q < 88 && Keys::black(q)) c->drawRect(G.key(q), fill(flatPage(0xff16161a)));  // the black ones lie over it
    }
}
void pianoHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Keys G(z);
  const double st = v("strike", 12), a = lo(d, "strike", 4), b = hi(d, "strike", 25);
  const bool grand = v("size", 100) >= 45;
  const int k = 21;
  const float t = stringTop(G, grand, k), per = (G.hy - 2 - t) * 1.6f / 100;
  o.push_back(handle("strike", G.str(k), G.strikeY(st / 100, t), kOr, "Strike point " + pct(st), {"strike"},
                     [=](DeviceState& s, SkPoint, SkPoint q) { s.v["strike"] = clampd(std::round((st - q.y() / per) * 10) / 10, a, b); }));
  float x = G.x0 + 2;
  for (auto [key, name, def, step] : {std::tuple{"hnoise", "Hammer noise", 45., 48.f}, {"knoise", "Key noise", 30., 36.f}, {"dnoise", "Damper noise", 30., 0.f}}) {
    const double was = v(key, def);
    o.push_back(handle(key, x, G.ky0 - 5, kHi, std::string(name) + " " + pct(was), {key}, [key = key, was](DeviceState& s, SkPoint, SkPoint q) { s.v[key] = clampd(std::round(was - q.y()), 0, 100); }));
    o.back().reach = 6;
    o.back().look = PicHandle::Ring;
    x += step;
  }
}
int pianoKey(const DeviceState&, SkSize z, SkPoint p) {
  const Keys G(z);
  if (p.y() < G.ky0) return 60;
  int hit = -1;
  for (int k = 0; k < 88; ++k) if (G.key(k).makeOutset(.4f, 0).contains(p.x(), p.y()) && (hit < 0 || Keys::black(k))) hit = k;
  return hit < 0 ? -1 : 21 + hit;
}
}  // namespace

void addPics4(std::map<std::string, InstPic>& o) {
  auto put = [&](const char* t, float w, auto* paint, auto* handles) -> InstPic& {
    InstPic& p = o[t];
    p.width = w;
    p.paint = paint;
    p.handles = handles;
    p.hear = true;
    p.hearPitch = 60;
    return p;
  };
  auto go = [](InstPic& p, auto* move) -> InstPic& { p.move = move; p.tail = physTail; return p; };
  go(put("rmat", 320, matterPaint, matterHandles), matterMove);
  go(put("fila", 320, wirePaint, wireHandles), wireMove);
  go(put("mlth", 340, monoPaint, monoHandles), monoMove);
  go(put("latt", 320, sheetPaint, sheetHandles), sheetMove);
  go(put("topo", 340, mapPaint, mapHandles), mapMove);
  go(put("pno", 360, pianoPaint, pianoHandles), pianoMove).pitchAt = pianoKey;
}

// Resonant Matter, Filament and Lattice as effects: the same body, rung by the track's sound (native/engine/core/dev_fila.h, dev_latt.h
// tell the numbers their instruments tell). It swings while it rings.
bool matterTold(const std::vector<float>& r) {
  for (size_t k = 16; k < 24 && k < r.size(); ++k) if (r[k] > -60) return true;
  return false;
}
bool wireTold(const std::vector<float>& r) { return r.size() >= 48 && r[14] > -60; }
bool sheetTold(const std::vector<float>& r) { return r.size() >= 58 && r[57] > 1e-5f; }

void bodyFxPics(std::map<std::string, InstPic>& o) {
  for (auto [type, told] : {std::tuple{"rmat", &matterTold}, {"fila", &wireTold}, {"latt", &sheetTold}}) {
    InstPic p = *instPic(type);
    p.width = 260;
    p.hear = false;
    p.tail = nullptr;
    p.told = told;
    p.jump = InstPic::Near;
    o[type] = p;
  }
}

}  // namespace fn::dev
