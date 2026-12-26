// Fortuan Native: the small line at the right end of a clip's name strip (clip_info.h).
#include "arrange/clip_info.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPathUtils.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
constexpr float kSize = 8.6f;                     // the letters; the name has 9.6
constexpr float kPicW = 13, kPicH = 10;           // every picture's box
constexpr float kBlockW = 5, kBlockH = 8, kBlockGap = 2;
constexpr float kGap = 5, kPicGap = 4;            // beside the point between two parts; between two pictures of changes
const char* const kPoint = "\xC2\xB7";

SkPath stroked(SkPathBuilder& b, float w) {
  SkPaint p = lineP(SK_ColorBLACK, w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  return skpathutils::FillPathWithPaint(b.detach(), p);
}
// The pictures, each one path, so that a see-through ink has the same strength everywhere in it
const SkPath& notesPic() {  // three notes as they lie in the clip
  static const SkPath p = [] {
    SkPathBuilder b;
    for (const SkPoint at : {SkPoint{0, 6.6f}, SkPoint{3.6f, 3.8f}, SkPoint{8, 1}}) b.addRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(at.x(), at.y(), 5, 2.2f), 0.6f, 0.6f));
    return b.detach();
  }();
  return p;
}
const SkPath& wavePic() {
  static const SkPath p = [] {
    SkPathBuilder b;
    const float h[] = {3, 8, 5, 9, 4};
    for (int i = 0; i < 5; ++i) b.addRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(0.5f + i * 2.6f, 5 - h[i] / 2, 1.4f, h[i]), 0.7f, 0.7f));
    return b.detach();
  }();
  return p;
}
const SkPath& warpPic() {  // a wave and a warp marker
  static const SkPath p = [] {
    SkPathBuilder w;
    w.moveTo(0.5f, 5);
    w.cubicTo(1.5f, 1, 2.5f, 1, 3.5f, 5);
    w.cubicTo(4.5f, 9, 5.5f, 9, 6.5f, 5);
    SkPathBuilder b(stroked(w, 1.1f));
    b.addPolygon({{{7.6f, 0.5f}, {11.4f, 0.5f}, {11.4f, 1.3f}, {10, 3.4f}, {10, 9}, {9, 9}, {9, 3.4f}, {7.6f, 1.3f}}}, true);
    return b.detach();
  }();
  return p;
}
const SkPath& backPic() {
  static const SkPath p = [] {
    SkPathBuilder b;
    for (const float x : {1.f, 7.f}) b.addPolygon({{{x + 5, 1}, {x + 5, 9}, {x, 5}}}, true);
    return b.detach();
  }();
  return p;
}
const SkPath& pitchPic() {  // a pitch line with a dot on it
  static const SkPath p = [] {
    SkPathBuilder l;
    l.moveTo(0.6f, 8);
    l.cubicTo(2.6f, 8, 2.6f, 5, 4.6f, 5);
    l.cubicTo(6.6f, 5, 6.6f, 2, 8.6f, 2);
    l.lineTo(12.2f, 2);
    SkPathBuilder b(stroked(l, 1.2f));
    b.addCircle(4.6f, 5, 1.3f);
    return b.detach();
  }();
  return p;
}

struct Part {
  const SkPath* pic = nullptr;
  std::string text;
  float w = 0;
  bool change = false;
};
}  // namespace

std::string clipBarsText(double bars) {
  char t[32];
  const double b = std::round(bars * 10) / 10;
  std::snprintf(t, sizeof t, "%g %s", b, b == 1 ? "bar" : "bars");
  return t;
}
std::string clipGainText(double db) {
  const double g = std::round(db * 10) / 10;
  if (g == 0) return {};
  char t[32];
  std::snprintf(t, sizeof t, "%s%g dB", g < 0 ? "\xE2\x88\x92" : "+", std::fabs(g));
  return t;
}
std::string clipTimesText(double n) {
  char t[24];
  if (std::fabs(n - std::round(n)) < 0.03) std::snprintf(t, sizeof t, "\xC3\x97%d", (int)std::lround(n));
  else std::snprintf(t, sizeof t, "\xC3\x97%.1f", n);
  return t;
}

void drawClipInfo(SkCanvas* c, const Ctx& x, const ClipInfo& i, float right, float mid, float room, SkColor ink) {
  if (room < kBlockW) return;
  Part all[7];
  int n = 0;
  const bool blocks = i.passes > 1, number = blocks && i.asNumber();
  const float point = textW(x, kPoint, kSize);
  auto say = [&](std::string t, bool change) { if (!t.empty()) { all[n].w = textW(x, t, kSize); all[n].text = std::move(t); all[n++].change = change; } };
  auto draw = [&](const SkPath& p, bool change) { all[n].pic = &p; all[n].w = kPicW; all[n++].change = change; };
  auto between = [&](const Part& a, const Part& b) { return a.change && b.change && a.pic && b.pic ? kPicGap : 2 * kGap + point; };
  float w = 0;
  for (int less = i.open ? 0 : 2;; ++less) {  // what goes when room is short: the length, the changes, the mark, the blocks
    if (less > 3) return;
    for (int k = 0; k < n; ++k) all[k] = Part();
    n = 0;
    if (less < 3) draw(i.midi ? notesPic() : wavePic(), false);
    if (less < 2) {
      say(clipGainText(i.gain), true);
      if (i.warp) draw(warpPic(), true);
      if (i.rev) draw(backPic(), true);
      if (i.pitch) draw(pitchPic(), true);
    }
    if (less < 1) say(clipBarsText(i.bars), false);
    if (number) say(clipTimesText(i.times), false);
    else if (blocks) all[n++].w = i.passes * (kBlockW + kBlockGap) - kBlockGap;
    w = 0;
    for (int k = 0; k < n; ++k) w += all[k].w + (k ? between(all[k - 1], all[k]) : 0);
    if (n && w <= room) break;
  }
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  const float s = m.getScaleX() > 0 ? m.getScaleX() : 1, ty = m.getTranslateY();
  auto pixY = [&](float v) { return (std::round(v * s + ty) - ty) / s; };
  auto pixX = [&](float v) { return (std::round(v * s + m.getTranslateX()) - m.getTranslateX()) / s; };
  const float foot = mid + kSize * 0.36f;  // the letters' baseline: figures and capitals stand in the middle
  const SkPaint fill = fillP(ink);
  float at = right - w;
  for (int k = 0; k < n; ++k) {
    const Part& p = all[k];
    if (k) {
      const float g = between(all[k - 1], p);
      if (g > kPicGap) textAt(c, x, kPoint, at + kGap, foot, kSize, withAlpha(ink, SkColorGetA(ink) / 255.f * 0.6f));
      at += g;
    }
    if (p.pic) {
      SkAutoCanvasRestore back(c, true);
      c->translate(pixX(at), pixY(mid - kPicH / 2));
      c->drawPath(*p.pic, fill);
    } else if (!p.text.empty()) {
      textAt(c, x, p.text, at, foot, kSize, ink);
    } else {  // a block for each pass; one that is cut short is an outline, filled as far as it plays
      const float top = pixY(mid - kBlockH / 2);
      int nth = 0;
      for (const float played : i.played) {
        if (played <= 0) continue;
        const SkRect r = SkRect::MakeXYWH(pixX(at + nth++ * (kBlockW + kBlockGap)), top, kBlockW, kBlockH);
        SkPathBuilder b(SkPathFillType::kEvenOdd);
        b.addRRect(SkRRect::MakeRectXY(r, 1, 1));
        if (const float a = r.left() + 1 + (kBlockW - 2) * played; played < 1) b.addRect(SkRect::MakeLTRB(a, r.top() + 1, r.right() - 1, r.bottom() - 1));
        c->drawPath(b.detach(), fill);
      }
    }
    at += p.w;
  }
}

}  // namespace fn::ui
