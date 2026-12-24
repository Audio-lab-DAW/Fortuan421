// Fortuan Native (task W2-A): an effect dragged by its name: along the chain, or onto another track. This is what shows
// meanwhile: the line where it lands, or the track it lands on, and one line of text at the pointer.
#pragma once
#include <string>

#include "core/ui/view.h"

namespace fn::dev {

class DragMark : public ui::View {
 public:
  static constexpr float kEdge = 4;  // a layer stands this far inside the window
  DragMark() { movable = false; }
  void show(SkPoint at, SkRect target, bool line, SkColor col, const std::string& text);  // window points; empty target = nowhere
  void zone(SkRect r, bool in, const std::string& text);  // a place to let go beside the devices (empty = none); in = the pointer is on it
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "device drag: " + fText; }

 private:
  void dirty();
  SkPoint fAt{0, 0};
  SkRect fTo = SkRect::MakeEmpty();
  bool fLine = false;
  SkColor fCol = 0;
  std::string fText, fZoneText;
  SkRect fZone = SkRect::MakeEmpty();
  bool fIn = false;
};

}  // namespace fn::dev
