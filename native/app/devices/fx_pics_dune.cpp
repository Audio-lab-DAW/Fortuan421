// Fortuan Native: Dune's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp).
// Nine ridges of sand, one behind the other: each is the sound that is laid at one moment, its lows at the left and its highs at the
// right, the newest in front. A new ridge comes 14 times a second while sound passes, and the older ones move back. The sun sideways
// is Wind (noon: no wind) and its height is Trails; grains fly the way the wind blows. The line across the sand is Sift: what
// stays below it is sieved out. Glitter is small crosses of light on the sand. At rest the ridges stand still, made up from the settings.
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr float kWide = 292, kSunL = 22, kSunR = kWide - 22, kSunT = 23, kSunB = 78, kSandT = 84, kSandB = 172, kAmp = 60;
constexpr int kBands = 48, kRows = 9;
using Ridge = std::array<float, kBands>;  // 0 .. 1 from the lows to the highs

constexpr SkColor kSun = 0xfff7d08a;    // colour: the sun over the sand, the same sand in every theme
constexpr SkColor kFront = 0xffe8bd7a;  // colour: the sand in front
constexpr SkColor kBack = 0xff7d5560;   // colour: the sand far away in the haze

SkColor blend(SkColor a, SkColor b, float u) {
  auto m = [&](unsigned x, unsigned y) { return (U8CPU)std::lround((float)x + ((float)y - (float)x) * u); };
  return SkColorSetRGB(m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}

struct DuneBox {
  double sift, trails, wind, slide, drift, glit;
  bool hold;
  DuneBox(const DeviceDef& d, const DeviceState& st) {
    V v{d, st};
    sift = clampd(v("sift"), 0, 100) / 100; trails = clampd(v("trails"), 0, 100) / 100; wind = clampd(v("wind"), -800, 800); slide = clampd(v("slide"), 0, 100) / 100; drift = clampd(v("drift"), -12, 12); glit = clampd(v("glit"), 0, 100) / 100;
    { const std::string h = v.text("hold", "0"); hold = h == "1" || h == "true"; }
  }
  SkPoint sun() const { return {(kSunL + kSunR) / 2 + (kSunR - kSunL) / 2 * (float)(wind / 800), kSunB - (kSunB - kSunT) * (float)trails}; }
  float sieve() const { return kSandB - 4 - (kSandB - kSandT - 10) * (float)sift; }
  // a made-up sound for the picture at rest
  Ridge made(int row) const {
    Ridge o{};
    const float old = std::pow((float)(.35 + .62 * trails), (float)row);
    for (int i = 0; i < kBands; ++i) {
      const float at = (float)i - (float)wind * .008f;
      float v = 0;
      for (int k = 1; k <= 7; ++k) { const float d = at - 5.f - 12.5f * std::log2((float)k); v = std::max(v, (1.02f - .1f * (float)k) * std::exp(-d * d * .34f)); }
      v = std::max(v, .3f + .1f * std::sin((float)i * .9f + (float)row * 1.3f) - .003f * (float)i);
      if (v < sift * .72f) v *= .25f;
      const float fallen = .95f * std::exp(-(float)i * .07f);
      o[(size_t)i] = (v + (fallen - v) * (float)slide) * std::max(old, .16f);
    }
    return o;
  }
};

// row 0 is the one in front, u how far it has moved back towards the next place
void ridge(SkCanvas* c, const Ridge& r, float row, bool sieved) {
  const float deep = row / kRows, base = kSandB - (kSandB - kSandT) * deep * (1.35f - .35f * deep), amp = kAmp * (1 - .6f * deep);
  SkPathBuilder b;
  auto at = [&](int i) { return SkPoint{(float)i / (kBands - 1) * kWide, base - amp * r[(size_t)i] - 3 * std::sin((float)i * .19f + row * 1.7f)}; };
  b.moveTo(-4, kSandB + 40);
  SkPoint p = at(0);
  b.lineTo(-4, p.y());
  b.lineTo(p);
  for (int i = 1; i < kBands; ++i) { const SkPoint q = at(i); b.quadTo(p, {(p.x() + q.x()) / 2, (p.y() + q.y()) / 2}); p = q; }
  b.lineTo(p);
  b.lineTo({kWide + 4, p.y()});
  b.lineTo(kWide + 4, kSandB + 40);
  b.close();
  const SkPath path = b.detach();
  const SkColor lit = blend(kFront, kBack, deep), shade = blend(lit, SK_ColorBLACK, .5f - .12f * deep);
  c->drawPath(path, fill(shade));
  c->drawPath(path, stroke(withAlpha(lit, sieved ? .75f : 1), 1.5f));
}

void sand(SkCanvas* c, SkSize z, const std::array<Ridge, kRows>& r, float move) {
  c->save();
  c->clipRRect(cornered(SkRect::MakeSize(z), 8), true);
  for (int i = kRows - 1; i >= 0; --i) ridge(c, r[(size_t)i], (float)i + move, false);
  c->restore();
}

// grains in the wind: longer and faster the harder it blows, none in still air
void grains(SkCanvas* c, SkSize z, const DuneBox& M, double t, float open) {
  const float w = (float)(M.wind / 800), sp = std::fabs(w);
  if (sp < .01f || open <= .02f) return;
  c->save();
  c->clipRect(SkRect::MakeSize(z));
  const SkPaint p = stroke(withAlpha(kSun, (.18f + .45f * sp) * open), 1.3f);
  for (int i = 0; i < 26; ++i) {
    double u = i * .61803 + t * (.06 + sp * .5) * (w < 0 ? -1 : 1);
    u -= std::floor(u);
    const float x = (float)u * (kWide + 30) - 15, y = kSandT - 30 + (float)((i * 37) % 97) / 97 * (kSandB - kSandT + 18), l = 2 + 24 * sp * (.5f + .5f * (float)((i * 13) % 7) / 7);
    c->drawLine(x, y, x + (w < 0 ? -l : l), y, p);
  }
  c->restore();
}

// Glitter: grains that catch the sun, each for a moment, more of them the higher the dial
void sparks(SkCanvas* c, const DuneBox& M, double t, float open) {
  if (M.glit <= 0 || open <= .02f) return;
  const int many = 4 + (int)std::lround(18 * M.glit);
  for (int i = 0; i < many; ++i) {
    const double turn = t * 1.6 + i * .61803, nth = std::floor(turn);
    const float u = (float)(turn - nth), lit = std::exp(-u * 5) * open;  // bright at once, then gone
    if (lit < .06f) continue;
    const int k = (int)std::fmod(nth * 53 + i * 97, 9973);
    const float x = 10 + (float)((k * 71) % 997) / 997 * (kWide - 20), y = kSandT + 8 + (float)((k * 29) % 991) / 991 * (kSandB - kSandT - 22), l = 2 + 4.5f * lit;
    const SkPaint p = stroke(withAlpha(kSun, .25f + .75f * lit), 1.4f);
    c->drawLine(x - l, y, x + l, y, p);
    c->drawLine(x, y - l, x, y + l, p);
  }
}

void sunDisc(SkCanvas* c, const DuneBox& M, float warm) {
  const SkPoint s = M.sun();
  c->drawCircle(s, 17, fill(withAlpha(kSun, .1f + .16f * warm)));
  c->drawCircle(s, 11, fill(withAlpha(kSun, .75f + .25f * warm)));
  if (M.hold) c->drawCircle(s, 20, stroke(withAlpha(kSun, .8f), 1.4f));   // held: a ring around it
}

void sieve(SkCanvas* c, const DuneBox& M) {
  if (M.sift <= 0) return;
  c->drawLine(0, M.sieve(), kWide, M.sieve(), stroke(white(.4f), 1, true));
}

void dunePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const DuneBox M(a.d, a.s);
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(0xff17131c)));  // colour: the evening sky of the older themes
  c->drawLine((kSunL + kSunR) / 2, kSunT - 8, (kSunL + kSunR) / 2, kSunB, stroke(white(.07f), 1));
  if (a.under) return;
  sunDisc(c, M, .5f);
  std::array<Ridge, kRows> r;
  for (int i = 0; i < kRows; ++i) r[(size_t)i] = M.made(i);
  sand(c, z, r, 0);
  grains(c, z, M, .4, 1);
  sparks(c, M, .4, 1);
  sieve(c, M);
}

bool duneTold(const std::vector<float>& r) { return r.size() >= 51 && r[48] > kQuiet; }
struct DuneKept { std::array<Ridge, kRows> r{}; Ridge now{}; double next = 0, t = 0; float warm = 0; bool begun = false; };
void duneMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 51) return;
  const DuneBox M(a.d, a.s);
  if (!a.heard->kept) a.heard->kept = std::make_shared<DuneKept>();
  DuneKept& k = *std::static_pointer_cast<DuneKept>(a.heard->kept);
  constexpr double kStep = 1.0 / 14;
  const double t = a.heard->now, dt = clampd(t - k.t, 0, .2);
  const bool quiet = r[48] <= kQuiet;
  if (!k.begun) { k.begun = true; k.next = t + kStep; for (int i = 0; i < kRows; ++i) for (float& v : k.r[(size_t)i]) v = .04f; }
  k.t = t;
  const float u = 1 - std::exp(-(float)dt * 22);
  for (int i = 0; i < kBands; ++i) { const float v = quiet ? 0 : (float)clampd((r[(size_t)i] + 72 + i * .25) / 62, 0, 1); k.now[(size_t)i] += (v - k.now[(size_t)i]) * u; }
  k.warm += ((quiet ? 0.f : (float)clampd(1 + std::log10(r[48] + 1e-6) / 1.6, 0, 1)) - k.warm) * u;
  if (t - k.next > 1 || k.next - t > 1) k.next = t;
  while (t >= k.next) { for (int i = kRows - 1; i > 0; --i) k.r[(size_t)i] = k.r[(size_t)i - 1]; k.r[1] = k.now; k.next += kStep; }
  k.r[0] = k.now;
  sunDisc(c, M, k.warm);
  sand(c, z, k.r, 0);
  grains(c, z, M, t, .3f + .7f * k.warm);
  sparks(c, M, t, std::min(1.f, 1.6f * k.warm));
  sieve(c, M);
}

void duneHandles(const DeviceDef& d, const DeviceState& st, SkSize, const PicUi&, std::vector<PicHandle>& o) {
  const DuneBox M(d, st);
  const SkPoint p = M.sun();
  const std::string told = (M.hold || M.trails >= .995 ? std::string("Trails for ever") : fmt("Trails %.0f%%", M.trails * 100)) + (std::fabs(M.wind) < .5 ? ", no wind" : fmt(", Wind %+.0f Hz", M.wind));
  PicHandle h = handle("sun", p.x(), p.y(), kSun, told, {"trails", "wind"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    double w = M.wind + m.x() / ((kSunR - kSunL) / 2) * 800;
    if (std::fabs(w) < 18) w = 0;  // still air is easy to find again
    s.v["wind"] = std::round(clampd(w, -800, 800));
    s.v["trails"] = std::round(clampd(M.trails * 100 - m.y() / (kSunB - kSunT) * 100, 0, 100));
  });
  h.look = PicHandle::Bright;
  h.reach = 20;
  o.push_back(std::move(h));
  PicHandle n = handle("sieve", kWide - 14, M.sieve(), SK_ColorWHITE, M.sift <= 0 ? std::string("Sift: off") : fmt("Sift %.0f%%", M.sift * 100), {"sift"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["sift"] = std::round(clampd(M.sift * 100 - m.y() / (kSandB - kSandT - 10) * 100, 0, 100));
  });
  o.push_back(std::move(n));
}
}  // namespace

void dunePic(std::map<std::string, InstPic>& o) {
  InstPic p{kWide, dunePaint, duneHandles};
  p.move = duneMove;
  p.told = duneTold;
  o["dune"] = p;
}
}  // namespace fn::dev
