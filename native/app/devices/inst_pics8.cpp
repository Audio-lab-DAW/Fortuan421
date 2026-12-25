// Fortuan Native: the own picture of Carousel (25 Dec 2026, Ilja's pick I1; see inst_pics.h): the ring with its things standing on it, as
// high as their notes, and the pins that turn inside. The ring's tuning is the engine's own (engine/core/carou_tune.h).
#include <array>

#include "core/note_name.h"
#include "devices/inst_pics_kit.h"
#include "../engine/core/carou_tune.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr SkColor kWheelGround = 0xff18120e, kWheelInk = 0xffffe6cc, kPinInk = 0xffffffff;  // colour: a dim workshop and what the light falls on, the same picture in every theme (the ground goes through wellGround)
constexpr int kMost = al::carou::kPlaces, kArms = 5;
constexpr double kRound = 6.283185307;
enum Stuff { String, Comb, Bell, Wood, Skin, Glass };

struct Ring {                                           // where everything stands: a ring seen from a little above
  float w, h, base, cx, cy, rx, ry;
  int places;
  explicit Ring(SkSize z, int s) : w(z.width()), h(z.height()), base(z.height() - 22), cx(w / 2), cy(base * .7f), rx(std::min(w * .42f, base * 1.05f)), ry(base * .17f), places(s) {}
  // place p (0 .. places) goes round as it does for the ear: right first, the front is nearest. The bit more than the middle keeps front and back from hiding each other
  double turn(double p) const { return (p + .625) / places * kRound; }
  SkPoint foot(double p, float r = 1) const { return {cx + (float)std::sin(turn(p)) * rx * r, cy + (float)std::cos(turn(p)) * ry * r}; }
  float size(double p) const { return 1 + .16f * (float)std::cos(turn(p)); }   // what stands in front is larger
  float tall() const { return base * .47f; }
  float t0() const { return 52; }
  float t1() const { return w - 48; }
};
struct Tuning {                                         // the note of every place before it is tuned by hand (0: none), and how far it is tuned
  std::array<int, kMost> note{}, by{};
  int low = 48, span = 24;
  bool empty(int i) const { return note[(size_t)i] <= 0 || by[(size_t)i] < -12; }
  int heard(int i) const { return note[(size_t)i] + by[(size_t)i]; }
  float up(int i) const { return (float)clampd(.34 + .66 * (heard(i) - low) / span, .1, 1.12); }  // of Ring::tall
};
int placesOf(const V& v) { return (int)clampd(std::lround(v("strs", 8)), 3, kMost); }
int pinsOf(const V& v) { return (int)clampd(std::lround(v("pins", 2)), 1, kArms); }
Stuff stuffOf(const V& v, int i) {
  auto is = [&](const std::string& s) { return s == "comb" ? Comb : s == "bell" ? Bell : s == "wood" ? Wood : s == "skin" ? Skin : s == "glass" ? Glass : String; };
  const std::string b = v.text("mat2", "same");
  return is((i & 1) && b != "same" ? b : v.text("mat", "string"));
}
std::string dialOf(int i) { return "s" + std::to_string(i + 1); }
// what the notes hang on: while these stay, the picture may go on showing the notes that were played last
std::string tuningKey(const V& v) { return fmt("%d|%d|", placesOf(v), (int)std::lround(v("reach", 2))) + v.text("tun", "pentmin") + "|" + v.text("ord", "up") + "|" + v.text("fill", "all"); }
struct Last { std::string key; std::array<int, kMost> note{}; };
std::map<std::string, Last>& lasts() { static std::map<std::string, Last> m; return m; }
Tuning tuningOf(const V& v) {
  Tuning T;
  const int n = placesOf(v);
  for (int i = 0; i < n; ++i) T.by[(size_t)i] = (int)std::lround(v(dialOf(i).c_str()));
  const auto it = lasts().find(v.s.id);
  if (it != lasts().end() && it->second.key == tuningKey(v)) T.note = it->second.note;
  else {                                                // nothing was played yet: C3 alone, or a chord where every key has its own place
    const int tun = al::carou::tuningOf(v.text("tun", "pentmin").c_str()), ord = al::carou::orderOf(v.text("ord", "up").c_str()), reach = 12 * (int)std::lround(v("reach", 2));
    if (v.text("fill", "all") == "keys") {
      static const int kCall[3] = {48, 55, 64};
      for (int i = 0; i < 3; ++i) T.note[(size_t)(n > 3 ? i * n / 3 : i)] = kCall[al::carou::seat(ord, i, 3)];
    } else for (int i = 0; i < n; ++i) T.note[(size_t)i] = 48 + al::carou::ofOne(tun, al::carou::seat(ord, i, n), reach);
  }
  int lo = 999, hi = 0;
  for (int q : T.note) if (q > 0) { lo = std::min(lo, q); hi = std::max(hi, q); }
  if (hi > 0) { T.low = lo; T.span = std::max(24, hi - lo); }
  return T;
}

// one thing of the ring: its post, and what stands on it. loud 0..1: how much it swings now
void thing(SkCanvas* c, const Ring& R, int i, Stuff what, float up, SkColor col, float loud, double now, bool thumb) {
  const SkPoint f = R.foot(i);
  const float s = R.size(i), y = f.y() - R.tall() * up * s, lit = std::min(1.f, .55f + .3f * (s - .84f) / .32f + loud);
  const SkColor ink = withAlpha(ui::mix(col, kWheelInk, std::min(1.f, .25f + .9f * loud)), lit);
  const float sway = loud > .02f ? 3.6f * std::sqrt(loud) : 0;
  if (what == String) {
    if (sway > .3f) {                                   // the room it swings in, and where it is just now
      SkPathBuilder b;
      const float m = (f.y() + y) / 2;
      b.moveTo(f.x(), f.y()).quadTo(f.x() - 2 * sway, m, f.x(), y).quadTo(f.x() + 2 * sway, m, f.x(), f.y()).close();
      c->drawPath(b.detach(), fill(withAlpha(col, .34f)));
      SkPathBuilder l;
      l.moveTo(f.x(), f.y()).quadTo(f.x() + 2 * sway * (float)std::sin(now * 41 + i * 1.7), m, f.x(), y);
      c->drawPath(l.detach(), stroke(ink, 1.5f * s));
    } else c->drawLine(f.x(), f.y(), f.x(), y, stroke(ink, 1.5f * s));
    c->drawCircle(f.x(), y, 2.6f * s, fill(ink));
  } else {
    const float x = f.x() + (what == Comb ? sway * .6f * (float)std::sin(now * 47 + i) : 0), k = (thumb ? 1.25f : 1) * s;
    if (loud > .02f) c->drawCircle(x, y, (8 + 7 * std::sqrt(loud)) * k, fill(withAlpha(col, .22f * std::sqrt(loud))));
    if (what == Comb) {                                 // a steel tooth
      SkPathBuilder b;
      b.moveTo(f.x() - 2.6f * k, f.y()).lineTo(x - 2.6f * k, y).lineTo(x + 2.6f * k, y).lineTo(f.x() + 2.6f * k, f.y()).close();
      c->drawPath(b.detach(), fill(ink));
    } else {
      c->drawLine(f.x(), f.y(), f.x(), y, stroke(withAlpha(col, .45f * lit), 1.2f));
      if (what == Bell) {
        SkPathBuilder b;
        b.moveTo(x - 6.5f * k, y + 5 * k).quadTo(x - 4 * k, y + 2 * k, x - 3.6f * k, y - 2 * k).quadTo(x, y - 9 * k, x + 3.6f * k, y - 2 * k).quadTo(x + 4 * k, y + 2 * k, x + 6.5f * k, y + 5 * k).close();
        c->drawPath(b.detach(), fill(ink));
        c->drawCircle(x, y + 6.4f * k, 1.6f * k, fill(ink));
      } else if (what == Wood) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x - 8 * k, y - 2.6f * k, 16 * k, 5.2f * k), 2, 2), fill(ink));
      else if (what == Skin) {
        c->drawRect(SkRect::MakeXYWH(x - 7 * k, y, 14 * k, 6 * k), fill(withAlpha(ui::mix(col, wellGround(kWheelGround), .45f), lit)));
        c->drawOval(SkRect::MakeXYWH(x - 7 * k, y + 3.2f * k, 14 * k, 5.6f * k), fill(withAlpha(ui::mix(col, wellGround(kWheelGround), .45f), lit)));
        c->drawOval(SkRect::MakeXYWH(x - 7 * k, y - 2.8f * k, 14 * k, 5.6f * k), fill(ink));
      } else {                                          // a glass: its bowl, open above
        SkPathBuilder b;
        b.moveTo(x - 5.5f * k, y - 5 * k).quadTo(x - 6 * k, y + 5 * k, x, y + 5.5f * k).quadTo(x + 6 * k, y + 5 * k, x + 5.5f * k, y - 5 * k);
        const SkPath p = b.detach();
        c->drawPath(p, fill(withAlpha(col, .28f * lit)));
        c->drawPath(p, stroke(ink, 1.4f));
        c->drawOval(SkRect::MakeXYWH(x - 5.5f * k, y - 6.4f * k, 11 * k, 2.8f * k), stroke(ink, 1));
      }
    }
  }
}
struct Now {                                            // what the ring does: standing still, or as the engine tells it
  int pins = 2;
  float rosin = 0;
  std::array<double, kArms> at{};
  std::array<float, kMost> loud{}, up{};
};
void wheel(SkCanvas* c, const PicArgs& a, const V& v, const Ring& R, const Tuning& T, const Now& N, double now) {
  auto side = [&](bool front) {
    for (int i = 0; i < R.places; ++i) {
      if ((std::cos(R.turn(i)) > 0) != front) continue;
      const SkPoint f = R.foot(i);
      if (T.empty(i)) { c->drawCircle(f.x(), f.y(), 2.2f, stroke(withAlpha(a.col, .4f), 1)); continue; }
      thing(c, R, i, stuffOf(v, i), N.up[(size_t)i], a.col, N.loud[(size_t)i], now, a.thumb);
      if (front && !a.thumb) text(c, a, noteName(T.heard(i)), f.x(), f.y() + 11, withAlpha(kWheelInk, .5f + .5f * std::min(1.f, 2 * N.loud[(size_t)i])), 9, 1);
    }
  };
  side(false);
  // the works: an arm for every pin, and the rosin that melts them into one
  if (N.rosin > .02f) c->drawOval(SkRect::MakeLTRB(R.cx - R.rx * .9f, R.cy - R.ry * .9f, R.cx + R.rx * .9f, R.cy + R.ry * .9f), fill(withAlpha(a.col, .2f * N.rosin)));
  SkPaint arm = stroke(withAlpha(ui::mix(a.col, kWheelInk, .4f), .85f), 2.2f);
  arm.setStrokeCap(SkPaint::kRound_Cap);
  for (int q = 0; q < N.pins; ++q) {
    const SkPoint e = R.foot(N.at[(size_t)q], .92f);
    c->drawLine(R.cx, R.cy, e.x(), e.y(), arm);
    c->drawCircle(e, 3.4f - .3f * (float)q, fill(kPinInk));
  }
  c->drawOval(SkRect::MakeLTRB(R.cx - 9, R.cy - 4.5f, R.cx + 9, R.cy + 4.5f), fill(a.col));
  side(true);
}
Now still(const V& v, const Ring& R, const Tuning& T) {
  Now N;
  N.pins = pinsOf(v);
  N.rosin = (float)v("rub") / 100;
  const int gap = (int)std::lround(v("gap", 3));
  for (int q = 0; q < kArms; ++q) N.at[(size_t)q] = (q * gap) % R.places;
  for (int i = 0; i < R.places; ++i) N.up[(size_t)i] = T.up(i);
  return N;
}
double slowness(double turn) { return clampd(std::log(turn / .05) / std::log(64 / .05), 0, 1); }
double turning(const V& v) {                            // rounds a bar: Turn's, or as One step has it
  const double beats = noteBeats(v.text("step", "off"));
  return beats > 0 ? 4 / (beats * placesOf(v)) : v("turn", .5);
}
double touches(const V& v) {                            // a beat, of every pin together
  double n = 0;
  for (int q = 0; q < pinsOf(v); ++q) n += turning(v) / 4 * placesOf(v) * v(fmt("r%d", q + 1).c_str(), 1) / (1 + std::lround(v(fmt("k%d", q + 1).c_str())));
  return n;
}
void wheelPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Ring R(z, placesOf(v));
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kWheelGround)));
  c->drawOval(SkRect::MakeLTRB(R.cx - R.rx, R.cy - R.ry, R.cx + R.rx, R.cy + R.ry), stroke(withAlpha(a.col, .55f), a.thumb ? 2 : 1.6f));
  if (!a.under) {
    const Tuning T = tuningOf(v);
    wheel(c, a, v, R, T, still(v, R, T), 0);
  }
  if (a.thumb) return;
  const float y = R.base + 11, x = R.t0() + (R.t1() - R.t0()) * (float)slowness(turning(v));
  hline(c, R.base, 0, z.width(), stroke(white(.1f), 1));
  text(c, a, "Plucks", 10, y + 3, white(.55f), 9);
  text(c, a, "Bows", z.width() - 10, y + 3, white(.55f), 9, 2);
  hline(c, y, R.t0(), R.t1(), stroke(white(.22f), 1.5f));
  hline(c, y, R.t0(), x, stroke(a.col, 1.5f));
}
struct Turned { std::array<float, kMost> up{}; int places = 0; };
void wheelMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the engine's own ring: who rings, where every pin is
  V v{a.d, a.s};
  const Heard& H = *a.heard;
  const Ring R(z, placesOf(v));
  if (H.report.empty() || (int)std::lround(H.rep(0)) != R.places) { const Tuning T = tuningOf(v); wheel(c, a, v, R, T, still(v, R, T), 0); return; }
  Tuning T;
  Last L{tuningKey(v), {}};
  bool any = false;
  for (int i = 0; i < R.places; ++i) {
    T.by[(size_t)i] = (int)std::lround(v(dialOf(i).c_str()));
    const int n = (int)std::lround(H.rep(8 + (size_t)i));
    if (n > 0) { L.note[(size_t)i] = n - T.by[(size_t)i]; any = true; }
  }
  if (any) lasts()[a.s.id] = L;                         // after the last key it stays as it was played
  T = tuningOf(v);
  Now N;
  N.pins = (int)clampd(std::lround(H.rep(1)), 1, kArms);
  N.rosin = (float)clampd(H.rep(2), 0, 1);
  for (int q = 0; q < kArms; ++q) N.at[(size_t)q] = H.rep(3 + (size_t)q);
  if (!H.kept) H.kept = std::make_shared<Turned>();
  Turned& K = *std::static_pointer_cast<Turned>(H.kept);
  const bool fresh = K.places != R.places;
  K.places = R.places;
  for (int i = 0; i < R.places; ++i) {
    const float u = T.up(i);
    K.up[(size_t)i] = fresh ? u : K.up[(size_t)i] + (u - K.up[(size_t)i]) * .45f;   // a new chord: they slide there
    N.up[(size_t)i] = K.up[(size_t)i];
    N.loud[(size_t)i] = (float)clampd(H.rep(20 + (size_t)i), 0, 1);
  }
  wheel(c, a, v, R, T, N, H.now);
}
void wheelHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Ring R(z, placesOf(v));
  const Tuning T = tuningOf(v);
  const float per = 100 / (R.t1() - R.t0());
  const double turn = turning(v), at = slowness(turn), many = touches(v) * std::max(20., picTempo()) / 60, each = many / placesOf(v);
  const std::string step = v.text("step", "off"), says = each > 20 ? std::string("bows") : fmt(many < 10 ? "%.1f touches a second" : "%.0f touches a second", many);
  if (step != "off") {                                  // in time: the point goes from note to note, the slowest left
    static const char* const kStep[] = {"1/2", "1/4", "1/8 dotted", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32"};
    int n = 0;
    while (n < 7 && step != kStep[n]) ++n;
    o.push_back(handle("turn", R.t0() + (float)at * 100 / per, R.base + 11, kWheelInk, "One step " + step + ", " + says, {"c:step"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.s["step"] = kStep[(int)clampd(n + std::round(q.x() / 14), 0, 7)]; }));
  } else o.push_back(handle("turn", R.t0() + (float)at * 100 / per, R.base + 11, kWheelInk, fmt(turn < 10 ? "Turn %.2f, " : "Turn %.0f, ", turn) + says, {"turn"}, [=](DeviceState& s, SkPoint, SkPoint q) {
    const double t = .05 * std::pow(64 / .05, clampd(at + q.x() * per / 100, 0, 1));
    s.v["turn"] = t < 1 ? std::round(t * 100) / 100 : t < 10 ? std::round(t * 20) / 20 : std::round(t * 2) / 2;
  }));

  const double pins = pinsOf(v);
  o.push_back(handle("pins", R.cx, R.cy, kPinInk, fmt("Pins %.0f", pins), {"pins"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["pins"] = clampd(std::round(pins - q.y() / 14), 1, kArms); }));
  for (int i = 0; i < R.places; ++i) {                  // the nearest ones last, so they are taken first
    const SkPoint f = R.foot(i);
    const float one = R.tall() * R.size(i) * .66f / (float)T.span;
    const int by = T.by[(size_t)i];
    const bool none = T.empty(i);
    const std::string key = dialOf(i);
    if (T.note[(size_t)i] <= 0) continue;               // no key stands here
    PicHandle h = handle(key, f.x(), none ? f.y() : f.y() - R.tall() * T.up(i) * R.size(i), kWheelInk, fmt("Place %d: ", i + 1) + (none ? std::string("empty") : noteName(T.heard(i)) + (by ? fmt(" (%+d)", by) : std::string())), {key},
                         [=](DeviceState& s, SkPoint, SkPoint q) { s.v[key] = clampd(std::round(by - q.y() / one), -13, 12); });
    o.push_back(std::move(h));
  }
}
double wheelTail(const DeviceDef& d, const DeviceState& s) { return std::min(12., V{d, s}("rel", .6) * 1.2); }
}  // namespace

void addPics8(std::map<std::string, InstPic>& o) {
  InstPic& w = o["carou"];
  w.width = 340;
  w.paint = wheelPaint;
  w.handles = wheelHandles;
  w.move = wheelMove;
  w.tail = wheelTail;
}

}  // namespace fn::dev
