// Fortuan Native: the handles of the Marquee, and what a marquee and a selection look like (Ilja's picks of 25 Dec 2026).
// - A marquee (a time range) can be transformed as in Photoshop: its sides stretch it, its top and bottom make it stronger or
//   weaker, a corner tilts it, the dot in the middle bends it (up and down) or moves its middle in time (sideways). Cmd slants a
//   side or an edge and squeezes a corner. Sound, notes and curves follow together; the sum is song/range_shape.h.
// - The numbers and the buttons are a small tooltip under the box that opens when the pointer comes near.
// - Marquee = a blue block with blue lines that walk around it. Select = a white walking line with a dark hairline on both sides.
// The walking lines are drawn in the overlay, ten steps a second: nothing under them is painted again.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/view.h"
#include "include/core/SkPath.h"
#include "core/ui/widgets.h"
#include "song/range_shape.h"

namespace fn::ui {
class RangeTip;

class RangeBox : public View {
 public:
  explicit RangeBox(ArrangeScreen* s);
  ~RangeBox() override;
  enum : int { Top = 1, Bottom = 2, Left = 4, Right = 8, Mid = 16, Inside = 32 };

  bool on() const { return fOn; }        // Transform: the handles are there for every marquee (one curve always has them)
  void setOn(bool on);
  bool toggle();                         // Cmd+T while there is a marquee. false = there is none
  bool shown() const;                    // the handles can be taken now
  int part(SkPoint p) const;             // what of it lies under the pointer, 0 = nothing
  bool press(const PointerEvent& e, SkPoint p);
  bool drag(const PointerEvent& e, SkPoint p);
  bool grab(const PointerEvent& e, SkPoint p);              // inside what the Lasso took: it moves
  void lift(const PointerEvent& e, SkPoint p0, SkPoint p);  // a marquee over curves only, dragged up or down: they move as they are
  int held() const { return fPart; }     // the part in the hand
  uint32_t heldMods() const { return fMods; }
  bool cancel();

  // by command, by typing and with the buttons
  bool setLength(double k);              // 1 = as long as it was when its first handle was taken
  bool setStrength(double k);
  bool turnTime();                       // backwards
  bool turnOver();                       // upside down
  bool setSoft(double part);
  bool doOp(const std::string& op);      // stronger, weaker, tiltUp, tiltDown, longer, shorter
  bool again();                          // a copy behind it that gets the last change once more
  bool makeRoom = false;                 // what comes after moves along
  void setRoom(bool on);
  const song::RangeShape& shape();       // what became of the marquee so far (untouched: nothing changed)
  bool curvesOnly() const;
  // the Lasso: these dots and notes alone, with the handles around them
  void take(song::RangeHold::Pick p);
  const song::RangeHold::Pick& picked() const { return fPick; }
  bool dropPicked();                     // Delete. false = the Lasso took nothing
  bool noPick(const char* what) const;   // what works on a whole marquee says so instead. true = it said so
  void line(float x);                    // the Marquee tool's thin line over all tracks, -1 = none

  void changed();                        // the range, the view or the song changed: the tooltip goes along
  void draw(SkCanvas* c, const Ctx& x);  // the handles; the timeline calls it over its marquee
  // the two looks
  static void block(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& len, bool active);  // the marquee
  static void pickBox(SkCanvas* c, const Ctx& x, const SkRect& r);                                     // the selection's box
  static void lasso(SkCanvas* c, const Ctx& x, const std::vector<SkPoint>& p);
  RangeTip* tip() const { return fTip; }

  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>&) const override {}
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  SkRect overlayArea() const override;
  void wake(double now) override;
  bool lines() const;                    // is there anything that walks
  void walk();                           // the lines walk again (something is drawn, or the pointer moved)

 private:
  struct Rest { SkRect r = SkRect::MakeEmpty(); float unit = 1; bool lane = false; double lo = 0, hi = 1; };  // unit = points of one height
  bool rest(Rest& R) const;              // the box as it lies there
  void corners(SkPoint q[4]) const;      // with what the hand does to it
  SkPoint middle() const;
  bool open();                           // the marquee as it is now becomes what the changes start from
  bool valid() const;
  void put(const char* label);
  void rowsOf();
  void done(const char* label, bool changed);
  bool change(const char* label, const std::function<void(song::RangeShape&)>& f);
  bool say(const char* t) const;
  const char* label() const;
  void limit(song::RangeShape& s, bool left) const;
  std::vector<SkPath> walls() const;     // the outlines that walk

  ArrangeScreen* fS;
  RangeTip* fTip;
  bool fOn = false;
  int fPart = 0;
  uint32_t fMods = 0;
  SkPoint fP0{0, 0};
  song::RangeHold::Pick fPick;
  fm::Value fPickAt;                     // the song its places are from
  ArrangeScreen::Range fPickR;
  double fPickLo = 0, fPickHi = 1;
  float fLineX = -1;
  double fB0 = 0;
  bool fMoved = false, fFresh = false, fBusy = false;
  Rest fRest;
  std::unique_ptr<song::RangeHold> fHold;
  bool fEnv = false;                     // the marquee is on one clip envelope: the lane's own hand writes it
  song::RangeShape fShape, fShape0, fUntouched;
  fm::Value fAfter;                      // the song after the last change: another one means a new start
  std::string fTop, fBottom;
  size_t fSteps0 = 0;
  song::RangeShape fLast;                // the last change alone, for again()
  bool fHasLast = false;
  std::string fSay;                      // beside the pointer while it drags
  SkPoint fPN{0, 0};
  double fWalkTo = 0;                    // the lines rest from here on
  bool fGoing = false, fAgain = false;
  int fPhase = 0;
};

// The small tooltip under the marquee: how long and how strong it is. Under the pointer it opens: type, or press a button.
class RangeTip : public Box {
 public:
  explicit RangeTip(ArrangeScreen* s, RangeBox* b);
  void sync(const SkRect& box, const SkRect& room);  // where it stands and what it says
  void hoverWithin(bool in) override;
  bool open() const { return fOpen; }
  void setOpen(bool on);
  TextField *length = nullptr, *strength = nullptr;
  Button *back = nullptr, *over = nullptr, *soft = nullptr, *half = nullptr, *twice = nullptr, *room = nullptr, *handles = nullptr;
  std::string text() const { return fText->text(); }
  std::string describe() const override { return "Marquee numbers"; }
  bool key(const KeyEvent& e) override;
  void laidOut() override;

 private:
  void apply();
  void stand();
  SkRect fBox = SkRect::MakeEmpty(), fSpace = SkRect::MakeEmpty();
  ArrangeScreen* fS;
  RangeBox* fB;
  Label* fText;
  View* fRow;
  bool fOpen = false;
  std::string fL, fT;
};

}  // namespace fn::ui
