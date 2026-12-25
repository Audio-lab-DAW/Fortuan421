// Fortuan Native: the logo, drawn live (docs/brand/README.md): the cartouche, a solid pill with a wave cut out of it and an
// end line on its right. The wave doubles its pitch at each third and gets quieter as it rises. With `dots` it is the
// version for inside the software: four dots, two dots and one gold dot under the cartouche.
// One function for every place that shows the logo (the Settings button, the update window, About …), so that they all
// draw the same thing. It keeps Ilja's rule: centred by eye, the pair of dots sits exactly on the middle line and the
// cartouche with its end line a little to the left of it.
#pragma once
#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

namespace fn::ui {

struct LogoLook {
  SkColor pill = 0xfff4f6ff;  // the pill
  SkColor bar = 0xfff4f6ff;   // the end line
  SkColor cut = 0xff17191c;   // the wave: the colour of what the logo stands on
  bool punch = false;         // the wave is cut through instead (clears what is there: draw into a layer of your own)
  SkColor dot = 0xfff4f6ff;   // the four and the two dots
  SkColor one = 0xfff5c84c;   // the single dot
  bool dots = false;          // four, two, one under the cartouche
  float drawn = 1;            // how much of the wave is drawn, from its left end (0 to 1)
  float run = 0;              // the wave runs like sound instead of standing (0 to 1), and how far it has run
  float phase = 0;
  float barOut = 0;           // the end line moved out to the right, in the logo's own units (the pill is 642 wide)
  float room = 0;             // room kept on the right for barOut, so that the logo's size does not change while it moves
  float scale = 1;            // times the size that fits
  float unit = 0;             // above 0: points per logo unit (the pill is 390 tall) instead of the size that fits
  float waveWidth = 34;       // the wave's line; small pictures take a heavier one (48)
  float mid = 474;            // the logo's x that sits on the middle of the box (474 = by eye; 499 = pill and line measured)
};

// the page's colours for a dark surface (pageC), `cut` = that surface
LogoLook logoLook(SkColor surface, bool dots = false);

// draws the logo as large as fits into `box`, around the box's centre
void drawFortuanLogo(SkCanvas* c, const SkRect& box, const LogoLook& look);

}  // namespace fn::ui
