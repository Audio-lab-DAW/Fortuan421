// Fortuan Native (task WCN): the window tab. One tab at the top right of every window (Ilja, 14 Dec 2026): the window's
// name, the gear and the X, and between them the window's own buttons where it has some (the Mixer). The gear, and a
// right-click anywhere on the tab, open the window's menu: its own entries first, then what every window has. Dragging
// the tab moves the window (Window::pointer does that for every place that uses no press). The tab takes the place of a
// title row's name and close button. Its look is chosen in one place, WinTab::look.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {

// a window's own button in its tab
struct TabTool {
  std::string name;                                    // describe(); its text when it has no picture
  void (*icon)(SkCanvas*, SkRect, SkColor) = nullptr;  // drawn into a square
  std::function<void()> run;
  std::string tip;
};
void tabIconMeters(SkCanvas* c, SkRect r, SkColor ink);
void tabIconCables(SkCanvas* c, SkRect r, SkColor ink);
void tabIconSpeaker(SkCanvas* c, SkRect r, SkColor ink);

class WinTab : public View {
 public:
  // Wells = the tab of December 2026. The others are the smaller ones to pick from (Ilja, 22 Dec 2026).
  enum Look { Wells, Slim, SmallWells, Strip, Capsule, PillFloat, PillTab, PillCentre, PillTwin };
  static Look look;
  struct Metrics { float h, box, glyph, pad, gap, font, track, inset; };
  static const Metrics& m();
  static bool outside() { return look >= PillFloat; }   // above the window's upper edge: it slides behind the window
  static float corner();                               // every window's corner radius: the pill fits its curve
  static float lift();                                 // how far an outside pill stands above the edge
  static float height() { return outside() ? 0 : m().h + m().inset; }  // the room a window keeps for it
  void setShow(float s);                               // 1 = out, 0 = behind the window
  float shown01() const { return fShow; }
  void stand();                                        // on top of the window, in room the window keeps (the Mixer)
  bool hitSelf(SkPoint p) const override;
  static constexpr float kH = 30, kMaxName = 260;      // kH: the tallest look
  WinTab(std::string name, std::function<void()> close, std::function<std::vector<MenuItem>()> own);
  void setName(const std::string& n);
  const std::string& name() const { return fName; }
  float nameWidth() const;                       // from its text, also before the first layout
  float fullWidth() const;
  Button* addTool(TabTool t);                    // left of the gear, in the order they are added
  std::vector<MenuItem> menu();                  // what the gear shows
  void openMenuAt(SkPoint at);
  void close() { if (auto f = fClose) f(); }     // the close function may free this view
  Button *gear = nullptr, *shut = nullptr;       // describe() "Window menu" and "Close"
  std::function<void(SkPoint at)> onGear;        // a window with its own settings pop-up in place of the menu
  bool stands = false;                           // on top of the window instead of in its corner (the Mixer)
  View* rowRoom = nullptr;                       // the free place at the end of the window's first row

  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return fName; }
  WinTab* asWinTab() override { return this; }

 private:
  std::string shown(float* width) const;         // the name in capitals, shortened when it is very long
  View* layer() const;
  void settings(SkPoint at);
  std::string fName;
  void place();
  float fShow = 1;
  View *fNameRoom = nullptr, *fTools = nullptr, *fGap = nullptr;
  std::function<void()> fClose;
  std::function<std::vector<MenuItem>()> fOwn;
};

// Puts the tab on a window. `row` = its first row: it keeps the tab's room free at its right end (null = the window leaves
// that corner empty itself). close = null: closes the layer.
WinTab* addWinTab(View* win, View* row, const std::string& name, std::function<void()> close = {},
                  std::function<std::vector<MenuItem>()> own = {});
View* addTitleRow(View* win, const std::string& name, std::function<void()> close = {},  // a first row with only the tab
                  std::function<std::vector<MenuItem>()> own = {});
WinTab* winTabOf(View* win);  // the tab of an open window, or null

}  // namespace fn::ui
