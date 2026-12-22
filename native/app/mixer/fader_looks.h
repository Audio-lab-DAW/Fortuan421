// The Mixer's fader and level-meter designs (the web app's list, in its order; right-click a fader to pick one).
// 7 "Flat bars" is the look the Mixer starts with and is drawn by the strip itself; the others are drawn from this table.
#pragma once
#include "include/core/SkCanvas.h"

namespace fn::ui {

inline constexpr SkColor kTrackInk = 1;  // stands for the track's own colour in the table below

struct FaderLook {
  const char* name;
  // the levels: total width of the pair, one bar's width, lit / gap height of a segment (0 = a plain bar), tint
  // (MeterView::Tint), `side` = to the right of the fader instead of around its groove
  bool side;
  float bars, bar, segOn, segGap;
  int tint;
  // the groove, and the line from the bottom up to the cap in the track's colour
  float groove;
  SkColor grooveInk, grooveEdge;
  float fill, fillAlpha;
  // the cap
  enum Cap { Down, Across, Ring, Dot, Ball } cap;  // shaded top to bottom, side to side, an outline, a dot, a ball
  float capW, capH, capR;
  SkColor c0, c1, c2, line;  // line 0 = none
  bool ridges;
};

inline constexpr int kFaderLooks = 22, kFlatBars = 7;
const FaderLook& faderLook(int n);  // 1..kFaderLooks (anything else = Flat bars)

// the groove and the fill, under the levels; `lane` is the fader's area, `y` the cap's middle
void paintFaderGroove(SkCanvas* c, const FaderLook& l, const SkRect& lane, float y, SkColor track);
void paintFaderCap(SkCanvas* c, const FaderLook& l, const SkRect& cap, SkColor track, bool lit);

}  // namespace fn::ui
