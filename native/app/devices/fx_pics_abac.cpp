// Fortuan Native: Abacus' picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics9.cpp).
// Eight rods from bass to air, eight steps high; a bead stands as many steps up as its part of the sound comes later
// (engine/core/dev_abac.h). A press anywhere on a rod brings its bead there. While sound passes every bead grows and lightens
// with what its rod plays now.
#include <algorithm>
#include <cmath>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kRods = 8, kTop = 7;
constexpr const char* kKey[kRods] = {"b0", "b1", "b2", "b3", "b4", "b5", "b6", "b7"};
constexpr const char* kHz[kRods] = {"60", "130", "270", "550", "1.1k", "2.2k", "4.5k", "9k"};
constexpr const char* kSays[kRods] = {"60 Hz", "130 Hz", "270 Hz", "550 Hz", "1.1 kHz", "2.2 kHz", "4.5 kHz", "9 kHz"};

struct AbacBox {
  float L = 10, R, T = 32, B, W;  // the frame's inside; the beads' steps go from B - 12 up to T + 12
  int bead[kRods], late[kRods];
  bool quick;
  AbacBox(const DeviceDef& d, const DeviceState& st, SkSize z) {
    V v{d, st};
    R = z.width() - 10;
    B = z.height() - 26;
    W = (R - L) / kRods;
    const double lift = clampd(v("slide", 100), 0, 100) / 100;
    for (int k = 0; k < kRods; ++k) {
      const double b = clampd(v(kKey[k]), 0, kTop);
      bead[k] = (int)std::lround(b);
      late[k] = (int)std::lround(b * lift);
    }
  }
  float x(int k) const { return L + W * ((float)k + .5f); }
  float y(double step) const { return (B - 12) - (B - T - 24) * (float)step / kTop; }
  int rod(SkPoint p) const { return p.x() < L || p.x() >= R || p.y() < T || p.y() > B ? -1 : std::clamp((int)((p.x() - L) / W), 0, kRods - 1); }
  int step(float py) const { return (int)std::lround(clampd((B - 12 - py) / (B - T - 24) * kTop, 0, kTop)); }
};

SkPath beadPath(float x, float y, float w, float h) {  // two cones, foot to foot
  SkPathBuilder b;
  b.moveTo(x - w, y).lineTo(x - w * .5f, y - h).lineTo(x + w * .5f, y - h).lineTo(x + w, y).lineTo(x + w * .5f, y + h).lineTo(x - w * .5f, y + h).close();
  return b.detach();
}

void beads(SkCanvas* c, const PicArgs& a, const AbacBox& M, const float* loud) {
  for (int k = 0; k < kRods; ++k) {
    const float e = loud ? loud[k] : 0, x = M.x(k), y = M.y(M.bead[k]);
    const float w = std::min(11.5f, M.W * .37f) + 2 * e, h = 6.5f + 1.5f * e;
    if (M.late[k] != M.bead[k]) c->drawPath(beadPath(x, M.y(M.late[k]), w * .8f, h * .8f), stroke(withAlpha(kRod[k], .7f), 1));  // where Lift lets it be
    c->drawPath(beadPath(x, y, w, h), fill(kRod[k]));
    if (e > .02f) c->drawPath(beadPath(x, y, w, h), fill(white(.6f * e)));
    c->drawLine(x - w, y, x + w, y, stroke(withAlpha(SK_ColorBLACK, .35f), 1));
    if (M.late[k]) text(c, a, fmt("+%d", M.late[k]), x, y - h - 4, white(.85f), 9, 1, true);
  }
}

void abacPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const AbacBox M(a.d, a.s, z);
  V v{a.d, a.s};
  text(c, a, "Steps of " + (a.d.choice("step") ? [&] {
         const std::string is = v.text("step", "1/16");
         for (auto& [id, says] : a.d.choice("step")->opts) if (id == is) return says;
         return is;
       }() : std::string("1/16")), M.L + 2, 17, a.col, 9.5f, 0, true);
  c->drawRRect(cornered(SkRect::MakeLTRB(M.L, M.T, M.R, M.B), 5), fill(white(.035f)));
  c->drawRRect(cornered(SkRect::MakeLTRB(M.L, M.T, M.R, M.B), 5), stroke(white(.16f), 1.5f));
  for (int s = 0; s <= kTop; ++s) hline(c, M.y(s), M.L + 3, M.R - 3, stroke(white(s ? .06f : .16f), 1));
  for (int k = 0; k < kRods; ++k) {
    vline(c, M.x(k), M.T, M.B, stroke(white(.24f), 2));
    text(c, a, kHz[k], M.x(k), M.B + 14, white(.5f), 8.5f, 1);
  }
  if (!a.under) beads(c, a, M, nullptr);
}

bool abacTold(const std::vector<float>& r) {
  if (r.size() < kRods) return false;
  for (int k = 0; k < kRods; ++k) if (r[(size_t)k] > -70) return true;
  return false;
}
void abacMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (a.heard->report.size() < kRods) return;
  std::vector<Drop> now;
  for (size_t k = 0; k < kRods; ++k) now.push_back({clampd((a.heard->report[k] + 48 + 2.5 * (double)k) / 42, 0, 1), 3.5});  // the air is softer than the bass
  const auto& fell = falling(a, now);
  float loud[kRods];
  for (size_t k = 0; k < kRods; ++k) loud[k] = (float)fell[k];
  beads(c, a, AbacBox(a.d, a.s, z), loud);
}

PicHandle beadHandle(const AbacBox& M, int k) {
  const std::string key = kKey[k];
  PicHandle h = handle(key, M.x(k), M.y(M.bead[k]), kRod[k], std::string(kSays[k]) + (M.bead[k] ? fmt(": %d step%s later", M.late[k], M.late[k] == 1 ? "" : "s") : ": in time"), {key},
                       [M, key, y = M.y(M.bead[k])](DeviceState& s, SkPoint, SkPoint m) { s.v[key] = M.step(y + m.y()); });
  h.look = PicHandle::Box;
  h.box = SkRect::MakeXYWH(M.x(k) - M.W / 2, M.y(M.bead[k]) - 9, M.W, 18);
  return h;
}
void abacHandles(const DeviceDef& d, const DeviceState& st, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const AbacBox M(d, st, z);
  for (int k = 0; k < kRods; ++k) o.push_back(beadHandle(M, k));
}
// a press beside the bead: it comes there, and goes on with the hand
bool abacPress(const DeviceDef& d, const DeviceState& st, SkSize z, SkPoint p, PicHandle& held) {
  const AbacBox M(d, st, z);
  const int k = M.rod(p);
  if (k < 0) return false;
  held = beadHandle(M, k);
  held.set = [M, key = std::string(kKey[k])](DeviceState& s, SkPoint to, SkPoint) { s.v[key] = M.step(to.y()); };
  held.x = p.x();
  held.y = p.y();
  held.now = true;
  return true;
}
}  // namespace

void abacusPics(std::map<std::string, InstPic>& o) {
  InstPic p{264, abacPaint, abacHandles};
  p.press = abacPress;
  p.move = abacMove;
  p.told = abacTold;
  o["abac"] = p;
}
}  // namespace fn::dev
