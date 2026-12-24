// Fortuan Native: notes that glide, drawn and edited (Ilja's picks of 23 Dec 2026: G2 drag a note's end onto the next one, G3 a
// double-click adds a point, G4 the Slide tool; board R2-G). A glide is part of its note: one body in the note's colour and
// light, at the real pitch, in the same mesh as every other note. The path itself: glide.h.
#include <algorithm>
#include <cmath>
#include <map>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "scene.h"
#include "pianoroll/glide.h"
#include "pianoroll/note_light.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
constexpr float kDotR = 4, kDotHit = 7;
constexpr float kOff = 28;  // a point dragged this far past its note is gone
SkColor strong(const Theme& th, bool pic) { return !pic && th.light ? mix(kAmber, SK_ColorBLACK, 0.6f) : (SkColor)kAmber; }
std::string semis(double v) {
  char t[16];
  std::snprintf(t, sizeof t, "%+g", std::round(v * 100) / 100);
  return t;
}
}  // namespace

// =====================================================================================================================
// where it is
float PrCanvas::pitchY(double q) const {
  q = std::clamp(q, 0.0, 127.0);
  if (!folded()) return RUL + float(127 - q + 0.5) * rowH - y0;
  int lo = (int)std::floor(q), hi = (int)std::ceil(q);  // the shown rows below and above it
  while (lo >= 0 && fFoldRow[(size_t)lo] < 0) --lo;
  while (hi <= 127 && fFoldRow[(size_t)hi] < 0) ++hi;
  if (lo < 0 && hi > 127) return RUL;
  if (lo < 0) lo = hi;
  if (hi > 127) hi = lo;
  const float a = (float)fFoldRow[(size_t)lo], b = (float)fFoldRow[(size_t)hi], k = hi == lo ? 0 : float((q - lo) / (hi - lo));
  return RUL + (a + (b - a) * k + 0.5f) * rowH - y0;
}

double PrCanvas::pitchAtY(float y) const {
  const float r = (y - RUL + y0) / rowH - 0.5f;
  if (!folded()) return std::clamp(127.0 - r, 0.0, 127.0);
  const int n = (int)fFoldP.size(), i = std::clamp((int)std::floor(r), 0, n - 1), k = std::min(i + 1, n - 1);
  return fFoldP[(size_t)i] + (fFoldP[(size_t)k] - fFoldP[(size_t)i]) * std::clamp(double(r) - i, 0.0, 1.0);
}

int PrCanvas::glidePitch(float y, bool free, double* v) const {
  y = std::clamp(y, RUL + 1.f, gridBottom() - 1);
  int p = pitchAt(y);
  if (fR->scaleLock && fR->scale > 0) p = pr::lockPitch(p, fR->root, pr::scales()[(size_t)fR->scale].mask);
  *v = free ? std::round(pitchAtY(y) * 20) / 20 : p;
  return p;
}

std::vector<PrCanvas::Part> PrCanvas::partsOf(const pr::Note& n) const {
  const SkRect r = noteRect(n);
  pr::Glide g = pr::glideOf(n);
  if (g.empty() || fR->drums()) return {{r, 0, true}};
  const float H = r.height() / 2;
  std::vector<Part> out;
  auto add = [&](double t0, double t1, double v0, double v1) {
    const float a = r.left() + float(t0) * r.width(), z = r.left() + float(t1) * r.width(), y0_ = pitchY(n.p + v0), y1_ = pitchY(n.p + v1);
    if (z - a < 0.01f) return;
    if (v0 == v1 && !out.empty() && out.back().flat && out.back().v == v0) { out.back().r.fRight = z; return; }
    out.push_back({SkRect::MakeLTRB(a, std::min(y0_, y1_) - H, z, std::max(y0_, y1_) + H), v0, v0 == v1});
  };
  if (g.front().t > 0) add(0, g.front().t, g.front().v, g.front().v);
  for (size_t i = 1; i < g.size(); ++i) {
    if (g[i].v == g[i - 1].v) { add(g[i - 1].t, g[i].t, g[i].v, g[i].v); continue; }
    for (int k = 0; k < 4; ++k) {
      const double a = g[i - 1].t + (g[i].t - g[i - 1].t) * k / 4, z = g[i - 1].t + (g[i].t - g[i - 1].t) * (k + 1) / 4;
      add(a, z, pr::glideAt(g, a), k == 3 ? g[i].v : pr::glideAt(g, z));
    }
  }
  if (g.back().t < 1) add(g.back().t, 1, g.back().v, g.back().v);
  if (out.empty()) out.push_back({r, 0, true});
  return out;
}

SkRect PrCanvas::noteBox(const pr::Note& n) const {
  SkRect b = noteRect(n);
  if (!bent(n)) return b;
  const float H = b.height() / 2, l = b.left(), r = b.right();
  float t = 1e9f, f = -1e9f;
  for (const pr::GlidePt& q : pr::glideOf(n)) { const float y = pitchY(n.p + q.v); t = std::min(t, y - H); f = std::max(f, y + H); }
  return SkRect::MakeLTRB(l, t, r, f);
}

bool PrCanvas::overNote(const pr::Note& n, SkPoint p) const {
  const SkRect r = noteRect(n);
  if (p.x() < r.left() || p.x() >= r.right()) return false;
  const pr::Glide g = pr::glideOf(n);
  const float H = r.height() / 2 + 1;
  for (int k = -4; k <= 4; ++k) {  // within a disc of the note's height around its path
    const float px = std::clamp(p.x() + H * k / 4, r.left(), r.right());
    if (std::fabs(p.y() - pitchY(n.p + pr::glideAt(g, (px - r.left()) / r.width()))) <= std::sqrt(std::max(0.f, H * H - (px - p.x()) * (px - p.x())))) return true;
  }
  const float a = pitchY(n.p + pr::glideAt(g, (p.x() - 0.5f - r.left()) / r.width())), z = pitchY(n.p + pr::glideAt(g, (p.x() + 0.5f - r.left()) / r.width()));
  return p.y() >= std::min(a, z) && p.y() <= std::max(a, z);  // a slide as steep as a wall
}

SkPoint PrCanvas::glideDot(const pr::Note& n, int k) const {
  const pr::Glide g = pr::glideOf(n);
  const SkRect r = noteRect(n);
  if (k < 0 || k >= (int)g.size()) return {r.left(), r.centerY()};
  return {r.left() + float(g[(size_t)k].t) * r.width(), pitchY(n.p + g[(size_t)k].v)};
}

bool PrCanvas::dotsShown(int i) const {
  if (i < 0 || i >= (int)fR->notes.size() || rowH < 6) return false;
  if (!mine(fR->notes[(size_t)i]) || !bent(fR->notes[(size_t)i])) return false;
  if (fG == G::Dot || fG == G::Bend) return i == fIdx;
  using T = PianoRoll::Tool;
  return fR->tool == T::Slide || ((fR->tool == T::Select || fR->tool == T::Draw) && i < (int)fR->sel.size() && fR->sel[(size_t)i]);
}

int PrCanvas::glideDotAt(SkPoint p, int* note) const {
  int best = -1;
  float d = kDotHit;
  for (int i = (int)fR->notes.size() - 1; i >= 0; --i) {
    if (!dotsShown(i)) continue;
    const pr::Note& n = fR->notes[(size_t)i];
    if (const SkRect b = noteBox(n).makeOutset(kDotHit, kDotHit); !b.contains(p.x(), p.y())) continue;
    const pr::Glide g = pr::glideOf(n);
    for (int k = 0; k < (int)g.size(); ++k) {
      if (g[(size_t)k].t <= 0 && g[(size_t)k].v == 0) continue;  // where every note starts: no point to see
      if (const float q = SkPoint::Distance(glideDot(n, k), p); q < d) { d = q; best = k; *note = i; }
    }
  }
  return best;
}

// =====================================================================================================================
// drawing: a disc as high as the note, moved along its path. Rests stand on whole pixels like every note; the slides' sides
// are soft over a pixel. Every column has its colours, so the light of selected notes falls on it as on the others
void PrCanvas::meshGlide(NoteMesh& m, const pr::Note& n, SkColor fill, SkColor edge, SkColor lamp, const SkRect* lamps, int lampsN) const {
  const pr::Glide g = pr::glideOf(n);
  const SkRect r = noteRect(n);
  const float W = bounds().width(), l = std::max(r.left(), KEYW - 8), q = std::min(r.right(), W + 8);
  if (q <= l) return;
  const float e = std::max(1.f / m.ky, r.height() >= 6 ? std::round(m.ky) / m.ky : 1.f / m.ky), hx = m.h, hy = 0.5f / m.ky;
  const float base = pitchY(n.p), top = m.y(base - r.height() / 2), foot = std::max(m.y(base + r.height() / 2), top + 1 / m.ky), H = (foot - top) / 2;
  const bool thin = 2 * H < 3 * e || r.width() < 4 * e + 1;  // too small for an outline: only its colour
  if (thin) fill = edge;
  auto row = [&](int p) { return m.y(pitchY(p) - H) + H; };
  auto mid = [&](float x) {
    const double p = std::clamp(n.p + pr::glideAt(g, (x - r.left()) / r.width()), 0.0, 127.0), a = std::floor(p);
    const float y = row((int)a);
    return p == a ? y : y + (row((int)a + 1) - y) * float(p - a);
  };
  const int N = std::max(2, (int)std::ceil(q - l) + 1);
  const float dx = (q - l) / (N - 1), Hi = std::max(0.f, H - e);
  const int pad = std::clamp((int)std::ceil(H / dx), 1, 64);
  static thread_local std::vector<float> cy;
  struct Row { float t, it, ib, b; };  // the outline's and the body's top and bottom
  static thread_local std::vector<Row> rows;
  cy.resize((size_t)(N + 2 * pad));
  rows.resize((size_t)N);
  for (int i = 0; i < (int)cy.size(); ++i) cy[(size_t)i] = mid(std::clamp(l + (i - pad) * dx, r.left(), r.right()));
  for (int i = 0; i < N; ++i) {
    const float c0 = cy[(size_t)(i + pad)];
    Row w{c0 - H, c0 - Hi, c0 + Hi, c0 + H};
    for (int k = -pad; k <= pad; ++k) {
      const float y = cy[(size_t)(i + pad + k)], d = std::fabs(k * dx);
      if (y == c0) continue;
      if (d <= H) { const float s = std::sqrt(H * H - d * d); w.t = std::min(w.t, y - s); w.b = std::max(w.b, y + s); }
      if (d <= Hi) { const float s = std::sqrt(Hi * Hi - d * d); w.it = std::min(w.it, y - s); w.ib = std::max(w.ib, y + s); }
    }
    rows[(size_t)i] = w;
  }
  struct Col { float x = 0; float y[8]; SkColor c[8]; };
  auto softness = [&](float a, float b) { const float s = std::fabs(b - a) / dx; return s < 0.02f ? 0.f : hy * std::min(3.f, std::sqrt(1 + s * s)) * std::min(1.f, s * 4); };
  auto col = [&](float x, bool cap, float alpha) {
    Col o;
    o.x = x;
    const float f = std::clamp((x - l) / dx, 0.f, float(N - 1));
    const int i = std::min((int)f, N - 2);
    const float k = f - i;
    const Row &a = rows[(size_t)i], &b = rows[(size_t)i + 1];
    auto mixed = [&](float u, float v) { return u == v ? u : u + (v - u) * k; };
    const float t = mixed(a.t, b.t), it = mixed(a.it, b.it), ib = mixed(a.ib, b.ib), bt = mixed(a.b, b.b);
    const float st = softness(a.t, b.t), si = softness(a.it, b.it), sj = softness(a.ib, b.ib), sb = softness(a.b, b.b);
    const float ys[8] = {t - st, t + st, it - si, it + si, ib - sj, ib + sj, bt - sb, bt + sb};
    SkColor in = cap ? edge : fill, et = edge, eb = edge;
    if (lampsN) {
      const float cx = std::clamp(x, l, q), my = (t + bt) / 2;
      et = lit(edge, lamp, std::min(1.f, lightAt(lamps, lampsN, cx, t, 0, -1, kReach) * 1.6f));
      eb = lit(edge, lamp, std::min(1.f, lightAt(lamps, lampsN, cx, bt, 0, 1, kReach) * 1.6f));
      in = cap ? lit(edge, lamp, std::min(1.f, lightAt(lamps, lampsN, cx, my, x < (l + q) / 2 ? -1.f : 1.f, 0, kReach) * 1.6f)) : lit(fill, lamp, lightAt(lamps, lampsN, cx, my, 0, 0, kReach * 0.75f) * kBodyLight);
    }
    const SkColor cs[8] = {SkColorSetA(et, 0), et, et, in, in, eb, eb, SkColorSetA(eb, 0)};
    for (int j = 0; j < 8; ++j) {
      o.y[j] = j ? std::max(o.y[j - 1], ys[j]) : ys[j];
      o.c[j] = alpha >= 1 ? cs[j] : SkColorSetA(cs[j], (U8CPU)std::lround(SkColorGetA(cs[j]) * alpha));
    }
    return o;
  };
  auto strip = [&](const Col& a, const Col& b) {
    if (b.x <= a.x) return;
    for (int j = 0; j < 7; ++j) {
      if (a.y[j + 1] <= a.y[j] && b.y[j + 1] <= b.y[j]) continue;
      if (!((SkColorGetA(a.c[j]) | SkColorGetA(a.c[j + 1]) | SkColorGetA(b.c[j]) | SkColorGetA(b.c[j + 1])))) continue;
      m.p.insert(m.p.end(), {{a.x, a.y[j]}, {b.x, b.y[j]}, {a.x, a.y[j + 1]}, {b.x, b.y[j]}, {b.x, b.y[j + 1]}, {a.x, a.y[j + 1]}});
      m.k.insert(m.k.end(), {a.c[j], b.c[j], a.c[j + 1], b.c[j], b.c[j + 1], a.c[j + 1]});
    }
  };
  const bool head = l == r.left(), tail = q == r.right();
  Col was = col(head ? l - hx : l, head, head ? 0 : 1);
  auto to = [&](float x, bool cap, float alpha) { const Col c = col(x, cap, alpha); strip(was, c); was = c; };
  if (head) { to(l + hx, true, 1); if (!thin) { to(l + e - hx, true, 1); to(l + e + hx, false, 1); } }
  const float from = was.x, end = !tail ? q : thin ? q - hx : q - e - hx;
  int last = -1;
  for (int i = 0; i < N; ++i) {
    const float x = l + i * dx;
    if (x <= from + 0.05f || x >= end - 0.05f) continue;
    auto same = [&](int a, int b) { const Row &u = rows[(size_t)a], &v = rows[(size_t)b]; return u.t == v.t && u.b == v.b && u.it == v.it && u.ib == v.ib; };
    const bool rest = i > 0 && i + 1 < N && same(i, i - 1) && same(i, i + 1);
    if (rest && (!lampsN || (last >= 0 && i - last < 9))) continue;  // along a rest: one long piece, or some for the light
    to(x, false, 1);
    last = i;
  }
  to(end, false, 1);
  if (tail) { if (!thin) { to(q - e + hx, true, 1); to(q - hx, true, 1); } to(q + hx, true, 0); }
}

void PrCanvas::drawGlideRows(SkCanvas* c, const Ctx& x) {
  if ((fG != G::Dot && fG != G::Bend && fJoin < 0) || !fMoved || fIdx < 0) return;
  const int at = fJoin >= 0 && fJoin < fIdx ? fIdx - 1 : fIdx;
  if (at >= (int)fR->notes.size()) return;
  const pr::Note& n = fR->notes[(size_t)at];
  bool on[128] = {};
  for (const pr::GlidePt& g : pr::glideOf(n)) {
    const double p = n.p + g.v;
    if (g.v == 0 || p < 0 || p > 127 || std::fabs(p - std::round(p)) > 0.01 || on[(int)std::lround(p)]) continue;
    on[(int)std::lround(p)] = true;
    const float y = pitchY(std::round(p)) - rowH / 2;
    c->drawRect(SkRect::MakeLTRB(KEYW, y, bounds().width(), y + rowH), fillP(withAlpha(strong(x.th, fR->inClip), 0.16f)));
  }
}

void PrCanvas::drawGlideDots(SkCanvas* c, const Ctx& x) {
  const auto& N = fR->notes;
  const SkColor amber = strong(x.th, fR->inClip);
  int one = -1;  // the note that says how far it goes: the one in hand, or the only selected one
  if (fG == G::Dot || fG == G::Bend) one = fIdx;
  else if (fR->selCount() == 1) one = fR->selected().front();
  SkPaint ring = lineP(amber, 1.8f), dark = fillP(0xff12141b);
  ring.setAntiAlias(true);
  dark.setAntiAlias(true);
  for (int i = 0; i < (int)N.size(); ++i) {
    if (!dotsShown(i)) continue;
    const pr::Note& n = N[(size_t)i];
    if (const SkRect b = noteBox(n); b.right() < KEYW || b.left() > bounds().width()) continue;
    const pr::Glide g = pr::glideOf(n);
    const float R = std::min(kDotR, rowH * 0.4f);
    for (int k = 0; k < (int)g.size(); ++k) {
      if (g[(size_t)k].t <= 0 && g[(size_t)k].v == 0) continue;
      const SkPoint p = glideDot(n, k);
      c->drawCircle(p, R, dark);
      c->drawCircle(p, R, ring);
    }
    if (i != one) continue;
    const SkFont f = x.text.inter(700, 9.5f);
    SkRect before = SkRect::MakeEmpty();
    for (int k = 0; k < (int)g.size(); ++k) {
      const double v = g[(size_t)k].v, prev = k ? g[(size_t)k - 1].v : 0;
      if (v == prev || v == 0) continue;
      const std::string s = semis(v);
      const SkPoint p = glideDot(n, k);
      const float w = utf8::width(f, s) + 10, h = 14, H = noteRect(n).height() / 2, away = std::max(H, R + 1) + 4;
      const bool up = k ? v > prev : g.size() > 1 && v > g[1].v;  // on the outer side of the bend
      float y = up ? p.y() - away - h : p.y() + away;
      if (y < RUL + 1) y = p.y() + away;
      if (y + h > gridBottom() - 1) y = p.y() - away - h;
      const SkRect b = SkRect::MakeXYWH(std::clamp(p.x() - w / 2, KEYW + 2, std::max(KEYW + 2, bounds().width() - w - 2)), y, w, h);
      if (SkRect::Intersects(b.makeOutset(2, 0), before) && k != fDot) continue;
      before = b;
      SkPaint face = fillP(amber);
      face.setAntiAlias(true);
      c->drawRoundRect(b, h / 2, h / 2, face);
      utf8::draw(c, s, b.left() + 5, b.centerY() + 3.4f, f, fillP(!fR->inClip && x.th.light ? SK_ColorWHITE : 0xff1d1604));
    }
  }
  if (fG == G::Bend && fIdx < 0 && fMoved) {  // drawn towards a note, not there yet
    ring.setStrokeWidth(3);
    ring.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(fP0, fP1, ring);
  }
}

// =====================================================================================================================
// the hand
bool PrCanvas::glideDown(const PointerEvent& e, SkPoint p, int hit) {
  using T = PianoRoll::Tool;
  PianoRoll* R = fR;
  const T tool = R->tool;
  if (tool != T::Select && tool != T::Draw && tool != T::Slide) return false;
  const bool prim = e.mods & (kPrimary | kCtrl);
  if (R->drums()) {  // hits do not slide
    if (tool != T::Slide || e.button != 0 || prim) return false;
    if (hit >= 0) R->selectIdx({hit}, false);
    if (R->window()) R->window()->notify("The hits of a drum kit do not slide.", 0);
    return true;
  }
  fDotTime = fDotGone = fDotNew = fBent = false;
  fInto = -1;
  int note = -1;
  if (const int k = prim ? -1 : glideDotAt(p, &note); k >= 0) {
    pr::Note& n = R->notes[(size_t)note];
    if (e.button == 1 || e.clicks == 2) {  // away with it
      pr::Glide g = pr::glideOf(n);
      if (k == 0) g[0].v = g.size() > 1 ? g[1].v : 0;  // where it starts: without a scoop
      else g.erase(g.begin() + k);
      if (std::all_of(g.begin(), g.end(), [](const pr::GlidePt& q) { return q.v == 0; })) g.clear();
      pr::setGlide(n, g);
      fRight = false;
      R->commit("Remove glide point");
      return true;
    }
    if (!R->sel[(size_t)note]) R->selectIdx({note}, false);
    fIdx = note;
    fDot = k;
    fG = G::Dot;
  } else if (e.button == 0 && e.clicks == 2 && hit >= 0 && !prim && !fWasPlaced) {  // a new point, in the hand right away
    if (!R->sel[(size_t)hit]) R->selectIdx({hit}, false);
    pr::Note& n = R->notes[(size_t)hit];
    const SkRect r = noteRect(n);
    const double t = std::clamp(double(p.x() - r.left()) / r.width(), 0.01, 0.99);
    pr::Glide g = pr::glideOf(n);
    const double v = pr::glideAt(g, t);
    if (g.empty() || g.front().t > 0) g.insert(g.begin(), {0, g.empty() ? 0 : g.front().v, false});
    fDot = 1;
    while (fDot < (int)g.size() && g[(size_t)fDot].t < t) ++fDot;
    g.insert(g.begin() + fDot, {t, v, R->opts.slideSoft});
    pr::setGlide(n, g);
    fIdx = hit;
    fDotNew = true;
    fG = G::Dot;
  } else if (tool == T::Slide && e.button == 0 && !prim) {
    if (hit >= 0) R->selectIdx({hit}, false);
    fIdx = hit;
    fDot = -1;
    fP1 = p;
    fG = G::Bend;
  } else {
    return false;
  }
  fBase = R->notes;
  fSel0 = R->sel;
  if (fIdx >= 0) {
    const pr::Note& n = fBase[(size_t)fIdx];
    fLastPitch = n.p + (fDot >= 0 ? (int)std::lround(pr::glideOf(n)[(size_t)fDot].v) : 0);
    R->hear({std::clamp(fLastPitch, 0, 127)}, (float)n.v);
  }
  invalidate();
  return true;
}

void PrCanvas::dotTo(SkPoint p, uint32_t mods) {
  PianoRoll* R = fR;
  const pr::Note& was = fBase[(size_t)fIdx];
  pr::Glide g = pr::glideOf(was);
  const int last = (int)g.size() - 1;
  const SkRect r = noteRect(was);
  const float dx = p.x() - fP0.x(), dy = p.y() - fP0.y();
  const pr::GlidePt q0 = g[(size_t)fDot];
  if (!fBent && std::fabs(dx) > std::fabs(dy) && (q0.t <= 0 || q0.t >= 1)) {  // a point on the note's end, pulled sideways: the end
    fG = q0.t <= 0 ? G::ResizeL : G::ResizeR;
    return;
  }
  fBent = true;
  R->notes = fBase;
  pr::Note& n = R->notes[(size_t)fIdx];
  fDotGone = fDot > 0 && (p.x() < r.left() - kOff || p.x() > r.right() + kOff || p.y() < RUL - 4 || p.y() > gridBottom() + 4);
  if (fDotGone) {
    g.erase(g.begin() + fDot);
    if (std::all_of(g.begin(), g.end(), [](const pr::GlidePt& k) { return k.v == 0; })) g.clear();
  } else {
    pr::GlidePt& q = g[(size_t)fDot];
    if (const bool free = mods & kShift; free || std::fabs(dy) > rowH * 0.4f) {
      double v;
      glidePitch(pitchY(was.p + q0.v) + dy, free, &v);
      q.v = std::clamp(v - was.p, -pr::kGlideMost, pr::kGlideMost);
    }
    if (std::fabs(dx) > 4) fDotTime = true;
    if (fDotTime && q0.t > 0 && q0.t < 1) {
      double b = was.s + q0.t * was.l + dx / ppb;
      double step = (mods & kAlt) ? 0 : R->snap;
      while (step > was.l / 4 + 1e-9) step /= 2;  // a point needs places inside its note
      if (step > 0) b = std::round(b / step) * step;
      const double gap = std::min(0.01, 1 / 128.0 / was.l);
      const double lo = g[(size_t)fDot - 1].t + (fDot > 1 ? gap : 0.002), hi = fDot < last ? g[(size_t)fDot + 1].t - (g[(size_t)fDot + 1].t >= 1 ? 0.002 : gap) : 0.998;
      q.t = std::clamp((b - was.s) / was.l, std::min(lo, hi), std::max(lo, hi));
    }
    if (const int now = std::clamp(was.p + (int)std::lround(q.v), 0, 127); now != fLastPitch) { fLastPitch = now; R->hear({now}, (float)was.v); }
  }
  pr::setGlide(n, g);
  invalidate();
}

void PrCanvas::bendTo(SkPoint p, uint32_t mods) {
  PianoRoll* R = fR;
  const bool free = mods & kShift;
  const SkPoint before = fP1;
  fP1 = p;
  if (joinAt(p, fIdx < 0 ? 0 : -1)) { fBent = true; return; }
  R->notes = fBase;
  R->sel = fSel0;
  fBent = false;
  double v;
  if (fInto < 0 && fIdx < 0) {  // the first note the line meets
    const int k = std::max(1, (int)std::ceil(SkPoint::Distance(before, p) / 3));
    for (int i = 0; i <= k && fInto < 0; ++i) fInto = noteIn(fBase, {before.x() + (p.x() - before.x()) * i / k, before.y() + (p.y() - before.y()) * i / k});
    if (fInto < 0) { invalidate(); return; }
  }
  const bool into = fInto >= 0;
  if (into) {
    fIdx = fInto;
    std::fill(R->sel.begin(), R->sel.end(), 0);
    R->sel[(size_t)fIdx] = 1;
  }
  pr::Note& n = R->notes[(size_t)fIdx];
  const int now = glidePitch(into ? fP0.y() : p.y(), free, &v);  // where the line is outside the note
  v = std::clamp(v - n.p, -pr::kGlideMost, pr::kGlideMost);
  const double b = std::max(R->partAt(n.part).shift, beatAt(p.x())), a = into ? fB0 : b, in = into ? b : fB0;  // its outer and its inner end
  if (v != pr::glideAt(pr::glideOf(n), std::clamp((in - n.s) / n.l, 0.0, 1.0))) {
    if (a < in) pr::scoop(n, a, v, in, R->opts.slideSoft);
    else pr::fall(n, in, v, a, R->opts.slideSoft);
    fBent = true;
    if (now != fLastPitch) { fLastPitch = now; R->hear({now}, (float)n.v); }
  }
  invalidate();
}

// slide: beats, 0 = by the settings, below 0 = from where the hand went down
bool PrCanvas::joinAt(SkPoint p, double slide) {
  fJoin = -1;
  if (fIdx < 0 || fIdx >= (int)fBase.size() || std::count(fSel0.begin(), fSel0.end(), 1) != 1 || !fSel0[(size_t)fIdx] || fInto >= 0 || fR->drums()) return false;
  int j = -1;  // under the pointer, not the note itself
  for (int i = (int)fBase.size() - 1; i >= 0 && j < 0; --i)
    if (i != fIdx && mine(fBase[(size_t)i]) && fBase[(size_t)i].part == fBase[(size_t)fIdx].part && (bent(fBase[(size_t)i]) ? overNote(fBase[(size_t)i], p) : noteRect(fBase[(size_t)i]).makeOutset(0, 1).contains(p.x(), p.y()))) j = i;
  if (j < 0) return false;
  pr::Note a = fBase[(size_t)fIdx];
  const pr::Note& b = fBase[(size_t)j];
  if (!pr::joinNotes(a, b, slide < 0 ? std::max(1 / 32.0, b.s - fB0) : fR->slideLen(a), fR->opts.slideSoft)) return false;
  fR->notes = fBase;
  fR->sel = fSel0;
  fR->notes[(size_t)fIdx] = a;
  fR->notes.erase(fR->notes.begin() + j);
  fR->sel.erase(fR->sel.begin() + j);
  fJoin = j;
  if (b.p != fLastPitch) { fLastPitch = b.p; fR->hear({b.p}, (float)a.v); }
  invalidate();
  return true;
}

void PrCanvas::glideUp() {
  PianoRoll* R = fR;
  const G g = fG;
  fG = G::None;
  if (g == G::Dot && (fDotNew ? !fDotGone : fBent)) R->commit(fDotGone ? "Remove glide point" : fDotNew ? "Add glide point" : "Glide");
  else if (g == G::Bend && fBent) R->commit(fJoin >= 0 ? "Join notes" : "Glide");
  else if (g == G::Bend) { R->notes = fBase; if (fIdx < 0) R->selectIdx({}, false); }
  else if (g == G::Dot) R->notes = fBase;
  if (fBent || fDotNew) R->glideSay();
  fDot = fInto = fJoin = -1;
  invalidate();
}

// =====================================================================================================================
// commands
double PianoRoll::slideLen(const pr::Note& a) const {
  return std::min(opts.slideLen > 0 ? opts.slideLen : std::clamp(snapStep(), 0.125, 0.5), opts.slideLen > 0 ? 1e9 : a.l / 2);
}

int PianoRoll::joinSel() {
  std::vector<int> ix = selected();
  std::stable_sort(ix.begin(), ix.end(), [&](int a, int b) { return notes[(size_t)a].s < notes[(size_t)b].s; });
  std::vector<int> gone;
  std::map<int, int> last;  // each clip joins its own
  for (int i : ix) {
    const auto k = last.find(notes[(size_t)i].part);
    pr::Note* a = k == last.end() ? nullptr : &notes[(size_t)k->second];
    if (a && pr::joinNotes(*a, notes[(size_t)i], slideLen(*a), opts.slideSoft)) gone.push_back(i);
    else last[notes[(size_t)i].part] = i;
  }
  if (gone.empty()) return 0;
  std::sort(gone.begin(), gone.end(), std::greater<int>());
  for (int i : gone) { notes.erase(notes.begin() + i); sel.erase(sel.begin() + i); }
  commit("Join notes");
  glideSay();
  return (int)gone.size();
}

std::string PianoRoll::glideMute() const {
  const song::Song* S = fS->song();
  int t, k;
  if (!S || slotClip || !S->findClip(clipId, t, k)) return "";
  const fm::Value T = S->trackValue(t), cc = T.get("clips").at((size_t)k).get("cc");
  for (const char* key : {"type", "preset"})
    if (const fm::Value v = T.get("inst").get(key); v.isStr() && v.str() == "vst3") return "A plug-in instrument does not play the slides of single notes.";
  const fm::Value fx = T.get("fx");
  for (size_t i = 0; i < fx.size(); ++i)
    if (const fm::Value d = fx.at(i); d.get("type").isStr() && fm::scene::noteFxType(d.get("type").str()) && !(d.get("on").isBool() && !d.get("on").boolean())) return "A note device on this track keeps the slides from sounding.";
  if (cc.isObj()) for (const char* l : {"pb", "1", "77", "73", "72"}) if (cc.get(l).size() > 0) return "This clip has a pitch bend or modulation lane of its own: it plays that instead of the slides.";
  return "";
}

void PianoRoll::glideSay() {  // once for every clip that is opened
  if (fGlideTold == clipId) return;
  fGlideTold = clipId;
  if (const std::string why = glideMute(); !why.empty() && window()) window()->notify(why, 2);
}

}  // namespace fn::ui
