// Fortuan Native: the note effects' pictures you can take hold of (24 Dec 2026), the same touch engine as fx_pics.cpp and
// fx_pics2.cpp. Grey = the notes as they are played, the device's colour = the notes the instrument gets. Every picture
// follows the engine (engine/core/dev_notefx2.h, dev_notefx3.h, dev_midifx.h); nothing here has a timer.
//   Note Delay, Note Length   the time itself, on an axis with the song's note values: drag the note's start or its end
//   Strum                     a chord going out note by note: the last note is the time, the bars under it who is loudest
//   Quantize                  notes and the lines they are pulled to: how far, the swung line, the zone that is left alone
//   Velocity                  how hard it is played to how hard it sounds: two corners and the bend between them
//   Note Filter               a box over the keyboard: which keys, how hard
//   Latch, Mono               every way it can work, drawn one under the other: click the one you want
//   Randomize                 the band the notes may land in, and how many of them move
//   Note Repeats, Accent      the row of hits: how long, how they fade, where the loud ones stand
//   Harmonize                 the chord's notes and how loud the added ones are
//   Step Sequencer            the row to draw: a pitch and a level for every step
//   Arpeggiator               the notes a held chord becomes, over the steps that shape them (panel.cpp draws those with the pointer)
//   Bend, Note LFO            the pitch over the time of one note
//   MIDI Toolkit              the played note, what it becomes, and the keys that may pass
//   Phase Rotate, Sample Delay   the wave before and after
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>

#include "devices/inst_pics_kit.h"
#include "devices/pic_tools.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {

float hash(int i) {
  uint32_t h = (uint32_t)i * 2654435761u + 0x9e3779b9u;
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  return (h & 0xFFFF) / 65535.f;
}

double beatsOf(const std::string& s) {
  static const struct { const char* k; double b; } N[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1. / 3}, {"1/8", .5},
      {"1/8 dotted", .75}, {"1/4 triplet", 2. / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}};
  for (const auto& n : N) if (s == n.k) return n.b;
  return 0;
}
double beatSecs() { return 60 / std::max(20., picTempo()); }

void bar(SkCanvas* c, float x0, float x1, float y, float h, SkColor col) {
  c->drawRoundRect(SkRect::MakeLTRB(x0, y - h / 2, std::max(x0 + 2.5f, x1), y + h / 2), 2, 2, fill(col));
}
constexpr float kGhost = .2f;  // how light the played notes are
void head(SkCanvas* c, const PicArgs& a, const std::string& name, const std::string& says) {
  const float w = text(c, a, name, 10, 14, a.col, 9.5f, 0, true);
  text(c, a, says, 10 + w + 7, 14, white(.55f), 9.5f);
}
void foot(SkCanvas* c, const PicArgs& a, SkSize z, const std::string& s) { text(c, a, s, 10, z.height() - 8, white(.4f), 9); }

// ------------------------------------------------------------------------------------------------- a time: ms or a note value
// The devices take a time as a dial in ms or, when a note value is chosen, as that. Dragging moves whichever is on: the
// dial, or the choice to the note value nearest the pointer.
struct Time {
  double sec = 0, loMs = 0, hiMs = 2000;
  std::string sync;
  std::vector<std::pair<std::string, double>> notes;  // the values to choose from, in seconds
  Time(const DeviceDef& d, const V& v, double dflt) {
    loMs = lo(d, "ms", 0); hiMs = hi(d, "ms", 2000);
    sync = v.text("sync", "off");
    if (const ChoiceDef* q = d.choice("sync"))
      for (auto& o : q->opts) if (const double b = beatsOf(o.first); b > 0) notes.push_back({o.first, b * beatSecs()});
    sec = synced() ? beatsOf(sync) * beatSecs() : v("ms", dflt) / 1000;
  }
  bool synced() const { return beatsOf(sync) > 0; }
  std::string says() const { return synced() ? sync + " note" : msText(sec); }
  std::vector<std::string> keys() const { return {"ms", "c:sync"}; }
  void set(DeviceState& s, double to) const {
    if (!synced()) { s.v["ms"] = clampd(to * 1000, loMs, hiMs); return; }
    double off = 1e9;
    for (auto& n : notes)
      if (const double e = std::fabs(std::log(std::max(1e-3, to) / n.second)); e < off) { off = e; s.s["sync"] = n.first; }
  }
};

// seconds from left to right, the short ones with more room, and the song's note values as lines
struct Axis {
  float L = 10, R = 186;
  double most = 2;
  float x(double s) const { return L + (R - L) * (float)std::sqrt(clampd(s, 0, most) / most); }
  double secs(float px) const { const double u = clampd((px - L) / (R - L), 0, 1); return u * u * most; }
  void lines(SkCanvas* c, const PicArgs& a, float T, float B) const {
    float last = L + 8;
    for (const char* n : {"1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars"}) {
      const double s = beatsOf(n) * beatSecs();
      if (s > most || x(s) - last < 20) continue;
      last = x(s);
      vline(c, last, T, B, stroke(white(.07f), 1));
      if (last + 2 + 4.1f * std::char_traits<char>::length(n) < R + 9) text(c, a, n, last + 2, B + 10, white(.32f), 8);
    }
    hline(c, B, L, R, stroke(white(.12f), 1));
  }
};

// ================================================================================================= Note Delay
struct DelayBox {
  Axis X;
  float T, B, row;
  Time t;
  DelayBox(const DeviceDef& d, const V& v, SkSize z) : t(d, v, 120) {
    X.L = 12; X.R = z.width() - 12; X.most = std::max(2., t.sec * 1.05); T = 30; B = z.height() - 26; row = (B - T) / 4;
  }
  float y(int i) const { return B - row * (i + 1); }
};
constexpr float kNoteW = 34;

void ndelayPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const DelayBox g(a.d, v, z);
  head(c, a, "Later", g.t.says());
  g.X.lines(c, a, g.T, g.B);
  const float x = g.X.x(g.t.sec);
  for (int i = 0; i < 3; ++i) {
    bar(c, g.X.L, std::min(g.X.L + kNoteW, g.X.R), g.y(i) + 9, 4, white(kGhost));
    c->drawLine(g.X.L, g.y(i), x, g.y(i), stroke(withAlpha(a.col, .35f), 1, true));
    bar(c, x, std::min(x + kNoteW, z.width() - 4), g.y(i), 8, withAlpha(a.col, .95f));
  }
}
void ndelayHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const DelayBox g(d, v, z);
  o.push_back(handle("ms", g.X.x(g.t.sec), g.y(1), SK_ColorWHITE, "Later by " + g.t.says(), g.t.keys(),
                     [g](DeviceState& s, SkPoint p, SkPoint) { g.t.set(s, g.X.secs(p.x())); }));
}

// ================================================================================================= Note Length
struct LenBox {
  Axis X;
  float T, B, row, vx;
  Time t;
  double vel;
  bool rel;
  static constexpr double kHeld[4] = {.55, .1, .3, 1.1};  // how long the four example notes are played
  LenBox(const DeviceDef& d, const V& v, SkSize z) : t(d, v, 200) {
    rel = v.text("trig", "press") == "release";
    vel = v("vel", 0);
    X.L = 12; X.R = z.width() - 34; X.most = 5.2; T = 30; B = z.height() - 26; row = (B - T) / 4.4f;
    vx = z.width() - 15;
  }
  float y(int i) const { return T + 12 + row * i; }
  double from(int i) const { return rel ? kHeld[i] : 0; }
  float vy(double q) const { return B - (B - T - 8) * (float)clampd(q / 127, 0, 1); }
};
void nlenPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const LenBox g(a.d, v, z);
  head(c, a, "Length", g.t.says() + (g.rel ? " from the release" : ""));
  g.X.lines(c, a, g.T, g.B);
  for (int i = 0; i < 4; ++i) {
    bar(c, g.X.L, g.X.x(LenBox::kHeld[i]), g.y(i) + 9, 4, white(kGhost));
    bar(c, g.X.x(g.from(i)), g.X.x(g.from(i) + g.t.sec), g.y(i), 8, withAlpha(a.col, .95f));
  }
  const SkRect r = SkRect::MakeLTRB(g.vx - 5, g.T + 8, g.vx + 5, g.B);
  c->drawRoundRect(r, 2, 2, fill(white(.06f)));
  if (g.vel >= 1) c->drawRoundRect(SkRect::MakeLTRB(r.left(), g.vy(g.vel), r.right(), g.B), 2, 2, fill(withAlpha(kAmber, .5f)));
  text(c, a, g.vel >= 1 ? fmt("%.0f", g.vel) : "vel", g.vx, g.B + 10, withAlpha(kAmber, .8f), 8, 1);
}
void nlenHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const LenBox g(d, v, z);
  o.push_back(handle("ms", g.X.x(g.from(0) + g.t.sec), g.y(0), SK_ColorWHITE, "Length " + g.t.says(), g.t.keys(),
                     [g](DeviceState& s, SkPoint p, SkPoint) { g.t.set(s, g.X.secs(p.x()) - g.from(0)); }));
  o.push_back(handle("vel", g.vx, g.vy(g.vel), kAmber, g.vel >= 1 ? fmt("Velocity %.0f", g.vel) : "Velocity as played", {"vel"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["vel"] = std::round(clampd((g.B - p.y()) / (g.B - g.T - 8) * 127, 0, 127)); }));
}

// ================================================================================================= Strum
struct StrumBox {
  float L, R, T, B, base, tall, per;  // per: points a second
  double step, grace, tilt;
  Time t;
  std::string dir;
  StrumBox(const DeviceDef& d, const V& v, SkSize z) : t(d, v, 30) {
    L = 16; R = z.width() - 16; T = 34; B = z.height() - 78; base = z.height() - 24; tall = 36;
    grace = v("grace", 0) / 1000; tilt = v("tilt", 0) / 100; step = t.sec; dir = v.text("dir", "up");
    per = (R - L - 12) / (float)std::max(.98, grace + 3 * step);
  }
  bool down() const { return dir == "down"; }
  float x(int i) const { return L + (float)(grace + i * step) * per; }
  float y(int i) const { return B - 6 - (B - T - 12) * (down() ? 3 - i : i) / 3.f; }
  float col(int i) const { return L + (R - L) * (i + .5f) / 4; }  // the loudness bars, first note to last
  double vol(int i) const { return clampd(.62 * (1 + tilt * (i / 3. - .5) * 1.2), .02, 1); }
};
void nstrumPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const StrumBox g(a.d, v, z);
  const std::string way = g.dir == "alt" ? "up, then down" : g.dir == "rand" ? "by chance" : g.dir;
  head(c, a, "Strum", g.t.says() + " each, " + way);
  if (g.grace > 0) {
    c->drawRect(SkRect::MakeLTRB(g.L, g.T - 4, g.x(0), g.B + 4), fill(withAlpha(kSoft, .12f)));
    vline(c, g.x(0), g.T - 4, g.B + 4, stroke(withAlpha(kSoft, .5f), 1, true));
  }
  vline(c, g.L, g.T - 4, g.B + 4, stroke(white(.35f), 2));  // the chord is pressed here
  for (int i = 0; i < 4; ++i) {
    bar(c, g.x(i), g.R, g.y(i), 7, withAlpha(a.col, (float)(.35 + .6 * g.vol(i))));
    c->drawRoundRect(SkRect::MakeLTRB(g.col(i) - 14, g.base - g.tall * (float)g.vol(i), g.col(i) + 14, g.base), 2, 2, fill(withAlpha(kAmber, .6f)));
  }
  hline(c, g.base, g.L, g.R, stroke(white(.12f), 1));
  text(c, a, "Loudness", g.L, z.height() - 10, withAlpha(kAmber, .8f), 9);
  text(c, a, std::fabs(g.tilt) < .005 ? "even" : g.tilt > 0 ? "the last loudest" : "the first loudest", g.R, z.height() - 10, white(.45f), 9, 2);
}
void nstrumHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const StrumBox g(d, v, z);
  o.push_back(handle("ms", g.x(3), g.y(3), SK_ColorWHITE, g.t.says() + " each", g.t.keys(),
                     [g](DeviceState& s, SkPoint p, SkPoint) { g.t.set(s, std::max(0., ((p.x() - g.L) / g.per - g.grace) / 3)); }));
  o.push_back(handle("tilt", g.col(3), g.base - g.tall * (float)g.vol(3), kAmber, fmt("Tilt %+.0f%%", g.tilt * 100), {"tilt"},
                     [g](DeviceState& s, SkPoint, SkPoint q) { s.v["tilt"] = std::round(clampd(g.tilt * 100 - q.y() * 2, -100, 100)); }));
  PicHandle k = handle("grace", g.x(0), (g.T + g.B) / 2, kSoft, fmt("Waits %.0f ms for the whole chord", g.grace * 1000), {"grace"},
                       [g](DeviceState& s, SkPoint p, SkPoint) { s.v["grace"] = clampd((p.x() - g.L) / g.per * 1000, 0, 80); });
  k.look = PicHandle::Ring;
  k.reach = 9;
  o.push_back(k);
}

// ================================================================================================= Quantize
struct QuantBox {
  float L, R, T, B, w;
  double amt, sw, forg, grid;
  static constexpr double kPlayed[6] = {.42, 1.72, 2.3, 4.08, 5.45, 6.6};  // where the example notes are played, in grid steps
  QuantBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 32; B = z.height() - 34; w = (R - L) / 8;
    amt = v("amt", 100) / 100; sw = v("swing", 0) / 100; forg = v("forg", 0) / 100; grid = std::max(.125, beatsOf(v.text("grid", "1/16")));
  }
  double line(int i) const { return i + ((i & 1) ? sw * .5 : 0); }
  float x(double u) const { return L + w * (float)u; }
  float y(int i) const { return T + 10 + (B - T - 24) * i / 5.f; }
  double wait(int i) const {  // how far note i has to go to the next line
    int k = (int)std::floor(kPlayed[i]);
    while (line(k) > kPlayed[i]) --k;
    return kPlayed[i] - line(k) > forg + 1e-9 ? line(k + 1) - kPlayed[i] : 0;
  }
};
void nquantPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const QuantBox g(v, z);
  head(c, a, "Grid " + v.text("grid", "1/16"), pct(g.amt * 100) + (g.sw > 0 ? ", swing " + pct(g.sw * 100) : ""));
  for (int i = 0; i <= 8; ++i) {
    const float x = g.x(g.line(i));
    if (g.forg > 0 && i < 8) c->drawRect(SkRect::MakeLTRB(x, g.T, x + g.w * (float)g.forg, g.B), fill(withAlpha(kTone, .1f)));
    vline(c, x, g.T, g.B, stroke(white(i % 2 ? .13f : .24f), 1));
  }
  for (int i = 0; i < 6; ++i) {
    const double at = QuantBox::kPlayed[i], to = at + g.wait(i) * g.amt;
    bar(c, g.x(at), g.x(at + .7), g.y(i) + 9, 4, white(kGhost));
    if (to > at) c->drawLine(g.x(at), g.y(i), g.x(to), g.y(i), stroke(withAlpha(a.col, .4f), 1, true));
    bar(c, g.x(to), std::min(g.R + 8, g.x(to + .7)), g.y(i), 7, withAlpha(a.col, .95f));
  }
  foot(c, a, z, g.forg > 0 ? "Green: a hair late is left alone" : "Notes wait for the next line");
}
void nquantHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const QuantBox g(v, z);
  constexpr int k = 2;  // the third note: early in its step, so its way is long
  const double from = QuantBox::kPlayed[k], way = std::max(.2, g.line(3) - from);
  o.push_back(handle("amt", g.x(from + (g.wait(k) > 0 ? way * g.amt : 0)), g.y(k), SK_ColorWHITE, "Amount " + pct(g.amt * 100), {"amt"},
                     [g, way](DeviceState& s, SkPoint, SkPoint q) { s.v["amt"] = std::round(clampd(g.amt * 100 + q.x() / (g.w * way) * 100, 0, 100)); }));
  PicHandle l = handle("swing", g.x(g.line(1)), g.B, kSoft, "Swing " + pct(g.sw * 100), {"swing"},
                       [g](DeviceState& s, SkPoint, SkPoint q) { s.v["swing"] = std::round(clampd(g.sw * 100 + q.x() / g.w * 200, 0, 75)); });
  l.look = PicHandle::Line;
  l.y1 = g.T;
  l.reach = 6;
  o.push_back(l);
  PicHandle f = handle("forg", g.x(g.line(6) + g.forg), g.B - 6, kTone, "Leaves alone the first " + pct(g.forg * 100) + " of a step", {"forg"},
                       [g](DeviceState& s, SkPoint, SkPoint q) { s.v["forg"] = std::round(clampd(g.forg * 100 + q.x() / g.w * 100, 0, 50)); });
  f.look = PicHandle::Ring;
  f.reach = 9;
  o.push_back(f);
}

// ================================================================================================= Velocity
struct VelBox {
  float L, R, T, B;
  double lo_, hi_, olo, ohi, drive, rnd;
  bool gate;
  VelBox(const V& v, SkSize z) {
    L = 14; R = z.width() - 14; T = 32; B = z.height() - 26;
    lo_ = v("lo", 1); hi_ = v("hi", 127); olo = v("olo", 1); ohi = v("ohi", 127); drive = v("drive", 0) / 100; rnd = v("rnd", 0);
    gate = v.text("mode", "clip") == "gate";
  }
  float x(double q) const { return L + (R - L) * (float)clampd((q - 1) / 126, 0, 1); }
  float y(double q) const { return B - (B - T) * (float)clampd((q - 1) / 126, 0, 1); }
  double qx(float px) const { return 1 + 126 * clampd((px - L) / (R - L), 0, 1); }
  double qy(float py) const { return 1 + 126 * clampd((B - py) / (B - T), 0, 1); }
  double out(double q) const {  // as dev_notefx2.h's Velocity::shape
    const double a = std::min(lo_, hi_), b = std::max(lo_, hi_), u = b - a < 1e-6 ? (q >= b ? 1 : 0) : clampd((q - a) / (b - a), 0, 1);
    return olo + std::pow(u, std::pow(4., -drive)) * (ohi - olo);
  }
};
void nvelPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const VelBox g(v, z);
  head(c, a, "Velocity", fmt("%.0f to %.0f", g.olo, g.ohi) + (g.rnd >= 1 ? fmt(", by chance \xC2\xB1%.0f", g.rnd) : ""));
  for (int i = 1; i < 4; ++i) {
    vline(c, g.L + (g.R - g.L) * i / 4, g.T, g.B, stroke(white(.05f), 1));
    hline(c, g.T + (g.B - g.T) * i / 4, g.L, g.R, stroke(white(.05f), 1));
  }
  c->drawLine(g.L, g.B, g.R, g.T, stroke(white(.16f), 1, true));  // as played
  const float x0 = g.x(std::min(g.lo_, g.hi_)), x1 = g.x(std::max(g.lo_, g.hi_));
  if (g.gate) {  // the notes outside are dropped
    c->drawRect(SkRect::MakeLTRB(g.L, g.T, x0, g.B), fill(white(.06f)));
    c->drawRect(SkRect::MakeLTRB(x1, g.T, g.R, g.B), fill(white(.06f)));
  }
  const float from = g.gate ? x0 : g.L, to = g.gate ? x1 : g.R;
  SkPathBuilder line, up, down_;
  const int n = 60;
  std::vector<SkPoint> under;
  for (int i = 0; i <= n; ++i) {
    const float x = from + (to - from) * i / n;
    const double q = g.out(g.qx(x));
    if (i) { line.lineTo(x, g.y(q)); up.lineTo(x, g.y(q + g.rnd)); } else { line.moveTo(x, g.y(q)); up.moveTo(x, g.y(q + g.rnd)); }
    under.push_back({x, g.y(q - g.rnd)});
  }
  if (g.rnd >= 1) {
    for (auto it = under.rbegin(); it != under.rend(); ++it) up.lineTo(*it);
    up.close();
    c->drawPath(up.detach(), fill(withAlpha(kAmber, .16f)));
  }
  area(c, line, from, to, g.B, down(g.T, g.B, withAlpha(a.col, .26f), withAlpha(a.col, .02f)), stroke(a.col, 2));
  text(c, a, "played softly", g.L, z.height() - 10, white(.4f), 9);
  text(c, a, "hard", g.R, z.height() - 10, white(.4f), 9, 2);
}
void nvelHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const VelBox g(v, z);
  o.push_back(handle("low", g.x(g.lo_), g.y(g.olo), d.color, fmt("Played %.0f sounds as %.0f", g.lo_, g.olo), {"lo", "olo"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["lo"] = std::round(g.qx(p.x())); s.v["olo"] = std::round(g.qy(p.y())); }));
  o.push_back(handle("high", g.x(g.hi_), g.y(g.ohi), d.color, fmt("Played %.0f sounds as %.0f", g.hi_, g.ohi), {"hi", "ohi"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["hi"] = std::round(g.qx(p.x())); s.v["ohi"] = std::round(g.qy(p.y())); }));
  const double mid = (g.lo_ + g.hi_) / 2;
  const float way = g.ohi >= g.olo ? 1.f : -1.f;
  o.push_back(handle("drive", g.x(mid), g.y(g.out(mid)), SK_ColorWHITE, fmt("Curve %+.0f%%", g.drive * 100), {"drive"},
                     [g, way](DeviceState& s, SkPoint, SkPoint q) { s.v["drive"] = std::round(clampd(g.drive * 100 - way * q.y() * 1.6, -100, 100)); }));
  const double at = g.lo_ + (g.hi_ - g.lo_) * .78;
  PicHandle r = handle("rnd", g.x(at), g.y(g.out(at) + g.rnd), kAmber, g.rnd >= 1 ? fmt("By chance up to %.0f more or less", g.rnd) : "Random off", {"rnd"},
                       [g](DeviceState& s, SkPoint, SkPoint q) { s.v["rnd"] = std::round(clampd(g.rnd - q.y() / (g.B - g.T) * 126, 0, 64)); });
  r.look = PicHandle::Ring;
  r.reach = 9;
  o.push_back(r);
}

// ================================================================================================= Note Filter
struct KeyBox {
  float L, R, T, B, kT, kB;
  double lo_, hi_, vlo, vhi;
  bool remove;
  KeyBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 30; B = z.height() - 46; kT = z.height() - 40; kB = z.height() - 22;
    lo_ = v("lo", 0); hi_ = v("hi", 127); vlo = v("vlo", 1); vhi = v("vhi", 127);
    remove = v.text("mode", "keep") == "remove";
  }
  float x(double k) const { return L + (R - L) * (float)clampd(k / 128, 0, 1); }
  float y(double q) const { return B - (B - T) * (float)clampd((q - 1) / 126, 0, 1); }
  double key(float px) const { return std::floor(clampd((px - L) / (R - L) * 128, 0, 127)); }
  double vel(float py) const { return std::round(1 + 126 * clampd((B - py) / (B - T), 0, 1)); }
};
// the whole keyboard, small: black keys, and the C of every second octave by name
void keyboard(SkCanvas* c, const PicArgs& a, float L, float R, float T, float B, double from, double to, SkColor lit) {
  const float w = (R - L) / 128;
  c->drawRect(SkRect::MakeLTRB(L, T, R, B), fill(white(.1f)));
  c->drawRect(SkRect::MakeLTRB(L + w * (float)from, T, L + w * (float)(to + 1), B), fill(withAlpha(lit, .4f)));
  for (int k = 0; k < 128; ++k) {
    const int pc = k % 12;
    if (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10) c->drawRect(SkRect::MakeXYWH(L + k * w, T, w, (B - T) * .6f), fill(SkColorSetARGB(150, 0, 0, 0)));
    if (pc == 0 && k % 24 == 0 && k > 0 && k < 120) text(c, a, noteName(k), L + k * w, B + 10, white(.4f), 8, 1);
  }
}
void nfiltPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const KeyBox g(v, z);
  const double k0 = std::min(g.lo_, g.hi_), k1 = std::max(g.lo_, g.hi_), v0 = std::min(g.vlo, g.vhi), v1 = std::max(g.vlo, g.vhi);
  head(c, a, g.remove ? "Removes" : "Keeps", noteName((int)k0) + " to " + noteName((int)k1) + fmt(", velocity %.0f to %.0f", v0, v1));
  const SkRect in = SkRect::MakeLTRB(g.x(k0), g.y(v1), g.x(k1 + 1), g.y(v0));
  c->drawRect(SkRect::MakeLTRB(g.L, g.T, g.R, g.B), fill(white(.03f)));
  c->drawRoundRect(in, 3, 3, fill(withAlpha(g.remove ? kAmber : a.col, .14f)));
  c->drawRoundRect(in, 3, 3, stroke(withAlpha(g.remove ? kAmber : a.col, .7f), 1.5f));
  for (int i = 0; i < 34; ++i) {  // notes as they come: where on the keyboard, how hard
    const double k = 14 + hash(i * 3 + 5) * 100, q = 12 + hash(i * 7 + 2) * 112;
    const bool inside = k >= k0 && k < k1 + 1 && q >= v0 && q <= v1;
    c->drawCircle(g.x(k), g.y(q), 2.4f, fill(inside != g.remove ? withAlpha(a.col, .95f) : white(.17f)));
  }
  keyboard(c, a, g.L, g.R, g.kT, g.kB, k0, k1, g.remove ? kAmber : a.col);
}
void nfiltHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const KeyBox g(v, z);
  o.push_back(handle("low", g.x(g.lo_), g.y(g.vlo), SK_ColorWHITE, "From " + noteName((int)g.lo_) + fmt(", velocity %.0f", g.vlo), {"lo", "vlo"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["lo"] = g.key(p.x()); s.v["vlo"] = g.vel(p.y()); }));
  o.push_back(handle("high", g.x(g.hi_ + 1), g.y(g.vhi), SK_ColorWHITE, "To " + noteName((int)g.hi_) + fmt(", velocity %.0f", g.vhi), {"hi", "vhi"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["hi"] = g.key(p.x() - (g.R - g.L) / 128); s.v["vhi"] = g.vel(p.y()); }));
  if (std::fabs(g.hi_ - g.lo_) < 126) {  // the whole range, moved along the keyboard
    PicHandle m = handle("move", g.x((g.lo_ + g.hi_ + 1) / 2), (g.kT + g.kB) / 2, d.color, noteName((int)g.lo_) + " to " + noteName((int)g.hi_), {"lo", "hi"},
                         [g](DeviceState& s, SkPoint, SkPoint q) {
                           const double by = std::round(clampd(q.x() / (g.R - g.L) * 128, -std::min(g.lo_, g.hi_), 127 - std::max(g.lo_, g.hi_)));
                           s.v["lo"] = g.lo_ + by;
                           s.v["hi"] = g.hi_ + by;
                         });
    m.look = PicHandle::Ring;
    m.reach = 9;
    o.push_back(m);
  }
}

// ================================================================================================= Latch, Mono: click the way it works
// One row for every way, each drawn with the same keys: you see what it does and click it.
struct Rows {
  float L, R, T, h;
  int n;
  Rows(SkSize z, int n_, float top, float bottom) : L(8), R(z.width() - 8), T(top), h((bottom - top) / n_), n(n_) {}
  SkRect at(int i) const { return SkRect::MakeLTRB(L, T + i * h + 2, R, T + (i + 1) * h - 2); }
  int hit(SkPoint p) const {
    for (int i = 0; i < n; ++i) if (at(i).contains(p.x(), p.y())) return i;
    return -1;
  }
  void paint(SkCanvas* c, const PicArgs& a, int i, bool on, const char* name) const {
    c->drawRoundRect(at(i), 4, 4, fill(on ? withAlpha(a.col, .13f) : white(.035f)));
    if (on) c->drawRoundRect(at(i).makeInset(.5f, .5f), 4, 4, stroke(withAlpha(a.col, .7f), 1));
    text(c, a, name, L + 8, at(i).top() + 13, on ? a.col : white(.5f), 9.5f, 0, on);
  }
};

Rows latchRows(SkSize z) { return Rows(z, 2, 24, z.height() - 6); }
void nlatchPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const bool tog = v.text("mode", "hold") == "toggle";
  const Rows g = latchRows(z);
  head(c, a, "Latch", "click how it lets go");
  g.paint(c, a, 0, !tog, "The next chord ends it");
  g.paint(c, a, 1, tog, "The same key again ends it");
  const float x0 = g.L + 8, w = g.R - g.L - 16;
  auto X = [&](float b) { return x0 + w * b / 4; };
  for (int k = 0; k < 2; ++k) {
    const SkRect r = g.at(k);
    const SkColor col = (k == 1) == tog ? withAlpha(a.col, .95f) : white(.3f);
    for (int i = 0; i < 3; ++i) {
      const float y = r.bottom() - 12 - i * 15;
      if (k) {
        const float on = .1f + i * .45f, off = 2.3f + i * .45f;
        bar(c, X(on), X(off), y, 6, col);
        for (float t : {on, off}) bar(c, X(t), X(t + .22f), y + 7, 3, white(.4f));
      } else {
        bar(c, X(.1f), X(2.2f) - 2, y, 6, col);
        bar(c, X(2.2f), X(4), y - 4, 6, col);
        bar(c, X(.1f), X(.45f), y + 7, 3, white(.4f));
        bar(c, X(2.2f), X(2.55f), y + 3, 3, white(.4f));
      }
    }
  }
}
void noHandles(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}
bool nlatchTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const int i = latchRows(z).hit(p);
  if (i < 0) return false;
  s.s["mode"] = i ? "toggle" : "hold";
  keys.push_back("c:mode");
  return true;
}

constexpr const char* kPrio[3] = {"last", "low", "high"};
Rows monoRows(SkSize z) { return Rows(z, 4, 24, z.height() - 6); }
bool monoBack(const V& v) { const std::string b = v.text("back", "1"); return b != "0" && b != "false"; }
void nmonoPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Rows g = monoRows(z);
  const std::string pr = v.text("prio", "last");
  const bool back = monoBack(v);
  head(c, a, "Mono", "click the key that wins");
  static const struct K { float on, off, p; } k[3] = {{.1f, 3.6f, .5f}, {.9f, 2.2f, 0}, {1.5f, 2.9f, 1}};
  static const char* nm[4] = {"The last", "The lowest", "The highest", "Back to a held key"};
  const float x0 = g.L + 76, w = g.R - x0 - 8;
  auto X = [&](float b) { return x0 + w * b / 4; };
  for (int r = 0; r < 3; ++r) {
    const SkRect box = g.at(r);
    const bool on = pr == kPrio[r];
    g.paint(c, a, r, on, nm[r]);
    auto Y = [&](float p) { return box.bottom() - 9 - p * (box.height() - 18); };
    for (auto& q : k) bar(c, X(q.on), X(q.off), Y(q.p), 2.5f, white(kGhost));
    static const float cut[6] = {.1f, .9f, 1.5f, 2.2f, 2.9f, 3.6f};
    int cur = -1;
    for (int i = 0; i < 5; ++i) {
      int best = -1;
      for (int j = 0; j < 3; ++j)
        if (k[j].on <= cut[i] && k[j].off > cut[i] && (best < 0 || (r == 0 ? k[j].on > k[best].on : r == 1 ? k[j].p < k[best].p : k[j].p > k[best].p))) best = j;
      const bool pressed = best >= 0 && k[best].on == cut[i];
      if (!back && !pressed && best != cur) best = cur >= 0 && k[cur].off > cut[i] ? cur : -1;
      cur = best;
      if (best >= 0) bar(c, X(cut[i]), X(cut[i + 1]) - 1, Y(k[best].p), 6, on ? withAlpha(a.col, .95f) : white(.34f));
    }
  }
  const SkRect r = g.at(3);
  c->drawRoundRect(r, 4, 4, fill(white(.035f)));
  const SkRect box = SkRect::MakeXYWH(r.left() + 8, r.centerY() - 5, 10, 10);
  c->drawRoundRect(box, 2, 2, back ? fill(a.col) : stroke(white(.45f), 1.2f));
  if (back) {
    SkPathBuilder t;
    t.moveTo(box.left() + 2.4f, box.centerY() + .2f).lineTo(box.left() + 4.3f, box.bottom() - 2.6f).lineTo(box.right() - 2, box.top() + 2.6f);
    c->drawPath(t.detach(), stroke(0xff07080c, 1.6f));
  }
  text(c, a, nm[3], box.right() + 7, r.centerY() + 3.5f, white(back ? .8f : .5f), 9.5f);
}
bool nmonoTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const int i = monoRows(z).hit(p);
  if (i < 0) return false;
  if (i < 3) { s.s["prio"] = kPrio[i]; keys.push_back("c:prio"); return true; }
  s.s["back"] = monoBack(V{d, s}) ? "0" : "1";
  keys.push_back("c:back");
  return true;
}

// ================================================================================================= Randomize
struct RandBox {
  float L, R, T, B, mid, half, cy;
  double chance, range;
  std::string dir;
  int seed;
  RandBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 30; B = z.height() - 44; mid = (T + B) / 2; half = (B - T) / 2 - 2; cy = z.height() - 26;
    chance = v("chance", 50) / 100; range = v("range", 12); dir = v.text("dir", "both"); seed = (int)v("seed", 1);
  }
  float y(double st) const { return mid - half * (float)clampd(st / 36, -1, 1); }
  bool up() const { return dir != "down"; }
  bool dn() const { return dir != "up"; }
};
void nrandPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const RandBox g(v, z);
  head(c, a, "By chance", (g.dir == "both" ? "\xC2\xB1" : g.dir == "up" ? "+" : "\xE2\x88\x92") + fmt("%.0f semitones", g.range));
  c->drawRoundRect(SkRect::MakeLTRB(g.L, g.up() ? g.y(g.range) : g.mid, g.R, g.dn() ? g.y(-g.range) : g.mid), 3, 3, fill(withAlpha(a.col, .1f)));
  hline(c, g.mid, g.L, g.R, stroke(white(.16f), 1));
  const float w = (g.R - g.L) / 10;
  for (int i = 0; i < 10; ++i) {
    const float x = g.L + i * w + 1;
    double st = 0;
    if (hash(i * 5 + g.seed * 131 + 7) < g.chance) {
      const int by = 1 + std::min((int)g.range - 1, (int)(hash(i * 9 + g.seed * 17 + 3) * g.range));
      st = g.dir == "up" || (g.dir == "both" && hash(i + g.seed * 7 + 40) < .5f) ? by : -by;
    }
    bar(c, x, x + w - 3, g.mid, 4, white(kGhost));
    if (st != 0) vline(c, x + w / 2 - 1, g.mid, g.y(st), stroke(withAlpha(a.col, .4f), 1));
    bar(c, x, x + w - 3, g.y(st), 7, withAlpha(a.col, st != 0 ? .95f : .5f));
  }
  const float to = g.L + (g.R - g.L) * (float)g.chance;
  c->drawRoundRect(SkRect::MakeLTRB(g.L, g.cy - 3, g.R, g.cy + 3), 3, 3, fill(white(.08f)));
  c->drawRoundRect(SkRect::MakeLTRB(g.L, g.cy - 3, std::max(g.L + 2, to), g.cy + 3), 3, 3, fill(withAlpha(kAmber, .55f)));
  foot(c, a, z, pct(g.chance * 100) + " of the notes move");
}
void nrandHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const RandBox g(v, z);
  const float sign = g.up() ? 1.f : -1.f;
  o.push_back(handle("range", g.R - 18, g.y(sign * g.range), SK_ColorWHITE, fmt("Up to %.0f semitones", g.range), {"range"},
                     [g, sign](DeviceState& s, SkPoint p, SkPoint) { s.v["range"] = std::round(clampd(sign * (g.mid - p.y()) / g.half * 36, 1, 36)); }));
  o.push_back(handle("chance", g.L + (g.R - g.L) * (float)g.chance, g.cy, kAmber, pct(g.chance * 100) + " of the notes", {"chance"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["chance"] = std::round(clampd((p.x() - g.L) / (g.R - g.L) * 100, 0, 100)); }));
}

// ================================================================================================= Note Repeats
struct RepBox {
  float L, R, T, B, tk, w;
  bool eu;
  int steps, fills, rot, count, cells;
  double gate, decay;
  RepBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 44; tk = z.height() - 28;
    eu = v.text("pat", "all") == "euclid";
    steps = (int)clampd(v("steps", 8), 1, 16); fills = (int)clampd(v("fills", 5), 0, 16); rot = (int)clampd(v("rot", 0), 0, 15); count = (int)clampd(v("count", 0), 0, 32);
    gate = v("gate", 50) / 100; decay = v("decay", 0) / 100;
    B = z.height() - (eu ? 44 : 26);
    cells = !eu && count > 16 ? 32 : 16;
    w = (R - L) / cells;
  }
  float x(double i) const { return L + w * (float)i; }
  double level(int i) const { return std::pow(1 - decay, i); }
  float y(double q) const { return B - (B - T) * (float)clampd(q, 0, 1); }
  bool hit(int i) const {  // as dev_notefx2.h's Repeats::euclid
    if (!eu) return count == 0 || i < count;
    const int k = i % steps;
    if (fills >= steps) return true;
    if (fills <= 0) return false;
    return ((((k - rot) % steps + steps) % steps) * fills) % steps < fills;
  }
  int fade() const { return cells > 16 ? 8 : 4; }  // the hit whose height is the grab point of the decay
};
void nrepPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const RepBox g(v, z);
  head(c, a, "Every " + v.text("rate", "1/16"), g.eu ? fmt("%d hits on %d steps", std::min(g.fills, g.steps), g.steps) : g.count ? fmt("%d times", g.count) : "until let go");
  bar(c, g.L, g.R, 28, 4, white(kGhost));  // the held key
  for (int i = 0; i < g.cells; ++i) {
    const bool past = g.eu ? i >= g.steps : g.count > 0 && i >= g.count;
    c->drawRect(SkRect::MakeLTRB(g.x(i) + 1, g.T, g.x(i + 1) - 1, g.B), fill(white(past ? .015f : i / 4 % 2 ? .035f : .06f)));
    const double q = g.level(i);
    if (!g.hit(i) || q < .03) continue;
    c->drawRoundRect(SkRect::MakeLTRB(g.x(i) + 1, g.y(q), std::max(g.x(i) + 3, g.x(i) + 1 + (g.w - 2) * (float)g.gate), g.B), 2, 2, fill(withAlpha(a.col, g.eu && past ? .4f : .95f)));
  }
  if (g.eu) {  // the hits as a row of dots: how many of the steps are hits
    for (int i = 0; i < g.steps; ++i) c->drawCircle(g.x(i + .5), g.tk, 2.6f, i < g.fills ? fill(withAlpha(kAmber, .9f)) : stroke(white(.3f), 1));
    foot(c, a, z, "Amber: how many hits");
  }
}
void nrepHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const RepBox g(v, z);
  o.push_back(handle("gate", g.x(0) + 1 + (g.w - 2) * (float)g.gate, (g.T + g.B) / 2, SK_ColorWHITE, "Gate " + pct(g.gate * 100), {"gate"},
                     [g](DeviceState& s, SkPoint, SkPoint q) { s.v["gate"] = std::round(clampd(g.gate * 100 + q.x() / (g.w - 2) * 100, 5, 100)); }));
  const int k = g.fade();
  o.push_back(handle("decay", g.x(k + .5), g.y(g.level(k)), d.color, "Softer by " + pct(g.decay * 100) + " each time", {"decay"},
                     [g, k](DeviceState& s, SkPoint p, SkPoint) {
                       const double q = clampd((g.B - p.y()) / (g.B - g.T), .0001, 1);
                       s.v["decay"] = std::round(clampd((1 - std::pow(q, 1. / k)) * 100, 0, 90));
                     }));
  if (g.eu) {
    PicHandle n = handle("steps", g.x(g.steps), g.B, kSoft, fmt("%d steps", g.steps), {"steps"},
                         [g](DeviceState& s, SkPoint p, SkPoint) { s.v["steps"] = std::round(clampd((p.x() - g.L) / g.w, 1, 16)); });
    n.look = PicHandle::Line;
    n.y1 = g.T;
    n.reach = 6;
    o.push_back(n);
    o.push_back(handle("fills", g.x(std::max(0., g.fills - .5)), g.tk, kAmber, fmt("%d hits", g.fills), {"fills"},
                       [g](DeviceState& s, SkPoint, SkPoint q) { s.v["fills"] = std::round(clampd(g.fills + q.x() / g.w, 0, 16)); }));
    PicHandle r = handle("rot", g.x(g.rot % g.steps + .5), g.T - 7, SK_ColorWHITE, fmt("Turned by %d", g.rot), {"rot"},
                         [g](DeviceState& s, SkPoint, SkPoint q) { s.v["rot"] = std::round(clampd(g.rot + q.x() / g.w, 0, 15)); });
    r.look = PicHandle::Ring;
    r.reach = 9;
    o.push_back(r);
  } else {  // the end of the burst; past the last place it repeats until the key is let go
    PicHandle n = handle("count", g.x(g.count ? g.count : g.cells), g.B, kSoft, g.count ? fmt("%d times", g.count) : "Until the key is let go", {"count"},
                         [g](DeviceState& s, SkPoint p, SkPoint) {
                           const double q = std::round((p.x() - g.L) / g.w);
                           s.v["count"] = q >= g.cells ? (g.cells < 32 ? 0 : 32) : clampd(q, 1, 32);
                         });
    n.look = PicHandle::Line;
    n.y1 = g.T;
    n.reach = 6;
    o.push_back(n);
  }
}

// ================================================================================================= Accent
struct AccBox {
  float L, R, T, B, w;
  double depth, width, boost;
  std::string shape;
  static constexpr double kPlayed = .62;  // how hard the example notes are played
  AccBox(const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 30; B = z.height() - 26; w = (R - L) / 16;
    depth = v("depth", 50) / 100; width = v("width", 25) / 100; boost = v("boost", 0) / 100; shape = v.text("shape", "down");
  }
  bool spot() const { return shape == "down" || shape == "off"; }
  double weight(double ph) const {
    if (shape == "up") return ph;
    if (shape == "fall") return 1 - ph;
    if (shape == "wave") return .5 + .5 * std::cos(ph * 2 * 3.14159265358979);
    double d = std::fabs(ph - (shape == "off" ? .5 : 0));
    d = std::min(d, 1 - d);
    return d <= width * .5 ? 1 : 0;
  }
  double level(double wt) const { return clampd(kPlayed * (1 - depth * (1 - wt)) + boost * wt * (1 - kPlayed), .02, 1); }
  float y(double q) const { return B - (B - T) * (float)clampd(q, 0, 1); }
  float x(double cycles) const { return L + (R - L) * (float)(cycles / 2); }  // two cycles across
  int quiet() const { return shape == "off" ? 0 : shape == "up" ? 0 : shape == "fall" ? 7 : 4; }  // the eighth of the cycle that is softest
  int loud() const { return shape == "off" ? 4 : shape == "up" ? 7 : 0; }
};
void naccPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const AccBox g(v, z);
  static const std::map<std::string, const char*> nm = {{"down", "on the beat"}, {"off", "off the beat"}, {"up", "rising"}, {"fall", "falling"}, {"wave", "a wave"}};
  const auto it = nm.find(g.shape);
  head(c, a, "Accent", std::string(it == nm.end() ? g.shape : it->second) + ", every " + v.text("cycle", "1/4"));
  hline(c, g.y(AccBox::kPlayed), g.L, g.R, stroke(white(.2f), 1, true));
  const int al = g.shape == "fall" ? 2 : g.quiet() ? 1 : 0;  // over the soft part, where no bar crosses it
  text(c, a, "as played", al == 2 ? g.R : g.L + (al ? (g.quiet() + .5f) * g.w : -4), g.y(AccBox::kPlayed) - 4, white(.35f), 7.5f, al);
  for (int i = 0; i < 16; ++i) {
    const double wt = g.weight((i % 8) / 8.);
    c->drawRoundRect(SkRect::MakeLTRB(g.L + i * g.w + 1.5f, g.y(g.level(wt)), g.L + (i + 1) * g.w - 1.5f, g.B), 2, 2, fill(withAlpha(a.col, (float)(.35 + .6 * wt))));
  }
  vline(c, g.x(1), g.T, g.B, stroke(white(.3f), 1));
  hline(c, g.B, g.L, g.R, stroke(white(.12f), 1));
  if (g.spot())  // how wide the accent is, under the second cycle
    c->drawRect(SkRect::MakeLTRB(g.shape == "off" ? g.x(1.5 - g.width / 2) : g.x(1), g.B + 3, g.x((g.shape == "off" ? 1.5 : 1) + g.width / 2), g.B + 6), fill(withAlpha(kAmber, .8f)));
  text(c, a, "two times round", g.L, z.height() - 8, white(.4f), 9);
}
void naccHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const AccBox g(v, z);
  const int q0 = g.quiet(), q1 = g.loud();
  const double wt = std::min(.95, g.weight(q0 / 8.));
  o.push_back(handle("depth", g.L + (q0 + .5f) * g.w, g.y(g.level(wt)), SK_ColorWHITE, "Depth " + pct(g.depth * 100), {"depth"},
                     [g, wt](DeviceState& s, SkPoint, SkPoint q) {
                       s.v["depth"] = std::round(clampd(g.depth * 100 + q.y() / (g.B - g.T) / (AccBox::kPlayed * (1 - wt)) * 100, 0, 100));
                     }));
  o.push_back(handle("boost", g.L + (8 + q1 + .5f) * g.w, g.y(g.level(g.weight(q1 / 8.))), kSoft, "Lift " + pct(g.boost * 100), {"boost"},
                     [g](DeviceState& s, SkPoint, SkPoint q) { s.v["boost"] = std::round(clampd(g.boost * 100 - q.y() / (g.B - g.T) / (1 - AccBox::kPlayed) * 100, 0, 100)); }));
  if (g.spot()) {
    const double mid = g.shape == "off" ? 1.5 : 1;
    PicHandle k = handle("width", g.x(mid + g.width / 2), g.B + 4.5f, kAmber, "Width " + pct(g.width * 100), {"width"},
                         [g](DeviceState& s, SkPoint, SkPoint q) { s.v["width"] = std::round(clampd(g.width * 100 + q.x() / (g.R - g.L) * 400, 5, 100)); });
    k.look = PicHandle::Ring;
    k.reach = 9;
    o.push_back(k);
  }
}

// ================================================================================================= Harmonize
struct HarmBox {
  float x, T, B;
  double vel;
  int add;
  HarmBox(const V& v, SkSize z) { x = z.width() - 15; T = 32; B = z.height() - 26; vel = v("vel", 80) / 100; add = std::atoi(v.text("add", "0").c_str()); }
  float y() const { return B - (B - T) * (float)clampd(vel, 0, 1); }
};
void nharmPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const HarmBox g(v, z);
  head(c, a, "Harmonize", g.add ? fmt("adds %d chord note%s", g.add, g.add > 1 ? "s" : "") : "onto the chord");
  drawNotePicture(c, SkRect::MakeLTRB(6, 22, z.width() - 28, z.height() - 14), a);
  c->drawRoundRect(SkRect::MakeLTRB(g.x - 5, g.T, g.x + 5, g.B), 2, 2, fill(white(.06f)));
  c->drawRoundRect(SkRect::MakeLTRB(g.x - 5, g.y(), g.x + 5, g.B), 2, 2, fill(withAlpha(kAmber, g.add ? .55f : .2f)));
  text(c, a, "added", g.x, g.B + 11, withAlpha(kAmber, g.add ? .8f : .4f), 8, 1);
}
void nharmHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const HarmBox g(v, z);
  o.push_back(handle("vel", g.x, g.y(), kAmber, "Added notes " + pct(g.vel * 100), {"vel"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["vel"] = std::round(clampd((g.B - p.y()) / (g.B - g.T) * 100, 0, 100)); }));
}

// ================================================================================================= Step Sequencer
// The row to draw: drag over the upper part for the pitches, over the lower for the levels (down = the step is silent).
struct RowBox {
  float L, R, T, B, mid, vT, vB, w;
  int steps;
  double gate, n[16], q[16];
  RowBox(const V& v, SkSize z) {
    static constexpr int first[8] = {0, 3, 7, 12, 15, 12, 7, 3};
    L = 26; R = z.width() - 10; T = 28; B = z.height() - 66; mid = (T + B) / 2; vT = z.height() - 56; vB = z.height() - 24; w = (R - L) / 16;
    steps = (int)clampd(std::round(v("steps", 8)), 1, 16);
    gate = v("gate", 60) / 100;
    for (int i = 0; i < 16; ++i) {
      n[i] = clampd(std::round(v(("n" + std::to_string(i + 1)).c_str(), i < 8 ? first[i] : 0)), -24, 24);
      q[i] = clampd(v(("v" + std::to_string(i + 1)).c_str(), 100) / 100, 0, 1);
    }
  }
  float x(double i) const { return L + w * (float)i; }
  float y(double st) const { return mid - (float)(st / 24) * (B - T - 8) / 2; }
  double st(float py) const { return std::round(clampd((mid - py) / ((B - T - 8) / 2) * 24, -24, 24)); }
  double lev(float py) const { const double q = clampd((vB - py) / (vB - vT) * 100, 0, 100); return q < 6 ? 0 : std::round(q); }
  int col(float px) const { return (int)clampd(std::floor((px - L) / w), 0, 15); }
  bool pitches(SkPoint p) const { return p.x() >= L && p.x() < R && p.y() >= T - 2 && p.y() < B + 3; }
  bool levels(SkPoint p) const { return p.x() >= L && p.x() < R && p.y() >= B + 3 && p.y() < vB + 8; }
};
void nseqPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const RowBox g(v, z);
  head(c, a, fmt("%d steps", g.steps), "of " + v.text("rate", "1/16") + ", draw the row");
  for (int i = 0; i < 16; ++i) {
    const float k = i >= g.steps ? .015f : i / 4 % 2 ? .035f : .06f;
    c->drawRect(SkRect::MakeLTRB(g.x(i) + 1, g.T, g.x(i + 1) - 1, g.B), fill(white(k)));
    c->drawRect(SkRect::MakeLTRB(g.x(i) + 1, g.vT, g.x(i + 1) - 1, g.vB), fill(white(k)));
  }
  for (int st : {24, 12, 0, -12, -24}) {
    hline(c, g.y(st), g.L, g.R, stroke(white(st ? .07f : .22f), 1));
    text(c, a, st ? fmt("%+d", st) : "0", g.L - 5, g.y(st) + 3, white(.35f), 8, 2);
  }
  for (int i = 0; i < 16; ++i) {
    const bool on = i < g.steps, silent = g.q[i] <= .01;
    const SkColor col = withAlpha(a.col, !on ? .22f : silent ? .25f : (float)(.4 + .55 * g.q[i]));
    const float x0 = g.x(i) + 1.5f, w = std::max(2.5f, (g.w - 3) * (float)std::min(1., g.gate));
    // from the played note to the step's own: the height reads at a glance
    if (g.n[i] != 0) c->drawRect(SkRect::MakeLTRB(x0, std::min(g.mid, g.y(g.n[i])), x0 + w, std::max(g.mid, g.y(g.n[i]))), fill(withAlpha(col, SkColorGetA(col) / 255.f * .22f)));
    if (silent && on) c->drawRoundRect(SkRect::MakeXYWH(x0, g.y(g.n[i]) - 3, w, 6), 2, 2, stroke(white(.35f), 1));
    else bar(c, x0, x0 + w, g.y(g.n[i]), 6, col);
    if (g.q[i] > .01) c->drawRoundRect(SkRect::MakeLTRB(g.x(i) + 1.5f, g.vB - (g.vB - g.vT) * (float)g.q[i], g.x(i + 1) - 1.5f, g.vB), 1.5f, 1.5f, fill(withAlpha(kAmber, on ? .75f : .2f)));
  }
  text(c, a, "Level", g.L, z.height() - 10, withAlpha(kAmber, .8f), 9);
  text(c, a, "down = silent", g.R, z.height() - 10, white(.35f), 9, 2);
}
void nseqHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const RowBox g(v, z);
  PicHandle n = handle("steps", g.x(g.steps), g.vB, SK_ColorWHITE, fmt("%d steps", g.steps), {"steps"},
                       [g](DeviceState& s, SkPoint p, SkPoint) { s.v["steps"] = std::round(clampd((p.x() - g.L) / g.w, 1, 16)); });
  n.look = PicHandle::Line;
  n.y1 = g.T;
  n.reach = 4;
  o.push_back(n);
}
// the pen: every step the pointer passes takes its height, also those a fast move jumped over
bool nseqPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {
  const RowBox g(V{d, s}, z);
  const bool up = g.pitches(p);
  if (!up && !g.levels(p)) return false;
  auto last = std::make_shared<int>(-1);
  std::vector<std::string> keys;
  for (int i = 1; i <= 16; ++i) keys.push_back((up ? "n" : "v") + std::to_string(i));
  held = handle(up ? "row" : "levels", p.x(), p.y(), up ? d.color : kAmber, "", keys, [g, up, last](DeviceState& s, SkPoint p, SkPoint) {
    const int to = g.col(p.x()), from = *last < 0 ? to : *last, by = to >= from ? 1 : -1;
    for (int i = from;; i += by) {
      s.v[(up ? "n" : "v") + std::to_string(i + 1)] = up ? g.st(p.y()) : g.lev(p.y());
      if (i == to) break;
    }
    *last = to;
  });
  held.now = true;
  return true;
}
bool nseqTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const RowBox g(V{d, s}, z);
  const bool up = g.pitches(p);
  if (!up && !g.levels(p)) return false;
  const std::string k = (up ? "n" : "v") + std::to_string(g.col(p.x()) + 1);
  s.v[k] = up ? 0 : 100;
  keys.push_back(k);
  return true;
}

// the row of tools of the two devices whose steps are notes (key "c:steps": one edit of the whole row, one undo step)
const std::vector<PicTool> kNoteTools = {kEarlier, kLater, {"rnd", "Random", "another row, by chance, from notes that fit together"},
                                         {"clr", "Reset", "every step plays the note itself, none is silent"}};
bool nseqTool(const DeviceDef& d, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  const RowBox g(V{d, s}, {260, 202});
  struct Q { double n, v; };
  std::vector<Q> st;
  for (int i = 0; i < 16; ++i) st.push_back({g.n[i], std::round(g.q[i] * 100)});
  static constexpr int kFits[] = {0, 0, 0, 3, 5, 7, 7, 10, 12, 12, -5, -12};
  if (!stepTool(st, id, (size_t)g.steps, Q{0, 100}, [] {
        return Q{(double)kFits[(size_t)(toolChance() * std::size(kFits))], toolChance() < .15 ? 0 : 60 + 10 * std::floor(toolChance() * 5)};
      })) return false;
  for (int i = 0; i < 16; ++i) {
    s.v["n" + std::to_string(i + 1)] = st[(size_t)i].n;
    s.v["v" + std::to_string(i + 1)] = st[(size_t)i].v;
  }
  keys.push_back("c:steps");
  return true;
}

// ================================================================================================= Bend
double bendRoot(double st, double most) { return (st < 0 ? -1 : 1) * std::sqrt(clampd(std::fabs(st) / most, 0, 1)); }  // small steps get room
double bendBack(double u, double most) { return (u < 0 ? -1 : 1) * u * u * most; }

struct BendBox {
  Axis X;
  float T, B, mid, half;
  Time t;
  double from;
  bool glide, ease;
  BendBox(const DeviceDef& d, const V& v, SkSize z) : t(d, v, 80) {
    X.L = 28; X.R = z.width() - 12; X.most = 4; T = 30; B = z.height() - 26; mid = (T + B) / 2; half = (B - T) / 2 - 6;
    from = v("from", -2); glide = v.text("mode", "fixed") == "glide"; ease = v.text("curve", "ease") != "line";
  }
  double start() const { return glide ? -5 : from; }  // Glide: from the note before, here a fourth below
  float y(double st) const { return mid - half * (float)bendRoot(st, 24); }
  double st(float py) const { return std::round(clampd(bendBack(clampd((mid - py) / half, -1, 1), 24), -24, 24)); }
};
void nbendPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const BendBox g(a.d, v, z);
  head(c, a, "Bend", (g.glide ? "from the note before, " : fmt("from %+.0f, ", g.from)) + g.t.says());
  g.X.lines(c, a, g.T, g.B);
  for (int st : {12, 2, -2, -12}) {
    hline(c, g.y(st), g.X.L, g.X.R, stroke(white(.06f), 1));
    text(c, a, fmt("%+d", st), g.X.L - 5, g.y(st) + 3, white(.35f), 8, 2);
  }
  bar(c, g.X.L, g.X.R, g.mid, 4, white(kGhost));  // the note itself
  if (g.glide) bar(c, 2, g.X.L - 1, g.y(-5), 5, white(kGhost));
  SkPathBuilder p;
  for (int i = 0; i <= 80; ++i) {
    const float x = g.X.L + (g.X.R - g.X.L) * i / 80;
    const double u = clampd(g.X.secs(x) / std::max(1e-3, g.t.sec), 0, 1), left = g.ease ? std::pow(1 - u, 2.6) : 1 - u;
    const float y = g.y(g.start() * left);
    if (i) p.lineTo(x, y); else p.moveTo(x, y);
  }
  c->drawPath(p.detach(), stroke(a.col, 2.2f));
}
void nbendHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const BendBox g(d, v, z);
  if (!g.glide)
    o.push_back(handle("from", g.X.L, g.y(g.from), d.color, fmt("From %+.0f semitones", g.from), {"from"},
                       [g](DeviceState& s, SkPoint p, SkPoint) { s.v["from"] = g.st(p.y()); }));
  o.push_back(handle("ms", g.X.x(g.t.sec), g.mid, SK_ColorWHITE, "There after " + g.t.says(), g.t.keys(),
                     [g](DeviceState& s, SkPoint p, SkPoint) { g.t.set(s, g.X.secs(p.x())); }));
}

// ================================================================================================= Note LFO
struct LfoBox {
  float L, R, T, B, mid, half, by;
  double depth, hz, delay, fade, span, cyc;  // seconds; cyc: one wave
  bool uni;
  std::string sync, shape;
  std::vector<std::pair<std::string, double>> notes;
  LfoBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 12; R = z.width() - 12; T = 32; B = z.height() - 46; by = z.height() - 28;
    depth = v("depth", 50) / 100; hz = v("hz", 5.5); delay = v("delay", 0) / 1000; fade = v("fade", 0) / 1000;
    sync = v.text("sync", "off"); shape = v.text("shape", "sine"); uni = v.text("to", "pitch") != "pitch";
    if (const ChoiceDef* q = d.choice("sync"))
      for (auto& o : q->opts) if (const double b = beatsOf(o.first); b > 0) notes.push_back({o.first, b * beatSecs()});
    cyc = beatsOf(sync) > 0 ? beatsOf(sync) * beatSecs() : 1 / std::max(.05, hz);
    const double need = std::max((delay + fade) * 1.15, std::min(cyc * 1.6, 8.));
    span = need <= 1.8 ? 2 : need <= 3.7 ? 4 : 9.5;
    mid = uni ? B : (T + B) / 2;
    half = uni ? B - T : (B - T) / 2;
  }
  bool synced() const { return beatsOf(sync) > 0; }
  float x(double s) const { return L + (R - L) * (float)clampd(s / span, 0, 1); }
  double secs(float px) const { return clampd((px - L) / (R - L), 0, 1) * span; }
  double rise(double s) const { return s < delay ? 0 : fade <= 0 ? 1 : std::min(1., (s - delay) / fade); }
  double wave(double cycles) const {
    const double ph = cycles - std::floor(cycles);
    if (shape == "tri") return ph < .25 ? 4 * ph : ph < .75 ? 2 - 4 * ph : 4 * ph - 4;
    if (shape == "up") return 2 * ph - 1;
    if (shape == "down") return 1 - 2 * ph;
    if (shape == "square") return ph < .5 ? 1 : -1;
    if (shape == "rand") return 2 * hash((int)std::floor(cycles) + 71) - 1;
    return std::sin(6.283185307 * ph);
  }
  float y(double q) const { return mid - half * (float)q; }  // q: 0..1 for the wheel and the pressure, -1..1 for the pitch
  float ex() const { return std::max(x(delay + fade), R - 26); }
};
void nlfoPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const LfoBox g(a.d, v, z);
  const std::string to = v.text("to", "pitch");
  head(c, a, to == "wheel" ? "Mod wheel" : to == "press" ? "Pressure" : "Pitch",
       (g.uni ? pct(g.depth * 100) : fmt("\xC2\xB1%.1f semitones", g.depth * 2)) + ", " + (g.synced() ? g.sync + " note" : fmt("%.2f Hz", g.hz)));
  for (double s = g.span / 4; s < g.span * .99; s += g.span / 4) vline(c, g.x(s), g.T, g.B, stroke(white(.05f), 1));
  if (g.delay > 0) c->drawRect(SkRect::MakeLTRB(g.L, g.T, g.x(g.delay), g.B), fill(white(.05f)));
  hline(c, g.mid, g.L, g.R, stroke(white(.16f), 1));
  SkPathBuilder env;  // how far the wave has come in
  env.moveTo(g.x(g.delay), g.y(0)).lineTo(g.x(g.delay + g.fade), g.y(g.depth)).lineTo(g.R, g.y(g.depth));
  c->drawPath(env.detach(), stroke(withAlpha(kSoft, .55f), 1, true));
  SkPathBuilder p;
  const int n = (int)(g.R - g.L) * 2;
  const bool dense = (g.R - g.L) / g.span * g.cyc < 3;  // more waves than points: a filled band
  if (dense) {
    p.moveTo(g.x(g.delay), g.y(0)).lineTo(g.x(g.delay + g.fade), g.y(g.depth)).lineTo(g.R, g.y(g.depth)).lineTo(g.R, g.y(g.uni ? 0 : -g.depth));
    if (!g.uni) p.lineTo(g.x(g.delay + g.fade), g.y(-g.depth));
    p.close();
    c->drawPath(p.detach(), fill(withAlpha(a.col, .6f)));
  } else {
    for (int i = 0; i <= n; ++i) {
      const float x = g.L + (g.R - g.L) * i / n;
      const double s = g.span * i / n, w = g.wave(s / g.cyc), e = g.rise(s) * g.depth, q = g.uni ? (.5 + .5 * w) * e : w * e;
      if (i) p.lineTo(x, g.y(q)); else p.moveTo(x, g.y(q));
    }
    c->drawPath(p.detach(), stroke(a.col, 2));
  }
  // one wave, as long as it is
  const float x1 = std::min(g.R, g.x(g.cyc));
  hline(c, g.by, g.L, x1, stroke(withAlpha(kAmber, .8f), 1.5f));
  vline(c, g.L, g.by - 4, g.by + 4, stroke(withAlpha(kAmber, .8f), 1.5f));
  text(c, a, "one wave", g.L, z.height() - 8, withAlpha(kAmber, .8f), 9);
  text(c, a, fmt("%.0f s", g.span), g.R, z.height() - 8, white(.35f), 9, 2);
}
void nlfoHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const LfoBox g(d, v, z);
  o.push_back(handle("depth", g.ex(), g.y(g.depth), SK_ColorWHITE, "Depth " + pct(g.depth * 100), {"depth"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = std::round(clampd((g.mid - p.y()) / g.half * 100, 0, 100)); }));
  o.push_back(handle("rate", std::min(g.R, g.x(g.cyc)), g.by, kAmber, "Rate " + (g.synced() ? g.sync : fmt("%.2f Hz", g.hz)), {"hz", "c:sync"},
                     [g](DeviceState& s, SkPoint, SkPoint q) {
                       // the bar's end, and by the same way in proportion where the wave is too short or too long to follow the hand
                       const float per = (g.R - g.L) / (float)g.span, was = per * (float)g.cyc;
                       const double len = was < 14 || was > g.R - g.L ? g.cyc * std::pow(2., q.x() / 30) : std::max(.5f, was + q.x()) / per;
                       if (!g.synced()) { s.v["hz"] = clampd(1 / std::max(1e-3, len), .05, 30); return; }
                       double off = 1e9;
                       for (auto& n : g.notes) if (const double e = std::fabs(std::log(len / n.second)); e < off) { off = e; s.s["sync"] = n.first; }
                     }));
  PicHandle l = handle("delay", g.x(g.delay), g.B, kSoft, "Waits " + msText(g.delay), {"delay"},
                       [g](DeviceState& s, SkPoint p, SkPoint) { s.v["delay"] = std::round(clampd(g.secs(p.x()) * 1000, 0, 3000)); });
  l.look = PicHandle::Line;
  l.y1 = g.T;
  l.reach = 6;
  o.push_back(l);
  PicHandle f = handle("fade", g.x(g.delay + g.fade), g.fade > 0 ? g.y(g.depth) : g.y(g.depth * .5), kSoft, "Comes in over " + msText(g.fade), {"fade"},
                       [g](DeviceState& s, SkPoint, SkPoint q) { s.v["fade"] = std::round(clampd((g.fade + q.x() / (g.R - g.L) * g.span) * 1000, 0, 5000)); });
  f.look = PicHandle::Ring;
  f.reach = 9;
  o.push_back(f);
}

// ================================================================================================= MIDI Toolkit
// Left the keys that may pass, right what one played note becomes: itself moved, two more notes, and its echoes.
struct KitBox {
  float kL, kR, T, B, mid, half, x0, cw, eL, eR;
  double lo_, hi_, trans, h1, h2, echo, etr, efb;
  KitBox(const V& v, SkSize z) {
    kL = 12; kR = 28; T = 32; B = z.height() - 26; mid = (T + B) / 2; half = (B - T) / 2 - 4; x0 = 50; cw = 35; eL = x0 + 4 * cw + 2; eR = z.width() - 10;
    lo_ = v("lo", 0); hi_ = v("hi", 127); trans = v("trans", 0); h1 = v("h1", 0); h2 = v("h2", 0); echo = v("echo", 0); etr = v("etr", 0); efb = v("efb", 60) / 100;
  }
  float ky(double k) const { return B - (B - T) * (float)clampd(k / 128, 0, 1); }
  double key(float py) const { return std::floor(clampd((B - py) / (B - T) * 128, 0, 127)); }
  float y(double st) const { return mid - half * (float)bendRoot(st, 48); }
  double st(float py, double most) const { return std::round(clampd(bendBack(clampd((mid - py) / half, -1, 1), 48), -most, most)); }
  float cx(int i) const { return x0 + i * cw; }
  float ew() const { return (eR - eL) / 8; }
};
void mutilPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const KitBox g(v, z);
  head(c, a, "Toolkit", g.trans == 0 ? "played, and what it becomes" : fmt("%+.0f semitones", g.trans));
  // the keys that may pass, bottom to top
  const double k0 = std::min(g.lo_, g.hi_), k1 = std::max(g.lo_, g.hi_);
  c->drawRect(SkRect::MakeLTRB(g.kL, g.T, g.kR, g.B), fill(white(.08f)));
  c->drawRect(SkRect::MakeLTRB(g.kL, g.ky(k1 + 1), g.kR, g.ky(k0)), fill(withAlpha(kSoft, .4f)));
  for (int k = 0; k < 128; k += 12) hline(c, g.ky(k), g.kL, g.kR, stroke(SkColorSetARGB(140, 0, 0, 0), 1));
  text(c, a, "keys", (g.kL + g.kR) / 2, z.height() - 10, withAlpha(kSoft, .8f), 8.5f, 1);
  for (int st : {24, 12, -12, -24}) {
    hline(c, g.y(st), g.x0, g.eR, stroke(white(.06f), 1));
    text(c, a, fmt("%+d", st), g.x0 - 3, g.y(st) + 2.5f, white(.28f), 7.5f, 2);
  }
  hline(c, g.mid, g.x0, g.eR, stroke(white(.16f), 1));
  static const char* nm[4] = {"played", "note", "second", "third"};
  const double st[4] = {0, g.trans, g.trans + g.h1, g.trans + g.h2};
  const bool on[4] = {true, true, g.h1 != 0, g.h2 != 0};
  for (int i = 0; i < 4; ++i) {
    const float x = g.cx(i);
    if (i && on[i]) c->drawLine(g.cx(i - 1) + (i > 1 ? 0 : 24), g.y(i > 1 ? g.trans : 0), x, g.y(st[i]), stroke(withAlpha(a.col, .3f), 1, true));
    if (on[i]) bar(c, x, x + 24, g.y(st[i]), 7, i ? withAlpha(a.col, i == 1 ? .95f : .7f) : white(.35f));
    text(c, a, i > 1 && !on[i] ? "off" : nm[i], x + 12, z.height() - 10, white(on[i] ? .5f : .3f), 8.5f, 1);
  }
  double q = 1, at = g.trans;
  for (int e = 1; e <= (int)g.echo; ++e) {
    q *= g.efb;
    at += g.etr;
    if (q < .04) break;
    const float x = g.eL + (e - 1) * g.ew();
    bar(c, x, x + g.ew() - 1.5f, g.y(at), 5, withAlpha(kAmber, (float)(.25 + .7 * q)));
  }
  text(c, a, g.echo >= 1 ? fmt("%.0f echo%s", g.echo, g.echo > 1 ? "es" : "") : "echo off", (g.eL + g.eR) / 2, z.height() - 10, withAlpha(kAmber, .8f), 8.5f, 1);
}
void mutilHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const KitBox g(v, z);
  o.push_back(handle("trans", g.cx(1) + 12, g.y(g.trans), SK_ColorWHITE, fmt("Transpose %+.0f", g.trans), {"trans"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["trans"] = g.st(p.y(), 48); }));
  // how many echoes from left to right, how far each one climbs up and down
  const int n = (int)g.echo;
  PicHandle e = handle("echo", n ? g.eL + (n - .5f) * g.ew() : g.eL - 1, g.y(g.trans + n * g.etr), kAmber,
                       n ? fmt("%d echo%s, each %+.0f", n, n > 1 ? "es" : "", g.etr) : "Echo off", n ? std::vector<std::string>{"echo", "etr"} : std::vector<std::string>{"echo"},
                       [g](DeviceState& s, SkPoint, SkPoint q) {
                         s.v["echo"] = std::round(clampd(g.echo + q.x() / g.ew(), 0, 8));
                         if (g.echo >= 1) s.v["etr"] = std::round(clampd(g.etr - q.y() / 7, -12, 12));
                       });
  e.look = PicHandle::Ring;
  o.push_back(e);
  for (int i = 0; i < 2; ++i) {
    const std::string k = i ? "h2" : "h1";
    const double h = i ? g.h2 : g.h1, base = g.trans;
    PicHandle q = handle(k, g.cx(2 + i) + 12, g.y(base + h), d.color, (i ? "Third note " : "Second note ") + (h == 0 ? std::string("off") : fmt("%+.0f", h)), {k},
                         [g, k, base](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd(g.st(p.y(), 48) - base, -24, 24); });
    q.look = h == 0 ? PicHandle::Ring : PicHandle::Dot;
    o.push_back(q);
  }
  o.push_back(handle("lo", g.kR, g.ky(std::min(g.lo_, 127.)), kSoft, "Lowest key " + noteName((int)g.lo_), {"lo"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["lo"] = g.key(p.y()); }));
  o.push_back(handle("hi", g.kR, g.ky(g.hi_ + 1), kSoft, "Highest key " + noteName((int)g.hi_), {"hi"},
                     [g](DeviceState& s, SkPoint, SkPoint q) { s.v["hi"] = std::round(clampd(g.hi_ - q.y() / (g.B - g.T) * 128, 0, 127)); }));
}

// ================================================================================================= Phase Rotate
// An all-pass (dev_lfosh.h PhaseRot, Q 0.5): the lag is `deg` at the reference and goes from none at the bottom to a
// full turn at the top. Above, a wave at the reference before and after.
struct RotBox {
  float L, R, wT, wB, T, B;
  double deg, hz;
  RotBox(const V& v, SkSize z) { L = 12; R = z.width() - 12; wT = 30; wB = 84; T = 100; B = z.height() - 26; deg = v("deg", 0); hz = v("hz", 50); }
  static constexpr double kTop = 100;  // the axis runs from 20 Hz to a hundred times that
  float x(double f) const { return L + (R - L) * (float)(std::log(clampd(f, 20, 20 * kTop) / 20) / std::log(kTop)); }
  double f(float px) const { return 20 * std::pow(kTop, clampd((px - L) / (R - L), 0, 1)); }
  float y(double dg) const { return B - (B - T) * (float)clampd(dg / 360, 0, 1); }
  double lag(double at) const {
    if (deg < .5) return 0;
    const double c = hz / std::tan(deg * 3.14159265358979 / 720);
    return 4 * std::atan(at / c) * 180 / 3.14159265358979;
  }
};
void rotPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const RotBox g(v, z);
  head(c, a, "Phase", fmt("%.0f\xC2\xB0 later at ", g.deg) + hzText(g.hz));
  const float mid = (g.wT + g.wB) / 2, amp = (g.wB - g.wT) / 2 - 3;
  SkPathBuilder p0, p1;
  for (int i = 0; i <= 120; ++i) {
    const float x = g.L + (g.R - g.L) * i / 120;
    const double ph = i / 120. * 2 * 6.283185307;
    const float y0 = mid - amp * (float)std::sin(ph), y1 = mid - amp * (float)std::sin(ph - g.deg / 360 * 6.283185307);
    if (i) { p0.lineTo(x, y0); p1.lineTo(x, y1); } else { p0.moveTo(x, y0); p1.moveTo(x, y1); }
  }
  hline(c, mid, g.L, g.R, stroke(white(.1f), 1));
  c->drawPath(p0.detach(), stroke(white(.35f), 1.5f, true, 4, 3));
  c->drawPath(p1.detach(), stroke(a.col, 2));
  for (int dg : {90, 180, 270}) hline(c, g.y(dg), g.L, g.R, stroke(white(.06f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 80; ++i) {
    const float x = g.L + (g.R - g.L) * i / 80, y = g.y(g.lag(g.f(x)));
    if (i) p.lineTo(x, y); else p.moveTo(x, y);
  }
  area(c, p, g.L, g.R, g.B, down(g.T, g.B, withAlpha(a.col, .22f), withAlpha(a.col, .02f)), stroke(withAlpha(a.col, .8f), 1.6f));
  for (double f : {50., 200., 1000.}) text(c, a, hzText(f), g.x(f), g.B + 11, white(.35f), 8, 1);
}
void rotHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const RotBox g(v, z);
  o.push_back(handle("deg", g.x(g.hz), g.y(g.deg), SK_ColorWHITE, fmt("%.0f\xC2\xB0 at ", g.deg) + hzText(g.hz), {"deg", "hz"},
                     [g](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["deg"] = std::round(clampd((g.B - p.y()) / (g.B - g.T) * 360, 0, 355));
                       s.v["hz"] = std::round(clampd(g.f(p.x()), 20, 250));
                     }));
}

// ================================================================================================= Sample Delay
struct SdBox {
  float L, R, mid, half, T, y;
  double ms;
  bool smp;
  SdBox(const V& v, SkSize z) { L = 14; R = z.width() - 14; mid = (L + R) / 2; half = (R - L) / 2; T = 34; y = z.height() - 62; ms = v("ms", 0); smp = v.text("u", "ms") == "smp"; }
  float x(double m) const { return mid + half * (float)bendRoot(m, 200); }
  double back(float px) const {
    const double m = bendBack(clampd((px - mid) / half, -1, 1), 200), a = std::fabs(m);
    return a < .02 ? 0 : a < 10 ? std::round(m * 100) / 100 : std::round(m * 10) / 10;
  }
  SkColor col() const { return ms < 0 ? kSoft : kAmber; }
};
void sdlyPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const SdBox g(v, z);
  head(c, a, g.ms == 0 ? "In time" : g.ms < 0 ? "Earlier" : "Later", g.ms == 0 ? "" : delayText(g.ms, g.smp) + "  \xC2\xB7  " + delayText(g.ms, !g.smp));
  // one hit: grey where it was, coloured where it is now
  auto hit = [&](float x, SkColor col, float w) {
    SkPathBuilder p;
    const float half = (g.y - g.T - 20) / 2, m = g.T + half;
    for (int i = 0; i <= 26; ++i) {
      const float X = x + i * 1.6f, h = half * std::exp(-i * .16f);
      p.moveTo(X, m - h).lineTo(X, m + h);
    }
    c->drawPath(p.detach(), stroke(col, w));
  };
  if (g.ms != 0) hit(g.mid, white(.22f), 1);
  hit(g.x(g.ms), g.ms == 0 ? withAlpha(a.col, .9f) : g.col(), 1.2f);
  vline(c, g.mid, g.T, g.y + 6, stroke(white(.25f), 1, true));
  hline(c, g.y, g.L, g.R, stroke(white(.22f), 1));
  for (double m : {-100., -20., -5., -1., 1., 5., 20., 100.}) {
    vline(c, g.x(m), g.y - 3, g.y + 4, stroke(white(.25f), 1));
    text(c, a, fmt("%.0f", std::fabs(m)), g.x(m), g.y + 15, white(.35f), 8, 1);
  }
  if (g.ms != 0) c->drawLine(g.mid, g.y, g.x(g.ms), g.y, stroke(g.col(), 3));
  text(c, a, "earlier", g.L, g.y + 32, white(.45f), 9);
  text(c, a, "ms", g.mid, g.y + 32, white(.35f), 8.5f, 1);
  text(c, a, "later", g.R, g.y + 32, white(.45f), 9, 2);
  if (g.ms < 0) foot(c, a, z, "The other tracks wait " + delayText(-g.ms, false).substr(1));
}
void sdlyHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const SdBox g(v, z);
  o.push_back(handle("ms", g.x(g.ms), g.y, SK_ColorWHITE, g.ms == 0 ? "In time" : delayText(g.ms, g.smp), {"ms"},
                     [g](DeviceState& s, SkPoint p, SkPoint) { s.v["ms"] = g.back(p.x()); }));
}

// ================================================================================================= Arpeggiator
// what the engine plays for a held C major chord (dev_midifx.h Arp::pick), step by step, over the pattern's bars
uint32_t arpDice(uint32_t k) {  // its NoteRnd(k, 99, 0), the first number
  uint32_t s = k * 2654435761u ^ (99 + 0x9E3779B9u) * 2246822519u ^ (0 + 0x85EBCA6Bu) * 3266489917u, r = 0;
  for (int i = 0; i < 3; ++i) { s += 0x6D2B79F5u; uint32_t t = s; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); r = t ^ (t >> 14); }
  return r;
}
struct ArpBox {
  SkRect in, br;           // the steps (stepmap)
  float T = 26, B = 92;    // the notes
  int len, oct;
  double gate, swing, rate;
  struct Note { int step, pitch; float v; };
  std::vector<Note> notes;
  int lo = 0, hi = 12, top = 7;  // half tones over the chord's lowest note; top: the pattern's own highest, without the steps' transpose
  ArpBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    in = stepmap::inner(SkRect::MakeSize(z));
    br = stepmap::bars(in);
    B = in.top() - 9;
    len = std::clamp((int)std::lround(v("len", 16)), 1, 16);
    oct = std::clamp((int)std::lround(v("oct", 1)), 1, 4);
    gate = v("gate", 80) / 100;
    swing = v("swing", 0) / 100;
    rate = std::max(.125, beatsOf(v.text("rate", "1/16")));
    const std::string how = v.text("style", "up");
    std::vector<int> a;
    for (int o = 0; o < oct; ++o) for (int q : {0, 4, 7}) a.push_back(q + 12 * o);
    top = a.back();
    const int M = (int)a.size();
    for (int k = 0; k < len; ++k) {
      const Step st = s.steps.size() == 16 ? s.steps[(size_t)k] : Step();
      if (!(st.v > .01)) continue;
      auto put = [&](int q) { notes.push_back({k, q + st.tr, (float)st.v}); };
      if (how == "chord") { for (int q : {0, 4, 7}) put(q); top = 7; continue; }
      const int two = k % (2 * M), one = k % M, round = k % (2 * M - 2);
      auto cross = [&](int i) { return a[(size_t)(i & 1 ? M - 1 - i / 2 : i / 2)]; };
      put(how == "down" ? a[(size_t)(M - 1 - one)] : how == "updown" ? a[(size_t)(two < M ? two : 2 * M - 1 - two)]
          : how == "downup" ? a[(size_t)(two < M ? M - 1 - two : two - M)] : how == "updownx" ? a[(size_t)(round < M ? round : 2 * M - 2 - round)]
          : how == "conv" ? cross(one) : how == "div" ? cross(M - 1 - one) : how == "rand" ? a[(size_t)std::min<double>(M - 1, arpDice((uint32_t)k) / 4294967296. * M)]
          : how == "thumb" ? (round & 1 ? a[(size_t)(1 + round / 2)] : a[0]) : how == "pinky" ? (round & 1 ? a[(size_t)M - 1] : a[(size_t)(round / 2)]) : a[(size_t)one]);
    }
    lo = 0;
    hi = std::max(12, top);
    for (auto& n : notes) { lo = std::min(lo, n.pitch); hi = std::max(hi, n.pitch); }
  }
  float sw() const { return in.width() / 16; }
  float x(int k) const { return in.left() + k * sw() + (k & 1 ? (float)swing * sw() / 2 : 0); }
  float y(double pitch) const { return B - 4 - (B - T - 8) * (float)((pitch - lo) / (hi - lo)); }
  float topY() const { return y(std::min(hi, top)); }
};
void arpPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const ArpBox g(a.d, a.s, z);
  const float end = g.in.left() + g.len * g.sw();
  // the notes
  text(c, a, "C E G held", 10, 14, white(.55f), 9.5f);
  const double beats = g.len * g.rate;
  text(c, a, "repeats after " + (std::fabs(beats - std::round(beats)) < .01 ? fmt("%.0f", beats) : fmt("%.2f", beats)) + (std::fabs(beats - 1) < .01 ? " beat" : " beats"), 68, 14, white(.35f), 9.5f);
  const double steps = 1 / g.rate;  // in a beat
  for (int k = 0; k <= 16; ++k) {
    const double b = k / steps;
    if (std::fabs(b - std::round(b)) < .01) vline(c, g.in.left() + k * g.sw(), g.T, g.B, stroke(white(.09f), 1));
  }
  for (int p = 0; p <= g.hi; p += 12) hline(c, g.y(p), g.in.left(), g.in.right(), stroke(white(.06f), 1));
  for (auto& n : g.notes) {
    const float y = g.y(n.pitch), x = g.x(n.step);
    bar(c, x + 1, std::min(g.in.right() + 6, x + (float)g.gate * g.sw() - 1), y, 5, withAlpha(a.col, .35f + .65f * n.v));
  }
  hline(c, g.topY(), g.in.right() - 12, g.in.right(), stroke(withAlpha(kSoft, .5f), 1));
  if (g.swing > 0) for (int k = 1; k < g.len; k += 2) vline(c, g.x(k), g.B - 5, g.B, stroke(withAlpha(kAmber, .8f), 1));
  // the steps
  for (int i = 0; i < 16 && a.s.steps.size() == 16; ++i) {
    const Step& st = a.s.steps[(size_t)i];
    const bool on = i < g.len;  // the steps past the pattern's length are not played
    const float x = g.in.left() + i * g.sw(), w = g.sw() - 2, h = std::max(1.5f, g.br.height() * (float)st.v);
    c->drawRoundRect(SkRect::MakeXYWH(x + 1, g.br.top(), w, g.br.height()), 2, 2, fill(white(!on ? .02f : i % 4 ? .045f : .08f)));
    c->drawRoundRect(SkRect::MakeXYWH(x + 1, g.br.bottom() - h, w, h), 2, 2, fill(withAlpha(a.col, on ? .9f : .2f)));
    const float my = (g.br.bottom() + g.in.bottom()) / 2 + 1, dy = std::clamp(-st.tr * .25f, -5.f, 5.f);
    if (st.tr) text(c, a, fmt("%+d", st.tr), x + g.sw() / 2, my + dy + 3, white(on ? .9f : .35f), 8, 1);
    else { hline(c, my, x + 3, x + w - 1, stroke(white(.12f), 1)); c->drawCircle(x + g.sw() / 2, my, 1.6f, fill(withAlpha(a.col, on ? .7f : .25f))); }
  }
  if (g.len < 16) c->drawRect(SkRect::MakeLTRB(end, g.T, g.in.right(), g.B), fill(white(.02f)));
  vline(c, end, g.T, g.br.bottom(), stroke(white(.45f), 1));
}
void arpHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const ArpBox g(d, s, z);
  o.push_back(handle("len", g.in.left() + g.len * g.sw(), g.br.top() - 4, SK_ColorWHITE, fmt("%d steps", g.len), {"len"}, [g](DeviceState& s, SkPoint p, SkPoint) {
    s.v["len"] = std::clamp(std::round((p.x() - g.in.left()) / g.sw()), 1.f, 16.f);
  }));
  // the first note that sounds: its end is the gate
  const int first = g.notes.empty() ? 0 : g.notes[0].step, at = g.notes.empty() ? 0 : g.notes[0].pitch;
  o.push_back(handle("gate", g.x(first) + (float)g.gate * g.sw(), g.y(at), SK_ColorWHITE, fmt("Gate %.0f %%", g.gate * 100), {"gate"}, [g, first](DeviceState& s, SkPoint p, SkPoint) {
    s.v["gate"] = std::clamp((p.x() - g.x(first)) / g.sw() * 100, 5.f, 200.f);
  }));
  // a late step's line at the foot of the notes: how far every other step waits; half a step of way is not much, so it moves twice as fast
  o.push_back(handle("swing", g.x(5), g.B, kAmber, fmt("Swing %.0f %%", g.swing * 100), {"swing"}, [was = g.swing * 100](DeviceState& s, SkPoint, SkPoint d) {
    s.v["swing"] = std::clamp(was + d.x() * 2, 0., 75.);
  }));
  o.push_back(handle("oct", g.in.right() - 6, g.topY(), kSoft, g.oct == 1 ? "1 octave" : fmt("%d octaves", g.oct), {"oct"}, [was = g.oct](DeviceState& s, SkPoint, SkPoint d) {
    s.v["oct"] = std::clamp((int)std::lround(was - d.y() / 14), 1, 4);
  }));
}

bool arpTool(const DeviceDef& d, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  static constexpr int kUp[] = {-12, 0, 7, 12};
  if (!stepTool(s.steps, id, (size_t)std::clamp((int)std::lround(V{d, s}("len", 16)), 1, 16), Step{}, [] {
        return Step{toolChance() < .2 ? 0 : (55 + 5 * std::floor(toolChance() * 10)) / 100, toolChance() < .35 ? kUp[(size_t)(toolChance() * 4)] : 0};
      })) return false;
  keys.push_back("c:steps");
  return true;
}
}  // namespace

void noteFxPics(std::map<std::string, InstPic>& o) {
  // a press beside the grab points takes the nearest one along, as in fx_pics2.cpp
  auto add = [&](const char* type, float width, decltype(InstPic::paint) paint, decltype(InstPic::handles) handles) {
    InstPic p{width, paint, handles};
    p.jump = InstPic::Near;
    o[type] = p;
  };
  add("ndelay", 196, ndelayPaint, ndelayHandles);
  add("nlen", 196, nlenPaint, nlenHandles);
  add("nstrum", 196, nstrumPaint, nstrumHandles);
  add("nquant", 236, nquantPaint, nquantHandles);
  add("nvel", 196, nvelPaint, nvelHandles);
  add("nfilt", 236, nfiltPaint, nfiltHandles);
  add("nrand", 196, nrandPaint, nrandHandles);
  add("nrep", 236, nrepPaint, nrepHandles);
  add("nacc", 196, naccPaint, naccHandles);
  add("nharm", 216, nharmPaint, nharmHandles);
  add("nbend", 196, nbendPaint, nbendHandles);
  add("nlfo", 236, nlfoPaint, nlfoHandles);
  add("mutil", 256, mutilPaint, mutilHandles);
  add("ftrot", 196, rotPaint, rotHandles);
  add("sdly", 196, sdlyPaint, sdlyHandles);
  InstPic latch{196, nlatchPaint, noHandles};  // one way under the other: a click picks it
  latch.tap = nlatchTap;
  o["nlatch"] = latch;
  InstPic mono{196, nmonoPaint, noHandles};
  mono.tap = nmonoTap;
  o["nmono"] = mono;
  InstPic row{260, nseqPaint, nseqHandles};  // drawn with the pointer: a press beside its one line is the pen
  row.press = nseqPress;
  row.twice = nseqTwice;
  row.tools = &kNoteTools;
  row.tool = nseqTool;
  o["nseq"] = row;
  InstPic arp{300, arpPaint, arpHandles};  // beside the grab points PictureView::stepPointer draws the steps
  arp.tools = &kNoteTools;
  arp.tool = arpTool;
  o["arp"] = arp;
}

}  // namespace fn::dev
