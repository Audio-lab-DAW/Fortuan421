#include "mixer/fader_looks.h"

#include <algorithm>

#include "core/ui/view.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {
namespace {
using L = FaderLook;
constexpr SkColor kGroove = 0xff040506, kEdge = 0x12ffffff;
// name, side, bars, bar, segment on / gap, tint, groove, its ink and edge, fill, its alpha, cap, w, h, r, three inks, line, ridges
const FaderLook kLooks[kFaderLooks] = {
    {"Classic", false, 24, 5, 0, 0, 0, 4, kGroove, kEdge, 4, .75f, L::Down, 28, 16, 3, 0xff787b86, 0xff36383f, 0xff4a4d57, 0xffffffff, false},
    {"Console", true, 12, 5, 4, 1, 0, 6, 0xff030304, 0x1affffff, 2, .55f, L::Down, 20, 32, 3, 0xfff3f4f7, 0xff9a9da7, 0xffd1d3da, 0xff16181d, true},
    {"LED ladder", false, 26, 6, 3, 1, 0, 4, kGroove, kEdge, 4, .75f, L::Down, 26, 14, 2, 0xff2c2e36, 0xff1b1c22, 0xff0b0c0f, 0xffff4d4d, false},
    {"Dots", false, 24, 5, 4, 2, 0, 3, kGroove, kEdge, 3, .75f, L::Ball, 20, 20, 10, 0xffffffff, 0xffb9bdc7, 0xff6c707b, 0xff15171c, false},
    {"Hairline", false, 18, 2, 0, 0, 0, 1, 0x38ffffff, 0, 1, 1, L::Down, 30, 5, 2, 0xfff2f4f8, 0xfff2f4f8, 0xfff2f4f8, 0, false},
    {"Glass", false, 30, 7, 0, 0, 0, 6, 0x12ffffff, 0x14ffffff, 6, .45f, L::Down, 26, 22, 11, 0x70ffffff, 0x48ffffff, 0x30ffffff, 0xebffffff, false},
    {"Column", false, 21, 10, 0, 0, 0, 0, 0, 0, 0, 0, L::Down, 34, 2, 1, 0xfff2f3f7, 0xfff2f3f7, 0xfff2f3f7, 0, false},
    {"Zones", false, 26, 6, 0, 0, 1, 4, kGroove, kEdge, 4, .75f, L::Down, 24, 16, 2, 0xffe2e5ea, 0xffb8bcc3, 0xff8f939d, 0xff1b1d22, true},
    {"Level colour", false, 28, 7, 0, 0, 2, 4, kGroove, kEdge, 4, .75f, L::Down, 26, 16, 5, 0xff3c3f48, 0xff2c2e36, 0xff1c1e24, kTrackInk, false},
    {"Neon", false, 20, 3, 0, 0, 0, 2, 0x1fffffff, 0, 2, 1, L::Ring, 28, 12, 6, 0xe00a0b0f, 0xe00a0b0f, 0xe00a0b0f, kTrackInk, false},
    {"Vintage", false, 26, 6, 5, 2, 0, 6, 0xff050505, 0xff8a744a, 2, .4f, L::Down, 22, 24, 3, 0xfff5ecd4, 0xffdccea9, 0xffbdac82, 0xffc0392b, false},
    {"In the groove", false, 12, 5, 0, 0, 0, 0, 0, 0, 0, 0, L::Ring, 28, 14, 4, 0, 0, 0, 0xffeef1f6, false},
    {"Big blocks", false, 30, 9, 7, 2, 0, 4, kGroove, kEdge, 4, .75f, L::Across, 14, 34, 3, 0xff8d9099, 0xfff4f5f8, 0xff7f828c, 0xff111318, false},
    {"Rails", false, 34, 3, 0, 0, 0, 2, kGroove, kEdge, 2, .75f, L::Down, 12, 28, 2, 0xff5e616b, 0xff40424a, 0xff212329, 0xffffffff, false},
    {"Line and dot", false, 22, 3, 2, 2, 0, 4, 0x14ffffff, 0, 4, 1, L::Dot, 14, 14, 7, 0xff101217, 0xff101217, 0xffffffff, kTrackInk, false},
    {"Slate", true, 10, 4, 0, 0, 0, 5, 0xff141b1f, 0x0fffffff, 0, 0, L::Down, 22, 9, 2, 0xffe3e8ea, 0xffc7ced2, 0xffaab4b9, 0xff2b3338, false},
    {"Wide cap", true, 9, 4, 0, 0, 0, 3, 0xff0d0f12, 0x14ffffff, 3, .5f, L::Down, 28, 18, 1, 0xffdfe3e8, 0xffd0d5db, 0xffc2c7ce, 0xff1c1f24, false},
    {"Round cap", true, 9, 3, 2, 1, 0, 4, 0xff0a0a0b, 0x14ffffff, 0, 0, L::Down, 20, 26, 7, 0xfff2f2f4, 0xffc9c9cd, 0xffa9a9ae, 0xff3a3a3c, false},
    {"Slim bar", false, 18, 8, 0, 0, 0, 0, 0, 0, 0, 0, L::Down, 30, 4, 1, 0xfff0f0f0, 0xfff0f0f0, 0xfff0f0f0, 0, false},
    {"Ridged", true, 12, 5, 0, 0, 0, 5, 0xff050505, 0x1fffffff, 0, 0, L::Down, 18, 36, 2, 0xff9a9da3, 0xff6d7076, 0xff55585d, 0xfff4f4f4, true},
    {"Pill", true, 14, 6, 0, 0, 0, 2, 0xff1c1c1c, 0x1affffff, 2, .6f, L::Across, 14, 22, 7, 0xff8e9494, 0xffc9cfcf, 0xffabb1b1, 0, false},
    {"Flat bars", false, 22, 10, 0, 0, 0, 0, 0, 0, 0, 0, L::Down, 28, 4, 1, 0xfff2f4f8, 0xfff2f4f8, 0xfff2f4f8, 0, false},
    {"Twin column", false, 18, 7, 0, 0, 0, 0, 0, 0, 0, 0, L::Down, 34, 2, 1, 0xfff2f3f7, 0xfff2f3f7, 0xfff2f3f7, 0, false},
    {"Colour bars", false, 13, 6, 0, 0, 0, 0, 0, 0, 0, 0, L::Down, 24, 5, 1, 0xfff1f2f5, 0xfff1f2f5, 0xfff1f2f5, 0, false},
};

SkPaint ink(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
SkPaint edge(SkColor c, float w) {
  SkPaint p = ink(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  return p;
}
}  // namespace

const FaderLook& faderLook(int n) { return kLooks[(n < 1 || n > kFaderLooks ? kColumn : n) - 1]; }

void paintFaderGroove(SkCanvas* c, const FaderLook& l, const SkRect& lane, float y, SkColor track) {
  const float cx = lane.centerX();
  if (l.groove > 0) {
    SkRect g = SkRect::MakeLTRB(cx - l.groove / 2, lane.top(), cx + l.groove / 2, lane.bottom());
    c->drawRRect(SkRRect::MakeRectXY(g, 2, 2), ink(l.grooveInk));
    if (l.grooveEdge) c->drawRRect(SkRRect::MakeRectXY(g.makeOutset(0.5f, 0.5f), 2, 2), edge(l.grooveEdge, 1));
  }
  if (l.fill > 0 && y < lane.bottom())
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - l.fill / 2, y, cx + l.fill / 2, lane.bottom()), l.fill / 2, l.fill / 2),
                 ink(withAlpha(track, l.fillAlpha)));
}

void paintFaderCap(SkCanvas* c, const FaderLook& l, const SkRect& cap, SkColor track, bool lit) {
  const SkRRect rr = SkRRect::MakeRectXY(cap, l.capR, l.capR);
  auto col = [&](SkColor k) { return calmC(k == kTrackInk ? track : k); };
  const float y = cap.centerY();
  if (l.cap == L::Ring) {
    if (l.c0) c->drawRRect(rr, ink(l.c0));
    c->drawRRect(SkRRect::MakeRectXY(cap.makeInset(1, 1), l.capR - 1, l.capR - 1), edge(col(l.line), lit ? 2.5f : 1.75f));
    return;
  }
  if (l.cap == L::Dot) {
    c->drawCircle(cap.centerX(), y, l.capW / 2, ink(l.c0));
    c->drawCircle(cap.centerX(), y, l.capW / 2, edge(col(l.line), 2));
    c->drawCircle(cap.centerX(), y, lit ? 4.f : 3.f, ink(l.c2));
    return;
  }
  if (flatLook()) {  // the flat look: one even colour, no shadow; what tells the designs apart is their shape and their line
    c->drawRRect(rr, ink(l.cap == L::Ball ? calmC(l.c0) : calmC(l.c1)));
    if (l.ridges)
      for (float yy = cap.top() + 3; yy < cap.bottom() - 2; yy += 4) c->drawLine(cap.left() + 1, yy, cap.right() - 1, yy, edge(0x40000000, 1));
    if (l.line) c->drawRect(SkRect::MakeLTRB(cap.left(), y - 1, cap.right(), y + 1), ink(col(l.line)));
    if (lit) c->drawRRect(rr, ink(0x26ffffff));
    return;
  }
  // a flat soft edge under the cap stands in for the web app's blurred shadow (no blur in the Mixer: CPU rules)
  c->drawRRect(rr.makeOffset(0, 1.5f), ink(0x80000000));
  SkPaint p;
  p.setAntiAlias(true);
  const SkColor cs[3] = {calmC(l.c0), calmC(l.c1), calmC(l.c2)};
  const SkScalar at[3] = {0, 0.5f, 1};
  if (l.cap == L::Ball)
    p.setShader(SkGradientShader::MakeRadial({cap.left() + cap.width() * .35f, cap.top() + cap.height() * .28f}, cap.width() * .75f, cs, at, 3, SkTileMode::kClamp));
  else {
    const SkPoint q[2] = {{cap.left(), cap.top()}, l.cap == L::Across ? SkPoint{cap.right(), cap.top()} : SkPoint{cap.left(), cap.bottom()}};
    p.setShader(SkGradientShader::MakeLinear(q, cs, at, 3, SkTileMode::kClamp));
  }
  c->drawRRect(rr, p);
  if (l.ridges)
    for (float yy = cap.top() + 3; yy < cap.bottom() - 2; yy += 4) c->drawLine(cap.left() + 1, yy, cap.right() - 1, yy, edge(0x40000000, 1));
  if (l.line) c->drawRect(SkRect::MakeLTRB(cap.left(), y - 1, cap.right(), y + 1), ink(col(l.line)));
  if (lit) c->drawRRect(rr, ink(0x26ffffff));
}

}  // namespace fn::ui
