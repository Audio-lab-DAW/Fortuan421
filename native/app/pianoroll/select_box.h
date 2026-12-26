// Fortuan Native: the box around selected notes (stage 2 of the new note editor, Ilja's pick S1 of 23 Dec 2026). The box
// and its handles are drawn and dragged by the canvas (PrCanvas, select_box.cpp). This is the small bar over it: Quantize
// with its arrow, Strength, then Mirror, Reverse, Legato, Twice as long, Half as long and More (Pick notes). In a clip the
// bar has only what comes after Strength: Quantize stands in the clip's own bar right under the notes.
#pragma once
#include "pianoroll/note_bars.h"

namespace fn::ui {

// Lies over the canvas, as big as it, and lets the pointer through beside the bar. The bar is laid out once per host; it
// follows the box through scrollOff, which paint() sets, so a scroll or a drag never lays anything out.
class SelectBar : public View {
 public:
  explicit SelectBar(PianoRoll* r);
  static constexpr float kH = 30;
  void refresh();        // what Quantize and Strength show; a new host
  bool shown() const { return !place().isEmpty(); }
  SkRect barRect() const;  // window points, empty while it is away
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;  // the notes scroll under it
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>& out) const override;

  NoteKey *quant, *adv, *mirror, *reverse, *legato, *longer, *shorter, *dots;
  Slider* strength;

 private:
  void lay();
  const PrCanvas* over() const;  // the canvas whose box it stands over
  SkRect place() const;  // where the bar stands, this layer's points
  PianoRoll* fR;
  View* fBar;
  float fW = 0;
  int fHost = -1;
};

}  // namespace fn::ui
