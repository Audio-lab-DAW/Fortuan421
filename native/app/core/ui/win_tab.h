// Fortuan Native (task WCN): a window's title, one design language for every window. Flat since 25 Dec 2026 (Ilja's picks
// WI5, WO3 and WH0; before, these were round pills). Where the window's first row has room, the title is part of that row:
// the name in quiet grey at its left end, the X at its right end, and the gear beside it while the pointer is over the
// window. Otherwise the title is set into the window's upper line: its pieces (name left, buttons right) stand on the
// window's own ground, centred on the line, and interrupt it. Those fade while the pointer is away and come back when it is
// near. The gear, and a right-click on the title, open the window's menu. Dragging the title moves the window, as does
// every empty place in a window and the few points around it (Window::route).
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
  std::function<std::string()> live;                   // a text that follows something (a preset's name): read when it is drawn
  float wide = 0;                                      // the room of such a text; what is longer ends in …
  std::function<bool()> lit;                           // shown as on while this says so
  SkColor lamp = 0;                                    // not 0: while on it is a lit button of the light engine in this colour, the same size on and off
  bool arrow = false;                                  // a text that opens a menu: a small arrow at its right end
  std::function<bool()> square;                        // a square button with only an arrow that opens something under the title:
                                                       // down while this says closed, up while it says open (the Mixer's compare bar)
  // A window too narrow for all its buttons lets go of some, one step after the other (WinTab::fit). What goes stands in the
  // menu of the title's "…" button, so nothing is out of reach. Steps count from 1, 0 = never.
  int goes = 0;                                        // from this step on it is in the "…" menu
  bool folds = false;                                  // ... or not there either: another button stands in for it
  int comes = 0;                                       // the one that stands in: shown from this step on
  int briefAt = 0;                                     // from this step on it is `brief` wide and says `briefLive`
  float brief = 0;
  std::function<std::string()> briefLive;
  std::function<bool()> there;                         // shown only while this says so (call WinTab::refit when it changes)
  std::string say;                                     // its entry in the "…" menu, where that is not its name
  std::function<std::vector<MenuItem>()> also;         // further entries under it there (what a right-click on it opens)
};
void tabIconMeters(SkCanvas* c, SkRect r, SkColor ink);
void tabIconCables(SkCanvas* c, SkRect r, SkColor ink);
void tabIconSpeaker(SkCanvas* c, SkRect r, SkColor ink);
void tabIconPower(SkCanvas* c, SkRect r, SkColor ink);
void tabIconPrev(SkCanvas* c, SkRect r, SkColor ink);
void tabIconNext(SkCanvas* c, SkRect r, SkColor ink);

class WinTab : public View {
 public:
  // 18 points high. kInset: its distance from the window's edge when it is inside; kEnds: from the window's sides when it is
  // set into the line, where it hangs kHang into the window; kSplit: between two of its pieces.
  static constexpr float kH = 18, kInset = 4, kEnds = 8, kHang = 9, kSplit = 10, kBand = kH + 2 * kInset, kMaxName = 260;
  static float corner() { return windowCorner(); }    // every window's corner radius, all four corners: the theme's
  static float lift() { return kH - kHang; }          // how far a title in the line stands above it
  static float firstHold;                              // a new window's title in the line shows for this many seconds
  static bool alwaysOut;                               // titles and gears never hide (tests, pictures)
  WinTab(std::string name, std::function<void()> close, std::function<std::vector<MenuItem>()> own, bool inside);
  bool inside() const { return fInside; }
  void setName(const std::string& n);
  const std::string& name() const { return fName; }
  float nameWidth() const;                       // from its text, also before the first layout
  void leadIn(View* row);                        // inside: the name stands first in this row, no longer beside the X
  View* lead = nullptr;                          // the name there
  float leadWidth() const;                       // its text's width
  std::function<SkColor()> ground;               // the window's own ground, where that is not the theme's panel
  void aboveLine();                              // it stands on the line and hangs nothing into the window (a plug-in fills its window)
  float fullWidth() const;                       // with every button out
  // A title in the line stays inside its window's width: the buttons with a step go first, then the name gets shorter.
  // The gear and the X always stay. The layout calls it; a window that sets its own width may do so at once.
  void fit(float room);
  void refit() { if (fRoom > 0) fit(fRoom); }
  float leastWidth() const;                      // with every step taken
  int step() const { return fStep; }
  int nameGoes = 0;                              // from this step on the name is not shown (0 = it only gets shorter)
  Button* more = nullptr;                        // "…": what had to go, shown only while something did
  std::vector<MenuItem> moreItems() const;
  const View* standIn(const View* tool) const { return tool && tool->hidden() && more && !more->hidden() ? more : tool; }  // where to open what a button opens
  void laidOut() override;
  Button* addTool(TabTool t);                    // the window's own piece, in the order they are added
  Button* addSideTool(TabTool t);                // in the line: a third piece next to the name (a plug-in's on/off and presets)
  Button* addEndTool(TabTool t);                 // in the last piece, between the gear and the X (the Mixer's A, B, compare and Ref)
  std::vector<MenuItem> menu();                  // what the gear shows
  void openMenuAt(SkPoint at);
  void close() { if (auto f = fClose) f(); }     // the close function may free this view
  Button *gear = nullptr, *shut = nullptr;       // describe() "Window menu" and "Close"
  std::function<void(SkPoint at)> onGear;        // a window with its own settings pop-up in place of the menu
  bool stands = false;                           // in room the window keeps above its line (the Mixer)
  void stand();
  bool stays = false;                            // one that never fades: it shows states (the Mixer's A and B)
  void onlyX();                                  // a window that says what it is by itself (Settings): no name, no gear; the X stays,
                                                 // and a right-click on it still opens the window's menu
  void plain();                                  // on something that is not a window (an editor inside a clip): name and X only,
                                                 // no gear, no menu, and it moves nothing
  View* rowRoom = nullptr;                       // the free place at the end of the window's first row
  void setShow(float s);                         // 1 = there, 0 = gone
  float shown01() const { return fShow; }
  float gear01() const { return fGear; }         // inside: how far the gear shows

  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool hitSelf(SkPoint p) const override;
  void cutLine(SkCanvas* c) const;               // for a window that draws its edge over its content (paintOver): the title interrupts it
  void pointerAt(SkPoint win) override;
  bool tick(double now) override;
  void wake(double now) override;
  std::string describe() const override { return fName; }
  WinTab* asWinTab() override { return this; }
  void covers(std::vector<SkRRect>& out) const override;  // its pieces while they show: a playhead stops at them

 private:
  struct Held { Button* b; View* seg; TabTool t; };
  void hold(Button* b, View* seg, TabTool t);
  bool out(const Held& h, int step) const;       // it shows at that step
  float needAt(int step, float name) const;
  int lastStep() const;
  std::vector<Held> fHeld;
  float fRoom = 0, fNameMost = kMaxName, fNameWas = 0;  // the width to keep, the name's most room, its width as last laid out
  int fStep = 0;
  std::string shown(float* width) const;         // the name, shortened when it is very long
  View* layer() const;
  void settings(SkPoint at);
  bool nearPill(SkPoint win) const;
  bool wanted(SkPoint win) const;                // the pointer is where it brings the title, or inside the gear, out
  float up() const { return kH - fHang; }
  SkColor groundOf(const Theme& th) const;
  void want(float s);
  std::string fName;
  std::function<void()> fClose;
  std::function<std::vector<MenuItem>()> fOwn;
  bool fInside, fSeen = false, fPlain = false, fOnlyX = false;
  float fShow = 1, fWant = 1, fGear = 1, fHang = kHang;
  double fLast = 0, fHideAt = -1;
  View *fNameRoom = nullptr, *fTools = nullptr, *fNameSeg = nullptr, *fBtnSeg = nullptr, *fSide = nullptr;
};

// A button in the title's look: only its name in the same writing, and where it opens and closes something a small
// arrow at its right end. The arrow shows the state (down = open, right = closed). While the pointer is over it, it shows
// where a click takes it: closed, it turns up; open, it stays down (the Devices button; Ilja, 23 Dec 2026).
class PillButton : public Button {
 public:
  PillButton(std::string name, std::function<void()> click, bool arrow);
  void setOpen(bool open);
  bool open() const { return fOpen; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas*, const Ctx&) override {}
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return fName; }

 private:
  float wide(const TextKit* text) const;
  std::string fName;
  bool fArrow, fOpen = true, fSized = false;
  float fTurn = 0;  // 0 = as its state says, 1 = turned to what a click does
  double fLast = 0;
};

// Puts the title on a window. addWinTab: inside, for a window whose first row has room: the name becomes the first thing in
// `row`, and the row keeps the X's room free at its right end (null = the window leaves its first kBand points empty
// itself). addFloatPill: set into the window's upper line, the name at the left end and the buttons at the right end; it
// fades while the pointer is away. close = null: closes the layer.
WinTab* addWinTab(View* win, View* row, const std::string& name, std::function<void()> close = {},
                  std::function<std::vector<MenuItem>()> own = {});
WinTab* addFloatPill(View* win, const std::string& name, std::function<void()> close = {},
                     std::function<std::vector<MenuItem>()> own = {});
WinTab* winTabOf(View* win);  // the title of an open window, or null

}  // namespace fn::ui
