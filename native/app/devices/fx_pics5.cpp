// Fortuan Native: the pictures of the last effects that had only their family's (24 Dec 2026): Echo Tape, Vector Delay, Voice.
// The numbers are the engine's (dev_echotape.h): what is drawn is what is heard.
#include <algorithm>
#include <array>
#include <cmath>

#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"
#include "devices/live_kit.h"
#include "devices/pic_field.h"
#include "scene.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
// ================================================================================================= Echo Tape
// The echoes over the time: what the left side plays stands above the middle line, the right side's part below it. Every
// echo is lower by Repeats, moved by Swing, lifted or lowered by Pulse. In Pattern the picture is the pattern itself: up to
// sixteen taps, each taken by the hand, and the line where it starts again. Eight heads: the tape is the middle line, and every
// head stands on it where it plays, or is lifted off it. Under it the band that the first echo keeps and
// what is left of it at the fourth.
struct TapeMachine { const char* name; double low, high, fadeDb, scoop; };  // dev_echotape.h, kMach: the fixed voicing and the shelf of each pass
constexpr TapeMachine kTapes[] = {{"Reel", 0, 16000, .6, 0}, {"Loop", 60, 9000, .8, -2}, {"Worn", 90, 5000, 1.5, 0}, {"Bucket", 60, 0, 1, 0},
                                  {"Clean", 0, 0, .8, 0},    {"Grit", 400, 3000, 1, 0},  {"Haze", 0, 8000, .4, 0}};
const char* const kTapeNotes[] = {"1/2", "1/4", "1/8", "1/16", "1/32", "1/64"};
double tapeBeats(const std::string& s) {
  for (int i = 0; i < 6; ++i) if (s == kTapeNotes[i]) return 2. / (1 << i);
  return .5;
}

struct TapeTap { double step, lev; };  // as the song keeps it: 1/64 notes from the start, 0..100 %
std::vector<TapeTap> tapeTaps(const DeviceState& s) {
  std::vector<TapeTap> o;
  if (auto it = s.nest.find("pat"); it != s.nest.end())
    for (size_t i = 0; i < it->second.size() && o.size() < 16; ++i)
      if (const fm::Value x = it->second.at(i); x.size() >= 2) o.push_back({clampd(x.at(0).num(), 0, 128), clampd(x.at(1).num(), 0, 100)});
  if (o.empty()) o = {{8, 100}, {16, 70}, {24, 50}, {28, 35}};  // the engine's own when the song has none
  return o;
}
void setTapeTaps(DeviceState& s, std::vector<TapeTap> t) {
  std::sort(t.begin(), t.end(), [](const TapeTap& a, const TapeTap& b) { return a.step < b.step; });
  std::vector<fm::Value> xs;
  for (auto& q : t) xs.push_back(fm::makeArr({fm::Value::num(q.step), fm::Value::num(std::round(q.lev))}));
  s.nest["pat"] = fm::makeArr(std::move(xs));
}

struct TapeEcho { double at; double l, r; };  // seconds (Pattern: beats), and how loud on each side (1 = the first echo)

struct TapeBox {
  static constexpr double kMax = 4;  // seconds
  float L, R, T, B, mid, fT, fB;
  bool two, bounce, pattern, heads, free;  // heads: eight heads, on the same axis as a pattern
  double beat, tL, tR, rep, swing, blend, first, up, down, spread, len;
  std::vector<TapeEcho> e;
  std::vector<double> tone, sided;   // eight heads: the tone and the side of each, -1 to 1
  std::vector<double> shape, late;  // Pattern: what the shape makes of a tap's level, and how far Swing moves it
  std::string note, noteR, kind;
  bool cluster = false;
  TapeBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    L = 12; R = z.width() - 12; T = 22; B = z.height() - 58; mid = (T + B) / 2; fT = z.height() - 40; fB = z.height() - 12;
    const std::string m = v.text("mode", "One");
    two = m == "Two"; bounce = m == "Bounce"; heads = m == "Heads"; pattern = heads || m == "Pattern";
    kind = v.text("sync", "note");
    if (!kind.empty()) kind[0] = (char)std::tolower((unsigned char)kind[0]);
    free = kind == "free";
    note = v.text("note", "1/8"); noteR = v.text("noteR", note.c_str());
    beat = 60 / std::max(20., picTempo());
    const double mul = kind == "dotted" ? 1.5 : kind == "triplet" ? 2. / 3 : 1;
    const double lean = clampd(v("lean", 0), -100, 100) / 100 * .25 * beat;
    auto secs = [&](double ms, const std::string& n) { return clampd((free ? clampd(ms, 1.5, 3000) / 1000 : tapeBeats(n) * mul * beat) + lean, .0015, 4); };
    tL = secs(v("time", 350), note);
    tR = two || bounce ? secs(v("timeR", v("time", 350)), noteR) : tL + clampd(v("offset", 8), 0, 25) / 1000 * std::min(1., v("spread", 80) / 50);
    rep = clampd(v("rep", 35), 0, 120) / 100;
    swing = clampd(v("swing", 0), -100, 100) / 100;
    blend = clampd(v("blend", 25), 0, 100) / 100;
    const double pulse = clampd(v("pulse", 0), -100, 100) / 100;
    up = std::pow(10., .3 * pulse); down = std::pow(10., -.3 * pulse);  // 6 dB
    first = .3 + .4 * blend;
    spread = clampd(v("spread", 80), 0, 200) / 100;
    drag = clampd(v("drag", 25), 0, 100) / 100;
    len = clampd(v("patlen", 2), 1, 8);
    auto side = [&](double l, double r) { const double m = (l + r) / 2, q = (l - r) / 2 * spread; return std::pair(std::fabs(m + q), std::fabs(m - q)); };
    if (heads) {  // dev_echotape.h, readHeads() and the mix of each head
      for (int i = 0; i < 8; ++i) {
        const std::string n = std::to_string(i + 1);
        const double lev = clampd(v(("hl" + n).c_str(), i == 2 ? 100 : i == 5 ? 80 : i == 7 ? 60 : 0), 0, 100) / 100, q = clampd(v(("hs" + n).c_str(), 0), -100, 100) / 100, a = (q + 1) * .7853981634;
        tone.push_back(clampd(v(("ht" + n).c_str(), 0), -100, 100) / 100);
        sided.push_back(q);
        e.push_back({clampd(v(("hp" + n).c_str(), 12.5 * (i + 1)), 1, 100) / 100 * len, lev * std::cos(a) * 1.41421356, lev * std::sin(a) * 1.41421356});
      }
      return;
    }
    if (pattern) {
      const std::string sh = v.text("patshape", "Flat"), pp = v.text("patpan", "Alternate");
      cluster = sh == "Cluster";
      const std::vector<TapeTap> t = tapeTaps(s);
      const size_t n = t.size();
      std::vector<double> at(n);
      for (size_t i = 0; i < n; ++i) {
        const double x = n > 1 ? (double)i / (double)(n - 1) : 0, hump = std::sin(3.14159265358979 * x);
        shape.push_back(sh == "Decay" ? 1 - .75 * x : sh == "Rise" ? .25 + .75 * x : sh == "Swell" ? .3 + .7 * hump : sh == "Dip" ? 1 - .7 * hump : 1);
        at[i] = clampd(placed(t[i].step / 16), .0015 / beat, len);
      }
      late.assign(n, 0);
      if (swing != 0) for (size_t i = 1; i < n; i += 2) {
        const double gap = at[i] - at[i - 1];
        if (gap <= 0) continue;
        const double room = swing > 0 ? (i + 1 < n ? at[i + 1] - at[i] : len - at[i]) : gap;
        late[i] = clampd(swing * gap / 3, -.9 * room, .9 * std::max(0., room));
      }
      for (size_t i = 0; i < n; ++i) {
        const double x = n > 1 ? (double)i / (double)(n - 1) : .5, g = (double)(i + 1) * .6180339887498949;
        const double q = n < 2 || pp == "Centre" ? 0 : pp == "Wide" ? (i & 1 ? 1 : -1) : pp == "Pairs" ? ((i >> 1) & 1 ? .8 : -.8) : pp == "Sweep right" ? -.9 + 1.8 * x
                         : pp == "Sweep left" ? .9 - 1.8 * x : pp == "Scatter" ? (g - std::floor(g)) * 1.8 - .9 : i & 1 ? .6 : -.6;
        const double a = t[i].lev / 100 * shape[i] * (i & 1 ? down : up);
        const auto [l, r] = side(a * (1 - q) / (1 + std::fabs(q)), a * (1 + q) / (1 + std::fabs(q)));
        e.push_back({at[i] + late[i], l, r});
      }
      return;
    }
    // the n-th echo: n = 1 the first
    const double sL = swing * (bounce ? std::min(tL, tR) : tL) / 3, sR = swing * tR / 3;
    double amp = 1;
    for (int n = 1; n <= 32 && amp > .015; ++n, amp *= rep) {
      const bool even = n % 2 == 0;
      const double a = amp * (even ? down : up);
      if (bounce) {
        const double at = (double)((n + 1) / 2) * tL + (double)(n / 2) * tR + (even ? sL : 0);
        const auto [l, r] = side(even ? 0 : a, even ? a : 0);
        if (at < kMax) e.push_back({at, l, r});
      } else {
        const double l = n * tL + (even ? sL : 0), r = n * tR + (even ? sR : 0);
        if (two) {
          const auto [ll, lr] = side(a, 0);
          if (l < kMax) e.push_back({l, ll, lr});
          if (r < kMax) e.push_back({r, lr, ll});
        } else {
          if (l < kMax) e.push_back({l, a, 0});
          if (r < kMax) e.push_back({r, 0, a});
        }
      }
    }
  }
  double placed(double beats) const { return cluster ? len * std::pow(clampd(beats / len, 0, 1), 1.6) : beats; }
  double unplaced(double beats) const { return cluster ? len * std::pow(clampd(beats / len, 0, 1), 1 / 1.6) : beats; }
  double span() const { return len * 1.16; }  // Pattern: the axis, with a little of what comes after the line
  float x(double t) const {
    if (pattern) return L + (R - L) * (float)clampd(t / span(), 0, 1);
    return L + (R - L) * (float)std::sqrt(clampd(t, 0, kMax) / kMax);  // short times get room
  }
  double t(float px) const {
    const double u = clampd((px - L) / (R - L), 0, 1);
    return pattern ? u * span() : u * u * kMax;
  }
  float h() const { return (B - T) / 2; }
  float high(double a) const { return h() * (float)clampd(a * first, 0, 1); }  // a level as points from the middle line
  double level(float pts) const { return std::max(0.f, pts) / h() / first; }
  double drag = 0;
  float dry() const { return h() * (float)std::max(.1, .9 * std::cos(blend * 1.5707963)); }           // the sound itself
  float lands(int n) const { return (float)(drag * drag * 3 * std::sin(n * 1.7)); }                  // tape: the n-th echo does not land exactly
  float wide(int n) const { return pattern ? 5 : std::max(2.5f, 5 - n * .15f); }
  float fx(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  std::string says(bool right) const {
    const std::string n = right ? noteR : note;
    return free ? msText(right ? tR : tL) : n + (kind == "dotted" ? " dotted" : kind == "triplet" ? " triplet" : "");
  }
};

void tapePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const TapeBox E(a.d, a.s, z);
  V v{a.d, a.s};
  const SkColor col = a.col;
  const std::string back = pct(E.rep * 100) + " back";
  const float w = text(c, a, E.heads ? "Heads" : E.pattern ? "Pattern" : "Echoes", E.L, 13, col, 9.5f, 0, true);
  int down8 = 0;
  for (auto& q : E.e) down8 += q.l > 0 || q.r > 0;
  text(c, a, E.heads    ? fmt("%d of 8 on the tape, ", down8) + fmt("a loop of %.4g beats", E.len)
             : E.pattern ? fmt("%d echoes in %.4g beats", (int)E.e.size(), E.len)
             : E.bounce ? E.says(false) + ", then " + E.says(true) + " \xC2\xB7 " + back
             : E.two    ? E.says(false) + " left, " + E.says(true) + " right \xC2\xB7 " + back
                        : E.says(false) + " \xC2\xB7 " + back, E.L + w + 7, 13, white(.5f), 9);
  // ---- the time
  if (E.pattern) {
    const int per = E.len > 4 ? 2 : 4;  // sixteenths, or eighths in a long one
    for (int i = 0; i <= (int)std::floor(E.len * per + 1e-6); ++i) vline(c, E.x((double)i / per), E.T, E.B, stroke(white(i % per ? .035f : .1f), 1));
  } else {
    float room = 0;  // a time is written where the one before it ended
    for (double t : {.1, .25, .5, 1., 2.}) {
      vline(c, E.x(t), E.T, E.B, stroke(white(.05f), 1));
      if (E.x(t) >= room) room = E.x(t) + 9 + text(c, a, t < 1 ? fmt("%.0f ms", t * 1000) : fmt("%.0f s", t), E.x(t) + 3, E.B, white(.22f), 8);
    }
  }
  hline(c, E.mid, E.L, E.R, stroke(white(.14f), 1));
  if (E.heads) c->drawRect(SkRect::MakeLTRB(E.L, E.mid - 2.5f, E.x(E.len), E.mid + 2.5f), fill(withAlpha(col, .3f)));  // the tape
  text(c, a, "L", E.R, E.T + 28, white(.3f), 8, 2);
  text(c, a, "R", E.R, E.B, white(.3f), 8, 2);
  // ---- the sound itself, then its echoes
  const float dry = E.dry();
  auto bar = [&](float x, float up, float down, float wide, SkColor ink) {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(x - wide / 2, E.mid - up, x + wide / 2, E.mid + down), std::min(1.5f, wide / 2), 1.5f), fill(ink));
  };
  bar(E.L + 1.5f, dry, dry, 3.5f, white(a.under ? .25f : .85f));
  const double smear = clampd(v("smear", 0), 0, 100) / 100 + (v.text("mach", "Loop") == "Haze" ? .35 : 0);
  int n = 0;
  for (auto& q : E.e) {
    const float up = E.high(q.l), down = E.high(q.r);
    ++n;
    if (up < .5f && down < .5f) continue;
    const float x = E.x(q.at) + E.lands(n);
    if (smear > .01) bar(x + 2, up * .8f, down * .8f, 5 + (float)(smear * (8 + v("ssize", 50) * .16)), withAlpha(col, .22f));
    bar(x, up, down, E.wide(n), withAlpha(col, E.pattern ? .9f : (float)clampd(1 - n * .05, .35, .95)));
  }
  if (E.pattern) {  // where it starts again, and how loud
    const float x = E.x(E.len);
    vline(c, x, E.T, E.B, stroke(withAlpha(kAmber, .7f), 1, true));
    for (auto& q : E.e)
      if (E.len + q.at < E.span()) bar(E.x(E.len + q.at), E.high(q.l * E.rep), E.high(q.r * E.rep), 4, withAlpha(col, .3f));
  }
  if (E.heads)
    for (size_t i = 0; i < E.e.size(); ++i) {  // the head itself: on the tape, or lifted off it; its number under it
      const float x = E.x(E.e[i].at);
      const bool on = E.e[i].l > 0 || E.e[i].r > 0;
      const float y = on ? E.mid : E.mid - 13;
      const SkRect r = SkRect::MakeLTRB(x - 5, y - 6, x + 5, y + 6);
      c->drawRRect(SkRRect::MakeRectXY(r, 2.5f, 2.5f), fill(on ? white(.92f) : white(.22f)));
      vline(c, x, y - 4, y + 4, stroke(SkColorSetARGB(on ? 200 : 120, 0, 0, 0), 1));  // colour: the gap of the head, black on a light head
      if (E.tone[i] != 0) c->drawRect(E.tone[i] < 0 ? SkRect::MakeLTRB(r.left(), r.bottom() + 1.5f, r.right(), r.bottom() + 1.5f + (float)(-E.tone[i] * 6))
                                                    : SkRect::MakeLTRB(r.left(), r.top() - 1.5f - (float)(E.tone[i] * 6), r.right(), r.top() - 1.5f), fill(withAlpha(kTone, .9f)));
    }
  // ---- the band an echo keeps: the first and the fourth
  const TapeMachine* M = &kTapes[1];
  for (auto& q : kTapes) if (v.text("mach", "Loop") == q.name) M = &q;
  double lo = std::max(v("lowc", 100), M->low), hi = v("highc", 6000);
  if (!M->high && M->low) hi = std::min(hi, clampd(12000 * std::sqrt(.05 / std::max(1e-3, E.pattern ? E.len * E.beat : E.tL)), 1500, 10000));  // Bucket: a long echo is a dark one
  const double tone = v("tone", 0), fade = M->fadeDb * v("fade", 30) / 50;
  auto dB = [&](double f, int pass) {
    auto low = [&](double at, double q) { const double r = f / at; return -10 * std::log10((1 - r * r) * (1 - r * r) + r * r / (q * q)); };
    auto shelf = [&](double at) { const double r = f / at; return r * r / (1 + r * r); };
    const double h = lo / f;
    double g = -10 * std::log10((1 - h * h) * (1 - h * h) + h * h * 2) + low(hi, .707) + (M->high ? low(M->high, .6) : 0);
    g += M->scoop / (1 + std::pow((f / 500 - 500 / f) * .8, 2)) + tone * .5 * (shelf(3000) - (1 - shelf(300))) - fade * shelf(4000);
    return g * pass;
  };
  c->drawRRect(cornered(SkRect::MakeLTRB(E.L, E.fT, E.R, E.fB), 3), fill(white(.04f)));
  text(c, a, "Tone", E.L, E.fT - 4, kTone, 9.5f, 0, true);
  text(c, a, "first and fourth echo \xC2\xB7 " + hzText(lo) + " to " + hzText(hi), E.R, E.fT - 4, white(.5f), 9, 2);
  for (int pass : {4, 1}) {
    SkPathBuilder p;
    for (int i = 0; i <= 92; ++i) {
      const double g = dB(20 * std::pow(1000., i / 92.), pass);
      const float X = E.L + (E.R - E.L) * i / 92.f, Y = E.fT + 6 + (E.fB - E.fT - 6) * (float)clampd(-g / 36, -.15, 1);
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    if (pass == 1) area(c, p, E.L, E.R, E.fB, down(E.fT, E.fB, withAlpha(kTone, .28f), withAlpha(kTone, .03f)), stroke(kTone, 1.6f));
    else c->drawPath(p.detach(), stroke(withAlpha(kTone, .45f), 1.2f));
  }
}

// while it sounds: what went in travels along the time and lights every echo it comes to, on each side as loud as it sounds there
void tapeMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const TapeBox E(a.d, a.s, z);
  const double unit = E.pattern ? E.beat : 1;  // Pattern counts in beats
  double last = 0;
  for (auto& q : E.e) last = std::max(last, q.at);
  if (E.pattern) last = std::max(last, E.len);
  const Past& p = past(a, last * unit + .1);
  liveTrail(c, p, E.L, E.x(last), E.mid, 7, true, [&](float px) { return E.t(px) * unit; });
  auto light = [&](float x, float up, float down, float wide, double ago) {
    if (const float on = (float)p.lit(ago); on * std::max(up, down) > .5f) c->drawRect(SkRect::MakeLTRB(x - wide / 2, E.mid - up * on, x + wide / 2, E.mid + down * on), fill(white(.9f)));
  };
  light(E.L + 1.5f, E.dry(), E.dry(), 3.5f, 0);
  int n = 0;
  for (auto& q : E.e) { ++n; light(E.x(q.at) + E.lands(n), E.high(q.l), E.high(q.r), E.wide(n), q.at * unit); }
}
double tapeWaits(const DeviceDef& d, const DeviceState& s) {
  const TapeBox E(d, s, SkSize::Make(300, 202));
  return (E.pattern ? E.len * E.beat : std::max(E.tL, E.tR)) + .5;
}

// the note value that lies nearest to a time
void tapeStep(DeviceState& s, const TapeBox& E, const char* key, double sec) {
  const double mul = E.kind == "dotted" ? 1.5 : E.kind == "triplet" ? 2. / 3 : 1;
  const char* best = kTapeNotes[0];
  double off = 1e9;
  for (const char* n : kTapeNotes)
    if (const double d = std::fabs(std::sqrt(tapeBeats(n) * mul * E.beat) - std::sqrt(std::max(0., sec))); d < off) { off = d; best = n; }
  s.s[key] = best;
}

void tapeHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const TapeBox E(d, s, z);
  V v{d, s};
  const SkColor col = d.color;
  if (E.pattern) {
    const std::vector<TapeTap> taps = E.heads ? std::vector<TapeTap>() : tapeTaps(s);
    for (size_t i = 0; E.heads && i < E.e.size(); ++i) {
      const std::string n = std::to_string(i + 1), hp = "hp" + n, hl = "hl" + n, hs = "hs" + n, ht = "ht" + n;
      const TapeEcho& q = E.e[i];
      const bool left = q.l >= q.r, on = q.l > 0 || q.r > 0;
      const double most = std::max(std::cos((E.sided[i] + 1) * .7853981634), std::sin((E.sided[i] + 1) * .7853981634)) * 1.41421356;
      PicHandle h = handle("h" + n, E.x(q.at), on ? E.mid + (left ? -1 : 1) * std::max(9.f, E.high(std::max(q.l, q.r))) : E.mid - 13, col,
                           on ? "Head " + n + fmt(" \xC2\xB7 beat %.4g \xC2\xB7 %.0f %%", 1 + q.at, v(hl.c_str(), 0)) : "Head " + n + " is lifted: pull it up to hear it", {hp, hl},
                           [E, hp, hl, left, on, most, x = E.x(q.at), y0 = on ? E.high(std::max(q.l, q.r)) : 0.f](DeviceState& s, SkPoint, SkPoint m) {
                             const double grid = E.len > 4 ? 4 : 8;  // it holds on to sixteenths, in a short loop to thirty-seconds
                             if (std::fabs(m.x()) > 3) s.v[hp] = clampd(std::round(E.t(x + m.x()) * grid) / grid / E.len * 100, 1, 100);
                             s.v[hl] = std::round(clampd(E.level(y0 + (left ? -m.y() : m.y())) / most, 0, 1) * 100);
                           });
      h.reach = 9;
      o.push_back(h);
      if (!on) continue;
      PicHandle t = handle("t" + n, E.x(q.at), E.mid + (left ? 12 : -12), kTone,
                           "Head " + n + (E.tone[i] < 0 ? fmt(" \xC2\xB7 darker %.0f %%", -E.tone[i] * 100) : E.tone[i] > 0 ? fmt(" \xC2\xB7 thinner %.0f %%", E.tone[i] * 100) : std::string(" \xC2\xB7 full tone")) +
                               (E.sided[i] < 0 ? fmt(" \xC2\xB7 %.0f %% left", -E.sided[i] * 100) : E.sided[i] > 0 ? fmt(" \xC2\xB7 %.0f %% right", E.sided[i] * 100) : std::string(" \xC2\xB7 middle")), {ht, hs},
                           [ht, hs, t0 = E.tone[i], s0 = E.sided[i]](DeviceState& s, SkPoint, SkPoint m) {  // up and down its tone, sideways its side
                             auto hold = [](double x) { return std::fabs(x) < 6 ? 0. : clampd(std::round(x), -100, 100); };
                             if (std::fabs(m.y()) > 2) s.v[ht] = hold(t0 * 100 - m.y() * 1.6);
                             if (std::fabs(m.x()) > 2) s.v[hs] = hold(s0 * 100 + m.x() * 1.6);
                           });
      t.look = PicHandle::Ring;
      t.reach = 6;
      o.push_back(t);
    }
    for (size_t i = 0; i < taps.size() && i < E.e.size(); ++i) {
      const TapeEcho& q = E.e[i];
      const bool left = q.l >= q.r;
      const double loud = std::max(q.l, q.r), was = taps[i].lev, gain = was > 0 ? loud / was : 0;
      PicHandle h = handle("k" + std::to_string(i), E.x(q.at), E.mid + (left ? -1 : 1) * E.high(loud), col, fmt("Echo %d \xC2\xB7 beat %.4g \xC2\xB7 %.0f %%", (int)i + 1, 1 + q.at, was), {},
                           [E, taps, i, left, gain, q, late = E.late[i]](DeviceState& s, SkPoint p, SkPoint m) {
                             std::vector<TapeTap> t = taps;
                             const double at = E.unplaced(E.t(E.x(q.at) + m.x()) - late);
                             t[i].step = clampd(std::round(at * 16), 1, std::floor(E.len * 16));
                             const double want = E.level(left ? E.mid - p.y() : p.y() - E.mid);
                             t[i].lev = clampd(gain > 0 ? want / gain : want * 100, 0, 100);
                             setTapeTaps(s, t);
                           });
      h.reach = 9;
      h.part = "pat";
      o.push_back(h);
    }
    PicHandle end = handle("again", E.x(E.len), E.mid - E.h() * (float)(E.rep / 1.2), kAmber, fmt("Again after %.4g beats at %.0f %%", E.len, E.rep * 100), {"patlen", "rep"},
                           [E](DeviceState& s, SkPoint p, SkPoint m) {
                             s.v["patlen"] = clampd(std::round(E.t(E.x(E.len) + m.x())), 1, 8);
                             s.v["rep"] = clampd(std::round((E.mid - p.y()) / E.h() * 120), 0, 120);
                           });
    o.push_back(end);
  } else {
    auto at = [E](DeviceState& s, double sec, const char* ms, const char* note) {  // E as a copy: the grab points keep this after the function has ended
      if (E.free) s.v[ms] = clampd(sec * 1000, 1.5, 3000); else tapeStep(s, E, note, sec);
    };
    // the first echo is the time, the second its strength against the first
    o.push_back(handle("time", E.x(E.tL), E.mid - E.high(E.up), col, "Time " + E.says(false), {"time", "c:note"},
                       [E, at](DeviceState& s, SkPoint p, SkPoint) { at(s, E.t(p.x()), "time", "note"); }));
    const double sh = E.swing * (E.bounce ? std::min(E.tL, E.tR) : E.tL) / 3, plain = E.bounce ? E.tL + E.tR : 2 * E.tL, second = plain + sh;
    const float x2 = E.x(std::min(TapeBox::kMax, second));
    const float y2 = E.high(E.rep * E.down);
    if (E.bounce) {  // on the right side: its place is the right side's time
      o.push_back(handle("rep", x2, E.mid + y2, col, "Repeats " + pct(E.rep * 100) + " \xC2\xB7 " + E.says(true), {"rep", "timeR", "c:noteR"}, [E, at, sh](DeviceState& s, SkPoint p, SkPoint m) {
        s.v["rep"] = clampd(E.level(p.y() - E.mid) / E.down * 100, 0, 120);
        if (std::fabs(m.x()) > 3) at(s, E.t(p.x()) - E.tL - sh, "timeR", "noteR");
      }));
    } else {
      o.push_back(handle("rep", x2, E.mid - y2, col, "Repeats " + pct(E.rep * 100), {"rep"},
                         [E](DeviceState& s, SkPoint p, SkPoint) { s.v["rep"] = clampd(E.level(E.mid - p.y()) / E.down * 100, 0, 120); }));
      if (E.two)
        o.push_back(handle("timeR", E.x(E.tR), E.mid + E.high(E.up), col, "Time right " + E.says(true), {"timeR", "c:noteR"},
                           [E, at](DeviceState& s, SkPoint p, SkPoint) { at(s, E.t(p.x()), "timeR", "noteR"); }));
    }
    PicHandle sw = handle("swing", x2, E.mid, kAmber, fmt("Swing %+.0f %%", E.swing * 100), {"swing"},
                          [E, plain, base = E.bounce ? std::min(E.tL, E.tR) : E.tL](DeviceState& s, SkPoint p, SkPoint) {
                            const double q = (E.t(p.x()) - plain) * 3 / std::max(1e-4, base) * 100;
                            s.v["swing"] = clampd(std::fabs(q) < 6 ? 0 : std::round(q), -100, 100);  // it holds on to straight
                          });
    sw.look = PicHandle::Ring;
    sw.reach = 8;
    o.push_back(sw);
  }
  const float mid = (E.fT + E.fB) / 2 + 2;
  o.push_back(handle("lo", E.fx(v("lowc", 100)), mid, kTone, "Cut low " + hzText(v("lowc", 100)), {"lowc"}, [E](DeviceState& s, SkPoint p, SkPoint) { s.v["lowc"] = clampd(E.hz(p.x()), 20, 1000); }));
  o.push_back(handle("hi", E.fx(v("highc", 6000)), mid, kTone, "Cut high " + hzText(v("highc", 6000)), {"highc"}, [E](DeviceState& s, SkPoint p, SkPoint) { s.v["highc"] = clampd(E.hz(p.x()), 1000, 20000); }));
}

// Pattern: a double-click on an echo takes it away, elsewhere it puts a new one there, as loud as the pointer is high
bool tapeTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const TapeBox E(d, s, z);
  if (!E.pattern || p.y() < E.T - 6 || p.y() > E.B + 6) return false;
  if (E.heads) {  // on a head: lift it, or put it on the tape
    int best = -1;
    for (int i = 0; i < 8; ++i) if (const float by = std::fabs(E.x(E.e[(size_t)i].at) - p.x()); by < 7 && (best < 0 || by < std::fabs(E.x(E.e[(size_t)best].at) - p.x()))) best = i;
    if (best < 0) return false;
    const std::string k = "hl" + std::to_string(best + 1);
    s.v[k] = E.e[(size_t)best].l > 0 || E.e[(size_t)best].r > 0 ? 0 : 80;
    keys.push_back(k);
    return true;
  }
  std::vector<TapeTap> t = tapeTaps(s);
  for (size_t i = 0; i < t.size() && i < E.e.size(); ++i) {
    if (std::fabs(E.x(E.e[i].at) - p.x()) > 5) continue;
    if (t.size() <= 1) return false;
    t.erase(t.begin() + (long)i);
    setTapeTaps(s, t);
    keys.push_back("pat");
    return true;
  }
  const double at = E.t(p.x());
  if (t.size() >= 16 || at > E.len) return false;
  t.push_back({clampd(std::round(E.unplaced(at) * 16), 1, std::floor(E.len * 16)), clampd(E.level(std::fabs(p.y() - E.mid)) * 100, 5, 100)});
  setTapeTaps(s, t);
  keys.push_back("pat");
  return true;
}

// ================================================================================================= Vector Delay
// Every dot is one echo, flown by the effect's own code (inst_sound_echo.cpp): as big as it is loud, in the colour of the
// side it plays on. What its place does to the echo stands on the axes: how far right, how high up and how far out move the
// pan, the filter, the time ... The box is where the dots may fly, the cone where the emitter shoots them. Under the field
// the same echoes over the time, with their repeats.
SkColor sideCol(float p) {  // left, middle, right
  return ui::mix(p < 0 ? kBand[2] : kAmber, kTone, std::min(1.f, std::fabs(p)));
}
const char* vecSays(const std::string& t) {
  return t == "time" ? "time" : t == "pitch" ? "pitch" : t == "pan" ? "pan" : t == "gain" ? "level" : t == "cut" ? "filter" : "nothing";
}

struct VecBox : Field {
  static constexpr double kMax = 4;      // seconds: the longest echo there is
  static constexpr float kFrom = 14;     // points from the middle where an amount begins
  double sc, time, fb, ax, ay, ad, ex, ey, ea, ew;
  bool emits;
  std::string sync, tx, ty, td;
  float cx, cy, hx, hy;                  // the middle, and from it to the edges
  VecBox(const DeviceDef& d, const DeviceState& s, SkSize z) : Field(z) {
    V v{d, s};
    sc = clampd(v("sc", 100), 0, 200) / 100;
    sync = v.text("sync", "1/8 dotted");
    time = clampd(noteBeats(sync) > 0 ? noteBeats(sync) * beatSecs() : v("time", 250) / 1000, .001, kMax);
    fb = clampd(v("fb", 45), 0, 100) / 100;
    ax = clampd(v("ax", 100), -100, 100) / 100; ay = clampd(v("ay", 50), -100, 100) / 100; ad = clampd(v("ad", 35), -100, 100) / 100;
    tx = v.text("tx", "pan"); ty = v.text("ty", "cut"); td = v.text("td", "time");
    const std::string e = v.text("em", "0");
    emits = e == "1" || e == "true";
    const Range R = rangeOf(v);
    ex = clampd(v("ex", 0), R.x0 * 2 - 1, R.x1 * 2 - 1); ey = clampd(v("ey", 0), R.y0 * 2 - 1, R.y1 * 2 - 1);
    ea = v("ea", 90) * 3.14159265358979 / 180; ew = clampd(v("ew", 60), 0, 360) * 3.14159265358979 / 180;
    cx = x(0); cy = y(0); hx = (fx1 - fx0) / 2; hy = (fy1 - fy0) / 2;
  }
  float at(double sec) const { return fx0 + (fx1 - fx0) * (float)std::sqrt(clampd(sec, 0, kMax) / kMax); }  // the strip: short times get room
  double sec(float px) const { const double u = clampd((px - fx0) / (fx1 - fx0), 0, 1); return u * u * kMax; }
  // an amount of -1..1 as the way from the middle, and back
  static float out(double a, float half) { return (a < 0 ? -1 : 1) * (kFrom + (float)std::fabs(a) * (half - kFrom)); }
  static double in(float way, float half) { return std::fabs(way) <= kFrom ? 0 : clampd((way < 0 ? way + kFrom : way - kFrom) / (half - kFrom), -1, 1); }
  // the emitter's place as the field shows it (Scale draws the whole flight wider or narrower)
  SkPoint gun() const { return {x(clampd(ex * sc, -1, 1)), y(clampd(ey * sc, -1, 1))}; }
  SkRect name(int i) const {  // where the three words stand: right of the X axis, over the Y axis, in the corner for the distance
    return i == 0 ? SkRect::MakeLTRB(fx1 - 70, cy - 20, fx1 - 6, cy - 6) : i == 1 ? SkRect::MakeLTRB(cx + 3, fy0, cx + 70, fy0 + 14) : SkRect::MakeLTRB(fx1 - 84, fy1 - 13, fx1, fy1);
  }
};
constexpr const char* kVecTo[3] = {"tx", "ty", "td"};

void vecDots(SkCanvas* c, const VecBox& E, const std::vector<sound::Dot>& dots) {
  c->save();
  c->clipRect(SkRect::MakeLTRB(E.fx0 - 6, E.fy0 - 6, E.fx1 + 6, E.fy1 + 6));
  for (auto& d : dots) {
    const SkColor col = sideCol(d.size);
    const float x = E.x(d.x), y = E.y(d.y), r = 2 + 5 * std::min(1.f, d.a);
    c->drawLine(E.cx, E.cy, x, y, stroke(withAlpha(col, .13f), 1));
    float px = x, py = y;
    for (size_t q = 0; q < d.trail.size(); ++q) {
      const float nx = E.x(d.trail[q].first), ny = E.y(d.trail[q].second);
      if (std::fabs(nx - px) + std::fabs(ny - py) > (E.fx1 - E.fx0) * .3f) break;
      c->drawLine(px, py, nx, ny, stroke(withAlpha(col, .4f * (1 - (float)(q + 1) / 14)), r * (1 - (float)(q + 1) / 16)));
      px = nx; py = ny;
    }
    c->drawCircle(x, y, r, fill(withAlpha(col, .85f)));
    c->drawCircle(x, y, r * .4f, fill(white(.7f)));
  }
  c->restore();
  // the same echoes over the time: the first ones and what Feedback brings back
  const float H = E.wy1 - E.wy0;
  for (int n = 3; n >= 1; --n) {
    const double g = std::pow(E.fb, n - 1);
    if (g < .02) continue;
    for (auto& d : dots) {
      if (d.a < .01f || d.start * n > VecBox::kMax) continue;
      const float x = E.at(d.start * n);
      c->drawRect(SkRect::MakeLTRB(x - 1, E.wy1 - H * std::min(1.f, d.a) * (float)g, x + 1, E.wy1), fill(withAlpha(sideCol(d.size), n == 1 ? .9f : n == 2 ? .4f : .22f)));
    }
  }
}

void vecPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const VecBox E(a.d, a.s, z);
  V v{a.d, a.s};
  fieldPaint(c, z, E, v, a.col, SK_ColorTRANSPARENT);
  // ---- what the place of a dot does
  auto way = [&](float dx, float dy, const SkPaint& p) {  // an arrow from the middle
    const float n = std::hypot(dx, dy), ux = dx / n, uy = dy / n, X = E.cx + dx, Y = E.cy + dy;
    c->drawLine(E.cx, E.cy, X, Y, p);
    c->drawLine(X, Y, X - ux * 5 + uy * 3, Y - uy * 5 - ux * 3, p);
    c->drawLine(X, Y, X - ux * 5 - uy * 3, Y - uy * 5 + ux * 3, p);
  };
  const SkPaint line = stroke(withAlpha(kSoft, .55f), 1.2f);
  if (E.tx != "off" && E.ax != 0) way(VecBox::out(E.ax, E.hx), 0, line);
  if (E.ty != "off" && E.ay != 0) way(0, -VecBox::out(E.ay, E.hy), line);
  if (E.td != "off" && E.ad != 0) {
    const float k = std::fabs(VecBox::out(E.ad, E.hy)) / E.hy;
    c->drawOval(SkRect::MakeLTRB(E.cx - E.hx * k, E.cy - E.hy * k, E.cx + E.hx * k, E.cy + E.hy * k), stroke(withAlpha(kSoft, .4f), 1.2f, E.ad < 0, 3, 3));
  }
  auto word = [&](int i, const char* from, const std::string& to, int align) {
    const SkRect r = E.name(i);
    text(c, a, std::string(from) + ": " + vecSays(to), align == 2 ? r.right() - 2 : r.left() + 2, r.bottom() - 4, to == "off" ? white(.35f) : withAlpha(kSoft, .95f), 9, align);
  };
  word(0, "right", E.tx, 2);
  word(1, "up", E.ty, 0);
  word(2, "distance", E.td, 2);
  // ---- the emitter
  if (E.emits) {
    const SkPoint g = E.gun();
    const float r = 34, from = (float)(-(E.ea + E.ew / 2) * 180 / 3.14159265358979), wide = (float)(E.ew * 180 / 3.14159265358979);
    if (wide > 1) c->drawArc(SkRect::MakeLTRB(g.x() - r, g.y() - r, g.x() + r, g.y() + r), from, wide, true, fill(withAlpha(kAmber, .16f)));
    c->drawLine(g.x(), g.y(), g.x() + r * (float)std::cos(E.ea), g.y() - r * (float)std::sin(E.ea), stroke(withAlpha(kAmber, .8f), 1.2f));
  }
  // ---- the time
  c->drawRect(SkRect::MakeLTRB(E.fx0, E.wy0, E.fx1, E.wy1), fill(white(.035f)));
  float room = 0;  // a time is written where the one before it ended
  for (double t : {.1, .25, .5, 1., 2.}) {
    vline(c, E.at(t), E.wy0, E.wy1, stroke(white(.06f), 1));
    if (E.at(t) >= room) room = E.at(t) + 9 + text(c, a, t < 1 ? fmt("%.0f ms", t * 1000) : fmt("%.0f s", t), E.at(t) + 3, E.wy0 + 8, white(.28f), 8);
  }
  if (!a.under) vecDots(c, E, memo<std::vector<sound::Dot>>(keyOf(a.s, fmt("|%g", picTempo())), [&] { return sound::echoes(a.s.v, a.s.s, picTempo()); }));
}

// while the song plays: the same flight, on the song's beats
void vecMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  struct Kept { std::string key; std::shared_ptr<sound::Swarm> run; };
  auto k = std::static_pointer_cast<Kept>(a.heard->kept);
  const std::string key = keyOf(a.s, fmt("|%g", picTempo()));
  const VecBox E(a.d, a.s, z);
  if (!k) {
    a.heard->kept = k = std::make_shared<Kept>();
    k->run = sound::echoSwarm(a.s.v, a.s.s, picTempo());
    if (!E.emits) k->run->step(.95);  // it goes on from what the still picture shows
  } else if (k->key != key) k->run->set(a.s.v, a.s.s);
  k->key = key;
  k->run->beat = a.heard->rep(0, -1);
  k->run->step(0);
  vecDots(c, E, k->run->dots);
}

void vecHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const VecBox E(d, s, z);
  V v{d, s};
  rangeHandles(v, E, d.color, o);
  auto much = [&](const char* k, double amount, const std::string& to, const char* from, float x, float y, auto way) {
    if (to == "off") return;
    PicHandle h = handle(k, x, y, kSoft, std::string(from) + " moves the " + vecSays(to) + fmt(" %+.0f %%", amount * 100), {k},
                         [way, key = std::string(k)](DeviceState& s, SkPoint p, SkPoint) { s.v[key] = std::round(way(p) * 100); });
    h.reach = 9;
    o.push_back(h);
  };
  much("ax", E.ax, E.tx, "Right", E.cx + VecBox::out(E.ax, E.hx), E.cy, [E](SkPoint p) { return VecBox::in(p.x() - E.cx, E.hx); });
  much("ay", E.ay, E.ty, "Up", E.cx, E.cy - VecBox::out(E.ay, E.hy), [E](SkPoint p) { return VecBox::in(E.cy - p.y(), E.hy); });
  const float q = std::sqrt(.5f), w = VecBox::out(E.ad, E.hy) / E.hy * q;  // on its ring, half way between the two
  much("ad", E.ad, E.td, "Distance", E.cx + w * E.hx, E.cy - w * E.hy,
       [E, q](SkPoint p) { return VecBox::in(((p.x() - E.cx) / E.hx + (E.cy - p.y()) / E.hy) / 2 / q * E.hy, E.hy); });
  if (E.emits) {
    const SkPoint g = E.gun();
    const double sc = std::max(.05, E.sc);
    o.push_back(handle("gun", g.x(), g.y(), kAmber, "Emitter", {"ex", "ey"}, [E, sc](DeviceState& s, SkPoint p, SkPoint) {
      auto r = [](double q) { return std::round(clampd(q, -1, 1) * 100) / 100; };
      s.v["ex"] = r((p.x() - E.cx) / E.hx / sc);
      s.v["ey"] = r((E.cy - p.y()) / E.hy / sc);
    }));
    auto turn = [g](SkPoint p) { return std::atan2(g.y() - p.y(), p.x() - g.x()) * 180 / 3.14159265358979; };
    PicHandle aim = handle("aim", g.x() + 34 * (float)std::cos(E.ea), g.y() - 34 * (float)std::sin(E.ea), SK_ColorWHITE, fmt("Angle %.0f\xC2\xB0", v("ea", 90)), {"ea"},
                           [turn](DeviceState& s, SkPoint p, SkPoint) { s.v["ea"] = std::round(turn(p)); });
    aim.reach = 9;
    o.push_back(aim);
    const double edge = E.ea + E.ew / 2;
    PicHandle wide = handle("wide", g.x() + 20 * (float)std::cos(edge), g.y() - 20 * (float)std::sin(edge), kAmber, fmt("Spread %.0f\xC2\xB0", v("ew", 60)), {"ew"},
                            [turn, at = v("ea", 90)](DeviceState& s, SkPoint p, SkPoint) { s.v["ew"] = std::round(2 * std::fabs(std::remainder(turn(p) - at, 360.))); });
    wide.look = PicHandle::Ring;
    wide.reach = 8;
    o.push_back(wide);
  }
  const bool free = noteBeats(E.sync) <= 0;
  PicHandle t = handle("time", E.at(E.time), E.wy0, d.color, "Time " + (free ? msText(E.time) : E.sync), {"time", "c:sync"}, [E, free, def = &d](DeviceState& s, SkPoint p, SkPoint) {
    const double sec = E.sec(p.x());
    if (free) { s.v["time"] = clampd(std::round(sec * 1000), 1, 2000); return; }
    double off = 1e9;
    if (const ChoiceDef* q = def->choice("sync"))
      for (auto& n : q->opts)
        if (const double b = noteBeats(n.first) * beatSecs(); b > 0 && std::fabs(std::sqrt(b) - std::sqrt(sec)) < off) { off = std::fabs(std::sqrt(b) - std::sqrt(sec)); s.s["sync"] = n.first; }
  });
  t.look = PicHandle::Line;
  t.y1 = E.wy1;
  o.push_back(t);
  PicHandle f = handle("fb", E.at(std::min(VecBox::kMax, 2 * E.time)), E.wy1 - (E.wy1 - E.wy0) * (float)E.fb, d.color, "Feedback " + pct(E.fb * 100), {"fb"},
                       [E](DeviceState& s, SkPoint p, SkPoint) { s.v["fb"] = std::round(clampd((E.wy1 - p.y()) / (E.wy1 - E.wy0), 0, 1) * 100); });
  f.reach = 9;
  o.push_back(f);
}

// a click on one of the three words opens the list of what it can move
bool vecTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const VecBox E(d, s, z);
  for (int i = 0; i < 3; ++i)
    if (E.name(i).contains(p.x(), p.y())) { keys.push_back(std::string("menu:") + kVecTo[i]); return true; }
  return false;
}
// a double-click in the field: the emitter goes on there, a double-click on it takes it away
bool vecTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const VecBox E(d, s, z);
  if (p.x() < E.fx0 || p.x() > E.fx1 || p.y() < E.fy0 || p.y() > E.fy1) return false;
  for (int i = 0; i < 3; ++i) if (E.name(i).contains(p.x(), p.y())) return false;
  keys.push_back("c:em");
  if (E.emits && SkPoint::Distance(p, E.gun()) < 12) { s.s["em"] = "0"; return true; }
  const double sc = std::max(.05, E.sc);
  s.s["em"] = "1";
  s.v["ex"] = std::round(clampd((p.x() - E.cx) / E.hx / sc, -1, 1) * 100) / 100;
  s.v["ey"] = std::round(clampd((E.cy - p.y()) / E.hy / sc, -1, 1) * 100) / 100;
  keys.push_back("ex");
  keys.push_back("ey");
  return true;
}

// ================================================================================================= Voice
// Above: a voice that sings two notes a little off (thin) and what comes out of the device: the lead, bold, pulled to the
// notes of the scale, and every voice of the choir and the doubler at its own note, as late as it comes. Below on the left
// the throat: how loud a vowel is over its frequencies, before (thin) and as the Formant moves it. On the right the stage:
// each voice from left to right, the later ones further back (dev_voice.h, Voice::configure, chr and mark).
struct VoxOne { double late = 0, pan = 0, fm = 0, step = 0, loud = 1; bool doubler = false; };  // ms, -1..1, semitones, semitones over the lead, against the lead alone

struct VoiceBox {
  static constexpr int kN = 120;
  static constexpr double kLen = .6, kTurn = .25;  // seconds shown, and when the second note starts
  static constexpr double kLate = 80;              // ms: as late as a voice can come
  float L = 10, R, T = 26, B = 116, bT = 142, bB, fR, sL;
  double corr, speed, pitch, fm, nv, spr, wd, dbl, charPitch = 0, charFm = 0, bot, top;
  std::string ch;
  ScaleNotes notes;
  double sung_[kN + 1], lead[kN + 1];
  std::vector<VoxOne> all;  // the lead first
  VoiceBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    R = z.width() - 10; bB = z.height() - 10; fR = L + (R - L) * .5f - 6; sL = fR + 12;
    corr = clampd(v("corr", 0), 0, 100) / 100; speed = std::max(0., v("spd", 40)); pitch = v("pitch", 0); fm = v("fm", 0);
    nv = clampd(std::round(v("nv", 1)), 1, 8); spr = clampd(v("spr", 0), 0, kLate); wd = clampd(v("wd", 80), 0, 100) / 100; dbl = clampd(v("dbl", 0), 0, 100) / 100;
    ch = v.text("ch", "none");
    const int key = std::atoi(v.text("key", "0").c_str());
    notes = ScaleNotes(key, v.text("scaleN", "chrom"));
    // the character: whole octaves and a throat, from a low (0) or a high voice (1). Not said which: from the other kind
    const std::string you = v.text("rg", "n");
    const int to = ch == "man" ? 0 : ch == "woman" ? 1 : ch == "child" ? 2 : -1, from = you == "l" ? 0 : you == "h" ? 1 : to == 0 ? 1 : 0;
    static const double kHz[3] = {120, 210, 270}, kThroat[3] = {0, 2.7, 5.5};
    if (to >= 0) {
      const double ideal = 12 * std::log2(kHz[to] / kHz[from]);
      charPitch = std::fabs(ideal) < 6 ? 0 : 12 * std::round(ideal / 12);
      charFm = kThroat[to] - kThroat[from];
    } else if (ch == "deep") charFm = -3;
    else if (ch == "bright") charFm = 2.5;
    else if (ch == "giant") { charPitch = -12; charFm = -5; }
    else if (ch == "small") { charPitch = 12; charFm = 6; }
    // the lead, in the small steps the engine takes
    const double tune = v("tune", 0) / 100, dt = kLen / kN * 1000;
    double shift = 0;
    for (int i = 0; i <= kN; ++i) {
      const double t = kLen * i / kN, u = clampd((t - kTurn) / .03, 0, 1), g = u * u * (3 - 2 * u);
      const double m = sung_[i] = 60.36 + 2.02 * g + .09 * std::sin(t * 38);
      if (ch == "robot") shift = key + 12 * std::round((61 - key) / 12.) - m;
      else {
        const double want = (notes.nearest(m) + tune - m) * corr;
        shift = !i || speed <= .5 ? want : shift + (want - shift) * (1 - std::exp(-dt / speed));
      }
      lead[i] = m + shift + pitch + charPitch;
    }
    // the choir and the doubler
    const std::string harm = v.text("harm", "uni");
    ScaleNotes steps = notes;
    if (steps.mask == 0xfff) steps.mask = 0xab5;  // on the chromatic scale the choir counts in major
    auto up = [&](int n) {  // n notes of the scale from the note it is tuned to
      int k = (int)notes.nearest(62), c = 0;
      const int from = k;
      for (int g = 0; c < std::abs(n) && g < 48; ++g) { k += n > 0 ? 1 : -1; if (steps.in(k)) ++c; }
      return (double)(k - from);
    };
    static const std::map<std::string, std::vector<std::pair<int, int>>> kHarm = {{"uni", {{0, 0}}}, {"oct", {{0, 0}, {0, 12}, {0, -12}}}, {"low", {{0, 0}, {0, -12}}},
        {"third", {{0, 0}, {2, 0}}}, {"fifth", {{0, 0}, {4, 0}}}, {"triad", {{0, 0}, {2, 0}, {4, 0}}}, {"six", {{0, 0}, {-2, 0}}}};
    const auto it = kHarm.find(harm);
    const auto& H = it == kHarm.end() ? kHarm.at("uni") : it->second;
    const double det = v("det", 0) / 100, fsp = v("fsp", 0);
    auto frac = [](double x) { return x - std::floor(x); };
    for (int k = 0; k < (int)nv; ++k) {
      const double u = nv > 1 ? k / (nv - 1) * 2 - 1 : 0;
      const auto [st, oct] = H[(size_t)k % H.size()];
      all.push_back({k ? spr * (frac(k * .618034) * .85 + .15) : 0, clampd(u * wd, -1, 1), k ? fsp * (frac(k * .381966) * 2 - 1) : 0, up(st) + oct + det * u, 1 / std::sqrt(nv)});
    }
    if (dbl > 0) {
      const double w = .8 * std::max(.3, wd);
      all.push_back({11, -w, 0, -.07, dbl * .8, true});
      all.push_back({19, w, 0, .08, dbl * .8, true});
    }
    bot = 59.4; top = 63.4;
    for (auto& q : all)
      for (int i : {0, kN / 3, kN}) { bot = std::min(bot, lead[i] + q.step - 1); top = std::max(top, lead[i] + q.step + 1); }
  }
  float x(double t) const { return L + 18 + (R - L - 18) * (float)(clampd(t, 0, kLen) / kLen); }  // the note names stand left of it
  double secs(float px) const { return clampd((px - L - 18) / (R - L - 18), 0, 1) * kLen; }
  float y(double st) const { return B - (B - T) * (float)((st - bot) / (top - bot)); }
  double perPoint() const { return (top - bot) / (B - T); }
  static int at(double t) { return (int)std::lround(clampd(t, 0, kLen) / kLen * kN); }
  // the throat
  double moved() const { return fm + charFm; }
  float fx(double hz) const { return L + (fR - L) * (float)(std::log(clampd(hz, 150, 9000) / 150) / std::log(60.)); }
  double hz(float px) const { return 150 * std::pow(60., clampd((px - L) / (fR - L), 0, 1)); }
  float fy(double lv) const { return bB - (bB - bT) * .92f * (float)lv; }
  // the stage: the front is at the foot
  float sx(double pan) const { return (sL + R) / 2 + (R - sL - 22) / 2 * (float)pan; }
  float sy(double late) const { return bB - 9 - (bB - bT - 18) * (float)(late / kLate); }
  SkRect word(int i) const { return i ? SkRect::MakeLTRB(L + 92, 1, L + 190, 18) : SkRect::MakeLTRB(L, 1, L + 90, 18); }
  SkRect count() const { return SkRect::MakeLTRB(R - 70, bT - 15, R, bT - 1); }
};
std::string voxSays(const DeviceDef& d, const DeviceState& s, const char* k) {  // what the choice says now
  if (const ChoiceDef* c = d.choice(k)) {
    const auto it = s.s.find(k);
    for (auto& [v, l] : c->opts) if (it != s.s.end() && it->second == v) return l;
    if (!c->opts.empty()) return c->opts[0].second;
  }
  return "";
}

void voxPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const VoiceBox M(a.d, a.s, z);
  text(c, a, voxSays(a.d, a.s, "ch"), M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, voxSays(a.d, a.s, "key") + " " + voxSays(a.d, a.s, "scaleN"), M.word(1).left(), 13, withAlpha(kSoft, .95f), 9.5f);
  // ---- the notes
  const bool close = M.top - M.bot < 16;
  for (int n = (int)std::ceil(M.bot); n <= (int)std::floor(M.top); ++n) {
    const bool on = close ? M.notes.in(n) : n % 12 == 0;
    if (!on && !close) continue;
    hline(c, M.y(n), M.L + (on ? 16 : 0), M.R, stroke(white(on ? .15f : .035f), 1));
    if (on && (M.top - M.bot < 11 || (n - M.notes.key) % 12 == 0 || !close)) text(c, a, close ? pitchClass(n) : noteName(n), M.L, M.y(n) + 3, white(.34f), 8);
  }
  auto line = [&](const double* st, double add, double late, const SkPaint& p) {
    SkPathBuilder b;
    bool open = false;
    for (int i = 0; i <= VoiceBox::kN; ++i) {
      const double t = VoiceBox::kLen * i / VoiceBox::kN + late / 1000;
      if (t > VoiceBox::kLen) break;
      if (open) b.lineTo(M.x(t), M.y(st[i] + add)); else b.moveTo(M.x(t), M.y(st[i] + add));
      open = true;
    }
    c->drawPath(b.detach(), p);
  };
  for (size_t k = M.all.size(); k-- > 1;) line(M.lead, M.all[k].step, M.all[k].late, stroke(withAlpha(sideCol((float)M.all[k].pan), M.all[k].doubler ? .3f + .3f * (float)M.dbl : .65f), 1.2f));
  line(M.sung_, 0, 0, stroke(white(.36f), 1));
  line(M.lead, M.all[0].step, 0, stroke(a.col, 2.2f));
  // ---- the throat
  auto card = [&](const SkRect& r) { c->drawRRect(cornered(r, 4), fill(white(.035f))); };
  card(SkRect::MakeLTRB(M.L, M.bT, M.fR, M.bB));
  float w = text(c, a, "Throat", M.L, M.bT - 5, kTone, 9.5f, 0, true);
  text(c, a, M.moved() == 0 ? "as it is" : M.moved() < 0 ? fmt("larger by %.3g st", -M.moved()) : fmt("smaller by %.3g st", M.moved()), M.L + w + 6, M.bT - 5, white(.5f), 9);
  auto shape = [&](double st, bool full, const SkPaint& p) {
    SkPathBuilder b;
    for (int i = 0; i <= 70; ++i) {
      const float X = M.L + (M.fR - M.L) * i / 70, Y = M.fy(throat(M.hz(X) * std::pow(2., -st / 12)));
      if (i) b.lineTo(X, Y); else b.moveTo(X, Y);
    }
    if (full) area(c, b, M.L, M.fR, M.bB, down(M.bT, M.bB, withAlpha(kTone, .26f), withAlpha(kTone, .03f)), p);
    else c->drawPath(b.detach(), p);
  };
  for (auto& q : M.all) if (q.fm != 0) shape(M.moved() + q.fm, false, stroke(withAlpha(kTone, .3f), 1));
  shape(M.moved(), true, stroke(kTone, 1.6f));
  if (M.moved() != 0) shape(0, false, stroke(white(.34f), 1));
  // ---- the stage
  card(SkRect::MakeLTRB(M.sL, M.bT, M.R, M.bB));
  w = text(c, a, "Stage", M.sL, M.bT - 5, a.col, 9.5f, 0, true);
  text(c, a, M.nv > 1 ? fmt("%.0f voices", M.nv) : M.dbl > 0 ? "doubled" : "one voice", M.R - 2, M.bT - 5, white(.6f), 9, 2);
  hline(c, M.sy(0), M.sL + 5, M.R - 5, stroke(white(.1f), 1));
  vline(c, M.sx(0), M.bT + 3, M.bB - 3, stroke(white(.05f), 1));
  for (size_t k = M.all.size(); k-- > 0;) {
    const VoxOne& q = M.all[k];
    const float X = M.sx(q.pan), Y = M.sy(q.late), r = 2.5f + 4 * (float)std::min(1., q.loud);
    if (q.doubler) c->drawCircle(X, Y, r, stroke(withAlpha(sideCol((float)q.pan), .9f), 1.4f));
    else c->drawCircle(X, Y, r, fill(withAlpha(k ? sideCol((float)q.pan) : a.col, .9f)));
  }
}

void voxHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const VoiceBox M(d, s, z);
  V v{d, s};
  auto ring = [&](PicHandle h, float reach = 8) { h.look = PicHandle::Ring; h.reach = reach; o.push_back(std::move(h)); };
  // ---- the tuning
  o.push_back(handle("pitch", M.x(.03), M.y(M.lead[VoiceBox::at(.03)] + M.all[0].step), d.color, fmt("Pitch %+.3g st", M.pitch), {"pitch"},
                     [M](DeviceState& s, SkPoint, SkPoint m) { s.v["pitch"] = clampd(std::round(M.pitch - m.y() * M.perPoint()), -24, 24); }));
  if (M.ch != "robot") {
    const double te = VoiceBox::kLen * .95;
    const int i = VoiceBox::at(te);
    const double sign = M.notes.nearest(M.sung_[i]) < M.sung_[i] ? 1 : -1;  // towards the note is more
    ring(handle("corr", M.x(te), M.y(M.lead[i] + M.all[0].step), kSoft, "Correct " + pct(M.corr * 100), {"corr"},
                [M, sign](DeviceState& s, SkPoint, SkPoint m) { s.v["corr"] = clampd(std::round(M.corr * 100 + sign * m.y() * 2.5), 0, 100); }), 9);
    if (M.corr > 0) {
      const double ts = VoiceBox::kTurn + .03 + M.speed / 1000;
      o.push_back(handle("spd", M.x(ts), M.y(M.lead[VoiceBox::at(ts)] + M.all[0].step), kSoft, M.speed < 1 ? "Speed hard" : "Speed " + msText(M.speed / 1000), {"spd"},
                         [M](DeviceState& s, SkPoint p, SkPoint) { s.v["spd"] = clampd(std::round((M.secs(p.x()) - VoiceBox::kTurn - .03) * 1000), 0, 400); }));
    }
  }
  // ---- the throat
  const double peak = 620 * std::pow(2., M.moved() / 12);
  o.push_back(handle("fm", M.fx(peak), M.fy(throat(620)), kTone, fmt("Formant %+.3g st", M.fm), {"fm"}, [M](DeviceState& s, SkPoint p, SkPoint) {
    s.v["fm"] = clampd(std::round((12 * std::log2(M.hz(p.x()) / 620) - M.charFm) * 2) / 2, -12, 12);
  }));
  if (M.nv > 1)
    ring(handle("fsp", M.fx(peak * std::pow(2., .6 + v("fsp", 0) / 12)), M.fy(.42), kTone, fmt("Formant spread %.1f st", v("fsp", 0)), {"fsp"},
                [was = v("fsp", 0)](DeviceState& s, SkPoint, SkPoint m) { s.v["fsp"] = clampd(std::round((was + m.x() * .08) * 10) / 10, 0, 4); }));
  // ---- the stage
  PicHandle n = handle("nv", M.count().centerX(), M.count().centerY(), white(.8f), fmt("Voices %.0f", M.nv), {"nv"},
                       [M](DeviceState& s, SkPoint, SkPoint m) { s.v["nv"] = clampd(M.nv + std::round((m.x() - m.y()) / 10), 1, 8); });
  n.look = PicHandle::Box;
  n.box = M.count();
  o.push_back(n);
  if (M.nv > 1) {  // the last voice stands furthest to the right: how wide they are, and how far back it comes
    const VoxOne& q = M.all[(size_t)M.nv - 1];
    const double part = M.spr > 0 ? q.late / M.spr : .5;
    o.push_back(handle("wd", M.sx(M.wd), M.sy(q.late), sideCol((float)M.wd), "Width " + pct(M.wd * 100) + ", late by up to " + msText(M.spr / 1000), {"wd", "spr"},
                       [M, part, y = M.sy(q.late)](DeviceState& s, SkPoint p, SkPoint m) {
                         s.v["wd"] = std::round(clampd((p.x() - M.sx(0)) / (M.sx(1) - M.sx(0)), 0, 1) * 100);
                         const double late = (M.sy(0) - (y + m.y())) / (M.sy(0) - M.sy(VoiceBox::kLate)) * VoiceBox::kLate;
                         if (std::fabs(m.y()) > 2) s.v["spr"] = std::round(clampd(late / part, 0, VoiceBox::kLate));
                       }));
  }
  ring(handle("dbl", M.sx(-.8 * std::max(.3, M.wd)), M.sy(11), kBand[2], "Doubler " + pct(M.dbl * 100), {"dbl"},
              [M](DeviceState& s, SkPoint, SkPoint m) { s.v["dbl"] = clampd(std::round(M.dbl * 100 - m.y() * 2), 0, 100); }));
}
// the words at the top open their lists
bool voxTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const VoiceBox M(d, s, z);
  for (int i = 0; i < 2; ++i)
    if (M.word(i).contains(p.x(), p.y())) { keys.push_back(i ? "menu:scaleN" : "menu:ch"); return true; }
  for (int n = (int)std::ceil(M.bot); n <= (int)std::floor(M.top); ++n)  // a note's name becomes the key
    if (p.x() < M.L + 15 && std::fabs(p.y() - M.y(n)) < std::min(5., .5 / M.perPoint())) { s.s["key"] = std::to_string(((n % 12) + 12) % 12); keys.push_back("c:key"); return true; }
  return false;
}
}  // namespace

void lastFxPics(std::map<std::string, InstPic>& o) {
  InstPic tape{300, tapePaint, tapeHandles};
  tape.jump = InstPic::Near;
  tape.twice = tapeTwice;
  tape.told = addsTold;
  tape.move = tapeMove;
  tape.waits = tapeWaits;
  o["etape"] = tape;
  InstPic vec{300, vecPaint, vecHandles};
  vec.move = vecMove;
  vec.song = true;
  vec.tap = vecTap;
  vec.twice = vecTwice;
  o["vdelay"] = vec;
  InstPic vox{300, voxPaint, voxHandles};
  vox.tap = voxTap;
  o["voice"] = vox;
}

}  // namespace fn::dev
