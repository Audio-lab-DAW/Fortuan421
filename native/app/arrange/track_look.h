// Fortuan Native: the tracks' look in the flat themes (Ilja's picks of 26 Dec 2026: TN2 CT1 WR3 NB2 LI3 SP5 SD2 SC3 HC4).
// A track's header is filled with its colour, in one lightness for every hue (Theme::tone). Its number strip and its controls are
// one darker step of the same colour, the row of small signs a smaller step; the writing is white. So that every part of a header
// (drawHdrPart, the buttons, the wells, a layout of one's own, a thin row) follows without knowing of it, a row is painted with
// its own Theme: the theme in use with the greys exchanged for steps of the track's colour.
#pragma once
#include "core/ui/theme.h"
#include "include/core/SkRect.h"

namespace fn::ui {

struct TrackLook {
  static constexpr float kDeep = -0.2025f, kBand = -0.108f;  // strip and controls, the row of small signs: this much darker
  static constexpr float kGap = 1.5f;    // half the dark gap between two tracks: a clip keeps the same from its row's edges
  static constexpr float kCorner = 4;    // the header's two left corners
  static constexpr float kStrip = 18;    // the number strip
};

// The theme for one row. `ground` = Theme::panel, strip and controls = Theme::strip and well, the band = Theme::panel2, writing =
// ink, small signs = lab, something off = dis, a level or an amount = accent. Kept for the colours in use; the reference is good
// until the theme changes. Classic (not flat): the theme itself.
// `picked`: a selected track, a little lighter and with a white number strip (Ilja, 26 Dec 2026: SE7 MV1 LF1 OT0 MK1 LB1 NR1 HV1).
const Theme& trackTheme(const Theme& th, SkColor colour, bool muted, bool picked = false);

}  // namespace fn::ui
