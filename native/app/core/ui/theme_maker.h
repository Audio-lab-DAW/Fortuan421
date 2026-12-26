// Fortuan Native: the theme maker (docs/native-ui/themes.md). Every colour of a theme is computed from five numbers, the
// theme code that people share:
//   FT-b.c.w.k.a    brightness 0..100 (over 54 a light theme), contrast 0..100, warmth -100 cool .. 100 warm,
//                   colour 0..100 (how vivid the track colours are; 100 = the song's own), accent hue 0..360
//   FT-b.c.w.k.a.x  the same on a special ground (GroundOf): blueprint blue, chalkboard green, an accent without
//                   colour, or strong clips
// Pure functions without files or state, fast enough for every mouse move on a slider.
#pragma once
#include <string>
#include <vector>

#include "core/ui/theme.h"

namespace fn::ui {

enum GroundOf { kGroundPlain = 0, kGroundBlueprint = 1, kGroundChalk = 2, kGroundInk = 3, kGroundVivid = 4 };

struct ThemeCode {
  int b = 22, c = 50, w = 0, k = 100, a = 262;  // the default theme, Dark
  int x = kGroundPlain;
  bool operator==(const ThemeCode& o) const { return b == o.b && c == o.c && w == o.w && k == o.k && a == o.a && x == o.x; }
  bool operator!=(const ThemeCode& o) const { return !(*this == o); }
  bool light() const { return b > 54; }
};
// False and nothing changed for anything that is no theme code. Spaces around it and small letters are fine.
bool parseThemeCode(const std::string& text, ThemeCode& out);
std::string printThemeCode(const ThemeCode& c);

// What is laid over whatever theme is on (Settings > Look > Theme), never part of its code.
struct ThemeFlags {
  bool safe = false;      // mute, solo, record and the levels stay apart for colour-blind eyes
  float accentHue = -1;   // the accent takes this hue (the selected track's); -1 = the theme's own
  bool operator==(const ThemeFlags& o) const { return safe == o.safe && accentHue == o.accentHue; }
};

extern ThemeFlags themeFlags;  // the ones in use; Theme::load reads them, AppFrame::applyLook sets them

// The whole theme. id and name are the code; Theme::load gives a saved theme its own.
Theme makeTheme(const ThemeCode& code, const ThemeFlags& flags = {});

// The built-in saved themes, in the order of the Theme page.
struct SavedTheme { const char* id; const char* name; int group; const char* code; };  // group: 0 main, 1 like other software, 2 more
const std::vector<SavedTheme>& builtInThemes();
const SavedTheme* builtInTheme(const std::string& id);  // also an old id ("flat"); null = none
// The code behind an id or a code; an unknown one is the default theme's.
ThemeCode themeCodeOf(const std::string& idOrCode);

// OKLCH: lightness 0..1, strength, hue in degrees. Strength gives way until the colour fits the screen.
SkColor fromOklch(float L, float C, float h);
void toOklch(SkColor c, float& L, float& C, float& h);
float contrastOf(SkColor a, SkColor b);  // 1..21, as WCAG counts it
// A colour as eyes without red, green or blue cones see it (kind 0, 1, 2). For the tests of the safe colours.
SkColor asColourBlind(SkColor c, int kind);

}  // namespace fn::ui
