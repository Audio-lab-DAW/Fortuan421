// Fortuan Native: the own pictures of group G5, the creative instruments (25 Dec 2026; see inst_pics.h): Starlings.
#include <array>

#include "core/note_name.h"
#include "devices/inst_pics_kit.h"
#include "../engine/core/flock.h"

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

}  // namespace

void addPics7(std::map<std::string, InstPic>& o) {
  InstPic& st = o["starl"];
  st.width = 360;
  st.paint = skyPaint;
  st.handles = skyHandles;
  st.press = skyPress;
  st.move = skyMove;
  st.tail = skyTail;
}

}  // namespace fn::dev
