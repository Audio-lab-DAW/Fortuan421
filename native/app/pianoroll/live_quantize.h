// Fortuan Native (task WLP5e): the old page's "Live" quantize slider (#prQl) beside Quantize, in the round bar under a
// clip and in the docked bar. It pulls the clip's notes towards the grid from 0 (as played) to 100%, always starting from
// the played timing, with the Quantize window's settings; the amount is kept on the clip (c.lq). Drag it, or the wheel;
// double-click = off. A drag is one undo step.
#pragma once
#include "pianoroll/pic_look.h"

namespace fn::ui {

class PianoRoll;

class LiveQPill : public PicPill {
 public:
  explicit LiveQPill(PianoRoll* r);
  void sync();  // the clip or its amount changed
  int value() const { return fV; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;

 private:
  PianoRoll* fR;
  int fV = 0;
  bool fDrag = false;
  SkRect track() const;
  void setFrom(float x, bool live);
};

}  // namespace fn::ui
