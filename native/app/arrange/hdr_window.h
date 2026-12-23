// Fortuan Native (task RST-A): the Track controls window, as in the web app (#hczEd): a copy of the selected track's header
// on its grid. Drag a part to another square (what is there makes room), out of it into the tray, or in from the tray; pull a
// corner to resize; the red x takes a part off. Normal and Compact (small tracks), ready-made layouts, Per track. Every
// change shows on the tracks at once. Draws only when something changed.
#pragma once
#include <string>
#include <vector>

#include "arrange/hdr_layout.h"
#include "core/ui/view.h"

namespace fn::ui {
class ArrangeScreen;

class HdrWindow : public View {
 public:
  explicit HdrWindow(ArrangeScreen* s);
  enum Act { Close, Per, SameAsAll, Normal, Compact, Copy, PanStyle, VolSize, Custom, Minimal, Standard, Mixing, Everything, Reset };
  void run(Act a);
  bool compact() const { return fCompact; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "Track controls"; }
  float cornerRadius() const override { return 10; }
  // local points (the tests press them)
  SkRect button(Act a) const;           // empty = not there now
  SkRect partRect(int part) const;      // on the track or in the tray
  SkRect square(int x, int y) const;
  SkRect removeRect(int part) const;    // the red x
  SkRect cornerRect(int part) const;    // empty = a part that keeps its size
  SkRect trayRect() const;

 private:
  struct Btn { Act a; SkRect r; std::string label; bool on = false; };
  std::vector<Btn> buttons() const;
  HdrGrid grid() const;
  SkRect box() const;
  float yTabs() const;
  float full() const;
  bool usable() const;                  // Per track needs a selected track
  std::vector<std::pair<int, SkRect>> tray() const;
  int partAt(SkPoint p) const;          // on the track, else in the tray; -1 = none
  HdrLayout::Cell cellAt(SkPoint p) const;
  void apply(const HdrLayout& L);
  void sync();                          // the height follows what is shown
  void drop(SkPoint p);
  ArrangeScreen* fS;
  bool fCompact = false;
  int fHover = -1, fKeys = -1;
  // a drag: a part, a corner or the window
  enum class D { None, Press, Part, Corner, Window } fD = D::None;
  int fPart = -1;
  bool fFromTray = false, fOk = true;
  SkPoint fP0{0, 0}, fP{0, 0}, fGrab{0, 0}, fAt0{0, 0};
  HdrLayout fL0;
};

}  // namespace fn::ui
