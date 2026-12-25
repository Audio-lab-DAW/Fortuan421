// Fortuan Native: a clip as the arrangement draws one, into any rectangle: a clip in the Stash, a clip in the hand.
#pragma once
#include "arrange/arrange.h"

namespace fn::ui {

inline constexpr float kClipLookHead = 16;  // the name strip, on a clip that is tall enough for one (kFlatClipHead)

// ppb = points a beat; 0 = the whole clip fitted into r. Notes and waves come from the timeline, which keeps their pictures;
// `place` names the kept notes ("|stash"), as two places draw the same clip at different sizes
void drawClipLook(SkCanvas* c, const Ctx& x, ArrTimeline* tl, const song::Clip& k, SkColor color, const SkRect& r, double ppb, const char* place);

}  // namespace fn::ui
