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

// 25 and up are Ilja's picks of 25 Dec 2026 for the settings: versions of the Column (which itself has the arrow now), and
// Cap, Block, Lamps, Zone column, Number cap and Dots. All of them are flat and drawn by the strip.
enum { kColumn = 7, kTwinColumn = 23, kColourBars = 24, kArrowRight, kTwoArrows, kPointer, kSlim, kBar, kFilled, kFlatCap, kCap, kBlock, kLamps, kZoneColumn, kNumberCap, kDotLamps };
inline constexpr int kFaderLooks = kDotLamps;
// the order they are offered in: these first, then the older designs
inline constexpr int kFirstLooks[] = {kColumn, kCap, kBlock, kLamps, kZoneColumn, kNumberCap, kDotLamps, kArrowRight, kTwoArrows, kPointer, kSlim, kBar, kFilled, kFlatCap};
int faderAt(int place);  // 0..kFaderLooks - 1 -> the design
const FaderLook& faderLook(int n);  // 1..kFaderLooks (anything else = Column)
inline bool ownFaderLook(int n) { return n == kColumn || n == kTwinColumn || n >= kColourBars || n < 1 || n > kFaderLooks; }
// the three the strip draws itself: the two bars' width and the gap between them, on a channel and on the Master
struct ColumnSize {
  float bar, gap;
  float left = 13, right = 13;  // how far the fader's sign reaches from the middle of the bars, for the room beside them
  float on = 0, off = 0;        // the level in steps: lit and dark height, 0 = a plain bar
  float shift = 0;              // the bars stand this far right of the channel's middle
};
inline ColumnSize columnSize(int n, bool master) {
  switch (n) {
    case kSlim: return {6, 1, 17, 13};
    case kCap: return {6, 1, 40, 13, 0, 0, 8};
    case kBlock: return {19, 0, 20, 20};
    case kLamps: return {10, 2, 26, 15, 4, 2};
    case kZoneColumn: return {5, 0, 21, 21};
    case kDotLamps: return {6, 8, 17, 17, 5, 3};
    case kNumberCap: return {11, 2, 21, 21};
    case kFlatCap: return {11, 2, 19, 19};
    case kBar: return {11, 2, 17, 17};
    case kPointer: return {11, 2, 30, 13};
    case kArrowRight: return {11, 2, 13, 24};
    case kTwoArrows: return {11, 2, 24, 24};
    case kFilled: return {11, 2, 24, 13};
    default: break;
  }
  if (n == kTwinColumn) return master ? ColumnSize{9, 5} : ColumnSize{7, 4};
  if (n == kColourBars) return master ? ColumnSize{9, 1} : ColumnSize{6, 1};
  return {11, 2, 24, 13};
}

// the groove and the fill, under the levels; `lane` is the fader's area, `y` the cap's middle
void paintFaderGroove(SkCanvas* c, const FaderLook& l, const SkRect& lane, float y, SkColor track);
// The three things a design of the strip's own draws: what stands behind the bars (`well` = a dark lane), its marks, and
// the sign at the height y where the fader stands. mid = the middle of the bars; h = the lane's top and bottom; num = the
// number a Number cap shows. The strip and the settings draw them with these, so a design looks the same in both.
struct ColumnInks { SkColor well, mark, bright, sign, cap, edge, track, ground; };
void paintColumnGround(SkCanvas* c, int n, bool master, float mid, float top, float bottom, float y, const ColumnInks& k);
void paintColumnSign(SkCanvas* c, int n, float mid, float y, const ColumnInks& k);
void paintFaderCap(SkCanvas* c, const FaderLook& l, const SkRect& cap, SkColor track, bool lit);

}  // namespace fn::ui
