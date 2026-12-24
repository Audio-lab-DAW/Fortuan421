#include "arrange/swatches.h"

#include "arrange/draw_util.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

SwatchGrid::SwatchGrid(std::vector<SkColor> colors, SkColor cur, std::function<void(SkColor)> pick)
    : fColors(std::move(colors)), fCur(cur), fPick(std::move(pick)) {
  width(kCols * 26.f);
  height(((fColors.size() + kCols - 1) / kCols) * 26.f);
}

void SwatchGrid::paint(SkCanvas* c, const Ctx& x) {
  for (size_t i = 0; i < fColors.size(); ++i) {
    const SkRect r = cell((int)i);
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(4), ctlCorner(4)), fillP(fColors[i]));
    if ((fColors[i] & 0xffffff) != (fCur & 0xffffff)) continue;
    SkPaint ring = lineP(x.th.ink, 2);
    ring.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(1, 1), ctlCorner(3.5f), ctlCorner(3.5f)), ring);
  }
}

bool SwatchGrid::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  for (size_t i = 0; i < fColors.size(); ++i) {
    if (!cell((int)i).contains(p.x(), p.y())) continue;
    const SkColor col = fColors[i];
    auto pick = fPick;
    window()->closeLayer(parent());  // the box around this grid: nothing of this view is used after it
    pick(col);
    return true;
  }
  return true;
}

View* openSwatches(Window& w, SkPoint at, SkColor cur, std::vector<SkColor> colors, std::function<void(SkColor)> pick) {
  auto box = std::make_unique<Box>(Box::Panel, 6, true);
  box->padding(8);
  box->add<SwatchGrid>(std::move(colors), cur, std::move(pick));
  return w.openLayer(std::move(box), at);
}

}  // namespace fn::ui
