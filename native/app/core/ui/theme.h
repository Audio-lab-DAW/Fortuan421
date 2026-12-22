// Fortuan Native (task NUI stage 4): theme tokens. The colours come from the page's theme files (themes/<id>.tokens.json,
// the same values tmApply writes as --tm-* on the page), embedded in the program; sizes from the page's :root (--fs1..4)
// and LOOK. The default is Orbit night (the page's A1). Interface size (Settings > Look) is `zoom`.
#pragma once
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn::ui {

struct Theme {
  std::string id = "orbit", name = "Orbit night";
  bool light = false;
  // surfaces
  SkColor bg, chrome, panel, panel2, strip, display, glass, line;
  // text
  SkColor ink, lab, mut, dis;
  // accents and states
  SkColor accent, onAccent, accentFill, sel, unit, rec, over, warn, ok, focusIn, focusOut;
  // tooltips
  SkColor tip, tipInk, tipEdge;
  // the page's control faces (button gradient, its border, the pressed/on blue) - literal colours in the page's CSS
  SkColor btnTop = 0xff363741, btnBot = 0xff2a2b33, btnTopHi = 0xff3f404b, btnBotHi = 0xff31323b, btnEdge = 0xff0e0f13,
          btnInk = 0xffdcdee6, onTop = 0xff3b78e0, onBot = 0xff2b5cba, onEdge = 0xff13336e;
  // type sizes (points) and weights: the page's --fs1..--fs4 and --fw4/5/6
  float fs1 = 11, fs2 = 12, fs3 = 13, fs4 = 15;
  float radius = 3;   // buttons (the page's 3px)
  float radiusL = 6;  // menus, panels, dialogs
  float zoom = 1;     // interface size, 0.75 .. 1.5

  static Theme load(const std::string& id);   // unknown id = Orbit night
  static std::vector<std::string> ids();      // embedded theme files, page order (TM_ORDER)
};

SkColor mix(SkColor a, SkColor b, float t);   // t = share of a
SkColor withAlpha(SkColor c, float a);

// The bars draw in colours taken from the page, which was made for Orbit night. pageC() is that colour in the theme in use:
// greys keep their step between surface and text, the page's blue becomes the accent, alpha stays. Orbit night: unchanged.
// Call it while painting, never for a stored colour. Lamps with their own ink on them (M, S, record) stay as they are.
// what a sunk-in surface is mixed towards: black, on light themes a light grey of the theme
inline SkColor deep(const Theme& t) { return t.light ? mix(t.line, SK_ColorWHITE, 0.35f) : SK_ColorBLACK; }
SkColor pageC(SkColor c);
void setPageTheme(const Theme& t);  // Window::setTheme calls it

}  // namespace fn::ui
