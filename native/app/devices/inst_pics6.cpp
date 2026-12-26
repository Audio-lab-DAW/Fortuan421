// Fortuan Native: Ballistic's picture (the instrument of type "venom"; see inst_pics.h). It follows the tab of the
// parameters beside it and shows that part of the sound as something fired: the two wavetables beside each other as stacks of flight paths
// that are turned by hand (wave_stack.h), or one of them large with the wave that really sounds in a sight, the envelopes as trajectories (launch, apex, cruise, impact), the filter as the target
// the sound passes through, the echo as ricochets, the reverb as the dust that settles. Everything drawn is worked out from
// the same numbers the engine uses; while notes play, tracer rounds fly along the paths.
#include <cstdlib>
#include <cstring>
#include <set>

#include "../../dsp/cast_place.h"
#include "../../engine/core/lfo_shop.h"
#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"
#include "devices/wave_stack.h"
#include "value.h"

namespace fn::dev {
using namespace pic;
using fm::Value;

namespace {
constexpr SkColor kAmber = 0xffffb648, kHotA = 0xffff7a2e, kSteel = 0xff6fc3ff, kRed = 0xffff5d52, kGreen = 0xff7fe08a, kGrey = 0xffaab2c2;
constexpr SkColor kWell = 0xff0c0d12;  // colour: where a slider or a curve lies, always through wellGround(), which the theme answers
constexpr double kPi = 3.14159265358979323846;
enum Tab { kA, kB, kMix, kFilter, kEnv, kLfo, kPlan, kMatrix, kFx };

std::map<std::string, int>& tabs() {
  static std::map<std::string, int> m;
  return m;
}

const char* const kTables[24] = {"Basic Shapes", "Analog PWM", "Dubstep Growl", "Reese Comb", "Hoover Sync", "FM Digital", "Wavefold", "Metal Bell",
                                 "Vowels AEIOU", "Saw Stack", "Grit Noise", "Screech", "Bite", "Talk Box", "Sub Bass", "Square Pulse",
                                 "Organ Bars", "Hollow Reed", "Spectral Sweep", "Phase Bend", "Octave Stack", "Harmonic Drive", "Pulse Train", "Dispersion"};
const char* const kFilters[11] = {"Ladder 24", "Low-pass 12", "High-pass 12", "Band-pass", "Notch", "Comb", "Formant", "Low-pass 24", "High-pass 24", "Phaser", "Crusher"};
const char* const kWarps[10] = {"Warp off", "FM from B", "Sync", "Bend +", "Bend \xE2\x88\x92", "PWM", "Asym", "Flip", "Mirror", "Quantize"};
const char* const kShapes[13] = {"Sine", "Triangle", "Saw up", "Saw down", "Square", "S&H", "Pluck", "Abs", "Ramp", "Wander", "Alternate", "Euclid", "Pulses"};
const char* const kDivs[12] = {"1 bar", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4 dot", "1/8 dot", "1/16 dot", "1/4 trip", "1/8 trip", "1/16 trip"};
const char* const kDists[7] = {"Off", "Soft", "Hard clip", "Fold", "Crush", "Rectify", "Sine"};
const char* const kSubs[4] = {"Sine", "Triangle", "Saw", "Square"};
const char* const kNoises[3] = {"White", "Pink", "Dark"};
const double kSyn[12] = {.25, .5, 1, 2, 4, 8, .667, 1.333, 2.667, 1.5, 3, 6};  // cycles a beat, as the engine's
const char* const kDown = " \xE2\x96\xBE";

// a setting that is a number in the song, whether the panel keeps it as a dial or as a list
double num(const V& v, const std::string& k, double d) {
  auto it = v.s.s.find(k);
  if (it != v.s.s.end() && !it->second.empty()) return it->second == "true" ? 1 : std::atof(it->second.c_str());
  return v(k.c_str(), d);
}
int pick(const V& v, const std::string& k, int d, int lo, int hi) { return std::clamp((int)std::lround(num(v, k, d)), lo, hi); }
bool flag(const V& v, const std::string& k, bool d) { return num(v, k, d ? 1 : 0) >= .5; }
const char* tableName(long long n) { return n >= 16 ? "Your own table" : kTables[n < 0 ? std::min<long long>(23, 15 - n) : n]; }

// how far the matrix moves a target, all its links together (0..1 and more)
double depth(const DeviceState& s, int target) {
  double sum = 0;
  for (int k = 0; k < 16; ++k) {
    auto get = [&](const char* p) { auto it = s.v.find(p + std::to_string(k)); return it == s.v.end() ? 0. : it->second; };
    if ((int)get("mt") == target && get("ms") >= 1) sum += std::fabs(get("ma"));
  }
  return sum;
}
bool sourceUsed(const DeviceState& s, int source) {
  for (int k = 0; k < 16; ++k) {
    auto get = [&](const char* p) { auto it = s.v.find(p + std::to_string(k)); return it == s.v.end() ? 0. : it->second; };
    if ((int)get("ms") == source && get("mt") >= 1 && get("ma") != 0) return true;
  }
  return false;
}

void glow(SkCanvas* c, const SkPath& p, SkColor col, float w) { glowLine(c, p, col, w, .2f); }
SkPath wavePath(const std::vector<float>& W, float x, float y, float w, float amp, int step = 2) {
  SkPathBuilder p;
  const int n = (int)W.size();
  for (int k = 0; k <= n; k += step) {
    const float X = x + w * k / n, Y = y - W[k % n] * amp;
    if (k) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  return p.detach();
}
// the ground with range marks: every picture stands on it
void ground(SkCanvas* c, float x0, float x1, float y, int marks = 8) {
  hline(c, y, x0, x1, stroke(white(.16f), 1));
  for (int i = 0; i <= marks; ++i) {
    const float x = x0 + (x1 - x0) * i / marks;
    vline(c, x, y, y + (i % 2 ? 2.5f : 4.5f), stroke(white(.2f), 1));
  }
}
// a sight: ring, cross with a gap in the middle, four ticks
void sight(SkCanvas* c, float x, float y, float r, SkColor col, float a) {
  c->drawCircle(x, y, r, stroke(withAlpha(col, a), 1.2f));
  for (int i = 0; i < 4; ++i) {
    const float dx = i == 0 ? 1.f : i == 1 ? -1.f : 0.f, dy = i == 2 ? 1.f : i == 3 ? -1.f : 0.f;
    c->drawLine(x + dx * r * .45f, y + dy * r * .45f, x + dx * (r + 4), y + dy * (r + 4), stroke(withAlpha(col, a), 1.2f));
  }
}
// where something lands
void impact(SkCanvas* c, float x, float y, SkColor col, float a, float r = 5) {
  for (int i = 0; i < 5; ++i) {
    const float an = (float)kPi * (1.08f + .21f * i);
    c->drawLine(x + std::cos(an) * 2, y + std::sin(an) * 2, x + std::cos(an) * r, y + std::sin(an) * r, stroke(withAlpha(col, a), 1));
  }
}
// a round in flight: a bright head and a short tracer behind it
void tracer(SkCanvas* c, SkPoint head, SkPoint tail, SkColor col, float a) {
  c->drawLine(tail.x(), tail.y(), head.x(), head.y(), stroke(withAlpha(col, .45f * a), 2));
  spot(c, head.x(), head.y(), 2.2f, SK_ColorWHITE, a);
}
// a hard hit: a ring that runs outwards
void shock(SkCanvas* c, const Heard& h, float x, float y, float size, SkColor col) {
  for (const Heard::Note& n : h.notes) {
    if (n.vel < .82f) continue;
    const double t = h.age(n);
    if (t < 0 || t > .32) continue;
    const float u = (float)(t / .32), a = (1 - u) * (1 - u) * (Heard::calm ? .35f : 1.f);
    c->drawCircle(x, y, 4 + size * u, stroke(withAlpha(col, .7f * a), 1.5f));
    c->drawCircle(x, y, 2 + size * .6f * u, stroke(white(.35f * a), 1));
  }
}

// ------------------------------------------------------------------------------------------------- the oscillators
std::map<std::string, StackView>& views() {  // how each device's stack is looked at (by its id, as its tab)
  static std::map<std::string, StackView> m;
  return m;
}
StackView viewOf(const DeviceState& s) {
  auto it = views().find(s.id);
  return it == views().end() ? StackView{} : it->second;
}
void setView(const std::string& id, const StackView& v) {
  auto& m = views();
  if (m.size() > 400) m.clear();
  m[id] = v;
}

// Two of these stand beside each other (half 0 and 1), or the tab's own fills the picture (half -1) with its sight beside it
struct OscBox {
  int half;
  float x0, x1, head;       // the column's ends, and where the switches end
  SkRect stack;             // the room it is turned in
  SkRect place, level;      // the two sliders under it: where it is read (a sound that is travelled through: from, to), how loud
  SkRect pitchC, levelC;    // a recorded sound's two curves over the first slider (empty: a table, or both beside each other)
  float loopY = 0;          // the bracket of its loop
  float sx = 0, sy = 0, sr = 46;     // the sight with the wave that sounds
  float wy = 0, wx0 = 0, wx1 = 0;    // the warp, under the sight
  static constexpr float kName = 50, kBar = 13;
  explicit OscBox(SkSize z, bool cast = false, int half = -1) : half(half) {
    const float mid = z.width() / 2, H = z.height();
    x0 = half == 1 ? mid + 10 : 10;
    x1 = half < 0 ? z.width() - 196 : half ? z.width() - 10 : mid - 10;
    head = half < 0 ? x1 : z.width() - 32;
    level = SkRect::MakeLTRB(x0 + kName, H - 5 - kBar, x1, H - 5);
    place = level.makeOffset(0, -16);
    pitchC = levelC = SkRect::MakeEmpty();
    float under = place.top() - 3;
    if (cast && half < 0) {
      levelC = SkRect::MakeLTRB(place.left(), place.top() - 21, x1, place.top() - 3);
      pitchC = levelC.makeOffset(0, -21);
      loopY = pitchC.top() - 4;
      under = loopY - 3;
    }
    stack = SkRect::MakeLTRB(x0 + 2, 23, x1 - 4, under - 8);
    if (half >= 0) return;
    sx = z.width() - 96;
    sy = H * .5f + 2;
    wy = H - 9;
    wx0 = sx - sr;
    wx1 = sx + sr;
  }
  float px(double pos) const { return place.left() + (float)pos * place.width(); }
  double at(float x) const { return clampd((x - place.left()) / place.width(), 0, 1); }
  // the switches in the head: 0 "2D", 1 "3D", 3 "A + B", 2 "Level" (a recorded sound only)
  SkRect cell(int i) const {
    if (i < 2) return SkRect::MakeXYWH(head - 44 + i * 22, 3, 22, 14);
    return SkRect::MakeXYWH(head - (i == 2 ? 128 : 86), 3, 36, 14);
  }
};
// the engine's own warp (venom.cpp): where in the cycle the table is read
double warp(int m, double a, double ph, double fm) {
  switch (m) {
    case 1: return ph + fm * a * 3;
    case 2: { const double q = ph * (1 + a * 7); return q - std::floor(q); }
    case 3: return std::pow(ph, 1 + a * 3);
    case 4: return 1 - std::pow(1 - ph, 1 + a * 3);
    case 5: { const double w = .5 - a * .45; return ph < w ? ph * .5 / w : .5 + (ph - w) * .5 / (1 - w); }
    case 6: { const double k = 1 + a * 3; return ph < .5 ? .5 * std::pow(ph * 2, k) : 1 - .5 * std::pow((1 - ph) * 2, 1 / k); }
    case 8: { const double q = ph * (1 + a); return q <= 1 ? q : 2 - q; }
    case 9: { const double n = std::max(2.0, std::round(64 - a * 60)); return std::floor(ph * n) / n; }
    default: return ph;
  }
}
// what an oscillator plays: the cycles of its table, evenly spaced, or those of a recorded sound where they were in it
struct Source {
  StackCycles c;
  const sound::CastShape* cast = nullptr;
  long long table = 0;
  bool through = false;          // it travels through the sound in time; else the Position dial picks the place
  double start = 0, end = 1, loop0 = 0, loop1 = 1;
  int loop = 0;                  // 0 none, 1 forward, 2 back and forth
  double speed = 1, attack = 0;  // attack: the place where the body takes over, 0 = no attack
  double rest = .5;              // the place that is shown while nothing plays
};
float valueAt(const std::vector<std::pair<float, float>>& c, float x) {
  if (c.empty()) return 0;
  if (x <= c.front().first) return c.front().second;
  for (size_t i = 1; i < c.size(); ++i)
    if (x <= c[i].first) {
      const float g = c[i].first - c[i - 1].first;
      return c[i - 1].second + (c[i].second - c[i - 1].second) * (g > 1e-6f ? (x - c[i - 1].first) / g : 1);
    }
  return c.back().second;
}
Source sourceOf(const V& v, int osc) {
  const std::string o = osc ? "b" : "a";
  auto n = [&](const char* k, double d) { return num(v, o + k, d); };
  Source q;
  q.rest = clampd(v((o + "p").c_str(), .5), 0, 1);
  if ((q.cast = sound::ownCast((long long)std::lround(n("cn", 0))))) {
    const sound::CastShape& C = *q.cast;
    q.c.w = &C.w;
    q.c.pos = C.pos;
    const double amount = clampd(n("cl", 1), 0, 1);
    for (float x : C.pos) q.c.height.push_back(std::max(.04f, (float)std::pow(10., valueAt(C.level, x) * amount / 20)));
    q.through = n("cm", 0) < .5;
    q.start = clampd(n("cb", 0), 0, 1);
    q.end = clampd(n("ce", 1), 0, 1);
    q.loop = std::clamp((int)std::lround(n("co", 0)), 0, 2);
    q.loop0 = clampd(n("cj", .45), 0, 1);
    q.loop1 = std::min(1., q.loop0 + clampd(n("cz", .3), 0, 1));
    q.speed = clampd(n("cs", 1), .1, 4);
    if (n("ca", 1) >= .5) q.attack = clampd(C.attack / std::max(.01f, C.len), 0, 1);
    if (q.through) q.rest = std::max(q.start, n("cr", 0) >= .5 ? 0. : q.attack);
    return q;
  }
  q.table = (long long)std::lround(n("w", 0));
  const auto& T = sound::venomTable(q.table);
  q.c.w = &T.w;
  for (size_t i = 0; i < T.w.size(); ++i) q.c.pos.push_back(T.w.size() > 1 ? (float)i / (T.w.size() - 1) : 0.f);
  return q;
}
// the place a note reads now
double placeOf(const Source& q, const V& v, int osc, const Heard& h, const Heard::Note& n) {
  if (!q.cast || !q.through) return q.rest;
  const std::string o = osc ? "b" : "a";
  double t = h.age(n), from = q.start;
  const double len = q.cast->len;
  if (q.attack > 0 && num(v, o + "cr", 0) < .5) {  // the attack first: it reads its own stretch at the key's speed
    const double key = num(v, o + "ck", 1) >= .5 ? std::pow(2., (n.pitch - q.cast->root) / 12.) : 1, first = q.attack * len / key;
    if (t < first) return q.attack * t / first;
    t -= first;
    from = std::max(from, q.attack);
  }
  const double u = al::dsp::castPlace(t, q.speed, len, from, q.end, q.loop, q.loop0, q.loop1 - q.loop0);
  if (num(v, o + "ci", 0) < .5) return u;
  size_t i, j;  // in steps: the cycle before it
  float f;
  q.c.around((float)u, i, j, f);
  return f >= 1 ? q.c.pos[j] : q.c.pos[i];
}
float readCycle(const std::vector<float>& w, double ph) {
  ph -= std::floor(ph);
  const double p = ph * w.size();
  const int i = (int)p % (int)w.size(), j = (i + 1) % (int)w.size();
  const float t = (float)(p - std::floor(p));
  return w[i] * (1 - t) + w[j] * t;
}
// one cycle as it sounds: this oscillator's frame at its position, read through its warp and the FM from the other one
std::vector<float> sounding(const V& v, int osc, const Source& q, double place) {
  const char* o = osc ? "b" : "a";
  auto key = [&](const char* k) { return std::string(o) + k; };
  const std::vector<float> me = q.c.at((float)place);
  const Source o2 = sourceOf(v, 1 - osc);
  const std::vector<float> other = o2.c.at((float)o2.rest);
  const int mode = pick(v, key("wm"), 0, 0, 9);
  const double amt = clampd(v(key("wa").c_str(), 0), 0, 1), fm = clampd(v(osc ? "fmb" : "fma", 0), 0, 1) * 3;
  std::vector<float> out(128);
  for (int k = 0; k < 128; ++k) {
    const double ph = k / 128.;
    const double b = readCycle(other, ph);
    double q = warp(mode, amt, ph, osc ? 0 : b);
    const double flip = (mode == 7 && ph > 1 - amt) ? -1 : 1;
    if (fm > 0) q += b * fm;
    out[k] = (float)(readCycle(me, q) * flip);
  }
  return out;
}
// two or three small blocks: a choice, or a switch of its own
void block(SkCanvas* c, const PicArgs& a, const SkRect& r, const char* name, bool on, SkColor col) {
  c->drawRect(r.makeInset(.5f, .5f), on ? fill(withAlpha(col, .26f)) : fill(white(.04f)));
  c->drawRect(r.makeInset(.5f, .5f), stroke(on ? withAlpha(col, .8f) : white(.16f), 1));
  text(c, a, name, r.centerX(), r.bottom() - 4, on ? SK_ColorWHITE : white(.5f), 8, 1);
}
// a curve of a recorded sound on the ruler's time line
void strip(SkCanvas* c, const PicArgs& a, const OscBox& G, const SkRect& r, const Source& q, bool pitch, SkColor col, double amount) {
  const auto& pts = pitch ? q.cast->pitch : q.cast->level;
  c->drawRect(r, fill(wellGround(kWell)));
  float top = 0;
  for (auto& p : pts) top = std::max(top, std::fabs(p.second));
  top = pitch ? std::max(.25f, top) : std::clamp(top, 30.f, 60.f);
  // pitch: the root in the middle; level: the loudest at the top
  const float y0 = pitch ? r.centerY() : r.top() + 2, k = pitch ? (r.height() / 2 - 2) / top : (r.height() - 4) / top;
  auto y = [&](float v) { return std::clamp(y0 - (float)(v * amount) * k, r.top() + 1, r.bottom() - 1); };
  if (pitch) hline(c, y0, r.left(), r.right(), stroke(white(.1f), 1));
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), G.px(q.attack), r.bottom()), fill(white(.12f)));
  if (q.loop && q.through) c->drawRect(SkRect::MakeLTRB(G.px(q.loop0), r.top(), G.px(q.loop1), r.bottom()), fill(withAlpha(col, .12f)));
  SkPathBuilder p;
  p.moveTo(r.left(), y(pts.empty() ? 0 : pts.front().second));
  for (auto& v : pts) p.lineTo(G.px(v.first), y(v.second));
  p.lineTo(r.right(), y(pts.empty() ? 0 : pts.back().second));
  if (pitch) c->drawPath(p.detach(), stroke(withAlpha(col, .95f), 1.3f));
  else area(c, p, r.left(), r.right(), r.bottom(), fill(withAlpha(col, .16f)), stroke(withAlpha(col, .95f), 1.3f));
  text(c, a, pitch ? "Pitch curve" : "Level curve", G.x0, r.top() + 7.5f, white(.6f), 8);
  text(c, a, pitch ? fmt("\xC2\xB1%.1f st", top) : fmt("%.0f dB", -top), G.x0, r.top() + 16.5f, white(.45f), 7);
}
void flatCycle(SkCanvas* c, const OscBox& G, const CycleWave& w, float height, SkColor col, float width, bool body) {
  const SkRect r = G.stack.makeInset(8, 6);
  const float amp = r.height() / 2 * height;
  const SkPath p = wavePath(w, r.left(), r.centerY(), r.width(), amp, 1);
  if (body) {
    SkPathBuilder under(p);
    under.lineTo(r.right(), r.centerY()).lineTo(r.left(), r.centerY()).close();
    c->drawPath(under.detach(), fill(withAlpha(col, .16f)));
  }
  c->drawPath(p, stroke(col, width));
}
StackCycles shown(const Source& q, const StackView& w) {
  StackCycles c = q.c;
  if (!w.level) c.height.clear();
  return c;
}
void inSight(SkCanvas* c, const OscBox& G, const std::vector<float>& w, float amp, SkColor col, float width) {
  c->save();
  SkPathBuilder ring;
  ring.addCircle(G.sx, G.sy, G.sr - 1);
  c->clipPath(ring.detach(), true);
  c->drawPath(wavePath(w, G.sx - G.sr, G.sy, G.sr * 2, G.sr * amp, 1), stroke(col, width));
  c->restore();
}
// a slider as the app's own (ui::Slider, Named): its name in front, the bar fills in the wavetable's colour, the number inside.
// The grip is the grab point over it (PicHandle::Thumb). marks: how many waves it runs through
void bar(SkCanvas* c, const PicArgs& a, const OscBox& G, const SkRect& r, const char* name, const std::string& number, double from, double to, SkColor col, float dim, int marks = 0, bool range = false) {
  const SkColor well = wellGround(kWell);
  c->drawRect(r, fill(well));
  c->drawRect(r, stroke(white(.12f), 1));
  auto x = [&](double u) { return r.left() + (float)clampd(u, 0, 1) * r.width(); };
  if (to > from) c->drawRect(SkRect::MakeLTRB(x(from), r.top(), x(to), r.bottom()), fill(ui::mix(col, well, .42f * dim)));
  for (int i = 1; i + 1 < marks; ++i) vline(c, x(i / (marks - 1.)), r.bottom() - 4, r.bottom(), stroke(white(.28f), 1));
  if (a.thumb) return;
  text(c, a, name, G.x0, r.bottom() - 3.5f, white(.7f), 9);
  if (!a.text) return;
  fn::TextStyle st;
  st.size = 9;
  st.color = white(.5f + .45f * dim);
  auto p = a.text->layout(number, st, 1000);
  const float w = p->getMaxIntrinsicWidth(), grip = x(to);
  const float right = range ? (x(from) + grip + w) / 2 : grip > r.right() - w - 11 ? grip - 6 : r.right() - 5;  // never under the grip
  if (!range || grip - x(from) > w + 14) p->paint(c, right - w, r.bottom() - 3.5f - p->getAlphabeticBaseline());
}
std::string placeText(const Source& q) {
  if (q.cast) return msText(q.rest * q.cast->len);
  const int F = (int)q.c.size();
  return fmt("wave %d of %d", (int)std::lround(q.rest * (F - 1)) + 1, F);
}
// "Wavetable A" and what it plays, cut with dots where the room ends
void oscName(SkCanvas* c, const PicArgs& a, const Source& q, int osc, float x, float room, SkColor col, float dim) {
  const float w = text(c, a, osc ? "Wavetable B" : "Wavetable A", x, 13, withAlpha(col, .6f + .4f * dim), 10, 0, true) + 8;
  if (!a.text) return;
  fn::TextStyle st;
  st.size = 9.5f;
  st.color = white(.5f + .35f * dim);
  st.maxLines = 1;
  auto p = a.text->layout(q.cast ? q.cast->name + fmt(" \xC2\xB7 %d cycles", (int)q.c.size()) : tableName(q.table), st, std::max(10.f, room - w - 12));
  p->paint(c, x + w, 13 - p->getAlphabeticBaseline());
  text(c, a, kDown + 1, x + w + std::min(p->getMaxIntrinsicWidth(), room - w - 12) + 3, 13, white(.55f), 8);
}
int tabOf(const DeviceState& s, bool thumb);
// what the picture shows: both wavetables (half 0, 1) or the tab's own (half -1)
void eachOsc(const DeviceState& s, const std::function<void(int osc, int half)>& one) {
  if (viewOf(s).both) { one(0, 0); one(1, 1); }
  else one(tabOf(s, false) == kB, -1);
}
bool anyCast(const V& v, bool both, int tab) { return sourceOf(v, both ? 0 : tab == kB).cast || (both && sourceOf(v, 1).cast); }
void oscPaint(SkCanvas* c, SkSize z, const PicArgs& a, int osc, int half) {
  V v{a.d, a.s};
  const char* o = osc ? "b" : "a";
  auto key = [&](const char* k) { return std::string(o) + k; };
  const SkColor col = osc ? kSteel : kAmber;
  const Source q = sourceOf(v, osc);
  const OscBox G(z, q.cast, half);
  const StackView look = a.thumb ? StackView{} : viewOf(a.s);
  const StackCycles S = shown(q, look);
  const double level = clampd(v(key("l").c_str(), osc ? 0 : .8), 0, 1);
  const int F = (int)S.size();
  const bool heard = level > 0 || (osc && (pick(v, "awm", 0, 0, 9) == 1 || v("fma", 0) > 0)) || (!osc && v("fmb", 0) > 0);
  const float dim = heard ? 1 : .45f;
  const double dep = q.through ? 0 : std::min(1., depth(a.s, osc ? 5 : 4));  // how far the matrix carries the position
  if (look.three) {
    const StackRoom R(G.stack, look);
    StackLook k;
    k.colour = col;
    k.dim = dim;
    k.sounding = a.under ? -1 : (float)q.rest;
    if (q.through) { k.from = (float)q.start; k.to = (float)q.end; }
    k.attack = (float)q.attack;
    if (q.through && q.loop) { k.loop0 = (float)q.loop0; k.loop1 = (float)q.loop1; }
    if (dep > 0) { k.reach0 = (float)(q.rest - dep); k.reach1 = (float)(q.rest + dep); }
    drawStack(c, R, S, k);
    if (!a.thumb) {  // the first and the last one, on the side where the rail is
      auto mark = [&](float z, const std::string& t) {
        const auto [in, out] = R.rail(z);
        SkPoint d = out - in;
        d.setLength(9);
        text(c, a, t, out.x() + d.x() * (t.size() > 2 ? 1.7f : 1), out.y() + d.y() + 3, white(.55f), 8, 1);
      };
      mark(0, q.cast ? "0 s" : "1");
      // the last one's only where the back stands clear of the waves before it
      if ((R.rail(1).second.x() - R.at(R.side(), 0, 0).x()) * R.side() > 2) mark(1, q.cast ? fmt("%.2f s", q.cast->len) : fmt("%d", F));
    }
  } else {
    const SkRect r = G.stack.makeInset(8, 6);
    hline(c, r.centerY(), r.left(), r.right(), stroke(white(.14f), 1));
    for (int i = 0; i <= 4; ++i) vline(c, r.left() + r.width() * i / 4, r.top(), r.bottom(), stroke(white(.06f), 1));
    if (!a.under) flatCycle(c, G, S.at((float)q.rest), S.heightAt((float)q.rest), withAlpha(col, dim), 2, true);
  }
  if (!G.pitchC.isEmpty()) {
    strip(c, a, G, G.pitchC, q, true, col, num(v, key("cp"), 1));
    strip(c, a, G, G.levelC, q, false, col, clampd(num(v, key("cl"), 1), 0, 1));
  }
  // the sliders: where it is read, or the stretch a recorded sound plays; how loud it is
  if (q.through) {
    bar(c, a, G, G.place, "From, to", msText(q.start * q.cast->len) + " \xE2\x80\x93 " + msText(q.end * q.cast->len), q.start, q.end, col, dim, 0, true);
    if (q.loop && G.pitchC.isEmpty()) c->drawRect(SkRect::MakeLTRB(G.px(q.loop0), G.place.top() - 3, G.px(q.loop1), G.place.top() - 1), fill(withAlpha(col, .9f * dim)));
    else if (q.loop) {
      hline(c, G.loopY, G.px(q.loop0), G.px(q.loop1), stroke(withAlpha(col, .9f * dim), 1.3f));
      for (double e : {q.loop0, q.loop1}) vline(c, G.px(e), G.loopY, G.levelC.bottom(), stroke(withAlpha(col, .45f * dim), 1));
    }
  } else {
    bar(c, a, G, G.place, "Position", placeText(q), 0, q.rest, col, dim, F <= 32 ? F : 0);
    if (dep > 0) c->drawRect(SkRect::MakeLTRB(G.px(std::max(0., q.rest - dep)), G.place.top(), G.px(std::min(1., q.rest + dep)), G.place.top() + 3), fill(withAlpha(col, .8f)));
  }
  bar(c, a, G, G.level, "Level", level > 0 ? pct(level * 100) : "off", 0, level, col, dim);
  if (half < 0) {  // the sight: the wave that sounds
    c->drawCircle(G.sx, G.sy, G.sr, fill(wellGround(0xff0b0c11)));
    for (float r : {.5f, 1.f}) c->drawCircle(G.sx, G.sy, G.sr * r, stroke(white(r < 1 ? .06f : .22f), 1));
    hline(c, G.sy, G.sx - G.sr - 5, G.sx + G.sr + 5, stroke(white(.1f), 1));
    vline(c, G.sx, G.sy - G.sr - 5, G.sy + G.sr + 5, stroke(white(.1f), 1));
    if (!a.under) inSight(c, G, sounding(v, osc, q, q.rest), .62f, withAlpha(col, dim), 1.8f);
    const int mode = pick(v, key("wm"), 0, 0, 9);
    if (mode) {
      hline(c, G.wy, G.wx0, G.wx1, stroke(white(.16f), 1));
      c->drawRect(SkRect::MakeLTRB(G.wx0, G.wy - 1, G.wx0 + (float)clampd(v(key("wa").c_str(), 0), 0, 1) * (G.wx1 - G.wx0), G.wy + 1), fill(withAlpha(col, .7f)));
    }
    if (!a.thumb) {
      text(c, a, std::string(kWarps[mode]) + kDown, G.sx, 12, mode ? withAlpha(col, .9f) : white(.4f), 8.5f, 1);
      const int uni = (int)std::lround(v(key("un").c_str(), 1));
      if (uni > 1) text(c, a, fmt("\xC3\x97%d", uni), G.sx + G.sr + 8, G.sy + G.sr - 2, white(.45f), 8);
    }
  }
  if (a.thumb) return;
  const bool cast = q.cast || (half == 1 && sourceOf(v, 0).cast);  // the switch "Level" is there
  oscName(c, a, q, osc, G.x0, (half == 0 ? G.x1 : G.cell(cast ? 2 : 3).left() - 6) - G.x0, col, dim);
}
void oscPaints(SkCanvas* c, SkSize z, const PicArgs& a) {
  if (a.thumb) { oscPaint(c, z, a, 0, -1); return; }
  const StackView look = viewOf(a.s);
  const int tab = tabOf(a.s, false);
  const SkColor col = tab == kB ? kSteel : kAmber;
  if (look.both) {  // the one whose controls stand beside the picture is lit, a wall between the two
    const float mid = z.width() / 2;
    c->drawRect(tab == kB ? SkRect::MakeLTRB(mid, 0, z.width(), z.height()) : SkRect::MakeLTRB(0, 0, mid, z.height()), fill(withAlpha(col, .05f)));
    c->drawRect(tab == kB ? SkRect::MakeLTRB(mid, 0, z.width(), 2) : SkRect::MakeLTRB(0, 0, mid, 2), fill(col));
    vline(c, mid, 0, z.height(), stroke(white(.22f), 1));
  }
  eachOsc(a.s, [&](int osc, int half) { oscPaint(c, z, a, osc, half); });
  const OscBox H(z, false, look.both ? 1 : -1);
  block(c, a, H.cell(0), "2D", !look.three, col);
  block(c, a, H.cell(1), "3D", look.three, col);
  if (anyCast(V{a.d, a.s}, look.both, tab)) block(c, a, H.cell(2), "Level", look.level, col);
  block(c, a, H.cell(3), "A + B", look.both, col);
}
// one of the two, under a point
struct Spot {
  int osc = 0;
  Source q;
  OscBox G{SkSize::Make(580, 202)};
};
Spot spotOf(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p) {
  const bool both = viewOf(s).both;
  Spot o;
  o.osc = both ? p.x() >= z.width() / 2 : tabOf(s, false) == kB;
  o.q = sourceOf(V{d, s}, o.osc);
  o.G = OscBox(z, o.q.cast, both ? o.osc : -1);
  return o;
}
PicHandle placeHandle(const Spot& o) {
  const std::string k = o.osc ? "bp" : "ap";
  PicHandle h = handle(k, o.G.px(o.q.rest), o.G.place.centerY(), o.osc ? kSteel : kAmber, placeText(o.q), {k}, [G = o.G, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = G.at(p.x()); });
  h.look = PicHandle::Thumb;
  h.reach = 8;
  return h;
}
PicHandle railHandle(const Spot& o, const StackView& w) {  // the same value, on the rail with the numbers 1 to 16
  const std::string k = o.osc ? "bp" : "ap";
  const StackRoom R(o.G.stack, w);
  const SkPoint at = R.onRail((float)o.q.rest);
  PicHandle h = handle(k + "rail", at.x(), at.y(), o.osc ? kSteel : kAmber, placeText(o.q), {k}, [R, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = R.along(p); });
  h.look = PicHandle::Bright;
  h.reach = 10;
  return h;
}
PicHandle levelHandle(const Spot& o, const V& v) {
  const std::string k = o.osc ? "bl" : "al";
  const SkRect r = o.G.level;
  const double at = clampd(v(k.c_str(), o.osc ? 0 : .8), 0, 1);
  PicHandle h = handle(k, r.left() + (float)at * r.width(), r.centerY(), o.osc ? kSteel : kAmber, "Level " + pct(at * 100), {k},
                       [r, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd((p.x() - r.left()) / r.width(), 0, 1); });
  h.look = PicHandle::Thumb;
  h.reach = 8;
  return h;
}
void oscHandles(const DeviceDef& d, const DeviceState& s, SkSize z, int osc, int half, std::vector<PicHandle>& out) {
  V v{d, s};
  Spot O;
  O.osc = osc;
  O.q = sourceOf(v, osc);
  O.G = OscBox(z, O.q.cast, half);
  const Source& q = O.q;
  const OscBox& G = O.G;
  const std::string o = osc ? "b" : "a";
  const SkColor col = osc ? kSteel : kAmber;
  if (!q.through) {
    out.push_back(placeHandle(O));
    if (const StackView w = viewOf(s); w.three && SkPoint::Distance(StackRoom(G.stack, w).onRail(0), StackRoom(G.stack, w).onRail(1)) >= 30) out.push_back(railHandle(O, w));
  } else {
    const double len = q.cast->len;
    auto place = [&](const char* k, double at, float y, const char* name, std::function<void(DeviceState&, double)> set) {
      out.push_back(handle(o + k, G.px(at), y, col, std::string(name) + " " + msText(at * len), {o + k},
                           [G, set = std::move(set)](DeviceState& s, SkPoint p, SkPoint) { set(s, G.at(p.x())); }));
    };
    // the first and the last place it plays; they stay a little apart
    place("cb", q.start, G.place.centerY(), "Start", [k = o + "cb", e = q.end](DeviceState& s, double x) { s.v[k] = clampd(x, 0, std::max(0., e - .01)); });
    out.back().look = PicHandle::Thumb;
    place("ce", q.end, G.place.centerY(), "End", [k = o + "ce", b = q.start](DeviceState& s, double x) { s.v[k] = clampd(x, std::min(1., b + .01), 1); });
    out.back().look = PicHandle::Thumb;
    if (q.loop && !G.pitchC.isEmpty()) {
      place("cj", q.loop0, G.loopY, "Loop from", [k = o + "cj", n = q.loop1 - q.loop0](DeviceState& s, double x) { s.v[k] = clampd(x, 0, 1 - n); });
      place("cz", q.loop1, G.loopY, "Loop to", [k = o + "cz", b = q.loop0](DeviceState& s, double x) { s.v[k] = clampd(x - b, .01, 1 - b); });
    }
  }
  out.push_back(levelHandle(O, v));
  const int mode = pick(v, o + "wm", 0, 0, 9);
  if (mode && half < 0) {
    const double w = clampd(v((o + "wa").c_str(), 0), 0, 1);
    out.push_back(handle(o + "wa", G.wx0 + (float)w * (G.wx1 - G.wx0), G.wy, col, std::string(kWarps[mode]) + " " + pct(w * 100), {o + "wa"},
                         [G, o](DeviceState& s, SkPoint p, SkPoint) { s.v[o + "wa"] = clampd((p.x() - G.wx0) / (G.wx1 - G.wx0), 0, 1); }));
  }
}
void oscMove(SkCanvas* c, SkSize z, const PicArgs& a, int osc, int half) {
  V v{a.d, a.s};
  const bool silent = half >= 0 && v(osc ? "bl" : "al", osc ? 0 : .8) <= 0;  // beside the other one it stands still
  const SkColor col = osc ? kSteel : kAmber;
  const Source q = sourceOf(v, osc);
  const OscBox G(z, q.cast, half);
  const StackView look = viewOf(a.s);
  const StackCycles S = shown(q, look);
  auto env = [&](const Heard::Note& n) { return a.heard->env(n, v("a1", .003), v("d1", .3), v("s1", .8), v("r1", .15)); };
  if (silent) {
    const float at = (float)q.rest;
    if (look.three) drawStackLine(c, StackRoom(G.stack, look), S, at, 1, withAlpha(col, .45f), 1.8f);
    else flatCycle(c, G, S.at(at), S.heightAt(at), withAlpha(col, .45f), 2, false);
    return;
  }
  const float l = (float)a.heard->env(v("a1", .003), v("d1", .3), v("s1", .8), v("r1", .15));
  const Heard::Note* newest = a.heard->last();
  const float place = (float)(newest ? placeOf(q, v, osc, *a.heard, *newest) : q.rest), lift = q.cast ? 1 : 1 + .3f * l;
  // the cycle that sounds: white where a recorded sound is travelled through, else in the oscillator's colour
  const SkColor line = q.through ? withAlpha(SK_ColorWHITE, .55f + .45f * l) : withAlpha(col, .55f + .45f * l);
  if (look.three) {
    const StackRoom R(G.stack, look);
    drawStackLine(c, R, S, place, lift, line, 1.8f + .5f * l);
    if (!q.cast) {  // a round for every note, flying along the path that sounds
      const CycleWave w = S.at(place);
      int shown = 0;
      for (auto it = a.heard->notes.rbegin(); it != a.heard->notes.rend() && shown < 6; ++it, ++shown) {
        const double e = env(*it);
        if (e < .02) continue;
        const double u = std::fmod(a.heard->age(*it) * (.6 + (it->pitch % 12) * .03), 1.);
        auto at = [&](double x) { return R.at((float)(-1 + 2 * x), (.5f + .5f * readCycle(w, x)) * lift, place); };
        tracer(c, at(u), at(std::max(0., u - .05)), col, (float)e);
      }
    }
  } else flatCycle(c, G, S.at(place), S.heightAt(place) * (.8f + .2f * l), line, 2, false);
  if (q.through) playline(c, G.px(place) - .75f, G.pitchC.isEmpty() ? G.place.top() : G.pitchC.top(), G.place.bottom(), .5f + .4f * l);
  if (half >= 0) return;
  inSight(c, G, sounding(v, osc, q, place), (.5f + .22f * l) * S.heightAt(place), withAlpha(col, .55f + .45f * l), 1.8f + l * .5f);
  shock(c, *a.heard, G.sx, G.sy, G.sr + 6, col);
}

// ------------------------------------------------------------------------------------------------- the mix: what is loaded
struct MixBox {
  float x[4], y0 = 30, y1, w = 24;
  SkRect sub, noise;
  explicit MixBox(SkSize z) : y1(z.height() - 34) {
    for (int i = 0; i < 4; ++i) x[i] = 34 + i * 62.f;
    sub = SkRect::MakeLTRB(290, 30, 290 + (z.width() - 330) * .5f - 6, z.height() - 34);
    noise = SkRect::MakeLTRB(sub.right() + 12, 30, z.width() - 34, z.height() - 34);
  }
  float y(double l) const { return y1 - (float)l * (y1 - y0); }
  SkRect chip(int i, float h) const { return SkRect::MakeLTRB(x[i] - 26, h - 22, x[i] + 26, h - 6); }
};
const char* const kMixKeys[4] = {"al", "bl", "sl", "nl"};
const char* const kMixTo[4] = {"fa", "fb", "fs", "fn"};
const char* const kMixNames[4] = {"A", "B", "Sub", "Noise"};
const SkColor kMixCols[4] = {kAmber, kSteel, kGreen, kGrey};
const double kMixDef[4] = {.8, 0, 0, 0};
const bool kMixToDef[4] = {true, true, false, true};
double subWave(int w, double x) { return w == 0 ? std::sin(2 * kPi * x) : w == 1 ? (x < .5 ? 4 * x - 1 : 3 - 4 * x) : w == 2 ? 2 * x - 1 : (x < .5 ? .8 : -.8); }
void mixPaint(SkCanvas* c, SkSize z, const PicArgs& a, float live) {
  V v{a.d, a.s};
  MixBox G(z);
  const bool fo = flag(v, "fo", true);
  for (int i = 0; i < 4; ++i) {
    const double l = clampd(v(kMixKeys[i], kMixDef[i]), 0, 1);
    const SkRect r = SkRect::MakeLTRB(G.x[i] - G.w / 2, G.y0, G.x[i] + G.w / 2, G.y1);
    c->drawRect(r, fill(wellGround(kWell)));
    for (int k = 1; k < 4; ++k) hline(c, G.y(k * .25), r.left(), r.left() + 4, stroke(white(.2f), 1));
    c->drawRect(SkRect::MakeLTRB(r.left(), G.y(l), r.right(), r.bottom()), down(G.y(l), r.bottom(), withAlpha(kMixCols[i], .5f + .4f * live), withAlpha(kMixCols[i], .12f)));
    hline(c, G.y(l), r.left(), r.right(), stroke(kMixCols[i], 1.5f));
    text(c, a, kMixNames[i], G.x[i], 22, withAlpha(kMixCols[i], l > 0 ? 1 : .45f), 9.5f, 1, true);
    const bool to = flag(v, kMixTo[i], kMixToDef[i]) && fo;
    const SkRect ch = G.chip(i, z.height());
    c->drawRRect(cornered(ch, 3), to ? fill(withAlpha(kRed, .22f)) : stroke(white(.18f), 1));
    text(c, a, to ? "Filter" : "Direct", ch.centerX(), ch.bottom() - 4.5f, to ? kRed : white(.45f), 8.5f, 1, true);
    vline(c, G.x[i], G.y1 + 1, ch.top() - 1, stroke(white(.2f), 1));
  }
  // the sub's wave and the noise's grain
  const int sw = pick(v, "sw", 0, 0, 3), nt = pick(v, "nt", 0, 0, 2);
  const double sl = clampd(v("sl", 0), 0, 1), nl = clampd(v("nl", 0), 0, 1);
  for (const SkRect& r : {G.sub, G.noise}) {
    c->drawRect(r, fill(wellGround(kWell)));
    ground(c, r.left(), r.right(), r.bottom(), 6);
  }
  SkPathBuilder p;
  for (int k = 0; k <= 96; ++k) {
    const float X = G.sub.left() + G.sub.width() * k / 96, Y = G.sub.centerY() - (float)subWave(sw, std::fmod(k / 48., 1.)) * G.sub.height() * .36f;
    if (k) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  glow(c, p.detach(), withAlpha(kGreen, sl > 0 ? .55f + .45f * live : .3f), 1.5f);
  uint32_t seed = 7u + (uint32_t)nt * 131u;
  double lp = 0;
  SkPathBuilder q;
  for (int k = 0; k <= 110; ++k) {
    seed = seed * 1664525u + 1013904223u;
    const double w = (seed >> 8) / 8388608. - 1;
    lp += (w - lp) * (nt == 0 ? 1 : nt == 1 ? .45 : .12);
    const float X = G.noise.left() + G.noise.width() * k / 110, Y = G.noise.centerY() - (float)clampd(lp * (nt == 2 ? 2.4 : 1), -1, 1) * G.noise.height() * .36f;
    if (k) q.lineTo(X, Y); else q.moveTo(X, Y);
  }
  c->drawPath(q.detach(), stroke(withAlpha(kGrey, nl > 0 ? .6f + .4f * live : .3f), 1));
  text(c, a, std::string("Sub \xC2\xB7 ") + kSubs[sw] + kDown, G.sub.left(), 22, withAlpha(kGreen, sl > 0 ? 1 : .5f), 9.5f, 0, true);
  text(c, a, std::string("Noise \xC2\xB7 ") + kNoises[nt] + kDown, G.noise.left(), 22, withAlpha(kGrey, nl > 0 ? 1 : .5f), 9.5f, 0, true);
  const int oct = (int)std::lround(v("soc", -1));
  text(c, a, oct ? fmt("%d oct", oct) : std::string("same octave"), G.sub.left(), z.height() - 12, white(.4f), 8);
  static const char* const kModes[3] = {"Poly", "Mono", "Legato"};
  text(c, a, std::string(kModes[pick(v, "mono", 0, 0, 2)]) + fmt(" \xC2\xB7 %d voices", (int)std::lround(v("maxv", 12))), G.noise.left(), z.height() - 12, white(.4f), 8);
  text(c, a, "Payload", 8, 12, white(.35f), 8.5f, 0, true);
}
void mixHandles(const DeviceDef& d, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  V v{d, s};
  MixBox G(z);
  for (int i = 0; i < 4; ++i) {
    const double l = clampd(v(kMixKeys[i], kMixDef[i]), 0, 1);
    const std::string k = kMixKeys[i];
    out.push_back(handle(k, G.x[i], G.y(l), kMixCols[i], std::string(kMixNames[i]) + " " + pct(l * 100), {k},
                         [G, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd((G.y1 - p.y()) / (G.y1 - G.y0), 0, 1); }));
  }
}

// ------------------------------------------------------------------------------------------------- the filter: the target
struct FilterBox {
  SkRect f;
  float dx, dy0, dy1, cx0, cx1, cy;  // the drive at the side, the colour at the top
  explicit FilterBox(SkSize z) {
    f = SkRect::MakeLTRB(8, 0, z.width() - 44, z.height());
    dx = z.width() - 20;
    dy0 = 38;
    dy1 = z.height() - 14;
    cx1 = z.width() - 52;
    cx0 = cx1 - 70;
    cy = 12;
  }
  float cx(double k) const { return cx0 + (float)k * (cx1 - cx0); }
  float x(double hz) const { return f.left() + (float)(std::log(hz / 20) / std::log(1000.)) * f.width(); }
  double hz(float px) const { return 20 * std::pow(1000., (px - f.left()) / f.width()); }
  float y(double r) const { return 22 + (float)(1 - r) * (f.height() - 44); }
  float dy(double d) const { return dy1 - (float)d * (dy1 - dy0); }
};
bool coloured(int ft) { return ft == 5 || ft == 6 || ft == 9 || ft == 10; }  // the types that Colour does something to
double filterGain(int ft, double x, double fc, double res, double colour) {
  double r = x / fc;
  const double q = std::max(.55, res * 9 + .55), lp = 1 / std::sqrt((1 - r * r) * (1 - r * r) + (r / q) * (r / q));
  switch (ft) {
    case 0: return 1 / std::sqrt(1 + std::pow(r, 8)) * (1 + res * 3.9 * std::exp(-std::pow(std::log(r) / .18, 2))) * .9;
    case 1: return lp;
    case 2: return lp * r * r;
    case 3: return lp * r / q;
    case 4: return std::fabs(1 - r * r) * lp;
    case 5: return .35 + .9 * std::pow(std::fabs(std::cos(kPi * r)), 1 + res * 3) / (1 + colour * r * .6);
    case 7: return lp / std::sqrt(1 + r * r * r * r);
    case 8: return lp * r * r * r * r / std::sqrt(1 + r * r * r * r);
    case 9: {  // the engine's six all-passes: their turn against the straight sound, with what Resonance feeds back
      double turn = 0;
      for (int i = 0; i < 6; ++i) turn -= 2 * std::atan(x / (fc * std::pow(2., (i - 2.5) * colour * .9)));
      const double k = res * .92, cs = std::cos(turn), sn = std::sin(turn), re = 1 - k * cs, im = -k * sn, m = re * re + im * im;
      const double yr = .5 * (1 + (cs * re + sn * im) / m), yi = .5 * (sn * re - cs * im) / m;
      return std::sqrt(yr * yr + yi * yi);
    }
    case 10: {  // how a held value sounds: the holes lie at the times it looks a second
      const double u = kPi * x / (2 * fc), held = u < 1e-6 ? 1 : std::fabs(std::sin(u) / u);
      return std::max(.03 + .1 * res, held) * (1 - colour + colour / std::sqrt(1 + r * r * r * r));
    }
    default: {
      r *= std::pow(2., -colour * .8);  // Colour: a smaller throat
      const double p = std::exp(-std::pow(std::log(r * 1.3) / .45, 2)), k = std::exp(-std::pow(std::log(r * .55) / .4, 2));
      return .08 + p * (.8 + res) + k * (.6 + res * .6);
    }
  }
}
SkPathBuilder filterLine(const FilterBox& G, float h, int ft, double fc, double res, double colour, float step) {
  SkPathBuilder p;
  for (float x = G.f.left(); x <= G.f.right(); x += step) {
    const double db = clampd(20 * std::log10(std::max(1e-4, filterGain(ft, G.hz(x), fc, res, colour))), -40, 18);
    const float y = std::clamp(h * .42f - (float)db / 60 * h * .9f, 16.f, h);
    if (x > G.f.left()) p.lineTo(x, y); else p.moveTo(x, y);
  }
  return p;
}
void filterPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  FilterBox G(z);
  const int ft = pick(v, "ft", 0, 0, 10);
  const double fc = clampd(v("fc", 2000), 20, 20000), res = clampd(v("fr", .2), 0, 1), fe = clampd(v("fe", 0), -1, 1), drive = clampd(v("fd", 0), 0, 1), colour = clampd(v("fcl", 0), 0, 1);
  const bool on = flag(v, "fo", true);
  for (double f : {100., 1000., 10000.}) {
    vline(c, G.x(f), 14, z.height(), stroke(white(.06f), 1));
    text(c, a, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), G.x(f) + 2, z.height() - 3, white(.28f), 8);
  }
  // range rings around the aim point: a target
  for (float r : {16.f, 32.f, 48.f}) c->drawCircle(G.x(fc), G.y(res), r, stroke(withAlpha(kRed, on ? .1f : .04f), 1));
  if (!a.under) area(c, filterLine(G, z.height(), ft, fc, res, colour, 2), G.f.left(), G.f.right(), z.height(), down(0, z.height(), withAlpha(kRed, on ? .42f : .1f), withAlpha(kRed, .02f)), stroke(withAlpha(kRed, on ? 1 : .35f), 2));
  // where the matrix and Env 2 carry the cutoff
  const double dep = std::min(2., depth(a.s, 1)) * 5;
  if (dep > 0 && on) c->drawRect(SkRect::MakeLTRB(G.x(clampd(fc * std::pow(2., -dep), 20, 20000)), z.height() - 15, G.x(clampd(fc * std::pow(2., dep), 20, 20000)), z.height() - 12), fill(withAlpha(kAmber, .5f)));
  if (fe != 0 && on) {
    const float xe = G.x(clampd(fc * std::pow(2., fe * 5), 20, 20000));
    c->drawLine(G.x(fc), G.y(res), xe, G.y(res), stroke(withAlpha(kAmber, .5f), 1, true, 2, 3));
  }
  if (!a.under) sight(c, G.x(fc), G.y(res), 7, kRed, on ? .9f : .4f);
  // the drive: the charge behind it
  c->drawRect(SkRect::MakeLTRB(G.dx - 3, G.dy0, G.dx + 3, G.dy1), fill(wellGround(kWell)));
  c->drawRect(SkRect::MakeLTRB(G.dx - 3, G.dy(drive), G.dx + 3, G.dy1), fill(withAlpha(kHotA, .6f)));
  text(c, a, "Drive", G.dx, z.height() - 3, white(.35f), 8, 1);
  if (coloured(ft)) {
    c->drawRect(SkRect::MakeLTRB(G.cx0, G.cy - 1.5f, G.cx1, G.cy + 1.5f), fill(wellGround(kWell)));
    c->drawRect(SkRect::MakeLTRB(G.cx0, G.cy - 1.5f, G.cx(colour), G.cy + 1.5f), fill(withAlpha(kGreen, on ? .7f : .3f)));
    text(c, a, "Colour", G.cx0 - 6, G.cy + 3, white(.35f), 8, 2);
  }
  text(c, a, std::string(kFilters[ft]) + kDown, 10, 12, withAlpha(kRed, on ? 1 : .5f), 9.5f, 0, true);
  text(c, a, on ? (ft == 10 ? "sampled at " + hzText(fc * 2) : hzText(fc)) + " \xC2\xB7 reso " + pct(res * 100) : std::string("filter off"), 130, 12, white(.45f), 8.5f);
}
void filterHandles(const DeviceDef& d, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  V v{d, s};
  FilterBox G(z);
  const double fc = clampd(v("fc", 2000), 20, 20000), res = clampd(v("fr", .2), 0, 1), fe = clampd(v("fe", 0), -1, 1), drive = clampd(v("fd", 0), 0, 1);
  out.push_back(handle("f", G.x(fc), G.y(res), kRed, hzText(fc) + " \xC2\xB7 reso " + pct(res * 100), {"fc", "fr"}, [G](DeviceState& s, SkPoint p, SkPoint) {
    s.v["fc"] = clampd(G.hz(p.x()), 20, 20000);
    s.v["fr"] = clampd(1 - (p.y() - 22) / (G.f.height() - 44), 0, 1);
  }));
  out.back().look = PicHandle::Ring;
  out.push_back(handle("fe", G.x(clampd(fc * std::pow(2., fe * 5), 20, 20000)), G.y(res) + (fe == 0 ? 14.f : 0.f), kAmber, "Env 2 moves the cutoff by " + fmt("%+.1f oct", fe * 5), {"fe"},
                       [G, fc](DeviceState& s, SkPoint p, SkPoint) { s.v["fe"] = clampd(std::log2(G.hz(std::clamp(p.x(), G.f.left(), G.f.right())) / fc) / 5, -1, 1); }));
  out.push_back(handle("fd", G.dx, G.dy(drive), kHotA, "Filter drive " + pct(drive * 100), {"fd"},
                       [G](DeviceState& s, SkPoint p, SkPoint) { s.v["fd"] = clampd((G.dy1 - p.y()) / (G.dy1 - G.dy0), 0, 1); }));
  if (coloured(pick(v, "ft", 0, 0, 10))) {
    const double colour = clampd(v("fcl", 0), 0, 1);
    out.push_back(handle("fcl", G.cx(colour), G.cy, kGreen, "Filter colour " + pct(colour * 100), {"fcl"}, [G](DeviceState& s, SkPoint p, SkPoint) { s.v["fcl"] = clampd((p.x() - G.cx0) / (G.cx1 - G.cx0), 0, 1); }));
  }
}
void filterMove(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  FilterBox G(z);
  const int ft = pick(v, "ft", 0, 0, 10);
  const double fc = clampd(v("fc", 2000), 20, 20000), res = clampd(v("fr", .2), 0, 1), fe = clampd(v("fe", 0), -1, 1);
  const float l = (float)a.heard->env(v("a1", .003), v("d1", .3), v("s1", .8), v("r1", .15));
  // the cutoff where Env 2 has it now (the newest note's)
  double e2 = 0;
  if (const Heard::Note* n = a.heard->last()) e2 = a.heard->env(*n, v("a2", .003), v("d2", .3), v("s2", 0), v("r2", .2));
  const double now = clampd(fc * std::pow(2., fe * 5 * e2), 20, 20000);
  area(c, filterLine(G, z.height(), ft, now, res, clampd(v("fcl", 0), 0, 1), 3), G.f.left(), G.f.right(), z.height(), down(0, z.height(), withAlpha(kRed, .25f + .3f * l), withAlpha(kRed, .02f)), stroke(withAlpha(kRed, .6f + .4f * l), 2));
  sight(c, G.x(now), G.y(res), 7, SK_ColorWHITE, .5f + .5f * l);
  shock(c, *a.heard, G.x(now), G.y(res), 40, kRed);
}

// ------------------------------------------------------------------------------------------------- the envelopes: trajectories
struct EnvBox {
  float pw, yb, yt;
  explicit EnvBox(SkSize z) : pw((z.width() - 34) / 4), yb(z.height() - 16), yt(34) {}
  float x0(int i) const { return 8 + i * pw + 6; }
  static constexpr float kWa = 30, kWd = 34, kHold = 16, kWr = 34;
  static float w(double t, double tmax, float wmax) { return wmax * (float)std::pow(clampd(t / tmax, 0, 1), .35); }
  static double t(float w, double tmax, float wmax) { return tmax * std::pow(clampd(w / wmax, 0, 1), 1 / .35); }
  struct Pts { float x0, xa, xd, xs, xr, ys; };
  Pts pts(int i, double a, double d, double s, double r) const {
    Pts p;
    p.x0 = x0(i);
    p.xa = p.x0 + w(a, 6, kWa);
    p.xd = p.xa + w(d, 8, kWd);
    p.xs = p.xd + kHold;
    p.xr = p.xs + w(r, 8, kWr);
    p.ys = yb - (float)s * (yb - yt);
    return p;
  }
};
const SkColor kEnvCols[4] = {kAmber, kRed, kSteel, kGreen};
const char* const kEnvNames[4] = {"Env 1 \xC2\xB7 Level", "Env 2 \xC2\xB7 Filter", "Env 3", "Env 4"};
const double kEnvSus[4] = {.8, 0, 0, 0}, kEnvRel[4] = {.15, .2, .2, .2};
inline double fall(double u) { return (std::exp(-3 * u) - std::exp(-3.)) / (1 - std::exp(-3.)); }  // 1 -> 0 as the engine's decays, ended
struct EnvVals { double a, d, s, r; int loop; double lap; };  // loop: 0 once, 1 again and again, 2 down to nothing; lap: seconds from one start to the next
EnvVals envOf(const V& v, int i) {
  const std::string n = std::to_string(i + 1);
  EnvVals e{clampd(v(("a" + n).c_str(), .003), .001, 6), clampd(v(("d" + n).c_str(), .3), .01, 8), clampd(v(("s" + n).c_str(), kEnvSus[i]), 0, 1), clampd(v(("r" + n).c_str(), kEnvRel[i]), .005, 8), pick(v, "e" + n + "m", 0, 0, 2), 0};
  const int every = pick(v, "elp", 0, 0, 12);
  e.lap = every ? 60 / (picTempo() * kSyn[every - 1]) : e.a + e.d;
  return e;
}
bool envUsed(const V& v, int i) { return i == 0 || (i == 1 && (v("fe", 0) != 0 || sourceUsed(v.s, 3))) || (i == 2 && sourceUsed(v.s, 11)) || (i == 3 && sourceUsed(v.s, 12)); }
SkPathBuilder envLine(const EnvBox& G, const EnvBox::Pts& p) {
  SkPathBuilder b;
  b.moveTo(p.x0, G.yb).lineTo(p.xa, G.yt);
  for (int k = 1; k <= 12; ++k) b.lineTo(p.xa + (p.xd - p.xa) * k / 12, p.ys + (G.yt - p.ys) * (float)fall(k / 12.));
  b.lineTo(p.xs, p.ys);
  for (int k = 1; k <= 12; ++k) b.lineTo(p.xs + (p.xr - p.xs) * k / 12, G.yb + (p.ys - G.yb) * (float)fall(k / 12.));
  return b;
}
void envPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  EnvBox G(z);
  for (int i = 0; i < 4; ++i) {
    const EnvVals e = envOf(v, i);
    const auto p = G.pts(i, e.a, e.d, e.loop == 2 ? 0 : e.s, e.r);
    const bool used = envUsed(v, i);
    const SkColor col = withAlpha(kEnvCols[i], used ? 1 : .4f);
    if (i) vline(c, 8 + i * G.pw, 18, z.height() - 6, stroke(white(.06f), 1));
    ground(c, p.x0 - 4, 8 + (i + 1) * G.pw - 6, G.yb, 6);
    SkPathBuilder line = envLine(G, p);
    area(c, line, p.x0, p.xr, G.yb, down(G.yt, G.yb, withAlpha(kEnvCols[i], used ? .28f : .1f), withAlpha(kEnvCols[i], .02f)), stroke(col, a.under ? 1 : 1.8f));
    vline(c, p.xa, G.yt - 7, G.yt - 3, stroke(withAlpha(col, .7f), 1));  // the apex
    if (e.loop) {  // the way back to the launch
      SkPathBuilder back;
      back.moveTo(p.xd, G.yb + 4).lineTo(p.xd, G.yb + 9).lineTo(p.x0, G.yb + 9).lineTo(p.x0, G.yb + 4);
      c->drawPath(back.detach(), stroke(col, 1.2f));
      c->drawLine(p.x0 - 2.5f, G.yb + 7, p.x0, G.yb + 4, stroke(col, 1.2f));
      c->drawLine(p.x0 + 2.5f, G.yb + 7, p.x0, G.yb + 4, stroke(col, 1.2f));
    }
    impact(c, p.xr, G.yb, kEnvCols[i], used ? .8f : .35f);
    text(c, a, kEnvNames[i], p.x0 - 4, 12, col, 9.5f, 0, true);
    text(c, a, used ? e.loop ? "again every " + msText(e.lap) : msText(e.a) + " \xC2\xB7 " + msText(e.d) + " \xC2\xB7 " + msText(e.r) : std::string("not linked yet"), p.x0 - 4, 23, white(.38f), 7.5f);
  }
}
void envHandles(const DeviceDef& d, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  V v{d, s};
  EnvBox G(z);
  for (int i = 0; i < 4; ++i) {
    const EnvVals e = envOf(v, i);
    const auto p = G.pts(i, e.a, e.d, e.loop == 2 ? 0 : e.s, e.r);
    const std::string n = std::to_string(i + 1);
    const float yb = G.yb, yt = G.yt;
    out.push_back(handle("a" + n, p.xa, G.yt, kEnvCols[i], "Apex: attack " + msText(e.a), {"a" + n},
                         [p, n](DeviceState& s, SkPoint q, SkPoint) { s.v["a" + n] = clampd(EnvBox::t(q.x() - p.x0, 6, EnvBox::kWa), .001, 6); }));
    out.push_back(handle("d" + n, p.xd, p.ys, kEnvCols[i], "Cruise: decay " + msText(e.d) + " \xC2\xB7 sustain " + pct(e.s * 100), {"d" + n, "s" + n},
                         [p, n, yb, yt](DeviceState& s, SkPoint q, SkPoint) {
                           s.v["d" + n] = clampd(EnvBox::t(q.x() - p.xa, 8, EnvBox::kWd), .01, 8);
                           s.v["s" + n] = clampd((yb - q.y()) / (yb - yt), 0, 1);
                         }));
    out.push_back(handle("r" + n, p.xr, G.yb, kEnvCols[i], "Impact: release " + msText(e.r), {"r" + n},
                         [p, n](DeviceState& s, SkPoint q, SkPoint) { s.v["r" + n] = clampd(EnvBox::t(q.x() - p.xs, 8, EnvBox::kWr), .005, 8); }));
  }
}
// where a note's round is on its trajectory now; false: it has landed
bool envAt(const EnvBox& G, const EnvBox::Pts& p, const EnvVals& e, const Heard& h, const Heard::Note& n, SkPoint& at, bool& landed) {
  const double t = h.age(n), len = h.dur(n);
  landed = false;
  auto flight = [&](double t) -> SkPoint {
    if (t < e.a) { const float u = (float)(t / e.a); return {p.x0 + (p.xa - p.x0) * u, G.yb + (G.yt - G.yb) * u}; }
    const double u = std::min(1., (t - e.a) / e.d);
    if (u < 1) return {p.xa + (p.xd - p.xa) * (float)u, p.ys + (G.yt - p.ys) * (float)fall(u)};
    const float k = (float)std::min(1., (t - e.a - e.d) / 1.5);
    return {p.xd + (p.xs - p.xd) * k, p.ys};
  };
  if (t < 0) return false;
  auto lap = [&](double t) { return e.loop ? std::fmod(t, std::max(.002, e.lap)) : t; };
  if (t <= len) { at = flight(lap(t)); return true; }
  const SkPoint from = flight(lap(len));
  const double u = (t - len) / e.r;
  if (u >= 1) { landed = u < 1 + .25 / std::max(.05, e.r); at = {p.xr, G.yb}; return false; }
  const float level = (G.yb - from.y()) * (float)fall(u);
  at = {p.xs + (p.xr - p.xs) * (float)u, G.yb - level};
  return true;
}
void envMove(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  EnvBox G(z);
  for (int i = 0; i < 4; ++i) {
    if (!envUsed(v, i)) continue;
    const EnvVals e = envOf(v, i);
    const auto p = G.pts(i, e.a, e.d, e.loop == 2 ? 0 : e.s, e.r);
    c->drawPath(envLine(G, p).detach(), stroke(kEnvCols[i], 1.8f));
    int shown = 0;
    for (auto it = a.heard->notes.rbegin(); it != a.heard->notes.rend() && shown < 8; ++it, ++shown) {
      SkPoint at, before;
      bool landed = false, was = false;
      Heard::Note earlier = *it;
      earlier.t += .03;
      if (it->off != Heard::kHeld) earlier.off += .03;
      if (envAt(G, p, e, *a.heard, *it, at, landed)) {
        if (!envAt(G, p, e, *a.heard, earlier, before, was)) before = at;
        tracer(c, at, before, kEnvCols[i], .55f + .45f * it->vel);
      } else if (landed) {
        impact(c, p.xr, G.yb, SK_ColorWHITE, .9f, 8);
        c->drawCircle(p.xr, G.yb, 5, stroke(withAlpha(kEnvCols[i], .6f), 1));
      }
    }
  }
  const auto p0 = G.pts(0, .003, .3, .8, .15);
  shock(c, *a.heard, p0.x0, G.yb, 26, kAmber);
}

// ------------------------------------------------------------------------------------------------- the LFOs: sweeps
struct LfoBox {
  float pw, y0 = 30, y1;
  explicit LfoBox(SkSize z) : pw((z.width() - 34) / 2), y1(z.height() - 16) {}
  float left(int i) const { return 10 + i * pw; }
  float right(int i) const { return left(i) + pw - 14; }
  float mid() const { return (y0 + y1) / 2; }
};
struct LfoVals { bool tone; double form; al::shop::Par tools; int shape; double hz, phase, fade, smooth, window; bool synced, free; int div; };
LfoVals lfoOf(const V& v, int i) {
  const std::string n = "l" + std::to_string(i + 1);
  LfoVals l;
  l.shape = pick(v, n + "s", 0, 0, 12);
  l.tone = flag(v, n + "h", false);
  l.form = clampd(v((n + "d").c_str(), .5), 0, 1);
  for (int k = 0; k < 2; ++k) {
    const std::string t = n + (k ? "u" : "t");
    l.tools.f[k] = pick(v, t, 0, 0, al::shop::TOOLS - 1);
    l.tools.a[k] = clampd(v((t + "a").c_str(), .5), 0, 1);
  }
  l.tools.round = l.shape == 5 ? 4 : 1;
  l.synced = !l.tone && flag(v, n + "y", false);
  l.free = flag(v, n + "m", false);
  l.div = pick(v, n + "i", i ? 2 : 3, 0, 11);
  l.hz = l.tone ? clampd(v((n + "q").c_str(), i ? 90 : 60), 20, 200) : l.synced ? picTempo() / 60 * kSyn[l.div] : clampd(v((n + "r").c_str(), i ? 4 : 2), .05, 30);
  l.phase = clampd(v((n + "p").c_str(), 0), 0, 360) / 360;
  l.fade = clampd(v((n + "f").c_str(), 0), 0, 4);
  l.smooth = clampd(v((n + "sm").c_str(), 0), 0, 1);
  l.window = l.synced ? 4 * 60 / picTempo() : l.tone ? 8 / l.hz : l.hz < 1 ? 2 / l.hz : 2;  // a bar, or two seconds (two turns of a slow one, eight of a tone)
  return l;
}
double lfoShape(int sh, double p, double s, long long turn, double form) {
  if (sh > 7) return al::shop::shape(sh - 8, p, turn, form, 1);
  switch (sh) {
    case 1: return p < .5 ? 4 * p - 1 : 3 - 4 * p;
    case 2: return 2 * p - 1;
    case 3: return 1 - 2 * p;
    case 4: return p < .5 ? 1 : -1;
    case 5: return s;
    case 6: return std::exp(-5 * p) * 2 - 1;
    case 7: return std::fabs(std::sin(kPi * p)) * 2 - 1;
    default: return std::sin(2 * kPi * p);
  }
}
// the value over the window, one number a point, as the engine makes it (tools, smoothing and fade in included); raw: before the tools
std::vector<float> lfoCurve(const LfoVals& l, int n, bool raw = false) {
  std::vector<float> o((size_t)n);
  // the engine smooths 48000 times a second: so many small steps lie between two points
  const double k = 1 - l.smooth * .995, perPt = l.window / n * 48000;
  const double alpha = l.smooth > 0 ? 1 - std::pow(1 - k, perPt) : 1;
  const int fine = l.tools.on() ? 4 : 1;
  al::shop::Run run;
  double lv = 0;
  for (int i = 0; i < n; ++i) {
    double x = 0;
    const double t = l.window * i / n;
    for (int f = fine - 1; f >= 0; --f) {
      const double ph = l.phase + std::max(0., t - l.window / n * f / fine) * l.hz, turn = std::floor(ph);
      uint32_t s = (uint32_t)turn * 2654435761u + 12345u;
      s ^= s >> 15;
      s *= 0x2c1b3c6du;
      s ^= s >> 12;
      x = lfoShape(l.shape, ph - turn, (s >> 8) / 8388608. - 1, (long long)turn, l.form);
      if (l.tools.on() && !raw) x = run.step(x, ph, l.window / n / fine * l.hz, l.tools);
    }
    if (l.smooth > 0) { lv += (x - lv) * alpha; x = lv; }
    if (l.fade > 0) x *= std::min(1., t / l.fade);
    o[(size_t)i] = (float)x;
  }
  return o;
}
std::string toolText(const LfoVals& l) {
  std::string t;
  for (int f : l.tools.f) if (f) t += std::string(" \xC2\xB7 ") + al::shop::tools()[f].name;
  return t;
}
// the Spring swings past the edges: then the whole wave is drawn smaller
float lfoY(const LfoBox& G, const LfoVals& l, float x) {
  const bool wide = l.tools.f[0] == al::shop::SPRING || l.tools.f[1] == al::shop::SPRING;
  return G.mid() - x * (G.y1 - G.y0) * (wide ? .46f / (float)al::shop::kMost : .46f);
}
void lfoPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  LfoBox G(z);
  for (int i = 0; i < 2; ++i) {
    const LfoVals l = lfoOf(v, i);
    const bool used = sourceUsed(a.s, i + 1);
    const SkColor col = withAlpha(i ? kSteel : kAmber, used ? 1 : .45f);
    const float x0 = G.left(i), x1 = G.right(i), w = x1 - x0;
    if (i) vline(c, x0 - 8, 18, z.height() - 6, stroke(white(.06f), 1));
    ground(c, x0, x1, G.y1 + 2, 8);
    hline(c, G.mid(), x0, x1, stroke(white(.08f), 1));
    const int n = (int)w;
    auto line = [&](bool raw) {
      const std::vector<float> cur = lfoCurve(l, n, raw);
      SkPathBuilder p;
      for (int k = 0; k < n; ++k) {
        const float Y = lfoY(G, l, cur[(size_t)k]);
        if (k) p.lineTo(x0 + k, Y); else p.moveTo(x0 + k, Y);
      }
      return p;
    };
    if (l.tools.on()) c->drawPath(line(true).detach(), stroke(withAlpha(col, .3f), 1));  // the wave before its tools
    SkPathBuilder p = line(false);
    if (!a.under) glow(c, p.detach(), col, 1.5f); else c->drawPath(p.detach(), stroke(withAlpha(col, .5f), 1));
    if (l.fade > 0) vline(c, x0 + (float)std::min(1., l.fade / l.window) * w, G.y0, G.y1, stroke(white(.2f), 1, true));
    text(c, a, fmt("LFO %d \xC2\xB7 ", i + 1) + kShapes[l.shape] + kDown, x0, 12, col, 9, 0, true);
    const std::string rate = l.synced ? std::string(kDivs[l.div]) + kDown : l.tone ? fmt("Tone, %.0f Hz", l.hz) : fmt(l.hz < 1 ? "%.2f Hz" : "%.1f Hz", l.hz);
    text(c, a, rate + (l.free ? " \xC2\xB7 runs free" : "") + toolText(l) + (used ? "" : " \xC2\xB7 not linked yet"), x0, 23, white(.4f), 7.5f);
    text(c, a, l.synced ? "1 bar" : msText(l.window), x1, z.height() - 3, white(.28f), 7.5f, 2);
  }
}
void lfoHandles(const DeviceDef& d, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  V v{d, s};
  LfoBox G(z);
  for (int i = 0; i < 2; ++i) {
    const LfoVals l = lfoOf(v, i);
    const std::string n = "l" + std::to_string(i + 1);
    const float x0 = G.left(i), w = G.right(i) - x0;
    const SkColor col = i ? kSteel : kAmber;
    if (!l.synced) {
      // the end of the first turn: pull it in for faster, out for slower
      const float xt = x0 + (float)std::min(1., 1 / l.hz / l.window) * w;
      const double win = l.window;
      const std::string rate = n + (l.tone ? "q" : "r");
      const double lo = l.tone ? 20 : .05, hi = l.tone ? 200 : 30;
      out.push_back(handle(rate, xt, G.mid(), col, fmt(l.tone ? "Tone %.0f Hz" : "Rate %.2f Hz", l.hz), {rate},
                           [x0, w, win, rate, lo, hi](DeviceState& s, SkPoint p, SkPoint) { s.v[rate] = clampd(1 / (std::max(.004, (double)(p.x() - x0) / w) * win), lo, hi); }));
    }
    const double win = l.window;
    out.push_back(handle(n + "f", x0 + (float)std::min(1., l.fade / l.window) * w, G.y1 + 2, col, "Fade in " + msText(l.fade), {n + "f"},
                         [x0, w, win, n](DeviceState& s, SkPoint p, SkPoint) { s.v[n + "f"] = clampd((p.x() - x0) / w * win, 0, 4); }));
    out.back().look = PicHandle::Ring;
  }
}
void lfoMove(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  LfoBox G(z);
  const Heard::Note* n = a.heard->last();
  if (!n) return;
  for (int i = 0; i < 2; ++i) {
    const LfoVals l = lfoOf(v, i);
    const float x0 = G.left(i), w = G.right(i) - x0;
    const double t = std::fmod(std::max(0., a.heard->age(*n)), l.window);
    const std::vector<float> cur = lfoCurve(l, (int)w);
    const int k = std::clamp((int)(t / l.window * w), 0, (int)w - 1);
    const SkPoint at{x0 + k, lfoY(G, l, cur[(size_t)k])};
    const int kb = std::max(0, k - 5);
    tracer(c, at, {x0 + kb, lfoY(G, l, cur[(size_t)kb])}, i ? kSteel : kAmber, 1);
    vline(c, at.x(), G.y0, G.y1, stroke(white(.14f), 1));
  }
}

// ------------------------------------------------------------------------------------------------- the flight plan (MSEG)
struct PlanBox {
  SkRect r;
  explicit PlanBox(SkSize z) : r(SkRect::MakeLTRB(12, 30, z.width() - 38, z.height() - 16)) {}
  float x(double t) const { return r.left() + (float)t * r.width(); }
  float y(double v) const { return r.bottom() - (float)v * r.height(); }
  double t(float px) const { return clampd((px - r.left()) / r.width(), 0, 1); }
  double v(float py) const { return clampd((r.bottom() - py) / r.height(), 0, 1); }
};
struct PlanPt { double t, v, c; };
std::vector<PlanPt> planOf(const DeviceState& s) {
  std::vector<PlanPt> p;
  auto it = s.nest.find("mg");
  if (it != s.nest.end() && it->second.isArr() && it->second.size() >= 6)
    for (size_t i = 0; i + 2 < it->second.size() && p.size() < 16; i += 3)
      p.push_back({clampd(it->second.at(i).num(), 0, 1), clampd(it->second.at(i + 1).num(), 0, 1), clampd(it->second.at(i + 2).num(), -1, 1)});
  if (p.size() < 2) p = {{0, 0, 0}, {.08, 1, 0}, {.5, .35, 0}, {1, 0, 0}};
  return p;
}
void planSet(DeviceState& s, const std::vector<PlanPt>& p) {
  std::vector<Value> xs;
  for (auto& q : p) {
    xs.push_back(Value::num(std::round(q.t * 1e4) / 1e4));
    xs.push_back(Value::num(std::round(q.v * 1e4) / 1e4));
    xs.push_back(Value::num(std::round(q.c * 1e3) / 1e3));
  }
  s.nest["mg"] = fm::makeArr(std::move(xs));
  s.preset.clear();
}
inline double bend(double u, double c) { return u * (1 + c * (1 - u)); }  // the engine's curve of one leg
double planAt(const std::vector<PlanPt>& p, double t) {
  size_t i = 0;
  while (i + 2 < p.size() && p[i + 1].t <= t) ++i;
  const double d = p[i + 1].t - p[i].t, u = d > 1e-9 ? clampd((t - p[i].t) / d, 0, 1) : 1;
  return p[i].v + (p[i + 1].v - p[i].v) * bend(u, p[i].c);
}
double planSeconds(const V& v) { return flag(v, "mgy", false) ? 60 / (picTempo() * kSyn[pick(v, "mgi", 2, 0, 11)]) : clampd(v("mgt", 1), .05, 16); }
void planPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  PlanBox G(z);
  const auto p = planOf(a.s);
  const bool used = sourceUsed(a.s, 13), loop = flag(v, "mgl", false);
  const SkColor col = withAlpha(kAmber, used ? 1 : .5f);
  c->drawRect(G.r, fill(wellGround(0xff0b0c11)));
  for (int i = 1; i < 8; ++i) vline(c, G.x(i / 8.), G.r.top(), G.r.bottom(), stroke(white(i == 4 ? .09f : .045f), 1));
  hline(c, G.y(.5), G.r.left(), G.r.right(), stroke(white(.05f), 1));
  ground(c, G.r.left(), G.r.right(), G.r.bottom() + 2, 16);
  if (loop) {
    const int from = std::clamp((int)std::lround(v("mgs", 0)), 0, (int)p.size() - 2);
    c->drawRect(SkRect::MakeLTRB(G.x(p[(size_t)from].t), G.r.top(), G.r.right(), G.r.bottom()), fill(withAlpha(kAmber, .08f)));
    text(c, a, "Loop", G.x(p[(size_t)from].t) + 3, G.r.top() + 9, withAlpha(kAmber, .6f), 8, 0, true);
  }
  SkPathBuilder line;
  for (int k = 0; k <= (int)G.r.width(); k += 2) {
    const double t = k / G.r.width();
    if (k) line.lineTo(G.x(t), G.y(planAt(p, t))); else line.moveTo(G.x(t), G.y(planAt(p, t)));
  }
  area(c, line, G.r.left(), G.r.right(), G.r.bottom(), down(G.r.top(), G.r.bottom(), withAlpha(kAmber, used ? .25f : .1f), withAlpha(kAmber, .02f)), stroke(col, a.under ? 1 : 1.8f));
  for (size_t i = 0; i < p.size(); ++i) text(c, a, std::to_string(i), G.x(p[i].t), G.r.bottom() + 13, white(.3f), 7, 1);
  text(c, a, "Flight plan", 12, 12, col, 10, 0, true);
  const std::string len = flag(v, "mgy", false) ? std::string(kDivs[pick(v, "mgi", 2, 0, 11)]) + kDown : msText(planSeconds(v));
  text(c, a, len + (used ? "" : " \xC2\xB7 not linked yet: pick Plan as a source in the Matrix"), 12, 23, white(.4f), 7.5f);
  text(c, a, "double-click: add or remove a waypoint", G.r.right(), 23, white(.3f), 7.5f, 2);
}
void planHandles(const DeviceDef&, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  PlanBox G(z);
  const auto p = planOf(s);
  for (size_t i = 0; i < p.size(); ++i) {
    PicHandle h = handle("mg" + std::to_string(i), G.x(p[i].t), G.y(p[i].v), kAmber, fmt("Waypoint %d \xC2\xB7 %.0f%%", (int)i, p[i].v * 100), {},
                         [G, i](DeviceState& s, SkPoint q, SkPoint) {
                           auto p = planOf(s);
                           if (i >= p.size()) return;
                           if (i > 0 && i + 1 < p.size()) p[i].t = clampd(G.t(q.x()), p[i - 1].t + .005, p[i + 1].t - .005);
                           p[i].v = G.v(q.y());
                           planSet(s, p);
                         });
    h.part = "mg";
    out.push_back(h);
    if (i + 1 < p.size() && p[i + 1].t - p[i].t > .04 && std::fabs(p[i + 1].v - p[i].v) > .04) {  // the bend of the leg to the next one
      const double tm = (p[i].t + p[i + 1].t) / 2;
      PicHandle b = handle("mgc" + std::to_string(i), G.x(tm), G.y(planAt(p, tm)), kHotA, fmt("Bend %+.0f%%", p[i].c * 100), {}, [G, i](DeviceState& s, SkPoint q, SkPoint) {
        auto p = planOf(s);
        if (i + 1 >= p.size()) return;
        const double span = p[i + 1].v - p[i].v;
        if (std::fabs(span) < 1e-6) return;
        p[i].c = clampd(4 * clampd((G.v(q.y()) - p[i].v) / span, 0, 1) - 2, -1, 1);
        planSet(s, p);
      });
      b.look = PicHandle::Ring;
      b.reach = 8;
      b.part = "mg";
      out.push_back(b);
    }
  }
}
bool planTwice(const DeviceDef&, DeviceState& s, SkSize z, SkPoint q, std::vector<std::string>& keys) {
  PlanBox G(z);
  auto p = planOf(s);
  for (size_t i = 0; i < p.size(); ++i)
    if (SkPoint::Distance({G.x(p[i].t), G.y(p[i].v)}, q) < 9) {
      if (i == 0 || i + 1 == p.size() || p.size() <= 2) return false;
      p.erase(p.begin() + (long)i);
      planSet(s, p);
      keys = {"mg"};
      return true;
    }
  if (p.size() >= 16 || !G.r.makeOutset(2, 6).contains(q.x(), q.y())) return false;
  const double t = clampd(G.t(q.x()), .005, .995);
  size_t at = 1;
  while (at < p.size() - 1 && p[at].t < t) ++at;
  p.insert(p.begin() + (long)at, {t, G.v(q.y()), 0});
  planSet(s, p);
  keys = {"mg"};
  return true;
}
void planMove(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  PlanBox G(z);
  const auto p = planOf(a.s);
  const double len = planSeconds(v);
  const bool loop = flag(v, "mgl", false);
  int shown = 0;
  for (auto it = a.heard->notes.rbegin(); it != a.heard->notes.rend() && shown < 6; ++it, ++shown) {
    double t = a.heard->age(*it) / len;
    if (t < 0) continue;
    if (t >= 1) {
      if (!loop) { if (shown == 0) spot(c, G.x(1), G.y(p.back().v), 2.5f, SK_ColorWHITE, .7f); continue; }
      const double s0 = p[(size_t)std::clamp((int)std::lround(v("mgs", 0)), 0, (int)p.size() - 2)].t, span = 1 - s0;
      t = span > .001 ? s0 + std::fmod(t - s0, span) : 1;
    }
    const double tb = std::max(0., t - .015);
    tracer(c, {G.x(t), G.y(planAt(p, t))}, {G.x(tb), G.y(planAt(p, tb))}, kAmber, .6f + .4f * it->vel);
  }
}

// ------------------------------------------------------------------------------------------------- the matrix: fire control
const char* const kSources[kBallisticSources] = {"\xE2\x80\x94", "LFO 1", "LFO 2", "Env 2", "Velocity", "Key", "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Env 1", "Env 3", "Env 4", "Plan", "Random",
                                "A pitch curve", "A level curve", "A place", "B pitch curve", "B level curve", "B place", "Spread"};
const char* const kTargets[kBallisticTargets] = {"\xE2\x80\x94", "Cutoff", "Resonance", "Filter drive", "A position", "B position", "A warp", "B warp", "A pitch", "B pitch", "Pitch",
                                  "A level", "B level", "Detune", "Level", "Pan", "Sub", "Noise", "Stereo", "A FM", "B FM", "A speed", "B speed", "LFO 1 speed", "LFO 2 speed", "Filter colour"};
SkColor sourceColor(int s) { return s == 1 || s == 13 ? kAmber : s == 2 ? kSteel : s == 3 ? kRed : s == 10 ? kAmber : s == 11 ? kSteel : s == 12 ? kGreen : s >= 6 && s <= 9 ? 0xffff7fc8 : s >= 15 && s <= 17 ? kAmber : s >= 18 && s <= 20 ? kSteel : s == 21 ? kGreen : kGrey; }
struct MatrixBox {
  float cw, y0 = 22, rh = 15.5f;
  explicit MatrixBox(SkSize z) : cw((z.width() - 16) / 2) {}
  float left(int k) const { return 8 + (k / 8) * cw; }
  float top(int k) const { return y0 + (k % 8) * rh; }
  SkRect src(int k) const { return SkRect::MakeXYWH(left(k) + 16, top(k), 76, rh); }
  SkRect tgt(int k) const { return SkRect::MakeXYWH(left(k) + 104, top(k), 78, rh); }
  SkRect bar(int k) const { return SkRect::MakeXYWH(left(k) + 186, top(k) + 3, 76, rh - 6); }
  int row(SkPoint p) const {
    for (int k = 0; k < 16; ++k)
      if (p.x() >= left(k) && p.x() < left(k) + cw - 4 && p.y() >= top(k) && p.y() < top(k) + rh) return k;
    return -1;
  }
};
struct Link { int s, t; double a; };
Link linkOf(const DeviceState& s, int k) {
  auto get = [&](const char* p) { auto it = s.v.find(p + std::to_string(k)); return it == s.v.end() ? 0. : it->second; };
  return {std::clamp((int)get("ms"), 0, kBallisticSources - 1), std::clamp((int)get("mt"), 0, kBallisticTargets - 1), clampd(get("ma"), -1, 1)};
}
// ---- the matrix as a table: what moves stands above, what is moved at the side; a drag in a cell says how far. The sixteen links
// are the storage as before: a cell is the first link with its source and target, an empty one takes a free link.
std::set<std::string>& lists() { static std::set<std::string> m; return m; }  // the devices whose matrix shows as the list (by id, not in the song)
const char* const kShort[kBallisticSources] = {"", "L1", "L2", "E2", "Vel", "Key", "M1", "M2", "M3", "M4", "E1", "E3", "E4", "Pln", "Rnd", "Ap", "Al", "A\xC2\xB7", "Bp", "Bl", "B\xC2\xB7", "Spr"};
struct TableBox {
  static constexpr int kRows = 13;
  static constexpr int kSrc[] = {1, 2, 10, 3, 11, 12, 4, 5, 6, 7, 8, 9, 13, 14, 21, 15, 16, 17, 18, 19, 20};  // the last six come with a recorded sound
  static constexpr int kTgt[2][kRows] = {{1, 2, 3, 25, 14, 15, 18, 13, 16, 17, 23, 24, 0}, {10, 8, 9, 4, 5, 6, 7, 19, 20, 11, 12, 21, 22}};
  static constexpr float kName = 58;
  int cols;
  float bw, cw, y0 = 31, rh;
  TableBox(SkSize z, const DeviceState& s) {
    auto cast = [&](const char* k) { auto it = s.s.find(k); return it != s.s.end() && std::atoi(it->second.c_str()) != 0; };
    bool more = cast("acn") || cast("bcn");
    for (int i = 15; i <= 20; ++i) more = more || sourceUsed(s, i);
    cols = more ? 21 : 15;
    bw = (z.width() - 16) / 2;
    cw = (bw - kName - 8) / cols;
    rh = (z.height() - y0 - 5) / kRows;
  }
  float left(int b) const { return 8 + b * bw; }
  SkRect cell(int b, int row, int col) const { return SkRect::MakeXYWH(left(b) + kName + col * cw, y0 + row * rh, cw, rh); }
  bool at(SkPoint p, int& s, int& t, SkRect& r) const {
    for (int b = 0; b < 2; ++b) {
      const float x = p.x() - left(b) - kName, y = p.y() - y0;
      if (x < 0 || y < 0 || x >= cols * cw || y >= kRows * rh) continue;
      const int col = std::min(cols - 1, (int)(x / cw)), row = std::min(kRows - 1, (int)(y / rh));
      if (!kTgt[b][row]) return false;
      s = kSrc[col];
      t = kTgt[b][row];
      r = cell(b, row, col);
      return true;
    }
    return false;
  }
};
SkRect viewCell(SkSize z, int i) { return SkRect::MakeXYWH(z.width() - 32 - 62 + i * 32, 3, 30, 14); }  // Table, List
// the link of a cell; none: a free one (nothing set, or an amount of 0); -1: all sixteen are taken
int linkAt(const DeviceState& s, int src, int tgt, bool room) {
  for (int k = 0; k < 16; ++k) if (const Link l = linkOf(s, k); l.s == src && l.t == tgt) return k;
  if (!room) return -1;
  for (int k = 0; k < 16; ++k) if (const Link l = linkOf(s, k); !l.s && !l.t) return k;
  for (int k = 0; k < 16; ++k) if (const Link l = linkOf(s, k); !l.s || !l.t || l.a == 0) return k;
  return -1;
}
void tablePaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  TableBox G(z, a.s);
  int used = 0;
  double sum[kBallisticSources][kBallisticTargets] = {};
  for (int k = 0; k < 16; ++k) if (const Link l = linkOf(a.s, k); l.s && l.t && l.a != 0) { sum[l.s][l.t] += l.a; ++used; }
  text(c, a, "Matrix", 8, 12, kAmber, 10, 0, true);
  text(c, a, fmt("drag in a cell: up for more, down for the other way round \xC2\xB7 %d of 16 links", used), 56, 12, white(.4f), 8);
  for (int b = 0; b < 2; ++b) {
    for (int col = 0; col < G.cols; ++col) {
      const int src = TableBox::kSrc[col];
      const SkRect r = G.cell(b, 0, col);
      if (col % 2 == 0) c->drawRect(SkRect::MakeLTRB(r.left(), G.y0 - 11, r.right(), G.y0 + TableBox::kRows * G.rh), fill(white(.028f)));
      text(c, a, kShort[src], r.centerX(), G.y0 - 3, withAlpha(sourceColor(src), sourceUsed(a.s, src) ? 1 : .6f), 7, 1, sourceUsed(a.s, src));
    }
    for (int row = 0; row < TableBox::kRows; ++row) {
      const int tgt = TableBox::kTgt[b][row];
      if (!tgt) continue;
      const float y = G.y0 + row * G.rh;
      bool moved = false;
      for (int s = 1; s < kBallisticSources; ++s) moved = moved || sum[s][tgt] != 0;
      hline(c, y, G.left(b), G.left(b) + TableBox::kName + G.cols * G.cw, stroke(white(.06f), 1));
      text(c, a, kTargets[tgt], G.left(b) + 2, y + G.rh / 2 + 2.8f, white(moved ? .95f : .45f), 8, 0, moved);
      for (int col = 0; col < G.cols; ++col) {
        const int src = TableBox::kSrc[col];
        const double v = clampd(sum[src][tgt], -1, 1);
        if (v == 0) continue;
        const SkRect r = G.cell(b, row, col).makeInset(1, .8f);
        const SkColor hue = sourceColor(src);
        c->drawRect(r, fill(withAlpha(hue, .1f + .35f * (float)std::fabs(v))));
        const float mid = r.centerY(), to = mid - (float)v * r.height() / 2;
        c->drawRect(SkRect::MakeLTRB(r.left(), std::min(mid, to) - .5f, r.right(), std::max(mid, to) + .5f), fill(hue));
      }
    }
  }
}
void matrixViews(SkCanvas* c, SkSize z, const PicArgs& a) {
  const bool list = lists().count(a.s.id) > 0;
  for (int i = 0; i < 2; ++i) {
    const SkRect r = viewCell(z, i);
    const bool on = (i == 1) == list;
    c->drawRect(r, fill(on ? withAlpha(kAmber, .3f) : white(.06f)));
    text(c, a, i ? "List" : "Table", r.centerX(), r.centerY() + 3, on ? white(.95f) : white(.45f), 8, 1, on);
  }
}
void listPaint(SkCanvas* c, SkSize z, const PicArgs& a, float live) {
  MatrixBox G(z);
  text(c, a, "Matrix", 8, 12, kAmber, 10, 0, true);
  text(c, a, "source \xE2\x96\xB8 target \xC2\xB7 drag a bar for how far \xC2\xB7 right-click clears a link", 56, 12, white(.35f), 7.5f);
  for (int k = 0; k < 16; ++k) {
    const Link l = linkOf(a.s, k);
    const bool on = l.s && l.t;
    const float y = G.top(k) + G.rh - 4.5f;
    const SkColor col = sourceColor(l.s);
    if (k % 2 == 0) c->drawRect(SkRect::MakeXYWH(G.left(k), G.top(k), G.cw - 8, G.rh), fill(white(.025f)));
    text(c, a, std::to_string(k + 1), G.left(k) + 11, y, white(.25f), 7.5f, 2);
    text(c, a, l.s ? kSources[l.s] : "+ source", G.src(k).left() + 2, y, l.s ? col : white(.25f), 8.5f, 0, l.s != 0);
    text(c, a, "\xE2\x96\xB8", G.tgt(k).left() - 9, y, white(on ? .5f : .18f), 8);
    text(c, a, l.t ? kTargets[l.t] : "target", G.tgt(k).left() + 2, y, l.t ? white(.85f) : white(.25f), 8.5f);
    const SkRect b = G.bar(k);
    c->drawRect(b, fill(wellGround(kWell)));
    vline(c, b.centerX(), b.top() - 1, b.bottom() + 1, stroke(white(.25f), 1));
    if (!on || l.a == 0) continue;
    // the amount as a burst of tracer rounds from the middle
    const float x1 = b.centerX() + (float)l.a * b.width() / 2;
    c->drawRect(SkRect::MakeLTRB(std::min(b.centerX(), x1), b.top() + 2, std::max(b.centerX(), x1), b.bottom() - 2), fill(withAlpha(col, .3f + .25f * live)));
    c->drawLine(b.centerX(), b.centerY(), x1, b.centerY(), stroke(withAlpha(col, .95f), 2, true, 5, 3));
    c->drawCircle(x1, b.centerY(), 2.2f, fill(SK_ColorWHITE));
  }
}
void matrixPaint(SkCanvas* c, SkSize z, const PicArgs& a, float live) {
  if (lists().count(a.s.id)) listPaint(c, z, a, live); else tablePaint(c, z, a);
  if (!a.thumb) matrixViews(c, z, a);
}
// what a cell says about itself
std::string cellText(const DeviceState& s, int src, int tgt) {
  const int k = linkAt(s, src, tgt, false);
  const std::string name = std::string(kSources[src]) + " \xE2\x96\xB8 " + kTargets[tgt];
  if (k >= 0) return name + fmt(" %+.0f %%", linkOf(s, k).a * 100) + " \xC2\xB7 Drag up or down \xC2\xB7 Right-click: clear";
  return name + (linkAt(s, src, tgt, true) < 0 ? " \xC2\xB7 all 16 links are taken: right-click one to clear it" : " \xC2\xB7 Drag up or down");
}
bool cellClear(DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  int src, tgt;
  SkRect r;
  if (!TableBox(z, s).at(p, src, tgt, r)) return false;
  for (int k = 0; k < 16; ++k)
    if (const Link l = linkOf(s, k); l.s == src && l.t == tgt)
      for (const char* q : {"ms", "mt", "ma"}) {
        s.v[q + std::to_string(k)] = 0;
        keys.push_back(q + std::to_string(k));
      }
  if (keys.empty()) return false;
  s.preset.clear();
  return true;
}
bool matrixPress(const DeviceDef&, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {
  if (!lists().count(s.id)) {
    int src, tgt;
    SkRect r;
    if (!TableBox(z, s).at(p, src, tgt, r)) return false;
    const int k = linkAt(s, src, tgt, true);
    if (k < 0) return false;
    const Link l = linkOf(s, k);
    const double from = l.s == src && l.t == tgt ? l.a : 0;
    const std::string n = std::to_string(k), ks = "ms" + n, kt = "mt" + n, ka = "ma" + n;
    held = handle("cell", r.centerX(), r.centerY(), sourceColor(src), std::string(kSources[src]) + " \xE2\x96\xB8 " + kTargets[tgt], {ks, kt, ka}, [=, y0 = p.y()](DeviceState& s, SkPoint q, SkPoint) {
      double a = clampd(from + (y0 - q.y()) / 90, -1, 1);
      if (std::fabs(a) < .02) a = 0;
      a = std::round(a * 100) / 100;
      s.v[ks] = a == 0 ? 0 : src;  // back at the middle the link is free again
      s.v[kt] = a == 0 ? 0 : tgt;
      s.v[ka] = a;
    });
    held.now = true;  // from the pointer, not from the cell's middle
    return true;
  }
  MatrixBox G(z);
  const int k = G.row(p);
  if (k < 0) return false;
  const SkRect b = G.bar(k).makeOutset(3, 4);
  const Link l = linkOf(s, k);
  if (!b.contains(p.x(), p.y()) || !l.s || !l.t) return false;
  const std::string key = "ma" + std::to_string(k);
  const SkRect bar = G.bar(k);
  held = handle(key, p.x(), bar.centerY(), sourceColor(l.s), std::string(kSources[l.s]) + " \xE2\x96\xB8 " + kTargets[l.t], {key}, [bar, key](DeviceState& s, SkPoint q, SkPoint) {
    double a = clampd((q.x() - bar.centerX()) / (bar.width() / 2), -1, 1);
    if (std::fabs(a) < .04) a = 0;
    s.v[key] = std::round(a * 100) / 100;
  });
  held.now = true;
  return true;
}
bool matrixTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  for (int i = 0; i < 2; ++i)
    if (viewCell(z, i).makeOutset(1, 4).contains(p.x(), p.y())) {
      if (i) lists().insert(s.id); else lists().erase(s.id);
      return true;
    }
  if (!lists().count(s.id)) return false;
  MatrixBox G(z);
  const int k = G.row(p);
  if (k < 0) return false;
  (void)s;
  if (p.x() < G.tgt(k).left() - 12) keys = {"menu:ms" + std::to_string(k)};
  else if (p.x() < G.bar(k).left() - 3) keys = {"menu:mt" + std::to_string(k)};
  else return false;
  return true;
}
bool matrixRight(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  if (!lists().count(s.id)) return cellClear(s, z, p, keys);
  MatrixBox G(z);
  const int k = G.row(p);
  if (k < 0) return false;
  const Link l = linkOf(s, k);
  if (!l.s && !l.t && l.a == 0) return false;
  for (const char* q : {"ms", "mt", "ma"}) {
    s.v[q + std::to_string(k)] = 0;
    keys.push_back(q + std::to_string(k));
  }
  s.preset.clear();
  return true;
}

// ------------------------------------------------------------------------------------------------- the effects: what happens after the hit
struct FxBox {
  SkRect dist, cho, echo, rev;
  float y0 = 30, y1;
  explicit FxBox(SkSize z) : y1(z.height() - 16) {
    const float w = z.width() - 16 - 26;
    dist = SkRect::MakeLTRB(8, y0, 8 + w * .2f, y1);
    cho = SkRect::MakeLTRB(dist.right() + 10, y0, dist.right() + 10 + w * .2f, y1);
    echo = SkRect::MakeLTRB(cho.right() + 10, y0, cho.right() + 10 + w * .3f, y1);
    rev = SkRect::MakeLTRB(echo.right() + 10, y0, z.width() - 34, y1);
  }
};
double distOf(int t, double x, double d) {
  switch (t) {
    case 1: return std::tanh(x + .15) - std::tanh(.15);
    case 2: return std::max(-1.0, std::min(1.0, x));
    case 3: { double y = x; for (int k = 0; k < 4 && (y > 1 || y < -1); k++) { if (y > 1) y = 2 - y; else if (y < -1) y = -2 - y; } return y; }
    case 4: { const double b = std::pow(2.0, std::max(2.0, 10 - d * 8)); return std::round(x / (1 + d * 30) * b) / b; }
    case 5: return std::tanh(std::fabs(x) * 1.2 - .3) * (x > 0 ? 1 : x < 0 ? -1 : 0) * .9 + std::tanh(x) * .3;
    case 6: return std::sin(x * 1.3);
    default: return x;
  }
}
double echoSeconds(const V& v) { return flag(v, "dly", true) ? 60 / (picTempo() * kSyn[pick(v, "dli", 7, 0, 11)]) : clampd(v("dlt", .3), .01, 2); }
float echoStep(const FxBox& G, double sec) { return 12 + (G.echo.width() - 30) * .45f * (float)std::min(1., sec / 1.); }
void fxPaint(SkCanvas* c, SkSize z, const PicArgs& a, float live) {
  V v{a.d, a.s};
  FxBox G(z);
  for (const SkRect& r : {G.dist, G.cho, G.echo, G.rev}) {
    c->drawRect(r, fill(wellGround(0xff0b0c11)));
    ground(c, r.left(), r.right(), r.bottom() + 2, 6);
  }
  // the distortion: what goes in (left to right) against what comes out
  const int dt = pick(v, "dt", 0, 0, 6);
  const double dd = clampd(v("dd", .3), 0, 1), dk = 1 + dd * dd * 30, cmp = 1 / (1 + dd * .7);
  hline(c, G.dist.centerY(), G.dist.left(), G.dist.right(), stroke(white(.07f), 1));
  vline(c, G.dist.centerX(), G.dist.top(), G.dist.bottom(), stroke(white(.07f), 1));
  SkPathBuilder p;
  for (int k = 0; k <= 60; ++k) {
    const double x = k / 30. - 1, y = dt ? clampd(distOf(dt, x * dk, dd) * cmp * (dt == 4 ? 1 + dd * 30 : 1), -1.2, 1.2) : x;
    const float X = G.dist.left() + G.dist.width() * k / 60, Y = G.dist.centerY() - (float)y * G.dist.height() * .4f;
    if (k) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  glow(c, p.detach(), withAlpha(kHotA, dt ? .6f + .4f * live : .35f), 1.6f);
  text(c, a, std::string("Distortion \xC2\xB7 ") + kDists[dt] + kDown, G.dist.left(), 12, withAlpha(kHotA, dt ? 1 : .5f), 9.5f, 0, true);
  // the chorus: two lines that sway against each other
  const double cm = clampd(v("cm", 0), 0, 1), cd = clampd(v("cd", .5), 0, 1), cr = clampd(v("cr", .4), .05, 4);
  for (int ch = 0; ch < 2; ++ch) {
    SkPathBuilder q;
    for (int k = 0; k <= 50; ++k) {
      const float X = G.cho.left() + G.cho.width() * k / 50;
      const float Y = G.cho.centerY() + (ch ? 9.f : -9.f) - (float)(std::sin(2 * kPi * (k / 50. * (1 + cr) + ch * .27)) * cd) * G.cho.height() * .2f;
      if (k) q.lineTo(X, Y); else q.moveTo(X, Y);
    }
    c->drawPath(q.detach(), stroke(withAlpha(kSteel, cm > 0 ? .35f + .65f * (float)cm : .22f), 1.4f));
  }
  text(c, a, "Chorus", G.cho.left(), 12, withAlpha(kSteel, cm > 0 ? 1 : .5f), 9.5f, 0, true);
  text(c, a, pct(cm * 100), G.cho.right(), 12, white(.4f), 8, 2);
  // the echo: ricochets, each lower than the one before
  const double dm = clampd(v("dlm", 0), 0, 1), fb = clampd(v("dlf", .35), 0, .95), sec = echoSeconds(v);
  const bool ping = flag(v, "dlp", true);
  const float step = echoStep(G, sec), base = G.echo.bottom();
  float x = G.echo.left() + 6;
  double h = 1;
  for (int k = 0; k < 12 && x + step < G.echo.right() + 1; ++k, x += step, h *= fb) {
    const float top = G.echo.height() * .82f * (float)(h * std::max(.3, dm));
    SkPathBuilder arc;
    arc.moveTo(x, base);
    for (int j = 1; j <= 10; ++j) { const float u = j / 10.f; arc.lineTo(x + step * u, base - top * 4 * u * (1 - u)); }
    const SkColor col = ping && k % 2 ? kSteel : kAmber;
    c->drawPath(arc.detach(), stroke(withAlpha(col, dm > 0 ? (float)(.3 + .7 * h) : .2f), 1.4f));
    if (dm > 0) impact(c, x + step, base, col, (float)(.25 + .6 * h), 4);
    if (h < .04) break;
  }
  text(c, a, "Echo", G.echo.left(), 12, withAlpha(kAmber, dm > 0 ? 1 : .5f), 9.5f, 0, true);
  text(c, a, (flag(v, "dly", true) ? std::string(kDivs[pick(v, "dli", 7, 0, 11)]) + kDown : msText(sec)) + (ping ? " \xC2\xB7 ping-pong" : ""), G.echo.left() + 34, 12, white(.4f), 8);
  // the reverb: the dust that hangs and settles
  const double rm = clampd(v("rvm", 0), 0, 1), rs = clampd(v("rvs", .5), 0, 1), t60 = .4 + rs * rs * 7;
  uint32_t seed = 99;
  for (int k = 0; k < 150; ++k) {
    seed = seed * 1664525u + 1013904223u;
    const float u = (seed >> 8) / 16777216.f;
    seed = seed * 1664525u + 1013904223u;
    const float w = (seed >> 8) / 16777216.f;
    const double t = u * 7.4, lvl = std::pow(10., -3 * t / t60);
    if (w > lvl) continue;
    c->drawCircle(G.rev.left() + 3 + u * (G.rev.width() - 6), G.rev.bottom() - 2 - w * (G.rev.height() - 6) * (float)std::max(.3, rm), .9f, fill(withAlpha(kGrey, rm > 0 ? (float)(.25 + .6 * lvl) : .14f)));
  }
  text(c, a, "Reverb", G.rev.left(), 12, withAlpha(kGrey, rm > 0 ? 1 : .5f), 9.5f, 0, true);
  text(c, a, fmt("%.1f s", t60), G.rev.left() + 44, 12, white(.4f), 8);
}
void fxHandles(const DeviceDef& d, const DeviceState& s, SkSize z, std::vector<PicHandle>& out) {
  V v{d, s};
  FxBox G(z);
  const double dd = clampd(v("dd", .3), 0, 1), cm = clampd(v("cm", 0), 0, 1), dm = clampd(v("dlm", 0), 0, 1), fb = clampd(v("dlf", .35), 0, .95);
  const double rm = clampd(v("rvm", 0), 0, 1), rs = clampd(v("rvs", .5), 0, 1), sec = echoSeconds(v);
  const float y0 = G.y0 + 4, y1 = G.y1 - 2, hh = y1 - y0;
  out.push_back(handle("dd", G.dist.right() - 6, y1 - (float)dd * hh, kHotA, "Distortion drive " + pct(dd * 100), {"dd"},
                       [y0, y1](DeviceState& s, SkPoint p, SkPoint) { s.v["dd"] = clampd((y1 - p.y()) / (y1 - y0), 0, 1); }));
  out.push_back(handle("cm", G.cho.right() - 6, y1 - (float)cm * hh, kSteel, "Chorus " + pct(cm * 100), {"cm"},
                       [y0, y1](DeviceState& s, SkPoint p, SkPoint) { s.v["cm"] = clampd((y1 - p.y()) / (y1 - y0), 0, 1); }));
  const float step = echoStep(G, sec), ex = G.echo.left() + 6, top = G.echo.height() * .82f;
  const bool synced = flag(v, "dly", true);
  const float ew = G.echo.width();
  out.push_back(handle("dlm", ex + step * .5f, G.echo.bottom() - top * (float)std::max(.3, dm), kAmber, "Echo " + pct(dm * 100) + (synced ? "" : " \xC2\xB7 " + msText(sec)),
                       synced ? std::vector<std::string>{"dlm"} : std::vector<std::string>{"dlm", "dlt"}, [G, top, ex, ew, synced](DeviceState& s, SkPoint p, SkPoint) {
                         const double m = (G.echo.bottom() - p.y()) / top;
                         s.v["dlm"] = m < .31 ? 0 : clampd(m, 0, 1);
                         if (!synced) s.v["dlt"] = clampd(((p.x() - ex) * 2 - 12) / ((ew - 30) * .45), .01, 2);
                       }));
  out.push_back(handle("dlf", ex + step * 1.5f, G.echo.bottom() - top * (float)(fb * std::max(.3, dm)), kSteel, "Echo feedback " + pct(fb * 100), {"dlf"},
                       [G, top, dm](DeviceState& s, SkPoint p, SkPoint) { s.v["dlf"] = clampd((G.echo.bottom() - p.y()) / (top * std::max(.3, dm)), 0, .95); }));
  out.back().look = PicHandle::Ring;
  const SkRect rv = G.rev;
  out.push_back(handle("rvm", rv.left() + 6 + (float)rs * (rv.width() - 12), rv.bottom() - 2 - (float)std::max(.3, rm) * (rv.height() - 6), kGrey,
                       "Reverb " + pct(rm * 100) + " \xC2\xB7 size " + pct(rs * 100), {"rvm", "rvs"}, [rv](DeviceState& s, SkPoint p, SkPoint) {
                         const double m = (rv.bottom() - 2 - p.y()) / (rv.height() - 6);
                         s.v["rvm"] = m < .31 ? 0 : clampd(m, 0, 1);
                         s.v["rvs"] = clampd((p.x() - rv.left() - 6) / (rv.width() - 12), 0, 1);
                       }));
}
void fxMove(SkCanvas* c, SkSize z, const PicArgs& a) {
  V v{a.d, a.s};
  FxBox G(z);
  const double dm = clampd(v("dlm", 0), 0, 1), fb = clampd(v("dlf", .35), 0, .95), sec = echoSeconds(v);
  if (dm <= 0) return;
  // every note's round bounces along the ricochets in the echo's own time
  const float step = echoStep(G, sec), base = G.echo.bottom(), ex = G.echo.left() + 6;
  int shown = 0;
  for (auto it = a.heard->notes.rbegin(); it != a.heard->notes.rend() && shown < 4; ++it, ++shown) {
    const double t = a.heard->age(*it) / sec;
    const int k = (int)t;
    if (t < 0 || k >= 12 || ex + step * (k + 1) > G.echo.right() + 1) continue;
    const double h = std::pow(fb, k);
    if (h < .04) continue;
    const float u = (float)(t - k), top = G.echo.height() * .82f * (float)(h * std::max(.3, dm));
    auto at = [&](float q) { return SkPoint{ex + step * (k + q), base - top * 4 * q * (1 - q)}; };
    tracer(c, at(u), at(std::max(0.f, u - .12f)), flag(v, "dlp", true) && k % 2 ? kSteel : kAmber, (float)(.4 + .6 * h));
  }
}

// ------------------------------------------------------------------------------------------------- all of it
int tabOf(const DeviceState& s, bool thumb) {
  if (thumb) return kA;
  auto it = tabs().find(s.id);
  return it == tabs().end() ? kA : std::clamp(it->second, 0, (int)kFx);
}
void frame(SkCanvas* c, SkSize z) {  // the corners of a sight around every picture
  const float m = 3, l = 7;
  const SkPaint p = stroke(white(.14f), 1);
  for (int i = 0; i < 4; ++i) {
    if (i == 1) continue;  // the top right corner belongs to the show / hide button
    const float x = i % 2 ? z.width() - m : m, y = i < 2 ? m : z.height() - m, sx = i % 2 ? -1.f : 1.f, sy = i < 2 ? 1.f : -1.f;
    c->drawLine(x, y, x + sx * l, y, p);
    c->drawLine(x, y, x, y + sy * l, p);
  }
}
void ballisticPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& ui) {
  if (!a.thumb) frame(c, z);
  switch (tabOf(a.s, a.thumb)) {
    case kA:
    case kB: oscPaints(c, z, a); break;
    case kMix: mixPaint(c, z, a, 0); break;
    case kFilter: filterPaint(c, z, a); break;
    case kEnv: envPaint(c, z, a); break;
    case kLfo: lfoPaint(c, z, a); break;
    case kPlan: planPaint(c, z, a); break;
    case kMatrix: matrixPaint(c, z, a, 0); break;
    case kFx: fxPaint(c, z, a, 0); break;
  }
  const int tab = tabOf(a.s, a.thumb);
  if (!a.thumb && (tab == kA || tab == kB))
    eachOsc(a.s, [&](int osc, int half) {
      if (!ui.busy[osc]) return;  // a sound is on its way to becoming a cast
      const SkRect s = OscBox(z, false, half).stack, r = SkRect::MakeXYWH(s.centerX() - 42, s.centerY() - 11, 84, 22);
      c->drawRect(r, fill(flatPage(0xf00b0c11)));
      c->drawRect(r, stroke(osc ? kSteel : kAmber, 1));
      text(c, a, "Listening\xE2\x80\xA6", r.centerX(), r.centerY() + 3.5f, white(.9f), 9.5f, 1, true);
    });
}
void ballisticHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  switch (tabOf(s, false)) {
    case kA:
    case kB: eachOsc(s, [&](int osc, int half) { oscHandles(d, s, z, osc, half, o); }); break;
    case kMix: mixHandles(d, s, z, o); break;
    case kFilter: filterHandles(d, s, z, o); break;
    case kEnv: envHandles(d, s, z, o); break;
    case kLfo: lfoHandles(d, s, z, o); break;
    case kPlan: planHandles(d, s, z, o); break;
    case kMatrix: break;
    case kFx: fxHandles(d, s, z, o); break;
  }
}
void ballisticMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const float l = (float)a.heard->env(v("a1", .003), v("d1", .3), v("s1", .8), v("r1", .15));
  switch (tabOf(a.s, false)) {
    case kA:
    case kB: eachOsc(a.s, [&](int osc, int half) { oscMove(c, z, a, osc, half); }); break;
    case kMix: {
      MixBox G(z);
      for (int i = 0; i < 4; ++i) {
        const double lv = clampd(v(kMixKeys[i], kMixDef[i]), 0, 1);
        if (lv > 0) c->drawRect(SkRect::MakeLTRB(G.x[i] - G.w / 2, G.y1 - (float)(lv * l) * (G.y1 - G.y0), G.x[i] + G.w / 2, G.y1), fill(withAlpha(kMixCols[i], .5f)));
      }
      shock(c, *a.heard, G.x[0], G.y1, 30, kAmber);
      break;
    }
    case kFilter: filterMove(c, z, a); break;
    case kEnv: envMove(c, z, a); break;
    case kLfo: lfoMove(c, z, a); break;
    case kPlan: planMove(c, z, a); break;
    case kMatrix: break;
    case kFx: fxMove(c, z, a); break;
  }
}
double ballisticTail(const DeviceDef& d, const DeviceState& s) {
  V v{d, s};
  double t = v("r1", .15) + .15;
  if (v("dlm", 0) > 0) t = std::max(t, 2.5);
  if (v("rvm", 0) > 0) t = std::max(t, 1.5);
  return clampd(t, .3, 5);
}
// a click on a name opens its list
bool ballisticTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  V v{d, s};
  const int tab = tabOf(s, false);
  auto menu = [&](const char* k) { keys = {std::string("menu:") + k}; return true; };
  if (tab == kMatrix) return matrixTap(d, s, z, p, keys);
  if (tab == kMix) {
    MixBox G(z);
    for (int i = 0; i < 4; ++i)
      if (G.chip(i, z.height()).makeOutset(2, 3).contains(p.x(), p.y())) {
        s.s[kMixTo[i]] = flag(v, kMixTo[i], kMixToDef[i]) ? "0" : "1";
        s.preset.clear();
        keys = {std::string("c:") + kMixTo[i]};
        return true;
      }
    if (p.y() < 26 || G.sub.contains(p.x(), p.y()) || G.noise.contains(p.x(), p.y())) {
      if (p.x() >= G.sub.left() && p.x() < G.sub.right() + 6) return menu("sw");
      if (p.x() >= G.noise.left()) return menu("nt");
    }
    return false;
  }
  if (tab == kA || tab == kB) {
    const Spot at = spotOf(d, s, z, p);
    const bool cast = at.q.cast;
    StackView w = viewOf(s);
    const OscBox H = w.both ? OscBox(z, false, 1) : at.G;  // the switches stand at the right end, for both
    for (int i : {0, 1, 2, 3})
      if ((i != 2 || anyCast(v, w.both, tab)) && H.cell(i).makeOutset(1, 4).contains(p.x(), p.y())) {
        if (i < 2) w.three = i == 1; else if (i == 2) w.level = !w.level; else w.both = !w.both;
        setView(s.id, w);
        return true;
      }
    if (p.y() <= 20 && p.x() < at.G.x0 + 190 && p.x() < H.cell(anyCast(v, w.both, tab) ? 2 : 3).left() - 4) return menu(cast ? at.osc ? "bcn" : "acn" : at.osc ? "bw" : "aw");
    if (!w.both && p.y() <= 26 && std::fabs(p.x() - at.G.sx) < at.G.sr) return menu(at.osc ? "bwm" : "awm");
    if (!w.both || at.osc == tab) return false;
    keys = {at.osc ? "tab:1" : "tab:0"};  // a click on the other one: its controls
    return true;
  }
  if (p.y() > 26) return false;
  if (tab == kFilter) {
    if (p.x() < 126) return menu("ft");
  } else if (tab == kLfo) {
    LfoBox G(z);
    const int i = p.x() >= G.left(1) - 8 ? 1 : 0;
    const bool synced = flag(v, i ? "l2y" : "l1y", false) && !flag(v, i ? "l2h" : "l1h", false);
    if (p.y() > 14 && synced && p.x() < G.left(i) + 70) return menu(i ? "l2i" : "l1i");
    if (p.y() <= 14 && p.x() < G.left(i) + 120) return menu(i ? "l2s" : "l1s");
  } else if (tab == kPlan) {
    if (p.y() > 14 && p.x() < 80 && flag(v, "mgy", false)) return menu("mgi");
  } else if (tab == kFx) {
    FxBox G(z);
    if (p.x() < G.dist.right() + 4) return menu("dt");
    if (p.x() >= G.echo.left() + 30 && p.x() < G.echo.right() && flag(v, "dly", true)) return menu("dli");
  }
  return false;
}
// the room of the stack: a drag there turns it; its rail with the numbers slides through the waves instead
enum Part { kNone, kRoom, kRail, kPlace, kLevel };
Part partAt(const DeviceState& s, SkSize z, SkPoint p, Spot* found = nullptr) {
  const int tab = tabOf(s, false);
  const DeviceDef* d = tab == kA || tab == kB ? Catalog::get().inst("venom") : nullptr;
  if (!d) return kNone;
  const Spot at = spotOf(*d, s, z, p);
  if (found) *found = at;
  const OscBox& G = at.G;
  if (G.level.makeOutset(2, 1).contains(p.x(), p.y())) return kLevel;
  if (!at.q.through && G.place.makeOutset(2, 2).contains(p.x(), p.y())) return kPlace;
  const StackView w = viewOf(s);
  if (!w.three) return kNone;
  if (!at.q.through && StackRoom(G.stack, w).byRail(p)) return kRail;
  return p.x() > G.x0 - 8 && p.x() < G.stack.right() + 4 && p.y() > G.stack.top() && p.y() < G.stack.bottom() + 4 ? kRoom : kNone;
}
const char* ballisticTurns(const DeviceState& s, SkSize z, SkPoint p) { return partAt(s, z, p) == kRoom ? "Drag: turn the waves \xC2\xB7 Shift: fine \xC2\xB7 Double-click: the usual view" : nullptr; }
const char* ballisticSlides(const DeviceState& s, SkSize z, SkPoint p) {
  if (tabOf(s, false) == kMatrix) {
    static std::string said;
    int src, tgt;
    SkRect r;
    if (lists().count(s.id) || !TableBox(z, s).at(p, src, tgt, r)) return nullptr;
    return (said = cellText(s, src, tgt)).c_str();
  }
  switch (partAt(s, z, p)) {
    case kRail:
    case kPlace: return "Slide: move through the wavetable \xC2\xB7 Shift: fine \xC2\xB7 Double-click: back to its start value";
    case kLevel: return "Slide: how loud this wavetable is \xC2\xB7 Shift: fine \xC2\xB7 Double-click: back to its start value";
    default: return nullptr;
  }
}
bool ballisticPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {
  Spot at;
  const Part part = partAt(s, z, p, &at);
  if (part == kRoom) {
    held = handle("turn", p.x(), p.y(), SK_ColorWHITE, "", {}, [from = viewOf(s)](DeviceState& s, SkPoint, SkPoint d) { setView(s.id, StackView::turned(from, d)); });
    held.view = held.click = true;  // without a pull it is a click: the other wavetable's controls
    return true;
  }
  if (part != kNone) {
    held = part == kRail ? railHandle(at, viewOf(s)) : part == kPlace ? placeHandle(at) : levelHandle(at, V{d, s});
    held.now = true;
    return true;
  }
  return tabOf(s, false) == kMatrix && matrixPress(d, s, z, p, held);
}
bool ballisticRight(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) { return tabOf(s, false) == kMatrix && matrixRight(d, s, z, p, keys); }
bool ballisticTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  Spot at;
  const Part part = partAt(s, z, p, &at);
  if (part == kRoom) {
    StackView w = viewOf(s);
    w.back();
    setView(s.id, w);
    return true;
  }
  if (part != kNone) {  // a slider goes back to where it starts
    const std::string k = std::string(at.osc ? "b" : "a") + (part == kLevel ? "l" : "p");
    if (const ParamDef* q = d.param(k)) s.v[k] = q->def;
    s.preset.clear();
    keys = {k};
    return true;
  }
  if (tabOf(s, false) == kMatrix) return !lists().count(s.id) && cellClear(s, z, p, keys);
  return tabOf(s, false) == kPlan && planTwice(d, s, z, p, keys);
}
}  // namespace

void setPicTab(const std::string& deviceId, int tab) {
  auto& m = tabs();
  if (m.size() > 400) m.clear();
  m[deviceId] = tab;
}
int picTab(const std::string& deviceId) {
  auto it = tabs().find(deviceId);
  return it == tabs().end() ? 0 : it->second;
}
int wavetableOf(const std::string& key) {
  static const char* const kOf[] = {"p", "l", "wa", "cb", "ce", "cj", "cz"};
  if (key.size() > 1 && (key[0] == 'a' || key[0] == 'b'))
    for (const char* k : kOf) if (key.compare(1, std::string::npos, k) == 0) return key[0] == 'b';
  return -1;
}
StackView picView(const std::string& deviceId) {
  auto it = views().find(deviceId);
  return it == views().end() ? StackView{} : it->second;
}
void setPicView(const std::string& deviceId, const StackView& v) { setView(deviceId, v); }
const char* ballisticSource(int i) { return i >= 0 && i < kBallisticSources ? kSources[i] : ""; }
const char* ballisticTarget(int i) { return i >= 0 && i < kBallisticTargets ? kTargets[i] : ""; }

void addPics6(std::map<std::string, InstPic>& o) {
  InstPic& p = o["venom"];
  p.width = 580;
  p.paint = ballisticPaint;
  p.handles = ballisticHandles;
  p.hearPitch = 60;
  p.move = ballisticMove;
  p.tail = ballisticTail;
  p.tap = ballisticTap;
  p.press = ballisticPress;
  p.right = ballisticRight;
  p.twice = ballisticTwice;
  p.turns = ballisticTurns;
  p.slides = ballisticSlides;
}

}  // namespace fn::dev
