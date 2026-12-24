// The Mixer's fader and level-meter designs (the web app's list, in its order; right-click a fader to pick one).
// 7 "Column" is the look the Mixer starts with (Ilja, 23 Dec 2026). It, "Twin column" and "Colour bars" are drawn by the
// strip itself (mixer/console.cpp) in the channel's colour; the others are drawn from this table.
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

inline constexpr int kFaderLooks = 24, kColumn = 7, kTwinColumn = 23, kColourBars = 24;
const FaderLook& faderLook(int n);  // 1..kFaderLooks (anything else = Column)
inline bool ownFaderLook(int n) { return n == kColumn || n == kTwinColumn || n == kColourBars || n < 1 || n > kFaderLooks; }
// the three the strip draws itself: the two bars' width and the gap between them, on a channel and on the Master
struct ColumnSize { float bar, gap; };
inline ColumnSize columnSize(int n, bool master) {
  if (n == kTwinColumn) return master ? ColumnSize{9, 5} : ColumnSize{7, 4};
  if (n == kColourBars) return master ? ColumnSize{9, 1} : ColumnSize{6, 1};
  return master ? ColumnSize{13, 1} : ColumnSize{10, 1};
}

// the groove and the fill, under the levels; `lane` is the fader's area, `y` the cap's middle
void paintFaderGroove(SkCanvas* c, const FaderLook& l, const SkRect& lane, float y, SkColor track);
void paintFaderCap(SkCanvas* c, const FaderLook& l, const SkRect& cap, SkColor track, bool lit);

}  // namespace fn::ui
