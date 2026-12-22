// Fortuan Native (task W1-C): the small colour pop-up sections, markers and tracks share.
#pragma once
#include <functional>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {

// rows of colour squares at `at`; a click runs `pick` and closes it. `cur` has a ring around it
class SwatchGrid : public View {
 public:
  SwatchGrid(std::vector<SkColor> colors, SkColor cur, std::function<void(SkColor)> pick);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  SkRect cell(int i) const { return SkRect::MakeXYWH((i % kCols) * 26.f + 2, (i / kCols) * 26.f + 2, 22, 22); }

 private:
  static constexpr int kCols = 6;
  std::vector<SkColor> fColors;
  SkColor fCur;
  std::function<void(SkColor)> fPick;
};
const std::vector<SkColor>& trackColors();  // the colours offered for tracks
View* openSwatches(Window& w, SkPoint at, SkColor cur, std::vector<SkColor> colors, std::function<void(SkColor)> pick);

}  // namespace fn::ui
