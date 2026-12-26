// Fortuan Native: the buttons of the flat design language (see face_button.h).
#include "core/ui/face_button.h"
#include "core/ui/materials.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {
SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
void box(SkCanvas* c, const SkRect& r, float rad, SkColor col) { c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), solid(col)); }
}  // namespace

FaceButton::FaceButton(Face f, const std::string& pic, const std::string& text, std::function<void()> click, SkColor col, const std::string& name)
    : Button(text, std::move(click)), fFace(f), fPic(!pic.empty()), fBare(text.empty()), fG(glyphNamed(pic)), fCol(col), fSaid(name) {
  if (fBare) { fLabel->setHidden(true); padding(0); width(28); }
  if (fPic) shrink(0);
  fLabel->colorFn = [this](const Theme& t) { return ink(t); };
  room();
}

void FaceButton::setBrief(bool on, float w) {
  if (fBare || !fPic || (on == fBrief && (!on || w == fBriefW))) return;
  fBrief = on;
  fBriefW = w;
  fLabel->setHidden(on);
  if (on) width(w); else if (fTight > 0) width(fTight); else YGNodeStyleSetWidthAuto(node());
  room();
  invalidate();
}

namespace { constexpr float kTightLeft = 23, kTightRight = 5; }

float FaceButton::tightWidth() { return kTightLeft + fLabel->measure(1e5f, false, 0, false).width() + kTightRight; }

void FaceButton::setTight(float w) {
  if (w == fTight) return;
  fTight = w;
  if (!fBrief) { if (w > 0) width(w); else YGNodeStyleSetWidthAuto(node()); }
  room();
  invalidate();
}

void FaceButton::room() {
  if (fBare) return;
  if (fBrief) {
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 0);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 0);
    relayout();
    return;
  }
  if (fTight > 0) {  // what is more than the least stands half at each side
    const float more = std::max(0.f, (fTight - tightWidth()) / 2);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, kTightLeft + more);
    YGNodeStyleSetPadding(node(), YGEdgeRight, kTightRight + more);
    relayout();
    return;
  }
  const bool flat = flatNow();
  YGNodeStyleSetPadding(node(), YGEdgeLeft, fPic || (flat && fFace == Tick) ? 27 : 9);
  YGNodeStyleSetPadding(node(), YGEdgeRight, flat && fFace == Drop ? 21 : 9);
  relayout();
}

SkColor FaceButton::ink(const Theme& t) const {
  if (!enabled()) return t.dis;
  if (!flatNow()) return fOn ? SK_ColorWHITE : t.btnInk;
  if (fFace == Main || (fOn && (fFace == Choice || fFace == Drop))) return t.onAccent;
  return fOn || fFace == Drop ? t.ink : t.lab;
}

void FaceButton::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const Theme& t = x.th;
  const float cx = fBare || fBrief ? b.centerX() - (lists ? 5 : 0) : fTight > 0 ? 12 + std::max(0.f, (fTight - const_cast<FaceButton*>(this)->tightWidth()) / 2) : 16.f;
  if (!flatNow()) {
    Button::paint(c, x);
    if (fPic) picture(c, {cx, b.centerY()}, !enabled() ? t.dis : fOn ? SK_ColorWHITE : fCol ? mix(fCol, t.btnInk, 0.8f) : t.btnInk);
    if (lists && (fBare || fBrief)) drawListArrow(c, {b.right() - 7, b.centerY() + 0.5f}, withAlpha(ink(t), 0.72f));
    return;
  }
  const bool hot = hovered() && enabled(), down = fPressed && hovered();
  const float rad = t.radius + 1;
  // on = a lamp, where on fills its face (a tab has a line, a tick box its tick). Main is always blue: an action, not a state
  const bool chip = fFace == Choice || (fFace == Tick && fBrief);
  Lit lit(this, c, x);
  if (fOn && (chip || fFace == Drop)) lit.lamp(chip ? b.makeInset(2, 2) : b, t.accentFill);
  lit.ready();
  switch (fFace) {
    case Tab:
      if (fOn) {
        box(c, b, rad, t.strip);
        SkPaint p = solid(withAlpha(t.ink, 0.14f));
        p.setStyle(SkPaint::kStroke_Style);
        p.setStrokeWidth(1);
        c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), p);
      } else if (hot) box(c, b, rad, withAlpha(t.ink, down ? 0.1f : 0.06f));
      break;
    case Choice:
      if (fOn) box(c, b.makeInset(2, 2), t.radius, hot ? mix(t.accentFill, SK_ColorWHITE, 0.92f) : t.accentFill);
      else if (hot) box(c, b.makeInset(2, 2), t.radius, withAlpha(t.ink, down ? 0.12f : 0.07f));
      if (fOn) lit.edge(b.makeInset(2, 2), t.radius, true);
      break;
    case Tick:
      if (fBrief) {  // no room for the box: the picture on the chosen colour
        if (fOn) box(c, b.makeInset(2, 2), t.radius, hot ? mix(t.accentFill, SK_ColorWHITE, 0.92f) : t.accentFill);
        else if (hot) box(c, b.makeInset(2, 2), t.radius, withAlpha(t.ink, down ? 0.12f : 0.07f));
        if (fOn) lit.edge(b.makeInset(2, 2), t.radius, true);
        picture(c, {cx, b.centerY()}, fOn ? t.onAccent : ink(t));
        return;
      }
      drawTick(c, t, SkRect::MakeXYWH(7, b.centerY() - 7, 14, 14), fOn ? 1 : 0, hot);
      return;
    case Main:
    case Drop: {
      const bool blue = fFace == Main || fOn;
      box(c, b, rad, mix(blue ? t.accentFill : t.strip, down ? SK_ColorBLACK : SK_ColorWHITE, down ? 0.88f : hot ? 0.93f : 1.f));
      lit.edge(b, rad, blue);
      break;
    }
    case Key: break;
  }
  if (fPic) picture(c, {cx, b.centerY()}, fCol && enabled() ? fCol : fG.solid && enabled() ? t.ink : ink(t));  // (a logo keeps its own white)
  if (lists && (fBare || fBrief)) drawListArrow(c, {b.right() - 7, b.centerY() + 0.5f}, withAlpha(ink(t), 0.72f));
  if (fFace == Drop && !fBrief) {
    const float ax = b.right() - 12, ay = b.centerY() + 1.5f;
    SkPathBuilder a;
    a.moveTo(ax - 3, ay - 3);
    a.lineTo(ax, ay);
    a.lineTo(ax + 3, ay - 3);
    SkPaint p = solid(fOn ? t.onAccent : t.lab);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.4f);
    c->drawPath(a.detach(), p);
  }
}

void ChoiceBox::paint(SkCanvas* c, const Ctx& x) {
  if (x.th.flat) box(c, bounds(), x.th.radius + 1, x.th.well);
}

}  // namespace fn::ui
