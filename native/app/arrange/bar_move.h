// Fortuan Native: moving everything on the transport bar and the top row by hand (Ilja's picks, 25 Dec 2026, page "Movable
// transport bar": E1 E2 S1 S5 T1 D1 with a soft ghost, G3 R1 R3, X1 X2 X3 X4 X7, D4, I1 I2).
//   It starts with a right-click on an empty place of a bar, a right-click on a button (one with a menu of its own: > Customise transport bar), or by holding a button for half a second (Window::onHold).
//   The parts come loose, the rest goes dark, and a shelf with more parts opens on the bar. A dragged part leaves room where
//   it lands, with a faint copy of itself in it. Dragged off the bar it goes back to the shelf.
// It is one layer over the whole window. It draws the two bars itself, from pictures of the real buttons, which stand still
// under it; each drop is written to the settings at once (bar_plan.cpp), so there is nothing to confirm. The song plays on.
// Cost: a frame only while something moves; while the song plays the pictures are taken again ten times a second.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/anim.h"
#include "include/core/SkPicture.h"

namespace fn::ui {

class BarMover : public View {
 public:
  explicit BarMover(ArrangeScreen* s);
  void fitTo(SkSize s) override;
  std::string describe() const override { return "Customise transport bar"; }
  void grabNow(const std::string& id, SkPoint p);  // the press that opened it goes on as a drag
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent&, SkPoint) override { return true; }
  bool key(const KeyEvent& e) override;
  bool tick(double now) override;
  void wake(double now) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string hintAt(SkPoint p) const override;

  // for the tests
  SkRect partRect(const std::string& id) const;   // where it stands now, or an empty one
  SkRect tileRect(const std::string& id) const;   // in the shelf: a kind of extra part, or a control
  SkRect buttonRect(const std::string& label) const;
  SkRect ghostRect() const;                       // where the dragged part lands, empty = off the bars
  int chosen() const { return (int)fSel.size(); }
  bool dragging() const { return fDrag; }

 private:
  struct Part {
    std::string id, name;
    View* view = nullptr;       // null = a room
    bool room = false, fixed = false, space = false, keeps = false, logo = false;  // fixed: cannot be moved
    float w = 0, weight = 0;    // its width; a room's share of what is left
    Glide x, wide;
    bool placed = false;
    float left = 0, right = 0;  // where it goes
    sk_sp<SkPicture> pic;
    float px = 1;               // pixels a point when it was taken
    SkSize size{0, 0};
  };
  struct Strip { SkRect r; float x0 = 0, x1 = 0, h = 0, k = 1; std::vector<std::string> ids; };
  struct Tile { std::string id, name; SkRect r; bool kind; };
  struct Press { std::string label; SkRect r; std::function<void()> run; std::function<void()> menu; bool on = false, primary = false; };

  void read();                          // from the bars as they are now
  void strips();
  void aim(bool jump = false);          // where every part goes
  void snap();                          // new pictures
  void shelf();                         // the shelf's tiles and buttons
  void commit(const std::function<void()>& change);
  void done();
  void takeOff(const std::vector<std::string>& ids);
  void putOn(const Tile& t);
  void drop();
  void over(SkPoint p);                 // the dragged parts are here now
  const Part* find(const std::string& id) const;
  Part* find(const std::string& id) { return const_cast<Part*>(static_cast<const BarMover*>(this)->find(id)); }
  const Part* partAt(SkPoint p, int* bar = nullptr) const;
  const Tile* tileAt(SkPoint p) const;
  SkRect now(const Part& q, int bar) const;
  SkRect corner(const Part& q, int bar) const;  // the small mark that opens its pictures
  bool edge(const Part& q, int bar, SkPoint p) const;  // the end of a fixed space, to pull it wider
  int barOf(const std::string& id) const;
  bool may(const std::string& id, int bar) const;
  void partMenu(const std::string& id, SkPoint at);
  void pictures(const std::string& id);
  void saveNow();
  void part(SkCanvas* c, const Ctx& x, const Part& q, const SkRect& r, float k, float strength, bool lifted) const;
  void tile(SkCanvas* c, const Ctx& x, const Tile& t, const SkRect& r, bool hot) const;
  void field(SkCanvas* c, const Ctx& x, const SkRect& r, float strength) const;

  ArrangeScreen* fS;
  std::map<std::string, Part> fParts;
  Strip fStrip[2];
  SkRect fShelf = SkRect::MakeEmpty();
  std::vector<Tile> fTiles;
  std::vector<Press> fPresses;
  std::vector<std::pair<std::string, SkPoint>> fHeads;  // the shelf's small headings
  std::vector<std::string> fSel, fUndo;
  Glide fIn;                                            // 0..1: the rest goes dark
  double fNow = 0, fSnapAt = -1;
  bool fRead = false, fBegun = false, fFresh = false;
  // the press and the drag
  std::string fDown, fDownTile;
  SkPoint fPt{0, 0}, fDownAt{0, 0}, fHold{0, 0};
  bool fIsDown = false, fDrag = false, fShift = false;
  std::string fPull;                                    // the space whose end is pulled
  float fPullW = 0;
  std::vector<std::string> fMoving;                     // what is dragged: ids, or one "+kind" from the shelf
  std::vector<std::string> fRest[2];                    // the bars without it
  int fAtBar = -1;
  size_t fAtPlace = 0;
};

}  // namespace fn::ui
