// Fortuan Native: the flat look's corners and grounds for code that draws its own shapes (docs/native-ui/design-language.md).
// Every other theme gets back what the caller names, so a part is written once: its own look and, in the flat theme, the
// language's. Call it while painting, never for a stored value: the theme can change.
#pragma once
#include "core/ui/theme.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

// The corner of a shape that other themes round by `own`: a mark (a thin bar, a dot of a list) 1, a control 2, a box 3.
// Windows ask winCorner(), cards of the window's foot cardCorner(). The window pill and round knobs stay round.
inline float flatCorner(float own) { return own < 2.5f ? markCorner(own) : own < 5.5f ? ctlCorner(own) : cardCorner(own); }
inline SkRRect cornered(const SkRect& r, float own) { const float k = flatCorner(own); return SkRRect::MakeRectXY(r, k, k); }

// one colour where another theme has its own literal
inline SkColor flatOr(SkColor Theme::* token, SkColor own) { const Theme& t = pageTheme(); return t.flat ? t.*token : own; }
// the ground a picture, a scale or a value stands on: the theme's well
inline SkColor wellGround(SkColor own) { return flatOr(&Theme::display, own); }
// a page grey written as a literal: the theme's own step of grey in the flat look (pageC, theme.h)
inline SkColor flatPage(SkColor own) { return flatLook() ? pageC(own) : own; }
// the thin line around a sunk or raised box
inline SkColor boxEdge(SkColor own) { return flatOr(&Theme::line, own); }

}  // namespace fn::ui
