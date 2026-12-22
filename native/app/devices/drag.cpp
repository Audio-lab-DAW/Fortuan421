// Fortuan Native (task W2-A): see drag.h.
#include "devices/drag.h"

#include <algorithm>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace fn::ui;

void DragMark::dirty() {
  if (!fTo.isEmpty()) invalidate(fTo.makeOutset(3, 3));
  invalidate(SkRect::MakeXYWH(fAt.x() - 330, fAt.y() - 34, 660, 60));
}

void DragMark::show(SkPoint at, SkRect target, bool line, SkColor col, const std::string& text) {
  dirty();
  fAt = at - SkPoint{kEdge, kEdge};
  fTo = target.makeOffset(-kEdge, -kEdge);
  fLine = line;
  fCol = col;
  fText = text;
  dirty();
}

void DragMark::paint(SkCanvas* c, const Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  if (!fTo.isEmpty()) {
    p.setColor(fLine ? fCol : withAlpha(fCol, 0.16f));
    c->drawRRect(SkRRect::MakeRectXY(fTo, 2, 2), p);
    if (!fLine) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1.5f);
      p.setColor(fCol);
      c->drawRRect(SkRRect::MakeRectXY(fTo, 2, 2), p);
      p.setStyle(SkPaint::kFill_Style);
    }
  }
  if (fText.empty()) return;
  auto t = x.text.paragraph(fText, x.th.fs2, x.th.ink, 300, true);
  const float w = t->getLongestLine() + 16;
  const float l = std::clamp(fAt.x() + 14, 4.f, std::max(4.f, bounds().width() - w - 4)), y = std::max(4.f, fAt.y() - 30);
  const SkRect r = SkRect::MakeXYWH(l, y, w, 22);
  p.setColor(x.th.panel2);
  c->drawRRect(SkRRect::MakeRectXY(r, 5, 5), p);
  t->paint(c, r.left() + 8, r.centerY() - t->getHeight() / 2);
}

}  // namespace fn::dev
