// Fortuan Native: see note_art.h.
#include "arrange/note_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"

namespace fn::ui {
namespace {
constexpr double kTone = 2, kApart = 4;  // device pixels between two notes: only tone / only notes
constexpr double kCell = 2;              // device pixels between two points of the tone
struct Seg { double a, b; };             // pixels from the clip's start
struct Bend { double x, d; };            // the strength's slope changes by d at x
}  // namespace

sk_sp<SkVertices> noteMesh(const song::Clip& c, const std::function<float(int)>& top, float noteH, SkColor ink, double px) {
  if (c.notes.empty() || c.len <= 0 || px <= 0) return nullptr;
  // by pitch, in the order of the song
  static thread_local std::vector<Seg> all, row;
  static thread_local std::vector<Bend> bends;
  static thread_local std::vector<float> tone;
  static thread_local std::vector<SkPoint> pos;
  static thread_local std::vector<SkColor> col;
  std::array<uint32_t, 257> at{};
  for (const song::Note& n : c.notes) ++at[(size_t)n.p + 1];
  for (size_t i = 1; i < at.size(); ++i) at[i] += at[i - 1];
  all.resize(c.notes.size());
  {
    std::array<uint32_t, 257> to = at;
    for (const song::Note& n : c.notes) all[to[n.p]++] = {std::max(0.f, n.s) * px, std::min((double)n.s + n.l, c.len) * px};
  }
  pos.clear();
  col.clear();
  const double end = c.len * px, inv = 1 / px;
  const float inkA = SkColorGetA(ink);
  for (int p = 0; p < 256; ++p) {
    const auto from = all.begin() + at[(size_t)p], to = all.begin() + at[(size_t)p + 1];
    if (from == to) continue;
    auto before = [](const Seg& a, const Seg& b) { return a.a < b.a; };
    if (!std::is_sorted(from, to, before)) std::sort(from, to, before);
    row.clear();
    for (auto s = from; s != to; ++s) {
      if (s->a >= end) continue;
      if (!row.empty() && s->a - row.back().a < 1e-4 * px) row.back().b = std::max(row.back().b, s->b);  // twice the same note
      else row.push_back(*s);
    }
    bends.clear();
    const size_t cells = (size_t)std::ceil(end / kCell) + 1;
    size_t t0 = cells, t1 = 0;  // the touched points of the tone
    for (size_t i = 0; i < row.size(); ++i) {
      const double a = row[i].a, next = i + 1 < row.size() ? row[i + 1].a - a : 1e18, prev = i ? a - row[i - 1].a : 1e18;
      // at least a pixel wide while there is room, so that short hits never vanish
      const double b = std::min({std::max(row[i].b, a + std::min(1.0, next / 2)), a + next, end});
      if (b <= a) continue;
      const double u = std::clamp((std::min(prev, next) - kTone) / (kApart - kTone), 0.0, 1.0), w = u * u * (3 - 2 * u);
      if (w > 0) {  // the note itself: the part of each pixel it covers
        bends.push_back({a - 0.5, w});
        bends.push_back({std::min(a + 0.5, b - 0.5), -w});
        bends.push_back({std::max(a + 0.5, b - 0.5), -w});
        bends.push_back({b + 0.5, w});
      }
      if (w < 1) {  // its share of the tone, on the two points around each part
        const size_t k0 = (size_t)(a / kCell), k1 = std::min((size_t)(b / kCell), cells - 2 + (cells < 2));
        if (t0 > t1) tone.assign(cells + 1, 0);
        for (size_t k = k0; k <= k1; ++k) {
          const float x0 = (float)std::max(0.0, a / kCell - k), x1 = (float)std::min(1.0, b / kCell - k);
          if (x1 <= x0) continue;
          const float r = (x1 * x1 - x0 * x0) / 2;
          tone[k] += float(1 - w) * (x1 - x0 - r);
          tone[k + 1] += float(1 - w) * r;
        }
        t0 = std::min(t0, k0);
        t1 = std::max(t1, k1 + 1);
      }
    }
    if (t0 <= t1) {
      if (t0 == 0) tone[0] *= 2;  // half of its reach lies before the clip
      double slope = 0;
      if (t0 > 0) { slope = tone[t0] / kCell; bends.push_back({(t0 - 1.0) * kCell, slope}); }
      else { bends.push_back({-1e-3, tone[0] * 1e3}); slope = tone[0] * 1e3; }
      for (size_t k = t0; k <= t1; ++k) {
        const double s = (tone[k + 1] - tone[k]) / kCell;
        if (std::fabs(s - slope) > 1e-7) { bends.push_back({k * kCell, s - slope}); slope = s; }
      }
      if (slope != 0) bends.push_back({(t1 + 1) * kCell, -slope});
    }
    auto left = [](const Bend& a, const Bend& b) { return a.x < b.x; };
    if (!std::is_sorted(bends.begin(), bends.end(), left)) std::sort(bends.begin(), bends.end(), left);
    // along the bends: a strip wherever there is something
    const float y0 = top(p), y1 = y0 + noteH;
    double v = 0, slope = 0, x = 0;
    bool in = false;
    auto point = [&](double at, double strength) {
      const SkColor k = SkColorSetA(ink, (U8CPU)std::lround(std::clamp(strength, 0.0, 1.0) * inkA));
      const float bx = float(at * inv);
      if (!in && !pos.empty()) {  // on from the strip before, without a triangle in between
        pos.push_back(pos.back()); col.push_back(0);
        pos.push_back({bx, y0}); col.push_back(0);
      }
      pos.push_back({bx, y0}); col.push_back(k);
      pos.push_back({bx, y1}); col.push_back(k);
      in = true;
    };
    for (size_t i = 0; i < bends.size();) {
      const double bx = bends[i].x;
      v += slope * (bx - x);
      double d = 0;
      for (; i < bends.size() && bends[i].x - bx < 1e-9; ++i) d += bends[i].d;
      const double was = slope;
      slope += d;
      x = bx;
      if (std::fabs(slope) < 1e-6) slope = 0;
      if (std::fabs(d) < 1e-7) continue;
      const bool empty = std::fabs(v) < 1e-4;
      if (empty) v = 0;
      if (was == 0 && slope == 0 && empty) continue;
      point(bx, v);
      if (empty && slope == 0) in = false;
    }
  }
  if (pos.size() < 4) return nullptr;
  return SkVertices::MakeCopy(SkVertices::kTriangleStrip_VertexMode, (int)pos.size(), pos.data(), nullptr, col.data());
}

void drawNoteMesh(SkCanvas* c, const sk_sp<SkVertices>& m) {
  if (m) c->drawVertices(m, SkBlendMode::kDst, SkPaint());
}
}  // namespace fn::ui
