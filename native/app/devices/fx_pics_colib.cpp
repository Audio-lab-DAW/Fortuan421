// Fortuan Native: Colibri's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics9.cpp).
// A garden of 32 flowers, one for each sixteenth of the last two bars, as tall as it was loud, and up to four hummingbirds
// that drink from them (engine/core/dev_colib.h). A click on a flower calls the closest free bird and keeps it there, another
// click lets it go; a bird can also be pulled to a flower, or up into the sky to set it free. While sound passes the flowers
// grow as they are played and the birds hover where they drink, in the colour of their speed.
#include <algorithm>
#include <cmath>
#include <memory>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kFlowers = 32, kMostBirds = 4;
constexpr const char* kPin[kMostBirds] = {"p1", "p2", "p3", "p4"};
constexpr float kHome[kMostBirds] = {.12f, .62f, .37f, .87f};  // where a free bird waits, over the width

struct Garden {
  float L = 9, R, T = 28, B, W;
  int birds, pin[kMostBirds];  // pin: the flower a bird stays on, -1 = free
  Garden(const DeviceDef& d, const DeviceState& st, SkSize z) {
    V v{d, st};
    R = z.width() - 9;
    B = z.height() - 20;
    W = (R - L) / kFlowers;
    birds = (int)std::lround(clampd(v("birds", 2), 1, kMostBirds));
    for (int k = 0; k < kMostBirds; ++k) pin[k] = (int)std::lround(clampd(v(kPin[k]), 0, kFlowers)) - 1;
  }
  float x(int i) const { return L + W * ((float)i + .5f); }
  float top(double lit) const { return B - 14 - (B - T - 62) * (float)lit; }  // a flower's place
  float sky() const { return T + 22; }                                        // above it a bird is free
  SkPoint home(int k) const { return {L + (R - L) * kHome[k], T + 16}; }
  int flower(float px) const { return std::clamp((int)((px - L) / W), 0, kFlowers - 1); }
  bool inside(SkPoint p) const { return p.x() >= L && p.x() < R && p.y() > sky() && p.y() <= B + 14; }
};
double still(int i) { return .3 + .3 * std::fabs(std::sin(i * 1.9)) + (i % 4 ? 0 : .25); }  // the garden before anything was heard

void flower(SkCanvas* c, const Garden& G, int i, double lit, bool now, float a) {
  static constexpr int kPetal[4] = {0, 2, 7, 1};
  const float x = G.x(i), y = G.top(lit), r = 1.5f + .8f * (float)lit;
  c->drawLine(x, G.B, x, y, stroke(withAlpha(kRod[4], .3f + .25f * a), 1.2f));
  SkPathBuilder b;
  for (int k = 0; k < 5; ++k) b.addCircle(x + 1.15f * r * std::sin(1.2566f * (float)k), y - 1.15f * r * std::cos(1.2566f * (float)k), r);
  c->drawPath(b.detach(), fill(now ? SK_ColorWHITE : withAlpha(kRod[kPetal[i % 4]], a)));
  c->drawCircle(x, y, .7f * r, fill(now ? kRod[kPetal[i % 4]] : withAlpha(SK_ColorBLACK, .45f)));
}

// a hummingbird whose beak ends at (x, y); dir: 1 looks to the right; wing: 0 up, 1 down
void hummer(SkCanvas* c, float x, float y, float dir, SkColor col, float wing, float a) {
  SkAutoCanvasRestore back(c, true);
  c->translate(x, y);
  c->scale(dir, 1);
  c->drawLine(0, 0, -7, -5, stroke(withAlpha(col, a), 1.2f));                                                  // the beak
  SkPathBuilder b;
  b.moveTo(-6, -4).quadTo(-6, -9.5f, -10.5f, -9).quadTo(-15, -7, -18, -1).lineTo(-23, 3.5f).lineTo(-17.5f, 2.5f).quadTo(-9, 1.5f, -6, -4).close();
  c->drawPath(b.detach(), fill(withAlpha(col, a)));
  SkPathBuilder w;
  w.moveTo(-11, -5).lineTo(-20, -15 + 15 * wing).lineTo(-15.5f, -3).close();
  c->drawPath(w.detach(), fill(white(.75f * a)));
}
SkColor speedCol(const PicArgs& a, double speed) { return std::fabs(speed) > 1.5 ? kBand[2] : std::fabs(speed) < .75 ? kBand[0] : a.col; }

void perch(SkCanvas* c, const PicArgs& a, const Garden& G, int k) {  // where a free bird comes from
  const SkPoint h = G.home(k);
  hline(c, h.y(), h.x() - 20, h.x() + 2, stroke(white(.22f), 1));
  text(c, a, fmt("%d", k + 1), h.x() + 5, h.y() + 3, white(.45f), 8.5f, 0);
}

void colibPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Garden G(a.d, a.s, z);
  float x = G.L;
  for (auto& [says, col] : {std::pair<const char*, SkColor>{"slower", kBand[0]}, {"as it is", a.col}, {"octave up", kBand[2]}}) {
    c->drawCircle(x + 3, 13.5f, 3, fill(col));
    x += 10 + text(c, a, says, x + 9, 17, white(.6f), 9, 0) + 10;
  }
  c->drawRRect(cornered(SkRect::MakeLTRB(G.L - 3, G.T - 4, G.R + 3, G.B), 5), fill(white(.03f)));
  hline(c, G.B, G.L - 3, G.R + 3, stroke(withAlpha(kRod[4], .5f), 1.5f));
  for (int bar = 0; bar < 2; ++bar) for (int q = 0; q < 4; ++q)
    text(c, a, q ? fmt(".%d", q + 1) : fmt("%d", bar + 1), G.x(bar * 16 + q * 4), G.B + 12, white(q ? .3f : .6f), 8.5f, 1);
  for (int k = 0; k < G.birds; ++k) if (G.pin[k] < 0) perch(c, a, G, k);
  if (a.under) return;
  for (int i = 0; i < kFlowers; ++i) flower(c, G, i, still(i), false, .5f);
  for (int k = 0; k < G.birds; ++k) {
    const SkPoint p = G.pin[k] < 0 ? SkPoint{G.home(k).x(), G.home(k).y() - 4} : SkPoint{G.x(G.pin[k]), G.top(still(G.pin[k])) - 3};
    const float dir = p.x() < G.L + 26 ? -1.f : 1.f;
    hummer(c, p.x(), p.y(), dir, a.col, .15f, 1);
  }
}

bool colibTold(const std::vector<float>& r) {
  if (r.size() < 45) return false;
  if (r[32] >= 0 && r[(size_t)std::min(31.f, r[32])] > kQuiet) return true;
  for (size_t k = 0; k < kMostBirds; ++k) if (r[35 + 3 * k] > kQuiet) return true;
  return false;
}

struct Seen { double t = 0; float x[kMostBirds], y[kMostBirds], dir[kMostBirds]; bool had = false; };  // where the birds were in the last frame
void colibMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 45) return;
  const Garden G(a.d, a.s, z);
  if (!a.heard->kept) a.heard->kept = std::make_shared<Seen>();
  Seen& S = *std::static_pointer_cast<Seen>(a.heard->kept);
  const float ease = 1 - std::exp((float)-std::max(0., a.heard->now - S.t) * 11);
  S.t = a.heard->now;
  double lit[kFlowers];
  for (int i = 0; i < kFlowers; ++i) flower(c, G, i, lit[i] = litOf(r[(size_t)i]), i == (int)r[32], .85f);
  for (int k = 0; k < G.birds; ++k) {
    const float* q = &r[33 + 3 * (size_t)k];
    const int at = q[0] >= 0 && q[2] > kQuiet ? std::min((int)q[0], kFlowers - 1) : G.pin[k];
    const float tx = at < 0 ? G.home(k).x() : G.x(at), ty = at < 0 ? G.home(k).y() - 4 : G.top(lit[at]) - 3;
    if (!S.had) { S.x[k] = tx; S.y[k] = ty; S.dir[k] = 1; }
    if (std::fabs(tx - S.x[k]) > 3) S.dir[k] = tx > S.x[k] ? 1.f : -1.f;
    S.x[k] += (tx - S.x[k]) * ease;
    S.y[k] += (ty - S.y[k]) * ease;
    if (S.x[k] < G.L + 26) S.dir[k] = -1;
    if (S.x[k] > G.R - 26) S.dir[k] = 1;
    const float loud = (float)litOf(q[2]);
    hummer(c, S.x[k], S.y[k], S.dir[k], speedCol(a, q[1]), at < 0 ? .15f : .5f + .5f * (float)std::sin(a.heard->now * 47 + k), .55f + .45f * loud);
  }
  for (int k = G.birds; k < kMostBirds; ++k) { S.x[k] = G.home(k).x(); S.y[k] = G.home(k).y(); S.dir[k] = 1; }
  S.had = true;
}

std::string placeOf(int i) { return fmt("bar %d, beat %d.%d", i / 16 + 1, i % 16 / 4 + 1, i % 4 + 1); }
void colibHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Garden G(d, st, z);
  for (int k = 0; k < G.birds; ++k) {
    const std::string key = kPin[k];
    const bool free = G.pin[k] < 0;
    const SkPoint p = free ? G.home(k) : SkPoint{G.x(G.pin[k]), G.top(still(G.pin[k])) - 3};
    PicHandle h = handle(key, p.x(), p.y(), kTone, fmt("Bird %d", k + 1) + (free ? " flies" : " stays on " + placeOf(G.pin[k])), {key},
                         [G, key](DeviceState& s, SkPoint to, SkPoint) { s.v[key] = to.y() < G.sky() ? 0 : G.flower(to.x()) + 1; });
    h.look = PicHandle::Box;
    h.box = free ? SkRect::MakeLTRB(p.x() - 24, G.T - 4, p.x() + 12, G.sky()) : SkRect::MakeLTRB(p.x() - G.W * .5f, G.sky(), p.x() + G.W * .5f, G.B);
    h.click = !free;
    o.push_back(h);
  }
}
// a click on a flower: the bird that stays there goes, or the closest one comes; a free one before one that has a place
bool colibTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Garden G(d, s, z);
  if (!G.inside(p)) return false;
  const int i = G.flower(p.x());
  int who = -1;
  float best = 1e9f;
  for (int k = 0; k < G.birds; ++k) {
    if (G.pin[k] == i) { s.v[kPin[k]] = 0; keys.push_back(kPin[k]); return true; }
    const float away = std::fabs((G.pin[k] < 0 ? G.home(k).x() : G.x(G.pin[k])) - p.x()) + (G.pin[k] < 0 ? 0 : 1e4f);
    if (away < best) { best = away; who = k; }
  }
  if (who < 0) return false;
  s.v[kPin[who]] = i + 1;
  keys.push_back(kPin[who]);
  return true;
}
}  // namespace

void colibriPics(std::map<std::string, InstPic>& o) {
  InstPic p{284, colibPaint, colibHandles};
  p.tap = colibTap;
  p.move = colibMove;
  p.told = colibTold;
  o["colib"] = p;
}
}  // namespace fn::dev
