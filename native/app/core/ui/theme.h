// Fortuan Native (task NUI stage 4): theme tokens. The colours come from the page's theme files (themes/<id>.tokens.json,
// the same values tmApply writes as --tm-* on the page), embedded in the program; sizes from the page's :root (--fs1..4)
// and LOOK. A file that leaves a colour out takes Orbit night's. Interface size (Settings > General) is `zoom`.
#pragma once
#include <algorithm>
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
  SkColor accent, onAccent, accentFill, sel, unit, rec, over, warn, ok;
  // tooltips
  SkColor tip, tipInk, tipEdge;
  // the page's control faces (button gradient, its border, the pressed/on blue) - literal colours in the page's CSS
  SkColor btnTop = 0xff363741, btnBot = 0xff2a2b33, btnTopHi = 0xff3f404b, btnBotHi = 0xff31323b, btnEdge = 0xff0e0f13,
          btnInk = 0xffdcdee6, onTop = 0xff3b78e0, onBot = 0xff2b5cba, onEdge = 0xff13336e;
  // the looks of other DAWs (studio-*.tokens.json, the web app's THEMES): their arrangement, clips, faders and meters.
  // lk = false: the arrangement uses the page's own drawing.
  bool lk = false;
  SkColor lkPage = 0, lkLane = 0, lkSel = 0, lkSep = 0, lkRuler = 0, lkRulerLine = 0, lkRulerTxt = 0, lkHint = 0, lkPlay = 0, lkGrid = 0, lkMix = 0;
  float lkGridK = 1, lkMixA = 0, lkClipA = 1, lkRadius = 4, lkHead = 0;  // lkHead: how much darker the title bar is (9 = none)
  bool lkDarkInk = false;
  // the flat design language (themes/flat.tokens.json, docs/native-ui/design-language.md): every track colour is shown at one
  // lightness and strength (OKLCH), so no track shouts. 0 = colours as they are. flat = drawing code may take its quiet branch.
  float lkBandL = 0, lkBandC = 0;
  bool flat = false;
  int lkFader = 0;               // the Mixer's fader design that belongs to it (mixer/fader_looks.h)
  std::vector<SkColor> palette;  // colours for new tracks, empty = the usual ones
  SkColor meter[4] = {0xff1d7a45, 0xff2fd06a, 0xfff2c94c, 0xffef4b4b};  // level colours: bottom, 70 %, 90 %, top
  SkColor clipCol(SkColor c) const;  // a track's colour as this look shows it on clips
  SkColor trackCol(SkColor c) const;  // a track's colour as this look shows it everywhere else (header mark, group outline): inside the band, or as it is
  // type sizes (points) and weights: the page's --fs1..--fs4 and --fw4/5/6
  float fs1 = 11, fs2 = 12, fs3 = 13, fs4 = 15;
  float radius = 3;   // buttons (the page's 3px)
  float radiusL = 6;  // menus, panels, dialogs
  float radiusW = 13; // windows: the pill's curve seen from its inset (win_tab.h); the flat look has 4 (key lkCornerW)
  float zoom = 1;     // interface size, 0.75 .. 1.5

  static Theme load(const std::string& id);   // unknown id = Orbit night
  static constexpr const char* kDefault = "flat";  // the theme the app starts in until the user picks one (Ilja, 24 Dec 2026)
  static std::vector<std::string> ids();      // embedded theme files, page order (TM_ORDER)
};

// Settings > Look > Background (the old app's bgL, tintH, tintA). At 35 / 215 / 25 every colour is as the theme has it
struct Shade { float bright = 35, hue = 215, tint = 25; bool plain() const { return bright == 35 && tint == 25 && hue == 215; } };
extern Shade pageShade;
SkColor shaded(SkColor surface, float k = 1);  // a surface colour with it; k = share of the change

SkColor mix(SkColor a, SkColor b, float t);   // t = share of a
SkColor withAlpha(SkColor c, float a);
SkColor shade(SkColor c, float f);            // towards black (f < 0) or white, by |f|
// The colour of a switched-on button, for its face and its lamp. The flat look has one blue: every blue a part names itself
// becomes the theme's accent fill, every other colour stays (violet is no blue: the loop button keeps its own).
SkColor litColor(const Theme& t, SkColor own);
SkColor inkOn(SkColor face);                  // white or black writing on a solid colour, whichever can be read there

// The bars draw in colours taken from the page, which was made for Orbit night. pageC() is that colour in the theme in use:
// greys keep their step between surface and text, the page's blue becomes the accent, alpha stays. Orbit night: unchanged.
// Call it while painting, never for a stored colour. Lamps with their own ink on them (M, S, record) stay as they are.
// what a sunk-in surface is mixed towards: black, on light themes a light grey of the theme
inline SkColor deep(const Theme& t) { return t.light ? mix(t.line, SK_ColorWHITE, 0.35f) : SK_ColorBLACK; }
SkColor pageC(SkColor c);
// OLED care (Settings > Look): bright things that always stand in the same place are drawn at 70 %. 1 = as they are.
inline float staticBright = 1;
inline SkColor calmC(SkColor c) {
  if (staticBright >= 1) return c;
  auto k = [](unsigned v) { return (unsigned)((float)v * staticBright + 0.5f); };
  return SkColorSetARGB(SkColorGetA(c), k(SkColorGetR(c)), k(SkColorGetG(c)), k(SkColorGetB(c)));
}
inline bool calmFlash = false;  // flashing lights are dimmed: the computer's Dim flashing lights is on
void setPageTheme(const Theme& t);  // Window::setTheme calls it
// The theme in use, for code that has no Ctx at hand (a constructor, a layout, a helper that only gets a canvas). Painting
// code takes x.th.
const Theme& pageTheme();
inline float windowCorner() { return pageTheme().radiusW; }  // every window's corner radius in the theme in use
inline bool flatLook() { return pageTheme().flat; }           // the flat design language is on (docs/native-ui/design-language.md)
// What the flat look draws where the other themes run from one colour to another: the one colour in the middle of the two.
SkColor flatRun(SkColor a, SkColor b);
// A floating card of the window's foot (a device, the Macros, the track strip) in the flat look: the theme's panel grey with
// one thin line and the corners of menus and panels. In every other theme what the part names itself.
inline float cardCorner(float own) { const Theme& t = pageTheme(); return t.flat && t.radiusL < own ? t.radiusL : own; }
inline SkColor cardBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.panel : own; }
inline SkColor cardEdge(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.line : own; }
// The flat look's one scale of corners for parts that draw themselves: 1 on a mark, 2 on a control, 3 on a box that holds
// others (cardCorner), a window's own corner. In every other theme the corner the part always had.
inline float markCorner(float own) { const Theme& t = pageTheme(); return t.flat ? std::min(own, t.radius) : own; }
inline float ctlCorner(float own) { const Theme& t = pageTheme(); return t.flat ? std::min(own, t.radius + 1) : own; }
inline float winCorner(float own) { const Theme& t = pageTheme(); return t.flat ? t.radiusW : own; }
// A window that paints its own body in the flat look: the panel grey with one line that also stands out over another panel.
inline SkColor winBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.panel : own; }
inline SkColor winEdge(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.tipEdge : own; }
// The other colours a part of the app names itself and the flat look takes from the theme: a sunk ground (a picture, a list, a
// value's field), a raised face, and the one accent as a line or writing and as a fill (writing on that: onAccent).
inline SkColor wellBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.display : own; }
inline SkColor faceBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.strip : own; }
inline SkColor accentInk(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.accent : own; }
inline SkColor accentBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.accentFill : own; }

}  // namespace fn::ui
