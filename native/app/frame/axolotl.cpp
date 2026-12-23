// Fortuan Native: the wireframe axolotl, see axolotl.h.
#include "frame/axolotl.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

#include "arrange/fortuan_logo.h"
#include "core/safe_text.h"
#include "core/ui/anim.h"
#include "core/ui/resources.h"
#include "frame/splash.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkVertices.h"

namespace fn::frame {
using namespace ui;

namespace {

struct V3 { float x, y, z; };
struct Edge { uint16_t a, b, ta, tb; float size; };
struct GillLine { bool barb; std::vector<V3> p; };
struct Eye { V3 c, n; float r; };
struct Mesh {
  std::vector<V3> v;
  std::vector<uint16_t> tri;
  std::vector<Edge> edge;
  std::vector<std::vector<V3>> fin;
  std::vector<GillLine> gill;
  Eye eye[2] = {};
  bool ok = false;
};

// the packed model, read once (see pack_axolotl.py for the layout)
const Mesh& mesh() {
  static Mesh m;
  static bool tried = false;
  if (tried) return m;
  tried = true;
  const res::Blob* b = res::find("art/axolotl.mesh");
  if (!b || b->size < 14 || std::memcmp(b->data, "AXO1", 4) != 0) return m;
  const uint8_t* d = (const uint8_t*)b->data;
  size_t at = 4;
  bool bad = false;
  auto u16 = [&]() -> uint16_t {
    if (at + 2 > b->size) { bad = true; return 0; }
    uint16_t x = (uint16_t)(d[at] | (d[at + 1] << 8));
    at += 2;
    return x;
  };
  auto f16 = [&] { return (int16_t)u16() / 24000.f; };
  auto v3 = [&] { V3 p; p.x = f16(); p.y = f16(); p.z = f16(); return p; };
  const size_t nv = u16(), nt = u16(), ne = u16(), nf = u16(), ng = u16();
  if (b->size < at + nv * 6 + nt * 6 + ne * 9) return m;
  m.v.resize(nv);
  for (V3& p : m.v) p = v3();
  m.tri.resize(nt * 3);
  for (uint16_t& i : m.tri) { i = u16(); bad |= i >= nv; }
  m.edge.resize(ne);
  for (Edge& e : m.edge) {
    e.a = u16(); e.b = u16(); e.ta = u16(); e.tb = u16();
    bad |= e.a >= nv || e.b >= nv || e.ta >= nt || (e.tb != 0xffff && e.tb >= nt);
  }
  for (Edge& e : m.edge) { if (at >= b->size) { bad = true; break; } e.size = d[at++] / 4000.f; }
  at += ne & 1;
  m.fin.resize(nf);
  for (auto& f : m.fin) { f.resize(u16()); if (at + f.size() * 6 > b->size) { bad = true; f.clear(); } for (V3& p : f) p = v3(); }
  m.gill.resize(ng);
  for (GillLine& g : m.gill) {
    g.barb = u16() != 0;
    g.p.resize(u16());
    if (at + g.p.size() * 6 > b->size) { bad = true; g.p.clear(); }
    for (V3& p : g.p) p = v3();
  }
  for (Eye& e : m.eye) { e.c = v3(); e.n = v3(); e.r = f16(); }
  m.ok = !bad;
  return m;
}

V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit3(V3 a) { const float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return l > 1e-9f ? V3{a.x / l, a.y / l, a.z / l} : V3{1, 0, 0}; }

SkColor mix(SkColor a, SkColor b, float t) {
  t = std::clamp(t, 0.f, 1.f);
  auto m = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetARGB(255, m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}

// what one picture needs, kept between pictures so that nothing is allocated while it turns
struct Scratch {
  std::vector<SkPoint> p;       // the corners on the picture
  std::vector<float> z;         // and how far away they are
  std::vector<uint8_t> front;   // per triangle: it faces us
  std::vector<uint16_t> idx;    // the triangles that face us
  std::vector<float> depth;     // the depth picture
  std::vector<SkPoint> seg[12];
  std::vector<SkPoint> side;    // a line's pieces moved sideways
};
Scratch& scratch() { static Scratch s; return s; }

constexpr int kShades = 8;      // brightness steps of the inner lines: seg[0..7]; seg[8] outline, seg[9] stalks, seg[10..11] barbs

}  // namespace

AxoLook axoGold() { return {}; }
AxoLook axoWhiteGold() {
  AxoLook k;
  k.line = SkColorSetRGB(238, 241, 255);
  k.gold = SkColorSetRGB(0xff, 0xe3, 0x91);
  k.fill = SkColorSetRGB(24, 28, 86);
  k.fade = 0.5f;
  return k;
}

bool drawAxolotl(SkCanvas* c, SkPoint centre, float unit, float turn, const AxoLook& k, float elev, float dist) {
  const Mesh& m = mesh();
  if (!m.ok || unit < 2) return false;
  Scratch& s = scratch();
  const float a = turn * (float)M_PI / 180, e = elev * (float)M_PI / 180;
  const float ca = std::cos(a), sa = std::sin(a), ce = std::cos(e), se = std::sin(e);
  // turned about the upright axis, then tipped towards us; y is the way into the picture
  auto turned = [&](V3 p) { const float x = ca * p.x - sa * p.y, y = sa * p.x + ca * p.y; return V3{x, ce * y - se * p.z, se * y + ce * p.z}; };
  auto place = [&](V3 q) { const float f = dist / (q.y + dist) * unit; return SkPoint{centre.x() + q.x * f, centre.y() - q.z * f}; };
  const size_t nv = m.v.size(), nt = m.tri.size() / 3;
  s.p.resize(nv);
  s.z.resize(nv);
  SkRect box = SkRect::MakeEmpty();
  float z0 = 1e9f, z1 = -1e9f;
  for (size_t i = 0; i < nv; ++i) {
    const V3 q = turned(m.v[i]);
    s.p[i] = place(q);
    s.z[i] = q.y;
    z0 = std::min(z0, q.y); z1 = std::max(z1, q.y);
    if (i == 0) box.setLTRB(s.p[0].x(), s.p[0].y(), s.p[0].x(), s.p[0].y());
    else {  // (SkRect::join leaves out a rectangle without a size)
      box.fLeft = std::min(box.fLeft, s.p[i].x()); box.fRight = std::max(box.fRight, s.p[i].x());
      box.fTop = std::min(box.fTop, s.p[i].y()); box.fBottom = std::max(box.fBottom, s.p[i].y());
    }
  }
  // the depth picture: the nearest body under every cell, from the triangles that face us
  const float cell = std::clamp(unit / 75, 0.8f, 2.5f);
  const int gw = std::min(900, (int)std::ceil(box.width() / cell) + 3), gh = std::min(900, (int)std::ceil(box.height() / cell) + 3);
  const float gx = box.left() - cell, gy = box.top() - cell;
  const float kFar = std::numeric_limits<float>::max();
  s.depth.assign((size_t)gw * gh, kFar);
  s.front.assign(nt, 0);
  s.idx.clear();
  for (size_t t = 0; t < nt; ++t) {
    const uint16_t* i = &m.tri[t * 3];
    const SkPoint A = s.p[i[0]], B = s.p[i[1]], C = s.p[i[2]];
    const float area = (B.x() - A.x()) * (C.y() - A.y()) - (C.x() - A.x()) * (B.y() - A.y());
    if (area >= 0) continue;  // its back is to us
    s.front[t] = 1;
    s.idx.insert(s.idx.end(), i, i + 3);
    const float ax = (A.x() - gx) / cell, ay = (A.y() - gy) / cell, bx = (B.x() - gx) / cell, by = (B.y() - gy) / cell, cx = (C.x() - gx) / cell, cy = (C.y() - gy) / cell;
    const int x0 = std::max(0, (int)std::floor(std::min({ax, bx, cx}))), x1 = std::min(gw - 1, (int)std::ceil(std::max({ax, bx, cx})));
    const int y0 = std::max(0, (int)std::floor(std::min({ay, by, cy}))), y1 = std::min(gh - 1, (int)std::ceil(std::max({ay, by, cy})));
    const float den = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (std::fabs(den) < 1e-9f) continue;
    const float za = s.z[i[0]], zb = s.z[i[1]], zc = s.z[i[2]];
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x) {
        const float px = x + 0.5f, py = y + 0.5f;
        const float u = ((px - ax) * (cy - ay) - (cx - ax) * (py - ay)) / den, v = ((bx - ax) * (py - ay) - (px - ax) * (by - ay)) / den;
        if (u < -0.02f || v < -0.02f || u + v > 1.02f) continue;
        const float z = za + (zb - za) * u + (zc - za) * v;
        float& dz = s.depth[(size_t)y * gw + x];
        if (z < dz) dz = z;
      }
  }
  // a point shows when no body is nearer than it in the cells around it
  auto shows = [&](SkPoint p, float z) {
    const int x = (int)std::floor((p.x() - gx) / cell), y = (int)std::floor((p.y() - gy) / cell);
    float farthest = -kFar;
    for (int j = y - 1; j <= y + 1; ++j)
      for (int i = x - 1; i <= x + 1; ++i) {
        if (i < 0 || j < 0 || i >= gw || j >= gh) return true;
        farthest = std::max(farthest, s.depth[(size_t)j * gw + i]);
      }
    return z <= farthest + 0.012f;
  };
  // a point is on the outline when there is no body at all beside it
  auto atRim = [&](SkPoint p) {
    const int x = (int)std::floor((p.x() - gx) / cell), y = (int)std::floor((p.y() - gy) / cell);
    for (int j = y - 2; j <= y + 2; ++j)
      for (int i = x - 2; i <= x + 2; ++i)
        if (i < 0 || j < 0 || i >= gw || j >= gh || s.depth[(size_t)j * gw + i] == kFar) return true;
    return false;
  };
  auto bright = [&](float z) { return 1 - k.fade * (z - z0) / (z1 - z0 + 1e-6f); };
  for (auto& g : s.seg) g.clear();
  for (const Edge& ed : m.edge) {
    const bool fa = s.front[ed.ta], fb = ed.tb == 0xffff ? fa : s.front[ed.tb];
    if (!fa && !fb) continue;
    const SkPoint A = s.p[ed.a], B = s.p[ed.b];
    const float z = (s.z[ed.a] + s.z[ed.b]) / 2;
    const SkPoint mid{(A.x() + B.x()) / 2, (A.y() + B.y()) / 2};
    if (!shows(mid, z)) continue;
    int to = kShades;  // the outline: where the body turns away from us and nothing of it is behind
    if (fa == fb || !atRim(mid)) {
      // (a fold inside the outline, a thigh in front of the belly, is a line like the others: drawn bold it made rings)
      const float lod = std::clamp(ed.size * unit / (k.lw * k.fine), 0.3f, 1.f);
      to = std::clamp((int)std::lround(bright(z) * lod * k.inner * kShades) - 1, 0, kShades - 1);
    }
    s.seg[to].push_back(A);
    s.seg[to].push_back(B);
  }
  for (const GillLine& g : m.gill) {
    SkPoint last{};
    float lz = 0;
    for (size_t i = 0; i < g.p.size(); ++i) {
      const V3 q = turned(g.p[i]);
      const SkPoint p = place(q);
      if (i && shows({(p.x() + last.x()) / 2, (p.y() + last.y()) / 2}, (q.y + lz) / 2 - 0.01f)) {
        auto& to = s.seg[!g.barb ? 9 : bright(q.y) > 1 - k.fade / 2 ? 10 : 11];
        to.push_back(last);
        to.push_back(p);
      }
      last = p;
      lz = q.y;
    }
  }

  SkPaint fill, line;
  fill.setColor(k.fill);
  line.setAntiAlias(true);
  line.setStyle(SkPaint::kStroke_Style);
  line.setStrokeCap(SkPaint::kRound_Cap);
  line.setStrokeJoin(SkPaint::kRound_Join);
  // the see-through fins first: one tinted shape each with its outline, the body is drawn over them
  for (const auto& f : m.fin) {
    if (f.size() < 3) continue;
    SkPath path;
    for (size_t i = 0; i < f.size(); ++i) { const SkPoint p = place(turned(f[i])); if (i) path.lineTo(p); else path.moveTo(p); }
    path.close();
    SkPaint tint;
    tint.setAntiAlias(true);
    tint.setColor(k.line);
    tint.setAlphaf(0.09f);
    c->drawPath(path, tint);
    line.setColor(mix(k.fill, k.line, 0.6f));
    line.setStrokeWidth(k.lw * 1.15f);
    c->drawPath(path, line);
  }
  if (!s.idx.empty())
    c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, (int)nv, s.p.data(), nullptr, nullptr, (int)s.idx.size(), s.idx.data()), SkBlendMode::kSrcOver, fill);
  const float px = c->getTotalMatrix().getMinScale();
  auto lines = [&](int i, SkColor col, float w) {
    if (s.seg[i].empty()) return;
    line.setColor(col);
    if (w * px < 1.3f) {  // a line of one pixel is a hairline: by far the cheapest
      line.setStrokeWidth(0);
      c->drawPoints(SkCanvas::kLines_PointMode, {s.seg[i].data(), s.seg[i].size()}, line);
      return;
    }
    if (w * px < 3.6f) {  // two or three pixels: so many hairlines side by side (stroking every piece costs five times as much)
      const int n = std::max(2, (int)std::lround(w * px));
      line.setStrokeWidth(0);
      for (int h = 0; h < n; ++h) {
        const float off = ((h + 0.5f) / n - 0.5f) * (w - 1 / px);
        s.side.resize(s.seg[i].size());
        for (size_t j = 0; j + 1 < s.seg[i].size(); j += 2) {
          const SkPoint A = s.seg[i][j], B = s.seg[i][j + 1];
          SkVector d{A.y() - B.y(), B.x() - A.x()};
          const float len = d.length();
          if (len > 1e-6f) d *= off / len;
          s.side[j] = A + d;
          s.side[j + 1] = B + d;
        }
        c->drawPoints(SkCanvas::kLines_PointMode, {s.side.data(), s.side.size()}, line);
      }
      return;
    }
    SkPathBuilder pb;  // wider still (a big splash): one path, stroked once
    for (size_t j = 0; j + 1 < s.seg[i].size(); j += 2) { pb.moveTo(s.seg[i][j]); pb.lineTo(s.seg[i][j + 1]); }
    line.setStrokeWidth(w);
    c->drawPath(pb.detach(), line);
  };
  for (int i = 0; i < kShades; ++i) lines(i, mix(k.fill, k.line, (i + 1) / (float)kShades), k.lw);
  lines(kShades, k.line, k.sil);
  lines(11, mix(k.fill, k.gold, (1 - k.fade * 0.75f) * 0.9f), k.gw);
  lines(10, mix(k.fill, k.gold, 0.9f), k.gw);
  lines(9, mix(k.fill, k.gold, 1 - k.fade * 0.3f), k.gw * 2);
  // the eyes last and always: bright when they face us, fainter and open when they are on the far side of the head
  for (const Eye& ey : m.eye) {
    const V3 t1 = unit3(cross(ey.n, {0, 0, 1})), t2 = cross(ey.n, t1);
    const V3 cc{ey.c.x + ey.n.x * ey.r * 0.15f, ey.c.y + ey.n.y * ey.r * 0.15f, ey.c.z + ey.n.z * ey.r * 0.15f};
    SkPath ring[2];
    float area = 0, w = 0;
    for (int r = 0; r < 2; ++r) {
      const float rr = ey.r * (r ? 0.62f : 1.45f);
      SkPoint first{}, last{};
      float lo = 1e9f, hi = -1e9f, lo2 = 1e9f, hi2 = -1e9f;
      for (int i = 0; i < 28; ++i) {
        const float th = i * 2 * (float)M_PI / 28, co = std::cos(th) * rr, si = std::sin(th) * rr;
        const SkPoint p = place(turned({cc.x + t1.x * co + t2.x * si, cc.y + t1.y * co + t2.y * si, cc.z + t1.z * co + t2.z * si}));
        if (i) { ring[r].lineTo(p); if (!r) area += last.x() * p.y() - p.x() * last.y(); } else { ring[r].moveTo(p); first = p; }
        last = p;
        lo = std::min(lo, p.x()); hi = std::max(hi, p.x()); lo2 = std::min(lo2, p.y()); hi2 = std::max(hi2, p.y());
      }
      ring[r].close();
      if (!r) { area += last.x() * first.y() - first.x() * last.y(); w = std::max(hi - lo, hi2 - lo2) / 2; }
    }
    const float facing = -(area / 2) / ((float)M_PI * w * w + 1e-9f);  // 1 = it faces us, -1 = away
    float t = std::clamp((facing + 0.15f) / 0.5f, 0.f, 1.f);
    t = t * t * (3 - 2 * t);
    const SkColor g = mix(k.fill, k.gold, 0.42f + 0.58f * t);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(k.fill);
    p.setAlphaf(t);
    c->drawPath(ring[0], p);
    line.setColor(g);
    line.setStrokeWidth(std::max(k.gw * 1.3f, 1.2f));
    c->drawPath(ring[0], line);
    p.setColor(g);
    c->drawPath(ring[1], p);
  }
  return true;
}

// ---- the turning cards -------------------------------------------------------------------------------------------

namespace {
std::vector<AxolotlCard*>& cards() { static std::vector<AxolotlCard*> v; return v; }
double clockNow() {
  if (axolotlHost().clock) return axolotlHost().clock();
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}  // namespace

AxoHost& axolotlHost() { static AxoHost h; return h; }

void axolotlTimeUp() {
  for (AxolotlCard* v : cards()) v->step();
}

void axolotlTurn() {
  for (AxolotlCard* v : cards()) {
    if (v->moves()) v->arm();
    else v->fLast = -1;  // it stands: the next start does not jump
  }
}

AxolotlCard::AxolotlCard() { cards().push_back(this); tip = "About Fortuan"; }
AxolotlCard::~AxolotlCard() { auto& v = cards(); v.erase(std::remove(v.begin(), v.end(), this), v.end()); }

bool AxolotlCard::moves() const {
  const AxoHost& h = axolotlHost();
  if (!window() || !h.later || Tween::instant || (h.front && !h.front())) return false;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

void AxolotlCard::arm() {
  if (fArmed || !moves()) return;
  fArmed = true;
  if (fLast < 0) fLast = clockNow();
  axolotlHost().later(kStep);
}

void AxolotlCard::step() {
  if (!fArmed) return;
  const double now = clockNow();
  if (now < fLast + kStep * 0.6) return;  // another timer's call: ours comes yet
  fArmed = false;
  if (!moves()) { fLast = -1; return; }
  fTurn = std::fmod(fTurn + (float)(std::min(now - fLast, 2 * kStep) * 360 / kRound), 360.f);
  fLast = now;
  overlayMoved();
  arm();
}

std::string AxolotlCard::describe() const { return "Fortuan " + artVersionLine(); }

bool AxolotlCard::pointer(const PointerEvent& e, SkPoint p) {
  if (!onClick || e.button != 0) return false;
  if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) onClick();
  return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
}

bool AxolotlCard::key(const KeyEvent& e) {
  if (!onClick || e.key != Key::Enter) return false;
  onClick();
  return true;
}

namespace {
constexpr SkColor kCard = 0xff090b26;  // the logo's deep navy
constexpr float kText = 48;            // room for the two lines under the axolotl
}  // namespace

void AxolotlCard::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (b.isEmpty()) return;
  SkPaint bg;
  bg.setAntiAlias(true);
  bg.setColor(kCard);
  c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), bg);
  bg.setStyle(SkPaint::kStroke_Style);
  bg.setStrokeWidth(1);
  bg.setColor(SkColorSetARGB(70, 0x4a, 0x56, 0xc8));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 5.5f, 5.5f), bg);
  // the axolotl, and over it the logo, the name and the version, are the overlay's: its tail may pass behind them
  useOverlay();
  arm();
}

void AxolotlCard::paintOverlay(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float h = b.height() - kText;
  if (h < 20) return;
  // white with gold gills and eyes; every line a hairline, the outline too (Ilja, 23 Dec 2026)
  AxoLook k = axoWhiteGold();
  k.fill = SkColorSetRGB(16, 19, 60);
  k.lw = 0.4f; k.gw = 0.4f; k.sil = 0.4f; k.fine = 9; k.inner = 0.6f;
  // it sits low in the card (Ilja, 23 Dec 2026: lower, the tail may go behind the logo): 20 points of air over the
  // gills, and at some angles the tail reaches down behind the name
  const float unit = std::min((b.width() - 12) / (2 * kAxoSide), (h + 8) / (kAxoUp + kAxoDown));
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(b.makeInset(1, 1), 5, 5), true);
  drawAxolotl(c, {b.centerX(), b.top() + 20 + kAxoUp * unit}, unit, fTurn, k, 10, 8);
  c->restore();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SK_ColorWHITE);
  // the logo and the name are one mark, as on the splash (Ilja, 23 Dec 2026): the pill as tall as the capitals, on the
  // name's baseline, the name right after the end line, the dots under the baseline; the pair is centred
  const SkFont name = x.text.inter(700, 17);
  const float base = b.bottom() - 29, lu = 17 * 0.727f / 390, gap = 5;   // Inter's capitals: 0.727 of its size; the pill is 390 tall
  const float logoW = (867 - 69.8f) * lu, left = b.centerX() - (logoW + gap + utf8::width(name, "Fortuan")) / 2;
  ui::LogoLook logo;
  logo.cut = kCard;
  logo.dots = true;
  logo.unit = lu;
  logo.waveWidth = 48;   // a small picture takes the heavier wave
  const SkPoint mid{left + (logo.mid - 69.8f) * lu, base - (707 - 609.55f) * lu};
  ui::drawFortuanLogo(c, SkRect::MakeLTRB(mid.fX - 1, mid.fY - 1, mid.fX + 1, mid.fY + 1), logo);
  utf8::draw(c, "Fortuan", left + logoW + gap, base, name, p);
  const SkFont ver = x.text.inter(400, 10);
  p.setColor(SkColorSetARGB(205, 0xcd, 0xd4, 0xfa));
  const std::string& v = artVersionLine();
  utf8::draw(c, v, b.centerX() - utf8::width(ver, v) / 2, b.bottom() - 10, ver, p);
}

}  // namespace fn::frame
