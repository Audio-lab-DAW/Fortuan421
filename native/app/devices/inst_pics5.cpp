// Fortuan Native: the own pictures of Quasar, Cortex, Proxima Centauri, Sing Synth and the Mouth Kit (see inst_pics.h), drawn after the
// web app's. Each shows the instrument at rest, from its values.
#include <array>

#include "devices/inst_pics_kit.h"
#include "core/safe_text.h"
#include "devices/mouth_kit.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr double kPi = 3.14159265358979;
constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner
constexpr SkColor kInk = 0xffececf1, kMut = 0xff9f9fab, kOr = 0xffe8a255, kHi = 0xffffd68a, kBack = 0xff07080c, kPink = 0xffff7ab6;
int gKeyRoot = -1;       // the song's key, for the Sing Synth
std::string gKeyScale;

bool on(const V& v, const char* k) { const std::string t = v.text(k, "0"); return t == "1" || t == "true"; }
// a light from `at`; the flat look fills the shape with one quiet colour, and draws no light over the whole picture
SkPaint glow(SkPoint at, float r, SkColor in, SkColor mid) {
  if (ui::flatLook()) return fill(ui::flatRun(in, SkColorSetA(mid, 0)));
  const SkColor cs[3] = {in, mid, SkColorSetA(mid, 0)};
  const float ps[3] = {0, .45f, 1};
  SkPaint p;
  p.setAntiAlias(true);
  p.setShader(SkGradientShader::MakeRadial(at, r, cs, ps, 3, SkTileMode::kClamp));
  return p;
}
SkRect oval(float cx, float cy, float rx, float ry) { return SkRect::MakeLTRB(cx - rx, cy - ry, cx + rx, cy + ry); }

// ================================================================================================= Quasar: the hole, its disk, the second hole
struct Hole {
  float cx, cy, R, Ri, Ro, K = .22f;
  Hole(const V& v, SkSize z) : cx(z.width() / 2), cy(z.height() / 2) {
    const double m = clampd(v("mass", 60) / 150, 0, 1.5), din = std::max(1., v("din", 1)), dout = std::max(din + 1, v("dout", 12));
    R = std::min(z.width() * .5f, z.height() * .82f) * (.075f + .14f * (float)std::pow(m, .7));
    Ri = R * (1.25f + .06f * (float)std::min(12., din));
    Ro = std::max(Ri + 10, std::min(z.width() * .47f, R * (2.6f + (float)std::log2(dout / din) * .55f)));
  }
};
bool heard(double db) { return db > -89.95; }
void quasarPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Hole G(v, z);
  const float w = z.width(), h = z.height();
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kBack)));
  const bool blue = on(v, "blue") || v.text("pol", "Black") == "White", disk = heard(v("dsk", -90));
  const SkColor in = blue ? flatPage(0xffe6f2ff) : 0xfffff0d0, out = blue ? 0xff4a86d8 : 0xffa8481c;
  auto mix = [](SkColor p, SkColor q, float t) {
    auto m = [t](int x, int y) { return (int)(x + (y - x) * t); };
    return SkColorSetRGB(m(SkColorGetR(p), SkColorGetR(q)), m(SkColorGetG(p), SkColorGetG(q)), m(SkColorGetB(p), SkColorGetB(q)));
  };
  if (!ui::flatLook()) c->drawRect(SkRect::MakeSize(z), glow({G.cx, G.cy}, G.Ro * 1.1f, withAlpha(out, disk ? .3f : .16f), withAlpha(out, .06f)));
  vline(c, G.cx, 24, h - 18, stroke(withAlpha(kMut, .18f), 1));
  const int lanes = disk ? 12 : 7;
  auto lane = [&](int i) { return std::pair{G.Ri + (G.Ro - G.Ri) * i / (lanes - 1), i / (float)(lanes - 1)}; };
  const float lit = disk ? .85f : .45f;
  // the far half of the disk, bent up and over the shadow by the hole's pull, and its fainter image below
  for (int i = 0; i < lanes; ++i) {
    const auto [rx, u] = lane(i);
    const SkPaint p = stroke(withAlpha(mix(in, out, std::min(1.f, u * 1.6f)), lit * (1 - .7f * u)), 1.1f);
    for (float up : {1.f, -.45f}) {
      SkPathBuilder b;
      for (int k = 0; k <= 60; ++k) {
        const float t = (float)kPi * k / 60, x = std::cos(t) * rx, wide = G.R * (.95f + 1.25f * u), lift = G.R * (1.1f + .95f * u) * std::exp(-x * x / (2 * wide * wide));
        const float y = -up * std::max(std::sin(t) * rx * G.K * (up > 0 ? 1 : .6f), lift);
        k ? b.lineTo(G.cx + x, G.cy + y) : b.moveTo(G.cx + x, G.cy + y);
      }
      if (up > 0 || i < lanes / 2) c->drawPath(b.detach(), p);
    }
  }
  c->drawCircle(G.cx, G.cy, G.R, fill(SK_ColorBLACK));
  const int rings = (int)clampd(std::lround(v("orbits")), 0, 6);
  for (int k = rings; k >= 1; --k) c->drawCircle(G.cx, G.cy, G.R * (1.06f + .045f * k), stroke(withAlpha(in, .3f), .8f));
  c->drawCircle(G.cx, G.cy, G.R * 1.06f, stroke(withAlpha(in, .8f), 1.4f));
  for (int i = 0; i < lanes; ++i) {  // the near half
    const auto [rx, u] = lane(i);
    c->drawArc(oval(G.cx, G.cy, rx, rx * G.K), 0, 180, false, stroke(withAlpha(mix(in, out, std::min(1.f, u * 1.6f)), lit * (1 - .7f * u)), 1.1f));
  }
  if (heard(v("bin", -6)) && !a.under) {
    const float d = G.R * 3.25f, t = .12f * 2 * (float)kPi, r2 = G.R * (float)clampd(v("bratio", .8), .25, 1) * .55f;
    const SkPoint q{G.cx + std::cos(t) * d, G.cy + std::sin(t) * d * .5f};
    c->drawArc(oval(G.cx, G.cy, d, d * .5f), 43.2f - 69, 60, false, stroke(withAlpha(kMut, .45f), 1, true, 2, 3));
    c->drawCircle(q, r2, fill(SK_ColorBLACK));
    c->drawCircle(q, r2, stroke(withAlpha(kOr, .85f), 1.3f));
  }
  const std::string fate = v.text("fate", "Merge");
  text(c, a, "Fate " + (fate == "Event" ? v.text("event", "Merge") : fate), 10, 14, kInk, 10);
  text(c, a, on(v, "real") ? fmt("%.3g suns", v("msun", 10)) : "Mass " + pct(v("mass", 60)), w - kTwin - 8, 14, kInk, 10, 2);
  text(c, a, "click to hear it", G.cx, h - 6, kMut, 8.5f, 1);
  if (v("morph") > 0) text(c, a, "Morph " + pct(v("morph")) + " to B", w - 10, h - 6, kMut, 8.5f, 2);
}
double ringTail(const DeviceDef&, const DeviceState&) { return 6; }  // these fade by themselves: until the track is silent
void quasarMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the second hole spirals in, the ring sounds, the hot spots run round
  V v{a.d, a.s};
  const Hole G(v, z);
  const Heard& H = *a.heard;
  const float pk = (float)std::min(1., H.rep(1) * 1.5), ring = (float)std::min(1., H.rep(4));
  if (heard(v("bin", -6)) && H.rep(3) > .02) {
    const float d = G.R * (1.1f + 2.15f * (float)std::sqrt(clampd(H.rep(3), 0, 1))), t = (float)H.rep(2), r2 = G.R * (float)clampd(v("bratio", .8), .25, 1) * .55f;
    const SkPoint q{G.cx + std::cos(t) * d, G.cy + std::sin(t) * d * .5f};
    if (std::sin(t) > -.2f || d > G.R * 1.6f) {
      c->drawArc(oval(G.cx, G.cy, d, d * .5f), t * 180 / (float)kPi - 70, 62, false, stroke(withAlpha(kOr, .5f), 1.2f));
      c->drawCircle(q, r2, fill(SK_ColorBLACK));
      c->drawCircle(q, r2, stroke(kOr, 1.5f));
    }
  }
  if (ring > .01f)
    for (int k = 0; k < 3; ++k) c->drawCircle(G.cx, G.cy, G.R * (1.08f + .16f * k + .05f * (float)std::sin(H.now * 24 + k)), stroke(withAlpha(flatPage(0xffe6f2ff), ring * (.8f - .22f * k)), 2));
  c->drawCircle(G.cx, G.cy, G.R * 1.06f, stroke(withAlpha(0xfffff0d0, .3f + .7f * pk), 1.4f + 1.6f * pk));
  if (heard(v("dsk", -90)))
    for (int k = 0; k < std::min(6, (int)std::lround(v("dspots"))); ++k) {
      const float t = (float)(H.rep(8 + k) * 2 * kPi), r = G.Ri + (G.Ro - G.Ri) * (.15f + .13f * k);
      const float y = G.cy + std::sin(t) * r * G.K;
      if (std::sin(t) > 0 || std::fabs(std::cos(t) * r) > G.R * 1.3f) spot(c, G.cx + std::cos(t) * r, y, 2.4f, 0xfffff0d0, .9f);
    }
  if (const float jet = (float)std::min(1., H.rep(6)); jet > .01f)
    for (float s : {-1.f, 1.f}) c->drawRect(SkRect::MakeLTRB(G.cx - 2 - 3 * jet, s < 0 ? 22 : G.cy + G.R, G.cx + 2 + 3 * jet, s < 0 ? G.cy - G.R : z.height() - 16), fill(withAlpha(0xffbfe0ff, .6f * jet)));
}
void quasarHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Hole G(v, z);
  const double m0 = v("mass", 60), d0 = std::max(2., v("dout", 12)), din = std::max(1., v("din", 1));
  o.push_back(handle("mass", G.cx + G.R, G.cy, kOr, "Mass " + pct(m0), {"mass"}, [m0](DeviceState& s, SkPoint, SkPoint q) { s.v["mass"] = clampd(std::round(m0 + q.x() * 2), 0, 150); }));
  o.push_back(handle("dout", G.cx - G.Ro, G.cy, kHi, fmt("Disk edge %.1f r", d0), {"dout"},
                     [d0, din](DeviceState& s, SkPoint, SkPoint q) { s.v["dout"] = clampd(d0 * std::exp(-q.x() / 30), std::max(2., din + 1), 40); }));
  if (!heard(v("bin", -6))) return;
  const double r0 = v("bratio", .8);
  const float t = .12f * 2 * (float)kPi, e = G.R * 3.25f;
  o.push_back(handle("bratio", G.cx + std::cos(t) * e, G.cy + std::sin(t) * e * .5f, SK_ColorWHITE, "Second hole " + pct(r0 * 100), {"bratio"},
                     [r0](DeviceState& s, SkPoint, SkPoint q) { s.v["bratio"] = clampd(std::round((r0 - q.y() / 70) * 100) / 100, .05, 1); }));
}

// ================================================================================================= Cortex: the map of models, or the harmonics
struct Chart {
  float w, top = 28, mh, mx = 10, wd, x0, xw, y0, yh, hh;
  SkRect tab[2];
  explicit Chart(SkSize z) : w(z.width()), mh(z.height() - 26 - top) {
    wd = std::round(w * .66f) - 20;
    x0 = mx + 8; xw = wd - 16; y0 = top + 10; yh = mh - 20; hh = std::round(mh * .66f);
    tab[1] = SkRect::MakeXYWH(w - kTwin - 6 - 58, 4, 58, 17);
    tab[0] = SkRect::MakeXYWH(tab[1].left() - 4 - 34, 4, 34, 17);
  }
  SkPoint corner(int i) const { return {x0 + xw * (i & 1), y0 + yh * (i >> 1)}; }
};
std::function<std::string(const std::string&)> gModelName;
const char* const kModel[4] = {"ma", "mb", "mc", "md"};
std::string modelId(const V& v, int i) { const std::string m = v.text(kModel[i], "none"); return m == "none" ? "" : m; }
std::string modelName(const V& v, int i) {
  if (const std::string id = modelId(v, i); id.rfind("mine-", 0) == 0) {  // one made on the Train page
    const std::string own = gModelName ? gModelName(id) : "";
    return own.empty() ? "your own model" : own;
  }
  const std::string m = modelId(v, i);
  if (const ChoiceDef* c = v.d.choice(kModel[i])) for (auto& [k, l] : c->opts) if (k == m) { const size_t p = l.find("\xC2\xB7 "); return p == std::string::npos ? l : l.substr(p + 3); }
  return m;
}
bool harmonics(const V& v) { return v.text("dview", "Map") == "Harmonics"; }
bool fourModels(const V& v) { return !modelId(v, 2).empty() || !modelId(v, 3).empty(); }
SkPoint blendAt(const V& v, const Chart& G) {
  const bool four = fourModels(v);
  return {G.x0 + G.xw * (float)(four ? v("mapx") : v("morph")) / 100, four ? G.y0 + G.yh * (float)v("mapy") / 100 : G.y0};
}
void cortexPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Chart G(z);
  const float w = z.width();
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kBack)));
  std::string names;
  int n = 0;
  for (int i = 0; i < 4; ++i) if (!modelId(v, i).empty() && ++n <= 2) names += (n > 1 ? " + " : "") + modelName(v, i);
  if (names.size() > 26) names = utf8::cut(names, 25) + "\xE2\x80\xA6";
  text(c, a, n ? names + (n > 2 ? fmt(" +%d", n - 2) : "") : "no model", G.mx, 15, kInk, 10);
  const int view = harmonics(v);
  for (int k = 0; k < 2; ++k) {
    if (k == view) c->drawRRect(cornered(G.tab[k], 7), fill(withAlpha(kPink, .14f)));
    c->drawRRect(cornered(G.tab[k], 7), stroke(withAlpha(k == view ? kPink : kInk, k == view ? .95f : .35f), 1));
    text(c, a, k ? "Harmonics" : "Map", G.tab[k].centerX(), 16, k == view ? kInk : kMut, 9, 1);
  }
  if (!view) {
    const SkPaint grid = stroke(withAlpha(kInk, .16f), 1);
    for (int i = 0; i <= 4; ++i) {
      vline(c, G.mx + G.wd * i / 4, G.top, G.top + G.mh, grid);
      hline(c, G.top + G.mh * i / 4, G.mx, G.mx + G.wd, grid);
    }
    const SkPoint at = blendAt(v, G);
    const float mx = (at.x() - G.x0) / G.xw, my = (at.y() - G.y0) / G.yh, W[4] = {(1 - mx) * (1 - my), mx * (1 - my), (1 - mx) * my, mx * my};
    for (int i = 0; i < 4; ++i) {
      const SkPoint P = G.corner(i);
      const bool right = i & 1, low = i >> 1;
      if (modelId(v, i).empty()) {  // an empty corner: click it to put a model there
        c->drawCircle(P, 6, stroke(withAlpha(kPink, .5f), 1, true, 2, 3));
        c->drawLine(P.x() - 3, P.y(), P.x() + 3, P.y(), stroke(withAlpha(kPink, .5f), 1));
        c->drawLine(P.x(), P.y() - 3, P.x(), P.y() + 3, stroke(withAlpha(kPink, .5f), 1));
        text(c, a, std::string(1, "ABCD"[i]), P.x() + (right ? -12 : 12), P.y() + (low ? -9 : 15), white(.4f), 9, right ? 2 : 0);
        continue;
      }
      for (int r = 1; r <= 3; ++r) c->drawCircle(P, 6 + r * 9, stroke(withAlpha(kPink, (.12f + .3f * W[i]) / r), 1));
      c->drawCircle(P, 3.5f + 2.5f * W[i], fill(withAlpha(kPink, .4f + .55f * W[i])));
      std::string nm = modelName(v, i);
      if (nm.size() > 15) nm = utf8::cut(nm, 14) + "\xE2\x80\xA6";
      text(c, a, std::string(1, "ABCD"[i]) + " " + nm, P.x() + (right ? -10 : 10), P.y() + (low ? -9 : 16), kInk, 9, right ? 2 : 0);
    }
    if (n) {
      c->drawCircle(at, 7, stroke(withAlpha(kOr, .9f), 1.5f));
      c->drawCircle(at, 2.5f, fill(kOr));
    }
    const float nx = G.mx + G.wd + 24, nw = w - nx - 20;
    for (int k = 0; k < 24; ++k) c->drawCircle(nx + nw * (k / 8) / 2, G.top + 8 + (G.mh - 20) * (k % 8 + .5f) / 8, 2.2f, fill(withAlpha(kInk, .2f)));
    text(c, a, "units", nx + nw / 2, G.top + G.mh, kMut, 8, 1);
  } else {
    const float x1 = w - G.mx, bw = (x1 - G.mx) / 64, yb = G.top + G.hh, nh = G.mh - G.hh - 14, nb = (x1 - G.mx) / 16;
    const int used = (int)clampd(std::lround(v("hcount", 64)), 8, 64);
    const double odd = v("oddeven") / 100;
    hline(c, yb, G.mx, x1, stroke(withAlpha(kInk, .14f), 1));
    for (int i = 0; i < 64; ++i) {  // which harmonics are in use, and the balance of odd and even
      const double g = (i % 2 ? 1 + std::min(0., odd) : 1 - std::max(0., odd));
      const float hgt = std::max(1.f, (G.hh - 16) * (float)(std::pow(1 - i / 80., 2) * g));
      c->drawRect(SkRect::MakeXYWH(G.mx + i * bw + .5f, yb - hgt, std::max(1.f, bw - 1), hgt), fill(withAlpha(i < used ? (i % 2 ? 0xffffa3cf : kPink) : kInk, i < used ? .5f : .1f)));
    }
    const float x = G.mx + (x1 - G.mx) * used / 64;
    c->drawLine(x, G.top + 2, x, yb, stroke(withAlpha(kOr, .6f), 1, true));
    text(c, a, std::to_string(used) + " harmonics", x > w - 90 ? x - 5 : x + 5, G.top + 11, white(.6f), 8.5f, x > w - 90 ? 2 : 0);
    const float noise = (float)clampd((v("ln") + 60 + v("breath")) / 66, 0, 1);
    text(c, a, "Noise", G.mx, yb + 11, kMut, 8);
    for (int i = 0; i < 16; ++i) c->drawRect(SkRect::MakeXYWH(G.mx + i * nb + 1, yb + 14 + nh * (1 - noise), nb - 2, std::max(1.f, nh * noise)), fill(withAlpha(kOr, .3f)));
  }
  text(c, a, a.voice && a.voice->on ? "Microphone and notes" : "Notes", G.mx, z.height() - 8, kMut, 8.5f);
}
void cortexMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // as loud as the voice is
  V v{a.d, a.s};
  const Chart G(z);
  const float l = (float)a.heard->env(.02, .3, .8, .3), w = z.width();
  if (l < .01f) return;
  if (harmonics(v)) {
    const float x1 = w - G.mx, yb = G.top + G.hh;
    const float x = G.mx + (x1 - G.mx) * (float)clampd(v("hcount", 64), 8, 64) / 64;
    c->drawRect(SkRect::MakeLTRB(G.mx, G.top + 14, x, yb), down(G.top + 14, yb, withAlpha(kPink, 0), withAlpha(kPink, .4f * l)));
    return;
  }
  const SkPoint at = blendAt(v, G);
  for (int k = 0; k < 3; ++k) {
    const double u = std::fmod(a.heard->now * .9 + k / 3., 1.);
    c->drawCircle(at, 7 + (float)u * 34, stroke(withAlpha(kOr, (float)(1 - u) * .7f * l), 1.5f));
  }
  spot(c, at.x(), at.y(), 4, kOr, l);
  const float nx = G.mx + G.wd + 24, nw = w - nx - 20;
  for (int k = 0; k < 24; ++k) {  // the units of the network, each with its own pace
    const float g = l * (float)std::pow(.5 + .5 * std::sin(a.heard->now * (3 + (k * 7) % 5) + k * 1.9), 2);
    c->drawCircle(nx + nw * (k / 8) / 2, G.top + 8 + (G.mh - 20) * (k % 8 + .5f) / 8, 2.4f + g, fill(withAlpha(kPink, g)));
  }
}
void cortexHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Chart G(z);
  if (harmonics(v)) {
    const double n = clampd(std::round(v("hcount", 64)), 8, 64);
    PicHandle h = handle("hcount", G.mx + (G.w - 2 * G.mx) * (float)n / 64, G.top + 2, kOr, fmt("%.0f harmonics", n), {"hcount"},
                         [G](DeviceState& s, SkPoint p, SkPoint) { s.v["hcount"] = clampd(std::round((p.x() - G.mx) / (G.w - 2 * G.mx) * 64), 8, 64); });
    h.look = PicHandle::Line;
    h.y1 = G.top + G.hh;
    h.reach = 6;
    o.push_back(std::move(h));
    return;
  }
  const bool four = fourModels(v);
  if (!four && modelId(v, 1).empty()) return;
  const SkPoint at = blendAt(v, G);
  auto move = [G, four](DeviceState& s, SkPoint p, SkPoint) {
    const double x = clampd(std::round((p.x() - G.x0) / G.xw * 100), 0, 100), y = clampd(std::round((p.y() - G.y0) / G.yh * 100), 0, 100);
    if (four) { s.v["mapx"] = x; s.v["mapy"] = y; } else s.v["morph"] = x;
  };
  if (four) o.push_back(handle("blend", at.x(), at.y(), kOr, fmt("X %.0f%%  Y %.0f%%", v("mapx"), v("mapy")), {"mapx", "mapy"}, move));
  else o.push_back(handle("blend", at.x(), at.y(), kOr, "Morph " + pct(v("morph")), {"morph"}, move));
}
int cortexCorner(const Chart& G, SkPoint p) { for (int i = 0; i < 4; ++i) if (SkPoint::Distance(p, G.corner(i)) < 13) return i; return -1; }
bool cortexPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {  // anywhere on the map: the mix comes to the pointer
  V v{d, s};
  const Chart G(z);
  const bool harm = harmonics(v);
  if (!SkRect::MakeXYWH(G.mx, G.top, harm ? G.w - 2 * G.mx : G.wd, harm ? G.hh : G.mh).contains(p.x(), p.y()) || (!harm && cortexCorner(G, p) >= 0)) return false;
  std::vector<PicHandle> hs;
  cortexHandles(d, s, z, {}, hs);
  if (hs.empty()) return false;
  held = hs[0];
  held.now = true;
  return true;
}
bool cortexTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Chart G(z);
  for (int k = 0; k < 2; ++k)
    if (G.tab[k].makeOutset(1, 3).contains(p.x(), p.y())) { s.s["dview"] = k ? "Harmonics" : "Map"; keys = {"c:dview"}; return true; }
  if (harmonics(V{d, s})) return false;
  const int i = cortexCorner(G, p);
  if (i >= 0) keys = {std::string("menu:") + kModel[i]};
  return i >= 0;
}

// ================================================================================================= Sing Synth: the keyboard with the key's notes
struct Scale { const char *id, *name; std::vector<int> pc; };
const std::vector<Scale>& scales() {
  static const std::vector<Scale> S = {{"chrom", "chromatic", {}}, {"major", "major", {0, 2, 4, 5, 7, 9, 11}}, {"minor", "minor", {0, 2, 3, 5, 7, 8, 10}},
      {"phryg", "Phrygian", {0, 1, 3, 5, 7, 8, 10}}, {"phrdom", "Phrygian dominant", {0, 1, 4, 5, 7, 8, 10}}, {"harm", "harmonic minor", {0, 2, 3, 5, 7, 8, 11}},
      {"dorian", "Dorian", {0, 2, 3, 5, 7, 9, 10}}, {"penta", "minor pentatonic", {0, 3, 5, 7, 10}}};
  return S;
}
struct Tune { int root = -1; const Scale* sc = nullptr; bool has(int m) const { return root < 0 || !sc || sc->pc.empty() || std::count(sc->pc.begin(), sc->pc.end(), ((m - root) % 12 + 12) % 12); } };
Tune tuneOf(const V& v) {
  Tune t;
  const std::string k = v.text("key", "project");
  std::string sc = v.text("scale", "minor");
  if (k == "free") return t;
  if (k == "project") {
    t.root = gKeyRoot;
    sc = gKeyScale == "major" ? "major" : gKeyScale == "dorian" ? "dorian" : gKeyScale.rfind("harmonic", 0) == 0 ? "harm" : gKeyScale == "minor pentatonic" ? "penta" : "minor";
  } else t.root = std::atoi(k.c_str());
  for (auto& s : scales()) if (sc == s.id) t.sc = &s;
  return t;
}
constexpr float kKeyW = 34, kSingTop = 24, kLevelW = 22;
constexpr int kSingRows = 25;
int gSingLo = 48;  // the lowest row; while it listens the rows follow the voice, an octave at a time
float singRow(SkSize z) { return (z.height() - kSingTop - 10) / kSingRows; }
float singY(SkSize z, double m) { return z.height() - 10 - (float)(m - gSingLo + .5) * singRow(z); }
float gateY(SkSize z, double thr) { return kSingTop + 6 + (z.height() - kSingTop - 16) * (1 - (float)clampd((thr + 70) / 60, 0, 1)); }
void singPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const VoiceLive* mic = a.voice && a.voice->on ? a.voice : nullptr;
  if (!a.thumb) {
    if (!mic) gSingLo = 48;
    else if (mic->note > 0) {
      while (mic->note < gSingLo) gSingLo -= 12;
      while (mic->note >= gSingLo + kSingRows) gSingLo += 12;
    }
  }
  const float w = z.width(), rh = singRow(z), xr = w - kLevelW;
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(0xff05050c)));
  const Tune K = tuneOf(v);
  for (int m = gSingLo; m < gSingLo + kSingRows; ++m) {
    const int pc = m % 12;
    const bool in = K.has(m), black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10, root = K.root >= 0 && pc == K.root;
    const float y = singY(z, m) - rh / 2;
    if (in) c->drawRect(SkRect::MakeXYWH(kKeyW + 2, y, xr - kKeyW - 2, rh - .5f), fill(root ? withAlpha(kPink, .1f) : white(.035f)));
    c->drawRect(SkRect::MakeXYWH(0, y + .5f, black ? kKeyW * .62f : kKeyW, std::max(1.f, rh - 1)), fill(mic && mic->note == m ? kPink : withAlpha(black ? flatPage(0xff1b1d26) : flatPage(0xffc9ccd6), in ? .9f : .35f)));
    if (in && K.root >= 0) c->drawRect(SkRect::MakeXYWH(kKeyW - 3, y + rh * .3f, 2, rh * .4f), fill(withAlpha(kPink, .55f)));
    if (pc == 0) text(c, a, noteName(m), kKeyW + 5, y + rh / 2 + 3, white(.3f), 8);
  }
  if (mic) {  // what you sing (thin) and what the synth plays (bright), 4 seconds
    const float x0 = kKeyW + 2, wide = xr - x0 - 4;
    auto draw = [&](float VoiceLive::Sung::* at, const SkPaint& pen) {
      SkPathBuilder p;
      bool down = false;
      for (const auto& q : mic->sung) {
        const float m = q.*at;
        if (m < gSingLo - 1 || m > gSingLo + kSingRows) { down = false; continue; }  // silent, or off the picture
        const SkPoint to{x0 + wide * (float)(1 - (mic->now - q.t) / 4), singY(z, m)};
        down ? p.lineTo(to) : p.moveTo(to);
        down = true;
      }
      c->drawPath(p.detach(), pen);
    };
    c->save();
    c->clipRect(SkRect::MakeLTRB(x0, kSingTop, xr, z.height() - 4));
    draw(&VoiceLive::Sung::raw, stroke(withAlpha(flatPage(0xffcfd3db), .55f), 1));
    draw(&VoiceLive::Sung::out, stroke(withAlpha(kPink, .25f), 6));
    draw(&VoiceLive::Sung::out, stroke(kPink, 2.6f));
    c->restore();
  } else {
    // a hummed phrase and what the synth makes of it
    const double mid = 60, oct = 0;
    const double P[8][2] = {{.06, -2.3}, {.22, -2.1}, {.28, .4}, {.46, .7}, {.52, 3.2}, {.72, 2.6}, {.78, -.3}, {.94, 0}};
    auto X = [&](double u) { return kKeyW + 26 + (float)u * (xr - kKeyW - 34); };
    const double str = v("str", 100) / 100;
    SkPathBuilder hum, sung;
    for (int i = 0; i < 8; ++i) { const SkPoint q{X(P[i][0]), singY(z, mid + P[i][1] + std::sin(i * 2.1) * .25)}; i ? hum.lineTo(q) : hum.moveTo(q); }
    for (int i = 0; i < 8; i += 2) {
      const double m = mid + P[i][1];
      int best = (int)std::lround(m);
      double away = 9;
      for (int q = best - 2; q <= best + 2; ++q) if (K.has(q) && std::fabs(q - m) < away) { away = std::fabs(q - m); best = q; }
      const float y = singY(z, m + (best - m) * str + oct);
      sung.moveTo(X(P[i][0]), y).lineTo(X(P[i + 1][0]), y);
    }
    c->drawPath(hum.detach(), stroke(withAlpha(flatPage(0xffcfd3db), .45f), 1));
    c->drawPath(sung.detach(), stroke(kPink, 2.4f));
  }
  static const char* const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  text(c, a, K.root < 0 ? "Free, any note" : std::string(N[K.root % 12]) + " " + (K.sc ? K.sc->name : ""), kKeyW + 6, 15, white(.55f), 9);
  text(c, a, !mic ? "click a row to hear it" : mic->note > 0 ? noteName(mic->note) : "Listening: hum or sing", w - kTwin - 10, 15, white(mic && mic->note > 0 ? 1.f : .35f), 8.5f, 2, mic && mic->note > 0);
  const float y0 = gateY(z, -10), y1 = gateY(z, -70), t = gateY(z, v("thr", -50));
  c->drawRect(SkRect::MakeLTRB(w - 12, y0, w - 8, y1), fill(white(.08f)));
  if (mic) {
    const float l = gateY(z, clampd(mic->level, -70, -10));
    c->drawRect(SkRect::MakeLTRB(w - 12, l, w - 8, y1), fill(l < t ? kPink : white(.35f)));
  }
  c->drawRect(SkRect::MakeLTRB(w - 15, t - .5f, w - 5, t + .5f), fill(SK_ColorWHITE));
}
void singMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the keys that sound, a line at each one's height
  const float rh = singRow(z), xr = z.width() - kLevelW;
  V v{a.d, a.s};
  for (const auto& n : a.heard->notes) {
    const float l = (float)a.heard->env(n, v("aa", .01), v("ad", .3), v("as", .8), v("ar", .2));
    if (l < .01f) continue;
    int m = n.pitch;
    while (m < gSingLo) m += 12;
    while (m > gSingLo + kSingRows - 1) m -= 12;
    const float y = singY(z, m) - rh / 2;
    c->drawRect(SkRect::MakeXYWH(0, y + .5f, kKeyW, std::max(1.f, rh - 1)), fill(withAlpha(kPink, l)));
    c->drawRect(SkRect::MakeXYWH(kKeyW + 2, y, xr - kKeyW - 2, rh - .5f), fill(withAlpha(kPink, .35f * l)));
  }
}
void singHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const double t = V{d, s}("thr", -50), a = lo(d, "thr", -70), b = hi(d, "thr", -20);
  const float span = z.height() - kSingTop - 16;
  o.push_back(handle("thr", z.width() - 10, gateY(z, t), SK_ColorWHITE, fmt("Gate %.0f dB", t), {"thr"},
                     [=](DeviceState& s, SkPoint, SkPoint q) { s.v["thr"] = clampd(std::round(t - q.y() / span * 60), a, b); }));
}
int singNote(const DeviceState&, SkSize z, SkPoint p) {
  if (p.y() < kSingTop || p.y() > z.height() - 10 || p.x() > z.width() - kLevelW) return -1;
  return gSingLo + std::clamp(kSingRows - 1 - (int)((p.y() - kSingTop) / singRow(z)), 0, kSingRows - 1);
}

// ================================================================================================= Mouth Kit: seven pads
void mouthPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { mouth::paint(c, z, a); }
void mouthHandles(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}
bool mouthTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const int i = mouth::hit(z, p);
  if (i < 0 || i == mouth::selected(s)) return false;
  mouth::select(s, i);
  keys = {"vsel"};
  return true;
}
void mouthMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { mouth::light(c, z, a); }
int mouthNote(const DeviceState&, SkSize z, SkPoint p) { const int i = mouth::hit(z, p); return i < 0 ? -1 : mouth::kNotes[i]; }

// ================================================================================================= Proxima Centauri: the cockpit
constexpr SkColor kLilac = 0xffc4b5ff, kIce = 0xff63ccff, kBay[3] = {0xffb58cff, 0xff5ff0d0, 0xffffb45e};
const char* const kModes[6] = {"Hover", "Pulse", "Tick", "Beam", "Warp", "Talk"};
struct Crystal { const char *id, *name; float x, y, w, h; };
const Crystal kCry[7] = {{"charge", "Charge", 218, 200, 18, 44}, {"half", "Half-life", 258, 190, 18, 42}, {"stab", "Stability", 382, 190, 18, 42}, {"focus", "Focus", 422, 200, 18, 44},
                         {"a1amt", "Mass", 140, 166, 16, 40}, {"a2amt", "Strike", 358, 228, 13, 26}, {"a3amt", "Feedback", 500, 166, 16, 40}};
struct Bay { const char *name, *across, *up; float x, y, r, lx, ly; int al; };
const Bay kBays[3] = {{"Bend", "lens", "folds", 66, 176, 29, 66, 217, 1}, {"Lattice", "lshape", "lsize", 320, 207, 21, 288, 227, 2}, {"Beam", "bsweep", "btime", 574, 176, 29, 574, 217, 1}};
struct Cock {  // the old layout, 640 x 300, placed in the picture; round things keep their shape
  float sx, sy, k;
  explicit Cock(SkSize z) : sx(z.width() / 640), sy(z.height() / 300 * 1.16f), k(z.height() / 300 * 1.12f) {}  // its lowest strip was the tray
  SkPoint at(float x, float y) const { return {x * sx, y * sy}; }
  SkPoint mode(int i) const { return at(27 + i * 38.f, 18); }
  SkPoint knob(int i) const { return at(586, i ? 82.f : 24.f); }
  SkPoint abduct() const { return at(522, 90); }
  SkPoint field() const { return at(320, 98); }
  float rx() const { return 84 * sx; }
  float ry() const { return 20 * sy; }
};
double norm(const V& v, const char* k) { const ParamDef* p = v.d.param(k); return p ? clampd(p->toNorm(v(k)), 0, 1) : 0; }
SkPoint emitter(const V& v, const Cock& G, int k) {
  const std::string x = "e" + std::to_string(k + 1) + "x", y = "e" + std::to_string(k + 1) + "y";
  const SkPoint f = G.field();
  if (on(v, "belly")) return {f.x() + (k - 1) * G.rx() * .13f, f.y() + G.ry() * .38f};
  return {f.x() + (float)v(x.c_str()) / 100 * G.rx() * .84f, f.y() - (float)v(y.c_str()) / 100 * G.ry() * .8f};
}
int ampOf(const V& v) { return std::clamp(std::atoi(v.text("asel", "1").c_str()) - 1, 0, 2); }
void drawCrystal(SkCanvas* c, SkPoint o, float w, float h, float v) {
  c->save();
  c->translate(o.x(), o.y());
  const float by = .07f * h, L = -.5f * w, M = -.06f * w, R = .5f * w, sl = -.6f * h, sm = -.54f * h, sr = -.64f * h, ax = .04f * w;
  c->drawOval(oval(0, 0, w * 1.1f, w * .5f), glow({0, 0}, w * 1.1f, withAlpha(kLilac, .1f + .4f * v), withAlpha(kLilac, .1f * v)));
  SkPathBuilder b;
  b.moveTo(L, 0).lineTo(M, by).lineTo(R, 0).lineTo(R, sr).lineTo(ax, -h).lineTo(L, sl).close();
  const SkPath body = b.detach();
  c->drawPath(body, fill(flatPage(0xf50d111e)));
  c->save();
  c->clipPath(body, true);
  const float yl = by - (h + by) * v;
  if (v > .001f) {
    SkPathBuilder f;
    f.moveTo(L, yl - by).lineTo(M, yl).lineTo(R, yl - by).lineTo(R, by).lineTo(L, by).close();
    c->drawPath(f.detach(), down(yl - by, by, 0x99c4b5ff, 0xffe4dcff));
    c->drawLine(L, yl - by, M, yl, stroke(white(.8f), .8f));
    c->drawLine(M, yl, R, yl - by, stroke(white(.8f), .8f));
  }
  SkPathBuilder s;
  s.moveTo(M, by).lineTo(R, 0).lineTo(R, sr).lineTo(ax, -h).lineTo(M, sm).close();
  c->drawPath(s.detach(), fill(withAlpha(wellGround(0xff00000a), 0.31f)));
  c->restore();
  c->drawPath(body, stroke(withAlpha(0xffbfc8ea, .5f), .8f));
  SkPathBuilder e;
  e.moveTo(M, by).lineTo(M, sm).lineTo(L, sl).moveTo(M, sm).lineTo(R, sr).moveTo(M, sm).lineTo(ax, -h);
  c->drawPath(e.detach(), stroke(withAlpha(0xffbfc8ea, .35f), .7f));
  c->restore();
}
void modeSign(SkCanvas* c, int i, SkPoint o, float s) {
  const SkPaint p = stroke(white(.9f), 1.2f), f = fill(white(.9f));
  const float x = o.x(), y = o.y();
  SkPathBuilder b;
  if (i == 0) b.moveTo(x - s, y).cubicTo(x - s * .4f, y - s * .6f, x + s * .4f, y + s * .6f, x + s, y);
  else if (i == 1) { c->drawLine(x - s * .4f, y, x + s * .4f, y, stroke(white(.95f), 3)); return; }
  else if (i == 2) { for (int j = 0; j < 3; ++j) c->drawCircle(x - s * .7f + j * s * .7f, y + (1 - j) * s * .3f, s * (.3f - j * .08f), f); return; }
  else if (i == 3) { c->drawLine(x - s * .85f, y + s * .6f, x + s * .45f, y - s * .35f, p); c->drawCircle(x + s * .65f, y - s * .5f, s * .2f, f); return; }
  else if (i == 4) b.moveTo(x - s, y + s * .6f).cubicTo(x + s * .2f, y + s * .6f, x + s * .7f, y + s * .1f, x + s * .8f, y - s * .8f);
  else {
    b.addArc(oval(x - s * 1.1f, y, s * .9f, s * .9f), -43, 86);
    b.addArc(oval(x + s * 1.1f, y, s * .9f, s * .9f), 137, 86);
  }
  c->drawPath(b.detach(), p);
}
void cockpitScene(SkCanvas* c, SkSize z, const Cock& G) {  // the cabin behind it all
  const float w = z.width(), h = z.height();
  c->drawRect(SkRect::MakeSize(z), down(0, h, wellGround(0xff02030a), wellGround(0xff0b0e18)));
  if (!ui::flatLook()) c->drawRect(SkRect::MakeSize(z), glow(G.at(320, 134), w * .5f, 0x474670c8, 0x1a233773));
  for (int i = 0; i < 5; ++i) {
    const SkRect r = oval(w / 2, h * .8f, w * (.22f + i * .166f), h * (.9f + i * .09f));
    c->drawArc(r.makeOffset(0, 1.4f), 180, 180, false, stroke(0x8c000000, 2.4f));
    c->drawArc(r, 180, 180, false, stroke(0x2e7891d7, 1));
  }
  for (int k = -7; k <= 7; ++k) {
    SkPathBuilder b;
    b.moveTo(w / 2 + k * w * .012f, -h * .3f).quadTo(w / 2 + k * w * .07f, h * .25f, w / 2 + k * w * .09f, h * .75f);
    c->drawPath(b.detach(), stroke(0x126e87cd, 1));
  }
  auto deck = [&](float edge, float mid, SkColor a, SkColor e) {
    SkPathBuilder b;
    const SkPoint l = G.at(0, edge), q = G.at(320, mid), r = G.at(640, edge);
    b.moveTo(l).cubicTo(w * .25f, q.y() + 2, w * .35f, q.y(), q.x(), q.y()).cubicTo(w * .65f, q.y(), w * .75f, q.y() + 2, r.x(), r.y()).lineTo(w, h).lineTo(0, h).close();
    c->drawPath(b.detach(), down(q.y(), q.y() + h * .5f, a, e));
  };
  // the flat look: two plain steps of grey, the crystals and lamps keep their colours
  deck(134, 112, ui::flatOr(&ui::Theme::panel, 0xff2a3552), ui::flatOr(&ui::Theme::panel, 0xff0a0d16));
  deck(148, 126, ui::flatOr(&ui::Theme::panel2, 0xff323f63), ui::flatOr(&ui::Theme::panel2, 0xff070912));
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, G.at(0, 134).y(), w, h));
  const SkPoint q = G.at(320, 166);
  for (int k = 1; k < 8; ++k) c->drawOval(oval(q.x(), q.y(), k * w * .075f, k * h * .1f), stroke(0x186e87cd, .8f));
  for (int k = 0; k < 14; ++k) {
    const float t = (float)kPi * k / 14;
    c->drawLine(q.x() - std::cos(t) * w, q.y() - std::sin(t) * h, q.x() + std::cos(t) * w, q.y() + std::sin(t) * h, stroke(0x106e87cd, .8f));
  }
  c->restore();
}
void drawKnob(SkCanvas* c, SkPoint o, float r, float n) {
  c->drawCircle(o, r + 3, fill(0x99000000));
  c->drawCircle(o, r, down(o.y() - r, o.y() + r, ui::flatOr(&ui::Theme::strip, 0xff2c3350), ui::flatOr(&ui::Theme::strip, 0xff10131f)));
  const SkRect ring = oval(o.x(), o.y(), r + 2, r + 2);
  c->drawArc(ring, 135, 270, false, stroke(white(.12f), 1.8f));
  c->drawArc(ring, 135, 270 * n, false, stroke(kLilac, 1.8f));
  const float t = (135 + 270 * n) * (float)kPi / 180;
  c->drawLine(o.x() + std::cos(t) * r * .3f, o.y() + std::sin(t) * r * .3f, o.x() + std::cos(t) * r * .85f, o.y() + std::sin(t) * r * .85f, stroke(SK_ColorWHITE, 1.3f));
}
void latticeSet(int i, int s, float& x, float& y) {
  if (s == 0) { x = ((i & 3) - 1.5f) * .42f; y = ((i >> 2) - 1) * .5f; }
  else if (s == 1) { const int row = i >> 2; x = ((i & 3) - 1.5f + (row & 1 ? .25f : -.25f)) * .42f; y = (row - 1) * .42f; }
  else if (s == 2) { const float r = std::sqrt((i + .6f) / 12) * .82f, a = i * 2.39996f; x = r * std::cos(a); y = r * std::sin(a); }
  else { const float a = i / 12.f * 2 * (float)kPi - (float)kPi / 2; x = .74f * std::cos(a); y = .74f * std::sin(a); }
}
void bayPicture(SkCanvas* c, const V& v, int k, SkPoint o, float r) {
  c->save();
  SkPathBuilder clip;
  clip.addCircle(o.x(), o.y(), r - 2);
  c->clipPath(clip.detach(), true);
  if (k == 0) {  // a wave seen through the lens
    const float m = (float)v("a1amt") / 100, l = ((float)v("lens", 50) / 50 - 1) * .6f, lx = o.x() + l * r * .86f, hw = r * (.1f + .14f * m), hh = r * .62f;
    const int folds = (int)std::lround(v("folds"));
    SkPathBuilder b;
    b.moveTo(lx, o.y() - hh).quadTo(lx + hw * 2, o.y(), lx, o.y() + hh).quadTo(lx - hw * 2, o.y(), lx, o.y() - hh);
    const SkPath lens = b.detach();
    c->drawPath(lens, fill(0x1a96c8ff));
    c->drawPath(lens, stroke(0x99aad7ff, .8f));
    SkPathBuilder w;
    for (int i = 0; i <= 60; ++i) {
      const float u = i / 30.f - 1, d = u - l, pull = m * std::exp(-d * d * 9);
      const float y = std::sin((u + pull * .5f) * (float)kPi * (1 + folds * .6f)) * (.12f + .35f * m) * r * (m > 0 || folds ? 1 : 0) + r * .25f;
      i ? w.lineTo(o.x() + u * r, o.y() + y) : w.moveTo(o.x() + u * r, o.y() + y);
    }
    c->drawPath(w.detach(), stroke(withAlpha(kBay[0], .8f), 1.2f));
  } else if (k == 1) {
    const float sh = (float)v("lshape") / 100 * 3, f = sh - std::min(2, (int)sh), zf = .6f + .4f * std::min(1.f, (float)std::log2(v("lsize", 1) * 4) / 5 + .3f);
    const int s = std::min(2, (int)sh);
    SkPoint q[12];
    for (int i = 0; i < 12; ++i) {
      float x, y, x2, y2;
      latticeSet(i, s, x, y);
      latticeSet(i, s + 1, x2, y2);
      q[i] = {o.x() + (x + (x2 - x) * f) * zf * r * .9f, o.y() + (y + (y2 - y) * f) * zf * r * .9f};
    }
    const SkPaint p = stroke(0x595ff0d0, .8f);
    for (int i = 0; i < 12; ++i) { if ((i & 3) < 3) c->drawLine(q[i], q[i + 1], p); if (i < 8) c->drawLine(q[i], q[i + 4], p); }
    for (auto& d : q) c->drawCircle(d, 1.4f, fill(0xcc96fae1));
  } else {  // how far and how long the beam sweeps
    const float x = o.x(), y = o.y() + r * .6f, th = (float)v("bsweep", 2) / 5 * 72, L = r * 1.35f, tl = (float)(std::log(v("btime", 80) / 5) / std::log(400));
    const SkRect big = oval(x, y, L, L), arc = oval(x, y, r * (.35f + .55f * tl), r * (.35f + .55f * tl));
    c->drawArc(big, -90 + std::min(0.f, th), std::fabs(th), true, fill(0x21ffb45e));
    c->drawLine(x, y, x, y - L, stroke(0x66c8d2eb, .8f, true, 1.5f, 2.5f));
    c->drawLine(x, y, x + std::sin(th * (float)kPi / 180) * L, y - std::cos(th * (float)kPi / 180) * L, stroke(0xccffb45e, 1));
    c->drawArc(arc, -90 + std::min(0.f, th), std::fabs(th), false, stroke(0x80ffb45e, 1));
    c->drawCircle(x, y, 2, fill(kBay[2]));
  }
  c->restore();
}
void cockpitPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Cock G(z);
  cockpitScene(c, z, G);
  const int amp = ampOf(v);
  const bool all = v.text("config", "Delta") == "Delta", abd = on(v, "abd");
  // the modes
  const std::string mode = v.text("mode", "Pulse");
  const float mr = 11 * G.k;
  for (int i = 0; i < 6; ++i) {
    const SkPoint o = G.mode(i);
    const bool lit = mode == kModes[i];
    c->drawCircle(o.x(), o.y() + 1.2f, mr + 1.2f, fill(0x99000000));
    c->drawCircle(o, mr, down(o.y() - mr, o.y() + mr, lit ? 0xff4aa6dc : ui::flatOr(&ui::Theme::strip, 0xff2b3450), lit ? 0xff153f66 : ui::flatOr(&ui::Theme::strip, 0xff10131f)));
    c->drawCircle(o, mr, stroke(lit ? 0xffc8ecff : 0x40a0b4e6, lit ? 1.4f : .8f));
    modeSign(c, i, o, mr * .5f);
    text(c, a, kModes[i], o.x(), o.y() + mr + 10, lit ? kInk : flatPage(0xffaab0c4), 8, 1);
  }
  // the reactor's pulse train: how many, how long
  const SkPoint t0 = G.at(14, 62), t1 = G.at(230, 84);
  const SkRect strip = SkRect::MakeLTRB(t0.x(), t0.y(), t1.x(), t1.y());
  const float sr = flatCorner(strip.height() / 2);
  c->drawRoundRect(strip, sr, sr, fill(withAlpha(wellGround(0xff060a14), .85f)));
  c->drawRoundRect(strip, sr, sr, stroke(0x8c78c8f0, 1));
  const int ticks = (int)clampd(std::lround(v("ticks", 1)), 1, 32);
  const float half = (float)clampd(v("half", 100) / 100, .02, 1), stab = (float)v("stab", 100) / 100;
  for (int i = 0; i < ticks; ++i) {
    const float l = std::pow(half, (float)i * 3 / ticks), u = (i + .5f) / ticks + (1 - stab) * .3f / ticks * std::sin(i * 7.3f), x = strip.left() + 8 + u * (strip.width() - 16);
    const float e = strip.height() * .36f * std::max(.12f, l);
    c->drawLine(x, strip.centerY() - e, x, strip.centerY() + e, stroke(withAlpha(kIce, .35f + .6f * l), ticks > 16 ? 1.4f : 2.2f));
  }
  // the field with the three emitters, the routes from the bays, the dome under it
  const SkPoint f = G.field(), dome = G.at(320, 158), focus = G.at(320, 44);
  const float dr = 34 * G.k;
  c->drawOval(oval(f.x(), G.at(0, 70).y(), G.rx() * .74f, 4), stroke(0x595ab4e6, .8f));
  c->drawOval(oval(f.x(), f.y(), G.rx(), G.ry()), glow(f, G.rx(), 0x4d63ccff, 0x1a63ccff));
  c->drawOval(oval(f.x(), f.y(), G.rx(), G.ry()), stroke(0xb396d7ff, 1.2f));
  c->drawOval(oval(f.x(), f.y(), G.rx() * .55f, G.ry() * .55f), stroke(0x4096d7ff, .8f));
  const char* const lev[3] = {"a1", "a2", "a3"};
  for (int k = 0; k < 3; ++k) {
    const SkPoint e = emitter(v, G, k), b = G.at(kBays[k].x, kBays[k].y);
    const SkPoint via = k == 1 ? SkPoint{b.x(), dome.y()} : G.at(kCry[k ? 6 : 4].x, kCry[k ? 6 : 4].y - 20);
    SkPathBuilder r;
    r.moveTo(b.x(), b.y() - kBays[k].r * G.k * .5f).lineTo(via).lineTo(e).lineTo(focus);
    c->drawPath(r.detach(), stroke(withAlpha(kBay[k], (all || k == amp) && v(lev[k], -90) > -89.95 ? .4f : .1f), .9f));
  }
  c->drawOval(oval(dome.x(), dome.y() + dr * .06f, dr * 1.24f, dr * .27f), down(dome.y() - dr * .2f, dome.y() + dr * .4f, 0xff5a6a92, flatPage(0xff121626)));
  SkPathBuilder d;
  d.arcTo(oval(dome.x(), dome.y(), dr, dr), 180, 180, true).arcTo(oval(dome.x(), dome.y(), dr, dr * .2f), 0, 180, false).close();
  const SkPath shell = d.detach();
  const float heat = (float)norm(v, "e115");
  c->drawPath(shell, down(dome.y() - dr, dome.y() + dr * .2f, 0x66487cd8, 0xb3142040));
  c->drawPath(shell, glow({dome.x(), dome.y() - dr * .3f}, dr, withAlpha(0xffff9f5a, .1f + .55f * heat), withAlpha(0xffff7a3a, .15f * heat)));
  c->drawPath(shell, stroke(0xcc78a0f0, 1));
  const float cw = 5.5f * G.k;  // the wedge of Element 115
  SkPathBuilder wedge;
  wedge.moveTo(dome.x() - cw, dome.y() - dr - 3).lineTo(dome.x() + cw, dome.y() - dr - 3).lineTo(dome.x(), dome.y() - dr + cw * 2).close();
  c->drawPath(wedge.detach(), down(dome.y() - dr - 3, dome.y() - dr + 10, 0xffffc890, 0xffc2632a));
  for (int k = 0; k < 3; ++k) {
    const SkPoint e = emitter(v, G, k);
    c->drawOval(oval(e.x(), e.y() + 4, 6, 2), stroke(white(.35f), .8f));
    c->drawCircle(e, 3.6f, fill(withAlpha(kBay[k], all || k == amp ? 1 : .45f)));
    c->drawCircle(e.x() - 1, e.y() - 1.2f, 1.1f, fill(white(.8f)));
  }
  for (int k = 0; k < 3; ++k) {
    const Bay& b = kBays[k];
    const SkPoint o = G.at(b.x, b.y), l = G.at(b.lx, b.ly);
    const float r = b.r * G.k;
    c->drawCircle(o, r + 3, fill(0x8c000000));
    c->drawCircle(o, r, fill(withAlpha(wellGround(0xff05070e), 0.95f)));
    bayPicture(c, v, k, o, r);
    c->drawCircle(o, r, stroke(k == amp ? withAlpha(kBay[k], .9f) : 0xff3c4870, k == amp ? 1.6f : 2.2f));
    text(c, a, b.name, l.x(), l.y() + 3, withAlpha(kBay[k], k == amp ? 1 : .7f), 9, b.al, k == amp);
  }
  for (int i = 0; i < 7; ++i) {
    const Crystal& q = kCry[i];
    const SkPoint o = G.at(q.x, q.y);
    drawCrystal(c, o, q.w * G.k, q.h * G.k, (float)norm(v, q.id));
    if (i == 5) text(c, a, q.name, o.x() + 9, o.y() - 2, flatPage(0xffc8cee2), 8);
    else text(c, a, q.name, o.x(), o.y() + 11, flatPage(0xffc8cee2), 8, 1);
  }
  for (int i = 0; i < 2; ++i) {
    const SkPoint o = G.knob(i);
    drawKnob(c, o, 8.5f, (float)norm(v, i ? "e115" : "level"));
    text(c, a, i ? "Element 115" : "Level", o.x(), o.y() + 21, flatPage(0xffc8cee2), 8, 1);
  }
  // the pull into the ship: held down
  const SkPoint u = G.abduct();
  if (abd) {
    SkPathBuilder b;
    b.moveTo(u.x() - 4, 4).lineTo(u.x() + 4, 4).lineTo(u.x() + 18, u.y()).lineTo(u.x() - 18, u.y()).close();
    c->drawPath(b.detach(), down(0, u.y(), 0x9963ccff, 0x1163ccff));
  }
  c->drawOval(oval(u.x(), 4, 11, 3), fill(0xff5a86a8));
  for (float s : {-1.f, 1.f}) c->drawLine(u.x() + s * 5, 8, u.x() + s * 16, u.y() - 14, stroke(0x4063ccff, .8f, true));
  const float ar = 11 * G.k;
  c->drawCircle(u, ar, down(u.y() - ar, u.y() + ar, abd ? 0xff4aa6dc : ui::flatOr(&ui::Theme::strip, 0xff2b3450), abd ? 0xff153f66 : ui::flatOr(&ui::Theme::strip, 0xff10131f)));
  c->drawCircle(u, ar, stroke(abd ? 0xffc8ecff : 0x59a0b4e6, 1));
  c->drawLine(u.x(), u.y() + 2, u.x(), u.y() - 4, stroke(0xffbfe6ff, 1.2f));
  c->drawLine(u.x() - 2.5f, u.y() - 2, u.x(), u.y() - 4.5f, stroke(0xffbfe6ff, 1.2f));
  c->drawLine(u.x() + 2.5f, u.y() - 2, u.x(), u.y() - 4.5f, stroke(0xffbfe6ff, 1.2f));
  c->drawOval(oval(u.x(), u.y() + 4, 4, 1.4f), stroke(0xffbfe6ff, 1));
  text(c, a, "Abduct", u.x(), u.y() + ar + 10, flatPage(0xffc8cee2), 8, 1);
  text(c, a, "click the dome to hear it", dome.x(), z.height() - 3, white(.3f), 7.5f, 1);
}
// up / down (and a little left / right) turns a dial through its whole range in 150 points of the old layout
std::function<void(DeviceState&, SkPoint, SkPoint)> turn(const DeviceDef& d, const V& v, std::vector<std::pair<std::string, int>> ks, float k) {  // 0 both ways, 1 across, 2 up
  struct One { const ParamDef* p; double n; int way; };
  std::vector<One> os;
  for (auto& [id, way] : ks) if (const ParamDef* p = d.param(id)) os.push_back({p, p->toNorm(v(id.c_str())), way});
  return [os, per = 150 * k](DeviceState& s, SkPoint, SkPoint q) {
    for (auto& o : os) s.v[o.p->k] = o.p->fromNorm(clampd(o.n + (o.way == 1 ? q.x() : o.way == 2 ? -q.y() : -q.y() + q.x() * .3f) / per, 0, 1));
  };
}
void cockpitMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the reactor, the three emitters and one cycle of the wave
  V v{a.d, a.s};
  const Cock G(z);
  const Heard& H = *a.heard;
  const float loud = (float)clampd(H.report.empty() ? H.env(.005, .3, .7, .3) : H.rep(10), 0, 1);
  const SkPoint f = G.field(), dome = G.at(320, 158), focus = G.at(320, 44);
  const float dr = 34 * G.k;
  c->drawOval(oval(dome.x(), dome.y() - dr * .3f, dr * 1.1f, dr * .9f), glow({dome.x(), dome.y() - dr * .3f}, dr * 1.1f, withAlpha(0xffffc890, .7f * loud), withAlpha(0xffff7a3a, .25f * loud)));
  c->drawOval(oval(f.x(), f.y(), G.rx(), G.ry()), stroke(withAlpha(0xffc8ecff, loud), 1.6f));
  for (int k = 0; k < 3; ++k) {
    const float g = (float)clampd(H.rep(5 + k, -1), 0, 1);
    if (g < .01f) continue;
    const SkPoint e = emitter(v, G, k), b = G.at(kBays[k].x, kBays[k].y);
    c->drawLine(e, focus, stroke(withAlpha(kBay[k], .8f * g), 1.4f));
    spot(c, e.x(), e.y(), 3.6f, kBay[k], g);
    c->drawCircle(b, kBays[k].r * G.k, stroke(withAlpha(kBay[k], g), 2.4f));
  }
  if (const auto* n = H.last()) {  // the pulse that plays now
    const SkPoint t0 = G.at(14, 62), t1 = G.at(230, 84);
    const double len = std::max(.02, v("len", 200) / 1000), u = H.age(*n) / len;
    if (u >= 0 && u < 1) playline(c, t0.x() + 8 + (float)u * (t1.x() - t0.x() - 16), t0.y() + 2, t1.y() - 2, .8f);
  }
  if (H.report.size() < 61 || loud < .01f) return;
  SkPathBuilder w;
  const float ww = G.rx() * .9f;
  for (int i = 0; i < 48; ++i) {
    const SkPoint q{f.x() - ww + 2 * ww * i / 47, f.y() - H.report[13 + i] * G.ry() * .9f};
    i ? w.lineTo(q) : w.moveTo(q);
  }
  c->drawPath(w.detach(), stroke(withAlpha(flatPage(0xffeaf6ff), .35f + .6f * loud), 1.4f));
}
void cockpitHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Cock G(z);
  auto say = [&](const char* k) { const ParamDef* p = d.param(k); return p ? p->label + " " + p->format(v(k)) : std::string(k); };
  for (int k = 0; k < 3; ++k) {
    const SkPoint e = emitter(v, G, k);
    const std::string x = "e" + std::to_string(k + 1) + "x", y = "e" + std::to_string(k + 1) + "y";
    o.push_back(handle("em" + std::to_string(k), e.x(), e.y(), kBay[k], fmt("Emitter %d  %.0f, %.0f", k + 1, v(x.c_str()), v(y.c_str())), {x, y, "c:belly"}, [G, x, y](DeviceState& s, SkPoint p, SkPoint) {
      s.s["belly"] = "0";  // it leaves its place under the ship
      s.v[x] = clampd(std::round((p.x() - G.field().x()) / (G.rx() * .84f) * 100), -100, 100);
      s.v[y] = clampd(std::round((G.field().y() - p.y()) / (G.ry() * .8f) * 100), -100, 100);
    }));
    o.back().look = PicHandle::Bright;
    o.back().reach = 8;
  }
  auto spot = [&](const char* id, SkRect box, std::string tag, std::vector<std::string> keys, std::function<void(DeviceState&, SkPoint, SkPoint)> set) {
    o.push_back(handle(id, box.centerX(), box.top() + 4, kIce, std::move(tag), std::move(keys), std::move(set)));
    o.back().look = PicHandle::Box;
    o.back().box = box;
  };
  for (auto& q : kCry) {
    const SkPoint b = G.at(q.x, q.y);
    spot(q.id, SkRect::MakeLTRB(b.x() - q.w * G.k / 2 - 3, b.y() - q.h * G.k - 2, b.x() + q.w * G.k / 2 + 3, b.y() + 3), say(q.id), {q.id}, turn(d, v, {{q.id, 0}}, G.k));
  }
  for (int i = 0; i < 2; ++i) {
    const char* id = i ? "e115" : "level";
    const SkPoint b = G.knob(i);
    spot(id, oval(b.x(), b.y(), 11, 11), say(id), {id}, turn(d, v, {{id, 0}}, G.k));
  }
  for (auto& b : kBays) {
    const SkPoint q = G.at(b.x, b.y);
    const float r = b.r * G.k * .9f;
    spot(b.name, oval(q.x(), q.y(), r, r), say(b.across) + "  " + say(b.up), {b.across, b.up}, turn(d, v, {{b.across, 1}, {b.up, 2}}, G.k));
  }
}
bool cockpitPress(const DeviceDef&, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {  // Abduct pulls while it is held; with Hold a click turns it on and off
  const SkPoint u = Cock(z).abduct();
  if (SkPoint::Distance(u, p) > 15) return false;
  auto it = s.s.find("abhold");
  const bool stays = it != s.s.end() && it->second == "1", was = s.s.count("abd") && s.s.at("abd") == "1";
  held = handle("abd", u.x(), u.y(), kIce, "", {"c:abd"}, [stays, was](DeviceState& s, SkPoint down, SkPoint) {
    if (stays) { if (down.x() > 0) s.s["abd"] = was ? "0" : "1"; } else s.s["abd"] = down.x() > 0 ? "1" : "0";
  });
  held.button = true;
  return true;
}
bool cockpitTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Cock G(z);
  for (int i = 0; i < 6; ++i)
    if (std::fabs(p.x() - G.mode(i).x()) < 14 && std::fabs(p.y() - G.mode(i).y() - 4) < 16) { s.s["mode"] = kModes[i]; keys = {"c:mode"}; return true; }
  for (int k = 0; k < 3; ++k) {
    const SkPoint l = G.at(kBays[k].lx, kBays[k].ly);
    if (std::fabs(p.x() - l.x() + (kBays[k].al == 2 ? 15 : 0)) < 20 && std::fabs(p.y() - l.y()) < 8) { s.s["asel"] = std::to_string(k + 1); keys = {"c:asel"}; return true; }
  }
  return false;
}
int cockpitNote(const DeviceState&, SkSize z, SkPoint p) { const Cock G(z); return SkPoint::Distance(p, G.at(320, 158)) < 40 * G.k ? 36 : -1; }
bool cockpitTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {  // back to where they start
  std::vector<PicHandle> hs;
  cockpitHandles(d, s, z, {}, hs);
  const int i = handleAt(hs, p);
  if (i < 0) return false;
  for (auto& k : hs[i].keys) if (const ParamDef* q = d.param(k)) { s.v[k] = q->def; keys.push_back(k); }
  return true;
}
}  // namespace

void setPicModel(std::function<std::string(const std::string&)> name) { gModelName = std::move(name); }
void setPicKey(int root, const std::string& scale) { gKeyRoot = root; gKeyScale = scale; }
int picKeyRoot() { return gKeyRoot; }
const std::string& picKeyScale() { return gKeyScale; }

void addPics5(std::map<std::string, InstPic>& o) {
  auto put = [&](const char* t, float w, auto* paint, auto* handles, int pitch) -> InstPic& {
    InstPic& p = o[t];
    p.width = w;
    p.paint = paint;
    p.handles = handles;
    p.hear = true;
    p.hearPitch = pitch;
    return p;
  };
  auto go = [](InstPic& p, auto* move, auto* tail) -> InstPic& { p.move = move; p.tail = tail; return p; };
  go(put("quasar", 440, quasarPaint, quasarHandles, 48), quasarMove, ringTail);
  InstPic& cx = put("cortex", 330, cortexPaint, cortexHandles, 60);
  cx.press = cortexPress;
  cx.tap = cortexTap;
  cx.move = cortexMove;
  InstPic& sg = put("vxsyn", 360, singPaint, singHandles, 60);
  sg.pitchAt = singNote;
  sg.move = singMove;
  InstPic& mk = put("vxkit", 320, mouthPaint, mouthHandles, 36);
  mk.tap = mouthTap;
  mk.pitchAt = mouthNote;
  mk.move = mouthMove;
  InstPic& ac = put("acen", 520, cockpitPaint, cockpitHandles, 36);
  ac.press = cockpitPress;
  ac.tap = cockpitTap;
  ac.twice = cockpitTwice;
  ac.pitchAt = cockpitNote;
  go(ac, cockpitMove, ringTail);
}

}  // namespace fn::dev
