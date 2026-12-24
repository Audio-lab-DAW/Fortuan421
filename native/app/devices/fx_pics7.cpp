// Fortuan Native: two pictures of 24 Dec 2026, the same touch engine as the other effects' (fx_pics3.cpp).
//   Bouncy Notes   the ball's way and the notes it plays; the numbers are the engine's (native/engine/core/dev_midifx.h, Bouncy)
//   Rack           its chains as they are added up: how loud, where, muted or alone, and what the macros move (dev_rack.h)
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "devices/inst_pics_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
// Above: one note is played and drops a ball; every landing is a note, sooner and softer each time. With Auto the held note
// drops another ball at every Interval. In the middle the notes that come out of it: how high, how long, how loud. Below the
// chord steps: eight places, each moves the notes up the scale for its time; a click on one opens its list.
struct Rnd {  // the engine's own small generator (NoteRnd)
  uint32_t s;
  Rnd(uint32_t a, uint32_t b, uint32_t c) : s(a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u ^ (c + 0x85EBCA6Bu) * 3266489917u) { next(); next(); }
  double next() { s += 0x6D2B79F5u; uint32_t t = s; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); return (t ^ (t >> 14)) / 4294967296.0; }
};
int maskOf(const std::string& s) {  // 0: every note
  static const struct { const char* k; int m; } T[] = {{"major", 0xAB5}, {"minor", 0x5AD}, {"dorian", 0x6AD}, {"phrygian", 0x5AB}, {"lydian", 0xAD5}, {"mixolydian", 0x6B5},
      {"harmonic minor", 0x9AD}, {"major pentatonic", 0x295}, {"minor pentatonic", 0x4A9}, {"blues", 0x4E9}, {"whole tone", 0x555}};
  for (const auto& t : T) if (s == t.k) return t.m;
  return 0;
}
constexpr int kKey = 60;       // the played note
constexpr double kHit = .8;    // how hard

struct Landing { double t, v; int k; };                       // seconds, the ball's speed against the first, the how manieth
struct Arc { double t0, t1, h; };                             // from landing to landing, and how high (1 = the top)
struct Ball { std::vector<Arc> arcs; std::vector<Landing> hits; double from = 0, first = 0; };
struct Out { double t, len, v; int p; bool added; };          // a note that sounds

struct BallBox {
  float L = 26, R, T = 26, B = 98, rT = 112, rB, sT, sB;
  double grav, mass, fric, speed, life, vh, vfade, len, rlen, rdir, range, quant, ivl = 0, e, g, h0, row, rows[4], beat, span, prate;
  int voices, tonic, seed, mode, nRows = 1, mask;
  bool sync, thru, autos;
  std::string walk, harm;
  std::vector<int> prog;                                      // the steps that count, 0 = the note itself
  std::vector<Ball> balls;
  std::vector<Out> notes;
  int lo = 53, hi = 67;
  BallBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    R = z.width() - 10; sB = z.height() - 9; sT = sB - 15; rB = sT - 18;
    grav = std::max(.05, v("grav", 1)); mass = std::max(.25, v("mass", 1)); fric = clampd(v("fric", 20), 0, 100) / 100; speed = std::max(.1, v("speed", 1)); life = std::max(.2, v("life", 8));
    voices = (int)clampd(std::round(v("voices", 8)), 1, 32); vh = clampd(v("vh", 50), 0, 100) / 100; vfade = clampd(v("vfade", 70), 0, 100) / 100;
    len = std::max(5., v("len", 120)) / 1000; rlen = clampd(v("rlen", 0), 0, 100) / 100; rdir = clampd(v("rdir", 0), 0, 100) / 100; range = std::max(0., v("range", 24)); seed = (int)v("seed", 1);
    tonic = std::atoi(v.text("tonic", "0").c_str()); mask = maskOf(v.text("scale", "chromatic")); quant = noteBeats(v.text("quant", "off"));
    auto on = [&](const char* k) { const std::string x = v.text(k, "0"); return !(x == "0" || x == "false" || x == "off"); };
    thru = on("thru"); autos = on("auto");
    beat = beatSecs();
    if (autos) { ivl = noteBeats(v.text("ivl", "1/4")); if (!(ivl > 0)) ivl = 1; }
    rows[0] = row = noteBeats(v.text("sync", "off")); sync = row > 0;
    if (sync) for (const char* k : {"r2", "r3", "r4"}) if (const double r = noteBeats(v.text(k, "")); r > 0) rows[nRows++] = r;
    const std::string m = v.text("bmode", "free");
    mode = m == "steady" ? 1 : m == "half" ? 2 : m == "third" ? 3 : m == "round" ? 4 : 0;
    walk = v.text("walk", "off"); harm = v.text("harm", "off");
    for (int i = 0; i < 8; ++i) if (const int q = std::atoi(v.text(("pg" + std::to_string(i)).c_str(), "0").c_str()); q >= 1 && q <= 7) prog.push_back(q - 1);
    prate = noteBeats(v.text("prate", "1 bar")); if (!(prate > 0)) prate = 4;
    e = std::max(.04, std::min(.975, 1 - fric / std::sqrt(mass)));
    h0 = std::max(.06, std::min(1., 1 - vh * (1 - kHit)));
    double most = 4;
    for (int i = 0; i < nRows; ++i) most = std::max(most, 2 * rows[i]);
    if (!prog.empty()) most = std::max(most, prate * std::min(4, (int)prog.size()));
    span = sync ? std::min(16., most) * beat : prog.empty() ? 4 : std::clamp(most * beat, 4., 16.);
    drop();
  }
  double first() const { return std::sqrt(2 * h0 / (20 * grav)) / speed; }  // free: seconds of the first fall
  void drop() {
    const int n = autos ? (int)std::min(24., std::floor(span / (ivl * beat)) + 1) : 1;
    for (int j = 0; j < n; ++j) {
      Ball b;
      b.from = j * ivl * beat;
      const double until = std::min(span, j + voices < n ? (j + voices) * ivl * beat : span);  // a new one takes the oldest one's voice
      double g, v, t, bounce = e;
      if (sync) {
        if (mode) bounce = mode == 1 ? 1 : mode == 2 ? .5 : mode == 3 ? 2. / 3 : e;
        const double Ts = rows[j % nRows] * beat * speed, d0 = mode == 4 && bounce < .999 ? Ts * (1 - bounce) : Ts;
        g = 8 * h0 / (d0 * d0); t = 0; v = g * d0 / 2 / bounce;
      } else {
        g = 20 * grav; v = std::sqrt(2 * g * h0); t = v / g;
        b.arcs.push_back({b.from - t / speed, b.from + t / speed, h0});  // it starts at the top: half an arc
      }
      b.first = b.from + t / speed;
      const double v0 = v;
      const double vx = (Rnd((uint32_t)seed, (uint32_t)kKey, (uint32_t)j).next() * 2 - 1) * rdir * 16 / mass;
      for (int k = 0; k < 240 && t <= life; ++k) {
        const double at = b.from + t / speed;
        if (at > until + 1e-6) break;
        b.hits.push_back({at, v / v0, k});
        sound(at, v / v0, k, vx * t);
        v *= bounce;
        const double dt = 2 * v / g;
        if (dt < .03) break;
        b.arcs.push_back({at, at + dt / speed, v * v / (2 * g)});
        t += dt;
      }
      balls.push_back(std::move(b));
    }
    for (auto& q : notes) { lo = std::min(lo, q.p - 2); hi = std::max(hi, q.p + 2); }
    if (rdir > 0) { lo = std::min(lo, kKey - (int)range / 2 - 1); hi = std::max(hi, kKey + (int)range / 2 + 1); }
  }
  int snap(int q) const {
    if (!mask) return q;
    auto in = [&](int x) { return (mask >> ((((x - tonic) % 12) + 12) % 12)) & 1; };
    for (int d = 0; d < 7; ++d) { if (in(q - d)) return q - d; if (in(q + d)) return q + d; }
    return q;
  }
  int degree(int q, int steps) const {  // steps up the scale; without one the major scale
    if (!steps) return q;
    const int m = mask ? mask : 0xAB5;
    int sc[12], n = 0, i = 0;
    for (int k = 0; k < 12; ++k) if ((m >> k) & 1) sc[n++] = k;
    const int rel = q - tonic, oc = (int)std::floor(rel / 12.), pc = rel - oc * 12;
    for (int k = 0; k < n; ++k) if (sc[k] <= pc) i = k;
    const int j = i + steps, o2 = (int)std::floor((double)j / n);
    return tonic + (oc + o2) * 12 + sc[j - o2 * n] + pc - sc[i];
  }
  int step(int k) const {  // Melody
    static const int ud[12] = {0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1}, sk[8] = {0, 2, 1, 3, 2, 4, 3, 5};
    return walk == "up" ? k : walk == "down" ? -k : walk == "updown" ? ud[k % 12] : walk == "skip" ? sk[k % 8] + k / 8 * 4 : 0;
  }
  void sound(double at, double v, int k, double way) {
    if (sync && thru && k == 0) return;  // the played note itself is there
    if (notes.size() > 700) return;
    if (quant > 0) at = std::round(at / beat / quant) * quant * beat;
    double u = std::fmod(way + range / 2, 2 * std::max(1e-9, range));
    if (u < 0) u += 2 * range;
    const double pos = range > 0 ? kKey - range / 2 + (u > range ? 2 * range - u : u) : kKey;
    auto lim = [](int q) { return std::max(0, std::min(127, q)); };
    int q = lim(snap((int)std::floor(pos + .5)));
    if (walk != "off") q = lim(degree(q, step(k)));
    if (!prog.empty()) q = lim(degree(q, prog[(size_t)((long long)std::floor((at / beat + 1e-4) / prate) % (long long)prog.size())]));
    const double loud = clampd(kHit * (1 - vfade * (1 - v)), .02, 1);
    notes.push_back({at, len, loud, q, false});
    static const std::map<std::string, std::vector<int>> H = {{"3", {2}}, {"5", {4}}, {"8", {7}}, {"power", {4, 7}}, {"triad", {2, 4}}, {"7th", {2, 4, 6}}};
    if (auto it = H.find(harm); it != H.end()) for (int s : it->second) notes.push_back({at, len, loud * .82, lim(degree(q, s)), true});
  }
  float x(double t) const { return L + (R - L) * (float)(t / span); }
  double sec(float px) const { return (px - L) / (R - L) * span; }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  float py(double p) const { return rB - (rB - rT) * (float)((p - lo) / std::max(1, hi - lo)); }
  double rowEnd() const { return row * beat; }
  bool rubs() const { return !sync || mode == 0 || mode == 4; }  // Friction decides
  SkRect cell(int i) const { const float w = (R - 10) / 8; return SkRect::MakeLTRB(10 + i * w + 1, sT, 10 + (i + 1) * w - 1, sB); }
  SkRect word(int i) const { return i == 0 ? SkRect::MakeLTRB(10, 1, 100, 18) : i == 1 ? SkRect::MakeLTRB(102, 1, 186, 18) : SkRect::MakeLTRB(10, sT - 14, 170, sT - 1); }
};
const char* const kRoman[8] = {"", "I", "II", "III", "IV", "V", "VI", "VII"};
std::string ballSays(const DeviceDef& d, const DeviceState& s, const char* k) {  // a choice by its name
  if (const ChoiceDef* c = d.choice(k)) {
    const auto it = s.s.find(k);
    for (auto& [v, l] : c->opts) if (it != s.s.end() && it->second == v) return l;
    if (!c->opts.empty()) return c->opts[0].second;
  }
  return "";
}

void ballPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const BallBox M(a.d, a.s, z);
  V v{a.d, a.s};
  const SkColor col = a.col;
  text(c, a, ballSays(a.d, a.s, "sync"), 10, 13, col, 9.5f, 0, true);
  if (M.sync) text(c, a, ballSays(a.d, a.s, "bmode"), M.word(1).left(), 13, withAlpha(kSoft, .95f), 9.5f);
  // ---- the beats
  for (int i = 0; i <= (int)std::floor(M.span / M.beat + 1e-6); ++i) vline(c, M.x(i * M.beat), M.T, M.rB, stroke(white(i % 4 ? .035f : .09f), 1));
  // ---- the balls
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L, M.T - 6, M.R, M.B + 1));
  for (size_t j = M.balls.size(); j-- > 0;) {
    const Ball& b = M.balls[j];
    const float lit = j ? .34f : 1;
    for (const Arc& q : b.arcs) {
      SkPathBuilder p;
      const double from = std::max(q.t0, b.from);
      const int n = std::clamp((int)((M.x(q.t1) - M.x(from)) / 3), 3, 40);
      for (int i = 0; i <= n; ++i) {
        const double t = from + (q.t1 - from) * i / n, u = (t - q.t0) / (q.t1 - q.t0);
        if (i) p.lineTo(M.x(t), M.y(q.h * 4 * u * (1 - u))); else p.moveTo(M.x(t), M.y(q.h * 4 * u * (1 - u)));
      }
      c->drawPath(p.detach(), stroke(withAlpha(col, .75f * lit), 1.5f));
    }
    for (const Landing& h : b.hits) c->drawCircle(M.x(h.t), M.B, 1.2f + 1.6f * (float)h.v, fill(withAlpha(kAmber, .9f * lit)));
  }
  if (!M.balls.empty() && !M.balls[0].arcs.empty()) {  // the ball itself, at the top of its first way
    const Arc& q = M.balls[0].arcs[0];
    const double t = M.sync ? (q.t0 + q.t1) / 2 : M.balls[0].from;
    c->drawCircle(std::max(M.x(t), M.L + 5), M.y(q.h), 3.5f + 1.2f * (float)M.mass, fill(col));
    c->drawCircle(std::max(M.x(t), M.L + 5) - 1.2f, M.y(q.h) - 1.2f, 1.3f, fill(white(.7f)));
  }
  c->restore();
  hline(c, M.B, M.L, M.R, stroke(white(.22f), 1));
  if (M.life < M.span) {
    vline(c, M.x(M.life / (M.sync ? M.speed : 1)), M.T, M.B, stroke(white(.35f), 1, true));
  }
  // ---- the notes that come out
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(M.L, M.rT - 2, M.R, M.rB + 2), 3, 3), fill(white(.03f)));
  const int m = M.mask ? M.mask : 0;
  for (int p = M.lo; p <= M.hi; ++p) {
    const bool root = ((p - M.tonic) % 12 + 12) % 12 == 0, in = m && ((m >> (((p - M.tonic) % 12 + 12) % 12)) & 1);
    if (root || (in && M.hi - M.lo < 40)) hline(c, M.py(p), M.L, M.R, stroke(white(root ? .13f : .05f), 1));
    if (root) text(c, a, noteName(p), M.L - 4, M.py(p) + 3, white(.4f), 8, 2);
  }
  if (M.rdir > 0) for (double q : {kKey - M.range / 2, kKey + M.range / 2}) hline(c, M.py(q), M.L, M.R, stroke(withAlpha(kSoft, .45f), 1, true));
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L, M.rT - 2, M.R, M.rB + 2));
  const float tall = std::clamp((M.rB - M.rT) / (M.hi - M.lo), 2.f, 4.5f);
  for (const Out& q : M.notes) {
    const float X = M.x(q.t), Y = M.py(q.p);
    c->drawRoundRect(SkRect::MakeLTRB(X, Y - tall / 2, std::max(X + 2, M.x(q.t + q.len)), Y + tall / 2), 1.5f, 1.5f, fill(withAlpha(q.added ? kSoft : col, .22f + .78f * (float)q.v / (float)kHit * (q.added ? .8f : 1))));
  }
  c->restore();
  // ---- the chord steps
  const float w = text(c, a, "Chord steps", 10, M.sT - 4, M.prog.empty() ? white(.45f) : kTone, 9.5f, 0, true);
  text(c, a, "each " + ballSays(a.d, a.s, "prate"), 10 + w + 6, M.sT - 4, white(M.prog.empty() ? .3f : .55f), 9);
  for (int i = 0; i < 8; ++i) {
    const SkRect r = M.cell(i);
    const int q = std::clamp(std::atoi(v.text(("pg" + std::to_string(i)).c_str(), "0").c_str()), 0, 7);
    c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fill(q ? withAlpha(kTone, .3f) : white(.06f)));
    text(c, a, q ? kRoman[q] : "\xC2\xB7", r.centerX(), r.bottom() - 4, q ? white(.95f) : white(.35f), 9.5f, 1, q > 0);
  }
}

// the choice whose note value lies nearest to a time
void nearestNote(const DeviceDef& d, DeviceState& s, const char* k, double beats) {
  double off = 1e9;
  if (const ChoiceDef* c = d.choice(k))
    for (auto& o : c->opts)
      if (const double b = noteBeats(o.first); b > 0 && std::fabs(std::log(b / std::max(.01, beats))) < off) { off = std::fabs(std::log(b / std::max(.01, beats))); s.s[k] = o.first; }
}

void ballHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const BallBox M(d, s, z);
  const SkColor col = d.color;
  auto ring = [&](PicHandle h, float reach = 8) { h.look = PicHandle::Ring; h.reach = reach; o.push_back(std::move(h)); };
  if (M.sync)  // how long the first bounce (or the whole round) takes
    o.push_back(handle("sync", std::min(M.x(M.rowEnd()), M.R - 2), M.B, col, (M.mode == 4 ? "Round " : "Rhythm ") + ballSays(d, s, "sync"), {"c:sync"},
                       [M, def = &d](DeviceState& s, SkPoint p, SkPoint) { nearestNote(*def, s, "sync", M.sec(p.x()) / M.beat); if (s.s["sync"] == "off") s.s["sync"] = "1/16"; }));
  else
    o.push_back(handle("grav", M.x(M.first()), M.B, col, fmt("Gravity %.3g", M.grav), {"grav"}, [M](DeviceState& s, SkPoint p, SkPoint) {
      const double t = std::max(.02, M.sec(p.x())) * M.speed;
      s.v["grav"] = clampd(std::round(2 * M.h0 / (20 * t * t) * 100) / 100, .2, 4);
    }));
  if (M.rubs() && !M.balls.empty()) {  // how much of its height the ball keeps
    const auto& A = M.balls[0].arcs;
    const size_t k = 1;
    if (A.size() > k) {
      const double top = A[0].h;
      o.push_back(handle("fric", M.x((A[k].t0 + A[k].t1) / 2), M.y(A[k].h), kAmber, "Friction " + pct(M.fric * 100), {"fric"}, [M, top](DeviceState& s, SkPoint p, SkPoint) {
        const double keep = std::sqrt(clampd((M.B - p.y()) / (M.B - M.T) / top, 0, 1));
        s.v["fric"] = std::round(clampd((1 - keep) * std::sqrt(M.mass), 0, .9) * 100);
      }));
    }
  }
  const double end = M.life / (M.sync ? M.speed : 1);
  PicHandle life = handle("life", std::min(M.x(end), M.R - 5), M.T + 14, white(.8f), fmt("Lifetime %.3g s", M.life), {"life"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["life"] = clampd(std::round(M.life * std::exp(m.x() / 45) * 10) / 10, .5, 30);
  });
  ring(life);
  if (M.autos)
    ring(handle("ivl", M.x(M.ivl * M.beat), M.T + 28, col, "Interval " + ballSays(d, s, "ivl"), {"c:ivl"}, [M, def = &d](DeviceState& s, SkPoint p, SkPoint) { nearestNote(*def, s, "ivl", M.sec(p.x()) / M.beat); }));
  if (!M.notes.empty()) {
    const Out& q = M.notes[0];
    o.push_back(handle("len", std::min(M.x(q.t + q.len), M.R - 4), M.py(q.p), col, "Length " + msText(M.len), {"len"}, [M](DeviceState& s, SkPoint, SkPoint m) {
      s.v["len"] = clampd(std::round((M.len + m.x() / (M.R - M.L) * M.span) * 1000), 20, 1000);
    }));
  }
  ring(handle("rdir", M.R - 12, M.py(kKey), kSoft, "Random direction " + pct(M.rdir * 100), {"rdir"}, [M](DeviceState& s, SkPoint, SkPoint m) { s.v["rdir"] = std::round(clampd(M.rdir * 100 - m.y() * 2, 0, 100)); }));
  if (M.rdir > 0)
    ring(handle("range", M.L + 60, M.py(kKey + M.range / 2), kSoft, fmt("Range %.0f notes", M.range), {"range"}, [M, per = (M.hi - M.lo) / (M.rB - M.rT)](DeviceState& s, SkPoint, SkPoint m) {
      s.v["range"] = std::round(clampd(M.range - 2 * m.y() * per, 12, 60));
    }));
}
bool ballTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const BallBox M(d, s, z);
  for (int i = 0; i < 8; ++i) if (M.cell(i).contains(p.x(), p.y())) { keys.push_back("menu:pg" + std::to_string(i)); return true; }
  for (int i = 0; i < 3; ++i)
    if ((i != 1 || M.sync) && M.word(i).contains(p.x(), p.y())) { keys.push_back(i == 0 ? "menu:sync" : i == 1 ? "menu:bmode" : "menu:prate"); return true; }
  return false;
}

// ------------------------------------------------------------------------------------------------- Rack
// One row a chain: M and S, its name and its devices, how loud it goes into the sum and where. A click on the words opens the
// Rack window, where chains and devices are added and the macros are set.
fm::Value rackChains(const DeviceState& s) {
  auto it = s.nest.find("ch");
  return it != s.nest.end() && it->second.isArr() ? it->second : fm::emptyArr();
}
double chainNumber(const fm::Value& c, const char* k) { const fm::Value v = c.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : 0; }
void setChain(DeviceState& s, size_t i, const char* k, fm::Value v) {
  const fm::Value ch = rackChains(s);
  std::vector<fm::Value> xs;
  for (size_t q = 0; q < ch.size(); ++q) xs.push_back(q == i ? fm::objWith(ch.at(q), fm::key(k), v) : ch.at(q));
  s.nest["ch"] = fm::makeArr(std::move(xs));
}
struct RackBox {
  static constexpr float gL = 172, gR = 244, pL = 256, pR = 290;
  fm::Value ch;
  size_t n, shown;
  bool alone = false;
  float T = 22, h;
  RackBox(const DeviceState& s, SkSize z) : ch(rackChains(s)), n(ch.size()), shown(std::min<size_t>(n, 7)) {
    for (size_t i = 0; i < n; ++i) alone |= ch.at(i).get("s").boolean();
    h = std::min(38.f, (z.height() - 22 - T) / std::max<size_t>(shown, 1));
  }
  bool plays(size_t i) const { return alone ? ch.at(i).get("s").boolean() : !ch.at(i).get("m").boolean(); }
  SkRect row(size_t i) const { return SkRect::MakeLTRB(8, T + i * h, 294, T + (i + 1) * h - 3); }
  SkRect box(size_t i, int k) const { const SkRect r = row(i); return SkRect::MakeXYWH(14 + k * 16, r.centerY() - 7, 14, 14); }
  float barY(size_t i) const { return row(i).centerY() + (h >= 30 ? 6 : 0); }
  // the level bar: 0 dB at two thirds, silence at its left end
  static double at(double db) { const double u = clampd((db + 60) / 72, 0, 1); return u * u; }
  static double db(double u) { return std::sqrt(clampd(u, 0, 1)) * 72 - 60; }
  float gx(size_t i) const { return gL + (gR - gL) * (float)at(chainNumber(ch.at(i), "g")); }
  float px(size_t i) const { return (pL + pR) / 2 + (pR - pL) / 2 * (float)clampd(chainNumber(ch.at(i), "pan"), -1, 1); }
};
std::string fxName(const fm::Value& d) {
  const std::string t(d.get("type").str());
  const DeviceDef* q = Catalog::get().fx(t);
  return q ? q->name : t;
}
std::string dbSays(double g) { return g <= -60 ? "silent" : fmt("%+.1f dB", g); }
std::string panSays(double p) { return std::fabs(p) < .005 ? "Centre" : fmt(p < 0 ? "Left %.0f" : "Right %.0f", std::fabs(p) * 100); }

void rackPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const RackBox M(a.s, z);
  V v{a.d, a.s};
  const SkColor col = a.col;
  const float w = text(c, a, M.n == 0 ? "No chains" : M.n == 1 ? "1 chain" : fmt("%zu chains", M.n), 10, 14, col, 9.5f, 0, true);
  text(c, a, M.n == 0 ? "the sound passes unchanged" : M.n > M.shown ? fmt("the first %zu shown", M.shown) : "side by side, added up", 10 + w + 7, 14, white(.55f), 9.5f);
  if (!M.n) {
    for (int i = 0; i < 3; ++i) {  // where the chains will be
      const float y = 62 + i * 26, m = 112;
      SkPathBuilder p;
      p.moveTo(24, m).cubicTo(60, m, 60, y + 24, 96, y + 24).lineTo(204, y + 24).cubicTo(240, y + 24, 240, m, 276, m);
      c->drawPath(p.detach(), stroke(withAlpha(col, .28f), 1.5f, true));
    }
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(98, 100, 202, 124), 5, 5), fill(withAlpha(col, .3f)));
    text(c, a, "Add chains", 150, 116, white(.95f), 10, 1, true);
    return;
  }
  auto mm = a.s.nest.find("mm");
  auto macroOf = [&](const std::string& id) {  // the macros that move a device: "1 3"
    std::string o;
    if (mm != a.s.nest.end())
      for (int m = 1; m <= 4; ++m)
        for (size_t i = 0; i < mm->second.size(); ++i)
          if (const fm::Value q = mm->second.at(i); (int)q.get("m").num() == m && q.get("d").str() == id) { o += (o.empty() ? "" : " ") + std::to_string(m); break; }
    return o;
  };
  for (size_t i = 0; i < M.shown; ++i) {
    const fm::Value q = M.ch.at(i);
    const SkRect r = M.row(i);
    const bool on = M.plays(i), two = M.h >= 30;
    const float lit = on ? 1 : .4f;
    c->drawRRect(SkRRect::MakeRectXY(r, 4, 4), fill(white(on ? .055f : .025f)));
    for (int k = 0; k < 2; ++k) {
      const SkRect b = M.box(i, k);
      const bool set = q.get(k ? "s" : "m").boolean();
      c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), fill(set ? (k ? kAmber : withAlpha(kSoft, .9f)) : white(.08f)));
      text(c, a, k ? "S" : "M", b.centerX(), b.centerY() + 3.2f, set ? SkColorSetARGB(230, 12, 13, 16) : white(.55f), 8.5f, 1, true);
    }
    c->save();
    c->clipRect(SkRect::MakeLTRB(48, r.top(), RackBox::gL - 8, r.bottom()));
    std::string name(q.get("n").str());
    if (name.empty()) name = fmt("Chain %zu", i + 1);
    float x = 50;
    const float y = two ? r.centerY() - 3 : r.centerY() + 3.2f;
    const float nw = text(c, a, name, x, y, white(.92f * lit), 9.5f, 0, true);
    const fm::Value fx = q.get("fx");
    float X = two ? x : x + nw + 7;
    const float Y = two ? r.centerY() + 10 : y;
    if (!fx.size()) text(c, a, "dry", X, Y, white(.4f * lit), 9);
    for (size_t k = 0; k < fx.size() && X < RackBox::gL; ++k) {
      const fm::Value d = fx.at(k);
      const bool runs = !(d.get("on").isBool() && !d.get("on").boolean());
      if (k && a.text) {  // the ones that have no room are counted
        fn::TextStyle st;
        st.size = 9;
        const float w = a.text->layout(fxName(d), st, 1000)->getMaxIntrinsicWidth() + 8, more = k + 1 < fx.size() ? 16 : 0;
        if (X + w + more > RackBox::gL - 8) { text(c, a, fmt("+%zu", fx.size() - k), X, Y, white(.5f * lit), 9); break; }
      }
      if (k) X += text(c, a, "\xE2\x80\xBA", X, Y, white(.3f * lit), 9) + 4;
      X += text(c, a, fxName(d), X, Y, runs ? withAlpha(col, .95f * lit) : white(.28f * lit), 9);
      if (const std::string m = macroOf(std::string(d.get("id").str())); !m.empty()) X += 1.5f + text(c, a, m, X + 1.5f, Y - 3, kAmber, 7, 0, true);
      X += 4;
    }
    c->restore();
    // how loud, and where
    const float by = M.barY(i), gx = M.gx(i), zero = RackBox::gL + (RackBox::gR - RackBox::gL) * (float)RackBox::at(0);
    c->drawRoundRect(SkRect::MakeLTRB(RackBox::gL, by - 2, RackBox::gR, by + 2), 2, 2, fill(white(.1f)));
    c->drawRoundRect(SkRect::MakeLTRB(RackBox::gL, by - 2, std::max(gx, RackBox::gL + 2), by + 2), 2, 2, fill(withAlpha(col, .85f * lit)));
    vline(c, zero, by - 5, by + 5, stroke(white(.3f), 1));
    c->drawRoundRect(SkRect::MakeLTRB(RackBox::pL, by - 1, RackBox::pR, by + 1), 1, 1, fill(white(.12f)));
    vline(c, (RackBox::pL + RackBox::pR) / 2, by - 4, by + 4, stroke(white(.3f), 1));
    if (two) {
      text(c, a, dbSays(chainNumber(q, "g")), RackBox::gL, r.centerY() - 4, white(.6f * lit), 8.5f);
      const double p = chainNumber(q, "pan");
      text(c, a, std::fabs(p) < .005 ? "C" : fmt(p < 0 ? "L%.0f" : "R%.0f", std::fabs(p) * 100), (RackBox::pL + RackBox::pR) / 2, r.centerY() - 4, white(.6f * lit), 8.5f, 1);
    }
  }
  // ---- what the macros move
  c->save();
  c->clipRect(SkRect::MakeLTRB(8, z.height() - 20, 294, z.height()));
  float x = 10;
  bool any = false;
  if (mm != a.s.nest.end())
    for (int m = 1; m <= 4; ++m) {
      std::string what;
      for (size_t i = 0; i < mm->second.size(); ++i) {
        const fm::Value q = mm->second.at(i);
        if ((int)q.get("m").num() != m) continue;
        for (size_t k = 0; k < M.n; ++k) {
          const fm::Value fx = M.ch.at(k).get("fx");
          for (size_t f = 0; f < fx.size(); ++f)
            if (fx.at(f).get("id").str() == q.get("d").str()) {
              const DeviceDef* d = Catalog::get().fx(std::string(fx.at(f).get("type").str()));
              const ParamDef* p = d ? d->param(std::string(q.get("k").str())) : nullptr;
              if (p) what += (what.empty() ? "" : ", ") + p->label;
            }
        }
      }
      if (what.empty()) continue;
      any = true;
      x += text(c, a, std::to_string(m), x, z.height() - 8, kAmber, 9, 0, true) + 3;
      x += text(c, a, what, x, z.height() - 8, white(.6f), 9) + 10;
    }
  if (!any) text(c, a, "Click a chain: its devices, and what the macros move", 10, z.height() - 8, white(.4f), 9);
  c->restore();
}
void rackHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const RackBox M(s, z);
  for (size_t i = 0; i < M.shown; ++i) {
    const std::string n = std::to_string(i);
    const float y = M.barY(i);
    PicHandle g = handle("g" + n, M.gx(i), y, d.color, "Level " + dbSays(chainNumber(M.ch.at(i), "g")), {"n:ch"}, [i](DeviceState& s, SkPoint p, SkPoint) {
      double v = std::round(RackBox::db((p.x() - RackBox::gL) / (RackBox::gR - RackBox::gL)) * 2) / 2;
      if (std::fabs(v) < 1) v = 0;  // it rests at 0 dB
      setChain(s, i, "g", fm::Value::num(clampd(v, -60, 12)));
    });
    PicHandle q = handle("pan" + n, M.px(i), y, kSoft, "Pan " + panSays(chainNumber(M.ch.at(i), "pan")), {"n:ch"}, [i](DeviceState& s, SkPoint p, SkPoint) {
      const double v = std::round((p.x() - (RackBox::pL + RackBox::pR) / 2) / ((RackBox::pR - RackBox::pL) / 2) * 50) / 50;
      setChain(s, i, "pan", fm::Value::num(std::fabs(v) < .07 ? 0 : clampd(v, -1, 1)));
    });
    g.reach = q.reach = 9;
    o.push_back(std::move(g));
    o.push_back(std::move(q));
  }
}
bool rackTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const RackBox M(s, z);
  for (size_t i = 0; i < M.shown; ++i)
    for (int k = 0; k < 2; ++k)
      if (M.box(i, k).contains(p.x(), p.y())) {
        const char* q = k ? "s" : "m";
        setChain(s, i, q, fm::Value::boolean(!M.ch.at(i).get(q).boolean()));
        keys.push_back("ch");
        return true;
      }
  if (p.x() > RackBox::gL - 8 && M.n && p.y() > M.T && p.y() < z.height() - 20) return false;  // beside a level or a pan
  keys.push_back("open:rack");
  return true;
}
}  // namespace

void bounceAndRackPics(std::map<std::string, InstPic>& o) {
  InstPic p{300, ballPaint, ballHandles};
  p.tap = ballTap;
  o["bnotes"] = p;
  InstPic r{300, rackPaint, rackHandles};
  r.tap = rackTap;
  o["ftrack"] = r;
}
}  // namespace fn::dev
