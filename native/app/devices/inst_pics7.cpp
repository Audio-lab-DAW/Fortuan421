// Fortuan Native: the own pictures of group G5, the creative instruments (25 Dec 2026; see inst_pics.h): Starlings, Butterfly, Throat.
#include <array>

#include "core/note_name.h"
#include "devices/inst_pics_kit.h"
#include "../engine/core/chaos.h"
#include "../engine/core/flock.h"
#include "../engine/core/tract.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner

// ================================================================================================= Starlings: the sky, the notes as wires, the real flock
constexpr SkColor kSkyTop = 0xff141d38, kSkyLow = 0xff6b4c5c, kBird = 0xffeaf0ff, kLand = 0xff100e16, kHawk = 0xff0b0a10, kWarm = 0xffffc39a;  // colour: an evening sky and its birds, the same picture in every theme (the ground goes through wellGround)

struct Sky {
  float w, h, base;                                     // base: the ground, with the line from free to together
  explicit Sky(SkSize z) : w(z.width()), h(z.height()), base(z.height() - 22) {}
  float y(double st) const { return base - 8 - (base - 22) * (float)clampd((st - 24) / 78, 0, 1); }   // the height of a note, C0 to F#6
  double st(float py) const { return 24 + 78 * clampd((base - 8 - py) / (base - 22), 0, 1); }
  float x(double u) const { return 14 + (w - 28) * (float)(u + 1) / 2; }                                // left and right, -1 .. 1
  double u(float px) const { return clampd((px - 14) / (w - 28) * 2 - 1, -1, 1); }
  float t0() const { return 46; }
  float t1() const { return w - 80; }
};
struct Bird { float x, y, lean, flap, size; };
void birds(SkCanvas* c, const std::vector<Bird>& v, SkColor col) {  // all in one path: one stroke for the whole flock
  SkPathBuilder b;
  for (const Bird& q : v) {
    const float s = q.size, up = q.flap * s * .62f, l = q.lean * s * .5f;
    b.moveTo(q.x - s, q.y - up - l).quadTo(q.x - s * .35f, q.y - s * .32f - l * .3f, q.x, q.y).quadTo(q.x + s * .35f, q.y - s * .32f + l * .3f, q.x + s, q.y - up + l);
  }
  SkPaint p = stroke(col, 1.5f);
  p.setStrokeCap(SkPaint::kRound_Cap);
  c->drawPath(b.detach(), p);
}
float sizeOf(int i) { return 3.4f + 2.1f * (float)al::flock::hash01((uint32_t)i * 7 + 5); }
void hawk(SkCanvas* c, float x, float y) {
  SkPathBuilder b;
  b.moveTo(x, y - 4).quadTo(x - 11, y - 12, x - 22, y - 3).quadTo(x - 10, y - 3, x, y + 6).quadTo(x + 10, y - 3, x + 22, y - 3).quadTo(x + 11, y - 12, x, y - 4).close();
  const SkPath p = b.detach();
  c->drawPath(p, fill(kHawk));
  c->drawPath(p, stroke(withAlpha(kWarm, .8f), 1));
}
void wire(SkCanvas* c, const PicArgs& a, const Sky& S, int note, float alpha, bool named) {
  const float y = S.y(note);
  hline(c, y, 10, S.w - (named ? 34 : 10), stroke(white(alpha), 1));
  if (named) text(c, a, noteName(note), S.w - 10, y + 3, white(std::min(1.f, alpha * 2.4f)), 9, 2);
}

// the flock as it comes in on C3, G3, C4, E4: what the picture shows while nothing plays
std::vector<Bird> resting(const V& v, const Sky& S) {
  const std::string key = fmt("starl|%d|%d|%d|%d|%d|%d", (int)v("birds", 40), (int)v("tog", 100), (int)v("rest", 30), (int)v("rng", 22), (int)v("seed", 1), (int)S.w) + v.text("sky", "cloud") + v.text("start", "sky");
  return memo<std::vector<Bird>>(key, [&] {
    static const double kCall[4] = {48, 55, 60, 64};
    al::flock::Set q;
    q.restless = v("rest", 30) / 100;
    q.range = v("rng", 22) / 24;
    const std::string from = v.text("sky", "cloud");
    if (from == "one") q.range = .03;
    if (from == "below") { q.middle = -1; q.range *= .3; }
    if (from == "above") { q.middle = .7; q.range *= .3; }
    al::flock::Flock F;
    const int n = (int)clampd(v("birds", 40), 4, 64);
    F.begin((uint32_t)v("seed", 1) * 1009u, n, q);
    const double on = v.text("start", "sky") == "notes" ? 1 : .55, tog = v("tog", 100) / 100;
    for (int i = 0; i < n; ++i) { F.call[i] = (kCall[i * 7 % 4] - 60) / 24; F.grip[i] = tog * on * (i % 3 ? 1 : .5); F.hold[i] = 6; }
    for (int i = 0; i < 160; ++i) F.step(q);
    std::vector<Bird> o;
    for (int i = 0; i < n; ++i) o.push_back({S.x(F.x[i]), S.y(60 + 24 * F.y[i]), (float)clampd(F.vx[i], -1, 1), (float)std::sin(i * 2.4) * .8f, sizeOf(i)});
    return o;
  });
}
void skyPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Sky S(z);
  c->drawRect(SkRect::MakeSize(z), ui::flatLook() ? fill(wellGround(kSkyTop)) : down(0, S.base, kSkyTop, kSkyLow));
  if (!a.thumb) for (int n : {36, 48, 60, 72, 84}) wire(c, a, S, n, .07f, !a.under);
  if (!a.under) {
    if (!a.thumb) for (int n : {48, 55, 60, 64}) wire(c, a, S, n, .16f, false);
    birds(c, resting(v, S), withAlpha(kBird, .85f));
  }
  if (a.thumb) return;
  // the ground: from flying free to sitting on the chord
  if (!ui::flatLook()) c->drawRect(SkRect::MakeLTRB(0, S.base, z.width(), z.height()), fill(kLand));
  else hline(c, S.base, 0, z.width(), stroke(white(.1f), 1));
  const float y = S.base + 11, x = S.t0() + (S.t1() - S.t0()) * (float)v("tog", 100) / 100;
  text(c, a, "Free", 10, y + 3, white(.55f), 9);
  text(c, a, "On the chord", z.width() - 8, y + 3, white(.55f), 9, 2);
  hline(c, y, S.t0(), S.t1(), stroke(white(.22f), 1.5f));
  hline(c, y, S.t0(), x, stroke(a.col, 1.5f));
}
struct Flown { std::vector<SkPoint> was; double t = 0; std::vector<float> lean; };
void skyMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the engine's own flock: every bird where its tone is
  V v{a.d, a.s};
  const Heard& H = *a.heard;
  const Sky S(z);
  std::vector<float> told;  // names that would stand on each other: the newest keeps its place
  for (auto n = H.notes.rbegin(); n != H.notes.rend(); ++n) {
    const float l = (float)clampd(n->held() ? 1 : 1 - (H.now - n->off) / .5, 0, 1), y = S.y(n->pitch);
    if (l <= 0) continue;
    const bool room = std::none_of(told.begin(), told.end(), [y](float q) { return std::fabs(q - y) < 9; });
    wire(c, a, S, n->pitch, .1f + .32f * l, room);
    if (room) told.push_back(y);
  }
  if (H.report.empty()) { birds(c, resting(v, S), withAlpha(kBird, .85f)); return; }
  const double r0 = H.rep(0);
  const int n = (int)clampd(std::floor(r0), 0, 63);
  const float loud = (float)clampd((r0 - std::floor(r0)) * 2, 0, 1);
  if (!H.kept) H.kept = std::make_shared<Flown>();
  Flown& K = *std::static_pointer_cast<Flown>(H.kept);
  const float dt = (float)std::max(1e-3, H.now - K.t);
  K.t = H.now;
  K.lean.resize(64);
  std::vector<Bird> o;
  std::vector<SkPoint> at;
  for (int i = 0; i < n; ++i) {
    const long q = std::lround(H.rep((size_t)i + 1));
    const SkPoint p{S.x((double)(q / 4096) / 1023.5 - 1), S.y(60 + 24 * ((double)(q % 4096) / 1023.75 - 2))};
    if ((size_t)i < K.was.size()) K.lean[(size_t)i] += (float)(clampd((p.x() - K.was[(size_t)i].x()) / dt / 90, -1, 1) - K.lean[(size_t)i]) * .3f;
    at.push_back(p);
    const float rate = 7 + 5 * (float)al::flock::hash01((uint32_t)i + 300);
    o.push_back({p.x(), p.y(), K.lean[(size_t)i], (float)std::sin(H.now * rate + i * 2.4) * .8f, sizeOf(i)});
  }
  K.was = std::move(at);
  birds(c, o, withAlpha(kBird, .25f + .7f * std::sqrt(loud)));
  if (const double k = v("hk"); k > 0) hawk(c, S.x(v("hx") / 100), S.y(60 + v("hy")));
}
void skyHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Sky S(z);
  const double tog = v("tog", 100), rng = v("rng", 22);
  const float per = 100 / (S.t1() - S.t0());
  o.push_back(handle("tog", S.t0() + (float)tog / per, S.base + 11, kBird, "Together " + pct(tog), {"tog"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["tog"] = clampd(std::round(tog + q.x() * per), 0, 100); }));
  const float mid = S.y(60), one = S.y(60) - S.y(61);
  o.push_back(handle("rng", 12, mid - (float)rng * one, kWarm, fmt("Sky %.0f st", rng), {"rng"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["rng"] = clampd(std::round(rng - q.y() / one), 1, 48); }));
}
bool skyPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {  // the mouse is the hawk while it is held
  const Sky S(z);
  if (p.y() > S.base) return false;
  const double was = V{d, s}("hk");
  held = handle("hawk", p.x(), p.y(), kWarm, "Hawk", {"hx", "hy", "hk"}, [S](DeviceState& s, SkPoint q, SkPoint) {
    s.v["hx"] = std::round(S.u(q.x()) * 100);
    s.v["hy"] = clampd(std::round(S.st(q.y()) - 60), -36, 36);
    s.v["hk"] = 100;
  });
  held.now = true;
  held.letGo = [was](DeviceState& s) { s.v["hk"] = was; };
  return true;
}
double skyTail(const DeviceDef& d, const DeviceState& s) { return std::min(12., V{d, s}("rel", 1.8) * 1.2); }


// ================================================================================================= Butterfly: the path itself, from where the cycle begins
constexpr SkColor kFlyGround = 0xff160d1c, kFlyInk = 0xffffd3ea;  // colour: the glow of the path, the same picture in every theme (the ground goes through wellGround)
namespace ch = al::chaos;
using Flight = ch::State<double>;

struct Air {                                            // where the path stands in the picture
  float w, h, base, cx, cy, r;
  bool hangs;                                           // the pendulum hangs down, the others stand up
  Air(SkSize z, int path) : w(z.width()), h(z.height()), base(z.height() - 22), cx(w / 2), cy(base / 2 + 2), r(std::min(w * .4f, base * .43f)), hangs(path == ch::Pendulum) {}
  SkPoint at(double u, double v) const { return {cx + (float)u * r * 1.12f, cy + (float)(hangs ? v : -v) * r}; }
  float t0() const { return 58; }
  float t1() const { return w - 40; }
};
int pathOf(const V& v) { const std::string p = v.text("path", "fly"); return p == "spiral" ? 1 : p == "pend" ? 2 : 0; }
int turnsOf(const V& v) { return (int)clampd(std::atoi(v.text("turns", "1").c_str()), 1, 6); }
template <int P> void flyOn(SkPathBuilder& b, const Air& A, Flight s, int turns, const ch::Climate& c, Flight* end) {
  const int n = turns * 56;
  const double k = c.k, sc = c.scale, dt = c.turn / 56;
  for (int i = 0; i <= n; ++i) {
    double u, v;
    ch::seen<P, double>(s, k, sc, u, v);
    if (!(std::fabs(u) + std::fabs(v) < 20)) break;     // it flew away
    const SkPoint q = A.at(u, v);
    if (i) b.lineTo(q); else b.moveTo(q);
    if (i < n) s = ch::rk4<P, double>(s, dt, k);
  }
  if (end) *end = s;
}
SkPath flight(const Air& A, int path, const Flight& from, int turns, double heat, Flight* end = nullptr) {
  SkPathBuilder b;
  const ch::Climate c = ch::climate(path, heat);
  if (path == 0) flyOn<0>(b, A, from, turns, c, end);
  else if (path == 1) flyOn<1>(b, A, from, turns, c, end);
  else flyOn<2>(b, A, from, turns, c, end);
  return b.detach();
}
Flight startOf(int path, double place, double heat) {
  const ch::State<float> s = ch::Places::get().start(path, place, ch::climate(path, heat));
  return {s.a, s.b, s.c, s.d};
}
SkPoint seenAt(const Air& A, int path, const Flight& s, double heat) {
  const ch::Climate c = ch::climate(path, heat);
  const double k = c.k, sc = c.scale;
  double u, v;
  if (path == 0) ch::seen<0, double>(s, k, sc, u, v);
  else if (path == 1) ch::seen<1, double>(s, k, sc, u, v);
  else ch::seen<2, double>(s, k, sc, u, v);
  return A.at(u, v);
}
SkPoint earAt(const Air& A, double view, double off) {  // the side the path is heard from, always round by the bottom (the opposite side hears the same, upside down)
  const double t = (view + off) * 3.14159265;
  return {A.cx + (A.hangs ? 1 : -1) * (float)std::cos(t) * A.r * 1.28f, A.cy + (float)std::sin(t) * A.r * 1.08f};
}
void pendulum(SkCanvas* c, const Air& A, const Flight& s, float alpha) {
  const SkPoint o = A.at(0, 0), m = A.at(.5 * std::sin(s.a), .5 * std::cos(s.a)), e = A.at(.5 * (std::sin(s.a) + std::sin(s.b)), .5 * (std::cos(s.a) + std::cos(s.b)));
  SkPaint p = stroke(white(alpha), 2);
  p.setStrokeCap(SkPaint::kRound_Cap);
  c->drawLine(o, m, p);
  c->drawLine(m, e, p);
  c->drawCircle(o, 2.5f, fill(white(alpha)));
  c->drawCircle(m, 4, fill(white(alpha)));
}
void glowing(SkCanvas* c, const SkPath& p, SkColor col, float alpha) {  // two strokes in place of a blur
  c->drawPath(p, stroke(withAlpha(col, alpha * .18f), 5));
  c->drawPath(p, stroke(withAlpha(ui::mix(col, kFlyInk, .35f), alpha), 1.4f));
}
void flyPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const int path = pathOf(v), turns = turnsOf(v);
  const Air A(z, path);
  const double heat = v("heat", 40) / 100, place = v("place", 20) / 100, chaos = v("chaos") / 100;
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kFlyGround)));
  // the sky it can fly in: twelve turns of the free path
  const SkPath all = memo<SkPath>(fmt("bfly|%d|%.3f|%.0f|%.0f", path, heat, z.width(), z.height()), [&] { return flight(A, path, startOf(path, 0, heat), 12, heat); });
  c->drawPath(all, stroke(withAlpha(a.col, a.thumb ? .2f : .13f), 1));
  const Flight s0 = startOf(path, place, heat);
  if (!a.under) {                                       // what one cycle of the note flies, and what the next ones make of it
    const double loose = std::pow(chaos, 1.6);
    Flight s = s0, e{};
    std::vector<SkPath> rounds;
    for (int i = 0; i < (loose > 0 ? 6 : 1); ++i) {
      rounds.push_back(flight(A, path, s, turns, heat, &e));
      auto pull = [&](double q, double w) { const double g = (q - w) * loose; return std::isfinite(g) && std::fabs(g) < 1e3 ? w + g : w; };
      s = {pull(e.a, s0.a), pull(e.b, s0.b), pull(e.c, s0.c), pull(e.d, s0.d)};
    }
    for (size_t i = rounds.size(); i-- > 1;) c->drawPath(rounds[i], stroke(withAlpha(a.col, .42f - .055f * (float)i), 1));
    glowing(c, rounds[0], a.col, .95f);
    if (path == ch::Pendulum && !a.thumb) pendulum(c, A, s0, .5f);
  }
  if (a.thumb) return;
  // from both sides it is heard: left and right
  const double view = v("view") / 100, side = v("width", 40) / 100 * (v("uni", 1) > 1.5 ? .5 : .85) / 3.14159265;
  for (int q = -1; q <= 1; q += 2) {
    const SkPoint e = earAt(A, view, q * side);
    c->drawCircle(e, 2.5f, fill(white(.5f)));
    if (side > .03) text(c, a, q < 0 ? "R" : "L", e.x() + (e.x() - A.cx) * .06f, e.y() + (e.y() - A.cy) * .09f + 3, white(.5f), 9, 1);
  }
  const float y = A.base + 11, x = A.t0() + (A.t1() - A.t0()) * (float)chaos;
  hline(c, A.base, 0, z.width(), stroke(white(.1f), 1));
  text(c, a, "On the leash", 10 - 4, y + 3, white(.55f), 9);
  text(c, a, "Free", z.width() - 8, y + 3, white(.55f), 9, 2);
  hline(c, y, A.t0() + 8, A.t1(), stroke(white(.22f), 1.5f));
  hline(c, y, A.t0() + 8, std::max(A.t0() + 8, x), stroke(a.col, 1.5f));
}
struct Rounds { std::vector<std::pair<Flight, double>> was; double seen = -1; };
void flyMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the engine's own cycles: each path from where it really began
  const Heard& H = *a.heard;
  if (H.report.empty()) return;
  const int path = (int)clampd(H.rep(1), 0, 2), turns = (int)clampd(H.rep(2), 1, 6);
  const double heat = clampd(H.rep(3), 0, 1);
  const float loud = (float)clampd(H.rep(0), 0, 1);
  const Air A(z, path);
  if (!H.kept) H.kept = std::make_shared<Rounds>();
  Rounds& K = *std::static_pointer_cast<Rounds>(H.kept);
  const Flight s{H.rep(5), H.rep(6), H.rep(7), H.rep(8)};
  if (K.was.empty() || K.was.back().first.a != s.a || K.was.back().first.b != s.b) { K.was.push_back({s, H.now}); if (K.was.size() > 5) K.was.erase(K.was.begin()); }
  const float lit = .2f + .8f * std::sqrt(loud);
  for (size_t i = 0; i + 1 < K.was.size(); ++i) {
    const float old = (float)clampd(1 - (H.now - K.was[i + 1].second) / .25, 0, 1);
    if (old > .02f) c->drawPath(flight(A, path, K.was[i].first, turns, heat), stroke(withAlpha(a.col, .45f * old * lit), 1));
  }
  glowing(c, flight(A, path, s, turns, heat), a.col, lit);
  Flight now = s;                                       // a point that flies the same path slowly enough to see
  const double go = std::fmod(H.now * .55, 1.0) * turns;
  const int whole = (int)go;
  if (whole > 0) flight(A, path, s, whole, heat, &now);
  const ch::Climate cl = ch::climate(path, heat);
  const int n = (int)((go - whole) * 56);
  const double k = cl.k, dt = cl.turn / 56;
  for (int i = 0; i < n; ++i) now = path == 0 ? ch::rk4<0, double>(now, dt, k) : path == 1 ? ch::rk4<1, double>(now, dt, k) : ch::rk4<2, double>(now, dt, k);
  if (path == ch::Pendulum) pendulum(c, A, now, .3f + .5f * loud);
  const SkPoint p = seenAt(A, path, now, heat);
  if (p.isFinite()) c->drawCircle(p, 3.5f, fill(white(lit)));
}
void flyHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const int path = pathOf(v);
  const Air A(z, path);
  const double heat = v("heat", 40) / 100, place = v("place", 20), chaos = v("chaos"), view = v("view") / 100;
  const SkPoint p = seenAt(A, path, startOf(path, place / 100, heat), heat);
  o.push_back(handle("place", p.x(), p.y(), kFlyInk, "Place " + pct(place), {"place"}, [=](DeviceState& s, SkPoint q, SkPoint) {  // the nearest point of the path, rather one that isn't far along
    double best = 1e18, at = place;
    for (int i = 0; i <= 380; ++i) {
      const double t = i / 380.;
      const SkPoint e = seenAt(A, path, startOf(path, t, heat), heat) - q;
      const double far1 = e.x() * e.x() + e.y() * e.y() + 900 * std::fabs(t - place / 100);
      if (far1 < best) { best = far1; at = t * 100; }
    }
    s.v["place"] = std::round(at * 10) / 10;
  }));
  const float per = 100 / (A.t1() - A.t0() - 8);
  o.push_back(handle("chaos", A.t0() + 8 + (float)chaos / per, A.base + 11, kFlyInk, "Chaos " + pct(chaos), {"chaos"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["chaos"] = clampd(std::round(chaos + q.x() * per), 0, 100); }));
  const SkPoint e = earAt(A, view, 0);
  o.push_back(handle("view", e.x(), e.y(), kWarm, "View " + pct(view * 100), {"view"}, [=](DeviceState& s, SkPoint q, SkPoint) {
    double t = std::atan2((double)(q.y() - A.cy) / 1.08, (double)(q.x() - A.cx) * (A.hangs ? 1 : -1) / 1.28) / 3.14159265;
    if (t < 0) t += t < -.5 ? 1 : 0;
    s.v["view"] = std::round(clampd(t, 0, 1) * 100);
  }));
}
double flyTail(const DeviceDef& d, const DeviceState& s) { return std::min(12., V{d, s}("rel", .3) * 1.2); }


// ================================================================================================= Throat: a head cut open from the side, as wide everywhere as the tube that sounds
constexpr SkColor kHeadGround = 0xff150f14, kFlesh = 0xff5a3531, kInside = 0xff0d0709, kTongue = 0xfff08a7a, kTooth = 0xfff3efe8, kMoist = 0xffffd2ca;  // colour: flesh and teeth, the same picture in every theme (the ground goes through wellGround)
namespace tr = al::tract;

struct Head {
  float w, h, base, s, x0, y0;
  explicit Head(SkSize z) : w(z.width()), h(z.height()), base(z.height() - 22), s(std::min((base - 6), (z.width() - 30) * .94f)), x0(w / 2 - s * .56f), y0(4) {}
  SkPoint at(double x, double y) const { return {x0 + (float)x * s, y0 + (float)y * s}; }
  // the hard side of the tube: up the back of the throat, over the palate, to the upper lip; u 0..1 as the sections run. n: into the tube
  static void wall(double u, double& x, double& y, double& nx, double& ny) {
    if (u < .44) { x = .335 + .02 * std::sin(u * 7.1); y = .985 - u / .44 * .515; nx = 1; ny = 0; return; }
    const double t = std::min(1., (u - .44) / .5), th = 3.14159265 * (1 - .865 * t);
    x = .60 + .265 * std::cos(th); y = .47 - .265 * std::sin(th); nx = -std::cos(th); ny = std::sin(th);
    if (t > .8) { const double k = (t - .8) / .2; nx += (-.12 - nx) * k; ny += (.99 - ny) * k; }
    if (u > .94) { const double k = (u - .94) / .06; x += .055 * k; y += .012 * k; }
  }
  SkPoint up(double u) const { double x, y, a, b; wall(u, x, y, a, b); return at(x, y); }
  SkPoint low(double u, double cm) const { double x, y, a, b; wall(u, x, y, a, b); return at(x + a * cm * .072, y + b * cm * .072); }
  SkPoint tongue(double front, double open) const { return at(.47 + .27 * front, .43 + .19 * open); }
  float t0() const { return 40; }
  float t1() const { return w - 40; }
};
tr::Mouth mouthOf(const V& v) {
  tr::Mouth m;
  m.front = v("front", 20) / 100; m.open = v("open", 85) / 100; m.lips = v("lips", 55) / 100; m.tip = v("tip") / 100; m.nose = v("nose") / 100; m.squeeze = v("sqz") / 100;
  return m;
}
const char* vowelOf(double f1, double f2) {  // the nearest of ten measured vowels (Peterson and Barney), told by how far apart they sound
  static const struct { const char* n; double a, b; } W[] = {{"ee", 270, 2290}, {"i", 390, 1990}, {"e", 530, 1840}, {"a", 660, 1720}, {"ah", 730, 1090}, {"o", 570, 840}, {"u", 440, 1020}, {"oo", 300, 870}, {"uh", 640, 1190}, {"er", 490, 1350}};
  const char* o = "";
  double best = 1e9;
  for (const auto& q : W) { const double x = std::log2(f1 / q.a), y = std::log2(f2 / q.b), d = x * x + y * y; if (d < best) { best = d; o = q.n; } }
  return o;
}
void drawMouth(SkCanvas* c, const PicArgs& a, const Head& H, const tr::Mouth& m, double loud, double beat) {
  double w[tr::NS];
  tr::widths(m, w, tr::NS);
  const float s = H.s;
  // the head
  SkPathBuilder b;
  b.moveTo(H.at(.17, 1.02)).cubicTo(H.at(.17, .82), H.at(.02, .66), H.at(.05, .36)).cubicTo(H.at(.08, .04), H.at(.42, -.06), H.at(.70, .02)).cubicTo(H.at(.86, .06), H.at(.87, .14), H.at(.90, .22)).lineTo(H.at(.995, .335)).quadTo(H.at(1.0, .375), H.at(.93, .385));
  const SkPoint ul = H.up(1), ll = H.low(1, w[tr::NS - 1]);
  b.quadTo(ul.x() + s * .035f, ul.y() - s * .02f, ul.x(), ul.y()).lineTo(H.up(.9)).lineTo(H.low(.9, w[(int)(.9 * tr::NS)])).lineTo(ll);
  b.quadTo(ll.x() + s * .04f, ll.y() + s * .035f, ll.x() - s * .03f, ll.y() + s * .075f).cubicTo(ll.x() + s * .01f, ll.y() + s * .16f, ll.x() - s * .08f, ll.y() + s * .22f, ll.x() - s * .2f, ll.y() + s * .22f).cubicTo(H.at(.62, .88), H.at(.62, .94), H.at(.62, 1.02)).close();
  c->drawPath(b.detach(), fill(kFlesh));
  // the nose's own way, as open as the soft palate lets it be
  SkPathBuilder n;
  n.moveTo(H.at(.365, .43)).cubicTo(H.at(.36, .2), H.at(.55, .1), H.at(.78, .16)).cubicTo(H.at(.86, .19), H.at(.92, .28), H.at(.935, .335)).lineTo(H.at(.885, .338)).cubicTo(H.at(.84, .25), H.at(.7, .17), H.at(.6, .175)).cubicTo(H.at(.47, .18), H.at(.42, .26), H.at(.41, .33)).close();
  c->drawPath(n.detach(), fill(ui::mix(kFlesh, kInside, .35f + .65f * (float)m.nose)));
  // the tube: the hard side, and the soft side as far away as the tube is wide there
  SkPathBuilder t;
  constexpr int kN = 60;
  auto wide = [&w](double u) { const double q = clampd(u * tr::NS - .5, 0, tr::NS - 1.001); const int i = (int)q; return w[i] + (w[i + 1] - w[i]) * (q - i); };
  for (int i = 0; i <= kN; ++i) { const SkPoint p = H.up((double)i / kN); if (i) t.lineTo(p); else t.moveTo(p); }
  for (int i = kN; i >= 0; --i) t.lineTo(H.low((double)i / kN, wide((double)i / kN)));
  c->drawPath(t.close().detach(), fill(kInside));
  // the tongue lies on the soft side, from the root to the tip
  SkPathBuilder g;
  const SkPoint root = H.at(.5, .93);
  g.moveTo(root);
  for (int i = 8; i <= 53; ++i) g.lineTo(H.low((double)i / kN, wide((double)i / kN)));
  const SkPoint tip = H.low(53. / kN, wide(53. / kN));
  g.cubicTo(tip.x() + s * .02f, tip.y() + s * .05f, tip.x() - s * .1f, tip.y() + s * .1f, H.at(.66, .72).x(), std::max(H.at(.66, .72).y(), tip.y() + s * .06f)).quadTo(H.at(.54, .78), root).close();
  const SkPath tongue = g.detach();
  c->drawPath(tongue, fill(ui::mix(kTongue, kFlesh, .3f)));
  c->drawPath(tongue, stroke(withAlpha(kMoist, .35f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= kN; ++i) { const SkPoint q = H.up((double)i / kN); if (i) p.lineTo(q); else p.moveTo(q); }
  c->drawPath(p.detach(), stroke(withAlpha(kMoist, .4f), 1.2f));
  // the soft palate hangs down when the nose is open
  const SkPoint va = H.at(.47, .245), vb = H.at(.39 + .035 * m.nose, .37 + .07 * m.nose);
  SkPaint vp = stroke(ui::mix(kTongue, kFlesh, .45f), s * .026f);
  vp.setStrokeCap(SkPaint::kRound_Cap);
  c->drawLine(va, vb, vp);
  // teeth
  const SkPoint u1 = H.up(.915), l1 = H.low(.915, wide(.915));
  c->drawRoundRect(SkRect::MakeXYWH(u1.x() - s * .014f, u1.y(), s * .028f, std::min(s * .05f, std::max(2.f, (l1.y() - u1.y()) * .45f))), 2, 2, fill(kTooth));
  c->drawRoundRect(SkRect::MakeXYWH(l1.x() - s * .014f, l1.y() - 1, s * .028f, s * .04f), 2, 2, fill(kTooth));
  // the folds, and what leaves the lips
  const float f = (float)(loud * std::sin(beat * 43) * 2);
  const SkPoint fl = H.up(.04), fr = H.low(.04, wide(.04));
  c->drawLine(fl.x(), fl.y() + f, fr.x(), fr.y() - f, stroke(kMoist, 2.5f));
  if (loud > .01) {
    const float mx = (ul.x() + ll.x()) / 2, my = (ul.y() + ll.y()) / 2;
    for (int i = 0; i < 3; ++i) {
      const float r = (float)std::fmod(beat * 38 + i * 20, 60);
      c->drawArc(SkRect::MakeLTRB(mx - 6 - r, my - 6 - r, mx + 6 + r, my + 6 + r), -32, 64, false, stroke(withAlpha(a.col, (1 - r / 60) * (float)std::min(1., loud * 1.6)), 2));
    }
  }
}
void mouthWords(SkCanvas* c, const PicArgs& a, const tr::Mouth& m, double cm, SkSize z) {
  double F[3] = {0, 0, 0};
  tr::Mouth q = m;
  q.lips = std::max(q.lips, .12);  // closed lips have no vowel
  const int n = tr::resonances(q, tr::kCm, F, 2);
  if (n < 2) return;
  text(c, a, a.heard && a.heard->rep(10) > .7 ? std::string(vowelOf(F[0], F[1])) + ", copied" : vowelOf(F[0], F[1]), 12, 26, white(.85f), 20);
  text(c, a, fmt("%.0f  %.0f Hz", F[0] * tr::kCm / cm, F[1] * tr::kCm / cm), 12, 40, white(.5f), 9);
  (void)z;
}
void throatPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Head H(z);
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kHeadGround)));
  if (!a.under) { c->save(); c->clipRect(SkRect::MakeWH(z.width(), a.thumb ? z.height() : H.base)); drawMouth(c, a, H, mouthOf(v), 0, 0); c->restore(); }
  if (a.thumb) return;
  const double cm = v("size", 16);
  if (!a.under) mouthWords(c, a, mouthOf(v), cm, z);
  const float y = H.base + 11, x = H.t0() + (H.t1() - H.t0()) * (float)(std::log(cm / 5) / std::log(10.));
  hline(c, H.base, 0, z.width(), stroke(white(.1f), 1));
  text(c, a, "Mouse", 6, y + 3, white(.55f), 9);
  text(c, a, "Giant", z.width() - 6, y + 3, white(.55f), 9, 2);
  hline(c, y, H.t0(), H.t1(), stroke(white(.22f), 1.5f));
  hline(c, y, H.t0(), x, stroke(a.col, 1.5f));
}
void throatMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the mouth as it stands in the engine
  V v{a.d, a.s};
  const Heard& E = *a.heard;
  const Head H(z);
  tr::Mouth m = mouthOf(v);
  double loud = 0, cm = v("size", 16);
  if (!E.report.empty()) {
    m.front = E.rep(1); m.open = E.rep(2); m.lips = E.rep(3); m.tip = E.rep(4); m.nose = E.rep(5); m.squeeze = E.rep(6);
    loud = clampd(E.rep(0) * 4, 0, 1); cm = clampd(E.rep(7), 4, 60);
  }
  c->save();
  c->clipRect(SkRect::MakeWH(z.width(), H.base));
  drawMouth(c, a, H, m, loud, E.now);
  c->restore();
  mouthWords(c, a, m, cm, z);
}
void throatHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Head H(z);
  const tr::Mouth m = mouthOf(v);
  double w[tr::NS];
  tr::widths(m, w, tr::NS);
  const SkPoint t = H.tongue(m.front, m.open);
  o.push_back(handle("tongue", t.x(), t.y(), kTooth, "Tongue", {"front", "open"}, [H](DeviceState& s, SkPoint q, SkPoint) {
    s.v["front"] = clampd(std::round(((q.x() - H.x0) / H.s - .47) / .27 * 100), 0, 100);
    s.v["open"] = clampd(std::round(((q.y() - H.y0) / H.s - .43) / .19 * 100), 0, 100);
  }));
  const SkPoint l = H.low(1, w[tr::NS - 1]);
  const double lips = v("lips", 55), tip = v("tip"), nose = v("nose"), cm = v("size", 16);
  o.push_back(handle("lips", l.x() + 5, l.y() + 4, kMoist, "Lips " + pct(lips), {"lips"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["lips"] = clampd(std::round(lips + q.y() / H.s * 420), 0, 100); }));
  const SkPoint p = H.low(.86, w[(int)(.86 * tr::NS)]);
  o.push_back(handle("tip", p.x(), p.y(), kMoist, "Tongue tip " + pct(tip), {"tip"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["tip"] = clampd(std::round(tip + (1.2f * std::max(0.f, -q.x()) - q.y()) / H.s * 600), 0, 100); }));
  const SkPoint n = H.at(.39 + .035 * m.nose, .37 + .07 * m.nose);
  o.push_back(handle("nose", n.x(), n.y(), kMoist, "Nose " + pct(nose), {"nose"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["nose"] = clampd(std::round(nose + q.y() / H.s * 900), 0, 100); }));
  const float len = H.t1() - H.t0();
  o.push_back(handle("size", H.t0() + len * (float)(std::log(cm / 5) / std::log(10.)), H.base + 11, kTooth, fmt("Size %.1f cm", cm), {"size"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["size"] = clampd(std::round(cm * std::pow(10., q.x() / len) * 10) / 10, 5, 50); }));
}
double throatTail(const DeviceDef& d, const DeviceState& s) { return std::min(12., V{d, s}("rel", .25) * 1.2); }

}  // namespace

void addPics7(std::map<std::string, InstPic>& o) {
  InstPic& st = o["starl"];
  st.width = 360;
  st.paint = skyPaint;
  st.handles = skyHandles;
  st.press = skyPress;
  st.move = skyMove;
  st.tail = skyTail;

  InstPic& fl = o["bfly"];
  fl.width = 320;
  fl.paint = flyPaint;
  fl.handles = flyHandles;
  fl.move = flyMove;
  fl.tail = flyTail;

  InstPic& th = o["thrt"];
  th.width = 330;
  th.paint = throatPaint;
  th.handles = throatHandles;
  th.move = throatMove;
  th.tail = throatTail;
}

// the effect: the same head, and the same places to touch
void throatFxPic(std::map<std::string, InstPic>& o) {
  InstPic& th = o["thrt"];
  th.width = 330;
  th.paint = throatPaint;
  th.handles = throatHandles;
  th.move = throatMove;
  th.told = [](const std::vector<float>& r) { return !r.empty() && r[0] > 3e-4f; };
}

}  // namespace fn::dev
