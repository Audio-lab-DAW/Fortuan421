// Fortuan Native: PicSwitch, a small button that stands on a device's picture.
// The buttons that change what a drag on the picture does stand on the picture itself, at its top left, as small signs
// (Ilja, 26 Dec 2026; rules MT1 to MT3 in docs/native-ui/design-language.md): the pencil is a step away from the curve it
// draws, not across the device in the parameters' top row. A sign where one is known (pencil, round arrow), a word where
// none is (Pitch, Amp). Lit = on.
#pragma once
#include <cmath>
#include <functional>
#include <string>
#include <utility>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/flat.h"
#include "core/ui/theme.h"
#include "core/ui/view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {

class PicSwitch : public ui::View {
 public:
  enum Sign { Word, Pencil, Undo };
  static constexpr float kH = 20;
  PicSwitch(Sign sign, std::string name, std::string t) : fSign(sign), fName(std::move(name)) {
    tip = std::move(t);
    cursor = Cursor::Point;
    height(kH).shrink(0);
    width(wide());
  }
  float wide() const { return fSign == Word ? 12 + 5.6f * (float)fName.size() : 24; }
  bool on = false;
  std::function<void()> onClick;
  std::string describe() const override { return fName; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.button != 0) return e.kind == PointerEvent::Down;  // a right click here is not one on the picture
    if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
    if (e.kind == PointerEvent::Up) {
      const bool was = std::exchange(fDown, false);
      invalidate();
      if (was && hovered() && onClick) onClick();
      return true;
    }
    return fDown;
  }
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const SkRect b = bounds().makeInset(1, 1);
    SkPaint bg;
    bg.setAntiAlias(true);
    bg.setColor(on ? x.th.accentFill : ui::withAlpha(SK_ColorBLACK, fDown ? 0.6f : 0.42f));  // a dark seat: the sign reads over any picture
    c->drawRRect(ui::cornered(b, 4), bg);
    if (!on && (hovered() || fDown)) {
      SkPaint e;
      e.setAntiAlias(true);
      e.setStyle(SkPaint::kStroke_Style);
      e.setStrokeWidth(1);
      e.setColor(ui::withAlpha(SK_ColorWHITE, 0.28f));
      c->drawRRect(ui::cornered(b, 4), e);
    }
    const SkColor ink = on ? x.th.onAccent : ui::withAlpha(SK_ColorWHITE, hovered() ? 0.95f : 0.72f);
    if (fSign == Word) {
      const SkFont f = x.text.inter(600, 10);
      SkPaint t;
      t.setAntiAlias(true);
      t.setColor(ink);
      utf8::draw(c, fName, b.centerX() - utf8::width(f, fName) / 2, b.centerY() + 3.5f, f, t);
      return;
    }
    const float ox = b.centerX() - 5.5f, oy = b.centerY() - 5.5f;  // an 11 pt box
    SkPaint p;
    p.setAntiAlias(true);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.3f);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    p.setColor(ink);
    if (fSign == Pencil) {
      SkPathBuilder q;
      q.moveTo(ox + 1.2f, oy + 9.8f).lineTo(ox + 2.1f, oy + 6.7f).lineTo(ox + 7.7f, oy + 1.1f).lineTo(ox + 9.9f, oy + 3.3f).lineTo(ox + 4.3f, oy + 8.9f).close();
      c->drawPath(q.detach(), p);
      c->drawLine(ox + 6.3f, oy + 2.5f, ox + 8.5f, oy + 4.7f, p);
    } else {  // a round arrow that turns back
      const SkRect r = SkRect::MakeXYWH(ox + 1, oy + 1, 9, 9);
      SkPathBuilder q;
      q.addArc(r, -50, -280);
      c->drawPath(q.detach(), p);
      const float a = -50 * 3.14159265f / 180, ex = r.centerX() + 4.5f * std::cos(a), ey = r.centerY() + 4.5f * std::sin(a);
      c->drawLine(ex, ey, ex - 3.4f, ey - 0.4f, p);
      c->drawLine(ex, ey, ex + 0.4f, ey - 3.4f, p);
    }
  }

 private:
  Sign fSign;
  std::string fName;
  bool fDown = false;
};

// a row of them at a picture's top left, placed by hand over the picture
inline ui::View* picSwitchRow(ui::View* picture, float left = 3, float top = 2) {
  ui::View* row = picture->add<ui::View>();
  YGNodeStyleSetPositionType(row->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(row->node(), YGEdgeLeft, left);
  YGNodeStyleSetPosition(row->node(), YGEdgeTop, top);
  row->row().gap(2);
  return row;
}

}  // namespace fn::dev
