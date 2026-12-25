// Fortuan Native: the pictures of Tide and Tide Notes (25 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp). The water is the
// engine's own (native/engine/core/water.h, dev_tide.h), so what is drawn is what is heard: from bank to bank the surface says how
// far down every band is turned (Filter), which way it leans (Pan, band by band) or where the boat floats (Pan, the whole sound).
// The thin line is the right side where it differs. Outside the banks lies the land: how loud the sound passes there. While sound
// passes the engine tells the water's time, the stones and how loud the bands are; at rest the water stands at its Start.
#include <algorithm>
#include <cmath>

#include "../../engine/core/water_plan.h"
#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"
#include "scene.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
namespace water = al::water;
constexpr double kDeepest = 72;       // dB, the lowest line of the picture
constexpr size_t kTime = 2, kBoat = 3, kStone = 4, kLevels = 28, kTide = 57;

struct TideBox {
  enum Mode { Filter, Pan, Boat } mode = Filter;
  float L = 8, R, T = 26, B;
  double amt, level, edge, waves, start, width, boat, lo, hi, land;
  std::string side;
  bool tuned = false;
  water::Swell swell;
  water::Stones stones;
  double time;

  TideBox(const V& v, SkSize z) : R(z.width() - 8), B(z.height() - 22) {
    const std::string m = v.text("mode", "filter");
    mode = m == "pan" ? Pan : m == "boat" ? Boat : Filter;
    side = v.text("st", "shift");
    amt = clampd(v("amt", 30), 0, kDeepest); level = clampd(v("level"), -100, 100) / 100; edge = clampd(v("edge", 30), 0, 100) / 100;
    waves = clampd(v("waves", 1.5), .25, 8); start = v("start") / 360; width = clampd(v("width", 40), 0, 100) / 100;
    boat = clampd(v("boat", 50), 0, 100) / 100; land = clampd(v("land"), -48, 6);
    lo = clampd(v("lo", 120), 20, 1000); hi = clampd(v("hi", 12000), 1500, 20000);
    tuned = v.text("src", "even") != "even";
    swell.waves = waves; swell.ripple = clampd(v("ripple", 30), 0, 100) / 100; swell.deep = clampd(v("deep", 50), 0, 100) / 100;
    swell.reflect = clampd(v("refl"), 0, 100) / 100;
    swell.most = mode == Boat ? 1e9 : std::max(8, std::atoi(v.text("bands", "24").c_str())) / 2.;
    swell.ready();
    time = start;
  }
  // what the engine tells: the water as it stands now
  void now(const Heard& h) {
    time = h.rep(kTime); boat = h.rep(kBoat, boat);
    for (int i = 0; i < water::Stones::kN; ++i) stones.s[i] = {h.rep(kStone + 3 * i), h.rep(kStone + 1 + 3 * i), h.rep(kStone + 2 + 3 * i)};
  }
  static double place(double hz) { return std::log(hz / 20) / std::log(1000.); }
  float hx(double hz) const { return L + (R - L) * (float)place(clampd(hz, 20, 20000)); }
  double hz(float x) const { return 20 * std::pow(1000., clampd((x - L) / (R - L), 0, 1)); }
  float wl() const { return mode == Boat ? L : hx(lo); }
  float wr() const { return mode == Boat ? R : hx(hi); }
  float x(double u) const { return wl() + (wr() - wl()) * (float)u; }
  double u(float px) const { return clampd((px - wl()) / std::max(1.f, wr() - wl()), 0, 1); }
  float y(double db) const { return T + (B - T) * (.08f + .92f * (float)std::pow(clampd(-db, 0, kDeepest) / kDeepest, .75)); }
  double db(float py) const { return -kDeepest * std::pow(clampd(((py - T) / (B - T) - .08) / .92, 0, 1), 1 / .75); }
  float middle() const { return (T + B) / 2; }
  double open(double at, double t) const { return water::open(swell.at(at, t) + stones.at(at, swell.reflect), level, edge); }
  // the height of the surface at a place, left or right side
  float surface(double at, bool right) const {
    double s = open(at, time);
    if (mode == Pan) return middle() - (B - T) * .46f * (float)((2 * s - 1) * width * (1 - std::pow(10, -amt / 20)));
    if (right) {
      if (mode == Boat || side == "shift") s = open(at, time + .5 * width);
      else if (side == "mirror") s += width * (open(1 - at, time) - s);
    }
    return y(-amt * (1 - s));
  }
  bool two() const { return mode != Pan && width > .004 && (mode == Boat || side != "weave"); }
  // the wave's lowest place, for the hand: as near the middle as there is one
  double trough() const {
    const double one = 1 / waves, first = (start + .5) * one;
    double best = first;
    for (int k = -9; k <= 9; ++k) if (std::fabs(first + k * one - .5) < std::fabs(best - .5)) best = first + k * one;
    return clampd(best, .08, .8);
  }
  float levelY() const { return middle() - (B - T) * .42f * (float)level; }
};

SkPathBuilder tideLine(const TideBox& M, bool right) {
  SkPathBuilder p;
  const int n = std::max(24, (int)((M.wr() - M.wl()) / 2));
  for (int i = 0; i <= n; ++i) {
    const double u = (double)i / n;
    if (i) p.lineTo(M.x(u), M.surface(u, right)); else p.moveTo(M.x(u), M.surface(u, right));
  }
  return p;
}

void tideWater(SkCanvas* c, const PicArgs& a, const TideBox& M) {
  const float foot = M.mode == TideBox::Pan ? M.middle() : M.B;
  area(c, tideLine(M, false), M.wl(), M.wr(), foot, fill(withAlpha(a.col, .22f)), stroke(a.col, 2));
  if (M.two()) c->drawPath(tideLine(M, true).detach(), stroke(withAlpha(a.col, .55f), 1.2f));
  if (M.mode == TideBox::Boat) {  // its hull sits on the left side's water, a mark on the right side's
    const float x = std::clamp(M.x(M.boat), M.L + 10, M.R - 10), y = M.surface(M.u(x), false);
    SkPathBuilder hull;
    hull.moveTo(x - 9, y - 4).lineTo(x + 9, y - 4).lineTo(x + 5, y + 2).lineTo(x - 5, y + 2).close();
    c->drawPath(hull.detach(), fill(SK_ColorWHITE));
    c->drawLine(x, y - 5, x, y - 15, stroke(SK_ColorWHITE, 1.4f));
    SkPathBuilder sail;
    sail.moveTo(x + 1.5f, y - 15).lineTo(x + 8, y - 6).lineTo(x + 1.5f, y - 6).close();
    c->drawPath(sail.detach(), fill(white(.8f)));
  }
}

void tidePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const TideBox M(v, z);
  const bool boat = M.mode == TideBox::Boat, pan = M.mode == TideBox::Pan;
  if (!boat) {
    for (double hz : {100., 1000., 10000.}) {
      vline(c, M.hx(hz), M.T, M.B, stroke(white(.05f), 1));
      text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.hx(hz), M.B + 12, white(.3f), 8, 1);
    }
    // the land on both sides: as high as it is loud
    const float top = M.land <= -47.9 ? M.B : M.y(std::min(0., M.land));
    for (const SkRect& r : {SkRect::MakeLTRB(M.L, top, M.wl(), M.B), SkRect::MakeLTRB(M.wr(), top, M.R, M.B)})
      if (r.width() > .5f && r.height() > .5f) c->drawRect(r, fill(white(.1f)));
    if (v.text("src", "even") == "key" && picKeyRoot() >= 0)  // the notes of the song's key along the bottom
      if (const int m = fm::scene::scaleBits(picKeyScale())) {
        const int bits = fm::scene::rot12(m, ((picKeyRoot() % 12) + 12) % 12);
        for (int n = 16; n < 136; ++n)
          if (const double f = hzOf(n); f > M.lo && f < M.hi && bits >> (n % 12) & 1) vline(c, M.hx(f), M.B - 5, M.B, stroke(withAlpha(kAmber, n % 12 == ((picKeyRoot() % 12) + 12) % 12 ? .95f : .4f), 1));
      }
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  if (pan) {
    hline(c, M.middle(), M.wl(), M.wr(), stroke(white(.12f), 1, true, 2, 3));
    text(c, a, "Left", M.wl() + 4, M.T + 9, white(.35f), 8);
    text(c, a, "Right", M.wl() + 4, M.B - 5, white(.35f), 8);
  } else if (M.amt > 0) {
    hline(c, M.y(-M.amt), M.wl(), M.wr(), stroke(white(.09f), 1, true, 2, 3));
  }
  const float w = text(c, a, pan ? "Leans with the water" : boat ? "Boat" : "Water", M.L, 13, a.col, 9.5f, 0, true);
  const std::string src = v.text("src", "even"), sync = v.text("sync", "1 bar");
  const auto hold = a.s.s.find("hold");
  std::string says = hold != a.s.s.end() && (hold->second == "1" || hold->second == "true") ? "still" : sync == "free" ? "a wave in " + msText(1 / std::max(.01, v("rate", .25))) : "a wave in " + sync;
  if (!boat) says += src == "key" ? ", song key" : src == "chords" ? ", chord lane" : src == "track" ? ", a track's notes" : "";
  text(c, a, says, M.L + w + 6, 13, white(.5f), 9);
  if (!a.under) tideWater(c, a, M);
}

void tideMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  TideBox M(V{a.d, a.s}, z);
  M.now(*a.heard);
  if (M.mode != TideBox::Boat) {  // how loud every place of the water still is
    const float w = (M.wr() - M.wl()) / 28;
    std::vector<Drop> now;
    for (size_t j = 0; j < 28; ++j) now.push_back({clampd((a.heard->rep(kLevels + j, -120) + 66) / 60, 0, 1), 2.4});
    const auto& lit = falling(a, now);
    for (size_t j = 0; j < 28; ++j)
      if (lit[j] > .01) {
        const float x = M.wl() + w * (float)j, h = (M.B - M.T) * .7f * (float)lit[j];
        c->drawRect(SkRect::MakeLTRB(x + 1, M.B - h, x + std::max(2.f, w - 1), M.B), fill(white(.16f)));
      }
  }
  tideWater(c, a, M);
  for (const auto& s : M.stones.s)  // where a stone fell just now
    if (s.amp > .02 && s.gone < .2) c->drawCircle(M.x(s.u), M.T + 5, 2.6f, fill(white((float)(1 - s.gone / .2))));
}
bool tideTold(const std::vector<float>& r) { return r.size() >= kTide && (r[0] > -70 || r[1] > -70); }

void tideHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const TideBox M(V{d, st}, z);
  auto whole = [](double q) { return std::round(q); };
  const bool boat = M.mode == TideBox::Boat;
  const double at = M.trough(), shut = std::max(.25, 1 - M.open(at, M.start));
  // in the wave's lowest place: down = deeper, along = where the water starts
  o.push_back(handle("wave", M.x(at), M.surface(at, false), d.color, fmt("Depth %.0f dB \xC2\xB7 Start %.0f\xC2\xB0", M.amt, M.start * 360), {"amt", "start"}, [M, whole, shut](DeviceState& s, SkPoint, SkPoint m) {
    if (M.mode == TideBox::Pan) s.v["amt"] = whole(clampd(M.amt + std::fabs(m.y()) * (m.y() > 0 ? .5 : -.5), 0, kDeepest));
    else s.v["amt"] = whole(clampd(-M.db(M.y(-M.amt * shut) + m.y()) / shut, 0, kDeepest));
    double t = std::fmod(M.start + m.x() / (M.wr() - M.wl()) * M.waves, 1.);
    s.v["start"] = whole((t < 0 ? t + 1 : t) * 360);
  }));
  PicHandle l = handle("level", M.x(.93), M.levelY(), kSoft, fmt("Water level %+.0f%% \xC2\xB7 ", M.level * 100) + fmt("%.2g waves", M.waves), {"level", "waves"}, [M, whole](DeviceState& s, SkPoint, SkPoint m) {
    s.v["level"] = whole(clampd(M.level - m.y() / ((M.B - M.T) * .42), -1, 1) * 100);
    s.v["waves"] = std::round(clampd(M.waves * std::pow(2., -m.x() / 40), .25, 8) * 100) / 100;
  });
  l.look = PicHandle::Ring;
  l.reach = 10;
  o.push_back(std::move(l));
  if (boat) {
    PicHandle b = handle("boat", M.x(M.boat), M.B - 3, SK_ColorWHITE, "Boat " + pct(M.boat * 100), {"boat"}, [M, whole](DeviceState& s, SkPoint, SkPoint m) { s.v["boat"] = whole(clampd(M.boat + m.x() / (M.wr() - M.wl()), 0, 1) * 100); });
    b.reach = 11;
    o.push_back(std::move(b));
    return;
  }
  for (bool high : {false, true}) {
    const double was = high ? M.hi : M.lo;
    const std::string k = high ? "hi" : "lo";
    PicHandle b = handle(k, M.hx(was), M.B - 12, SK_ColorWHITE, (high ? "High bank " : "Low bank ") + hzText(was), {k}, [M, k, was, high](DeviceState& s, SkPoint, SkPoint m) {
      s.v[k] = clampd(was * std::pow(1000., m.x() / (M.R - M.L)), high ? 1500 : 20, high ? 20000 : 1000);
    });
    b.reach = 11;
    o.push_back(std::move(b));
  }
  PicHandle g = handle("land", M.L + 6, M.land <= -47.9 ? M.B : M.y(std::min(0., M.land)), SK_ColorWHITE, M.land <= -47.9 ? "Land silent" : fmt("Land %+.0f dB", M.land), {"land"}, [M, whole](DeviceState& s, SkPoint, SkPoint m) {
    s.v["land"] = whole(clampd(M.land - m.y() * .5, -48, 6));
  });
  g.look = PicHandle::Ring;
  g.reach = 9;
  o.push_back(std::move(g));
}

// ================================================================================================= Tide Notes
// Above, the water with its floats: a lit one plays now. Below, the notes the two waters make of one key (Middle) over the length
// of the pitch wave, up to four bars; both from the engine's own rule (water_plan.h). It moves while the song plays.
struct NotesBox {
  al::midi::TidePlan P;
  double mid, span, beats, stones;
  int mask = 4095;
  std::string lands;
  float L = 10, R, wT = 24, wB = 82, rT = 104, rB;

  struct Says { const V& v; double num(const char* k, double d) const { return v(k, d); } std::string text(const char* k, const char* d) const { return v.text(k, d); } };
  NotesBox(const V& v, SkSize z) : R(z.width() - 10), rB(z.height() - 20) {
    P.read(Says{v});
    mid = std::round(clampd(v("mid", 60), 24, 96)); stones = v("stones");
    span = std::max(12., P.range * (1 + std::fabs(P.fan))) + 2;
    beats = clampd(std::max(P.tcyc, P.cyc), 2, 16);
    const std::string src = v.text("src", "key");
    const int root = ((picKeyRoot() % 12) + 12) % 12, m = picKeyRoot() < 0 ? 0 : fm::scene::scaleBits(picKeyScale());
    if (src == "held") { mask = 0; for (int i : {0, 3, 7}) mask |= 1 << (((int)mid + i) % 12); lands = "on the held notes (here a minor chord)"; }
    else if (src == "off") lands = "on every note";
    else { if (m) mask = fm::scene::rot12(m, root); lands = src == "chords" ? "on the chord lane's notes" : src == "track" ? "on a track's notes" : m ? "in the song's key" : "on every note: the song has no key yet"; }
  }
  float x(double u) const { return L + (R - L) * (float)u; }
  float wy(double h) const { return (wT + wB) / 2 - (wB - wT) * .36f * (float)clampd(h, -1.35, 1.35); }
  float ry(double pitch) const { return (rT + rB) / 2 - (rB - rT) / 2 * (float)clampd((pitch - mid) / span, -1, 1); }
  double perSemi() const { return (rB - rT) / 2 / span; }
  double crest() const {  // the wave's top nearest the middle
    const double one = 1 / P.hit.waves;
    double best = P.start * one;
    for (int k = -9; k <= 9; ++k) if (std::fabs(P.start * one + k * one - .4) < std::fabs(best - .4)) best = P.start * one + k * one;
    return clampd(best, .08, .8);
  }
};

void notesWater(SkCanvas* c, const PicArgs& a, const NotesBox& M, double beat) {
  SkPathBuilder p;
  for (int i = 0; i <= 90; ++i) {
    const double u = i / 90.;
    if (i) p.lineTo(M.x(u), M.wy(M.P.height(u, beat))); else p.moveTo(M.x(u), M.wy(M.P.height(u, beat)));
  }
  area(c, p, M.L, M.R, M.wB, fill(withAlpha(a.col, .18f)), stroke(a.col, 1.8f));
  const double step = std::floor(beat / M.P.grid + 1e-6) * M.P.grid;
  al::midi::TidePlan::Hit h[8];
  const int n = M.P.step(step, M.mid, M.mask, h, [](double, double) { return 0.; });
  for (int i = 0; i < M.P.floats; ++i) {
    const double u = M.P.place(i), y = M.P.height(u, beat);
    bool now = false;
    for (int k = 0; k < n; ++k) now = now || h[k].at == i;
    c->drawCircle(M.x(u), M.wy(y), now ? 4.2f : 2.8f, fill(now ? SK_ColorWHITE : y > M.P.line() ? withAlpha(kAmber, .95f) : white(.4f)));
  }
}
void notesRoll(SkCanvas* c, const PicArgs& a, const NotesBox& M, double from) {
  const int steps = (int)std::lround(M.beats / M.P.grid);
  const float w = (M.R - M.L) / (float)M.beats;
  for (int k = 0; k < steps; ++k) {
    al::midi::TidePlan::Hit h[8];
    const int n = M.P.step(from + k * M.P.grid, M.mid, M.mask, h, [](double, double) { return 0.; });
    for (int i = 0; i < n; ++i) {
      const float x = M.L + w * (float)(k * M.P.grid);
      c->drawRect(SkRect::MakeXYWH(x, M.ry(h[i].p) - 1.5f, std::min(M.R - x, std::max(2.f, w * (float)(M.P.grid * h[i].len) - 1)), 3), fill(withAlpha(a.col, (float)(.3 + .65 * h[i].v))));
    }
  }
}

void notesPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const NotesBox M(v, z);
  const float w = text(c, a, fmt("%d floats", M.P.floats), M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, "a wave in " + v.text("sync", "1 bar"), M.L + w + 6, 13, white(.5f), 9);
  hline(c, M.wB, M.L, M.R, stroke(white(.12f), 1));
  hline(c, M.wy(M.P.line()), M.L, M.R, stroke(withAlpha(kAmber, .55f), 1, true, 3, 3));  // a float over this line plays
  c->drawRect(SkRect::MakeLTRB(M.L, M.rT, M.R, M.rB), fill(white(.03f)));
  hline(c, M.ry(M.mid), M.L, M.R, stroke(white(.16f), 1));
  for (int b = 0; b <= (int)M.beats; ++b) if (M.beats <= 4 || b % 4 == 0) vline(c, M.L + (M.R - M.L) * (float)(b / M.beats), M.rT, M.rB, stroke(white(b % 4 ? .05f : .1f), 1));
  text(c, a, M.lands, M.L, z.height() - 7, white(.4f), 8.5f);
  if (!a.under) {
    notesWater(c, a, M, 0);
    notesRoll(c, a, M, 0);
  }
}
void notesMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const NotesBox M(V{a.d, a.s}, z);
  const double beat = std::max(0., a.heard->rep(0)), from = std::floor(beat / M.beats) * M.beats;
  notesWater(c, a, M, beat);
  notesRoll(c, a, M, from);
  playline(c, M.L + (M.R - M.L) * (float)((beat - from) / M.beats), M.rT, M.rB);
}
void notesHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const NotesBox M(V{d, st}, z);
  const double top = M.crest(), waves = M.P.hit.waves;
  o.push_back(handle("start", M.x(top), M.wy(M.P.height(top, 0)), d.color, fmt("Start %.0f\xC2\xB0 \xC2\xB7 ", M.P.start * 360) + fmt("%.2g waves", waves), {"start", "waves"}, [M, waves](DeviceState& s, SkPoint, SkPoint m) {
    double t = std::fmod(M.P.start + m.x() / (M.R - M.L) * waves, 1.);
    s.v["start"] = std::round((t < 0 ? t + 1 : t) * 360);
    s.v["waves"] = std::round(clampd(waves * std::pow(2., -m.y() / 40), .25, 8) * 100) / 100;
  }));
  PicHandle l = handle("level", M.R - 6, M.wy(M.P.line()), kAmber, fmt("Water level %+.0f%%", M.P.level * 100), {"level"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["level"] = std::round(clampd(M.P.level + m.y() / ((M.wB - M.wT) * .36 * 1.05), -1, 1) * 100);  // the line goes down: more floats are up
  });
  l.look = PicHandle::Ring;
  l.reach = 10;
  o.push_back(std::move(l));
  o.push_back(handle("range", M.R - 6, M.ry(M.mid + M.P.range), d.color, fmt("Range %.0f st", M.P.range), {"range"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["range"] = std::round(clampd(M.P.range - m.y() / M.perSemi(), 0, 36));
  }));
  PicHandle q = handle("mid", M.L + 6, M.ry(M.mid), SK_ColorWHITE, "Middle " + noteName((int)M.mid), {"mid"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["mid"] = std::round(clampd(M.mid - m.y() / M.perSemi(), 24, 96));
  });
  q.look = PicHandle::Ring;
  o.push_back(std::move(q));
}
}  // namespace

void waterPics(std::map<std::string, InstPic>& o) {
  InstPic p{280, tidePaint, tideHandles};
  p.jump = InstPic::Near;
  p.move = tideMove;
  p.told = tideTold;
  o["tide"] = p;
  InstPic n{260, notesPaint, notesHandles};
  n.jump = InstPic::Near;
  n.move = notesMove;
  n.song = true;
  o["ntide"] = n;
}
}  // namespace fn::dev
