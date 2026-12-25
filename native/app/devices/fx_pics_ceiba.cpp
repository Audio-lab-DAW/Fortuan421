// Fortuan Native: Ceiba's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics2.cpp).
// The tree its engine tunes (native/engine/core/ceiba_tree.h, the same numbers): every branch is one ringing note, the longer the
// lower, and stands where it is heard between left and right. A pull in the crown bends the branches: up and down how high the
// twigs ring (Reach), left and right how wide it stands (Spread); a pull at the trunk is its note, the dot on the ground walks
// through the seasons. A click on a branch cuts it off, a second one lets it grow again. While sound passes each branch lights as
// loud as it rings now, the tree sways with the level, and in autumn its leaves come down.
#include <algorithm>
#include <cmath>

#define al fn_pic_al
#include "../../engine/core/ceiba_tree.h"
#undef al

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
namespace tree = fn_pic_al::ceiba;

namespace {
constexpr SkColor kBark = 0xff9a7b56;  // colour: bark is brown in every theme

struct CeibaBox {
  float cx, ground, top, foot, sL, sR;
  int count;
  double trunk, reach, spread, ring, season, wood;
  bool cut[tree::kMax] = {};
  struct Limb { SkPoint a, b; float w = 0; int level = 0; bool there = false, tip = false; } limb[tree::kMax];

  // sway: how far the crown leans now, -1..1
  CeibaBox(const DeviceDef& d, const DeviceState& st, SkSize z, float sway = 0) {
    const V v{d, st};
    cx = z.width() / 2; foot = z.height() - 14; ground = foot - 22; top = 26; sL = 16; sR = z.width() - 16;
    count = std::clamp((int)std::ceil(v("count", 31) - .01), 1, tree::kMax);
    trunk = v("trunk", 33); reach = v("reach", 4.5); spread = clampd(v("spread", 70) / 100, 0, 1); ring = v("ring", 3.5); season = clampd(v("season", 1), 0, 3); wood = clampd(v("wood", 35) / 100, 0, 1);
    if (auto it = st.nest.find("cut"); it != st.nest.end()) for (size_t i = 0; i < it->second.size(); ++i) if (const int k = (int)it->second.at(i).num(); k >= 0 && k < tree::kMax) cut[k] = true;
    const float H = ground - top, half = z.width() / 2 - 14;
    // how long a branch is: the lower its note, the longer. The whole tree is stretched to fill the picture's height
    const double tall = clampd(1.12 - (trunk - 24) / 150, .8, 1.12);
    const float thick = 5.5f + 2.2f * (float)std::log2(std::max(.1, ring) * 2 + 1) / 2;
    double lean[tree::kMax];
    for (int i = 0; i < tree::kMax; ++i) {
      Limb& l = limb[i];
      l.level = tree::levelOf(i);
      const double f = std::pow(.72, l.level), own = .86 + .28 * fn_pic_al::chance((unsigned)i, 3);
      const double len = (i ? .235 * std::pow(.8, l.level - 1) * own * (1.18 - .05 * reach) : .3 * tall) * H;
      if (!i) { l.a = {cx, ground}; lean[0] = 0; }
      else {
        const int up = (i - 1) / 2;
        l.a = limb[up].b;
        const double side = i % 2 ? -1 : 1;
        lean[i] = lean[up] * .82 + side * (.2 + .5 * spread) * (l.level == 1 ? 1.15 : 1) * (.75 + .5 * fn_pic_al::chance((unsigned)i, 5)) + sway * .02 * l.level;
      }
      const double x = std::sin(lean[i]) * len * 1.35, y = std::cos(lean[i]) * len;
      l.b = {std::clamp(l.a.x() + (float)x, cx - half, cx + half), std::clamp(l.a.y() - (float)y, top, ground)};
      l.w = std::max(.9f, thick * (float)f * (i ? .8f : 1.25f));
      l.there = i < count;
      l.tip = l.there && 2 * i + 1 >= count;
    }
  }
  float sx(double s) const { return sL + (sR - sL) * (float)(s / 3); }
  float alpha(int i) const { return cut[i] ? .22f : 1; }
  int at(SkPoint p) const {  // the branch under the pointer, -1 = none
    int best = -1;
    float d = 7;
    for (int i = 0; i < count; ++i) {
      const SkPoint a = limb[i].a, e = limb[i].b - a, q = p - a;
      const float n = e.dot(e), t = n > 0 ? std::clamp(q.dot(e) / n, 0.f, 1.f) : 0;
      if (const float r = (q - e * t).length() - limb[i].w / 2; r < d) { d = r; best = i; }
    }
    return best;
  }
};

SkColor blend(SkColor a, SkColor b, double t) {
  const auto m = [&](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetRGB(m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}
SkColor leafOf(double season, SkColor own) {
  const SkColor k[4] = {blend(own, 0xffe9ffb0, .45), own, 0xffe08a3a, 0xffd6e6f2};  // colour: the four seasons' own
  const int i = std::min(2, (int)season);
  return blend(k[i], k[i + 1], season - i);
}

// the whole tree; lit: how bright a branch is by its sound, 0..1 (null: nothing sounds)
void tree_(SkCanvas* c, const CeibaBox& M, SkColor own, const float* lit, const bool* gone) {
  const SkColor bark = blend(kBark, own, .25), leaf = leafOf(M.season, own);
  const float rest = lit ? .5f : .85f;
  SkPathBuilder roots;
  for (int k = -2; k <= 2; ++k) if (k) roots.moveTo(M.cx + k * 1.2f, M.ground - 9).quadTo(M.cx + k * 4.f, M.ground - 1, M.cx + k * (9.f + M.limb[0].w * .6f), M.ground);
  c->drawPath(roots.detach(), stroke(withAlpha(bark, rest), 2.2f));
  // the branches at rest go out in one path for each level, the ringing ones one by one over them
  for (int d = 0; d < tree::kLevels; ++d) {
    SkPathBuilder b, off;
    float w = 1;
    for (int i = (1 << d) - 1; i < (2 << d) - 1 && i < M.count; ++i) { const auto& l = M.limb[i]; w = l.w; (M.cut[i] || (gone && gone[i]) ? off : b).moveTo(l.a).lineTo(l.b); }
    SkPaint p = stroke(withAlpha(bark, rest), w);
    p.setStrokeCap(SkPaint::kRound_Cap);
    c->drawPath(b.detach(), p);
    c->drawPath(off.detach(), stroke(withAlpha(bark, .25f), 1, true, 2, 3));
  }
  if (lit) for (int i = 0; i < M.count; ++i) if (lit[i] > .02f) {
    const auto& l = M.limb[i];
    SkPaint p = stroke(withAlpha(blend(leaf, SK_ColorWHITE, .55), std::min(1.f, lit[i])), l.w * (.7f + .5f * lit[i]));
    p.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(l.a, l.b, p);
  }
  // the leaves: fewer in autumn, none but frost in winter
  const double full = M.season <= 1 ? .55 + .45 * M.season : std::max(0., 1 - .55 * (M.season - 1));
  SkPathBuilder in, bright;
  for (int i = 1; i < M.count; ++i) {
    const auto& l = M.limb[i];
    if (l.level < 2 || M.cut[i] || (gone && gone[i])) continue;
    const float r = (2.6f - .22f * l.level) * (l.tip ? 1.15f : .8f), r2 = std::max(r, .9f);
    for (int k = 0; k < (l.tip ? 3 : 1); ++k) {
      if (fn_pic_al::chance((unsigned)i * 7 + (unsigned)k, 21) > full) continue;
      const float q = (float)(fn_pic_al::chance((unsigned)i, 31 + (unsigned)k) * 6.283), o = k ? 3.2f : 0;
      (lit && lit[i] > .45f ? bright : in).addCircle(l.b.x() + std::cos(q) * o, l.b.y() + std::sin(q) * o * .8f, r2);
    }
  }
  c->drawPath(in.detach(), fill(withAlpha(leaf, lit ? .6f : .85f)));
  c->drawPath(bright.detach(), fill(blend(leaf, SK_ColorWHITE, .5)));
}

void ceibaPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const CeibaBox M(a.d, a.s, z);
  hline(c, M.ground, 10, z.width() - 10, stroke(white(.14f), 1));
  // the seasons on the ground
  static const char* const kName[4] = {"Spring", "Summer", "Autumn", "Winter"};
  hline(c, M.foot, M.sL, M.sR, stroke(white(.16f), 2));
  for (int i = 0; i < 4; ++i) {
    c->drawCircle(M.sx(i), M.foot + .5f, 2, fill(withAlpha(leafOf(i, a.col), .8f)));
    text(c, a, kName[i], i == 0 ? M.sL - 6 : i == 3 ? M.sR + 6 : M.sx(i), M.foot - 7, white(std::fabs(M.season - i) < .5 ? .7f : .38f), 8.5f, i == 0 ? 0 : i == 3 ? 2 : 1);
  }
  if (!a.under) tree_(c, M, a.col, nullptr, nullptr);
}

void ceibaMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& r = a.heard->report;
  if (r.size() < 64) return;
  std::vector<Drop> x(64);
  for (size_t i = 0; i < 63; ++i) x[i] = {clampd((dbOf(std::fabs(r[i])) + 38) / 40, 0, 1), 2.5};
  x[63] = {clampd((double)r[63], 0, 1), .9};  // how strongly the crown swings
  const auto& q = falling(a, x);
  float lit[tree::kMax]; bool gone[tree::kMax];
  for (int i = 0; i < tree::kMax; ++i) { gone[i] = r[(size_t)i] < 0; lit[i] = gone[i] ? 0 : (float)(q[(size_t)i] * q[(size_t)i]); }
  const double t = a.heard->now;
  const CeibaBox M(a.d, a.s, z, (float)(q[63] * (std::sin(t * 1.7) + .5 * std::sin(t * 2.9 + 1))));
  tree_(c, M, a.col, lit, gone);
  // leaves on their way down, from late summer to early winter
  if (const double fall = std::max(0., 1 - std::fabs(M.season - 2)); fall > .05) {
    SkPathBuilder b;
    for (int k = 0; k < 16; ++k) {
      if (fn_pic_al::chance((unsigned)k, 77) > fall) continue;
      const double u = tree::frac(t * (.16 + .08 * fn_pic_al::chance((unsigned)k, 78)) + fn_pic_al::chance((unsigned)k, 79));
      const int i = 7 + (int)(fn_pic_al::chance((unsigned)k, 80 + (unsigned)(t * .2)) * std::max(1, M.count - 8));
      if (i >= M.count) continue;
      const SkPoint s = M.limb[i].b;
      b.addCircle(std::clamp(s.x() + 9 * (float)std::sin(u * 9 + k), 6.f, z.width() - 6), s.y() + (M.ground - 2 - s.y()) * (float)u, 1.7f);
    }
    c->drawPath(b.detach(), fill(withAlpha(leafOf(M.season, a.col), .8f)));
  }
}
bool ceibaTold(const std::vector<float>& r) {
  if (r.size() < 64) return false;
  if (r[63] > kQuiet) return true;
  for (size_t i = 0; i < 63; ++i) if (r[i] > .02f) return true;
  return false;
}

void ceibaHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const CeibaBox M(d, st, z);
  const ParamDef* tp = d.param("trunk");
  const float hx = M.cx + (float)(M.spread * (z.width() / 2 - 46)) + 18, hy = M.top + 12 + (float)((6 - M.reach) / 5) * 60;
  PicHandle h = handle("crown", hx, hy, SK_ColorWHITE, "Reach " + fmt("%.1f oct", M.reach) + ", spread " + pct(M.spread * 100), {"reach", "spread"}, [M, z](DeviceState& s, SkPoint, SkPoint m) {
    s.v["reach"] = std::round(clampd(M.reach - m.y() / 60 * 5, 1, 6) * 10) / 10;
    s.v["spread"] = std::round(clampd(M.spread + m.x() / (z.width() / 2 - 46), 0, 1) * 100);
  });
  h.click = true;  // no pull: a click on the branch there
  o.push_back(std::move(h));
  PicHandle t = handle("trunk", M.cx, (M.limb[0].a.y() + M.limb[0].b.y()) / 2, d.color, "Trunk " + (tp ? tp->format(M.trunk) : fmt("%.0f", M.trunk)), {"trunk"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["trunk"] = std::round(clampd(M.trunk - m.y() / 3, 24, 72));
  });
  t.click = true;
  o.push_back(std::move(t));
  const ParamDef* sp = d.param("season");
  PicHandle g = handle("season", M.sx(M.season), M.foot + .5f, leafOf(M.season, d.color), sp ? sp->format(M.season) : "Season", {"season"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    const double to = clampd(M.season + m.x() / (M.sR - M.sL) * 3, 0, 3), whole = std::round(to);
    s.v["season"] = std::fabs(to - whole) < .06 ? whole : std::round(to * 100) / 100;
  });
  o.push_back(std::move(g));
}

// a click on a branch cuts it, or lets it grow again
bool ceibaTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const CeibaBox M(d, s, z);
  if (p.y() > M.ground + 2) return false;
  const int i = M.at(p);
  if (i < 0) return false;
  std::vector<fm::Value> v;
  for (int k = 0; k < tree::kMax; ++k) if (M.cut[k] != (k == i)) v.push_back(fm::Value::num(k));
  s.nest["cut"] = fm::makeArr(std::move(v));
  keys.push_back("cut");
  return true;
}
}  // namespace

void ceibaPics(std::map<std::string, InstPic>& o) {
  InstPic p{300, ceibaPaint, ceibaHandles};
  p.jump = InstPic::Near;
  p.tap = ceibaTap;
  p.move = ceibaMove;
  p.told = ceibaTold;
  o["ceiba"] = p;
}
}  // namespace fn::dev
