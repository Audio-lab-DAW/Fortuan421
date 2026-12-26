// Fortuan Native: the Map's stereo picture and levels (map_looks.h).
#include "arrange/map_looks.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/draw_util.h"
#include "arrange/loudness.h"
#include "arrange/polyline.h"
#include "core/ui/flat.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {
constexpr SkColor kGood = 0xff3ecf8e, kMid = 0xffffd23f, kHigh = 0xffff8a1f, kBad = 0xffff5f46, kCool = 0xff4c8dff;  // colour: good to bad, the same in every theme
constexpr SkColor kGrey = 0xffb9bcc4;  // colour: the Map is a dark screen in every theme
float dbOf(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -200; }
// left and right agree: green, no relation: yellow, against each other: red
SkColor phaseColor(float corr) { return corr >= 0.3f ? kGood : corr >= 0 ? mix(kGood, kMid, corr / 0.3f) : mix(kBad, kMid, std::min(1.f, -corr / 0.3f)); }
std::string numText(float v, int digits = 1) {
  char t[24];
  std::snprintf(t, sizeof t, digits == 2 ? "%.2f" : digits ? "%.1f" : "%.0f", std::fabs(v));
  return (v < 0 && std::strtod(t, nullptr) != 0 ? "\u2212" : "") + std::string(t);
}
void rightText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool bold = false) {
  textAt(c, x, s, px - textW(x, s, size, true), py, size, col, true, bold);
}
}  // namespace

// ============================================================================================ stereo

const char* MapStereo::styleName(int s) {
  static const char* n[kStyles] = {"Shape", "Cross", "Half circle", "Width", "Outline", "Rays", "Curve", "Over time", "By pitch"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
const char* MapStereo::styleSub(int s) {
  static const char* n[kStyles] = {"as wide as the sound, red when out of phase", "every moment a dot, the classic scope", "dots: up is the middle, left and right the sides",
                                   "one bar, nothing else", "the half circle as one calm shape", "a ray for each direction", "how much sound there is from left to right",
                                   "the curve as a moving strip", "how wide the lows, the middle and the highs are"};
  return n[std::clamp(s, 0, kStyles - 1)];
}

MapStereo::MapStereo() {
  outset = 0;
  clips = true;
  fPic = add<PicView>();
  YGNodeStyleSetPositionType(fPic->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(fPic->node(), YGEdgeLeft, 4);
  YGNodeStyleSetPosition(fPic->node(), YGEdgeRight, 5);
  fPic->setHidden(true);
}

SkRect MapStereo::box() const {
  const SkRect b = bounds();
  const bool foot = agree && b.height() >= 74;
  return SkRect::MakeLTRB(4, b.height() < 60 ? 4 : top + 3, b.right() - 5, b.bottom() - (foot ? 22 : 4));
}

void MapStereo::laidOut() {
  const SkRect r = box();
  const float t = r.top(), z = std::max(0.f, bounds().height() - r.bottom());
  const YGValue a = YGNodeStyleGetPosition(fPic->node(), YGEdgeTop), q = YGNodeStyleGetPosition(fPic->node(), YGEdgeBottom);
  if (a.unit == YGUnitPoint && a.value == t && q.unit == YGUnitPoint && q.value == z) return;
  YGNodeStyleSetPosition(fPic->node(), YGEdgeTop, t);
  YGNodeStyleSetPosition(fPic->node(), YGEdgeBottom, z);
  fPic->relayout();
}

void MapStereo::changed() {
  fPic->setHidden(style == Shape || style == Width);
  laidOut();
  invalidate();
}

void MapStereo::clear() {
  fLv = fLvTo = 0;
  invalidate();
}

void MapStereo::push(const song::Meter& m) {
  const size_t n = m.pcm.size() / 2;
  const float pk = std::max(m.l, m.r);
  if (pk <= 1e-4f || !n) { fLvTo = 0; return; }
  if (!fPic->hidden()) {
    std::vector<int8_t> sc;
    if (n >= 256) {
      sc.resize(512);
      int top16 = 1;
      for (size_t i = 0; i < 512; ++i) top16 = std::max(top16, std::abs((int)m.pcm[m.pcm.size() - 512 + i]));
      for (size_t i = 0; i < 512; ++i) sc[i] = (int8_t)std::lround(m.pcm[m.pcm.size() - 512 + i] * 127.0 / top16);
    }
    fPic->push(m.l, m.r, m.rms, sc);
  }
  double mm = 0, ss = 0;
  for (size_t i = 0; i < n; i += 2) {
    const double l = m.pcm[2 * i], r = m.pcm[2 * i + 1];
    mm += (l + r) * (l + r);
    ss += (l - r) * (l - r);
  }
  fWideTo = mm + ss > 0 ? (float)std::min(1.0, std::sqrt(ss / std::max(1.0, mm)) * 1.1) : 0;
  fCorrTo = std::clamp(m.corr, -1.f, 1.f);
  fLvTo = std::clamp((dbOf(pk) + 48) / 48, 0.f, 1.f);
  fPushed = window() ? now() : 0;
  if (!fMoving && window()) { fMoving = true; fLast = -1; animate(); }
}

bool MapStereo::tick(double t) {
  if (hidden()) { fMoving = false; return false; }
  if (fLast >= 0 && (t - fLast < MeterView::gapNow() || !window()->beat(t))) return true;
  const float dt = fLast < 0 ? 1 / 30.f : (float)std::clamp(t - fLast, 0.0, 0.1);
  fLast = t;
  if (t - fPushed > 0.4) fLvTo = 0;
  auto go = [dt](float& v, float to, float secs) { v += (to - v) * (1 - std::exp(-dt / secs)); };
  go(fLv, fLvTo, fLvTo > fLv ? 0.05f : 0.2f);
  if (fLvTo > 0) { go(fCorr, fCorrTo, 0.2f); go(fWide, fWideTo, 0.12f); }
  if (fLvTo <= 0 && fLv < 0.01f) { fLv = 0; fMoving = false; }
  invalidate();
  return fMoving;
}

void MapStereo::paintAgree(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (!agree || b.height() < 74) return;
  const float x0 = 10, w = b.width() - 21, y = std::round(b.bottom() - 15), at = x0 + (fCorr + 1) / 2 * w;
  c->drawRect(SkRect::MakeXYWH(x0, y, w, 1), fillP(x.th.mut));
  c->drawRect(SkRect::MakeXYWH(std::round(x0 + w / 2), y - 2, 1, 5), fillP(x.th.mut));
  textAt(c, x, "\u2212", x0 - 1, b.bottom() - 3, 9, x.th.lab, true);
  rightText(c, x, "+", x0 + w + 1, b.bottom() - 3, 9, x.th.lab);
  if (fLv <= 0) return;
  c->drawRect(SkRect::MakeXYWH(at - 1.5f, y - 4, 3, 9), fillP(mono ? x.th.ink : phaseColor(fCorr)));
  const std::string t = (fCorr >= 0.005f ? "+" : "") + numText(fCorr, 2);
  textAt(c, x, t, std::round(x0 + (w - textW(x, t, 9, true)) / 2), b.bottom() - 3, 9, fCorr < 0 && !mono ? kBad : x.th.lab, true);
}

void MapStereo::paint(SkCanvas* c, const Ctx& x) {
  ++frames;
  if (!fPic->hidden()) {
    static constexpr int kScope[kStyles] = {0, PicView::Cross, PicView::Dots, 0, PicView::Outline, PicView::Rays, PicView::Curve, PicView::Time, PicView::Pitch};
    PicView::Look l;
    l.colors = mono ? PicScheme::White : PicScheme::Heat;
    l.ground = mapGround(x.th);
    l.scope = kScope[style];
    l.grid = grid;
    l.plain = mono;
    fPic->set(PicView::Stereo, l);
  }
  paintAgree(c, x);
  const SkRect r = box();
  const SkColor col = mono ? kGrey : phaseColor(fCorr);
  const float cx = std::round(r.centerX());
  if (style == Shape) {
    const float ry = std::min(r.height() / 2 - 1, r.width() * 0.55f), cy = r.centerY(), rx = std::min(r.width() / 2 - 2, ry * 1.4f);
    if (grid) {
      const SkPaint g = fillP(withAlpha(x.th.ink, 0.12f));
      c->drawRect(SkRect::MakeXYWH(cx, r.top(), 1, r.height()), g);
      c->drawRect(SkRect::MakeLTRB(cx - rx, std::round(cy), cx + rx, std::round(cy) + 1), g);
    }
    if (fLv <= 0) return;
    const float h = std::max(2.f, ry * fLv), w = std::max(1.5f, rx * fWide * (0.35f + 0.65f * fLv));
    const SkRect e = SkRect::MakeLTRB(cx + .5f - w, cy - h, cx + .5f + w, cy + h);
    c->drawOval(e, fillP(withAlpha(col, 0.24f)));
    SkPaint p = lineP(col, 1.3f);
    p.setAntiAlias(true);
    c->drawOval(e, p);
  } else if (style == Width) {
    const float half = (r.width() - 8) / 2, y = std::round(r.centerY()) - 2;
    c->drawRect(SkRect::MakeXYWH(cx - half, y, 2 * half, 6), fillP(x.th.strip));
    if (fLv > 0) c->drawRect(SkRect::MakeXYWH(cx - half * fWide, y, 2 * half * fWide, 6), fillP(col));
    c->drawRect(SkRect::MakeXYWH(cx, y - 3, 1, 12), fillP(x.th.ink));
    if (grid && r.height() > 34) {
      textAt(c, x, "L", cx - half, y - 6, 9, x.th.lab);
      rightText(c, x, "R", cx + half, y - 6, 9, x.th.lab);
    }
  }
}

// ============================================================================================ levels

const char* MapLevels::styleName(int s) {
  static const char* n[kStyles] = {"Number", "Line", "Wells", "Needles", "Punch"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
const char* MapLevels::styleSub(int s) {
  static const char* n[kStyles] = {"one large loudness number, the song's own and the peak", "the loudness of the last minute against your target",
                                   "left, right, and the loudness now, short and of the whole song", "two slow needles; 0 is your target",
                                   "how far the hits stand out: low is squashed, high is open"};
  return n[std::clamp(s, 0, kStyles - 1)];
}

namespace {
constexpr float kTop = 21, kFoot = 8;  // the levels begin under the row of switches
float lufsY(float v, float top, float bot) { return bot - (std::clamp(v, -40.f, 0.f) + 40) / 40 * (bot - top); }
float levelPos(float lin) { return std::clamp((dbOf(lin) + 60) / 63, 0.f, 1.f); }  // -60..+3 dB
float levelY(float db, float top, float bot) { return bot - (std::clamp(db, -60.f, 3.f) + 60) / 63 * (bot - top); }
}  // namespace

MapLevels::MapLevels(LoudModel& m) : fM(m) {
  outset = 0;
  clips = true;
  for (auto*& b : fBar) {
    b = add<MeterView>(MeterView::Bar, 5, 70);
    YGNodeStyleSetPositionType(b->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetHeightAuto(b->node());
    YGNodeStyleSetPosition(b->node(), YGEdgeTop, kTop);
    YGNodeStyleSetPosition(b->node(), YGEdgeBottom, kFoot);
    b->bare = true;
  }
  placeMeters();
}

SkColor MapLevels::loudColor(float d) {
  if (d <= -12) return kCool;
  if (d < -1) return mix(kGood, kCool, (d + 12) / 11);
  if (d <= 1) return kGood;
  if (d < 3) return mix(kMid, kGood, (d - 1) / 2);
  if (d < 6) return mix(kBad, kMid, (d - 3) / 3);
  return kBad;
}
SkColor MapLevels::ink(const Ctx& x, SkColor c) const { return mono ? x.th.ink : c; }

SkRect MapLevels::wellRect(int i) const {
  const float w = (bounds().width() - 26 - 6) / 5;  // the scale stands left of them
  const float x0 = 24 + i * w + (i > 1 ? 5 : 0);
  return SkRect::MakeLTRB(std::round(x0), kTop, std::round(x0 + w - 3), std::max(kTop + 4, bounds().height() - 14));
}

void MapLevels::laidOut() { if (style == Wells) placeMeters(); }

void MapLevels::placeMeters() {
  const bool wells = style == Wells, none = style == Needles || style == Punch;
  for (int i = 0; i < 2; ++i) {
    MeterView* b = fBar[i];
    b->setHidden(none);
    const SkRect r = wells ? wellRect(i) : SkRect::MakeXYWH(10 + i * 7.f, kTop, 5, 0);
    const float w = std::max(2.f, r.width()), foot = wells ? 14 : kFoot;
    const YGValue l = YGNodeStyleGetPosition(b->node(), YGEdgeLeft), z = YGNodeStyleGetPosition(b->node(), YGEdgeBottom), ww = YGNodeStyleGetWidth(b->node());
    if (l.unit == YGUnitPoint && l.value == r.left() && z.value == foot && ww.value == w) continue;
    YGNodeStyleSetPosition(b->node(), YGEdgeLeft, r.left());
    YGNodeStyleSetPosition(b->node(), YGEdgeBottom, foot);
    b->width(w);
    b->relayout();
  }
}

void MapLevels::changed() {
  for (auto* b : fBar) {
    if (mono) b->setColumn(kGrey, 0, 1);
    b->setLook(0, 0, 0, mono ? MeterView::Column : MeterView::Gradient);
  }
  placeMeters();
  invalidate();
}

void MapLevels::clear() {
  fPeak = -200;
  fShownS = fShownM = fShownI = -70;
  fPunch = 0;
  fVu[0] = fVu[1] = -60;
  invalidate();
}

void MapLevels::push(const song::Meter& m, double now) {
  const float lv[2] = {m.l, m.r};
  if (!fBar[0]->hidden())
    for (int i = 0; i < 2; ++i) { if (mono) fBar[i]->setAverage(levelPos(lv[i])); fBar[i]->setLevel(levelPos(lv[i])); }
  const float pk = std::max(dbOf(m.l), dbOf(m.r));
  const bool peak = pk > fPeak + 0.05f;
  if (peak) fPeak = pk;
  if (style == Needles) {  // a needle takes a third of a second
    const float dt = fAt < 0 ? 1 / 30.f : (float)std::clamp(now - fAt, 0.0, 0.2), k = 1 - std::exp(-dt / 0.13f);
    const size_t n = m.pcm.size() / 2;
    double p[2] = {0, 0};
    for (size_t i = 0; i < n; ++i) for (int s = 0; s < 2; ++s) { const double v = m.pcm[2 * i + (size_t)s] / 32767.0; p[s] += v * v; }
    bool moved = false;
    for (int s = 0; s < 2; ++s) {
      const float to = n && p[s] > 0 ? std::max(-60.f, (float)(10 * std::log10(p[s] / (double)n)) + 3) : -60;
      const float was = fVu[s];
      fVu[s] += (to - fVu[s]) * k;
      moved |= std::lround(was * 5) != std::lround(fVu[s] * 5);
    }
    if (moved) invalidate();
  }
  fAt = now;
  // the words and numbers: four times a second, so they can be read
  if (now - fNumbersAt < 0.25 && now >= fNumbersAt) { if (peak && style == Number) invalidate(); return; }
  fNumbersAt = now;
  auto apart = [](float a, float b) { return std::fabs(a - b) > 0.05f; };
  const float punch = m.lufsS > -60 && m.tpMax > 0 ? std::clamp(std::max(pk, dbOf(m.tp)) - m.lufsS, 0.f, 30.f) : 0;
  bool same = !apart(m.lufsS, fShownS) && !apart(m.lufsM, fShownM) && !apart(m.lufsI, fShownI) && style != Line && style != Punch;
  fPunch += (punch - fPunch) * (punch > fPunch ? 0.5f : 0.08f);
  fShownS = m.lufsS;
  fShownM = m.lufsM;
  fShownI = m.lufsI;
  if (!same || peak) invalidate();
}

void MapLevels::paint(SkCanvas* c, const Ctx& x) {
  ++frames;
  const SkRect b = bounds();
  if (b.height() < 44 || b.width() < 40) return;
  if (!fBar[0]->hidden())
    for (int i = 0; i < 2; ++i) {
      const SkRect r = style == Wells ? wellRect(i) : SkRect::MakeXYWH(10 + i * 7.f, kTop, 5, b.height() - kTop - kFoot);
      c->drawRect(r, fillP(x.th.strip));
    }
  switch (style) {
    case Line: paintLine(c, x); break;
    case Wells: paintWells(c, x); break;
    case Needles: paintNeedles(c, x); break;
    case Punch: paintPunch(c, x); break;
    default: paintNumber(c, x);
  }
}

void MapLevels::paintNumber(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float T = fM.target().lufs, x0 = 30, e = b.right() - 9, H = b.height();
  const bool on = fShownS > -60;
  float big = H >= 88 ? 24 : 18;
  while (big > 10 && textW(x, "\u221200.0", big, true) > e - x0) big -= 2;  // a narrow picture
  const float y = std::round(kTop + big * 0.76f);
  const SkColor col = on ? ink(x, loudColor(fShownS - T)) : x.th.lab;
  const std::string t = on ? numText(fShownS) : "\u2013";
  // the digits end at a fixed place, so the number does not wander while it changes
  const float nw = textW(x, "\u221200.0", big, true);
  rightText(c, x, t, x0 + nw, y, big, col, true);
  if (x0 + nw + 4 + textW(x, "LUFS", 9) <= e + 3) textAt(c, x, "LUFS", x0 + nw + 4, y, 9, x.th.lab);
  // the bar: where the loudness stands, and the target
  const float by = y + 9, w = e - x0;
  auto at = [&](float v) { return x0 + std::clamp((v - T + 18) / 24, 0.f, 1.f) * w; };
  c->drawRect(SkRect::MakeXYWH(x0, by, w, 4), fillP(x.th.strip));
  if (on) c->drawRect(SkRect::MakeLTRB(x0, by, at(fShownS), by + 4), fillP(col));
  c->drawRect(SkRect::MakeXYWH(std::round(at(T)), by - 3, 1, 10), fillP(x.th.ink));
  float ly = by + 18;
  auto line = [&](const char* name, const std::string& v, SkColor k) {
    if (ly > H - 5) return;
    textAt(c, x, name, x0, ly, 10, x.th.lab);
    rightText(c, x, v, e, ly, 10, k);
    ly += 14;
  };
  line("Song", fShownI > -60 ? numText(fShownI) : "\u2013", fShownI > -60 ? ink(x, loudColor(fShownI - T)) : x.th.lab);
  line("Peak", fPeak > -60 ? numText(fPeak) : "\u2013", fPeak >= -0.02f ? ink(x, kBad) : x.th.ink);
}

void MapLevels::paintLine(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float T = fM.target().lufs, x0 = 30, e = b.right() - 8;
  const bool on = fShownS > -60;
  const SkColor col = on ? ink(x, loudColor(fShownS - T)) : x.th.lab;
  textAt(c, x, "LUFS", x0, 31, 9, x.th.lab);
  rightText(c, x, on ? numText(fShownS) : "\u2013", e, 34, 16, col, true);
  const SkRect g = SkRect::MakeLTRB(x0, 41, e, b.height() - kFoot);
  if (g.height() < 8) return;
  auto Y = [&](float v) { return g.bottom() - std::clamp((v - T + 15) / 21, 0.f, 1.f) * g.height(); };
  c->drawRect(SkRect::MakeLTRB(x0, Y(T + 1), e, Y(T - 1)), fillP(withAlpha(mono ? x.th.ink : kGood, 0.14f)));
  c->drawRect(SkRect::MakeXYWH(x0, std::round(Y(T)), e - x0, 1), fillP(withAlpha(x.th.ink, 0.35f)));
  const int n = fM.count();
  std::vector<SkPoint> p;
  std::vector<SkColor> k;
  for (int i = 0; i < n; i += 4) {
    const float v = fM.at(i, n).s;
    p.push_back({e - (float)(n - 1 - i) / (LoudModel::kN - 1) * (e - x0), Y(v)});
    k.push_back(ink(x, loudColor(v - T)));
  }
  if (p.size() > 1) polylineOf(c, p.data(), p.size(), 1.4f, [&](size_t i) { return k[i]; });
}

void MapLevels::paintWells(SkCanvas* c, const Ctx& x) {
  const float T = fM.target().lufs, top = kTop, bot = std::max(kTop + 4, bounds().height() - 14);
  for (int db : {0, -12, -24, -48}) {
    const float y = levelY((float)db, top, bot);
    if (bot - top < 40 && db == -12) continue;
    rightText(c, x, numText((float)db, 0), 20, y + 3, 8, x.th.lab);
  }
  static const char* n[5] = {"L", "R", "M", "S", "I"};
  const float lv[3] = {fShownM, fShownS, fShownI};
  for (int i = 0; i < 5; ++i) {
    const SkRect r = wellRect(i);
    if (i >= 2) {
      c->drawRect(r, fillP(x.th.strip));
      const float v = lv[i - 2];
      if (v > -60) c->drawRect(SkRect::MakeLTRB(r.left(), lufsY(v, top, bot), r.right(), bot), fillP(ink(x, loudColor(v - T))));
      c->drawRect(SkRect::MakeLTRB(r.left(), std::round(lufsY(T, top, bot)), r.right(), std::round(lufsY(T, top, bot)) + 1), fillP(x.th.ink));  // the target
    }
    textAt(c, x, n[i], std::round(r.centerX() - textW(x, n[i], 9) / 2), bounds().height() - 4, 9, x.th.lab);
  }
}

void MapLevels::paintNeedles(SkCanvas* c, const Ctx& x) {
  // one dial for both sides: 0 is the target, 20 under it to 6 over it
  const SkRect b = bounds();
  const float T = fM.target().lufs, cx = b.centerX(), cy = b.bottom() - 8, R = std::min(cy - kTop - 9, b.width() / 2 - 8);
  if (R < 16) return;
  auto ang = [](float v) { return (std::clamp((v + 20) / 26, 0.f, 1.f) - 0.5f) * 1.75f; };
  auto pt = [&](float a, float r) { return SkPoint{cx + r * std::sin(a), cy - r * std::cos(a)}; };
  std::vector<SkPoint> arc;
  std::vector<SkColor> col;
  for (int i = 0; i <= 52; ++i) {
    const float v = -20 + i * 0.5f;
    arc.push_back(pt(ang(v), R));
    col.push_back(mono ? (v > 0 ? x.th.ink : x.th.mut) : loudColor(v));
  }
  polylineOf(c, arc.data(), arc.size(), 2, [&](size_t i) { return col[i]; });
  for (int v : {-20, -10, 0, 6}) {
    const SkPoint t = pt(ang((float)v), R + 7);
    const std::string s = v > 0 ? "+" + std::to_string(v) : numText((float)v, 0);
    textAt(c, x, s, std::clamp(t.x() - textW(x, s, 8, true) / 2, 1.f, b.right() - 14), t.y() + 3, 8, x.th.lab, true);
  }
  for (int s = 0; s < 2; ++s) {
    const float v = fVu[s] - T, a = ang(v);
    const SkPoint l[2] = {pt(a, 5), pt(a, R - 3)};
    polyline(c, l, 2, 1.5f, s ? withAlpha(ink(x, loudColor(v)), 0.6f) : ink(x, loudColor(v)));
  }
  c->drawCircle(cx, cy, 3, fillP(x.th.lab));
}

void MapLevels::paintPunch(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const bool on = fShownS > -60 && fPunch > 0.5f;
  const SkColor col = !on ? x.th.lab : ink(x, fPunch < 6 ? kBad : fPunch < 8 ? mix(kMid, kBad, (fPunch - 6) / 2) : fPunch < 11 ? mix(kGood, kMid, (fPunch - 8) / 3) : kGood);
  const float x0 = 10, e = b.right() - 10, y = std::round(kTop + (b.height() >= 88 ? 20 : 15)), big = b.height() >= 88 ? 24 : 18;
  textAt(c, x, on ? numText(fPunch) : "\u2013", x0, y, big, col, true, true);
  if (on) textAt(c, x, "dB", x0 + textW(x, fPunch < 9.95f ? "0.0" : "00.0", big, true) + 8, y, 9, x.th.lab);
  const float by = y + 9;
  c->drawRect(SkRect::MakeXYWH(x0, by, e - x0, 4), fillP(x.th.strip));
  if (on) c->drawRect(SkRect::MakeXYWH(x0, by, (e - x0) * std::min(1.f, fPunch / 20), 4), fillP(col));
  if (by + 18 < b.height() - 3) textAt(c, x, !on ? "Punch" : fPunch < 6 ? "Squashed" : fPunch < 9 ? "Dense" : fPunch < 13 ? "Punchy" : "Open", x0, by + 18, 11, x.th.ink);
  if (by + 32 < b.height() - 3) textAt(c, x, "peak over loudness", x0, by + 32, 9, x.th.lab);
}

}  // namespace fn::ui
