// Fortuan Native: the instrument emblems (emblems.h).
#include "devices/emblems.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "include/utils/SkParsePath.h"

namespace fn::dev {
namespace {
constexpr float kW = 68, kH = 40;  // the field the marks are drawn on

struct Layer {
  float w;      // stroke width, 0 = filled, -1 = a soft glow that fills the path's box and fades out to its edge
  int col;      // 0 the light ink, 1 the emblem's accent, 2 the tile's dark (a cut-out), 3 the plain hue
  float alpha;
  SkPath path;
};
struct Emblem {
  SkColor hue, accent;
  int plate = 0;  // 0 dark, 1 solid (the brand colour), 2 light (warm white)
  std::vector<Layer> layers;
};

const std::unordered_map<std::string, Emblem>& all() {
  static const std::unordered_map<std::string, Emblem> m = [] {
    std::unordered_map<std::string, Emblem> out;
    Emblem* cur = nullptr;
#define EMBLEM(type, hueC, accentC, plateN) cur = &out[type]; cur->hue = hueC; cur->accent = accentC; cur->plate = plateN;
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
  // the same numbers as tools/native-app/make_emblems.py (colours()): every instrument is a brand with its own plate
  SkColor g0, g1, i0, i1, cut, hc;
  if (e.plate == 1) {  // the brand colour, a white mark
    g0 = shade(e.hue, 1.08f), g1 = shade(e.hue, 0.70f), i0 = SK_ColorWHITE, i1 = shade(e.hue, 1.82f);
    cut = shade(e.hue, 0.42f), hc = shade(e.hue, 0.55f);
  } else if (e.plate == 2) {  // warm white, the mark in the dark brand colour
    g0 = 0xfff6f3ec, g1 = 0xffdcd7cb, i0 = shade(e.hue, 0.86f), i1 = shade(e.hue, 0.52f);
    cut = 0xffece8de, hc = shade(e.hue, 1.35f);
  } else {  // nearly black in the hue, the mark in light that runs from white into the hue
    g0 = shade(e.hue, 0.20f), g1 = shade(e.hue, 0.07f), i0 = shade(e.hue, 1.92f), i1 = shade(e.hue, 1.30f);
    cut = shade(e.hue, 0.09f), hc = e.hue;
  }
  const bool flat = ui::flatLook();  // one colour for the plate and one for the mark
  if (flat) g0 = ui::flatRun(g0, g1), i0 = ui::flatRun(i0, i1);
  if (flat) round = ui::flatCorner(round);
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r, round, round), true);
  {
    SkPoint pts[2] = {{r.left(), r.top()}, {r.left(), r.bottom()}};
    SkColor cs[2] = {g0, g1};
    SkPaint g;
    if (flat) g.setColor(g0); else g.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(r, g);
  }
  const float k = std::min(r.width() / kW, r.height() / kH);
  c->save();
  c->translate(r.centerX() - kW * k / 2, r.centerY() - kH * k / 2);
  c->scale(k, k);
  const SkColor cols[4] = {SK_ColorWHITE, e.accent, cut, hc};
  SkPoint ip[2] = {{0, 4}, {0, 36}};
  SkColor ic[2] = {i0, i1};
  const sk_sp<SkShader> ink = SkGradientShader::MakeLinear(ip, ic, nullptr, 2, SkTileMode::kClamp);
  for (const Layer& l : e.layers) {
    SkPaint p;
    p.setAntiAlias(true);
    if (l.w < 0) {  // a glow: only the dark plates glow
      if (e.plate != 0 || flat) continue;
      const SkRect b = l.path.getBounds();
      SkColor gc[2] = {ui::withAlpha(cols[l.col], l.alpha), ui::withAlpha(cols[l.col], 0)};
      SkMatrix m = SkMatrix::Translate(b.centerX(), b.centerY());
      m.preScale(b.width() / 2, b.height() / 2);
      p.setShader(SkGradientShader::MakeRadial({0, 0}, 1, gc, nullptr, 2, SkTileMode::kClamp, 0, &m));
      c->drawPath(l.path, p);
      continue;
    }
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    p.setStyle(l.w > 0 ? SkPaint::kStroke_Style : SkPaint::kFill_Style);
    p.setStrokeWidth(l.w);
    if (l.col == 0) {
      if (flat) p.setColor(i0); else p.setShader(ink);
      p.setAlphaf(l.alpha);
    } else {
      p.setColor(ui::withAlpha(cols[l.col], l.alpha));
    }
    c->drawPath(l.path, p);
  }
  c->restore();
  if (e.plate == 0) {  // a faint edge of light, so the dark tile stands off the dark page
    SkPaint p;
    p.setAntiAlias(true);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1);
    p.setColor(SkColorSetARGB(23, 255, 255, 255));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), std::max(0.f, round - 0.5f), std::max(0.f, round - 0.5f)), p);
  }
  c->restore();
  return true;
}

}  // namespace fn::dev
