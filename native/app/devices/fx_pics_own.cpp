// Fortuan Native: the pictures of the note devices that make their own notes (25 Dec 2026). They reckon with the engine's own
// functions (engine/core/note_play.h); while the devices play, the engine tells where they are (Processor::drRead).
//   Colony      the grid of cells: draw them with the pointer; the line that reads them, the newborn brighter
//   Habit       the ring of notes: the further out, the higher; click one and it stays, drag it to another height
//   Metro       the map: drag a station, double-click for a new one or to take one away; the trains on their way
//   Fireflies   the meadow, and under it how much they agree: drag it
//   Answer      the question at the left, the answer at the right
#define al fn_pic_al  // a copy of the engine's reckoning for the app, as in inst_sound.cpp
#include "../../engine/core/note_play.h"
#undef al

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
namespace play = fn_pic_al::midi::play;
using fn_pic_al::SongNotes;

namespace {

float headline(SkCanvas* c, const PicArgs& a, const std::string& name, const std::string& says) {
  const float w = text(c, a, name, 10, 14, a.col, 9.5f, 0, true);
  return 17 + w + text(c, a, says, 17 + w, 14, white(.55f), 9.5f);
}
std::vector<double> numbers(const DeviceState& s, const char* k) {
  std::vector<double> o;
  if (auto it = s.nest.find(k); it != s.nest.end()) for (size_t i = 0; i < it->second.size(); ++i) o.push_back(it->second.at(i).num());
  return o;
}
void keep(DeviceState& s, const char* k, const std::vector<double>& v) {
  std::vector<fm::Value> o;
  o.reserve(v.size());
  for (double x : v) o.push_back(fm::Value::num(x));
  s.nest[k] = fm::makeArr(std::move(o));
}
bool ticked(const V& v, const std::string& k, bool dflt) { const std::string s = v.text(k.c_str(), dflt ? "1" : "0"); return s != "0" && s != "false"; }
std::string steps(int n) { return n > 0 ? fmt("%+d", n) : fmt("%d", n); }

// ================================================================================================= Colony
struct Field {
  SkRect r;
  explicit Field(SkSize z) : r(SkRect::MakeLTRB(9, 22, z.width() - 26, z.height() - 9)) {}  // right: the button of picture and controls stands there
  float cw() const { return r.width() / play::W; }
  float ch() const { return r.height() / play::H; }
  SkRect cell(int x, int y) const { return SkRect::MakeXYWH(r.left() + x * cw() + 1, r.bottom() - (y + 1) * ch() + 1, cw() - 2, ch() - 2); }
  bool at(SkPoint p, int& x, int& y) const {
    x = (int)std::floor((p.x() - r.left()) / cw());
    y = (int)std::floor((r.bottom() - p.y()) / ch());
    return x >= 0 && y >= 0 && x < play::W && y < play::H;
  }
};
std::array<int, 16> drawn(const DeviceState& s) {
  std::array<int, 16> o{};
  const auto v = numbers(s, "cells");
  for (size_t i = 0; i < 16 && i < v.size(); ++i) o[i] = (int)clampd(v[i], 0, 4095);
  return o;
}
void setDrawn(DeviceState& s, const std::array<int, 16>& c) { keep(s, "cells", std::vector<double>(c.begin(), c.end())); }
void colonyGround(SkCanvas* c, const Field& g, const std::array<int, 16>& seed, int len, SkColor col, bool outline) {
  for (int x = 0; x < 16; ++x) for (int y = 0; y < 12; ++y) {
    const SkRect r = g.cell(x, y);
    c->drawRoundRect(r, 2, 2, fill(white(x >= len ? .015f : x / 4 % 2 ? .035f : .055f)));
    if (outline && (seed[(size_t)x] >> y & 1)) c->drawRoundRect(r.makeInset(.5f, .5f), 2, 2, stroke(withAlpha(col, .5f), 1));
  }
}
void colonyPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const Field g(z);
  const std::string life = v.text("life", "slow"), ret = v.text("ret", "4");
  headline(c, a, "Colony", life == "off" ? "asleep: it plays what you draw" : ret == "never" ? "draw cells, they live on by themselves" : ret == "1" ? "draw cells, back to them every round" : "draw cells, back to them after " + ret + " rounds");
  const auto seed = drawn(a.s);
  const int len = (int)clampd(std::lround(v("len", 16)), 1, 16);
  colonyGround(c, g, seed, len, a.col, a.under);
  if (a.under) return;
  for (int x = 0; x < 16; ++x) for (int y = 0; y < 12; ++y) if (seed[(size_t)x] >> y & 1) c->drawRoundRect(g.cell(x, y), 2, 2, fill(withAlpha(a.col, x < len ? .9f : .3f)));
}
bool colonyTold(const std::vector<float>& r) { return r.size() >= 26 && r[0] >= 0; }
void colonyMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard || !colonyTold(a.heard->report)) return;
  const auto& r = a.heard->report;
  const Field g(z);
  const int col = std::clamp((int)r[0], 0, 15);
  for (int y = 0; y < 12; ++y) {
    const int now = (int)r[(size_t)(2 + y)], born = (int)r[(size_t)(14 + y)];
    for (int x = 0; x < 16; ++x) if (now >> x & 1) c->drawRoundRect(g.cell(x, y), 2, 2, fill(x == col ? white(.95f) : withAlpha(a.col, born >> x & 1 ? .95f : .5f)));
  }
  c->drawRect(SkRect::MakeXYWH(g.r.left() + col * g.cw(), g.r.top(), g.cw(), g.r.height()), fill(white(.07f)));
}
bool colonyPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {
  const Field g(z);
  int x, y;
  if (!g.at(p, x, y)) return false;
  const bool on = !(drawn(s)[(size_t)x] >> y & 1);  // the first cell says whether this stroke draws or rubs out
  auto last = std::make_shared<SkPoint>(p);
  held = handle("cells", p.x(), p.y(), d.color, "", {}, [g, on, last](DeviceState& s, SkPoint p, SkPoint) {
    auto c = drawn(s);
    const SkPoint a = *last, q = p - a;
    const int n = std::max(1, (int)(std::max(std::fabs(q.x()) / g.cw(), std::fabs(q.y()) / g.ch()) * 2));
    for (int i = 0; i <= n; ++i) {
      int x, y;
      if (g.at({a.x() + q.x() * i / n, a.y() + q.y() * i / n}, x, y)) c[(size_t)x] = on ? c[(size_t)x] | 1 << y : c[(size_t)x] & ~(1 << y);
    }
    *last = p;
    setDrawn(s, c);
  });
  held.part = "cells";
  held.now = true;
  return true;
}
const std::vector<PicTool> kCellTools = {kEarlier, kLater, {"rnd", "Random", "other cells, by chance: a few small groups that live on"}, {"clr", "Clear", "no cells"}};
bool colonyTool(const DeviceDef& d, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  auto c = drawn(s);
  std::vector<int> v(c.begin(), c.end());
  if (id == "rnd") {  // small shapes that are known to live: a line, a glider, an r, a block with a tail
    static constexpr int kShape[5][3] = {{2, 2, 2}, {4, 5, 6}, {2, 7, 4}, {6, 6, 1}, {7, 1, 2}};
    std::fill(v.begin(), v.end(), 0);
    for (int k = 0; k < 3; ++k) {
      const int* q = kShape[(size_t)(toolChance() * 4.999)];
      const int x = k * 5 + (int)(toolChance() * 3), y = (int)(toolChance() * 9);
      for (int i = 0; i < 3; ++i) v[(size_t)((x + i) % 16)] |= q[i] << y;
    }
  } else if (!stepTool(v, id, (size_t)clampd(std::lround(V{d, s}("len", 16)), 1, 16), 0, [] { return 0; })) return false;
  std::copy(v.begin(), v.end(), c.begin());
  setDrawn(s, c);
  keys.push_back("cells");
  return true;
}

// ================================================================================================= Habit
struct Slot { int deg = 0, age = 0; bool rest = false, pinned = false; };
std::map<std::string, std::vector<float>>& lastRing() { static std::map<std::string, std::vector<float>> m; return m; }  // what each Habit played last, by its id: a click keeps that note
struct Ring {
  int n, range;
  float cx, cy, rx, ry;
  std::vector<Slot> v;
  Ring(const DeviceDef& d, const DeviceState& s, SkSize z, const std::vector<float>* live) {
    const V q{d, s};
    n = (int)clampd(std::lround(q("steps", 8)), 2, 16);
    range = (int)clampd(std::lround(q("range", 5)), 1, 14);
    cx = z.width() / 2; cy = (z.height() + 16) / 2; ry = z.height() / 2 - 22; rx = std::min(z.width() / 2 - 20, ry * 1.55f);
    const int seed = (int)clampd(std::lround(q("seed", 1)), 1, 999);
    const double rests = q("rests", 20) / 100;
    const auto pins = numbers(s, "pins");
    v.resize((size_t)n);
    const bool told = live && live->size() >= (size_t)n + 2 && (int)(*live)[1] == n;
    for (int i = 0; i < n; ++i) {
      Slot& o = v[(size_t)i];
      if (told) { const int x = (int)(*live)[(size_t)i + 2]; o.age = x / 1000; o.rest = x % 1000 == 0; o.deg = o.rest ? 0 : x % 1000 - 200; }
      else { const auto e = play::dice(seed, i); o.rest = e.rest < rests; o.deg = play::degOf(e, i, range); }
      if ((size_t)i < pins.size() && pins[(size_t)i] != 0) { o.pinned = true; o.rest = pins[(size_t)i] == 999; o.deg = o.rest ? 0 : (int)pins[(size_t)i] - 200; }
    }
  }
  float share(int deg) const { return .62f + .38f * (float)clampd((double)deg / std::max(range, 7), -1, 1); }
  SkPoint at(int i, int deg) const { const double t = i * 2 * M_PI / n - M_PI / 2; return {cx + rx * share(deg) * (float)std::cos(t), cy + ry * share(deg) * (float)std::sin(t)}; }
  SkPoint at(int i) const { return at(i, v[(size_t)i].deg); }
  int degAt(int i, SkPoint p) const {  // the height where the pointer is, along the slot's own ray
    const double t = i * 2 * M_PI / n - M_PI / 2, ux = rx * std::cos(t), uy = ry * std::sin(t), k = ((p.x() - cx) * ux + (p.y() - cy) * uy) / (ux * ux + uy * uy);
    return (int)std::lround(clampd((k - .62) / .38, -1, 1) * std::max(range, 7));
  }
  int hit(SkPoint p) const { int b = -1; float o = 13; for (int i = 0; i < n; ++i) if (const float e = SkPoint::Distance(p, at(i)); e < o) { o = e; b = i; } return b; }
};
const std::vector<float>* ringOf(const std::string& id) { auto it = lastRing().find(id); return it == lastRing().end() ? nullptr : &it->second; }
void ringDraw(SkCanvas* c, const PicArgs& a, const Ring& g, int now) {
  for (float k : {.24f, .62f, 1.f}) c->drawOval(SkRect::MakeLTRB(g.cx - g.rx * k, g.cy - g.ry * k, g.cx + g.rx * k, g.cy + g.ry * k), stroke(white(k == .62f ? .12f : .06f), 1));
  for (int i = 0; i < g.n; ++i) {
    const int j = (i + 1) % g.n, age = std::min(g.v[(size_t)i].pinned ? 12 : g.v[(size_t)i].age, g.v[(size_t)j].pinned ? 12 : g.v[(size_t)j].age);
    c->drawLine(g.at(i), g.at(j), stroke(withAlpha(a.col, .25f + .05f * (float)std::min(12, age)), 1 + .4f * (float)std::min(12, age)));
  }
  for (int i = 0; i < g.n; ++i) {
    const Slot& q = g.v[(size_t)i];
    const SkPoint p = g.at(i);
    const bool on = i == now;
    if (q.rest) { c->drawCircle(p, 4.5f, fill(a.th.well)); c->drawCircle(p, 4.5f, stroke(white(on ? .9f : .4f), 1.3f)); }
    else c->drawCircle(p, on ? 8 : 5.5f, fill(on ? SK_ColorWHITE : a.col));
    if (q.pinned) c->drawCircle(p, 9.5f, stroke(white(.85f), 1.5f));
  }
}
void habitPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const double h = v("habit", 80);
  headline(c, a, "Habit", h >= 99.5 ? "locked: nothing changes any more" : h <= .5 ? "every round is new" : "click a note to keep it for ever");
  if (!a.under) ringDraw(c, a, Ring(a.d, a.s, z, ringOf(a.s.id)), -1);
}
bool habitTold(const std::vector<float>& r) { return r.size() >= 4 && r[0] >= 0 && r[1] >= 2 && r.size() >= (size_t)r[1] + 2; }
void habitMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard || !habitTold(a.heard->report)) return;
  lastRing()[a.s.id] = a.heard->report;
  ringDraw(c, a, Ring(a.d, a.s, z, &a.heard->report), (int)a.heard->report[0]);
}
void setPin(DeviceState& s, int i, double v) {
  auto p = numbers(s, "pins");
  p.resize(16, 0);
  p[(size_t)i] = v;
  keep(s, "pins", p);
}
void habitHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Ring g(d, s, z, ringOf(s.id));
  for (int i = 0; i < g.n; ++i) {
    const SkPoint p = g.at(i);
    const Slot& q = g.v[(size_t)i];
    PicHandle h = handle("n" + std::to_string(i), p.x(), p.y(), d.color, q.rest ? std::string(q.pinned ? "A rest, kept" : "A rest") : (q.pinned ? "Kept, " : "Step ") + steps(q.deg), {}, [g, i](DeviceState& s, SkPoint p, SkPoint) { setPin(s, i, 200 + g.degAt(i, p)); });
    h.click = true;
    h.reach = 11;
    h.part = "pins";  // a list: told when it is let go
    o.push_back(h);
  }
}
bool habitTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Ring g(d, s, z, ringOf(s.id));
  const int i = g.hit(p);
  if (i < 0) return false;
  const Slot& q = g.v[(size_t)i];
  setPin(s, i, q.pinned ? 0 : q.rest ? 999 : 200 + q.deg);
  keys.push_back("pins");
  return true;
}

// ================================================================================================= Metro
constexpr SkColor kLineCol[4] = {0xFFFF6B6B, 0xFF5AB0FF, 0xFFFFC857, 0xFF63D6A0};  // colour: the lines of the map, as printed on it; the dials name them red, blue, yellow, green
struct Net {
  SkRect r;
  std::vector<double> st, ln;  // x, y, height; from, to, line
  Net(const DeviceState& s, SkSize z) : r(SkRect::MakeLTRB(16, 28, z.width() - 16, z.height() - 14)), st(numbers(s, "stations")), ln(numbers(s, "lines")) {
    st.resize(std::min<size_t>(st.size() / 3, 24) * 3);
    std::vector<double> ok;
    for (size_t i = 0; i + 2 < ln.size() && ok.size() < 48 * 3; i += 3) if (ln[i] >= 0 && ln[i + 1] >= 0 && ln[i] < count() && ln[i + 1] < count() && ln[i] != ln[i + 1]) ok.insert(ok.end(), {ln[i], ln[i + 1], clampd(ln[i + 2], 0, 3)});
    ln = ok;
  }
  int count() const { return (int)st.size() / 3; }
  SkPoint at(int i) const { return {r.left() + r.width() * (float)st[(size_t)i * 3], r.top() + r.height() * (float)st[(size_t)i * 3 + 1]}; }
  int hit(SkPoint p, float reach = 13) const { int b = -1; for (int i = 0; i < count(); ++i) if (const float e = SkPoint::Distance(p, at(i)); e < reach) { reach = e; b = i; } return b; }
  void save(DeviceState& s) const { keep(s, "stations", st); keep(s, "lines", ln); }
};
void metroPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const Net g(a.s, z);
  headline(c, a, "Metro", "drag a station, double-click for a new one");
  for (size_t i = 0; i < g.ln.size(); i += 3) {
    const int A = (int)g.ln[i], B = (int)g.ln[i + 1], l = (int)g.ln[i + 2];
    const bool open = ticked(v, "l" + std::to_string(l + 1), true);
    c->drawLine(g.at(A), g.at(B), open ? stroke(withAlpha(kLineCol[l], .8f), 4) : stroke(withAlpha(kLineCol[l], .35f), 2, true, 4, 4));
    const SkPoint p = g.at(A), q = g.at(B), m = (p + q) * .5f;
    const float len = std::max(1.f, SkPoint::Distance(p, q));
    text(c, a, std::to_string(play::ways(g.st[(size_t)A * 3], g.st[(size_t)A * 3 + 1], g.st[(size_t)B * 3], g.st[(size_t)B * 3 + 1])), m.x() + 8 * (q.y() - p.y()) / len, m.y() - 8 * (q.x() - p.x()) / len + 3, white(open ? .45f : .2f), 8, 1);
  }
  for (int i = 0; i < g.count(); ++i) {
    c->drawCircle(g.at(i), 8.5f, fill(a.th.well));
    c->drawCircle(g.at(i), 8.5f, stroke(white(.85f), 1.8f));
    text(c, a, steps((int)g.st[(size_t)i * 3 + 2]), g.at(i).x() + 13, g.at(i).y() - 8, white(.85f), 9, 0, true);  // beside it: the grab point covers its middle
  }
}
bool metroTold(const std::vector<float>& r) { return r.size() >= 17 && r[0] >= 1; }
void metroMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard || !metroTold(a.heard->report)) return;
  const auto& r = a.heard->report;
  const Net g(a.s, z);
  for (int i = 0; i < std::min(4, (int)r[0]); ++i) {
    const int A = (int)r[(size_t)(1 + i * 4)], B = (int)r[(size_t)(2 + i * 4)];
    if (A < 0 || B < 0 || A >= g.count() || B >= g.count()) continue;
    const float u = std::clamp(r[(size_t)(3 + i * 4)], 0.f, 1.f);
    if (const float f = 1 - u * 4; f > 0) { c->drawCircle(g.at(A), 8.5f, fill(white((Heard::calm ? .3f : .9f) * f))); c->drawCircle(g.at(A), 9 + 7 * (1 - f), stroke(white(.5f * f), 1.5f)); }
    const SkPoint p = g.at(A) + (g.at(B) - g.at(A)) * u;
    c->drawCircle(p, 5.5f, fill(a.th.well));
    c->drawCircle(p, 4.5f, fill(SK_ColorWHITE));
    c->drawCircle(p, 2, fill(kLineCol[std::clamp((int)r[(size_t)(4 + i * 4)], 0, 3)]));
  }
}
void metroHandles(const DeviceDef&, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const Net g(s, z);
  for (int i = 0; i < g.count(); ++i) {
    PicHandle h = handle("s" + std::to_string(i), g.at(i).x(), g.at(i).y(), SK_ColorWHITE, "Height " + steps((int)g.st[(size_t)i * 3 + 2]) + ", click for the next", {}, [g, i](DeviceState& s, SkPoint p, SkPoint) {
      Net n = g;
      n.st[(size_t)i * 3] = std::round(clampd((p.x() - g.r.left()) / g.r.width(), 0, 1) * 200) / 200;
      n.st[(size_t)i * 3 + 1] = std::round(clampd((p.y() - g.r.top()) / g.r.height(), 0, 1) * 100) / 100;
      n.save(s);
    });
    h.click = true;
    h.reach = 12;
    h.part = "stations";  // a list: told when it is let go
    o.push_back(h);
  }
}
// a click on a station: one step of the scale higher, after the highest from the bottom again; the wheel goes both ways
bool metroRaise(DeviceState& s, SkSize z, SkPoint p, int by, bool round, std::vector<std::string>& keys) {
  Net g(s, z);
  const int i = g.hit(p);
  if (i < 0) return false;
  double& h = g.st[(size_t)i * 3 + 2];
  h = round && h + by > 14 ? -7 : clampd(h + by, -14, 14);
  g.save(s);
  keys.push_back("stations");
  return true;
}
bool metroTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) { return metroRaise(s, z, p, 1, true, keys); }
bool metroWheel(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, float dy, std::vector<std::string>& keys) { return dy != 0 && metroRaise(s, z, p, dy > 0 ? 1 : -1, false, keys); }
bool metroTwice(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  Net g(s, z);
  if (const int i = g.hit(p); i >= 0) {  // take it away, its lines too; its neighbours are joined, so the way stays whole
    if (g.count() <= 2) return false;
    std::vector<double> ln;
    std::vector<std::pair<int, int>> nb;
    for (size_t k = 0; k < g.ln.size(); k += 3) {
      const int A = (int)g.ln[k], B = (int)g.ln[k + 1];
      if (A == i || B == i) { nb.push_back({A == i ? B : A, (int)g.ln[k + 2]}); continue; }
      ln.insert(ln.end(), {(double)(A - (A > i)), (double)(B - (B > i)), g.ln[k + 2]});
    }
    for (size_t k = 0; k + 1 < nb.size(); ++k) if (nb[k].first != nb[k + 1].first) ln.insert(ln.end(), {(double)(nb[k].first - (nb[k].first > i)), (double)(nb[k + 1].first - (nb[k + 1].first > i)), (double)nb[k].second});
    g.st.erase(g.st.begin() + i * 3, g.st.begin() + i * 3 + 3);
    g.ln = ln;
  } else {  // a new one, joined to the two nearest
    if (g.count() >= 24 || !g.r.makeOutset(8, 8).contains(p.x(), p.y())) return false;
    std::vector<std::pair<float, int>> by;
    for (int k = 0; k < g.count(); ++k) by.push_back({SkPoint::Distance(p, g.at(k)), k});
    std::sort(by.begin(), by.end());
    const double n = g.count(), h = by.empty() ? 0 : g.st[(size_t)by[0].second * 3 + 2] + 2;
    double line = 0;
    for (size_t k = 0; k < g.ln.size() && !by.empty(); k += 3) if ((int)g.ln[k] == by[0].second || (int)g.ln[k + 1] == by[0].second) line = g.ln[k + 2];
    g.st.insert(g.st.end(), {clampd((p.x() - g.r.left()) / g.r.width(), 0, 1), clampd((p.y() - g.r.top()) / g.r.height(), 0, 1), h > 14 ? h - 14 : h});
    for (size_t k = 0; k < 2 && k < by.size(); ++k) g.ln.insert(g.ln.end(), {(double)by[k].second, n, line});
  }
  g.save(s);
  keys.push_back("stations");  // (the whole device is written: its lines too)
  return true;
}

// ================================================================================================= Fireflies
struct Meadow {
  SkRect r, bar;
  explicit Meadow(SkSize z) : r(SkRect::MakeLTRB(9, 22, z.width() - 9, z.height() - 34)), bar(SkRect::MakeLTRB(66, z.height() - 21, z.width() - 14, z.height() - 11)) {}
  SkPoint at(int i) const {  // spread evenly, but not in rows
    const double u = std::fmod(.5 + i * .6180339887, 1), w = std::fmod(.35 + i * .7548776662, 1);
    return {r.left() + 16 + (r.width() - 32) * (float)u, r.top() + 14 + (r.height() - 28) * (float)w};
  }
};
SkColor flyCol(const V& v, int i) {
  static constexpr SkColor kDrum[5] = {0xFFFFB03A, 0xFFE9F27A, 0xFF8FE8B0, 0xFFFF7D5C, 0xFFF4A6E0};  // colour: which drum a firefly is: kick, hats, rim, toms, snare and clap
  static constexpr int kKind[16] = {0, 1, 4, 1, 2, 1, 3, 4, 1, 0, 1, 3, 2, 3, 1, 3};
  return v.text("kit", "drums") == "notes" ? SkColorSetRGB((U8CPU)(150 + 6 * i), (U8CPU)(235 - 5 * i), (U8CPU)(110 + 9 * i)) : kDrum[kKind[i & 15]];
}
void fliesPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const Meadow g(z);
  const double t = v("tog", 30);
  headline(c, a, "Fireflies", t < 35 ? "each blinks at its own speed" : t < 55 ? "they begin to hear each other" : t < 85 ? "a common beat" : "all in one rhythm");
  c->drawRoundRect(g.r, 4, 4, fill(white(.03f)));
  const int n = (int)clampd(std::lround(v("num", 10)), 2, 16);
  if (!a.under) for (int i = 0; i < n; ++i) { c->drawCircle(g.at(i), 8, fill(withAlpha(flyCol(v, i), .12f))); c->drawCircle(g.at(i), 3.2f, fill(withAlpha(flyCol(v, i), .85f))); }
  text(c, a, "Together", 10, g.bar.bottom() - 1, white(.6f), 9.5f);
  c->drawRoundRect(g.bar, 3, 3, fill(white(.07f)));
  c->drawRoundRect(SkRect::MakeLTRB(g.bar.left(), g.bar.top(), g.bar.left() + g.bar.width() * (float)clampd(t / 100, 0, 1), g.bar.bottom()), 3, 3, fill(withAlpha(a.col, .55f)));
}
bool fliesTold(const std::vector<float>& r) { return r.size() >= 18 && r[0] >= 2; }
void fliesMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard || !fliesTold(a.heard->report)) return;
  const auto& r = a.heard->report;
  const V v{a.d, a.s};
  const Meadow g(z);
  for (int i = 0; i < std::min(16, (int)r[0]); ++i) {
    const float u = std::clamp(r[(size_t)i + 2], 0.f, 1.f), f = std::pow(1 - u, 4.f) * (Heard::calm ? .4f : 1.f);
    const SkColor col = flyCol(v, i);
    const SkPoint p = g.at(i);
    if (f > .02f) { c->drawCircle(p, 7 + 9 * f, fill(withAlpha(col, .22f * f))); c->drawCircle(p, 5 + 4 * f, fill(withAlpha(col, .4f * f))); }
    c->drawCircle(p, 2.6f + 2.2f * f, fill(f > .5f ? SK_ColorWHITE : withAlpha(col, .5f + .5f * f)));
    SkPathBuilder arc;
    arc.addArc(SkRect::MakeLTRB(p.x() - 10, p.y() - 10, p.x() + 10, p.y() + 10), -90, 360 * u);
    c->drawPath(arc.detach(), stroke(withAlpha(col, .3f), 1.2f));
  }
  const float x = g.bar.left() + g.bar.width() * std::clamp(r[1], 0.f, 1.f);  // how much they agree right now
  c->drawRect(SkRect::MakeLTRB(x - 1, g.bar.top() - 2, x + 1, g.bar.bottom() + 2), fill(white(.9f)));
}
void fliesHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const V v{d, s};
  const Meadow g(z);
  const double t = clampd(v("tog", 30), 0, 100);
  o.push_back(handle("tog", g.bar.left() + g.bar.width() * (float)(t / 100), g.bar.centerY(), d.color, "Together " + pct(t), {"tog"}, [g](DeviceState& s, SkPoint p, SkPoint) { s.v["tog"] = std::round(clampd((p.x() - g.bar.left()) / g.bar.width() * 100, 0, 100)); }));
}

// ================================================================================================= Answer
struct Talk {
  SkRect l, r;
  explicit Talk(SkSize z) {
    const float m = z.width() / 2;
    l = SkRect::MakeLTRB(9, 38, m - 5, z.height() - 14);
    r = SkRect::MakeLTRB(m + 5, 38, z.width() - 9, z.height() - 14);
  }
};
struct White {  // the notes the example may use: the white keys
  uint16_t operator()(double) const { return 0xAB5; }
  int root(double) const { return 0; }
};
void bubble(SkCanvas* c, const SkRect& r, SkColor col, bool right) {
  c->drawRoundRect(r, 9, 9, fill(col));
  SkPathBuilder b;
  const float x = right ? r.right() - 16 : r.left() + 16, d = right ? -12.f : 12.f;
  b.moveTo(x, r.bottom() - 1).lineTo(x, r.bottom() + 9).lineTo(x + d, r.bottom() - 1).close();
  c->drawPath(b.detach(), fill(col));
}
void talkNotes(SkCanvas* c, const SkRect& box, const std::vector<play::Note>& v, double P, int lo, int hi, SkColor col, double at) {
  const SkRect r = box.makeInset(9, 9);
  for (auto& n : v) {
    const float x0 = r.left() + r.width() * (float)clampd(n.s / P, 0, 1), x1 = r.left() + r.width() * (float)clampd((n.s + n.l) / P, 0, 1), h = std::clamp(r.height() / (float)(hi - lo + 1) - 1, 3.f, 7.f);
    const float y = r.bottom() - r.height() * (float)clampd((n.p - lo + .5) / (hi - lo + 1), 0, 1);
    const bool on = at >= n.s / P && at < (n.s + n.l) / P;
    c->drawRoundRect(SkRect::MakeLTRB(x0, y - h / 2, std::max(x0 + 3, x1 - 1), y + h / 2), 2, 2, fill(on ? SK_ColorWHITE : col));
  }
  if (at >= 0 && at <= 1) c->drawRect(SkRect::MakeXYWH(r.left() + r.width() * (float)at, box.top() + 4, 1.5f, box.height() - 8), fill(white(.7f)));
}
void talkBoth(SkCanvas* c, const PicArgs& a, const Talk& g, const std::vector<play::Note>& q, const std::vector<play::Note>& n, double P, double at) {
  int lo = 127, hi = 0;
  for (auto* v : {&q, &n}) for (auto& x : *v) { lo = std::min(lo, x.p); hi = std::max(hi, x.p); }
  if (hi < lo) { lo = 60; hi = 72; }
  while (hi - lo < 11) { --lo; ++hi; }
  talkNotes(c, g.l, q, P, lo, hi, white(.6f), at < 1 ? at : -1);
  talkNotes(c, g.r, n, P, lo, hi, a.col, at >= 1 ? at - 1 : -1);
}
void answerPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const Talk g(z);
  const bool other = v.text("from", "own") == "track", pause = v.text("when", "turns") == "pause" && !other;
  headline(c, a, "Answer", pause ? "plays when you pause" : "you play, then it does, in turns");
  bubble(c, g.l, white(.07f), false);
  bubble(c, g.r, withAlpha(a.col, .16f), true);
  text(c, a, other ? "The other track" : "You", g.l.left() + 2, g.l.top() - 5, white(.75f), 9.5f, 0, true);
  text(c, a, v.text("turn", "1 bar"), g.l.right() - 2, g.l.top() - 5, white(.35f), 9, 2);
  text(c, a, "The answer", g.r.left() + 2, g.r.top() - 5, a.col, 9.5f, 0, true);
  if (a.under) return;
  // at rest: what it would say to a made-up phrase, by the engine's own rules
  const std::vector<play::Note> q = {{0, .5, 64, .8}, {.75, .25, 67, .7}, {1, .5, 69, .8}, {1.5, .5, 67, .7}, {2, .75, 64, .8}, {2.75, .25, 62, .7}, {3, 1, 60, .8}};
  std::array<play::Note, play::kAnswer> o;
  const int n = play::compose(q.data(), (int)q.size(), 4, v("free", 40) / 100, v("more", 0) / 100, (int)std::lround(v("up", 0)), (uint32_t)clampd(v("seed", 1), 1, 999), 0, White{}, o.data());
  talkBoth(c, a, g, q, {o.begin(), o.begin() + n}, 4, -1);
}
bool answerTold(const std::vector<float>& r) { return r.size() >= 5 && r[0] > 0 && r[1] >= 0; }
struct TalkKept { std::vector<play::Note> v; std::vector<char> has; size_t q = 0; };
void answerMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  if (!a.heard || !answerTold(a.heard->report)) return;
  const auto& r = a.heard->report;
  if (!a.heard->kept) a.heard->kept = std::make_shared<TalkKept>();
  TalkKept& k = *std::static_pointer_cast<TalkKept>(a.heard->kept);
  const size_t nq = (size_t)clampd(r[2], 0, play::kAnswer), all = nq + (size_t)clampd(r[3], 0, play::kAnswer);
  if (k.v.size() != all || k.q != nq) { k.v.assign(all, {}); k.has.assign(all, 0); k.q = nq; }
  for (size_t i = 5, j = (size_t)clampd(r[4], 0, 4096); i + 1 < r.size() && j < all; i += 2, ++j) { const int x = (int)r[i + 1]; k.v[j] = {r[i], (x % 1024) / 32., std::clamp(x / 1024, 0, 127), .8}; k.has[j] = 1; }
  std::vector<play::Note> q, n;
  for (size_t j = 0; j < all; ++j) if (k.has[j]) (j < nq ? q : n).push_back(k.v[j]);
  talkBoth(c, a, Talk(z), q, n, r[0], r[1]);
}

void none(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}

}  // namespace

void ownNotePics(std::map<std::string, InstPic>& o) {
  InstPic colony{286, colonyPaint, none};
  colony.press = colonyPress; colony.tools = &kCellTools; colony.tool = colonyTool; colony.told = colonyTold; colony.move = colonyMove;
  o["colny"] = colony;
  InstPic habit{286, habitPaint, habitHandles};
  habit.tap = habitTap; habit.told = habitTold; habit.move = habitMove;
  o["nhab"] = habit;
  InstPic metro{340, metroPaint, metroHandles};
  metro.tap = metroTap; metro.twice = metroTwice; metro.wheel = metroWheel; metro.told = metroTold; metro.move = metroMove;
  o["nmet"] = metro;
  InstPic flies{286, fliesPaint, fliesHandles};
  flies.jump = InstPic::Near; flies.told = fliesTold; flies.move = fliesMove;
  o["nffl"] = flies;
  InstPic talk{340, answerPaint, none};
  talk.told = answerTold; talk.move = answerMove;
  o["nans"] = talk;
}

}  // namespace fn::dev
