// Fortuan Native: Obsidian's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics2.cpp).
// A plate of black glass with the crack a hard hit makes in it now: as many rays as pieces, as long as they last (Shards), more
// jagged with Force; the fields between them are filled where pieces freeze, rays that stand in steps are drawn as steps, and
// the rings around are the ringing splinters. Pull the middle for Brittle (left, right) and Force (up, down), the end of a ray
// for Shards, the ring for Ring and its time. A press on the glass beside them breaks it. While sound passes every hit throws
// its own crack, as hard as it was, and it heals.
#include <algorithm>
#include <cmath>

#define al fn_pic_al
#include "../../engine/core/chance.h"
#undef al

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using fn_pic_al::chance;

namespace {
struct Glass {
  SkSize z;
  double force, brittle, shards, freeze, steps, ring, ringt;
  int pieces;
  SkPoint c;      // the middle of the crack at rest
  float reach;    // how long its longest ray is
  float hoop;     // the ring's radius
  Glass(const DeviceDef& d, const DeviceState& st, SkSize z) : z(z) {
    const V v{d, st};
    force = clampd(v("force", 60) / 100, 0, 1); brittle = clampd(v("brittle", 60) / 100, 0, 1); shards = clampd(v("shards", 90), 20, 240);
    freeze = clampd(v("freeze", 40) / 100, 0, 1); steps = clampd(v("steps", 30) / 100, 0, 1); ring = clampd(v("ring", 35) / 100, 0, 1); ringt = clampd(v("ringt", .6), .05, 6);
    pieces = std::clamp((int)std::lround(v("pieces", 5)), 1, 8);
    c = {62 + (z.width() - 124) * (float)brittle, z.height() - 66 - (z.height() - 132) * (float)force};
    reach = 26 + 60 * (float)(std::log(shards / 20) / std::log(12.));
    hoop = 14 + 40 * (float)(std::log(ringt / .05) / std::log(120.));
  }
  SkPoint end() const { return c + SkPoint{std::cos(.62f), std::sin(.62f)} * reach; }
  SkPoint bow() const { return c + SkPoint{-hoop * .7071f, hoop * .7071f}; }
};

SkPath plate(SkSize z) {
  const float w = z.width(), h = z.height();
  return SkPathBuilder().moveTo(14, 26).lineTo(w * .3f, 9).lineTo(w - 34, 14).lineTo(w - 9, h * .38f).lineTo(w - 16, h - 24).lineTo(w * .62f, h - 9).lineTo(20, h - 17).lineTo(8, h * .55f).close().detach();
}

// one crack: rays from c, `a` how much of it is still there, `lit` its colour
void crack(SkCanvas* cv, const Glass& G, SkPoint c, double v, unsigned seed, int n, float a, SkColor lit) {
  if (a < .02f) return;
  std::vector<SkPoint> mid, tip;
  SkPathBuilder rays, stairs;
  const float turn = (float)chance(seed, 1) * 6.283f;
  for (int k = 0; k < n + 2; ++k) {
    float q = turn + 6.283f * (k + .55f * (float)(chance(seed, 10 + (unsigned)k) - .5)) / (n + 2);
    if (seed == 0 && k == 0) q = .62f;
    const float len = G.reach * (float)(.5 + .5 * v) * (seed == 0 && k == 0 ? 1 : .6f + .4f * (float)chance(seed, 30 + (unsigned)k));
    const bool stair = chance(seed, 50 + (unsigned)k) < G.steps * 1.2;
    SkPathBuilder& b = stair ? stairs : rays;
    b.moveTo(c);
    SkPoint p = c;
    const int m = 5;
    for (int i = 1; i <= m; ++i) {
      const float u = (float)i / m, off = i == m ? 0 : (float)(chance(seed + 7 * (unsigned)k, 70 + (unsigned)i) - .5) * len * (.08f + .34f * (float)G.force);
      const SkPoint to = c + SkPoint{std::cos(q) * len * u - std::sin(q) * off, std::sin(q) * len * u + std::cos(q) * off};
      if (stair) b.lineTo(to.x(), p.y());
      b.lineTo(to);
      p = to;
      if (i == 3) mid.push_back(to);
    }
    tip.push_back(p);
  }
  // the fields between two rays: frozen pieces
  const int all = (int)mid.size();
  SkPathBuilder ice, web;
  for (int k = 0; k < all; ++k) {
    const int j = (k + 1) % all;
    if (chance(seed, 90 + (unsigned)k) < G.freeze) ice.moveTo(c).lineTo(mid[(size_t)k]).lineTo(mid[(size_t)j]).close();
    if (chance(seed, 110 + (unsigned)k) < G.force * 1.1) web.moveTo(mid[(size_t)k]).lineTo(mid[(size_t)j]);
  }
  cv->drawPath(ice.detach(), fill(withAlpha(lit, .2f * a)));
  cv->drawPath(web.detach(), stroke(withAlpha(lit, .55f * a), .8f));
  cv->drawPath(rays.detach(), stroke(withAlpha(lit, .95f * a), 1.5f));
  cv->drawPath(stairs.detach(), stroke(withAlpha(lit, .95f * a), 1.5f));
}
// the ringing: rings around c out to r
void hoops(SkCanvas* cv, SkPoint c, float r, double loud, float a, SkColor col) {
  if (loud <= 0) return;
  const int n = 1 + (int)(loud * 3.5);
  for (int i = 0; i < n; ++i) cv->drawCircle(c, r * (1 - i * .2f), stroke(withAlpha(col, a * (.25f + .6f * (float)loud) * (1 - i * .2f)), 1));
}

void glassPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Glass G(a.d, a.s, z);
  const SkPath P = plate(z);
  c->drawPath(P, fill(0xff17151f));  // colour: obsidian is black glass in every theme
  c->save();
  c->clipPath(P, true);
  const float w = z.width(), h = z.height();
  c->drawPath(SkPathBuilder().moveTo(w * .12f, 0).lineTo(w * .34f, 0).lineTo(w * .14f, h).lineTo(-w * .08f, h).close().detach(), fill(withAlpha(a.col, .08f)));
  c->drawPath(SkPathBuilder().moveTo(w * .42f, 0).lineTo(w * .47f, 0).lineTo(w * .27f, h).lineTo(w * .22f, h).close().detach(), fill(withAlpha(a.col, .06f)));
  hoops(c, G.c, G.hoop, G.ring, a.under ? .35f : 1, a.col);
  crack(c, G, G.c, 1, 0, G.pieces, a.under ? .3f : 1, a.col);
  c->restore();
  c->drawPath(P, stroke(withAlpha(a.col, .4f), 1));
}

// the cracks that are there now
struct Hits { struct One { double t; unsigned seed; double v; int n; }; std::vector<One> v; long last = -1; double glow = 0, t = 0; };
void glassMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& r = a.heard->report;
  if (r.size() < 6) return;
  if (!a.heard->kept) a.heard->kept = std::make_shared<Hits>();
  Hits& H = *std::static_pointer_cast<Hits>(a.heard->kept);
  const Glass G(a.d, a.s, z);
  const double now = a.heard->now, heals = clampd(G.shards / 1000 * 2.2 + .2, .25, .8);
  const long count = std::lround(r[1]);
  if (count != H.last) { if (H.last >= 0) H.v.push_back({now, (unsigned)count + 1, clampd(r[2], 0, 1), std::clamp((int)std::lround(r[3]), 1, 8)}); H.last = count; }
  std::erase_if(H.v, [&](const Hits::One& o) { return now - o.t > heals; });
  if (H.v.size() > 6) H.v.erase(H.v.begin(), H.v.end() - 6);
  H.glow = std::max((double)r[4], H.glow * std::exp(-(now - H.t) / .15)); H.t = now;
  c->save();
  c->clipPath(plate(z), true);
  for (const auto& o : H.v) {
    const float x = 40 + (z.width() - 80) * (float)chance(o.seed, 3), y = 40 + (z.height() - 80) * (float)chance(o.seed, 4), u = (float)((now - o.t) / heals);
    const SkColor lit = u < .18f ? SK_ColorWHITE : a.col;
    if (u < .5f) c->drawCircle(x, y, 5 + 12 * (float)o.v, fill(white(.35f * (1 - 2 * u) * (float)o.v)));
    crack(c, G, {x, y}, o.v, o.seed, o.n, std::pow(1 - u, .7f), lit);
    hoops(c, {x, y}, G.hoop * (.4f + .9f * u), G.ring * o.v, 1 - u, SK_ColorWHITE);
  }
  if (H.glow > .002) hoops(c, G.c, G.hoop, clampd(litOf(H.glow), 0, 1), .9f, SK_ColorWHITE);
  c->restore();
}
bool glassTold(const std::vector<float>& r) { return r.size() >= 6 && (r[0] > kQuiet || r[4] > .001f || r[5] > 0); }

void glassHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Glass G(d, st, z);
  o.push_back(handle("crack", G.c.x(), G.c.y(), SK_ColorWHITE, "Force " + pct(G.force * 100) + ", brittle " + pct(G.brittle * 100), {"force", "brittle"}, [G, z](DeviceState& s, SkPoint, SkPoint m) {
    s.v["force"] = std::round(clampd(G.force - m.y() / (z.height() - 132), 0, 1) * 100);
    s.v["brittle"] = std::round(clampd(G.brittle + m.x() / (z.width() - 124), 0, 1) * 100);
  }));
  const SkPoint e = G.end(), b = G.bow();
  o.push_back(handle("shards", e.x(), e.y(), d.color, "Shards " + fmt("%.0f ms", G.shards), {"shards"}, [G](DeviceState& s, SkPoint, SkPoint m) {
    const float r = G.reach + m.x() * std::cos(.62f) + m.y() * std::sin(.62f);
    s.v["shards"] = std::round(clampd(20 * std::pow(12., (r - 26) / 60), 20, 240));
  }));
  o.push_back(handle("ring", b.x(), b.y(), d.color, "Ring time " + msText(G.ringt), {"ringt"}, [G](DeviceState& s, SkPoint, SkPoint m) {
    const float r = G.hoop + (m.y() - m.x()) * .7071f;
    s.v["ringt"] = clampd(.05 * std::pow(120., (r - 14) / 40), .05, 6);
  }));
}

// a press on the glass beside the grab points breaks it
bool glassPress(const DeviceDef&, const DeviceState&, SkSize, SkPoint p, PicHandle& held) {
  held = handle("break", p.x(), p.y(), SK_ColorWHITE, "", {"c:brk"}, [](DeviceState& s, SkPoint down, SkPoint) { s.s["brk"] = down.x() > 0 ? "1" : "0"; });
  held.button = true;
  return true;
}
}  // namespace

void obsidPics(std::map<std::string, InstPic>& o) {
  InstPic p{236, glassPaint, glassHandles};
  p.press = glassPress;
  p.move = glassMove;
  p.told = glassTold;
  o["obsid"] = p;
}
}  // namespace fn::dev
