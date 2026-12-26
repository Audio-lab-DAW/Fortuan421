// Fortuan Native: the picture of the two-part synth (type "meldo"; see inst_pics.h). Two waters, A on the left and B on the right,
// each with the wave its engine really makes (the engine's own code draws it). Melt lets them run into each other. A drag inside a
// half moves its two dials, across and up; the die in its corner rolls that half and leaves the other alone.
#include <random>

#include "devices/inst_pics_kit.h"
#include "../engine/core/macro_osc.h"
#include "../engine/core/voice_filt.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr SkColor kGroundTop = 0xff14161d, kBlue = 0xff63c5e6, kClay = 0xfff08a50;  // colour: the two waters, the same picture in every theme (the ground goes through wellGround)
using Osc = al::MacroOsc;

struct Waters {
  float w, h, base;
  explicit Waters(SkSize z) : w(z.width()), h(z.height()), base(z.height() - 26) {}
  float r() const { return std::min(base * .36f, w * .2f); }
  float cy() const { return base * .5f + 2; }
  float cx(int half, double melt) const {  // the nearer Melt is to the middle, the more they are one
    const float apart = w * (.115f + .125f * (float)std::fabs(melt * 2 - 1));
    return w / 2 + (half ? apart : -apart);
  }
  float size(int half, double melt) const { return r() * (.62f + .5f * (float)std::sqrt(half ? melt : 1 - melt)); }
  float t0() const { return 26; }
  float t1() const { return w - 26; }
  SkRect die(int half) const { return SkRect::MakeXYWH(half ? w - 28 : 10, base - 22, 16, 16); }
  SkRect name(int half) const { return SkRect::MakeXYWH(half ? w / 2 + 4 : 8, 4, w / 2 - (half ? 34 : 12), 16); }
};
SkColor colourOf(int half) { return half ? kClay : kBlue; }
std::string key(int half, const char* k) { return std::string(half ? "b" : "a") + k; }
int engineOf(const V& v, int half) { return Osc::byKey(v.text(key(half, "eng").c_str(), half ? "bend" : "shape")); }

// two and a half turns of what the engine makes, at a low note, standing still
std::vector<float> madeBy(int engine, double x, double y) {
  const std::string id = fmt("meldo|%d|%.0f|%.0f", engine, x * 200, y * 200);
  return memo<std::vector<float>>(id, [&] {
    constexpr int kTurn = 192, kAll = kTurn * 5 / 2;
    auto o = std::make_unique<Osc>();
    o->start(96000, 7);
    Osc::In in;
    in.engine = engine; in.x = (float)x; in.y = (float)y; in.hz = 96000. / kTurn; in.note = 71.2; in.mask = 0xFFF;
    float b[64];
    for (int i = 0; i < (engine == Osc::Skin ? 1 : 24); ++i) o->render(in, b, 64);
    std::vector<float> out;
    while ((int)out.size() < kAll) { o->render(in, b, 64); for (int k = 0; k < 64; k += 2) { out.push_back((b[k] + b[k + 1]) / 2); out.push_back(out.back()); } }
    out.resize(kAll);
    float top = .05f;
    for (float q : out) top = std::max(top, std::fabs(q));
    for (float& q : out) q /= top;
    return out;
  });
}
}  // namespace
std::vector<float> soundWave(const std::string& sound, double x, double y) { return madeBy(Osc::byKey(sound), x, y); }
namespace {
void waveIn(SkCanvas* c, const V& v, int half, double x, double y, SkPoint at, float r, float alpha) {
  const std::vector<float> d = madeBy(engineOf(v, half), x, y);
  SkPathBuilder b;
  const int n = (int)d.size();
  for (int i = 0; i < n; i += 2) {
    const float u = (float)i / (n - 1) * 2 - 1, edge = std::sqrt(std::max(0.f, 1 - u * u)), px = at.x() + u * r * .92f, py = at.y() - d[(size_t)i] * r * .62f * std::min(1.f, edge * 1.5f);
    if (i) b.lineTo(px, py); else b.moveTo(px, py);
  }
  glowLine(c, b.detach(), withAlpha(ui::mix(colourOf(half), SK_ColorWHITE, .45f), alpha), 1.5f);
}
}  // namespace
// one outline round both: the neck between them opens as they come together
SkPath poolOutline(float x0, float r0, float x1, float r1, float y) {
  SkPathBuilder p;
  constexpr int kN = 120;
  const float mid = (x0 + x1) / 2, reach = r0 + r1 + 30;
  for (int i = 0; i <= kN; ++i) {
    const double t = 6.283185307 * i / kN;
    double lo = 0, hi = reach + std::fabs(x1 - x0);                    // from the middle outwards: where the two fields together fall under one
    const float cs = (float)std::cos(t), sn = (float)std::sin(t);
    auto field = [&](double q) { const float X = mid + cs * (float)q, Y = sn * (float)q; const float a = (X - x0) * (X - x0) + Y * Y, b = (X - x1) * (X - x1) + Y * Y; return r0 * r0 / std::max(1.f, a) + r1 * r1 / std::max(1.f, b); };
    const double step = hi / 40;
    for (int k = 0; k < 40; ++k) { const double q = hi - step * k; if (field(q) >= 1.25) { lo = q; hi = q + step; break; } if (k == 39) hi = lo; }
    for (int k = 0; k < 6; ++k) { const double q = (lo + hi) / 2; if (field(q) >= 1.25) lo = q; else hi = q; }
    const float X = mid + cs * (float)lo, Y = y + sn * (float)lo;
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  p.close();
  return p.detach();
}
namespace {
SkPath water(const Waters& G, double melt) { return poolOutline(G.cx(0, melt), G.size(0, melt), G.cx(1, melt), G.size(1, melt), G.cy()); }
struct Now { double melt, x[2], y[2], into; float loud; };
Now setBy(const V& v) { return {v("melt", 50) / 100, {v("ax", 60) / 100, v("bx", 25) / 100}, {v("ay", 30) / 100, v("by", 12) / 100}, v("into") / 100, .6f}; }

void draw(SkCanvas* c, SkSize z, const PicArgs& a, const Now& n) {
  V v{a.d, a.s};
  const Waters G(z);
  const float x0 = G.cx(0, n.melt), x1 = G.cx(1, n.melt);
  const SkPath w = water(G, n.melt);
  SkPoint q[2] = {{x0, 0}, {x1, 0}};
  SkColor cs[2] = {withAlpha(kBlue, .16f + .22f * n.loud), withAlpha(kClay, .16f + .22f * n.loud)}, ce[2] = {kBlue, kClay};
  SkPaint body = fill(SK_ColorWHITE), rim = stroke(SK_ColorWHITE, 1.4f);
  if (ui::flatLook()) {  // no run of colour: each side in its own
    for (int h = 0; h < 2; ++h) {
      c->save();
      c->clipRect(h ? SkRect::MakeLTRB(z.width() / 2, 0, z.width(), z.height()) : SkRect::MakeLTRB(0, 0, z.width() / 2, z.height()));
      c->drawPath(w, fill(cs[h]));
      c->drawPath(w, stroke(ce[h], 1.4f));
      c->restore();
    }
  } else {
    body.setShader(SkGradientShader::MakeLinear(q, cs, nullptr, 2, SkTileMode::kClamp));
    rim.setShader(SkGradientShader::MakeLinear(q, ce, nullptr, 2, SkTileMode::kClamp));
    c->drawPath(w, body);
    c->drawPath(w, rim);
  }
  for (int h = 0; h < 2; ++h) waveIn(c, v, h, n.x[h], n.y[h], {h ? x1 : x0, G.cy()}, G.size(h, n.melt), .3f + .7f * (float)std::sqrt(h ? n.melt : 1 - n.melt));
  if (n.into > .01) {  // what A does to B: drops that go over
    const int k = 1 + (int)(n.into * 6);
    for (int i = 0; i < k; ++i) { const float u = (i + .5f) / k; c->drawCircle(x0 + (x1 - x0) * u, G.cy() + G.r() * .95f + 6 - 14 * u * (1 - u) * 4 * .4f, 1.6f + 1.6f * (float)n.into, fill(withAlpha(ui::mix(kBlue, kClay, u), .9f))); }
  }
}
void die(SkCanvas* c, const SkRect& r) {
  c->drawRoundRect(r, 3, 3, stroke(white(.5f), 1));
  for (const SkPoint& p : {SkPoint{.28f, .28f}, SkPoint{.5f, .5f}, SkPoint{.72f, .72f}, SkPoint{.72f, .28f}, SkPoint{.28f, .72f}}) c->drawCircle(r.left() + p.x() * r.width(), r.top() + p.y() * r.height(), 1.2f, fill(white(.7f)));
}
void meldPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Waters G(z);
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kGroundTop)));
  if (!a.under) draw(c, z, a, setBy(v));
  if (a.thumb) return;
  for (int h = 0; h < 2; ++h) {
    const Osc::Item& e = Osc::item(engineOf(v, h));
    const float x = h ? z.width() - 32 : 10;
    text(c, a, std::string(h ? "B \xC2\xB7 " : "A \xC2\xB7 ") + e.name + " \xE2\x96\xBE", x, 15, colourOf(h), 10.5f, h ? 2 : 0, true);
    die(c, G.die(h));
  }
  // the line of Melt
  const float y = G.base + 12, x = G.t0() + (G.t1() - G.t0()) * (float)v("melt", 50) / 100;
  hline(c, G.base, 0, z.width(), stroke(white(.1f), 1));
  text(c, a, "A", 12, y + 4, kBlue, 10, 1, true);
  text(c, a, "B", z.width() - 12, y + 4, kClay, 10, 1, true);
  hline(c, y, G.t0(), G.t1(), stroke(white(.22f), 1.5f));
  hline(c, y, G.t0(), x, stroke(kBlue, 1.5f));
  hline(c, y, x, G.t1(), stroke(kClay, 1.5f));
}
void meldMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // where the newest note stands now, with everything that moves it
  const Heard& H = *a.heard;
  V v{a.d, a.s};
  Now n = setBy(v);
  if (H.report.size() >= 14) {
    n.loud = (float)clampd(std::sqrt(H.rep(0)), 0, 1);
    n.melt = clampd(H.rep(1), 0, 1);
    for (int h = 0; h < 2; ++h) { n.x[h] = clampd(H.rep((size_t)(2 + h * 2)), 0, 1); n.y[h] = clampd(H.rep((size_t)(3 + h * 2)), 0, 1); }
    n.into = clampd(H.rep(13), 0, 1);
  }
  draw(c, z, a, n);
}
void meldHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Waters G(z);
  const double melt = v("melt", 50), into = v("into");
  const float per = 100 / (G.t1() - G.t0());
  o.push_back(handle("melt", G.t0() + (float)melt / per, G.base + 12, SK_ColorWHITE, "Melt " + pct(melt), {"melt"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["melt"] = clampd(std::round(melt + q.x() * per), 0, 100); }));
  for (int h = 0; h < 2; ++h) {
    const Osc::Item& e = Osc::item(engineOf(v, h));
    const std::string kx = key(h, "x"), ky = key(h, "y");
    const double x = v(kx.c_str(), h ? 25 : 60), y = v(ky.c_str(), h ? 12 : 30);
    const float r = G.r() * .8f, cx = G.cx(h, melt / 100), cy = G.cy();
    o.push_back(handle(key(h, "xy"), cx + (float)(x / 50 - 1) * r, cy - (float)(y / 50 - 1) * r, colourOf(h), std::string(e.x) + " " + pct(x) + ", " + e.y + " " + pct(y), {kx, ky}, [=](DeviceState& s, SkPoint, SkPoint q) {
      s.v[kx] = clampd(std::round(x + q.x() / r * 50), 0, 100);
      s.v[ky] = clampd(std::round(y - q.y() / r * 50), 0, 100);
    }));
  }
  o.push_back(handle("into", z.width() / 2 + (float)(into - 100) * .9f, G.base - 9, kClay, "A into B " + pct(into), {"into"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["into"] = clampd(std::round(into + q.x() / .9), 0, 100); }));
}
// a die rolls one half: another sound, its dials and its filter; the other half, its level and pitch stay
bool meldTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Waters G(z);
  for (int h = 0; h < 2; ++h) {
    if (G.name(h).contains(p.x(), p.y())) { keys = {"menu:" + key(h, "eng")}; return true; }
    if (!G.die(h).makeOutset(4, 4).contains(p.x(), p.y())) continue;
    static std::mt19937 dice{std::random_device{}()};
    auto any = [&](double a, double b) { return a + (b - a) * (double)(dice() % 1001) / 1000; };
    const int was = engineOf(V{d, s}, h);
    int e = was;
    while (e == was) e = (int)(dice() % Osc::kEngines);
    s.s[key(h, "eng")] = Osc::key(e);
    static const char* const kFilters[] = {"clean", "clean", "soft", "crunch", "switched", "inkey", "phaser", "comb", "vowel"};
    s.s[key(h, "ft")] = kFilters[dice() % 9];
    s.v[key(h, "x")] = std::round(any(0, 100));
    s.v[key(h, "y")] = std::round(any(0, 100));
    s.v[key(h, "cut")] = std::round(300 * std::pow(40., any(0, 1)));
    s.v[key(h, "res")] = std::round(any(5, 60));
    s.v[key(h, "m")] = std::round(any(0, 60));
    s.preset.clear();
    for (const char* k : {"eng", "ft", "x", "y", "cut", "res", "m"}) keys.push_back(key(h, k));
    return true;
  }
  return false;
}
double meldTail(const DeviceDef& d, const DeviceState& s) { V v{d, s}; return std::min(12., std::max(v("arel", .3), v("brel", .3)) * 1.2); }
}  // namespace

void addPicsMeldo(std::map<std::string, InstPic>& o) {
  InstPic& p = o["meldo"];
  p.width = 360;
  p.paint = meldPaint;
  p.handles = meldHandles;
  p.tap = meldTap;
  p.move = meldMove;
  p.tail = meldTail;
}

}  // namespace fn::dev
