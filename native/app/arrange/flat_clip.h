// Fortuan Native: a clip of the flat look (docs/native-ui/design-language.md) outside the arrangement: a slot of the Clips
// view, a docked loop, a parked clip, a clip of the Live page's dock. Body, name strip and edge are the arrangement's own.
#pragma once
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

inline constexpr float kFlatClipHead = 28;  // from this height on a clip shows its name strip

inline SkRRect flatClipBox(const Theme& th, const SkRect& r) { return SkRRect::MakeRectXY(r, th.lkRadius, th.lkRadius); }

// Body and name strip; what it returns is the ink of the name. `playing` = the whole clip in its full colour
inline SkColor flatClip(SkCanvas* c, const Theme& th, const SkRect& r, const song::Clip& k, SkColor color, bool muted, bool playing = false) {
  static song::Track t;  // clipFace reads the colour and the mute switch of the clip's track; the UI thread only
  t.color = color;
  t.mute = muted;
  const SkColor full = muted || k.mute ? mix(th.lkLane, 0xff808080, 0.75f) : th.clipCol(color);
  SkColor ink;
  c->save();
  c->clipRRect(flatClipBox(th, r), true);
  if (playing) {
    c->drawRect(r, fillP(full));
    ink = inkOn(full);
  } else if (r.height() >= kFlatClipHead) {
    ink = ArrTimeline::clipFace(c, th, r, t, k, false);
  } else {
    c->drawRect(r, fillP(mix(full, th.lkLane, th.lkClipA)));
    ink = th.ink;
  }
  c->restore();
  SkPaint edge = lineP(shade(full, playing ? 0.35f : 0.15f));
  edge.setAntiAlias(true);
  c->drawRRect(flatClipBox(th, r.makeInset(0.5f, 0.5f)), edge);
  return ink;
}

}  // namespace fn::ui
