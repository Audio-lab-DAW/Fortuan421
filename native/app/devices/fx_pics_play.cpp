// Fortuan Native: the pictures of the note devices that play by themselves (25 Dec 2026; engine/core/dev_notefx4.h).
//   Canon   one melody and the heads that read it. While it plays the engine tells which melody that is and where every head
//           stands (Canon::drRead); at rest it is a made-up one. Under it a box for each head: click it on and off, its arrow,
//           its speed and its start, drag its dot up and down for the height.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"
#include "devices/pic_tools.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {

bool isOn(const V& v, const std::string& k, bool dflt) { const std::string s = v.text(k.c_str(), dflt ? "1" : "0"); return s != "0" && s != "false"; }

// ================================================================================================= Canon
constexpr SkColor kHeadCol[4] = {0xFFFFFFFF, 0xFF6FB3FF, 0xFFFF7EB6, 0xFFFFC857};  // colour: which head it is, the same four in every theme
struct CanonNote { double s, l; int p; };
const std::vector<CanonNote> kTune = {{0, .5, 60}, {.5, .5, 64}, {1, .5, 67}, {1.5, .5, 72}, {2, 1, 71}, {3, .5, 67}, {3.5, .5, 64}, {4, 1, 65}, {5, .5, 69}, {5.5, .5, 67}, {6, 1.5, 62}};

struct CanonHead {
  bool on;
  std::string speed, dir, wait;
  int up;
  double lv;
  CanonHead(const V& v, int i) {  // 0: the melody as it is
    const std::string n = std::to_string(i + 1);
    on = i ? isOn(v, "on" + n, false) : isOn(v, "thru", true);
    speed = i ? v.text(("sp" + n).c_str(), "1") : "1";
    dir = i ? v.text(("dir" + n).c_str(), "fwd") : "fwd";
    wait = i ? v.text(("wait" + n).c_str(), "off") : "off";
    up = i ? (int)std::lround(v(("up" + n).c_str(), 0)) : 0;
    lv = i ? v(("lv" + n).c_str(), 80) / 100 : 1;
  }
};
struct CanonBox {
  SkRect tune;
  std::array<SkRect, 4> box;
  explicit CanonBox(SkSize z) {
    const float w = (z.width() - 16 - 3 * 5) / 4, h = 52;
    tune = SkRect::MakeLTRB(8, 22, z.width() - 8, z.height() - h - 14);
    for (int i = 0; i < 4; ++i) box[(size_t)i] = SkRect::MakeXYWH(8 + i * (w + 5), z.height() - h - 7, w, h);
  }
  // the parts of a head's box: 0 the box (on and off), 1 the arrow, 2 the speed, 3 the start; -1 beside
  int part(int i, SkPoint p) const {
    const SkRect& r = box[(size_t)i];
    if (!r.contains(p.x(), p.y())) return -1;
    if (!i || p.x() > r.right() - 16) return 0;
    if (p.y() < r.top() + 17) return 0;
    if (p.y() < r.top() + 35) return p.x() < r.left() + 20 ? 1 : 2;
    return 3;
  }
  float dotX(int i) const { return box[(size_t)i].right() - 8; }
  float dotY(int i, int up) const { const SkRect& r = box[(size_t)i]; return r.centerY() - (r.height() / 2 - 7) * (float)up / 36; }
  int upAt(int i, float y) const { const SkRect& r = box[(size_t)i]; return (int)std::lround(clampd((r.centerY() - y) / (r.height() / 2 - 7) * 36, -36, 36)); }
};
void arrow(SkCanvas* c, float x, float y, const std::string& dir, SkColor col, float s = 4.5f) {
  auto tip = [&](float at, float d) { SkPathBuilder b; b.moveTo(at + s * d, y).lineTo(at - s * d * .7f, y - s).lineTo(at - s * d * .7f, y + s).close(); c->drawPath(b.detach(), fill(col)); };
  if (dir == "pend") { tip(x - 3.5f, -.8f); tip(x + 3.5f, .8f); }
  else tip(x, dir == "back" ? -1.f : 1.f);
}

struct CanonTune {  // the melody and where it stands in the picture
  double P = 8;
  std::vector<CanonNote> v = kTune;
  int lo = 58, hi = 74;
  void fit() {
    if (v.empty()) return;
    lo = 127; hi = 0;
    for (auto& n : v) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    while (hi - lo < 11) { --lo; ++hi; }
  }
  SkRect at(const SkRect& r, const CanonNote& n) const {
    const float h = r.height() / (float)(hi - lo + 1), x0 = r.left() + r.width() * (float)(n.s / P), x1 = r.left() + r.width() * (float)((n.s + n.l) / P);
    const float t = std::clamp(h - 1.5f, 3.f, 8.f), y = r.bottom() - (n.p - lo + .5f) * h;
    return SkRect::MakeLTRB(x0 + .5f, y - t / 2, std::min(r.right(), std::max(x0 + 3, x1 - 1)), y + t / 2);
  }
};
void canonGrid(SkCanvas* c, const SkRect& r, double P) {
  const int bars = std::max(1, (int)std::ceil(P / 4 - 1e-6));
  for (int b = 0; b * 4 < P; ++b) c->drawRect(SkRect::MakeLTRB(r.left() + r.width() * (float)(b * 4 / P), r.top(), r.left() + r.width() * (float)(std::min(P, b * 4 + 4.) / P), r.bottom()), fill(white(b & 1 ? .02f : .045f)));
  if (bars <= 4) for (int q = 1; q < P; ++q) vline(c, r.left() + r.width() * (float)(q / P), r.top(), r.bottom(), stroke(white(q % 4 ? .05f : .1f), 1));
}
void canonHeadLine(SkCanvas* c, const SkRect& r, float u, int i, const std::string& dir) {
  const float x = r.left() + r.width() * std::clamp(u, 0.f, 1.f);
  c->drawRect(SkRect::MakeXYWH(std::clamp(x - .75f, r.left(), r.right() - 1.5f), r.top(), 1.5f, r.height()), fill(withAlpha(kHeadCol[i], .9f)));
  arrow(c, std::clamp(x + (dir == "back" ? -6.f : 6.f), r.left() + 5, r.right() - 5), r.top() + 6 + i * 11, dir, kHeadCol[i], 4);
}

void canonPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const CanonBox g(z);
  const float w = text(c, a, "Canon", 10, 14, a.col, 9.5f, 0, true);
  text(c, a, v.text("from", "own") == "track" ? "reads another track's clips" : "reads the clips of its track", 17 + w, 14, white(.55f), 9.5f);
  if (!a.under) {  // at rest: a made-up melody, every head where it begins
    CanonTune t;
    canonGrid(c, g.tune, t.P);
    for (auto& n : t.v) c->drawRoundRect(t.at(g.tune, n), 2, 2, fill(white(.28f)));
    for (int i = 3; i >= 0; --i) if (const CanonHead h(v, i); h.on) canonHeadLine(c, g.tune, h.dir == "back" ? 1.f : 0.f, i, h.dir);
  }
  for (int i = 0; i < 4; ++i) {
    const CanonHead h(v, i);
    const SkRect& r = g.box[(size_t)i];
    const SkColor col = kHeadCol[i], ink = h.on ? white(.9f) : white(.35f);
    c->drawRoundRect(r, 4, 4, fill(h.on ? withAlpha(col, .13f) : white(.035f)));
    c->drawRoundRect(r.makeInset(.5f, .5f), 4, 4, stroke(h.on ? withAlpha(col, .75f) : white(.12f), 1));
    text(c, a, i ? "Head " + std::to_string(i + 1) : "Melody", r.left() + 6, r.top() + 13, h.on ? col : white(.4f), 9.5f, 0, true);
    if (!i) { text(c, a, h.on ? "as written" : "silent", r.left() + 6, r.top() + 29, ink, 9); continue; }
    arrow(c, r.left() + 12, r.top() + 26, h.dir, ink);
    text(c, a, h.speed + "x", r.left() + 23, r.top() + 29.5f, ink, 10);
    text(c, a, h.wait == "off" ? "at once" : "after " + h.wait, r.left() + 6, r.top() + 45, h.on ? white(.55f) : white(.25f), 8.5f);
    vline(c, g.dotX(i), r.top() + 7, r.bottom() - 7, stroke(white(h.on ? .2f : .08f), 1));
    hline(c, r.centerY(), g.dotX(i) - 3, g.dotX(i) + 3, stroke(white(h.on ? .3f : .1f), 1));
  }
}
void canonHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const V v{d, s};
  const CanonBox g(z);
  for (int i = 1; i < 4; ++i) {
    const CanonHead h(v, i);
    if (!h.on) continue;
    const std::string k = "up" + std::to_string(i + 1);
    o.push_back(handle(k, g.dotX(i), g.dotY(i, h.up), kHeadCol[i], h.up ? fmt("%+d semitones", h.up) : "Same height", {k}, [g, i, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = g.upAt(i, p.y()); }));
    o.back().reach = 8;
  }
}
bool canonTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const CanonBox g(z);
  for (int i = 0; i < 4; ++i) {
    const int part = g.part(i, p);
    if (part < 0) continue;
    const std::string n = std::to_string(i + 1), k = i ? "on" + n : "thru";
    const CanonHead h(V{d, s}, i);
    if (part == 0 || !h.on) { s.s[k] = h.on ? "0" : "1"; keys.push_back("c:" + k); return true; }
    if (part == 1) { s.s["dir" + n] = h.dir == "fwd" ? "back" : h.dir == "back" ? "pend" : "fwd"; keys.push_back("c:dir" + n); return true; }
    keys.push_back((part == 2 ? "menu:sp" : "menu:wait") + n);
    return true;
  }
  return false;
}

// the notes come a page at a time (28 in each report): they are put together here
struct CanonKept { CanonTune t; std::vector<CanonNote> got; std::vector<char> has; double P = 0; std::array<float, 4> was{-1, -1, -1, -1}; std::vector<std::array<double, 4>> lit; double t0 = 0; };
bool canonTold(const std::vector<float>& r) {
  if (r.size() < 7 || !(r[0] > 0)) return false;
  for (int i = 1; i < 5; ++i) if (r[(size_t)i] >= 0) return true;
  return false;
}
void canonMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard) return;
  const std::vector<float>& r = a.heard->report;
  if (!canonTold(r)) return;
  if (!a.heard->kept) { auto k = std::make_shared<CanonKept>(); k->t.v.clear(); a.heard->kept = k; }
  CanonKept& k = *std::static_pointer_cast<CanonKept>(a.heard->kept);
  const CanonBox g(z);
  const V v{a.d, a.s};
  const size_t n = (size_t)clampd(r[5], 0, 4096), at = (size_t)clampd(r[6], 0, 4096);
  if (k.P != r[0] || k.got.size() != n) { k.P = r[0]; k.got.assign(n, {0, .1, 60}); k.has.assign(n, 0); k.lit.clear(); }
  for (size_t i = 7, j = at; i + 1 < r.size() && j < n; i += 2, ++j) {
    const int q = (int)r[i + 1];
    k.got[j] = {clampd(r[i], 0, r[0]), (q % 1024) / 32., std::clamp(q / 1024, 0, 127)};
    k.has[j] = 1;
  }
  k.t.P = r[0];
  k.t.v.clear();
  for (size_t j = 0; j < n; ++j) if (k.has[j]) k.t.v.push_back(k.got[j]);
  k.t.fit();
  if (k.lit.size() != k.t.v.size()) k.lit.assign(k.t.v.size(), {-9, -9, -9, -9});
  const double now = a.heard->now;
  canonGrid(c, g.tune, k.t.P);
  for (size_t j = 0; j < k.t.v.size(); ++j) c->drawRoundRect(k.t.at(g.tune, k.t.v[j]), 2, 2, fill(white(.24f)));
  for (int i = 0; i < 4; ++i) {
    const CanonHead h(v, i);
    const float u = r[(size_t)i + 1], was = k.was[(size_t)i];
    k.was[(size_t)i] = u;
    if (!h.on || u < 0) continue;
    // a note lights when the head comes onto it: in the direction it reads
    const bool back = h.dir == "back" || (h.dir == "pend" && was >= 0 && u < was);
    if (was >= 0 && std::fabs(u - was) < .5f) for (size_t j = 0; j < k.t.v.size(); ++j) {
      const double e = back ? (k.t.v[j].s + k.t.v[j].l) / k.P : k.t.v[j].s / k.P;
      if (back ? (e >= u && e < was + 1e-4) : (e <= u && e > was - 1e-4)) k.lit[j][(size_t)i] = now;
    }
    for (size_t j = 0; j < k.t.v.size(); ++j) if (const double f = 1 - (now - k.lit[j][(size_t)i]) / .45; f > 0 && f <= 1) {
      SkRect q = k.t.at(g.tune, k.t.v[j]);
      c->drawRoundRect(q, 2, 2, fill(withAlpha(kHeadCol[i], (Heard::calm ? .35f : .95f) * (float)f)));
    }
  }
  for (int i = 3; i >= 0; --i) if (const CanonHead h(v, i); h.on && r[(size_t)i + 1] >= 0) canonHeadLine(c, g.tune, r[(size_t)i + 1], i, h.dir);
}

}  // namespace

void playingNotePics(std::map<std::string, InstPic>& o) {
  InstPic canon{316, canonPaint, canonHandles};
  canon.tap = canonTap;
  canon.told = canonTold;
  canon.move = canonMove;
  o["ncan"] = canon;
}

}  // namespace fn::dev
