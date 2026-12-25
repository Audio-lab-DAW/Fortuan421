// Fortuan Native (task RST-B): the arrangement's grid as the old app drew it (dsA1Bands / dsA1Lines): soft bands over groups
// of bars, one-pixel lines for bars, beats, eighths and sixteenths that fade in with the zoom, a stronger line every 4 bars.
// Settings > Look > Arrangement grid sets it. One drawing for every place that shows the song's grid.
#pragma once
#include <functional>

#include "include/core/SkColor.h"
#include "song/tempo.h"

class SkCanvas;

namespace fn::ui {

struct SongGridLook {
  float bright = 30;        // 0..100 (look.gridBright)
  bool sixteenths = true;   // thin ticks between beats
  bool fourBars = true;     // stronger lines every 4 bars
  bool fine = false;         // 1/32 and 1/64 lines close up (Smart snap goes to them)
};
extern SongGridLook songGridLook;

// how much of a level is in at this line distance (points): 0 under 8, 1 from 16 on
float gridFade(double px);

// b0..b1: the beats to draw (nothing before the song start); x = (beat - x0) * ppb; y0..y1: points; dpr: device pixels per
// point. share: 0..1 of the strength at a beat (the fade after the song end), empty = 1 everywhere
// ink, k: the lines' colour and how much stronger than usual they are
void paintSongGrid(SkCanvas* c, const song::SigMap* sigs, double x0, double ppb, double b0, double b1, float y0, float y1, float dpr,
                   const std::function<float(double)>& share = {}, SkColor ink = 0xffffffff, float k = 1);

}  // namespace fn::ui
