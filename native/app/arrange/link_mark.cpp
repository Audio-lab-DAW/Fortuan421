// Fortuan Native (task W1-C): the small chain on a linked clip, as in the web app.
#include "arrange/draw_util.h"

namespace fn::ui {

void linkMark(SkCanvas* c, float x, float y, float right) {
  if (x + 13 > right) return;
  c->drawRoundRect(SkRect::MakeXYWH(x, y, 13, 10), 3, 3, fillP(0x9e08090c));
  c->save();
  c->translate(x + 6.5f, y + 5);
  c->rotate(-45);
  SkPaint p = lineP(0xebffffff, 1.2f);
  p.setAntiAlias(true);
  for (float lx : {-4.6f, -0.4f}) c->drawRoundRect(SkRect::MakeXYWH(lx, -1.6f, 5, 3.2f), 1.6f, 1.6f, p);
  c->restore();
}

}  // namespace fn::ui
