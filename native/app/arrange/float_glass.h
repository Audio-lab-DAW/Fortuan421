// Fortuan Native (Ilja, 22 Dec 2026): the devices panel and the transport bar float over the foot of the arrangement, which
// goes on behind them as in the old web app. FloatHolder is the column at the window's foot that holds them: from the top,
// as long as its parts float, it paints frosted glass behind each panel and lets everything beside the panels through (to
// the eye and to the pointer). From the first part that does not float (the Map) on it is solid.
// In the flat look no pane is see-through: no picture is taken at all, and a pane costs one filled rectangle and one line.
// Cost: the glass is a kept picture, a quarter of the size. What moves in the arrangement under a panel paints nothing
// (Window::floating); the panels take a new picture in every frame of a scroll (at most 60 a second), 20 times a second for small changes such as
// meters, and never while nothing changes. The lightest look (Settings > Performance) has plain panels.
#pragma once
#include <functional>
#include <vector>

#include "core/ui/view.h"
#include "include/core/SkSurface.h"

namespace fn::ui {

// a small, soft copy of a picture `px` pixels large (k of them to a point): one pixel for `down` points, blurred by `blur`
struct SoftPicture {
  sk_sp<SkImage> take(SkCanvas* c, sk_sp<SkImage> now0, SkISize px, float k, float down, float blur);
  sk_sp<SkSurface> fSmall, fSoft;
  std::vector<sk_sp<SkSurface>> fHalf;  // the steps of shrinking by halves, kept between pictures
};
// a pane of the transport bar's glass, clearer (its grain throws the light a quarter as far), over such a picture, which shows the place picAt; no picture = plain `color`
void drawFrost(SkCanvas* c, const sk_sp<SkImage>& pic, const SkRect& picAt, const SkRect& r, float radius, SkColor color, float tint, float rim, float vivid = 1);  // vivid: the saturation of what shows through
void drawPaneShade(SkCanvas* c, const SkRect& r, bool light);  // the shadow around a floating pane; reaches 32 points

class FloatHolder : public View {
 public:
  // in the part's own points; tint 1 = not see-through; color 0 = the part paints it itself; frost = real frosted glass (the
  // transport bar, see float_glass.cpp)
  // rim = the white hairline on a frosted pane's upper edge (Ilja, 23 Dec 2026: the bar has none; a soft shadow shows it)
  // line = a thin outline in this colour (0 = none)
  // The flat look (a theme with `flat`, docs/native-ui/design-language.md; Ilja, 24 Dec 2026: panels float, drawn flat, glass
  // on windows only) makes every pane solid by itself: the theme's panel grey with one thin line, no frost, no rim and no
  // soft shadow, corners from the theme. A part names its panes as before.
  struct Panel { SkRect r; float radius; SkColor color; float tint; bool frost = false; bool shade = false; float rim = 0; SkColor line = 0; };  // color 0 also: the part is glass (ui::glassPart) and brings its own  // shade = a soft shadow around it
  using Panels = std::function<void(std::vector<Panel>& panels, std::vector<SkRect>& extras)>;  // extras: small things beside the panels
  FloatHolder() { coversMeters = true; }  // the levels behind the panels are drawn before them, and are in the glass
  void floats(View* part, Panels f);
  void keeps(View* v) { fKeeps = v; }  // stands on the glass and is kept as a finished picture while only the glass changes
  float clear() const;      // how far from the top the parts float, in own points
  // after a layout: `main` goes on under the floating parts (null = nothing does); returns how far, in window points
  float place(View* main);
  static void moved(const View* in);  // something in a floating part moved without a layout (the devices were scrolled)
  static bool behind(const View* part);  // the holder paints the panel of this part
  void paint(SkCanvas* c, const Ctx& x) override;
  void wake(double now) override;
  bool hitSelf(SkPoint p) const override { return p.y() >= clear(); }
  void covers(std::vector<SkRRect>& out) const override;
  const FloatHolder* asFloatHolder() const override { return this; }
  int pictures = 0;  // glass pictures taken (tests)
  static bool frostOn;  // false = every panel is the plain soft glass (tests compare the cost)

 private:
  bool floating(const View* v) const;
  SkIRect reads(const SkMatrix& m) const;  // what of the screen the glass reads, device pixels
  void take(SkCanvas* c, sk_sp<SkImage> behind, const SkIRect& px, const SkMatrix& m);
  std::vector<SkIRect> seen(const Panel& p, const SkMatrix& m) const;
  SkRect shades() const;  // the panels with a shadow, and their shadows
  std::vector<SkRect> collect();  // the panels as they stand; returns what of the window they hide or blur
  SkRect all() const;
  struct Part { const View* v; Panels f; };
  std::vector<Part> fParts;
  View* fKeeps = nullptr;
  std::vector<Panel> fPanels;  // in own points, of the last layout
  std::vector<SkRect> fExtras;
  SoftPicture fSoft;
  sk_sp<SkImage> fPic;
  SkRect fPicAt = SkRect::MakeEmpty();
  bool fStale = true;
  double fTaken = -1;
};

}  // namespace fn::ui
