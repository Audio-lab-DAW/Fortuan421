// Fortuan Native: Serpent's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics2.cpp).
// Left the loop: a snake that bites its own tail. The sound goes in at the head, runs back through the body and is bitten again
// at the tail; while it passes, every part of the body is lit as loud as the sound that is there now. Pull the head for Bite
// (the mouth opens), a click on it is Hold (the mouth is shut). The dot on the track round the snake is the length of a lap.
// Right: what is left of a sound after each lap, how far it has climbed or fallen, how dark and how rough it is by then; pull
// its last lap up or down for Climb. The line below names the effects inside the loop; a click opens them.
#include <algorithm>
#include <cmath>

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr int kParts = 48, kLaps = 8;
constexpr float kPi = 3.14159265f;
const char* const kLapNames[] = {"1/32", "1/16", "1/8 triplet", "1/8", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2", "1/1"};
const double kLapBeats[] = {.125, .25, 1. / 3, .5, .75, 2. / 3, 1, 1.5, 2, 4};

struct Snake {
  SkSize z;
  SkPoint c;
  float R, track;       // the body's radius, and the track's round it
  double bite, climb, step, venom, shade, ms;
  std::string lap;
  int note = 0, name = -1;
  bool hold;
  Snake(const DeviceDef& d, const DeviceState& st, SkSize z) : z(z) {
    const V v{d, st};
    bite = clampd(v("bite", 70) / 100, 0, 1.1); climb = clampd(v("climb"), -200, 200); step = clampd(v("step"), -12, 12);
    venom = clampd(v("venom", 30) / 100, 0, 1); shade = clampd(v("shade", 40) / 100, 0, 1);
    lap = v.text("lap", "free"); hold = v.text("hold", "") == "1" || v.text("hold", "") == "true";
    note = (int)std::lround(v("note", 45)); ms = clampd(v("len", 180), 1, 2000);
    for (int i = 0; i < 10; ++i) if (lap == kLapNames[i]) { name = i; ms = kLapBeats[i] * beatSecs() * 1000; }
    if (lap == "note") ms = 1000 / hzOf(note);
    c = {104, (z.height() - 18) / 2 + 2};
    R = std::min(70.f, (z.height() - 18) / 2 - 24); track = R + 17;
  }
  // where along the body: 0 the head, 1 the tail; the head stands at the top and looks to the right, the body goes back round
  static float angle(float u) { return -kPi / 2 - .16f - u * (2 * kPi - .34f); }
  SkPoint at(float u, float r) const { return c + SkPoint{std::cos(angle(u)), std::sin(angle(u))} * r; }
  float thick(float u) const { return 8.5f * (1 - .72f * u * u) * (u < .05f ? .8f + 4 * u : 1); }
  // the lap's dot on its track: 0..1 from the top clockwise
  double turn() const {
    if (lap == "note") return (note - 28) / 68.;
    if (name >= 0) return name / 9.;
    return std::log(ms) / std::log(2000.);
  }
  static float dotAngle(double t) { return -kPi / 2 + .35f + (float)clampd(t, 0, 1) * (2 * kPi - .7f); }
  SkPoint dot() const { const float a = dotAngle(turn()); return c + SkPoint{std::cos(a), std::sin(a)} * track; }
  std::string says() const { return lap == "note" ? noteName(note) : name >= 0 ? (lap == "1/1" ? std::string("1 bar") : lap) : msText(ms / 1000); }
  SkPoint head() const { return at(0, R); }
  // the laps
  float lx(int k) const { return 206 + k * 11.5f; }
  float base() const { return z.height() - 18 - 38; }
  double left(int k) const { return hold ? 1 : std::pow(std::min(1., bite), k); }
  float rise(int k) const {  // up and down go by the root: 5 Hz can be seen, 200 Hz fit
    const double m = climb / 200 + step / 12, a = std::sqrt(std::min(1., std::fabs(m)));
    return (float)(std::copysign(a, m) * k / (kLaps - 1) * 34);
  }
};

fm::Value insideOf(const DeviceState& s) {
  auto it = s.nest.find("ch");
  return it != s.nest.end() && it->second.isArr() && it->second.size() ? it->second.at(0).get("fx") : fm::Value();
}

// the body from part a to part b, as one shape
SkPath body(const Snake& G, float a, float b, float extra = 0) {
  SkPathBuilder p;
  const int n = std::max(2, (int)std::ceil((b - a) * 64));
  for (int i = 0; i <= n; ++i) { const float u = a + (b - a) * i / n; const SkPoint q = G.at(u, G.R + G.thick(u) + extra); i ? p.lineTo(q) : p.moveTo(q); }
  for (int i = n; i >= 0; --i) { const float u = a + (b - a) * i / n; p.lineTo(G.at(u, G.R - G.thick(u) - extra)); }
  return p.close().detach();
}

void head(SkCanvas* c, const Snake& G, SkColor col) {
  const SkPoint h = G.head();
  c->save();
  c->translate(h.x(), h.y());
  c->rotate(8);
  const float open = G.hold ? 1 : 3 + 21 * (float)(G.bite / 1.1);  // degrees each jaw is open
  for (int s : {-1, 1}) {
    c->save();
    c->rotate(s * open);
    SkPathBuilder j;
    j.moveTo(-6, 0).lineTo(24, 0).cubicTo(23, s * 6.f, 13, s * 11.f, 2, s * 10.f).cubicTo(-4, s * 9.5f, -7, s * 6.f, -6, 0).close();
    c->drawPath(j.detach(), fill(col));
    if (!G.hold) c->drawPath(SkPathBuilder().moveTo(16, 0).lineTo(20.5f, 0).lineTo(18.5f, -s * 4.5f).close().detach(), fill(white(.9f)));
    if (s < 0) c->drawCircle(7, -5.5f, 1.9f, fill(flatPage(SkColorSetARGB(235, 12, 13, 16))));
    c->restore();
  }
  c->restore();
}

void snakePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Snake G(a.d, a.s, z);
  const float dim = a.under ? .45f : 1;
  // the track of the lap's length
  c->drawArc(SkRect::MakeXYWH(G.c.x() - G.track, G.c.y() - G.track, 2 * G.track, 2 * G.track), Snake::dotAngle(0) * 180 / kPi, 360 - .7f * 180 / kPi, false, stroke(white(.12f), 1));
  const int marks = G.lap == "note" ? 6 : G.name >= 0 ? 10 : 4;
  for (int i = 0; i < marks; ++i) {
    const double t = G.lap == "note" ? i * 12 / 68. + 8 / 68. : G.name >= 0 ? i / 9. : std::log(std::pow(10., i)) / std::log(2000.);
    const float q = Snake::dotAngle(t);
    const SkPoint e{std::cos(q), std::sin(q)};
    c->drawLine(G.c + e * (G.track - 2.5f), G.c + e * (G.track + 2.5f), stroke(white(.3f), 1));
  }
  // the body: darker towards the tail with Shade, rough with Venom
  for (int i = 0; i < 12; ++i) {
    const float u = i / 12.f;
    c->drawPath(body(G, u, u + 1 / 12.f + .002f), fill(withAlpha(a.col, dim * (.62f - .42f * (float)G.shade * u))));
  }
  if (G.venom > .02) {
    SkPathBuilder t;
    const float h = 1.5f + 6 * (float)G.venom;
    for (int i = 2; i < 46; ++i) {
      const float u = i / 48.f, w = .0075f;
      t.moveTo(G.at(u - w, G.R + G.thick(u - w) - .5f)).lineTo(G.at(u + w * .6f, G.R + G.thick(u) + h * (1 - .6f * u))).lineTo(G.at(u + w, G.R + G.thick(u + w) - .5f)).close();
    }
    c->drawPath(t.detach(), fill(withAlpha(a.col, dim * .7f)));
  }
  // the effects inside: a band round the body for each
  const fm::Value fx = insideOf(a.s);
  for (size_t i = 0; i < std::min<size_t>(fx.size(), 8); ++i) {
    const float u = .16f + .1f * (float)i;
    const DeviceDef* q = Catalog::get().fx(std::string(fx.at(i).get("type").str()));
    const bool on = !(fx.at(i).get("on").isBool() && !fx.at(i).get("on").boolean());
    c->drawPath(body(G, u, u + .035f, 2), fill(withAlpha(q ? q->color : a.col, on ? dim : .3f * dim)));
  }
  head(c, G, withAlpha(a.col, dim));
  // the middle: how long a lap is
  text(c, a, G.says(), G.c.x(), G.c.y() + 1, white(.92f), 15, 1, true);
  text(c, a, G.hold ? "held, for ever" : G.name >= 0 || G.lap == "note" ? msText(G.ms / 1000) + " per lap" : "per lap", G.c.x(), G.c.y() + 15, white(.55f), 9, 1);
  // what every lap does
  text(c, a, "Every lap", 206, 17, white(.55f), 9);
  for (int k = 0; k < kLaps; ++k) {
    const float h = std::max(1.5f, 52 * (float)G.left(k)), x = G.lx(k), y = G.base() - G.rise(k);
    const SkPaint p = fill(withAlpha(a.col, dim * (.95f - .7f * (float)(G.shade * k / (kLaps - 1)))));
    SkPathBuilder b;
    const float jag = (float)G.venom * std::min(1.f, .3f + k * .2f) * std::min(9.f, h * .4f);
    b.moveTo(x, y).lineTo(x, y - h + jag).lineTo(x + 2, y - h).lineTo(x + 4, y - h + jag).lineTo(x + 6, y - h).lineTo(x + 8, y - h + jag).lineTo(x + 8, y).close();
    c->drawPath(b.detach(), p);
  }
  c->drawLine(206, G.base() + .5f, 296, G.base() + .5f, stroke(white(.12f), 1));
  // below: what stands inside
  c->save();
  c->clipRect(SkRect::MakeLTRB(8, z.height() - 20, z.width() - 6, z.height()));
  if (!fx.size()) text(c, a, "Click: put effects inside the loop", 10, z.height() - 7, white(.5f), 9.5f);
  else {
    float x = 10 + text(c, a, "Inside", 10, z.height() - 7, white(.5f), 9.5f) + 6;
    for (size_t i = 0; i < fx.size(); ++i) {
      if (i) x += text(c, a, "\xE2\x80\xBA", x, z.height() - 7, white(.3f), 9.5f) + 4;
      const std::string ty(fx.at(i).get("type").str());
      const DeviceDef* q = Catalog::get().fx(ty);
      const bool on = !(fx.at(i).get("on").isBool() && !fx.at(i).get("on").boolean());
      x += text(c, a, q ? q->name : ty, x, z.height() - 7, on ? withAlpha(q ? q->color : a.col, .95f) : white(.3f), 9.5f, 0, true) + 4;
    }
  }
  c->restore();
}

void snakeMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& r = a.heard->report;
  if (r.size() < 5 + (size_t)kParts) return;
  const Snake G(a.d, a.s, z);
  std::vector<Drop> want;
  for (int i = 0; i < kParts; ++i) want.push_back({litOf(r[5 + (size_t)i]), 3});
  want.push_back({litOf(r[0]), 4});
  const std::vector<double>& v = falling(a, want);
  for (int i = 0; i < kParts; ++i) if (v[(size_t)i] > .03) c->drawPath(body(G, i / (float)kParts, (i + 1.1f) / kParts, -1.5f), fill(white(.85f * (float)v[(size_t)i])));
  head(c, G, a.col);
  if (v[kParts] > .03) {  // what goes in: the light in front of the mouth
    const SkPoint h = G.head();
    c->drawCircle(h.x() + 26, h.y() + 4, 2 + 4 * (float)v[kParts], fill(white(G.hold ? .25f : .8f)));
  }
  if (r[2] > .02f && r[2] < 1) liveDb(c, a, -20 * std::log10(1 - r[2]), 296, 17);  // what the loop has to give up to stay in bounds
}
bool snakeTold(const std::vector<float>& r) { return r.size() > 4 && (r[0] > kQuiet || r[3] > kQuiet); }

void snakeHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Snake G(d, st, z);
  const SkPoint h = G.head(), q = G.dot();
  PicHandle b = handle("bite", h.x() + 4, h.y(), SK_ColorWHITE, "Bite " + pct(G.bite * 100), {"bite"}, [G](DeviceState& s, SkPoint, SkPoint m) {
    s.v["bite"] = std::round(clampd(G.bite * 100 - m.y() * 1.1, 0, 110));
  });
  b.click = true;
  o.push_back(std::move(b));
  auto turned = [G](SkPoint p) {  // where on the track the pointer is
    double t = std::atan2(p.y() - G.c.y(), p.x() - G.c.x()) + kPi / 2;
    if (t < 0) t += 2 * kPi;
    return clampd((t - .35) / (2 * kPi - .7), 0, 1);
  };
  const std::string tag = "Lap " + G.says();
  if (G.name >= 0) o.push_back(handle("lap", q.x(), q.y(), d.color, tag, {"c:lap"}, [turned](DeviceState& s, SkPoint p, SkPoint) { s.s["lap"] = kLapNames[std::clamp((int)std::lround(turned(p) * 9), 0, 9)]; }));
  else if (G.lap == "note") o.push_back(handle("lap", q.x(), q.y(), d.color, tag, {"note"}, [turned](DeviceState& s, SkPoint p, SkPoint) { s.v["note"] = std::round(28 + 68 * turned(p)); }));
  else o.push_back(handle("lap", q.x(), q.y(), d.color, tag, {"len"}, [turned](DeviceState& s, SkPoint p, SkPoint) {
    const double ms = std::pow(2000., turned(p));
    s.v["len"] = clampd(ms < 10 ? std::round(ms * 100) / 100 : ms < 100 ? std::round(ms * 10) / 10 : std::round(ms), 1, 2000);
  }));
  o.push_back(handle("climb", G.lx(kLaps - 1) + 4, G.base() - G.rise(kLaps - 1), fxc::kSoft, "Climb " + fmt("%+.0f Hz", G.climb), {"climb"}, [G](DeviceState& s, SkPoint, SkPoint m) {
    const double at = std::copysign(std::sqrt(std::fabs(G.climb) / 200), G.climb) * 34 - m.y(), u = clampd(at / 34, -1, 1);
    s.v["climb"] = std::fabs(at) < 2 ? 0 : std::round(std::copysign(u * u, u) * 200);
  }));
}

bool snakeTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Snake G(d, s, z);
  if (SkPoint::Distance(p, G.head() + SkPoint{6, 0}) < 18) {
    s.s["hold"] = G.hold ? "0" : "1";
    keys.push_back("hold");
    return true;
  }
  const float r = SkPoint::Distance(p, G.c);
  if (p.y() < z.height() - 20 && !(r > G.R - 10 && r < G.R + 10)) return false;
  keys.push_back("open:rack");  // the effects inside: rest/serpent.cpp
  return true;
}
}  // namespace

void serpPics(std::map<std::string, InstPic>& o) {
  InstPic p{304, snakePaint, snakeHandles};
  p.tap = snakeTap;
  p.move = snakeMove;
  p.told = snakeTold;
  o["serp"] = p;
}
}  // namespace fn::dev
