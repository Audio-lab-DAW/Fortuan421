// Fortuan Native: the effect cards (fx_cards.h).
#include "devices/fx_cards.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/utils/SkParsePath.h"

namespace fn::dev {
namespace {
constexpr float kW = 104, kH = 60, kLogo = 24;  // the fields the pictures and the logos are drawn on

struct Layer {
  float w;  // stroke width, 0 = filled
  int col;
  float alpha;
  int dash;  // 0 none, 1 long, 2 dots
  SkPath path;
};
struct Card {
  int plate = 0;  // 0 dark, 1 solid (the effect's colour), 2 light (warm white)
  std::vector<Layer> pic, logo;
};

const std::unordered_map<std::string, Card>& all() {
  static const std::unordered_map<std::string, Card> m = [] {
    std::unordered_map<std::string, Card> out;
    Card* cur = nullptr;
#define FXCARD(type, plateN) cur = &out[type]; cur->plate = plateN;
#define PIC(width, colour, a, dashes, d) cur->pic.push_back({width, colour, a, dashes, SkParsePath::FromSVGString(d).value_or(SkPath())});
#define LOGO(width, colour, a, dashes, d) cur->logo.push_back({width, colour, a, dashes, SkParsePath::FromSVGString(d).value_or(SkPath())});
#include "devices/fx_cards.inc"
#undef FXCARD
#undef PIC
#undef LOGO
    return out;
  }();
  return m;
}

void layers(SkCanvas* c, const std::vector<Layer>& ls, const SkColor* cols) {
  for (const Layer& l : ls) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(ui::withAlpha(cols[l.col], l.alpha));
    if (l.w > 0) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(l.w);
      p.setStrokeCap(l.dash ? SkPaint::kButt_Cap : SkPaint::kRound_Cap);
      p.setStrokeJoin(SkPaint::kRound_Join);
      if (l.dash) {
        const SkScalar on[2] = {l.dash == 1 ? 3.f : 1.5f, l.dash == 1 ? 3.f : 2.5f};
        p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(on, 2), 0));
      }
    }
    c->drawPath(l.path, p);
  }
}
}  // namespace

bool hasFxCard(const std::string& type) { return all().count(type) > 0; }

bool drawFxPicture(SkCanvas* c, const SkRect& r, const std::string& type, SkColor col) {
  auto it = all().find(type);
  if (it == all().end()) return false;
  const float k = std::min(r.width() / kW, r.height() / kH);
  c->save();
  c->clipRect(r, true);
  c->translate(r.centerX() - kW * k / 2, r.centerY() - kH * k / 2);
  c->scale(k, k);
  // the effect's colour, white ink, the grey of the sound going in, the grid
  const SkColor cols[4] = {col, 0xffe4e4e6, 0xff5c5d61, 0xff2a2b2d};
  layers(c, it->second.pic, cols);
  c->restore();
  return true;
}

bool drawFxLogo(SkCanvas* c, const SkRect& r, const std::string& type, SkColor col) {
  auto it = all().find(type);
  if (it == all().end()) return false;
  const Card& e = it->second;
  // the same numbers as the sheet of tools/native-app/make_fx_cards.py: every effect is a brand with its own plate
  SkColor bg, cols[2];
  if (e.plate == 1) bg = col, cols[0] = ui::mix(col, SK_ColorBLACK, 0.18f), cols[1] = SK_ColorWHITE;
  else if (e.plate == 2) bg = 0xffece8e0, cols[0] = ui::mix(col, SK_ColorBLACK, 0.55f), cols[1] = 0xff141516;
  else bg = ui::mix(col, 0xff0e0f10, 0.12f), cols[0] = col, cols[1] = 0xffe4e4e6;
  SkPaint p;
  p.setColor(bg);
  c->drawRect(r, p);
  const float k = std::min(r.width(), r.height()) / kLogo * 0.75f;  // the mark keeps an eighth of the plate free all round
  c->save();
  c->translate(r.centerX() - kLogo * k / 2, r.centerY() - kLogo * k / 2);
  c->scale(k, k);
  layers(c, e.logo, cols);
  c->restore();
  return true;
}

}  // namespace fn::dev
