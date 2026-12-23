// Fortuan Native: the instrument emblems (emblems.h).
#include "devices/emblems.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "include/utils/SkParsePath.h"

namespace fn::dev {
namespace {
constexpr float kW = 68, kH = 40;  // the field the marks are drawn on

struct Layer {
  float w;      // stroke width, 0 = filled
  int col;      // 0 the light ink, 1 the emblem's accent, 2 the tile's dark (a cut-out)
  float alpha;
  SkPath path;
};
struct Emblem {
  SkColor tile, accent;
  std::vector<Layer> layers;
};

const std::unordered_map<std::string, Emblem>& all() {
  static const std::unordered_map<std::string, Emblem> m = [] {
    std::unordered_map<std::string, Emblem> out;
    Emblem* cur = nullptr;
#define EMBLEM(type, tileC, accentC) cur = &out[type]; cur->tile = tileC; cur->accent = accentC;
#define LAYER(width, colour, a, d) cur->layers.push_back({width, colour, a, SkParsePath::FromSVGString(d).value_or(SkPath())});
#include "devices/emblems.inc"
#undef EMBLEM
#undef LAYER
    return out;
  }();
  return m;
}

SkColor shade(SkColor c, float f) {  // f < 1 darker, f > 1 towards white
  auto ch = [&](int v) { return (U8CPU)std::clamp(f <= 1 ? v * f : v + (255 - v) * (f - 1), 0.f, 255.f); };
  return SkColorSetRGB(ch(SkColorGetR(c)), ch(SkColorGetG(c)), ch(SkColorGetB(c)));
}
}  // namespace

bool hasEmblem(const std::string& type) { return all().count(type) > 0; }

bool drawEmblem(SkCanvas* c, const SkRect& r, const std::string& type, float round) {
  auto it = all().find(type);
  if (it == all().end()) return false;
  const Emblem& e = it->second;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r, round, round), true);
  {  // the tile: the instrument's own colour, lighter at the top left
    SkPoint pts[2] = {{r.left(), r.top()}, {r.right(), r.bottom()}};
    SkColor cs[2] = {shade(e.tile, 1.16f), shade(e.tile, 0.62f)};
    SkPaint g;
    g.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(r, g);
  }
  const float k = std::min(r.width() / kW, r.height() / kH);
  c->translate(r.centerX() - kW * k / 2, r.centerY() - kH * k / 2);
  c->scale(k, k);
  const SkColor cols[3] = {0xfff6f8fc, e.accent, shade(e.tile, 0.45f)};
  SkPaint p;
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  for (const Layer& l : e.layers) {
    p.setStyle(l.w > 0 ? SkPaint::kStroke_Style : SkPaint::kFill_Style);
    p.setStrokeWidth(l.w);
    p.setColor(ui::withAlpha(cols[l.col], l.alpha));
    c->drawPath(l.path, p);
  }
  c->restore();
  return true;
}

}  // namespace fn::dev
