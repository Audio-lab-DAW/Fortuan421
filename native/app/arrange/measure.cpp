// Fortuan Native (task RST-B): the old app's small measuring drawings over the arrangement (Settings > Look > Measuring).
// Nothing here runs by itself: they are drawn with the ruler, a clip or the overlay that shows them anyway.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/measure.h"

namespace fn::ui {

MeasureLook measureLook;

namespace {
std::string number(double v, int digits) {  // without zeros at the end
  char t[32];
  std::snprintf(t, sizeof t, "%.*f", digits, v);
  std::string s = t;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  return s;
}
double seconds(const song::Song& S, double a, double b) { return S.tempo.on() ? S.tempo.span(a, b) : (b - a) * 60 / std::max(1.0, S.bpm); }
}  // namespace

std::string measureText(const song::Song& S, double a, double b) {
  const auto pa = S.sigs.pos(a), pb = S.sigs.pos(std::max(a, b - 1e-6));
  const double bars = S.sigs.flat() ? (b - a) / 4 : (pb.bar + (b - pb.start) / pb.len) - (pa.bar + pa.in / pa.len);
  const std::string n = number(bars, 2);
  std::string at = std::to_string(pa.bar + 1);
  if (pa.in > 1e-6) at += "." + number(std::floor(pa.in * 100) / 100 + 1, 2);
  return n + (n == "1" ? " bar  " : " bars  ") + number(seconds(S, a, b), seconds(S, a, b) < 1 ? 2 : 1) + " s  at " + at;
}

// the line over a clip whose edge is dragged: its length in bars and seconds and where it starts, like a dimension on a drawing
void paintCaliper(SkCanvas* c, const Ctx& x, const song::Song& S, double a, double b, double x0, double ppb, float clipTop, float clipBottom, float width) {
  const float xa = float((a - x0) * ppb), xb = float((b - x0) * ppb);
  if (b <= a || xb < 0 || xa > width) return;
  const SkColor grey = SkColorSetARGB(115, 170, 177, 192), ink = SkColorSetARGB(215, 200, 206, 217);
  const float y = std::floor(std::max(13.f, clipTop - 6)) + 0.5f, l = std::clamp(xa, 0.f, width), r = std::clamp(xb, 0.f, width);
  const SkPaint line = lineP(grey);
  for (float e : {xa, xb}) if (e >= -1 && e <= width + 1) c->drawLine(std::floor(e) + 0.5f, y - 3, std::floor(e) + 0.5f, clipTop + 3, line);
  c->drawLine(l, y, r, y, line);
  if (xb - xa > 14)  // arrowheads where the end is in view
    for (int k = 0; k < 2; ++k) {
      const float e = k ? xb : xa, d = k ? -3.5f : 3.5f;
      if (e < 0 || e > width) continue;
      SkPath p;
      p.moveTo(e, y); p.lineTo(e + d, y - 1.8f); p.lineTo(e + d, y + 1.8f); p.close();
      c->drawPath(p, fillP(grey));
    }
  if (ppb >= 6 && b - a <= 512)  // one tick a beat, longer at the bars
    for (double t = std::max(std::ceil(a - 1e-6), std::floor(x0)); t < b - 1e-6; ++t) {
      const float tx = float((t - x0) * ppb);
      if (tx > width) break;
      if (tx <= xa + 3 || tx >= xb - 3 || tx < 0) continue;
      const auto at = S.sigs.pos(t + 1e-6);
      c->drawLine(std::floor(tx) + 0.5f, y, std::floor(tx) + 0.5f, y + (at.in < 1e-3 ? 4 : 2), line);
    }
  const std::string text = measureText(S, a, b);
  const float tw = textW(x, text, 9), tx = std::clamp(l + 4, 4.f, std::max(4.f, width - tw - 8));
  float ty = y - 4;
  if (ty < 10) ty = std::min(clipBottom - 4, y + 12);
  c->drawRect(SkRect::MakeXYWH(tx - 3, ty - 8.5f, tw + 6, 11), fillP(SkColorSetARGB(170, 8, 10, 14)));
  textAt(c, x, text, tx, ty, 9, ink);
}

// how long a bar (or a beat, or 4 bars ...) is on the screen and in seconds: small and grey in the arrangement's lower right
// corner, like the scale of a map (Ilja, 23 Dec 2026: barely visible, in the background)
void paintGridScale(SkCanvas* c, const Ctx& x, const song::Song& S, double x0, double ppb, const SkRect& room) {
  if (!measureLook.grid || ppb <= 0 || room.width() < 240 || room.height() < 60) return;
  const int i0 = S.sigs.pos(std::max(0.0, x0) + 1e-6).bar;
  const double s0 = S.sigs.barStart(i0);
  double len = 1;
  std::string name = "1 beat";
  for (int bars = 1; len * ppb < 48 && bars <= 1024; bars *= 2) {
    len = S.sigs.barStart(i0 + bars) - s0;
    name = std::to_string(bars) + (bars == 1 ? " bar" : " bars");
  }
  const double sec = seconds(S, s0, s0 + len);
  char t[64];
  if (sec >= 10) std::snprintf(t, sizeof t, "%s = %.1f s", name.c_str(), sec);
  else if (sec >= 1) std::snprintf(t, sizeof t, "%s = %.2f s", name.c_str(), sec);
  else std::snprintf(t, sizeof t, "%s = %.0f ms", name.c_str(), sec * 1000);
  const float w = float(len * ppb), tw = textW(x, t, 9), x1 = room.right() - 14, xs = x1 - w, tx = xs - 6 - tw, y = std::floor(room.bottom() - 13) + 0.5f;
  if (tx < room.left() + 20) return;
  const SkColor col = withAlpha(x.th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.24f);
  textAt(c, x, t, tx, y + 3, 9, col);
  const SkPaint line = lineP(col);
  c->drawLine(xs, y, x1, y, line);
  for (float e : {xs, x1}) c->drawLine(std::floor(e) + 0.5f, y - 3, std::floor(e) + 0.5f, y + 3, line);
}

// the bar of a microscope picture on a wave: a round time, and how big 6 dB is
void paintWaveScale(SkCanvas* c, const Ctx& x, const song::Song& S, const song::Clip& k, const SkRect& body, double ppb, float width, bool stereo) {
  if (body.height() < 38 || body.width() < 150) return;
  const double perSec = ppb / seconds(S, k.start, k.start + 1);
  double s = 0;
  for (double e : {.001, .002, .005, .01, .02, .05, .1, .2, .5, 1., 2., 5., 10., 20., 30., 60., 120., 300., 600.}) if (e * perSec >= 40) { s = e; break; }
  const float w = float(s * perSec);
  if (s <= 0 || w > 110) return;
  const std::string t = s < 1 ? number(s * 1000, 0) + " ms" : s < 60 ? number(s, 0) + " s" : number(s / 60, 0) + " min";
  // 6 dB down is half as high: the distance from full to half of one channel's upper half
  const float half = (stereo ? body.height() / 2 : body.height()) / 2, db = float(half / 2 * std::pow(10.0, std::min(0.0, k.gain) / 20));
  const bool showDb = db >= 7 && db <= body.height() * 0.45f;
  const float x1 = std::min(body.right(), width) - 8, xs = x1 - w, tw = textW(x, t, 9, true), dw = showDb ? textW(x, "6 dB", 9, true) + 14 : 0;
  const float y = std::floor(body.bottom() - 7) + 0.5f, left = xs - tw - 6 - dw;
  if (left < std::max(0.f, body.left()) + 6) return;
  const float up = std::max(10.f, showDb ? db + 4 : 10.f);
  c->drawRect(SkRect::MakeLTRB(left - 4, y - up, x1 + 4, y + 5), fillP(SkColorSetARGB(200, 0x17, 0x19, 0x1c)));
  const SkColor col = withAlpha(x.th.unit, 0.92f);
  const SkPaint line = lineP(col);
  textAt(c, x, t, xs - tw - 5, y + 3, 9, col, true);
  c->drawLine(xs, y, x1, y, line);
  for (float e : {xs, x1}) c->drawLine(std::floor(e) + 0.5f, y - 3, std::floor(e) + 0.5f, y + 3, line);
  if (!showDb) return;
  const float vx = std::floor(left + 2) + 0.5f;
  c->drawLine(vx, y - db, vx, y, line);
  c->drawLine(vx - 2, y - db, vx + 3, y - db, line);
  c->drawLine(vx - 2, y, vx + 3, y, line);
  textAt(c, x, "6 dB", vx + 5, y - db / 2 + 3, 9, col, true);
}

// a tiny cross with "bar · track" at every crossing of a bar line and a track line, while the ` key is held
void ArrTimeline::paintCrosses(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->fSong.get();
  if (!S || !fS->crosses) return;
  const ArrView& v = fS->fV;
  int n = 1;
  while (n < 4096 && 4 * n * v.ppb < 26) n *= 2;
  const float w = bounds().width(), h = bounds().height();
  const SkColor col = withAlpha(x.th.unit, 0.9f);
  const SkPaint line = lineP(col);
  float lastText = -1e9f;
  for (int i = S->sigs.pos(std::max(0.0, v.x0) + 1e-6).bar / n * n;; i += n) {
    const float cx = std::floor(xOf(S->sigs.barStart(i))) + 0.5f;
    if (cx > w) break;
    if (cx < -4) continue;
    const bool text = cx - lastText >= 44 && v.rowH * fS->fV.scale >= 26;
    if (text) lastText = cx;
    for (size_t k = 0; k < S->tracks.size(); ++k) {
      const float cy = std::floor(fS->fRowY[k] - v.y0) + 0.5f;
      if (S->tracks[k].hidden || cy < 0 || cy > h) continue;
      c->drawLine(cx - 3, cy, cx + 4, cy, line);
      c->drawLine(cx, cy - 3, cx, cy + 4, line);
      if (text) textAt(c, x, std::to_string(i + 1) + " · " + std::to_string(k + 1), cx + 4, cy + 10, 9, col, true);
    }
  }
}

}  // namespace fn::ui
