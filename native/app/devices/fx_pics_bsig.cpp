// Fortuan Native: Bad Signal's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics9.cpp).
// An old television with its test card, and four sliders under it, one for each fault (engine/core/dev_bsig.h). The card suffers
// what the sound suffers: blocks where the codec leaves bands out, a black strip where a packet is gone, the picture thrown back
// while the disc jumps, snow and a pale ghost where the station fades. "Hold still" keeps the faults of the bar that sounds.
#include <algorithm>
#include <cmath>
#include <map>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kParts = 4, kCols = 7;
constexpr const char* kKey[kParts] = {"squeeze", "lost", "jump", "recep"};
constexpr const char* kName[kParts] = {"Squeeze", "Lost", "Jump", "Reception"};
constexpr SkColor kCard[kCols] = {0xffe8e9eb, 0xfff2c43d, 0xff3fd0d6, 0xff41c98b, 0xffee6bb5, 0xfff0565b, 0xff4a8dfa};  // colour: a television's test card
constexpr SkColor kFoot[kCols] = {0xff1d2b63, 0xffe8e9eb, 0xff4a226b, 0xff17181b, 0xff0e0f11, 0xff26282c, 0xff17181b};  // colour: a television's test card

std::map<std::string, int>& barNow() { static std::map<std::string, int> m; return m; }  // by the device's id: the bar it was in at the last report

struct Tv {
  SkRect screen;
  float L = 12, R, y;  // the sliders' row
  double part[kParts];
  int hold;
  Tv(const DeviceDef& d, const DeviceState& st, SkSize z) {
    V v{d, st};
    static constexpr double kDef[kParts] = {60, 25, 20, 85};
    for (int k = 0; k < kParts; ++k) part[k] = clampd(v(kKey[k], kDef[k]), 0, 100) / 100;
    hold = (int)std::lround(clampd(v("hold"), 0, 64));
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

void slider(SkCanvas* c, const PicArgs& a, const Tv& T, int k, float lit) {
  const float y = T.y - 4, x = T.x(k);
  const float from = k == 3 ? x : T.x0(k), to = k == 3 ? T.x1(k) : x;  // Reception is at rest on the right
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
  F.coarse = T.part[0];
  F.weak = 1 - T.part[3];
  card(c, a, T, F);
  for (int k = 0; k < kParts; ++k) slider(c, a, T, k, 0);
}

bool bsigTold(const std::vector<float>& r) { return r.size() >= 40 && r[7] > kQuiet; }
void bsigMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 40) return;
  barNow()[a.s.id] = (int)r[0];
  const Tv T(a.d, a.s, z);
  Faults F;
  F.coarse = r[2] > 0 ? T.part[0] : 0;
  F.bands = r[2] > 0 ? &r[8] : nullptr;
  F.gap = r[4] > .5f;
  F.turn = (int)r[5];
  F.weak = 1 - r[6];
  F.now = 1 + (uint32_t)std::max(0., a.heard->now * (Heard::calm ? 2 : 12));
  card(c, a, T, F);
  const auto& lit = falling(a, {{r[2] > 0 ? clampd(r[3] * 2., 0, 1) : 0, 6}, {F.gap ? 1. : 0, 6}, {F.turn ? 1. : 0, 6}, {F.weak, 6}});
  for (int k = 0; k < kParts; ++k) slider(c, a, T, k, (float)lit[(size_t)k]);
}

PicHandle partHandle(const Tv& T, int k) {
  const std::string key = kKey[k];
  const double v = T.part[k];
  return handle(key, T.x(k), T.y - 4, kTone, std::string(kName[k]) + " " + (k == 3 && v > .995 ? std::string("perfect") : pct(v * 100)), {key},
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
