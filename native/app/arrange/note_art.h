// Fortuan Native: the notes of a clip as one soft-edged mesh, true to their place at every zoom (Ilja, 23 Dec 2026).
#pragma once
#include <functional>

#include "include/core/SkColor.h"
#include "include/core/SkRefCnt.h"
#include "include/core/SkVertices.h"
#include "song/song.h"

class SkCanvas;

namespace fn::ui {
// The notes of a clip, x in its beats, y = top(pitch) .. top(pitch) + noteH.
//   px: device pixels a beat at the zoom it is drawn with. A mesh made for one zoom may be stretched by kNoteStretch.
// Along the time every pixel gets the share of it that notes cover, so equal steps look equal and nothing jumps while zooming or
// scrolling. Notes of one pitch closer than about 4 pixels fade over into one even tone as strong as the notes and gaps under it;
// from 2 pixels down only the tone is left. Rows keep hard edges on whole pixels. Null when there is nothing to draw.
constexpr double kNoteStretch = 1.09;
inline bool noteZoomFits(double made, double px) { return made > 0 && px <= made * kNoteStretch && px * kNoteStretch >= made; }
sk_sp<SkVertices> noteMesh(const song::Clip& c, const std::function<float(int)>& top, float noteH, SkColor ink, double px);
void drawNoteMesh(SkCanvas* c, const sk_sp<SkVertices>& m);
}  // namespace fn::ui
