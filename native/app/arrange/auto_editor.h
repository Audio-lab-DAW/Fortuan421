// Fortuan Native: the Automation editor (Ilja, 25 Dec 2026: "it should look as much as one thing, just like the note editor on
// the clips"). It has no window and no picture of its own: opening it zooms the arrangement in on the lane, the lane itself is
// what is worked on (by hand as always, arrange/lane_hand.h), and the controls stand right under it, on the same piece.
//
//   the strip over the lane   the range: dragged along, its ends pulled, a new one drawn beside it. Put on the playhead it says
//                             "From the playhead" and goes along when the playhead is placed somewhere else
//   the lane                  outside the range it is darker; the range's ends can be pulled there too
//   the Bend band             on the same time as the lane, worked like an equalizer (arrange/auto_bend.h)
//   the first row             the range in numbers: from which bar, how many bars
//   the tiles                 the shape with the controls that belong to it, then what changes the line (arrange/auto_tile.h)
//
// One pipeline, all live, over the range:
//   the lane's dots -> shape -> Slide -> Timing -> Size / Level / Tilt / Bend -> Flip / Reverse -> Simplify.
// Every control runs it again from the dots as they were, so nothing adds up and every control can go back. Outside the
// range the lane is always as it was. A dot moved by hand makes the result the new start.
//
// Undo: each control is its own undo step while the editor is open (undo and redo move the controls along); closing it joins them
// into one step. Reset puts the lane back as it was when the editor opened.
#pragma once
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "arrange/auto_shapes.h"
#include "core/ui/widgets.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class AutoTile;
class BendBand;
class RangeStrip;
class ShapeButton;

class AutoEditor : public View, public AutoControls {
 public:
  enum class Range { Free, Selection, Dots, Clip, Loop, Lane, Bars };
  AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId);
  ~AutoEditor() override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void finish(bool keep);

  static constexpr float kStrip = 20, kRow = 36;  // the strip over the lane, the first row of controls
  std::vector<std::pair<float, const char*>> names() const;  // what stands beside its rows, under the lane's header: from its top
  float boxW(float width) const;                  // the box with the controls: as wide as they are, at most the timeline's width
  float boxH(float width) const;
  static constexpr float kUnder = 6;              // the air between the band under the lane and the box
  void fit(float width, float space, float least);  // `space` for the lane and the box: the pictures as high as leaves the lane `least`
  float lift = 0, fitted = 0, space = 0;          // how far the box goes up over the lane in a low window; the height it was given, and what is left for the lane
  void place();                                   // the lane or the room moved
  double r0 = 0, r1 = 16;   // the range, in song beats
  void apply() { show(); run("", true); }  // runs the pipeline and writes the lane (tests set the fields above, then call this)
  bool setRange(Range r);   // false = there is no such range now
  Range range() const { return fRange; }
  void setBars(double n);   // how long it is, from where it starts
  double bars() const;
  void setStart(double beat);                      // it moves there with its length
  // a range in the hand. part: 1 = its start, 2 = its end, 3 = all of it, 4 = a new one from `at`
  void rangePress(int part, double at);
  void rangeDrag(double at, bool free);
  void rangeDrop();
  int rangePart(float x) const;                    // what of it is at x on the strip, 0 = nothing
  std::string rangeName() const;                   // "From the playhead", "Clip", ...
  void rangeMenu(SkPoint at);
  void lookAt();                                   // zoom to the range
  float laneX(double beat) const;                  // on the timeline, which the editor's own x is too
  double laneBeat(float x) const;
  void reset();             // the lane as it was when the window opened, every control back

  // from the arrangement
  void clipPicked(const std::string& id);          // a clip was clicked
  void playheadTo(double beat);                    // it was placed somewhere: the "From the playhead" range goes along
  void songEdited();                               // something else (undo too) may have changed the lane
  int track() const;
  int lane() const;                                // its row now (-1 = it is gone)
  const std::string& clipId() const { return fClip; }
  bool canGoBack() const { return !fStash.empty(); }
  void pickShape(const std::string& id, const std::vector<song::Pt>& own = {});  // "" = none, "mine" = a saved one
  std::vector<song::Pt> rangeShape() const;        // what is in the range, time and value 0..1 (fewer than 2 = nothing to save)
  void openShapes();                               // the list of shapes under the button, where one's own are saved too
  View* shapesWindow() const { return View::alive(fLib) ? fLib : nullptr; }
  void setUnit(int u);                             // how `cycles` counts
  void goBack();                                   // to the clip that was left last, with its changes

  bool changed() const { return fAt > 0; }
  std::string describe() const override { return "Automation editor"; }
  void bendMoved(bool done) { run(done ? "" : "bend", done); }
  void settle();                                   // a drag ended
  std::vector<song::Pt> preview(double* n = nullptr) const;  // the shape as it is set, over 0..1 (n: how many cycles of it)
  AutoTile* tile(const std::string& name) const;   // by the name under it (tests)
  Button* flipButton() const { return fFlipBtn; }  // Flip and Reverse, in the first row (tests)
  Button* reverseButton() const { return fRevBtn; }
  Button* applyButton() const { return fApplyBtn; }
  Button* resetButton() const { return fResetBtn; }
  View* box() const { return fBox; }
  BendBand* band() const { return fBend; }

  bool hitSelf(SkPoint p) const override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string hintAt(SkPoint p) const override;
  void covers(std::vector<SkRRect>& out) const override;
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;

 private:
  using Dots = std::vector<song::Pt>;
  using DotsBy = std::map<std::string, Dots>;    // by clip id ("" = a parameter lane)
  struct Part { std::string clip; double at = 0, end = 0; };  // a clip under the range: where it sits; its dots count from `at`
  struct Step { AutoControls c; Range range; double r0, r1; DotsBy base, out; };
  struct Left { std::string clip; Step s; };

  void run(const char* tag, bool send);          // tag: changes in a row with the same one are one undo step
  bool rangeOf(Range r, double& a, double& b) const;
  void moveRange(double a, double b);
  bool param() const { return fClip.empty() || fParam; }
  std::vector<Part> parts() const;
  const Dots& now(const std::string& clip) const;
  Dots& base(const std::string& clip);
  double cycleCount(double a, double b) const;
  void takeBack();                               // the lane as it was, without the window's undo steps where that is possible
  void switchClip(const std::string& id, const Step* s);
  Step step() const;
  void show();                                   // the controls as the state says
  void showRange();
  int ourSteps() const;
  void redrawLane();
  double barsOn(double a, double n) const;
  float curveH() const;
  int edgeAt(SkPoint p) const;                   // the range's end under the pointer, on the lane: 1, 2 or 0
  bool twoRows(float width) const;
  void named(double a, double b, bool onHead);   // which range that is
  void buildShape();                             // the tiles that belong to the shape

  ArrangeScreen* fS;
  std::string fTrack, fKey, fClip;
  bool fParam = false, fBusy = false, fDone = false, fSendLater = false;
  Range fRange = Range::Free;
  double fBars = 4;                              // how long "From the playhead" is
  double fDotsA = 0, fDotsB = 0;                 // the dots that were selected when the editor opened
  std::string fTag;
  DotsBy fOrig, fBase, fOut;                     // as opened; what the pipeline starts from; as last written
  std::vector<Step> fSteps;                      // [0] = as opened, then one per undo step
  int fAt = 0;
  std::deque<Left> fStash;                       // clips that were left with changes, newest first
  struct Hand { int part = 0; double at = 0, a = 0, b = 0; bool moved = false; } fHand;

  double fCount = 0, fLevel = 0.5, fHalf = 0;    // what the tiles of a count and of a flat line hold; how far Slide goes
  float fTop = -1, fGapH = -1;
  bool fTwo = false;
  SkRect fBoxAt = SkRect::MakeEmpty();
  float fPic = 44;                                // how high the tiles' pictures are
  std::string fPicsOf = "-";                      // the shape whose tiles have that height
  void setPics();
  bool flat() const { return fPic + 34 < 60; }
  std::string fBuilt = "?";                      // the shape the tiles were made for
  int fBuiltUnit = -1;
  RangeStrip* fStrip = nullptr;
  View *fGap = nullptr, *fBox = nullptr, *fEnd = nullptr, *fCountBox = nullptr, *fRow = nullptr, *fTiles = nullptr, *fShapeBox = nullptr, *fSep = nullptr, *fMoveBox = nullptr;
  BendBand* fBend = nullptr;
  ShapeButton* fShape = nullptr;
  Button *fFlipBtn = nullptr, *fRevBtn = nullptr;  // in the first row, lit while on
  std::vector<AutoTile*> fOwn, fMoves;           // the shape's tiles, and the ones that change the line
  Button *fRangeBtn = nullptr, *fBackBtn = nullptr, *fResetBtn = nullptr, *fApplyBtn = nullptr, *fUnit = nullptr;
  NumberField *fStart = nullptr, *fLen = nullptr, *fCycles = nullptr, *fRate = nullptr;
  Label* fInfo = nullptr;
  View* fLib = nullptr;                          // the list of shapes
};

}  // namespace fn::ui
