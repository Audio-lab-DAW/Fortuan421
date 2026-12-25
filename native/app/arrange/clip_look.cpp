// Fortuan Native: a clip as the arrangement draws one, into any rectangle (see clip_look.h).
#include "arrange/clip_look.h"

#include <algorithm>

#include "arrange/draw_util.h"
#include "arrange/flat_clip.h"
#include "include/core/SkPicture.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

void drawClipLook(SkCanvas* c, const Ctx& x, ArrTimeline* tl, const song::Clip& k, SkColor color, const SkRect& r, double ppb, const char* place) {
  const float corner = markCorner(4);
  const SkRRect box = SkRRect::MakeRectXY(r, corner, corner);
  SkColor name = mix(color, SK_ColorWHITE, 0.38f);
  if (x.th.flat) name = flatClip(c, x.th, r, k, color, false);
  else c->drawRRect(box, fillP(mix(color, 0xff1e2023, 0.46f)));  // colour: a clip's body in the older themes, over a dark row
  c->save();
  c->clipRRect(box, true);
  const bool head = r.height() >= kFlatClipHead;
  if (r.width() > 2 && r.height() > 8 && k.len > 0) {
    const SkRect body = SkRect::MakeLTRB(r.left(), r.top() + (head ? kClipLookHead : 2), r.right(), r.bottom() - 2);
    const double sx = ppb > 0 ? ppb : r.width() / k.len;
    if (k.midi) tl->drawNotes(c, k, color, x.th, false, body.left(), body.top(), sx, body.height(), {}, place);
    else {
      SkMatrix m = SkMatrix::Translate(body.left(), body.top());
      m.preScale((float)sx, body.height());
      c->drawPicture(tl->clipPicture(k, color, x.th), &m, nullptr);
    }
  }
  if (head && r.width() > 29) {
    c->clipRect(SkRect::MakeLTRB(r.left(), r.top(), r.right() - 5, r.bottom()));
    textAt(c, x, k.name, r.left() + 5, r.top() + 11.5f, 11, name, false, true);
  }
  c->restore();
  if (!x.th.flat) {
    SkPaint edge = lineP(withAlpha(mix(color, SK_ColorWHITE, 0.75f), 0.7f), 1);
    edge.setAntiAlias(true);
    c->drawRRect(box, edge);
  }
}

}  // namespace fn::ui
