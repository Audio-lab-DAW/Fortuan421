// Fortuan Native: the colours, corners and type sizes of a theme. A theme is one look (the flat design language) in the
// colours that the theme maker computes from five numbers (core/ui/theme_maker.h, docs/native-ui/themes.md). Interface size
// (Settings > General) is `zoom`.
#pragma once
#include <memory>
#include <algorithm>
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn::ui {

struct Theme {
  std::string id = "classic", name = "Classic";
  bool light = false;
  // surfaces
  SkColor bg, chrome, panel, panel2, strip, display, glass, line;
  SkColor well = 0xff0b0c10;  // something sunk in: a value's field, a list. In a dark theme the same as `display`, the ground of a small screen
  // text
  SkColor ink, lab, mut, dis;
  // accents and states
  SkColor accent, onAccent, accentFill, sel, unit, rec, over, warn, ok;
  // tooltips
  SkColor tip, tipInk, tipEdge;
  // the page's control faces (button gradient, its border, the pressed/on blue) - literal colours in the page's CSS
  SkColor btnTop = 0xff363741, btnBot = 0xff2a2b33, btnTopHi = 0xff3f404b, btnBotHi = 0xff31323b, btnEdge = 0xff0e0f13,
          btnInk = 0xffdcdee6, onTop = 0xff3b78e0, onBot = 0xff2b5cba, onEdge = 0xff13336e;
  // the arrangement's colours and clips. lk = false (only Classic): the arrangement uses the page's own drawing.
  bool lk = false;
  SkColor lkPage = 0, lkLane = 0, lkSel = 0, lkSep = 0, lkRuler = 0, lkRulerLine = 0, lkRulerTxt = 0, lkHint = 0, lkPlay = 0, lkGrid = 0, lkMix = 0;
  float lkGridK = 1, lkMixA = 0, lkClipA = 1, lkRadius = 4, lkHead = 0;  // lkHead: how much darker the title bar is (9 = none)
  bool lkDarkInk = false;
  // the Colour slider below 100: every track colour is shown at one lightness and strength (OKLCH), so no track shouts.
  // 0 = colours as they are. lkBandMix = how far they have moved there.
  float lkBandL = 0, lkBandC = 0, lkBandMix = 1;
  // The one lightness and strength (OKLCH) every track colour has where the track itself is drawn: its header, its clips and
  // lanes, its notes (Ilja, 26 Dec 2026: tracks in full colour). Same step for every hue, so white writing reads on all of
  // them. 0 = the colour as it is (Classic). The Colour slider lowers the strength.
  float toneL = 0, toneC = 0;
  bool onTrack = false;          // this theme is one row of the track list, dressed in its track's colour (arrange/track_look.h)
  SkColor plate = 0, plateInk = 0;  // onTrack: the number strip and the number on it (white while the track is selected)
  bool flat = false;             // the flat design language: true in every theme but Classic
  bool safe = false;             // Settings > Look > Theme: colours that stay apart for colour-blind eyes (litColor too)
  std::vector<SkColor> palette;  // colours for new tracks, empty = the usual ones
  SkColor meter[4] = {0xff1d7a45, 0xff2fd06a, 0xfff2c94c, 0xffef4b4b};  // level colours: bottom, 70 %, 90 %, top
  SkColor clipCol(SkColor c) const;  // a track's colour as this look shows it on its header, clips and notes: the tone
  SkColor tone(SkColor c, float lighter = 0, float strength = 1) const;  // a step of it: lightness added, strength times
  SkColor trackCol(SkColor c) const;  // a track's colour as this look shows it everywhere else (the Mixer, a device's strip): inside the band, or as it is
  // type sizes (points) and weights: the page's --fs1..--fs4 and --fw4/5/6
  float fs1 = 11, fs2 = 12, fs3 = 13, fs4 = 15;
  float radius = 3;   // buttons (the page's 3px)
  float radiusL = 6;  // menus, panels, dialogs
  float radiusW = 13; // windows: the pill's curve seen from its inset (win_tab.h); the flat look has 4
  float zoom = 1;     // interface size, 0.75 .. 1.5
  // A light theme's dark twin (same accent, same track colours): what a small screen is painted with (View::screen), so a device
  // picture, a read-out or a scope is the same dark screen in every theme and its light writing can be read. Null in a dark theme.
  std::shared_ptr<Theme> screen;

  // A built-in saved theme by its id, or any theme by its code ("FT-22.50.0.100.262"), with the flags in use (themeFlags).
  // Unknown = the default. "classic" is Orbit night as it was drawn before the flat look: in no list, for the checks of the
  // parts that still have two ways of drawing.
  static Theme load(const std::string& id);
  static constexpr const char* kDefault = "dark";  // the theme the app starts in until the user picks one
  static std::vector<std::string> ids();      // the built-in saved themes, in the order of the Theme page
};

inline SkColor shaded(SkColor c, float = 1) { return c; }  // was Settings > Look > Background: Brightness and Warmth of the theme do that now. Goes when nobody calls it

SkColor mix(SkColor a, SkColor b, float t);   // t = share of a
SkColor withAlpha(SkColor c, float a);
SkColor shade(SkColor c, float f);            // towards black (f < 0) or white, by |f|
// The colour of a switched-on button, for its face and its lamp. The flat look has one blue: every blue a part names itself
// becomes the theme's accent fill, every other colour stays (violet is no blue: the loop button keeps its own). With colours
// for colour-blind eyes Mute is a light yellow, Solo (kSoloBlue) a clear blue whatever the accent, and Record a magenta.
inline constexpr SkColor kSoloBlue = 0xff3b78e0;
SkColor litColor(const Theme& t, SkColor own);
SkColor inkOn(SkColor face);                  // white or black writing on a solid colour, whichever can be read there

// The bars draw in colours taken from the page, which was made for Orbit night. pageC() is that colour in the theme in use:
// greys keep their step between surface and text, the page's blue becomes the accent, alpha stays. Orbit night: unchanged.
// Call it while painting, never for a stored colour. Lamps with their own ink on them (M, S, record) stay as they are.
// what a sunk-in surface is mixed towards: black, on light themes a light grey of the theme
inline SkColor deep(const Theme& t) {
  return t.light ? mix(t.line, SK_ColorWHITE, 0.35f) : SK_ColorBLACK;
}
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
// While it lives, pageC(), pageTheme() and what reads them answer for the theme's dark screens (Theme::screen).
class ScreenColours {
 public:
  ScreenColours();
  ~ScreenColours();
  ScreenColours(const ScreenColours&) = delete;
  ScreenColours& operator=(const ScreenColours&) = delete;
};
inline float windowCorner() { return pageTheme().radiusW; }  // every window's corner radius in the theme in use
inline bool flatLook() { return pageTheme().flat; }           // the flat design language is on (docs/native-ui/design-language.md)
// What the flat look draws where the other themes run from one colour to another: the one colour in the middle of the two.
SkColor flatRun(SkColor a, SkColor b);
// The lit colours of Mute, Solo and Record: the part's own, or the ones that stay apart for colour-blind eyes.
// A floating card of the window's foot (a device, the Macros, the track strip) in the flat look: the theme's panel grey with
// one thin line and the corners of menus and panels. In every other theme what the part names itself.
extern bool glassCard;  // true while a part of the main view that is glass is painted (the devices, the transport bar): its cards leave out their ground
inline float cardCorner(float own) { const Theme& t = pageTheme(); return t.flat && t.radiusL < own ? t.radiusL : own; }
inline SkColor cardBody(SkColor own) { const Theme& t = pageTheme(); return glassCard ? SK_ColorTRANSPARENT : t.flat ? t.panel : own; }
inline SkColor cardEdge(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.line : own; }
// The flat look's one scale of corners for parts that draw themselves: 1 on a mark, 2 on a control, 3 on a box that holds
// others (cardCorner), a window's own corner. In every other theme the corner the part always had.
inline float markCorner(float own) { const Theme& t = pageTheme(); return t.flat ? std::min(own, t.radius) : own; }
inline float ctlCorner(float own) { const Theme& t = pageTheme(); return t.flat ? std::min(own, t.radius + 1) : own; }
inline float winCorner(float own) { const Theme& t = pageTheme(); return t.flat ? t.radiusW : own; }
// A window that paints its own body in the flat look: the panel grey with one line that also stands out over another panel.
extern bool glassBody;  // true while a window paints itself that stands on glass (glass_windows.h): its body is there already
inline SkColor winBody(SkColor own) { const Theme& t = pageTheme(); return glassBody ? SK_ColorTRANSPARENT : t.flat ? t.panel : own; }
inline SkColor winEdge(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.tipEdge : own; }
// The other colours a part of the app names itself and the flat look takes from the theme: a sunk ground (a picture, a list, a
// value's field), a raised face, and the one accent as a line or writing and as a fill (writing on that: onAccent).
inline SkColor wellBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.well : own; }
inline SkColor faceBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.strip : own; }
inline SkColor accentInk(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.accent : own; }
inline SkColor accentBody(SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.accentFill : own; }

}  // namespace fn::ui
