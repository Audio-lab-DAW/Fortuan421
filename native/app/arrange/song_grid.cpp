// Fortuan Native (task RST-B): see song_grid.h.
#include "arrange/song_grid.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"

namespace fn::ui {

SongGridLook songGridLook;

float gridFade(double px) {
  const float t = (float)std::clamp(std::log2(std::max(px, 1e-3) / 8), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

void paintSongGrid(SkCanvas* c, const song::SigMap* G, double x0, double ppb, double b0, double b1, float y0, float y1, float dpr,
                   const std::function<float(double)>& share, SkColor ink, float k) {
  b0 = std::max(0.0, b0);
  if (b1 <= b0 || ppb <= 0 || y1 <= y0 || songGridLook.bright <= 0) return;
  const bool flat = !G || G->flat();
  auto barStart = [&](int i) { return flat ? i * 4.0 : G->barStart(i); };
  auto barOf = [&](double b) { return flat ? (int)std::floor(b / 4 + 1e-9) : G->pos(b + 1e-6).bar; };
  dpr = std::max(1.f, dpr);
  const float strength = songGridLook.bright / 50 * std::clamp(std::sqrt(dpr / 1.75f), 0.7f, 1.15f) * k;
  const float beat = 0.092f * strength, six = 0.053f * strength, band = 0.05f * strength, phrase = songGridLook.fourBars ? 0.22f * strength : beat;
  auto snap = [&](double b) { return std::round(float((b - x0) * ppb) * dpr) / dpr; };
  SkPaint p;  // whole device pixels, no antialiasing
  auto rect = [&](double at, float x, float w, float a) {
    if (share) a *= share(at);
    if (a < 0.004f || w <= 0) return;
    p.setColor(SkColorSetA(ink, (U8CPU)std::lround(std::min(1.f, a) * 255)));
    c->drawRect(SkRect::MakeXYWH(x, y0, w, y1 - y0), p);
  };
  const double bar = 4 * ppb;  // a bar's width (as if 4/4: only the fades use it)

  // bands: every other group of 1, 4, 16, ... bars a little lighter; a level takes over from the finer one while zooming
  float finer = 0;
  for (int n = 1; n <= 1024; n *= 4) {
    const float in = gridFade(n * bar / 3), w = in * (1 - finer);
    finer = in;
    if (w < 0.01f) continue;
    for (int k = (barOf(b0) / n) | 1; barStart(k * n) <= b1; k += 2) {
      const float xa = snap(barStart(k * n));
      rect(barStart(k * n), xa, snap(barStart((k + 1) * n)) - xa, band * w);
    }
  }

  // lines
  auto level = [](int i) { return i % 256 == 0 ? 256 : i % 64 == 0 ? 64 : i % 16 == 0 ? 16 : i % 4 == 0 ? 4 : 0; };
  const float f1 = gridFade(ppb), f2 = gridFade(ppb * 0.5), f3 = songGridLook.sixteenths ? gridFade(ppb * 0.25) : 0, fb = gridFade(bar);
  const bool close = songGridLook.sixteenths && songGridLook.fine;  // these come in later: seen before Smart snap uses them, never a wall
  const float f4 = close ? gridFade(ppb / 8 * 8 / 14) : 0, f5 = close ? gridFade(ppb / 16 * 8 / 14) : 0;
  auto barLine = [&](int i, float plain) {
    const int n = level(i);
    const double b = barStart(i);
    if (b >= b0 - 1 / ppb) rect(b, snap(b), 1 / dpr, n ? phrase * gridFade(n * bar) : plain);
  };
  int step = 1;  // bars between drawn bar lines
  if (f1 <= 0.01f) while (step < 16384 && gridFade(step * bar) <= 0.01f) step *= 4;
  for (int i = barOf(b0) / step * step; barStart(i) <= b1; i += step) {
    barLine(i, beat * (f1 > 0.01f ? f1 : fb));
    if (f1 <= 0.01f) continue;
    const double s0 = barStart(i), s1 = barStart(i + 1), st = f5 > 0.01f ? 0.0625 : f4 > 0.01f ? 0.125 : f3 > 0.01f ? 0.25 : f2 > 0.01f ? 0.5 : 1;
    for (int k = 1; s0 + k * st < s1 - 1e-6; ++k) {
      const double b = s0 + k * st;
      if (b < b0 - 1 / ppb) continue;
      if (b > b1) break;
      const bool whole = std::fabs(b - std::round(b)) < 1e-6, half = std::fabs(b * 2 - std::round(b * 2)) < 1e-6;
      const bool sixteenth = std::fabs(b * 4 - std::round(b * 4)) < 1e-6, third = std::fabs(b * 8 - std::round(b * 8)) < 1e-6;
      rect(b, snap(b), 1 / dpr, whole ? beat * f1 : half ? six * 1.3f * f2 : sixteenth ? six * f3 : six * (third ? 0.8f * f4 : 0.65f * f5));
    }
  }
}

}  // namespace fn::ui
