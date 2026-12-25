// Fortuan Native: the Morph pad's picture (morph.h).
#include "devices/morph.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "core/ui/flat.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;
namespace mp = al::morph;

namespace {
constexpr float kIn = 14;  // the pad's edge inside the picture
constexpr int kTintW = 60, kTintH = 40;
SkPaint fill(SkColor col) { SkPaint p; p.setAntiAlias(true); p.setColor(col); return p; }
SkPaint stroke(SkColor col, float w) { SkPaint p = fill(col); p.setStyle(SkPaint::kStroke_Style); p.setStrokeCap(SkPaint::kRound_Cap); p.setStrokeWidth(w); return p; }
}  // namespace

SkColor morphColor(int i) {
  static const SkColor c[] = {0xff4cc9f0, 0xfff2b35e, 0xffb583ff, 0xff6ee7b7, 0xffff7a7a};  // colour: each dot keeps its own in every theme, as the kinds of modulators do
  return c[std::clamp(i, 0, 4)];
}

MorphField::MorphField(float h) : fH(h) {
  screen = true;
  width(widthFor(h)).height(h);
  tip = "Drag: the finger glides between the dots, and the device with it. Double-click: the sound as it is now becomes a dot there. Drag a dot to move it, right-click it for more";
}
SkPoint MorphField::toView(double x, double y) const { return {kIn + (float)x * (widthFor(fH) - 2 * kIn), fH - kIn - (float)y * (fH - 2 * kIn)}; }
void MorphField::toPad(SkPoint p, double& x, double& y) const {
  x = std::clamp((p.x() - kIn) / (widthFor(fH) - 2 * kIn), 0.f, 1.f);
  y = std::clamp((fH - kIn - p.y()) / (fH - 2 * kIn), 0.f, 1.f);
}

void MorphField::setMod(const Value& m) {
  if (!fMod.isNull() && fMod.sameNode(m)) return;
  const bool dots = !fMod.isNull() && fMod.get("p").get("dots").sameNode(m.get("p").get("dots"));
  fMod = m;
  if (!dots) { fPad = song::mpPad(m.get("p")); fTint = nullptr; }
  if (fHand >= fPad.n) fHand = -1;
  if (fOver >= fPad.n) fOver = -1;
  invalidate();
}
void MorphField::setFinger(double x, double y) {
  x = std::clamp(x, 0.0, 1.0); y = std::clamp(y, 0.0, 1.0);
  if (std::fabs(x - fX) < 1e-4 && std::fabs(y - fY) < 1e-4) return;
  fX = x; fY = y;
  invalidate();
}

void MorphField::paint(SkCanvas* c, const Ctx& x) {
  ++drawn;
  c->drawRRect(cornered(bounds(), 6), fill(wellGround(0xff06070a)));
  const float al = song::modOff(fMod) ? .4f : 1;
  const Value dots = fMod.get("p").get("dots");
  if (!fPad.n) {
    auto t = x.text.paragraph("Set the device the way you like, then double-click here. That sound becomes the first dot.", 10, withAlpha(SK_ColorWHITE, .7f), widthFor(fH) - 50);
    t->paint(c, 25, (fH - t->getHeight()) / 2);
    return;
  }
  if (!fTint) {
    SkBitmap b;
    b.allocN32Pixels(kTintW, kTintH, true);
    for (int j = 0; j < kTintH; ++j)
      for (int i = 0; i < kTintW; ++i) {
        double w[mp::MOST], r = 0, g = 0, u = 0, X, Y;
        toPad({(i + .5f) / kTintW * widthFor(fH), (j + .5f) / kTintH * fH}, X, Y);
        mp::weights(fPad, X, Y, w);
        for (int k = 0; k < fPad.n; ++k) { const SkColor q = morphColor(k); r += w[k] * SkColorGetR(q); g += w[k] * SkColorGetG(q); u += w[k] * SkColorGetB(q); }
        b.erase(SkColorSetRGB((U8CPU)r, (U8CPU)g, (U8CPU)u), SkIRect::MakeXYWH(i, j, 1, 1));
      }
    b.setImmutable();
    fTint = b.asImage();
  }
  c->save();
  c->clipRRect(cornered(bounds(), 6), true);
  SkPaint t;
  t.setAlphaf(.26f * al);
  c->drawImageRect(fTint, bounds(), SkSamplingOptions(SkFilterMode::kLinear), &t);
  double w[mp::MOST];
  mp::weights(fPad, fX, fY, w);
  const SkPoint f = toView(fX, fY);
  for (int k = 0; k < fPad.n; ++k)
    if (w[k] > .004) c->drawLine(f, toView(fPad.x[k], fPad.y[k]), stroke(withAlpha(morphColor(k), (.2f + .7f * (float)w[k]) * al), 1 + 2 * (float)w[k]));
  for (int k = 0; k < fPad.n; ++k) {
    const SkPoint p = toView(fPad.x[k], fPad.y[k]);
    const bool lit = k == fHand || (fHand < 0 && !fDrag && k == fOver);
    const float r = 5.5f + 4 * (float)w[k] + (lit ? 1.5f : 0);
    c->drawCircle(p, r + 1.5f, fill(wellGround(0xff06070a)));
    c->drawCircle(p, r, fill(withAlpha(morphColor(k), al)));
    auto n = x.text.paragraph(std::string(dots.at((size_t)k).get("name").str()), 9, withAlpha(SK_ColorWHITE, (lit ? 1 : .85f) * al), 110);
    const float nw = n->getLongestLine();
    const bool under = p.y() + r + 14 < fH;
    n->paint(c, std::clamp(p.x() - nw / 2, 3.f, widthFor(fH) - nw - 3), under ? p.y() + r + 1 : p.y() - r - 13);
  }
  c->drawCircle(f, 7, stroke(withAlpha(SK_ColorBLACK, .6f * al), 4));
  c->drawCircle(f, 7, stroke(withAlpha(SK_ColorWHITE, al), 2));
  c->restore();
  if (al < 1) x.text.paragraph("Switched off", 8.5f, withAlpha(SK_ColorWHITE, .45f), 100)->paint(c, 8, 4);
}

int MorphField::hit(SkPoint p) const {
  int best = -1;
  float d = 12;
  for (int k = 0; k < fPad.n; ++k) if (const float q = SkPoint::Distance(p, toView(fPad.x[k], fPad.y[k])); q < d) { d = q; best = k; }
  return best;
}
Cursor MorphField::cursorAt(SkPoint, uint32_t) const { return fPad.n ? Cursor::Grab : Cursor::None; }
void MorphField::hoverChanged() { if (!hovered() && fOver >= 0) { fOver = -1; invalidate(); } }

bool MorphField::pointer(const PointerEvent& e, SkPoint p) {
  double x, y;
  toPad(p, x, y);
  if (e.kind == PointerEvent::Move && !fDrag && fHand < 0) {
    if (const int k = hit(p); k != fOver) { fOver = k; invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Down && e.button != 0) {
    if (onMenu) onMenu(hit(p), p);
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    if (e.clicks >= 2 || !fPad.n) {  // the first click moved the finger here: what sounded before it is kept
      if (hit(p) < 0 && onKeep && (e.clicks >= 2)) onKeep(-1, x, y, fWasX, fWasY);
      return true;
    }
    fWasX = fX; fWasY = fY;
    fMoved = false;
    const int k = hit(p);
    if (k >= 0 && SkPoint::Distance(p, toView(fX, fY)) > 10) { fHand = k; invalidate(); return true; }
    fDrag = true;
    if (onFinger) onFinger(fX, fY, 0);
    if (k < 0) { setFinger(x, y); if (onFinger) onFinger(x, y, 1); }
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fHand >= 0) {
      const SkPoint q = toView(fPad.x[fHand], fPad.y[fHand]);
      if (!fMoved && SkPoint::Distance(p, q) < 3) return true;
      fMoved = true;
      if (onDot) onDot(fHand, x, y);
      return true;
    }
    setFinger(x, y);
    if (onFinger) onFinger(x, y, 1);
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fHand >= 0 && !fMoved && onFinger) {  // a click on a dot: the finger goes there
      const double X = fPad.x[fHand], Y = fPad.y[fHand];
      onFinger(fX, fY, 0);
      setFinger(X, Y);
      onFinger(X, Y, 1);
      onFinger(X, Y, 2);
    } else if (fDrag && onFinger) onFinger(fX, fY, 2);
    fHand = -1;
    fDrag = false;
    invalidate();
    return true;
  }
  return false;
}

void drawMorphMini(SkCanvas* c, const SkRect& r, const Value& m, SkColor col, float alpha) {
  const Value p = m.get("p");
  const mp::Pad P = song::mpPad(p);
  auto at = [&](double x, double y) { return SkPoint{r.left() + 6 + (float)x * (r.width() - 12), r.bottom() - 4 - (float)y * (r.height() - 8)}; };
  auto num = [&](const char* k) { const Value v = p.get(k); return v.isNum() ? std::clamp(v.num(), 0.0, 1.0) : .5; };
  const SkPoint f = at(num("px"), num("py"));
  double w[mp::MOST];
  mp::weights(P, num("px"), num("py"), w);
  for (int k = 0; k < P.n; ++k) {
    if (w[k] > .004) c->drawLine(f, at(P.x[k], P.y[k]), stroke(withAlpha(morphColor(k), .6f * alpha), 1));
    c->drawCircle(at(P.x[k], P.y[k]), 2.6f, fill(withAlpha(morphColor(k), alpha)));
  }
  c->drawCircle(f, 3.4f, stroke(withAlpha(col, alpha), 1.4f));
}

}  // namespace fn::dev
