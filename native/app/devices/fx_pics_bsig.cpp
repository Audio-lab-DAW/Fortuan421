// Fortuan Native: Bad Signal's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics9.cpp).
// An old television with its test card, and five sliders under it, one for each fault (engine/core/dev_bsig.h). The card suffers
// what the sound suffers: blocks where the codec leaves bands out, a black strip where a packet is gone, the picture thrown back
// while the disc jumps, snow and a pale ghost where the station fades. With the crusher on, the screen shows a wave as the converter
// makes it, and the sixteenths of the bar on which it is heard. "Hold still" keeps the faults of the bar that sounds.
#include <algorithm>
#include <cmath>
#include <map>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kParts = 5, kCols = 7;
constexpr const char* kKey[kParts] = {"crush", "squeeze", "lost", "jump", "recep"};
constexpr const char* kName[kParts] = {"Crush", "Squeeze", "Lost", "Jump", "Reception"};
constexpr SkColor kCard[kCols] = {0xffe8e9eb, 0xfff2c43d, 0xff3fd0d6, 0xff41c98b, 0xffee6bb5, 0xfff0565b, 0xff4a8dfa};  // colour: a television's test card
constexpr SkColor kFoot[kCols] = {0xff1d2b63, 0xffe8e9eb, 0xff4a226b, 0xff17181b, 0xff0e0f11, 0xff26282c, 0xff17181b};  // colour: a television's test card

std::map<std::string, int>& barNow() { static std::map<std::string, int> m; return m; }  // by the device's id: the bar it was in at the last report

struct Tv {
  SkRect screen;
  float L = 12, R, y;  // the sliders' row
  double part[kParts];
  int hold, kind, dith, comes;
  double clock, hop, flips;
  Tv(const DeviceDef& d, const DeviceState& st, SkSize z) {
    V v{d, st};
    static constexpr double kDef[kParts] = {0, 60, 25, 20, 85};
    for (int k = 0; k < kParts; ++k) part[k] = clampd(v(kKey[k], kDef[k]), 0, 100) / 100;
    hold = (int)std::lround(clampd(v("hold"), 0, 64));
    auto pick = [&](const char* k, std::initializer_list<const char*> l) { const auto at = st.s.find(k); int i = 0; if (at != st.s.end()) for (const char* q : l) { if (at->second == q) return i; ++i; } return 0; };
    kind = pick("kind", {"stairs", "phone", "cart", "onebit", "wrong"});
    dith = pick("dith", {"plain", "noise", "up", "pattern"});
    comes = pick("comes", {"always", "hits", "after", "off", "luck"});
    clock = clampd(v("clock", 8000), 500, 24000);
    hop = clampd(v("hop"), 0, 100) / 100;
    flips = clampd(v("flips"), 0, 100) / 100;
    R = z.width() - 12;
    y = z.height() - 14;
    screen = SkRect::MakeLTRB(L + 4, 32, R - 4, z.height() - 46);
  }
  float col() const { return (R - L) / kParts; }
  float x0(int k) const { return L + col() * (float)k + 6; }
  float x1(int k) const { return L + col() * (float)(k + 1) - 8; }
  float x(int k) const { return x0(k) + (x1(k) - x0(k)) * (float)part[k]; }
  static SkRect button() { return SkRect::MakeLTRB(10, 5, 96, 24); }
};
uint32_t dice(uint32_t a, uint32_t b) { a = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; a ^= a >> 15; a *= 0x2C1B3C6Du; return a ^ a >> 13; }
double toss(uint32_t a, uint32_t b) { return (dice(a, b) >> 8) / 16777216.; }

// what the card shows: how coarse, which of 32 bands are left out, a gap, how often thrown back, how weak the station
struct Faults { double coarse = 0, weak = 0; const float* bands = nullptr; bool gap = false; int turn = 0; uint32_t now = 1; };

void card(SkCanvas* c, const PicArgs& a, const Tv& T, const Faults& F) {
  const SkRect s = T.screen;
  const float w = s.width() / kCols, foot = s.top() + s.height() * .74f;
  SkAutoCanvasRestore back(c, true);
  c->clipRRect(cornered(s, 6), true);
  const float shift = F.turn > 0 ? -10.f * (float)((F.turn - 1) % 3 + 1) : 0;
  const SkColor grey = SkColorSetRGB(0x80, 0x82, 0x88);  // colour: a station without colour
  for (int i = -1; i <= kCols; ++i) {
    const int q = (i + kCols) % kCols;
    const float x = s.left() + w * (float)i - shift;
    c->drawRect(SkRect::MakeLTRB(x, s.top(), x + w + 1, foot), fill(ui::mix(grey, kCard[q], .75f * (float)F.weak)));
    c->drawRect(SkRect::MakeLTRB(x, foot, x + w + 1, s.bottom()), fill(ui::mix(grey, kFoot[q], .4f * (float)F.weak)));
  }
  // the codec: 32 bands from left to right, a band that is left out is a stack of blocks
  if (F.coarse > .02) {
    const float b = 5 + 9 * (float)F.coarse;
    const int nx = (int)std::ceil(s.width() / b), ny = (int)std::ceil(s.height() / b);
    for (int i = 0; i < nx; ++i) {
      const bool out = F.bands ? F.bands[std::min(31, i * 32 / nx)] < .5f : toss(77, (uint32_t)i) < F.coarse * .55;
      const double share = out ? .62 : .1 * F.coarse;
      for (int j = 0; j < ny; ++j) {
        const uint32_t h = dice((uint32_t)(i * 97 + j), F.now);
        if ((h >> 8) / 16777216. < share) c->drawRect(SkRect::MakeXYWH(s.left() + b * (float)i, s.top() + b * (float)j, b, b), fill(withAlpha(h & 1 ? kFoot[h % kCols] : kCard[h % kCols], .7f)));
      }
    }
  }
  if (F.weak > .02) {  // the second path's ghost, then snow
    const float x = s.left() + w * 2.f + 14 * (float)F.weak;
    c->drawRect(SkRect::MakeLTRB(x, s.top(), x + 4, foot), fill(white(.3f * (float)F.weak)));
    const int n = (int)(150 * F.weak);
    for (int i = 0; i < n; ++i) {
      const float px = s.left() + s.width() * (float)toss((uint32_t)i, F.now * 3u + 1), py = s.top() + s.height() * (float)toss((uint32_t)i, F.now * 5u + 2), l = 2 + 9 * (float)toss((uint32_t)i, F.now * 7u + 3);
      c->drawRect(SkRect::MakeXYWH(px, py, l, 1.5f), fill(i % 3 ? white(.55f) : withAlpha(SK_ColorBLACK, .5f)));
    }
  }
  if (F.gap) {
    const float m = s.centerY();
    c->drawRect(SkRect::MakeLTRB(s.left(), m - 13, s.right(), m + 13), fill(SK_ColorBLACK));
    text(c, a, "packet lost", s.centerX(), m + 4, SK_ColorWHITE, 11, 1, true);
  }
  if (F.turn > 0) {
    c->drawRect(SkRect::MakeLTRB(s.right() - 50, s.top() + 6, s.right() - 6, s.top() + 23), fill(withAlpha(SK_ColorBLACK, .75f)));
    text(c, a, fmt("back %d", F.turn), s.right() - 28, s.top() + 18, SK_ColorWHITE, 10, 1, true);
  }
}

// a wave as the crusher makes it (engine/core/bad_bits.h, the same steps with a slower clock), and when it is heard; at: the
// sixteenth that sounds (-1: none), loud: how much of the crusher is heard now, lucky: the
// sixteenths that luck picks in this bar
void wave(SkCanvas* c, const PicArgs& a, const Tv& T, int at, float loud, uint32_t lucky) {
  const SkRect s = T.screen;
  const double amt = T.part[0], n = std::max(6., 14 + 14.5 * std::log2(T.clock / 1500));
  const float x0 = s.left() + 10, w = s.width() - 20, foot = s.bottom() - 9, y = (s.top() + foot) / 2 - 3, h = (foot - s.top()) * .36f;
  auto sound = [](double t) { return .86 * std::sin(4 * M_PI * t); };
  SkPath plain;
  for (int i = 0; i <= 80; ++i) { const SkPoint p{x0 + w * (float)i / 80, y - h * (float)sound(i / 80.)}; i ? plain.lineTo(p) : plain.moveTo(p); }
  double e1 = 0, e2 = 0, pred = 0, step = .05;
  int run = 0, last = 0;
  auto crushed = [&](double v, int i) {
    static constexpr double kPat[8] = {0, 4, 2, 6, 1, 5, 3, 7};
    if (T.kind == 1) { const double L = std::pow(2, 6 - 5 * amt), q = std::round(std::log1p(255 * std::fabs(v)) / std::log(256.) * L) / L; return std::copysign((std::pow(256., q) - 1) / 255, v); }
    if (T.kind == 2) { const int N = std::max(1, (int)std::lround(7 * std::pow(1 / 7., 1.1 * amt))), k = std::clamp((int)std::lround((v - pred) / step), -N, N); pred += k * step; const double u = std::abs(k) / (double)N; step = clampd(step * (u > .7 ? 1.55 : u < .4 ? .82 : 1), .05, .6); return pred; }
    if (T.kind == 3) { const int b = v > pred ? 1 : -1; run = b == last ? run + 1 : 0; last = b; step = clampd(run >= 2 ? step * 1.3 : step * .93, .07, .4); pred += b * step; return pred; }
    if (T.kind == 4) { const int k = 1 + (int)std::lround(6 * amt), m = (int)(std::fabs(v) * 127.9), q = (1 << k) - 1; return std::copysign(((m & ~q) | ((m ^ (m >> 1)) & q)) / 127., v); }
    const double L = std::pow(2, 8 - 7.7 * std::pow(amt, .75)), x = T.dith == 2 ? v - (2 * e1 - e2) : v;
    const double d = T.dith == 0 ? 0 : T.dith == 3 ? (kPat[i & 7] + .5) / 8 - .5 : toss(5, (uint32_t)i) + toss(6, (uint32_t)i) - 1, o = std::round(x * L + d) / L;
    if (T.dith == 2) { e2 = e1; e1 = clampd(o - x, -1.5 / L, 1.5 / L); }
    return o;
  };
  SkPath steps;
  int i = 0;
  for (double t = 0; t < 1 && i < 200; ++i) {
    static constexpr double kHop[8] = {1, .5, 2, 1, .667, 1.5, .333, .75};
    const uint32_t k = (uint32_t)(t * 16);
    const double to = std::min(1., t + 1 / std::max(5., n * (toss(8, k) < T.hop ? kHop[(int)(7.99 * toss(9, k))] : 1)));
    double v = crushed(sound(t), i);
    if (toss(10, k) < .8 * T.flips && std::fabs(v) > .02) v = std::copysign((double)((int)(std::min(1., std::fabs(v)) * 127) ^ 32) / 127, v);
    const float py = y - h * (float)clampd(v, -1.2, 1.2);
    i ? steps.lineTo(x0 + w * (float)t, py) : steps.moveTo(x0, py);
    steps.lineTo(x0 + w * (float)to, py);
    t = to;
  }
  c->drawPath(plain, stroke(white(.35f), 1));
  c->drawPath(steps, stroke(ui::mix(a.col, SK_ColorWHITE, .45f * loud), 1.8f));
  for (int k = 0; k < 16; ++k) {
    const bool on = T.comes == 1 ? k % 4 == 0 : T.comes == 2 ? k % 4 != 0 : T.comes == 3 ? k % 4 >= 2 : T.comes == 4 ? (lucky >> k & 1) != 0 : true;
    const SkRect q = SkRect::MakeXYWH(x0 + w / 16 * (float)k, foot - 3, w / 16 - 2, 5);
    c->drawRect(q, fill(k == at ? SK_ColorWHITE : on ? a.col : white(.16f)));
  }
}
// what stands on the screen: the card as the faults leave it, and over it the crusher's wave
void screen(SkCanvas* c, const PicArgs& a, const Tv& T, const Faults& F, int at, float loud, uint32_t lucky = 0x6c8cu) {
  const bool other = T.part[1] > 0 || T.part[2] > 0 || T.part[3] > 0 || T.part[4] < 1;
  if (T.part[0] <= 0 || other) card(c, a, T, F);
  if (T.part[0] <= 0) return;
  c->drawRRect(cornered(T.screen, 6), fill(withAlpha(SkColorSetRGB(0x12, 0x13, 0x16), other ? .78f : 1.f)));  // colour: a screen that is off
  wave(c, a, T, at, loud, lucky);
}

void slider(SkCanvas* c, const PicArgs& a, const Tv& T, int k, float lit) {
  const float y = T.y - 4, x = T.x(k);
  const float from = k == 4 ? x : T.x0(k), to = k == 4 ? T.x1(k) : x;  // Reception is at rest on the right
  text(c, a, kName[k], T.x0(k), y - 10, lit > .02f ? SK_ColorWHITE : white(.6f), 9, 0, true);
  c->drawRect(SkRect::MakeLTRB(T.x0(k), y - 1, T.x1(k), y + 1), fill(white(.18f)));
  if (to > from) c->drawRect(SkRect::MakeLTRB(from, y - 1.5f, to, y + 1.5f), fill(lit > .02f ? ui::mix(SK_ColorWHITE, a.col, .6f * lit) : a.col));
}

void bsigPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Tv T(a.d, a.s, z);
  const SkRect b = Tv::button();
  c->drawRRect(cornered(b, 5), fill(T.hold ? a.col : white(.09f)));
  text(c, a, T.hold ? fmt("Holds bar %d", T.hold) : "Hold still", b.centerX(), b.centerY() + 3.5f, T.hold ? SK_ColorBLACK : white(.85f), 10, 1, true);
  c->drawRRect(cornered(T.screen.makeOutset(5, 5), 10), fill(SkColorSetRGB(0x26, 0x28, 0x2c)));  // colour: the television's case
  if (a.under) return;
  Faults F;
  F.coarse = T.part[1];
  F.weak = 1 - T.part[4];
  screen(c, a, T, F, -1, 0);
  for (int k = 0; k < kParts; ++k) slider(c, a, T, k, 0);
}

bool bsigTold(const std::vector<float>& r) { return r.size() >= 45 && r[7] > kQuiet; }
void bsigMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 45) return;
  barNow()[a.s.id] = (int)r[0];
  const Tv T(a.d, a.s, z);
  Faults F;
  F.coarse = r[2] > 0 ? T.part[1] : 0;
  F.bands = r[2] > 0 ? &r[8] : nullptr;
  F.gap = r[4] > .5f;
  F.turn = (int)r[5];
  F.weak = 1 - r[6];
  F.now = 1 + (uint32_t)std::max(0., a.heard->now * (Heard::calm ? 2 : 12));
  screen(c, a, T, F, std::clamp((int)(r[1] * 4), 0, 15), r[40], (uint32_t)r[44]);
  const auto& lit = falling(a, {{r[40], 6}, {r[2] > 0 ? clampd(r[3] * 2., 0, 1) : 0, 6}, {F.gap ? 1. : 0, 6}, {F.turn ? 1. : 0, 6}, {F.weak, 6}});
  for (int k = 0; k < kParts; ++k) slider(c, a, T, k, (float)lit[(size_t)k]);
}

PicHandle partHandle(const Tv& T, int k) {
  const std::string key = kKey[k];
  const double v = T.part[k];
  return handle(key, T.x(k), T.y - 4, kTone, std::string(kName[k]) + " " + (k == 4 && v > .995 ? std::string("perfect") : pct(v * 100)), {key},
                [T, key, k, x = T.x(k)](DeviceState& s, SkPoint, SkPoint m) { s.v[key] = std::round(clampd((x + m.x() - T.x0(k)) / (T.x1(k) - T.x0(k)), 0, 1) * 100); });
}
void bsigHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Tv T(d, st, z);
  for (int k = 0; k < kParts; ++k) o.push_back(partHandle(T, k));
}
// a press on a slider's line: its knob comes there
bool bsigPress(const DeviceDef& d, const DeviceState& st, SkSize z, SkPoint p, PicHandle& held) {
  const Tv T(d, st, z);
  if (p.y() < T.y - 24 || p.x() < T.L || p.x() >= T.R) return false;
  const int k = std::clamp((int)((p.x() - T.L) / T.col()), 0, kParts - 1);
  held = partHandle(T, k);
  held.set = [T, k](DeviceState& s, SkPoint to, SkPoint) { s.v[kKey[k]] = std::round(clampd((to.x() - T.x0(k)) / (T.x1(k) - T.x0(k)), 0, 1) * 100); };
  held.x = p.x();
  held.y = p.y();
  held.now = true;
  return true;
}
bool bsigTap(const DeviceDef& d, DeviceState& s, SkSize, SkPoint p, std::vector<std::string>& keys) {
  if (!Tv::button().contains(p.x(), p.y())) return false;
  const auto at = barNow().find(s.id);
  V v{d, s};
  s.v["hold"] = v("hold") > 0 ? 0 : at == barNow().end() ? 1 : std::clamp(at->second, 1, 64);
  keys.push_back("hold");
  return true;
}
}  // namespace

void badSignalPics(std::map<std::string, InstPic>& o) {
  InstPic p{284, bsigPaint, bsigHandles};
  p.press = bsigPress;
  p.tap = bsigTap;
  p.move = bsigMove;
  p.told = bsigTold;
  o["bsig"] = p;
}
}  // namespace fn::dev
