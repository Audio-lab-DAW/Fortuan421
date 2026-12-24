// Fortuan Native (task WCN): the window pill, one design language for every window (Ilja, 22 Dec 2026). A small pill holds
// the window's name, the gear and the X; a window's own buttons are a pill of their own. Where the window's first row has
// room, the pill sits inside the upper right corner, which has the pill's curve. Otherwise it floats above the upper edge
// as two pills (name left, buttons right) that slide behind the window while the pointer is away and come out when it is
// near. The gear, and a right-click on a pill, open the window's menu. Dragging a pill moves the window, as does every
// empty place in a window and the few points around it (Window::route).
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
  std::function<bool()> square;                        // a square button with only an arrow that opens something under the pill:
                                                       // down while this says closed, up while it says open (the Mixer's compare bar)
  // A window too narrow for all its buttons lets go of some, one step after the other (WinTab::fit). What goes stands in the
  // menu of the pill's "…" button, so nothing is out of reach. Steps count from 1, 0 = never.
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
  // One pill 18 points high. kInset: its distance from the window's edge when it is inside; kGap: how far a floating one
  // stands above the edge; kSplit: between two pills. A window's corners are the pill's curve seen from inside the inset.
  static constexpr float kH = 18, kInset = 4, kGap = 3, kSplit = 4, kBand = kH + 2 * kInset, kMaxName = 260;
  static float corner() { return windowCorner(); }    // every window's corner radius, all four corners: the theme's
  static float lift() { return kH + kGap; }           // how far a floating pill stands above the edge
  static float firstHold;                              // a new window's floating pill stays out this many seconds
  static bool alwaysOut;                               // the floating pills never hide (tests, pictures)
  WinTab(std::string name, std::function<void()> close, std::function<std::vector<MenuItem>()> own, bool inside);
  bool inside() const { return fInside; }
  void setName(const std::string& n);
  const std::string& name() const { return fName; }
  float nameWidth() const;                       // from its text, also before the first layout
  float fullWidth() const;                       // with every button out
  // Floating pills stay inside the room above their window: the buttons with a step go first, then the name gets shorter.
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
  Button* addTool(TabTool t);                    // the window's own pill, in the order they are added
  Button* addSideTool(TabTool t);                // floating pills: a third pill next to the name (a plug-in's on/off and presets)
  Button* addEndTool(TabTool t);                 // in the last pill, between the gear and the X (the Mixer's A, B, compare and Ref)
  std::vector<MenuItem> menu();                  // what the gear shows
  void openMenuAt(SkPoint at);
  void close() { if (auto f = fClose) f(); }     // the close function may free this view
  Button *gear = nullptr, *shut = nullptr;       // describe() "Window menu" and "Close"
  std::function<void(SkPoint at)> onGear;        // a window with its own settings pop-up in place of the menu
  bool stands = false;                           // floating in room the window keeps above itself (the Mixer)
  void stand();
  bool stays = false;                            // a floating pill that never goes behind its window: it shows states (the Mixer's A and B)
  void onlyX();                                  // a window that says what it is by itself (Settings): no name, no gear; the X stays,
                                                 // and a right-click on it still opens the window's menu
  void plain();                                  // on something that is not a window (an editor inside a clip): name and X only,
                                                 // no gear, no menu, and it moves nothing
  View* rowRoom = nullptr;                       // the free place at the end of the window's first row
  void setShow(float s);                         // 1 = out, 0 = behind the window
  float shown01() const { return fShow; }

  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool hitSelf(SkPoint p) const override;
  void pointerAt(SkPoint win) override;
  bool tick(double now) override;
  void wake(double now) override;
  std::string describe() const override { return fName; }
  WinTab* asWinTab() override { return this; }
  void covers(std::vector<SkRRect>& out) const override;  // its pills as far as they are out: a playhead stops at them

 private:
  struct Held { Button* b; View* seg; TabTool t; };
  void hold(Button* b, View* seg, TabTool t);
  bool out(const Held& h, int step) const;       // it stands on the pill at that step
  float needAt(int step, float name) const;
  int lastStep() const;
  std::vector<Held> fHeld;
  float fRoom = 0, fNameMost = kMaxName, fNameWas = 0;  // the width to keep, the name's most room, its width as last laid out
  int fStep = 0;
  std::string shown(float* width) const;         // the name, shortened when it is very long
  View* layer() const;
  void settings(SkPoint at);
  bool nearPill(SkPoint win) const;
  void want(float s);
  std::string fName;
  std::function<void()> fClose;
  std::function<std::vector<MenuItem>()> fOwn;
  bool fInside, fSeen = false, fPlain = false, fOnlyX = false;
  float fShow = 1, fWant = 1;
  double fLast = 0, fHideAt = -1;
  View *fNameRoom = nullptr, *fTools = nullptr, *fNameSeg = nullptr, *fBtnSeg = nullptr, *fSide = nullptr;
};

// The pill's look for other things than a window's name: a face with a rim, round at both ends.
void drawPillFace(SkCanvas* c, const Theme& th, const SkRect& r);

// A button in the pill's look: its name in the pill's writing, and where it opens and closes something a small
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

static_assert(WinTab::kH / 2 + WinTab::kInset == kWindowCorner, "a window's corner follows the pill where the theme names no other");

// Puts the pill on a window. addWinTab: inside, in the upper right corner, for a window whose first row has room there:
// `row` keeps the pill's room free at its right end (null = the window leaves that corner empty itself). addFloatPill:
// floating above the window's upper edge, the name at the left end and the buttons at the right end; it goes behind the
// window while the pointer is away. close = null: closes the layer.
WinTab* addWinTab(View* win, View* row, const std::string& name, std::function<void()> close = {},
                  std::function<std::vector<MenuItem>()> own = {});
WinTab* addFloatPill(View* win, const std::string& name, std::function<void()> close = {},
                     std::function<std::vector<MenuItem>()> own = {});
WinTab* winTabOf(View* win);  // the pill of an open window, or null

}  // namespace fn::ui
