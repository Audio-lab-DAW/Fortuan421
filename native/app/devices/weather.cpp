// Fortuan Native: the Weather modulator's picture (weather.h).
#include "devices/weather.h"

#include <algorithm>
#include <cmath>

#include "../engine/core/mod_watch.h"
#include "core/text.h"
#include "core/ui/flat.h"
#include "devices/sigil.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"
#include "song/mod_dials.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;
namespace wt = al::weather;

namespace {
constexpr float kBefore = .4f, kAhead = 3.1f;  // of the forecast, in lows
struct Row { int at; const char* word; };
const Row kRows[] = {{wt::WIND, "Wind"}, {wt::WARMTH, "Warmth"}, {wt::PRESSURE, "Pressure"}, {wt::RAIN, "Rain"}};
int rowOf(int at) { return at == wt::DROPS ? 3 : at == wt::DIRECTION ? -1 : at; }

struct Grid {
  static constexpr int W = 25, H = 25;
  float p[H][W];
};
// lines of equal value through a grid (marching squares), all of one level into one path
void level(const Grid& g, float v, const SkRect& r, SkPathBuilder& b) {
  const float dx = r.width() / (Grid::W - 1), dy = r.height() / (Grid::H - 1);
  for (int j = 0; j + 1 < Grid::H; ++j)
    for (int i = 0; i + 1 < Grid::W; ++i) {
      const float q[4] = {g.p[j][i] - v, g.p[j][i + 1] - v, g.p[j + 1][i + 1] - v, g.p[j + 1][i] - v};
      const SkPoint c[4] = {{r.left() + i * dx, r.top() + j * dy}, {r.left() + (i + 1) * dx, r.top() + j * dy},
                            {r.left() + (i + 1) * dx, r.top() + (j + 1) * dy}, {r.left() + i * dx, r.top() + (j + 1) * dy}};
      SkPoint at[4];
      int n = 0;
      for (int k = 0; k < 4; ++k) {
        const int m = (k + 1) % 4;
        if ((q[k] < 0) == (q[m] < 0)) continue;
        const float f = q[k] / (q[k] - q[m]);
        at[n++] = {c[k].x() + (c[m].x() - c[k].x()) * f, c[k].y() + (c[m].y() - c[k].y()) * f};
      }
      for (int k = 0; k + 1 < n; k += 2) { b.moveTo(at[k]); b.lineTo(at[k + 1]); }
    }
}
SkPaint stroke(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setStrokeWidth(w);
  p.setColor(col);
  return p;
}
double num(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() ? v.num() : v.isBool() ? v.boolean() : d; }
}  // namespace

SkColor weatherColor(int v) {
  static const SkColor c[wt::VALUES] = {0xffdfe9f2, 0xffffb066, 0xff7cc4e8, 0xff5d9bff, 0xff5d9bff, 0xffdfe9f2};  // colour: each value keeps its own in every theme
  return c[std::clamp(v, 0, wt::VALUES - 1)];
}

WeatherField::WeatherField(float h) {
  screen = true;
  width(widthFor(h)).height(h);
  tip = "Left the sky now: drag the cross to listen at another place. Right the forecast: drag it sideways to bring a storm earlier or later";
}

void WeatherField::setMod(const Value& m) {
  if (!fMod.isNull() && fMod.sameNode(m)) return;
  const bool other = !fMod.isNull();
  fMod = m;
  if (other && window() && !fDrag) { fUntil = now() + 1.5; animate(); }  // shows what the change does
  invalidate();
}

WeatherField::Sight WeatherField::sight() const {
  Sight s;
  const Value p = fMod.get("p"), R = fMod.get("routes");
  s.look = song::wtLook(p);
  s.sky = song::wtSky(p);
  s.t = song::wtWay(p, fBeat, fSec);
  s.rate = (song::wtWay(p, fBeat + .04, fSec + .02) - s.t) / .02;
  if (!song::modOff(fMod))
    for (size_t i = 0; i < R.size() && !s.heard; ++i)
      if (auto w = al::modWatch(std::string(R.at(i).get("pid").str()) + "#" + std::string(fMod.get("id").str()), false); w && w->fresh()) {
        auto v = [&](int k) { return w->v[k].load(std::memory_order_relaxed); };
        s.t = v(0);
        s.look = {v(1), v(2), v(3), v(4), v(5)};
        s.rate = v(6);
        s.heard = true;
      }
  return s;
}
double WeatherField::value(int i) const {
  const Value R = fMod.get("routes");
  if (i < 0 || (size_t)i >= R.size()) return 0;
  if (!song::modOff(fMod))
    if (auto w = al::modWatch(std::string(R.at((size_t)i).get("pid").str()) + "#" + std::string(fMod.get("id").str()), false); w && w->fresh()) return w->v[7].load(std::memory_order_relaxed);
  return song::wtValue(fMod, song::wtOut(fMod, (size_t)i), fBeat, fSec);
}

void WeatherField::setTime(double beat, double sec) {
  fBeat = beat;
  fSec = sec;
  fSetAt = now();
  moved();
}
void WeatherField::moved(bool force) {
  if (!force && now() - fShown < 1 / 31.0 && now() >= fShown) return;
  fShown = now();
  invalidate();
  if (onMove) onMove();
}
void WeatherField::hoverChanged() { if (hovered()) animate(); }
bool WeatherField::tick(double t) {
  const bool plays = fSetAt >= 0 && t - fSetAt < .25;
  if (plays) { fLast = -1; return hovered() || t < fUntil; }  // setTime moves it
  if (fDrag || (!hovered() && t >= fUntil)) { fLast = -1; return false; }
  if (fLast >= 0) { const double d = std::clamp(t - fLast, 0.0, .1); fSec += d; fBeat += d * 2; }
  fLast = t;
  moved();
  return true;
}

float WeatherField::lowsWide() const { return forecast().width() / (kBefore + kAhead); }

void WeatherField::paintMap(SkCanvas* c, const Ctx& x, const Sight& s, float al) {
  const SkRect r = map();
  const auto T = wt::sky(s.sky, std::fabs(s.t) + 8);
  const wt::Sky now = T->at(s.t);
  const double k = wt::power(s.look);
  auto air = [&](float px, float py) { return wt::air(now, px, py); };
  // the ground: warm and cold air
  constexpr int GW = 10, GH = 10;
  uint32_t px[GW * GH];
  for (int j = 0; j < GH; ++j)
    for (int i = 0; i < GW; ++i) {
      const double w = wt::soft(1.5 * k * air((i + .5f) / GW, 1 - (j + .5f) / GH).warm);
      const SkColor h = w > 0 ? weatherColor(wt::WARMTH) : 0xff2f6fae;  // colour: warm and cold ground
      px[j * GW + i] = SkPreMultiplyColor(SkColorSetA(h, (int)(std::min(1.0, std::fabs(w)) * (w > 0 ? 52 : 80) * al)));
    }
  c->drawImageRect(SkImages::RasterFromPixmapCopy(SkPixmap(SkImageInfo::MakeN32Premul(GW, GH), px, GW * 4)), r, SkSamplingOptions(SkFilterMode::kLinear));
  // the lines of equal pressure
  Grid g;
  int lo[2] = {}, hi[2] = {};
  float mn = 9, mx = -9;
  for (int j = 0; j < Grid::H; ++j)
    for (int i = 0; i < Grid::W; ++i) {
      const float v = g.p[j][i] = (float)(air(i / (Grid::W - 1.f), 1 - j / (Grid::H - 1.f)).p * k);
      if (i < 2 || j < 2 || i > Grid::W - 3 || j > Grid::H - 3) continue;
      if (v < mn) { mn = v; lo[0] = i; lo[1] = j; }
      if (v > mx) { mx = v; hi[0] = i; hi[1] = j; }
    }
  for (int side = 0; side < 2; ++side) {
    SkPathBuilder b;
    for (int q = 0; q < 6; ++q) level(g, (side ? .16f : -.16f) * (2 * q + 1) / 2, r, b);
    c->drawPath(b.detach(), stroke(withAlpha(weatherColor(wt::PRESSURE), (side ? .26f : .62f) * al), side ? 1.f : 1.25f));
  }
  // the wind
  SkPathBuilder w;
  for (int j = 0; j < 7; ++j)
    for (int i = 0; i < 7; ++i) {
      const float X = (i + .5f + (j % 2 ? .22f : -.22f)) / 7, Y = (j + .5f) / 7;
      const wt::Air a = air(X, Y);
      const double v = std::sqrt(a.u * a.u + a.v * a.v), l = std::min(1.0, k * v * .8) * r.width() * .075;
      if (v < 1e-6 || l < 1) continue;
      const SkPoint m{r.left() + X * r.width(), r.bottom() - Y * r.height()}, d{(float)(a.u / v * l), (float)(-a.v / v * l)};
      w.moveTo(m - d);
      w.lineTo(m + d);
    }
  c->drawPath(w.detach(), stroke(withAlpha(weatherColor(wt::WIND), .5f * al), 1));
  // the rain: rings where it falls now
  for (int i = 0; i < 34; ++i) {
    const double turn = s.t * 9 + wt::dice((uint32_t)i, 5) / 4294967296.0, n = std::floor(turn), f = turn - n;
    const uint32_t q = (uint32_t)(int64_t)n * 131u + (uint32_t)i;
    wt::Look L = s.look;
    L.px = wt::dice(q, 1) / 4294967296.0;
    L.py = wt::dice(q, 2) / 4294967296.0;
    const double v = wt::value(now, L, s.t, s.sky, wt::RAIN);
    if (v < .06) continue;
    c->drawCircle(r.left() + (float)L.px * r.width(), r.bottom() - (float)L.py * r.height(), 1 + (float)f * 6, stroke(withAlpha(weatherColor(wt::RAIN), (float)(std::min(1.0, v * 1.6) * (1 - f)) * al), 1.2f));
  }
  auto mark = [&](const int at[2], const char* word) {
    auto t = x.text.paragraph(word, 10, withAlpha(SK_ColorWHITE, .8f * al), 20);
    t->paint(c, r.left() + at[0] * r.width() / (Grid::W - 1) - t->getLongestLine() / 2, r.top() + at[1] * r.height() / (Grid::H - 1) - t->getHeight() / 2);
  };
  if (mn < -.12f) mark(lo, "L");
  if (mx > .12f) mark(hi, "H");
  // the place
  const SkPoint m{r.left() + (float)s.look.px * r.width(), r.bottom() - (float)s.look.py * r.height()};
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(SK_ColorWHITE, .16f * al));
  c->drawCircle(m, 8, f);
  const SkPaint l = stroke(withAlpha(SK_ColorWHITE, al), 1.4f);
  c->drawCircle(m, 4, l);
  for (int q = 0; q < 4; ++q) { const SkPoint d{q == 0 ? 1.f : q == 1 ? -1.f : 0.f, q == 2 ? 1.f : q == 3 ? -1.f : 0.f}; c->drawLine(m + d * 6, m + d * 9.5f, l); }
}

void WeatherField::paintForecast(SkCanvas* c, const Ctx& x, const Sight& s, float al) {
  const SkRect r = forecast();
  const float per = lowsWide(), nowX = r.left() + kBefore * per, h = r.height() / 4;
  const auto T = wt::sky(s.sky, std::fabs(s.t) + kAhead + 2);
  const Value p = fMod.get("p"), R = fMod.get("routes");
  SkPaint q;
  q.setColor(withAlpha(SK_ColorWHITE, .06f));
  for (int i = 1; i < 4; ++i) c->drawRect(SkRect::MakeXYWH(r.left(), r.top() + i * h, r.width(), 1), q);
  // a line where a bar begins, or every four
  if (num(p, "syn", 1) != 0 && s.rate > 0) {
    const double bar = 4 / std::max(.01, num(p, "sync", 16));  // in lows
    double step = bar;
    while (step * per < 13) step *= 2;
    const double from = s.t - num(p, "ph", 0) - kBefore;
    for (double a = std::ceil(from / step) * step; a < from + kBefore + kAhead; a += step) c->drawRect(SkRect::MakeXYWH(r.left() + (float)(a - from) * per, r.top(), 1, r.height()), q);
  }
  auto Y = [&](int row, double v, bool one) { const float top = r.top() + row * h + 12, bot = r.top() + (row + 1) * h - 3; return bot - (float)(one ? v : v * .5 + .5) * (bot - top); };
  // single drops: where one falls on the grid
  {
    const double beat = num(p, "syn", 1) != 0 ? 1 / std::max(.01, num(p, "sync", 16)) : 0, step = beat * std::max(1 / 16.0, num(p, "dg", .25));
    if (step * per >= .2) {
      SkPathBuilder b;  // (drops closer than two points: the largest of them)
      double cellAt = -1e18;
      float dropX = 0, dropV = 0;
      auto put = [&] { if (dropV > 0) { b.moveTo(dropX, r.bottom() - 3); b.lineTo(dropX, r.bottom() - 3 - dropV * 9); } dropV = 0; };
      const double ph = num(p, "ph", 0);
      for (long long k = (long long)std::ceil((s.t - kBefore - ph) / step); k * step + ph < s.t + kAhead; ++k) {
        const double at = (double)k * step + ph, v = k < 0 ? 0 : wt::drop(T->at(at), s.look, at, s.sky, k);
        if (v <= 0) continue;
        const float X = nowX + (float)(at - s.t) * per;
        const double cell = std::floor(at * per / 2);  // (of the sky, so that nothing flickers as it passes)
        if (cell != cellAt) { put(); cellAt = cell; }
        if (v > dropV) { dropV = (float)v; dropX = X; }
      }
      put();
      c->drawPath(b.detach(), stroke(withAlpha(weatherColor(wt::DROPS), .75f * al), 1.4f));
    }
  }
  for (int i = 0; i < 4; ++i) {
    const int at = kRows[i].at;
    const SkColor col = weatherColor(at);
    const bool one = wt::oneWay(at);
    SkPathBuilder b, back;
    const double dt = 1.5 / per;
    for (double t = std::floor((s.t - kBefore) / dt) * dt; t < s.t + kAhead + dt; t += dt) {  // the same places of the sky in every picture
      const float X = nowX + (float)(t - s.t) * per;
      const SkPoint a{X, Y(i, wt::value(T->at(t), s.look, t, s.sky, at), one)};
      SkPathBuilder& B = X <= nowX ? back : b;
      B.isEmpty() ? B.moveTo(a) : B.lineTo(a);
    }
    c->drawPath(back.detach(), stroke(withAlpha(col, .35f * al), 1.2f));
    c->drawPath(b.detach(), stroke(withAlpha(col, .9f * al), 1.4f));
    x.text.paragraph(kRows[i].word, 8.5f, withAlpha(col, .75f * al), 80)->paint(c, r.left() + 5, r.top() + i * h + 1);
    q.setAntiAlias(true);
    q.setColor(withAlpha(SK_ColorWHITE, al));
    c->drawCircle(nowX, Y(i, wt::value(T->at(s.t), s.look, s.t, s.sky, at), one), 2.6f, q);
  }
  q.setColor(withAlpha(SK_ColorWHITE, .22f * al));
  c->drawRect(SkRect::MakeXYWH(nowX, r.top(), 1, r.height()), q);
  // a numbered dot for every knob, as far ahead as it looks
  float used[song::kVmOutputs][2];
  int n = 0;
  for (size_t i = 0; i < R.size() && i < song::kVmOutputs; ++i) {
    const song::WtOut o = song::wtOut(fMod, i);
    const int row = rowOf(o.at);
    if (row < 0) continue;
    const double t = s.t + o.s;
    const float X = nowX + (float)o.s * per, y = Y(row, wt::value(T->at(t), s.look, t, s.sky, kRows[row].at), wt::oneWay(kRows[row].at));
    q.setColor(withAlpha(sigilColor((int)i), al));
    c->drawCircle(X, y, 3, q);
    float tx = X + 5;
    for (int k = 0; k < n; ++k) if (std::fabs(used[k][0] - tx) < 7 && std::fabs(used[k][1] - y) < 8) tx = used[k][0] + 7;
    used[n][0] = tx;
    used[n++][1] = y;
    x.text.paragraph(std::to_string(i + 1), 8.5f, withAlpha(sigilColor((int)i), al), 20)->paint(c, tx, std::clamp(y - 11, r.top(), r.bottom() - 11));
  }
}

void WeatherField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(wellGround(0xff04070b));
  c->drawRRect(cornered(map(), 6), p);
  c->drawRRect(cornered(forecast(), 6), p);
  if (fMod.isNull()) return;
  const bool off = song::modOff(fMod);
  const Sight s = sight();
  const float al = off ? .4f : 1;
  c->save();
  c->clipRRect(cornered(map(), 6), true);
  paintMap(c, x, s, al);
  c->restore();
  c->save();
  c->clipRRect(cornered(forecast(), 6), true);
  paintForecast(c, x, s, al);
  c->restore();
  if (off) x.text.paragraph("Switched off", 8.5f, withAlpha(SK_ColorWHITE, .45f), 100)->paint(c, 8, 4);
}

Cursor WeatherField::cursorAt(SkPoint p, uint32_t) const { return forecast().contains(p.x(), p.y()) ? Cursor::SizeH : map().contains(p.x(), p.y()) ? Cursor::Grab : Cursor::None; }

bool WeatherField::pointer(const PointerEvent& e, SkPoint p) {
  auto place = [&](int phase) {
    const SkRect r = map();
    if (onPlace) onPlace(std::clamp((p.x() - r.left()) / r.width(), 0.f, 1.f), std::clamp((r.bottom() - p.y()) / r.height(), 0.f, 1.f), phase);
  };
  auto shift = [&](int phase) { if (onShift) onShift(std::clamp(fPh - (p.x() - fFrom) / lowsWide(), -8.0, 8.0), phase); };
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fDrag = forecast().contains(p.x(), p.y()) ? 'f' : map().contains(p.x(), p.y()) ? 'm' : 0;
    if (!fDrag) return false;
    fFrom = p.x();
    fPh = num(fMod.get("p"), "ph", 0);
    if (fDrag == 'm') { place(0); place(1); }
    else if (e.clicks >= 2) { fPh = 0; shift(0); shift(1); shift(2); fDrag = 0; }  // back to the start
    else shift(0);
    moved(true);
    return true;
  }
  if (!fDrag) return false;
  if (e.kind == PointerEvent::Move) { fDrag == 'm' ? place(1) : shift(1); moved(); return true; }
  if (e.kind == PointerEvent::Up) {
    fDrag == 'm' ? place(2) : shift(2);
    fDrag = 0;
    if (hovered()) animate();
    moved(true);
    return true;
  }
  return false;
}

void drawWeatherMini(SkCanvas* c, const SkRect& r, const Value& m, double beat, double sec, SkColor col, float alpha) {
  const Value p = m.get("p");
  const wt::Look L = song::wtLook(p);
  const int sky = song::wtSky(p);
  const double t = song::wtWay(p, beat, sec);
  const auto T = wt::sky(sky, std::fabs(t) + 4);
  for (int k = 0; k < 2; ++k) {
    const int at = k ? wt::WIND : wt::PRESSURE;
    SkPathBuilder b;
    for (float X = 0; X <= r.width(); X += 2) {
      const double q = t + (X / r.width() - .5) * 2.6, v = wt::value(T->at(q), L, q, sky, at);
      const SkPoint a{r.left() + X, r.centerY() - (float)(k ? v * 2 - 1 : v) * (r.height() / 2 - 2)};
      X > 0 ? b.lineTo(a) : b.moveTo(a);
    }
    c->drawPath(b.detach(), stroke(withAlpha(k ? weatherColor(at) : col, (k ? .45f : .95f) * alpha), 1.3f));
  }
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(withAlpha(SK_ColorWHITE, alpha));
  c->drawCircle(r.centerX(), r.centerY() - (float)wt::value(T->at(t), L, t, sky, wt::PRESSURE) * (r.height() / 2 - 2), 2, f);
}

}  // namespace fn::dev
