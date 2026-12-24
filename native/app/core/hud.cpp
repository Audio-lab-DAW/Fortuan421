// Fortuan Native (task NUI stage 3): see hud.h.
#include "core/hud.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/text.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn {

void FrameStats::add(const FrameTiming& t) {
  fRing[fHead] = t;
  fHead = (fHead + 1) % kN;
  fCount = std::min(fCount + 1, kN);
  ++fDrawn;
}

double FrameStats::avg(double FrameTiming::*m, int n) const {
  n = std::min(n, fCount);
  double s = 0;
  int k = 0;
  for (int i = 0; i < n; ++i) {
    double v = at(i).*m;
    if (v < 0) continue;  // not reported
    s += v;
    ++k;
  }
  return k ? s / k : -1;
}

double FrameStats::p95(double FrameTiming::*m, int n) const {
  n = std::min(n, fCount);
  std::vector<double> v;
  v.reserve(n);
  for (int i = 0; i < n; ++i)
    if (at(i).*m >= 0) v.push_back(at(i).*m);
  if (v.empty()) return -1;
  size_t k = std::min(v.size() - 1, (size_t)(v.size() * 0.95));
  std::nth_element(v.begin(), v.begin() + k, v.end());
  return v[k];
}

static std::string ms(double v) {
  if (v < 0) return "-";
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  return b;
}

SkRect hudRect(bool simple, const SkPoint* at, float viewW, float viewH) {
  const float w = simple ? 74 : 330, h = simple ? 26 : 194;
  SkPoint p = at ? *at : SkPoint{viewW - w - 12, 12};
  return SkRect::MakeXYWH(std::clamp(p.x(), 0.f, std::max(0.f, viewW - w)), std::clamp(p.y(), 0.f, std::max(0.f, viewH - h)), w, h);
}

void drawHudSimple(SkCanvas* c, const TextKit& text, double fps, const SkRect& at) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SkColorSetARGB(215, 14, 16, 22));
  c->drawRRect(SkRRect::MakeRectXY(at, 7, 7), p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(SkColorSetARGB(70, 255, 255, 255));
  c->drawRRect(SkRRect::MakeRectXY(at.makeInset(0.5f, 0.5f), 6.5f, 6.5f), p);
  p.setStyle(SkPaint::kFill_Style);
  char t[24];
  if (fps > 0) std::snprintf(t, sizeof t, "%.0f fps", fps);
  else std::snprintf(t, sizeof t, "- fps");
  const SkFont& f = text.mono();
  const float w = utf8::width(f, t);
  p.setColor(SkColorSetRGB(225, 230, 238));
  utf8::draw(c, t, at.centerX() - w / 2, at.centerY() + 4, f, p);
}

void drawHud(SkCanvas* c, const TextKit& text, const FrameStats& s, const HudInfo& info, const SkRect& at) {
  const float W = at.width(), H = at.height(), pad = 10;
  const float x0 = at.x(), y0 = at.y();
  SkPaint bg;
  bg.setColor(SkColorSetRGB(14, 16, 22));
  bg.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x0, y0, W, H), 8, 8), bg);

  const SkFont& f = text.typewriter();  // numbers filled up with spaces, inside one text
  SkPaint fg;
  fg.setAntiAlias(true);
  fg.setColor(SkColorSetRGB(225, 230, 238));
  SkPaint dim = fg;
  dim.setColor(SkColorSetRGB(140, 148, 160));

  double iv = s.avgInterval(), fps = iv > 0 ? 1000.0 / iv : 0;
  char line[160];
  float y = y0 + pad + 11;
  std::snprintf(line, sizeof line, "%s  %dx%d @%.0fx  display %.0f Hz", info.backend.c_str(), info.widthPx,
                info.heightPx, info.scale, info.displayHz);
  utf8::draw(c, line, x0 + pad, y, f, dim);
  y += 16;
  if (iv > 0)
    std::snprintf(line, sizeof line, "%5.1f fps   frame %s ms (p95 %s)", fps, ms(iv).c_str(), ms(s.p95Interval()).c_str());
  else
    std::snprintf(line, sizeof line, "idle: a frame only when something changes");
  utf8::draw(c, line, x0 + pad, y, f, fg);
  y += 16;
  std::snprintf(line, sizeof line, "UI %s ms (p95 %s)   GPU %s ms", ms(s.avgCpu()).c_str(), ms(s.p95Cpu()).c_str(),
                ms(s.avgGpu()).c_str());
  utf8::draw(c, line, x0 + pad, y, f, fg);
  y += 16;
  if (info.shapesShown)
    std::snprintf(line, sizeof line, "%d shapes  %s  frames drawn %llu", info.shapes,
                  info.animating ? "animating" : "paused (idle = no frames)", (unsigned long long)s.drawn());
  else
    std::snprintf(line, sizeof line, "frames drawn %llu   idle = no frames", (unsigned long long)s.drawn());
  utf8::draw(c, line, x0 + pad, y, f, dim);
  y += 16;
  std::snprintf(line, sizeof line, "redrawn %4.1f %% of window  %d rect(s)  %d views", info.dirtyShare * 100,
                info.dirtyRects, info.views);
  utf8::draw(c, line, x0 + pad, y, f, dim);

  // graph: bars = frame interval, cyan line = UI ms, orange line = GPU ms; guides at 8.3 / 16.7 / 33.3 ms
  const float gx = x0 + pad, gy = y + 10, gw = W - 2 * pad, gh = H - (gy - y0) - pad;
  const float maxMs = 40;
  auto Y = [&](double v) { return gy + gh - (float)std::min(v, (double)maxMs) / maxMs * gh; };
  SkPaint guide;
  guide.setColor(SkColorSetARGB(70, 255, 255, 255));
  for (double g : {8.333, 16.667, 33.333}) c->drawLine(gx, Y(g), gx + gw, Y(g), guide);
  const int n = s.count();
  const float bw = gw / FrameStats::kN;
  SkPaint bar;
  for (int i = 0; i < n; ++i) {
    const FrameTiming& t = s.at(i);
    if (t.intervalMs <= 0) continue;  // a lone frame after a rest
    float x = gx + gw - (i + 1) * bw;
    bar.setColor(t.intervalMs > 18 ? SkColorSetRGB(230, 90, 80) : SkColorSetRGB(70, 160, 110));
    c->drawRect(SkRect::MakeLTRB(x, Y(t.intervalMs), x + bw, gy + gh), bar);
  }
  auto line2 = [&](double FrameTiming::*m, SkColor col) {
    SkPathBuilder p;
    bool started = false;
    for (int i = 0; i < n; ++i) {
      double v = s.at(i).*m;
      if (v < 0) { started = false; continue; }
      float x = gx + gw - (i + 0.5f) * bw;
      if (!started) { p.moveTo(x, Y(v)); started = true; } else p.lineTo(x, Y(v));
    }
    SkPaint lp;
    lp.setAntiAlias(true);
    lp.setStyle(SkPaint::kStroke_Style);
    lp.setStrokeWidth(1.2f);
    lp.setColor(col);
    c->drawPath(p.detach(), lp);
  };
  line2(&FrameTiming::cpuMs, SkColorSetRGB(90, 200, 255));
  line2(&FrameTiming::gpuMs, SkColorSetRGB(255, 170, 60));
}

}  // namespace fn
