#include "keyboard/genie.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>

#include "core/ui/anim.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "include/core/SkVertices.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {
namespace {
constexpr int kRows = 28, kCols = 6;
constexpr SkColor kLight = 0xff8fe3ff;
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
}  // namespace

Genie::Genie(Times t) : fTimes(t) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
  widthPct(100);
  YGNodeStyleSetHeightPercent(node(), 100);
  outset = 0;
}

void Genie::start(View* win, sk_sp<SkPicture> pic, SkRect from, SkRect button, bool in) {
  stop();
  if (!pic || from.isEmpty()) return;
  fWin2 = win;
  fPic = std::move(pic);
  fFrom = from.makeOutset(win->outset, win->outset);
  fTo = button;
  fIn = in;
  fT0 = -1;
  fSec = 0;
  if (!in) { win->alpha = 0; win->invalidate(); }
  animate();
  overlayMoved();
}

bool Genie::stop() {
  if (!fPic) return false;
  if (!fIn && View::alive(fWin2) && fWin2->alpha < 1) stands();
  fPic = nullptr;
  fImg = nullptr;
  overlayMoved();
  return true;
}

// it has arrived: the window itself again, and what lies round its edges with it
void Genie::stands() {
  fWin2->alpha = 1;
  if (window()) window()->invalidateAll();
}

bool Genie::tick(double now) {
  if (!fPic) return false;
  if (fT0 < 0) fT0 = now;  // the first frame: the clock may have rested before it
  fSec = float(now - fT0);
  if (!fIn && fSec >= fTimes.out && fWin2 && fWin2->alpha < 1) stands();
  if (fSec >= (fIn ? fTimes.in + fTimes.settle : fTimes.out)) { stop(); return false; }
  overlayMoved();
  return true;
}

// The two sides bend toward the button first, then everything slides down the funnel and ends in the button's middle.
SkPoint Genie::at(const SkRect& f, const SkRect& b, float u, float v, float t) {
  const bool down = b.centerY() > f.centerY();
  const float dir = down ? 1.f : -1.f, reach = down ? f.top() : -f.bottom(), end = dir * b.centerY();
  const float D = std::max(1.f, end - reach);
  const float y0 = dir * (f.top() + v * f.height());
  const float bend = easeInOut(std::min(1.f, t / 0.5f)), k = std::clamp((t - 0.12f) / 0.88f, 0.f, 1.f), slide = std::pow(k, 1.9f);
  const float y = y0 <= end ? std::min(y0 + slide * D, end) : y0 + (end - y0) * std::min(1.f, slide * 1.5f);
  const float in = bend * smooth(0, 1, (y - reach) / D), half = b.width() * 0.32f * (1 - slide);
  const float l = f.left() + (b.centerX() - half - f.left()) * in, r = f.right() + (b.centerX() + half - f.right()) * in;
  return {l + (r - l) * u, dir * y};
}

float Genie::glow(float s, bool in, float inLen, float settle) {
  if (!in) return 1 - smooth(0, inLen * 0.72f, s);
  return smooth(inLen * 0.45f, inLen * 0.92f, s) * (1 - smooth(inLen, inLen + settle, s));
}

void Genie::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fPic) return;
  if (const float g = glow(fSec, fIn, (float)fTimes.in, (float)fTimes.settle); g > 0.004f) {
    const SkRect b = fTo;
    const float R = b.width() * 1.1f;
    const SkColor cs[2] = {withAlpha(kLight, 0.26f * g), withAlpha(kLight, 0)};
    SkPaint p;
    p.setAntiAlias(true);
    p.setBlendMode(SkBlendMode::kPlus);
    p.setShader(SkGradientShader::MakeRadial(b.center(), R, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawCircle(b.center(), R, p);
    p.setShader(nullptr);
    p.setColor(withAlpha(kLight, 0.22f * g));
    c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), p);
  }
  const float t = fIn ? std::min(1.f, fSec / (float)fTimes.in) : std::max(0.f, 1 - fSec / (float)fTimes.out);
  if (t >= 1) return;
  if (!fImg) {
    const SkISize s = fPic->cullRect().roundOut().size();
    if (s.isEmpty()) return;
    const SkImageInfo ii = SkImageInfo::MakeN32Premul(s.width(), s.height(), c->imageInfo().refColorSpace());
    sk_sp<SkSurface> f = c->makeSurface(ii);
    if (!f) f = SkSurfaces::Raster(ii);
    if (!f) return;
    f->getCanvas()->clear(SK_ColorTRANSPARENT);
    f->getCanvas()->drawPicture(fPic);
    fImg = f->makeImageSnapshot();
    if (auto m = fImg->withDefaultMipmaps()) fImg = m;  // it gets very small on the way
  }
  SkPoint pos[(kRows + 1) * (kCols + 1)], tex[(kRows + 1) * (kCols + 1)];
  uint16_t idx[kRows * kCols * 6];
  int n = 0, m = 0;
  for (int r = 0; r <= kRows; ++r)
    for (int k = 0; k <= kCols; ++k) {
      const float u = k / (float)kCols, v = r / (float)kRows;
      pos[n] = at(fFrom, fTo, u, v, t);
      tex[n++] = {u * fImg->width(), v * fImg->height()};
    }
  for (int r = 0; r < kRows; ++r)
    for (int k = 0; k < kCols; ++k) {
      const uint16_t a = uint16_t(r * (kCols + 1) + k), b = a + 1, d = uint16_t(a + kCols + 1), e = d + 1;
      for (uint16_t i : {a, b, d, b, e, d}) idx[m++] = i;
    }
  SkPaint p;
  p.setShader(fImg->makeShader(SkTileMode::kClamp, SkTileMode::kClamp, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear)));
  p.setAlphaf(1 - 0.5f * smooth(0.75f, 1, t));
  c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, n, pos, tex, nullptr, m, idx), SkBlendMode::kSrcOver, p);
}

}  // namespace fn::ui
