// Fortuan Native: effects with pictures of their own that you can take hold of (Ilja, 22 Dec 2026: change things on the
// visual part). They use the instruments' touch engine (inst_pics.h): a picture says how it is drawn and where its grab
// points are, PictureView does the rest. Pure functions of the device's values: nothing is drawn while nothing changes.
//   Compressor      the level curve (in to out) with the threshold, ratio, knee and make-up on it; beside it how fast it
//                   reacts to a loud hit (attack and release)
//   Reverbs         the wait, the first answers and the tail on a time line (pre-delay and decay) over the band the tail
//                   keeps (low cut and damping)
//   Clipper         level in to level out: the drive lifts the line, the ceiling stops it, the shape rounds the corner
//   Saturate        three bands: the splits between them, each band's drive and level
//   Echo, Timeless  the repeats on a time line (the first one sets the time, the second the feedback) over the band the
//                   repeats keep (low cut and high cut)
#include <algorithm>
#include <cctype>
#include <cmath>

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"
#include "scene.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {

// ================================================================================================= Compressor

struct CompBox {
  float L, T, S;      // the square of the level curve: left, top, side
  float tL, tR, tT, tB;  // the reaction strip right of it
  double thr, ratio, knee, makeup, att, rel;
  CompBox(const V& v, SkSize z) {
    L = 10; T = 22; S = z.height() - 22 - 14;
    tL = L + S + 22; tR = z.width() - 10; tT = T; tB = T + S;
    thr = v("threshold", -18); ratio = v("ratio", 4); knee = v("knee", 6); makeup = v("makeup", 0);
    att = v("attack", 10); rel = v("release", 200);
  }
  float x(double db) const { return L + S * (float)((clampd(db, -60, 0) + 60) / 60); }
  float y(double db) const { return T + S * (float)(-clampd(db, -60, 6) / 60); }
  double dbAt(float px) const { return clampd((px - L) / S * 60 - 60, -60, 0); }
  double out(double in) const {  // the static curve with a soft knee, before make-up
    const double over = in - thr;
    if (knee > 0 && 2 * std::fabs(over) <= knee) return in + (1 / ratio - 1) * (over + knee / 2) * (over + knee / 2) / (2 * knee);
    return over > 0 ? thr + over / ratio : in;
  }
  // times on a scale that gives short ones room
  float tx(double ms) const { return tL + (tR - tL) * (float)(std::log(clampd(ms, 1, 1200) / 1) / std::log(1200.)); }
  double ms(float px) const { return std::exp(clampd((px - tL) / (tR - tL), 0, 1) * std::log(1200.)); }
};

void compPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CompBox B(v, z);
  const SkColor col = a.col;
  // ---- level in to level out
  for (double g : {-48., -36., -24., -12.}) {
    vline(c, B.x(g), B.T, B.T + B.S, stroke(white(.05f), 1));
    hline(c, B.y(g), B.L, B.L + B.S, stroke(white(.05f), 1));
  }
  c->drawRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S), stroke(white(.1f), 1));
  c->drawLine(B.x(-60), B.y(-60), B.x(0), B.y(0), stroke(white(.16f), 1, true, 2, 3));  // no change
  // the part over the threshold, shaded: what gets turned down
  c->drawRect(SkRect::MakeLTRB(B.x(B.thr), B.T, B.L + B.S, B.T + B.S), fill(withAlpha(col, .07f)));
  vline(c, B.x(B.thr), B.T, B.T + B.S, stroke(withAlpha(col, .45f), 1, true, 3, 3));
  SkPathBuilder raw, made;
  for (int i = 0; i <= 120; ++i) {
    const double in = -60 + i * .5, o = B.out(in);
    if (i) { raw.lineTo(B.x(in), B.y(o)); made.lineTo(B.x(in), B.y(o + B.makeup)); }
    else { raw.moveTo(B.x(in), B.y(o)); made.moveTo(B.x(in), B.y(o + B.makeup)); }
  }
  if (B.makeup > .05) c->drawPath(raw.detach(), stroke(withAlpha(col, .35f), 1, true, 2, 3));
  c->save();
  c->clipRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S));
  area(c, made, B.L, B.L + B.S, B.T + B.S, down(B.T, B.T + B.S, withAlpha(col, .30f), withAlpha(col, .02f)), stroke(col, 2));
  c->restore();
  text(c, a, "Level", B.L, 13, col, 9.5f, 0, true);
  text(c, a, "in \xE2\x86\x92", B.L + B.S, B.T + B.S + 10, white(.32f), 8, 2);
  text(c, a, "\xE2\x86\x91 out", B.L + 3, B.T + 10, white(.32f), 8);
  text(c, a, fmt("%.1f : 1", B.ratio), B.L + B.S, 13, white(.5f), 9, 2);
  // ---- how it reacts to a hit: the gain it takes away over time
  const float mid = B.tT + 16, floor = B.tB - 4;
  text(c, a, "Reaction", B.tL, 13, kAmber, 9.5f, 0, true);
  hline(c, mid, B.tL, B.tR, stroke(white(.12f), 1));
  for (double t : {10., 100., 1000.}) {
    vline(c, B.tx(t), mid, floor + 4, stroke(white(.05f), 1));
    text(c, a, t >= 1000 ? "1 s" : fmt("%.0f", t), B.tx(t) + 2, floor + 13, white(.26f), 8);
  }
  const float xa = B.tx(B.att), hold = std::min(B.tR - 8, xa + 14), xr = std::min(B.tR, std::max(hold + 4, B.tx(B.att + B.rel)));
  SkPathBuilder g;
  g.moveTo(B.tL, mid);
  g.quadTo(B.tL + (xa - B.tL) * .35f, floor, xa, floor);
  g.lineTo(hold, floor);
  g.quadTo(hold + (xr - hold) * .3f, mid, xr, mid);
  g.lineTo(B.tR, mid);
  SkPath gp = g.detach();
  SkPathBuilder f(gp);
  f.close();
  c->drawPath(f.detach(), down(mid, floor, withAlpha(kAmber, .04f), withAlpha(kAmber, .32f)));
  c->drawPath(gp, stroke(kAmber, 1.8f));
  // the top right corner belongs to the show / hide button: the times stand under the way back up, or inside a long dip
  const bool under = hold < B.tR - 58;
  text(c, a, msText(B.att / 1000) + " in", under ? B.tR : hold - 2, under ? floor - 18 : mid + 14, white(.5f), 9, 2);
  text(c, a, msText(B.rel / 1000) + " out", under ? B.tR : hold - 2, under ? floor - 6 : mid + 26, white(.5f), 9, 2);
}

void compHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CompBox B(v, z);
  const SkColor col = d.color;
  o.push_back(handle("thr", B.x(B.thr), B.y(B.out(B.thr) + B.makeup), col, fmt("Threshold %.1f dB", B.thr), {"threshold"},
                     [B](DeviceState& s, SkPoint p, SkPoint) { s.v["threshold"] = clampd(B.dbAt(p.x()), -60, 0); }));
  // the end of the curve: up = less squeeze, down = more
  o.push_back(handle("ratio", B.x(0), B.y(B.out(0) + B.makeup), col, fmt("Ratio %.1f : 1", B.ratio), {"ratio"},
                     [B](DeviceState& s, SkPoint, SkPoint q) {
                       const double over = -B.thr;
                       if (over < 6) { s.v["ratio"] = clampd(B.ratio * std::exp(q.y() / 30), 1, 20); return; }  // hardly any curve to pull at: by the hand's way
                       const double outNow = B.thr + over / B.ratio, want = clampd(outNow - q.y() / B.S * 60, B.thr + over / 20, B.thr + over);
                       s.v["ratio"] = clampd(over / std::max(1e-6, want - B.thr), 1, 20);
                     }));
  PicHandle k = handle("knee", B.x(B.thr - B.knee / 2), B.y(B.out(B.thr - B.knee / 2) + B.makeup), kSoft, fmt("Knee %.1f dB", B.knee), {"knee"},
                       [B](DeviceState& s, SkPoint, SkPoint q) { s.v["knee"] = clampd(B.knee - q.x() / B.S * 120, 0, 24); });
  k.look = PicHandle::Ring;
  k.reach = 9;
  o.push_back(k);
  o.push_back(handle("makeup", B.x(-54), B.y(B.out(-54) + B.makeup), col, fmt("Makeup %.1f dB", B.makeup), {"makeup"},
                     [B](DeviceState& s, SkPoint, SkPoint q) { s.v["makeup"] = clampd(B.makeup - q.y() / B.S * 60, 0, 24); }));
  const float floor = B.tB - 4, mid = B.tT + 16;
  const float xa = B.tx(B.att), hold = std::min(B.tR - 8, xa + 14), xr = std::min(B.tR, std::max(hold + 4, B.tx(B.att + B.rel)));
  o.push_back(handle("att", xa, floor, kAmber, "Attack " + msText(B.att / 1000), {"attack"},
                     [B](DeviceState& s, SkPoint p, SkPoint) { s.v["attack"] = clampd(B.ms(p.x()), 1, 200); }));
  o.push_back(handle("rel", xr, mid, kAmber, "Release " + msText(B.rel / 1000), {"release"},
                     [B](DeviceState& s, SkPoint p, SkPoint) { s.v["release"] = clampd(B.ms(p.x()) - B.att, 20, 1000); }));
}

// the engine tells {what it turns down in dB (0 or below), the input's peak}: where that peak stands on the curve
bool compTold(const std::vector<float>& r) { return r.size() >= 2 && (r[1] > kQuiet || r[0] < -.1f); }
void compMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const CompBox B(V{a.d, a.s}, z);
  const auto& q = falling(a, {{dbOf(a.heard->rep(1)), 40}, {-a.heard->rep(0), 40}});
  liveSpot(c, B.x(q[0]), B.y(q[0] + B.makeup), B.y(q[0] - q[1] + B.makeup));
  liveDb(c, a, q[1], B.L + B.S - 4, B.T + B.S - 6);
}

// ================================================================================================= Echo, Timeless delay

// the note values both delays know (dev_nb.h syncBeats, dev_tdelay.h syncs), in beats; "free" and anything else: 0
const struct { const char* name; double beats; } kEchoNotes[] = {{"1/16", .25}, {"1/8 triplet", 1. / 3}, {"1/8", .5}, {"1/8 dotted", .75},
                                                                  {"1/4 triplet", 2. / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}};
double echoBeats(const std::string& s) {
  for (auto& q : kEchoNotes) if (s == q.name) return q.beats;
  return 0;
}

struct EchoBox {
  float L, R, T, B;      // the repeats
  float fT, fB;          // the tone band under them
  double time, fb, lo, hi, mix, tMax, beat;
  bool tape, ping, band = false;  // band: only the part from b0 to b1 comes back
  double b0 = 300, b1 = 3400;
  std::string sync;      // the time as a note value; "free": the Time dial's milliseconds
  EchoBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 24; B = z.height() - 72; fT = z.height() - 42; fB = z.height() - 12;
    time = v("time", .25); fb = v("feedback", 40) / 100; lo = v("lowcut", 150); hi = v("highcut", 7000); mix = v("mix", 25) / 100;
    tMax = 2.4;
    tape = d.type == "tdelay";
    wow = tape ? v("wow", 0) / 100 : 0;
    ping = v.text("ping", "0") == "1";
    sync = v.text("sync", "free");
    band = !tape && v.text("part", "all") == "band"; b0 = v("blo", 300); b1 = std::max(b0 * 1.12, v("bhi", 3400));  // as dev_nb.h: two semitones at least
    beat = 60 / std::max(20., picTempo());
    if (synced()) time = clampd(echoBeats(sync) * beat, .001, 4);  // as the engines do: the note value wins over Time
  }
  bool synced() const { return echoBeats(sync) > 0; }
  float x(double s) const { return L + (R - L) * (float)std::sqrt(clampd(s, 0, tMax) / tMax); }  // short times get room
  double secs(float px) const { const double u = clampd((px - L) / (R - L), 0, 1); return u * u * tMax; }
  float y(double level) const { return B - (B - T) * (float)clampd(level, 0, 1); }
  float fx(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  // each repeat that the picture shows: its number, when it comes and how loud it is against the sound (1)
  template <class F>
  void repeats(F&& f) const {
    double level = 1;
    for (int n = 1; n <= 24 && n * time <= tMax; ++n) {
      level = n == 1 ? std::max(.08, mix * 1.6 + .25) : level * fb;
      if (n > 1 && level < .02) break;
      f(n, n * time, std::min(1., level));
    }
  }
  double wow = 0;
  SkRect bar(int n, double t, double level) const {
    const float w = std::max(2.f, 5 - n * .35f), X = x(t) + (float)(wow * 3 * std::sin(n * 1.7));  // tape: the repeats do not land exactly
    return SkRect::MakeLTRB(X - w / 2, y(level), X + w / 2, B);
  }
};

void echoPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  EchoBox E(a.d, v, z);
  const SkColor col = a.col;
  text(c, a, "Repeats", E.L, 13, col, 9.5f, 0, true);
  text(c, a, (E.synced() ? E.sync + " note" : msText(E.time)) + " \xC2\xB7 " + pct(E.fb * 100) + " back" + (E.ping ? " \xC2\xB7 left, right" : ""), E.L + 52, 13, white(.5f), 9);
  hline(c, E.B, E.L, E.R, stroke(white(.12f), 1));
  for (double t : {.25, .5, 1., 2.}) {
    vline(c, E.x(t), E.T, E.B + 3, stroke(white(.05f), 1));
    text(c, a, t < 1 ? fmt("%.0f ms", t * 1000) : fmt("%.0f s", t), E.x(t) + 2, E.B + 10, white(.24f), 8);
  }
  // the sound itself, then every repeat: lower by the feedback, duller by the cuts
  c->drawRRect(cornered(SkRect::MakeLTRB(E.x(0) - 2, E.y(1), E.x(0) + 2, E.B), 2), fill(white(a.under ? .25f : .85f)));
  E.repeats([&](int n, double t, double level) {
    const SkRect r = E.bar(n, t, level);
    c->drawRRect(cornered(r, 1.5f), fill(withAlpha(col, (float)clampd(.95 - n * .06, .25, .95))));
    if (E.ping && n <= 8) text(c, a, n % 2 ? "L" : "R", r.centerX(), r.top() - 4, white(.45f), 7, 1);  // ping-pong: left first
  });
  // ---- the band the repeats keep
  text(c, a, "Tone", E.L, E.fT - 4, kTone, 9.5f, 0, true);
  text(c, a, E.band ? "only " + hzText(E.b0) + " to " + hzText(E.b1) : hzText(E.lo) + " to " + hzText(E.hi), E.R, E.fT - 4, white(.5f), 9, 2);
  c->drawRRect(cornered(SkRect::MakeLTRB(E.L, E.fT, E.R, E.fB), 3), fill(white(.04f)));
  SkPathBuilder p;
  const float top = E.fT + 4, base = E.fB;
  for (int i = 0; i <= 96; ++i) {
    const double f = 20 * std::pow(1000., i / 96.);
    const double hp = (f / E.lo) * (f / E.lo), lp = (E.hi / f) * (E.hi / f);
    const double m = std::sqrt(hp / (1 + hp)) * std::sqrt(lp / (1 + lp));
    const float X = E.fx(f), Y = base - (base - top) * (float)m;
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  area(c, p, E.L, E.R, base, down(top, base, withAlpha(kTone, E.band ? .12f : .32f), withAlpha(kTone, .03f)), stroke(withAlpha(kTone, E.band ? .5f : 1.f), 1.6f));
  if (E.band) {  // the part that comes back: steep sides, half an octave to -40 dB
    const float x0 = E.fx(E.b0), x1 = E.fx(E.b1), foot = E.fx(E.b0 * 1.4142) - x0;
    SkPathBuilder q;
    q.moveTo(std::max(E.L, x0 - foot), base); q.lineTo(x0, top); q.lineTo(x1, top); q.lineTo(std::min(E.R, x1 + foot), base);
    c->drawPath(q.detach(), fill(withAlpha(col, .45f)));
    vline(c, x0, top, base, stroke(col, 1.5f)); vline(c, x1, top, base, stroke(col, 1.5f));
  }
}

// a double-click in the strip under the repeats: only an octave and a half around the pointer comes back, or all of it again
bool echoTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const EchoBox E(d, V{d, s}, z);
  if (E.tape || p.y() < E.fT - 2 || p.y() > E.fB + 4) return false;
  s.s["part"] = E.band ? "all" : "band";
  keys.push_back("c:part");
  if (E.band) return true;
  const double f = E.hz(p.x());
  s.v["blo"] = std::round(clampd(f / 1.68, 20, 16000)); s.v["bhi"] = std::round(clampd(f * 1.68, 40, 20000));
  keys.push_back("blo"); keys.push_back("bhi");
  return true;
}

void echoHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  EchoBox E(d, v, z);
  const double tLo = lo(d, "time", .02), tHi = hi(d, "time", 2), fbHi = hi(d, "feedback", 95);
  const double first = std::max(.08, E.mix * 1.6 + .25);
  // the first repeat: the time. As a note value it steps to the note nearest the pointer
  o.push_back(handle("time", E.x(E.time), E.y(std::min(1., first)), d.color, "Time " + (E.synced() ? E.sync : msText(E.time)), {"time", "c:sync"},
                     [E, tLo, tHi](DeviceState& s, SkPoint p, SkPoint) {
                       if (!E.synced()) { s.v["time"] = clampd(E.secs(p.x()), tLo, tHi); return; }
                       const char* best = kEchoNotes[0].name;
                       float off = 1e9f;
                       for (auto& q : kEchoNotes)
                         if (const float d = std::fabs(E.x(q.beats * E.beat) - p.x()); d < off) { off = d; best = q.name; }
                       s.s["sync"] = best;
                     }));
  // the second repeat: its height against the first is the feedback
  const float x2 = E.x(std::min(E.tMax, 2 * E.time));
  o.push_back(handle("fb", x2, E.y(std::min(1., first * E.fb)), d.color, "Feedback " + pct(E.fb * 100), {"feedback"},
                     [E, first, fbHi](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["feedback"] = clampd((E.B - p.y()) / (E.B - E.T) / first * 100, 0, fbHi);
                     }));
  const float mid = (E.fT + E.fB) / 2;
  const double loLo = lo(d, "lowcut", 20), loHi = hi(d, "lowcut", 2000), hiLo = lo(d, "highcut", 1000), hiHi = hi(d, "highcut", 20000);
  o.push_back(handle("lo", E.fx(E.lo), mid, kTone, "Low cut " + hzText(E.lo), {"lowcut"},
                     [E, loLo, loHi](DeviceState& s, SkPoint p, SkPoint) { s.v["lowcut"] = clampd(E.hz(p.x()), loLo, loHi); }));
  o.push_back(handle("hi", E.fx(E.hi), mid, kTone, "High cut " + hzText(E.hi), {"highcut"},
                     [E, hiLo, hiHi](DeviceState& s, SkPoint p, SkPoint) { s.v["highcut"] = clampd(E.hz(p.x()), hiLo, hiHi); }));
  if (!E.band) return;
  const std::string says = "Only " + hzText(E.b0) + " to " + hzText(E.b1) + " comes back";
  o.push_back(handle("blo", E.fx(E.b0), E.fT + 4, d.color, says, {"blo"}, [E](DeviceState& s, SkPoint p, SkPoint) { s.v["blo"] = std::round(clampd(E.hz(p.x()), 20, std::min(16000., E.b1 / 1.12))); }));
  o.push_back(handle("bhi", E.fx(E.b1), E.fT + 4, d.color, says, {"bhi"}, [E](DeviceState& s, SkPoint p, SkPoint) { s.v["bhi"] = std::round(clampd(E.hz(p.x()), std::max(40., E.b0 * 1.12), 20000)); }));
}

// while it sounds: what went in travels along the time and lights every repeat it comes to, as loud as that repeat sounds now
void echoMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const EchoBox E(a.d, V{a.d, a.s}, z);
  const Past& p = past(a, E.tMax + .1);
  liveTrail(c, p, E.x(0), E.R, E.B, 11, false, [&](float px) { return E.secs(px); });
  liveLight(c, p, SkRect::MakeLTRB(E.x(0) - 2, E.y(1), E.x(0) + 2, E.B), 0);
  E.repeats([&](int n, double t, double level) { liveLight(c, p, E.bar(n, t, level), t); });
}
double echoWaits(const DeviceDef& d, const DeviceState& s) { return EchoBox(d, V{d, s}, SkSize::Make(300, 202)).time + .5; }

// ================================================================================================= the reverbs
// Space reverb, Hall, Convolution: the sound, the wait before the room answers, the tail down to silence; under it the band
// the tail keeps (low cut and damping).
struct SpaceBox {
  float L, R, T, B, fT, fB;
  const char* preK;
  const char* loK;  // Keystone calls its low cut "lo" and its pre-delay "pdly"
  double pre, decay, lo, hi, tMax, preHi, decLo, decHi;
  bool frozen, synced;  // synced: the wait is a note value (the engine waits a second at most)
  SpaceBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 24; B = z.height() - 72; fT = z.height() - 42; fB = z.height() - 12;
    preK = d.param("predelay") ? "predelay" : d.param("pdl") ? "pdl" : d.param("pdly") ? "pdly" : "pdel";
    loK = d.param("lowcut") ? "lowcut" : "lo";
    pre = v(preK, 10) / 1000; decay = v("decay", 2); lo = v(loK, 120); hi = v("damp", 6000);
    preHi = pic::hi(d, preK, 200) / 1000; decLo = pic::lo(d, "decay", .2); decHi = pic::hi(d, "decay", 8);
    const double beats = d.choice("psync") ? noteBeats(v.text("psync", "free")) : 0;
    synced = beats > 0;
    if (synced) { pre = std::min(1., beats * beatSecs()); preHi = std::max(preHi, pre); }
    tMax = decHi + preHi;
    frozen = v.text("freeze", "") == "1" || v.text("freeze", "") == "true";
  }
  // short times get room: the first tenth of a second is as wide as the last ten
  float x(double s) const { return L + (R - L) * (float)(std::log1p(clampd(s, 0, tMax) / .05) / std::log1p(tMax / .05)); }
  double secs(float px) const { return .05 * std::expm1(clampd((px - L) / (R - L), 0, 1) * std::log1p(tMax / .05)); }
  float y(double db) const { return T + (B - T) * (float)(clampd(-db, 0, 60) / 60); }
};

void toneBand(SkCanvas* c, const PicArgs& a, float L, float R, float fT, float fB, double lo, double hi, const char* name) {
  text(c, a, name, L, fT - 4, kTone, 9.5f, 0, true);
  text(c, a, hzText(lo) + " to " + hzText(hi), R, fT - 4, white(.5f), 9, 2);
  c->drawRRect(cornered(SkRect::MakeLTRB(L, fT, R, fB), 3), fill(white(.04f)));
  SkPathBuilder p;
  const float top = fT + 4, base = fB;
  for (int i = 0; i <= 96; ++i) {
    const double f = 20 * std::pow(1000., i / 96.);
    const double hp = (f / lo) * (f / lo), lp = (hi / f) * (hi / f);
    const double m = std::sqrt(hp / (1 + hp)) * std::sqrt(lp / (1 + lp));
    const float X = L + (R - L) * (float)(i / 96.), Y = base - (base - top) * (float)m;
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  area(c, p, L, R, base, down(top, base, withAlpha(kTone, .32f), withAlpha(kTone, .03f)), stroke(kTone, 1.6f));
}

void spacePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SpaceBox S(a.d, v, z);
  const SkColor col = a.col;
  text(c, a, "Tail", S.L, 13, col, 9.5f, 0, true);
  text(c, a, S.frozen ? std::string("held") : msText(S.decay) + " \xC2\xB7 after " + (S.synced ? v.text("psync", "") : msText(S.pre)), S.L + 30, 13, white(.5f), 9);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  for (double t : {.1, 1., 10.}) {
    if (t > S.tMax) break;
    vline(c, S.x(t), S.T, S.B + 3, stroke(white(.05f), 1));
    text(c, a, t < 1 ? "100 ms" : fmt("%.0f s", t), S.x(t) + 2, S.B + 10, white(.24f), 8);
  }
  // the sound itself
  c->drawRRect(cornered(SkRect::MakeLTRB(S.x(0) - 1, S.y(0), S.x(0) + 3, S.B), 2), fill(white(a.under ? .25f : .85f)));
  // the room's first answers: a few single echoes at the start of the tail, closer together in a small room
  const double size = a.d.param("size") ? (v("size", 1) - lo(a.d, "size", 0)) / std::max(1e-9, hi(a.d, "size", 1) - lo(a.d, "size", 0)) : .5;
  const float x0 = S.x(S.pre), x1 = S.x(S.pre + (S.frozen ? S.tMax : S.decay));
  for (int i = 0; i < 6; ++i) {
    const double t = S.pre + (.004 + .012 * i * i) * (.5 + size);
    c->drawRect(SkRect::MakeLTRB(S.x(t), S.y(-5 - 4.5 * i), S.x(t) + 1.5f, S.B), fill(withAlpha(col, .55f)));
  }
  // the tail: a straight fall in dB, 60 dB down after the decay time
  SkPathBuilder p;
  p.moveTo(x0, S.y(-3));
  for (int i = 1; i <= 60; ++i) {
    const double u = i / 60., t = S.pre + u * (S.frozen ? S.tMax : S.decay);
    p.lineTo(S.x(t), S.y(S.frozen ? -3 : -3 - 57 * u));
  }
  area(c, p, x0, x1, S.B, down(S.T, S.B, withAlpha(col, .34f), withAlpha(col, .03f)), stroke(col, 2));
  toneBand(c, a, S.L, S.R, S.fT, S.fB, S.lo, S.hi, "Tail tone");
}

// while it sounds: what went in rides down the tail. The white line is how loud the sound of each moment still rings; with
// Freeze no moment is left to tell, so it stands as high as the held sound is loud
void tailMove(SkCanvas* c, SkSize z, const PicArgs& a, double heldDb) {
  const SpaceBox S(a.d, V{a.d, a.s}, z);
  const Past& p = past(a, S.pre + S.decay + .1);
  const float x0 = S.x(S.pre), x1 = S.x(S.pre + (S.frozen ? S.tMax : S.decay)), top = S.y(clampd(p.db(0), -60, 0));
  if (top < S.B - .5f) c->drawRect(SkRect::MakeLTRB(S.x(0) - 1, top, S.x(0) + 3, S.B), fill(white(.9f)));
  SkPathBuilder under, line;
  under.moveTo(x0, S.B);
  const int n = std::max(2, (int)((x1 - x0) / 3));
  bool rings = false, any = false;
  for (int i = 0; i <= n; ++i) {
    const float X = x0 + (x1 - x0) * i / n;
    const double t = S.secs(X), db = S.frozen ? heldDb : p.db(t) - 3 - 57 * std::max(0., t - S.pre) / S.decay;
    const float Y = S.y(clampd(db, -60, 0));
    under.lineTo(X, Y);
    if (db > -60 && !rings) line.moveTo(i ? X - (x1 - x0) / n : X, i ? S.B : Y);  // each hit in the tail is a closed hill
    if (db > -60) line.lineTo(X, Y);
    else if (rings) line.lineTo(X, S.B);
    rings = db > -60;
    any = any || rings;
  }
  if (!any) return;
  under.lineTo(x1, S.B).close();
  c->drawPath(under.detach(), fill(white(.18f)));
  c->drawPath(line.detach(), stroke(white(.9f), 1.4f));
}
void spaceMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { tailMove(c, z, a, dbOf(a.heard->rep(0))); }
double spaceWaits(const DeviceDef& d, const DeviceState& s) { return SpaceBox(d, V{d, s}, SkSize::Make(300, 202)).pre + .5; }

void spaceHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SpaceBox S(d, v, z);
  const std::string pk = S.preK;
  if (S.synced) o.push_back(handle("pre", S.x(S.pre), S.y(-3), d.color, "Pre-delay " + v.text("psync", "") + ", " + msText(S.pre), {"c:psync"}, [S, c = d.choice("psync")](DeviceState& s, SkPoint p, SkPoint) {
    double least = 1e9;  // the note value whose time is closest to the pointer, as the picture is stretched
    for (auto& [id, name] : c->opts) if (const double b = noteBeats(id); b > 0 && b * beatSecs() <= 1)
      if (const double off = std::fabs(S.x(b * beatSecs()) - p.x()); off < least) { least = off; s.s["psync"] = id; }
  }));
  else o.push_back(handle("pre", S.x(S.pre), S.y(-3), d.color, "Pre-delay " + msText(S.pre), {pk},
                     [S, pk](DeviceState& s, SkPoint p, SkPoint) { s.v[pk] = clampd(S.secs(p.x()), 0, S.preHi) * 1000; }));
  o.push_back(handle("decay", S.x(S.pre + S.decay), S.B, d.color, "Decay " + msText(S.decay), {"decay"},
                     [S](DeviceState& s, SkPoint p, SkPoint) { s.v["decay"] = clampd(S.secs(p.x()) - S.pre, S.decLo, S.decHi); }));
  const float mid = (S.fT + S.fB) / 2;
  auto fx = [S](double hz) { return S.L + (S.R - S.L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); };
  auto hz = [S](float px) { return 20 * std::pow(1000., clampd((px - S.L) / (S.R - S.L), 0, 1)); };
  const std::string lk = S.loK;
  const double loLo = lo(d, S.loK, 20), loHi = hi(d, S.loK, 1000), hiLo = lo(d, "damp", 1000), hiHi = hi(d, "damp", 20000);
  o.push_back(handle("lo", fx(S.lo), mid, kTone, "Low cut " + hzText(S.lo), {lk},
                     [hz, lk, loLo, loHi](DeviceState& s, SkPoint p, SkPoint) { s.v[lk] = clampd(hz(p.x()), loLo, loHi); }));
  o.push_back(handle("hi", fx(S.hi), mid, kTone, "Damping " + hzText(S.hi), {"damp"},
                     [hz, hiLo, hiHi](DeviceState& s, SkPoint p, SkPoint) { s.v["damp"] = clampd(hz(p.x()), hiLo, hiHi); }));
}

// ================================================================================================= Keystone
// The reverbs' room picture, and under it the twelve notes: the ones the tail keeps are lit, the root is amber. A click on
// a note makes a scale of its own from there (Key from "Own scale", that Root); the song's scale is taken along.
constexpr float kKeyRow = 34;
SkSize roomOf(SkSize z) { return SkSize::Make(z.width(), z.height() - kKeyRow); }

struct KeyRow {
  float L, R, T, B, cw;
  explicit KeyRow(SkSize z) { L = 12; R = z.width() - 12; T = z.height() - 22; B = z.height() - 8; cw = (R - L) / 12; }
  SkRect cell(int i) const { return SkRect::MakeLTRB(L + i * cw + 1, T, L + (i + 1) * cw - 1, B); }
};
struct KeptKey { int bits = 4095, root = -1; std::string says; };  // bits -1: they change while the song plays

KeptKey keptKey(const V& v) {
  static const char* const kNote[12] = {"C", "C\xE2\x99\xAF", "D", "D\xE2\x99\xAF", "E", "F", "F\xE2\x99\xAF", "G", "G\xE2\x99\xAF", "A", "A\xE2\x99\xAF", "B"};
  const std::string src = v.text("src", "song");
  KeptKey k;
  if (src == "scale") {
    const std::string sc = v.text("scale", "minor");
    const int m = fm::scene::scaleBits(sc);
    k.root = ((std::atoi(v.text("root", "0").c_str()) % 12) + 12) % 12;
    k.bits = fm::scene::rot12(m ? m : fm::scene::scaleBits("minor"), k.root);
    k.says = std::string(kNote[k.root]) + " " + sc;
  } else if (src == "song") {
    const int m = picKeyRoot() < 0 ? 0 : fm::scene::scaleBits(picKeyScale());
    if (!m) k.says = "every note: the song has no key yet";
    else {
      k.root = ((picKeyRoot() % 12) + 12) % 12;
      k.bits = fm::scene::rot12(m, k.root);
      k.says = std::string(kNote[k.root]) + " " + picKeyScale() + ", the song's key";
    }
  } else {
    k.bits = -1;
    k.says = src == "chords" ? "the chord lane's notes" : src == "track" ? (v.text("srcT", "").empty() ? "pick a track to follow" : "the notes of its track") : "the notes it hears";
  }
  return k;
}

void keyRoomPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  spacePaint(c, roomOf(z), a, u);
  V v{a.d, a.s};
  const KeyRow g(z);
  const KeptKey k = keptKey(v);
  const bool out = v.text("side", "keep") == "out";  // the other way round: the key's notes are hollow, the rest rings
  const float x = g.L + text(c, a, out ? "Takes out" : "Keeps", g.L, g.T - 5, a.col, 9.5f, 0, true) + 6;
  text(c, a, k.says, x, g.T - 5, white(.6f), 9);
  static const char* const kLetter[12] = {"C", "", "D", "", "E", "F", "", "G", "", "A", "", "B"};
  for (int i = 0; i < 12; ++i) {
    const SkRect r = g.cell(i);
    const bool on = k.bits >= 0 && (k.bits >> i & 1), black = !*kLetter[i];
    if (on && out) c->drawRoundRect(r.makeInset(.5f, .5f), 2, 2, stroke(withAlpha(i == k.root ? kAmber : a.col, .85f), 1));
    else c->drawRoundRect(r, 2, 2, fill(on ? withAlpha(i == k.root ? kAmber : a.col, .85f) : white(k.bits < 0 ? .06f : out ? .16f : black ? .03f : .075f)));
    if (!black) text(c, a, kLetter[i], r.centerX(), r.centerY() + 3, on && !out ? SkColorSetARGB(220, 0, 0, 0) : white(.4f), 8, 1, true);
  }
}
void keyRoomHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi& u, std::vector<PicHandle>& o) { spaceHandles(d, s, roomOf(z), u, o); }

// the engine tells, for each hop, {the notes of the chord as bits, the peaks in and out, Freeze, how loud each of 48 notes is that
// it keeps, how loud each of the 12 notes is that it takes away}: they stand in the keys, white what stays, dim what goes
bool keyRoomTold(const std::vector<float>& r) { return r.size() >= 64 && (r[1] > kQuiet || r[2] > kQuiet); }
void keyRoomMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const KeyRow g(z);
  std::vector<Drop> x;
  for (size_t i = 0; i < 12; ++i) {
    double kept = 0;
    for (size_t o = 0; o < 4; ++o) kept += a.heard->rep(4 + o * 12 + i) * a.heard->rep(4 + o * 12 + i);
    x.push_back({dbOf(std::sqrt(kept)), 40});
    x.push_back({dbOf(a.heard->rep(52 + i)), 40});
  }
  const auto& q = falling(a, x);
  for (int i = 0; i < 12; ++i) {  // at the edges of a key, its letter stays readable
    const SkRect r = g.cell(i);
    auto top = [&](double db) { return r.bottom() - r.height() * (float)clampd((db + 60) / 50, 0, 1); };
    liveBar(c, r.left(), r.bottom(), top(q[(size_t)i * 2]), SK_ColorWHITE);
    liveBar(c, r.right() - 3, r.bottom(), top(q[(size_t)i * 2 + 1]), kAmber);
  }
  tailMove(c, roomOf(z), a, dbOf(a.heard->rep(2)));
}

bool keyRoomTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const KeyRow g(z);
  if (p.y() >= g.T - 17 && p.y() < g.T - 3 && p.x() >= g.L && p.x() < g.L + 50) {  // the word: Keeps or Takes out
    std::string& side = s.s["side"];
    side = side == "out" ? "keep" : "out";
    keys.push_back("c:side");
    return true;
  }
  if (p.y() < g.T - 3 || p.y() > g.B + 3 || p.x() < g.L || p.x() >= g.R) return false;
  const std::string note = std::to_string(std::min(11, (int)((p.x() - g.L) / g.cw)));
  auto now = [&](const char* k, const char* dflt) { auto it = s.s.find(k); return it == s.s.end() || it->second.empty() ? std::string(dflt) : it->second; };
  if (now("src", "song") == "scale" && now("root", "0") == note) return false;
  if (now("src", "song") != "scale") {
    if (now("src", "song") == "song" && picKeyRoot() >= 0 && picKeyScale() != "locrian" && fm::scene::scaleBits(picKeyScale())) s.s["scale"] = picKeyScale();
    s.s["src"] = "scale";
  }
  s.s["root"] = note;
  keys.push_back("c:root");  // the whole state goes to the song with it: one step to undo
  return true;
}

// ================================================================================================= Clipper
// Level in to level out, like the Compressor: the line climbs with the drive and stops at the ceiling.
struct ClipBox {
  float L, T, W, H;
  double gain, ceil, knee;
  ClipBox(const V& v, SkSize z) {
    L = 12; T = 24; W = z.width() - 24; H = z.height() - 24 - 16;
    gain = v("gain", 0); ceil = v("ceil", -.3); knee = v("knee", 25) / 100 * 12;
  }
  float x(double db) const { return L + W * (float)((clampd(db, -36, 0) + 36) / 36); }
  float y(double db) const { return T + H * (float)((6 - clampd(db, -36, 6)) / 42); }
  double out(double in) const {
    const double u = in + gain, over = u - ceil;
    if (knee > 0 && 2 * std::fabs(over) <= knee) return u - (over + knee / 2) * (over + knee / 2) / (2 * knee);
    return over > 0 ? ceil : u;
  }
};

void clipPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  ClipBox B(v, z);
  const SkColor col = a.col;
  for (double g : {-24., -12.}) vline(c, B.x(g), B.T, B.T + B.H, stroke(white(.05f), 1));
  for (double g : {-24., -12., 0.}) hline(c, B.y(g), B.L, B.L + B.W, stroke(white(g == 0 ? .12f : .05f), 1));
  c->drawRect(SkRect::MakeXYWH(B.L, B.T, B.W, B.H), stroke(white(.1f), 1));
  c->drawLine(B.x(-36), B.y(-36), B.x(0), B.y(0), stroke(white(.16f), 1, true, 2, 3));
  // what is cut away: between the line without a ceiling and the ceiling
  c->save();
  c->clipRect(SkRect::MakeXYWH(B.L, B.T, B.W, B.H));
  SkPathBuilder cut, line;
  bool any = false;
  for (int i = 0; i <= 144; ++i) {
    const double in = -36 + i * .25, o = B.out(in);
    if (i) line.lineTo(B.x(in), B.y(o)); else line.moveTo(B.x(in), B.y(o));
    if (in + B.gain > o + .05) { if (any) cut.lineTo(B.x(in), B.y(in + B.gain)); else { cut.moveTo(B.x(in), B.y(o)); cut.lineTo(B.x(in), B.y(in + B.gain)); any = true; } }
  }
  if (any) {
    for (int i = 144; i >= 0; --i) {
      const double in = -36 + i * .25, o = B.out(in);
      if (in + B.gain > o + .05) cut.lineTo(B.x(in), B.y(o));
    }
    cut.close();
    c->drawPath(cut.detach(), fill(withAlpha(kAmber, .16f)));
  }
  hline(c, B.y(B.ceil), B.L, B.L + B.W, stroke(withAlpha(kAmber, .6f), 1, true, 3, 3));
  area(c, line, B.L, B.L + B.W, B.T + B.H, down(B.T, B.T + B.H, withAlpha(col, .28f), withAlpha(col, .02f)), stroke(col, 2));
  c->restore();
  text(c, a, "Level", B.L, 13, col, 9.5f, 0, true);
  text(c, a, fmt("+%.1f dB into %.1f dB", B.gain, B.ceil), B.L + 38, 13, white(.5f), 9);
  text(c, a, "in \xE2\x86\x92", B.L + B.W, B.T + B.H + 11, white(.32f), 8, 2);
  text(c, a, "cut", B.x(-2), B.y(std::min(6., B.ceil + 4)) + 3, withAlpha(kAmber, B.gain > .5 ? .7f : 0), 8, 2);
}

// the engine tells {the most it cut in dB, the peak behind the drive, the peak that comes out}
bool clipTold(const std::vector<float>& r) { return r.size() >= 3 && r[1] > kQuiet; }
void clipMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const ClipBox B(V{a.d, a.s}, z);
  const auto& q = falling(a, {{dbOf(a.heard->rep(1)), 40}, {std::max(0., a.heard->rep(0)), 40}});
  liveSpot(c, B.x(q[0] - B.gain), B.y(q[0]), B.y(q[0] - q[1]));
  liveDb(c, a, q[1], B.L + B.W - 4, B.T + B.H - 6);
}

void clipHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  ClipBox B(v, z);
  o.push_back(handle("ceil", B.x(0), B.y(B.out(0)), kAmber, fmt("Ceiling %.1f dB", B.ceil), {"ceil"},
                     [B](DeviceState& s, SkPoint, SkPoint q) { s.v["ceil"] = clampd(B.ceil - q.y() / B.H * 42, -24, 0); }));
  // a point low on the line: lifting it is more drive
  const double at = -30;
  o.push_back(handle("gain", B.x(at), B.y(B.out(at)), d.color, fmt("Drive +%.1f dB", B.gain), {"gain"},
                     [B](DeviceState& s, SkPoint, SkPoint q) { s.v["gain"] = clampd(B.gain - q.y() / B.H * 42, 0, 24); }));
  const double corner = clampd(B.ceil - B.gain, -36, 0);
  PicHandle k = handle("knee", B.x(corner), B.y(B.out(corner)), kSoft, fmt("Shape %.0f%%", B.knee / 12 * 100), {"knee"},
                       [B](DeviceState& s, SkPoint, SkPoint q) { s.v["knee"] = clampd(B.knee / 12 * 100 - q.x() / B.W * 200, 0, 100); });
  k.look = PicHandle::Ring;
  k.reach = 9;
  o.push_back(k);
}

// ================================================================================================= Saturate (three bands)
// The spectrum in three parts. The two lines between them are the splits; each part's bar is how hard it is driven, the
// mark on it its level.
struct SatBox {
  float L, R, T, B;
  double x1, x2, dr[3], lv[3];
  SatBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 38; B = z.height() - 30;
    x1 = v("x1", 150); x2 = v("x2", 2500);
    dr[0] = v("d1", 20); dr[1] = v("d2", 20); dr[2] = v("d3", 20);
    lv[0] = v("l1", 0); lv[1] = v("l2", 0); lv[2] = v("l3", 0);
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double pc) const { return B - (B - T) * (float)clampd(pc / 100, 0, 1); }
  float ly(double db) const { return B - (B - T) * (float)((clampd(db, -24, 12) + 24) / 36); }
  float left(int i) const { return i == 0 ? L : x(i == 1 ? x1 : x2); }
  float right(int i) const { return i == 2 ? R : x(i == 0 ? x1 : x2); }
};

void satPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SatBox S(v, z);
  static const char* nm[3] = {"Low", "Mid", "High"};
  static const char* mk[3] = {"m1", "m2", "m3"};
  text(c, a, "Drive per band", S.L, 13, a.col, 9.5f, 0, true);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  for (int i = 0; i < 3; ++i) {
    const float l = S.left(i) + 2, r = S.right(i) - 2, mid = (l + r) / 2;
    c->drawRRect(cornered(SkRect::MakeLTRB(l, S.T, r, S.B), 3), fill(withAlpha(kBand[i], .05f)));
    const float top = S.y(S.dr[i]);
    c->drawRRect(cornered(SkRect::MakeLTRB(l, top, r, S.B), 3), down(top, S.B, withAlpha(kBand[i], .5f), withAlpha(kBand[i], .08f)));
    hline(c, top, l, r, stroke(kBand[i], 2));
    hline(c, S.ly(S.lv[i]), mid - 9, mid + 9, stroke(white(.75f), 1.5f));
    if (r - l > 30) {
      text(c, a, nm[i], mid, S.T - 5, kBand[i], 9, 1, true);
      std::string m = v.text(mk[i], "tube");
      if (!m.empty()) m[0] = (char)std::toupper((unsigned char)m[0]);
      text(c, a, m, mid, S.B + 11, white(.45f), 8.5f, 1);
      text(c, a, pct(S.dr[i]), mid, S.B + 22, white(.3f), 8, 1);
    }
  }
}

// the engine tells {.., .., for each band the peak that goes into its curve}: a bar at the band's left edge, amber from where the
// curves begin to bend (1)
bool satTold(const std::vector<float>& r) { return r.size() >= 5 && r[0] > kQuiet; }
void satMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const SatBox S(V{a.d, a.s}, z);
  const auto& q = falling(a, {{dbOf(a.heard->rep(2)), 40}, {dbOf(a.heard->rep(3)), 40}, {dbOf(a.heard->rep(4)), 40}});
  auto y = [&](double db) { return S.B - (S.B - S.T) * (float)clampd((db + 24) / 66, 0, 1); };
  for (int i = 0; i < 3; ++i) {
    const float x = S.left(i) + 4;
    liveBar(c, x, S.B, std::max(y(q[(size_t)i]), y(0)), SK_ColorWHITE);
    liveBar(c, x, y(0), y(q[(size_t)i]), kAmber);
  }
}

void satHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SatBox S(v, z);
  static const char* dk[3] = {"d1", "d2", "d3"};
  static const char* lk[3] = {"l1", "l2", "l3"};
  static const char* nm[3] = {"Low", "Mid", "High"};
  for (int i = 0; i < 3; ++i) {
    const float mid = (S.left(i) + S.right(i)) / 2;
    const std::string k = dk[i], l = lk[i];
    o.push_back(handle(k, mid - 12, S.y(S.dr[i]), kBand[i], std::string(nm[i]) + " drive " + pct(S.dr[i]), {k},
                       [S, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd((S.B - p.y()) / (S.B - S.T) * 100, 0, 100); }));
    PicHandle h = handle(l, mid + 12, S.ly(S.lv[i]), SK_ColorWHITE, std::string(nm[i]) + fmt(" level %.1f dB", S.lv[i]), {l},
                         [S, l](DeviceState& s, SkPoint p, SkPoint) { s.v[l] = clampd((S.B - p.y()) / (S.B - S.T) * 36 - 24, -24, 12); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
  const double a1 = lo(d, "x1", 40), b1 = hi(d, "x1", 800), a2 = lo(d, "x2", 800), b2 = hi(d, "x2", 12000);
  PicHandle s1 = handle("x1", S.x(S.x1), S.B, SK_ColorWHITE, "Low split " + hzText(S.x1), {"x1"},
                        [S, a1, b1](DeviceState& s, SkPoint p, SkPoint) { s.v["x1"] = clampd(S.hz(p.x()), a1, b1); });
  s1.look = PicHandle::Line; s1.y1 = S.T;  // named at its foot: the chips of the splits stand under the bands, off the presets
  o.push_back(s1);
  PicHandle s2 = handle("x2", S.x(S.x2), S.B, SK_ColorWHITE, "High split " + hzText(S.x2), {"x2"},
                        [S, a2, b2](DeviceState& s, SkPoint p, SkPoint) { s.v["x2"] = clampd(S.hz(p.x()), a2, b2); });
  s2.look = PicHandle::Line; s2.y1 = S.T;  // named at its foot: the chips of the splits stand under the bands, off the presets
  o.push_back(s2);
}

}  // namespace

void lastFxPics(std::map<std::string, InstPic>& o);  // fx_pics5.cpp: Echo Tape, Vector Delay, Voice
void duckAndHolePics(std::map<std::string, InstPic>& o);  // fx_pics6.cpp
void bounceAndRackPics(std::map<std::string, InstPic>& o);  // fx_pics7.cpp
void singPics(std::map<std::string, InstPic>& o);  // fx_pics8.cpp
void synapsePics(std::map<std::string, InstPic>& o);  // fx_pics9.cpp
void waterPics(std::map<std::string, InstPic>& o);    // fx_pics10.cpp
// creative devices, group Time
void abacusPics(std::map<std::string, InstPic>& o);  // fx_pics_abac.cpp
void colibriPics(std::map<std::string, InstPic>& o);  // fx_pics_colib.cpp
void badSignalPics(std::map<std::string, InstPic>& o);  // fx_pics_bsig.cpp
void punchCardPics(std::map<std::string, InstPic>& o);  // fx_pics_pcard.cpp
void talaveraPic(std::map<std::string, InstPic>& o);  // fx_pics_tala.cpp (G3 spectrum)
void chimeraPic(std::map<std::string, InstPic>& o);  // fx_pics_chim.cpp (G3 spectrum)
void dunePic(std::map<std::string, InstPic>& o);     // fx_pics_dune.cpp (G3 spectrum)
// group Ringing and feedback
void ceibaPics(std::map<std::string, InstPic>& o);  // fx_pics_ceiba.cpp
void obsidPics(std::map<std::string, InstPic>& o);  // fx_pics_obsid.cpp
void serpPics(std::map<std::string, InstPic>& o);  // fx_pics_serp.cpp
// group G5
void throatFxPic(std::map<std::string, InstPic>& o);  // inst_pics7.cpp
void bodyFxPics(std::map<std::string, InstPic>& o);   // inst_pics4.cpp: Resonant Matter, Filament, Lattice
void moreFxPics(std::map<std::string, InstPic>& o);  // fx_pics2.cpp: the filters, Limiter, Gate, Glue, Drive, Chorus, Phaser

const InstPic* fxPic(const std::string& type) {
  static const std::map<std::string, InstPic> m = [] {
    std::map<std::string, InstPic> o;
    auto shows = [&](const char* type, bool (*told)(const std::vector<float>&), void (*move)(SkCanvas*, SkSize, const PicArgs&, const PicUi&)) {
      o[type].told = told;
      o[type].move = move;
    };
    o["comp"] = {330, compPaint, compHandles};
    shows("comp", compTold, compMove);
    o["delay"] = {300, echoPaint, echoHandles};
    o["tdelay"] = {300, echoPaint, echoHandles};
    o["reverb"] = {300, spacePaint, spaceHandles};
    o["hall"] = {300, spacePaint, spaceHandles};
    o["conv"] = {300, spacePaint, spaceHandles};
    for (const char* type : {"delay", "tdelay"}) { shows(type, addsTold, echoMove); o[type].waits = echoWaits; }
    o["delay"].twice = echoTwice;
    for (const char* type : {"reverb", "hall", "conv"}) { shows(type, addsTold, spaceMove); o[type].waits = spaceWaits; }
    InstPic key{260, keyRoomPaint, keyRoomHandles};  // In key: the same room picture as the other reverbs, and the notes it keeps
    key.tap = keyRoomTap;
    o["kstone"] = key;
    shows("kstone", keyRoomTold, keyRoomMove);
    o["clip"] = {260, clipPaint, clipHandles};
    shows("clip", clipTold, clipMove);
    o["sat"] = {300, satPaint, satHandles};
    shows("sat", satTold, satMove);
    moreFxPics(o);
    lastFxPics(o);
    duckAndHolePics(o);
    bounceAndRackPics(o);
    singPics(o);
    synapsePics(o);
    talaveraPic(o);
    chimeraPic(o);
    dunePic(o);
    waterPics(o);
    bodyFxPics(o);
    // creative devices, group Time
    abacusPics(o);
    colibriPics(o);
    badSignalPics(o);
    punchCardPics(o);
    // group Ringing and feedback
    ceibaPics(o);
    obsidPics(o);
    serpPics(o);
    // group G5
    throatFxPic(o);
    return o;
  }();
  auto it = m.find(type);
  return it == m.end() ? nullptr : &it->second;
}

}  // namespace fn::dev
