// A smooth line through many points, cheap for the GPU (24 Dec 2026, benchmark B1 on the Mac mini).
// SkCanvas::drawPath with an antialiased stroke through hundreds of points is the costliest way to draw a curve on Skia's
// GPU backend: every frame the stroke is turned into an outline and the outline into a mask. The spectrum's two curves
// took more of the UI thread than the rest of the bottom strip together. Here the line is a band of triangles with soft
// edges, one draw, nothing to work out but the points: the edge fades over one device pixel, as antialiasing does.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "include/core/SkBlendMode.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPoint.h"
#include "include/core/SkVertices.h"

namespace fn::ui {

// `pts` in the canvas's own points, `width` in the same; joins are mitred (limited), ends are cut straight.
// colorAt(i) = the colour at point i; between two points the GPU goes from one to the other
template <class ColorAt>
inline void polylineOf(SkCanvas* c, const SkPoint* pts, size_t n, float width, ColorAt colorAt) {
  if (!c || n < 2) return;
  const float scale = std::max(0.01f, c->getLocalToDeviceAs3x3().getMinScale());
  const float px = 1 / scale;                           // one device pixel in points
  const float out = width / 2 + px / 2;                 // where the line has faded away
  const float in = std::max(0.f, width / 2 - px / 2);   // where it is still whole
  // a line thinner than a pixel: as wide as a pixel, as much lighter
  const float full = std::min(1.f, width * scale);
  std::vector<SkPoint> pos;
  std::vector<SkColor> col;
  std::vector<uint16_t> idx;
  auto flush = [&] {
    if (!idx.empty())
      c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, (int)pos.size(), pos.data(), nullptr, col.data(), (int)idx.size(), idx.data()),
                      SkBlendMode::kDst, SkPaint());
    pos.clear(); col.clear(); idx.clear();
  };
  pos.reserve(std::min<size_t>(n, 16000) * 4);
  col.reserve(pos.capacity());
  idx.reserve(std::min<size_t>(n, 16000) * 18);
  auto unit = [](SkPoint a, SkPoint b) {
    SkPoint d{b.x() - a.x(), b.y() - a.y()};
    const float l = std::sqrt(d.x() * d.x() + d.y() * d.y());
    return l > 1e-6f ? SkPoint{d.x() / l, d.y() / l} : SkPoint{0, 0};
  };
  bool have = false;  // the band's four points of the point before are in `pos`
  for (size_t i = 0; i < n; ++i) {
    const SkPoint a = i > 0 ? unit(pts[i - 1], pts[i]) : SkPoint{0, 0}, b = i + 1 < n ? unit(pts[i], pts[i + 1]) : SkPoint{0, 0};
    const SkPoint d0 = a.isZero() ? b : a, d1 = b.isZero() ? a : b;
    if (d0.isZero() && d1.isZero()) continue;  // a point on top of its neighbours
    // the join's direction: across the line, half way between the two pieces, longer where they meet at an angle
    SkPoint m{-(d0.y() + d1.y()), d0.x() + d1.x()};
    const float ml = std::sqrt(m.x() * m.x() + m.y() * m.y());
    if (ml < 1e-4f) m = {-d0.y(), d0.x()}; else m = {m.x() / ml, m.y() / ml};
    const float cosHalf = std::fabs(m.x() * -d0.y() + m.y() * d0.x());
    const float k = 1 / std::max(cosHalf, 0.4f);  // the limit: a needle's tip stays short
    if (pos.size() + 4 > 65000) {  // 16 bit indices: the next band starts with the point before
      const std::vector<SkPoint> p4(pos.end() - 4, pos.end());
      const std::vector<SkColor> c4(col.end() - 4, col.end());
      flush();
      pos = p4;
      col = c4;
    }
    const uint16_t at = (uint16_t)pos.size();
    pos.push_back({pts[i].x() + m.x() * out * k, pts[i].y() + m.y() * out * k});
    pos.push_back({pts[i].x() + m.x() * in * k, pts[i].y() + m.y() * in * k});
    pos.push_back({pts[i].x() - m.x() * in * k, pts[i].y() - m.y() * in * k});
    pos.push_back({pts[i].x() - m.x() * out * k, pts[i].y() - m.y() * out * k});
    const SkColor own = colorAt(i), core = SkColorSetA(own, (U8CPU)std::lround(SkColorGetA(own) * full)), none = SkColorSetA(own, 0);
    col.insert(col.end(), {none, core, core, none});
    if (have)
      for (uint16_t s = 0; s < 3; ++s) {
        const uint16_t p0 = (uint16_t)(at - 4 + s), q0 = (uint16_t)(at + s);
        idx.insert(idx.end(), {p0, (uint16_t)(p0 + 1), q0, (uint16_t)(p0 + 1), (uint16_t)(q0 + 1), q0});
      }
    have = true;
  }
  flush();
}
inline void polyline(SkCanvas* c, const SkPoint* pts, size_t n, float width, SkColor color) {
  polylineOf(c, pts, n, width, [color](size_t) { return color; });
}
inline void polyline(SkCanvas* c, const std::vector<SkPoint>& pts, float width, SkColor color) { polyline(c, pts.data(), pts.size(), width, color); }

// The shape between two lines with the same number of points, each point of both in its own colour (no soft edge: it lies
// under a line or is see-through).
template <class ColorAt>
inline void bandBetween(SkCanvas* c, const SkPoint* a, const SkPoint* b, size_t n, ColorAt colorAt) {
  if (!c || n < 2 || n > 32000) return;
  std::vector<SkPoint> pos(n * 2);
  std::vector<SkColor> col(n * 2);
  for (size_t i = 0; i < n; ++i) {
    pos[2 * i] = a[i];
    pos[2 * i + 1] = b[i];
    col[2 * i] = col[2 * i + 1] = colorAt(i);
  }
  c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangleStrip_VertexMode, (int)pos.size(), pos.data(), nullptr, col.data()), SkBlendMode::kDst, SkPaint());
}

// The shape between a line through many points and a level line at `base`, filled: the cheap stand-in for a closed path
// with a fill or an up-down gradient. `colorAt(y)` gives the colour at a height; between the line and the level the GPU
// goes straight from one to the other, which is exactly an up-down gradient that has no stop in between. The line's edge
// fades over one device pixel.
template <class ColorAt>
inline void areaUnder(SkCanvas* c, const SkPoint* pts, size_t n, float base, ColorAt colorAt) {
  if (!c || n < 2) return;
  const float px = 1 / std::max(0.01f, c->getLocalToDeviceAs3x3().getMinScale());
  std::vector<SkPoint> pos;
  std::vector<SkColor> col;
  std::vector<uint16_t> idx;
  auto flush = [&] {
    if (!idx.empty())
      c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, (int)pos.size(), pos.data(), nullptr, col.data(), (int)idx.size(), idx.data()),
                      SkBlendMode::kDst, SkPaint());
    pos.clear(); col.clear(); idx.clear();
  };
  pos.reserve(std::min<size_t>(n, 21000) * 3);
  col.reserve(pos.capacity());
  idx.reserve(std::min<size_t>(n, 21000) * 12);
  const SkColor low = colorAt(base);
  for (size_t i = 0; i < n; ++i) {
    // away from the level line, across the line
    const SkPoint a = pts[i > 0 ? i - 1 : i], b = pts[i + 1 < n ? i + 1 : i];
    SkPoint m{-(b.y() - a.y()), b.x() - a.x()};
    const float ml = std::sqrt(m.x() * m.x() + m.y() * m.y());
    const float side = pts[i].y() <= base ? -1.f : 1.f;
    if (ml < 1e-6f) m = {0, side}; else { m = {m.x() / ml, m.y() / ml}; if (m.y() * side < 0) m = {-m.x(), -m.y()}; }
    if (pos.size() + 3 > 65000) {
      const std::vector<SkPoint> p3(pos.end() - 3, pos.end());
      const std::vector<SkColor> c3(col.end() - 3, col.end());
      flush();
      pos = p3;
      col = c3;
    }
    const uint16_t at = (uint16_t)pos.size();
    const SkColor here = colorAt(pts[i].y());
    // the edge fades from half a pixel inside the line to half a pixel outside it, as an antialiased edge does
    pos.push_back({pts[i].x() + m.x() * px / 2, pts[i].y() + m.y() * px / 2});
    pos.push_back({pts[i].x() - m.x() * px / 2, pts[i].y() - m.y() * px / 2});
    pos.push_back({pts[i].x(), base});
    col.insert(col.end(), {SkColorSetA(here, 0), here, low});
    if (at >= 3)
      for (uint16_t s = 0; s < 2; ++s) {
        const uint16_t p0 = (uint16_t)(at - 3 + s), q0 = (uint16_t)(at + s);
        idx.insert(idx.end(), {p0, (uint16_t)(p0 + 1), q0, (uint16_t)(p0 + 1), (uint16_t)(q0 + 1), q0});
      }
  }
  flush();
}

}  // namespace fn::ui
