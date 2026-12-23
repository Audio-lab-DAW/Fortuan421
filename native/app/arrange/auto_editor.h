// Fortuan Native (stage 7b): the Automation editor window, the native take on the page's #asmWin (tasks ASM, ASM10, ASM20, TLA).
// It floats: the arrangement stays usable, and the window follows the clip that is clicked.
//
// One pipeline, all live, over a range of the lane (the range is outlined on the lane):
//   the lane's dots -> shape generator -> Phase -> Shift dots -> Scale / Offset / Ramp -> Bend -> Flip / Reverse -> Simplify.
// Every control runs it again from the dots as they were, so nothing adds up and every control can go back. Outside the
// range the lane is always as it was. Moving a dot in the graph by hand makes the result the new start.
//
// Undo: each control is its own undo step while the window is open (undo and redo move the controls along); Apply joins them into
// one step, Cancel (or Escape) puts the lane back.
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
class AutoGraph;
class BendPad;

class AutoEditor : public Box, public AutoControls {
 public:
  enum class Range { Free, Selection, Dots, Clip, Loop, Lane, Bars };
  AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId);
  ~AutoEditor() override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void finish(bool keep);

  double r0 = 0, r1 = 16;   // the range, in song beats
  void apply() { run("", true); }  // runs the pipeline and writes the lane (tests set the fields above, then call this)
  bool setRange(Range r);   // false = there is no such range now
  Range range() const { return fRange; }
  void setBars(int n);      // how many bars "From playhead" takes
  int bars() const { return fBars; }
  void reset();             // the lane as it was when the window opened, every control back

  // from the arrangement
  void clipPicked(const std::string& id);          // a clip was clicked
  void playheadTo(double beat, bool now = false);  // the "From playhead" range goes along
  void songEdited();                               // something else (undo too) may have changed the lane
  void paintLane(SkCanvas* c, const Ctx& x);       // the outline of the range on its lane (timeline points)
  const std::string& clipId() const { return fClip; }
  bool canGoBack() const { return !fStash.empty(); }
  void pickShape(const std::string& id, const std::vector<song::Pt>& own = {});  // "" = none, "mine" = a saved one
  std::vector<song::Pt> rangeShape() const;        // what is in the range, time and value 0..1 (fewer than 2 = nothing to save)
  void openShapes(bool save);                      // the Shapes window: load or save
  View* shapesWindow() const { return View::alive(fLib) ? fLib : nullptr; }
  void setUnit(int u);                             // how `cycles` counts
  void goBack();                                   // to the clip that was left last, with its changes

  bool changed() const { return fAt > 0; }
  std::string describe() const override { return "Automation editor"; }

 private:
  friend class AutoGraph;
  friend class BendPad;
  using Dots = std::vector<song::Pt>;
  using DotsBy = std::map<std::string, Dots>;    // by clip id ("" = a parameter lane)
  struct Part { std::string clip; double at = 0, end = 0; };  // a clip under the range: where it sits; its dots count from `at`
  struct Step { AutoControls c; Range range; double r0, r1; DotsBy base, out; };
  struct Left { std::string clip; Step s; };

  void run(const char* tag, bool send);          // tag: changes in a row with the same one are one undo step
  void settle();                                 // a drag ended
  void setBase(const std::string& clip, Dots p, const char* tag);  // dots moved by hand
  bool rangeOf(Range r, double& a, double& b) const;
  void moveRange(double a, double b);
  bool param() const { return fClip.empty() || fParam; }
  int track() const;
  int lane() const;                              // its row now (-1 = it is gone)
  std::vector<Part> parts() const;
  const Dots& now(const std::string& clip) const;
  Dots& base(const std::string& clip);
  double cycleCount(double a, double b) const;
  Dots pipeline(Dots mid, double a, double b) const;
  void takeBack();                               // the lane as it was, without the window's undo steps where that is possible
  void switchClip(const std::string& id, const Step* s);
  Step step() const;
  void show();                                   // the controls as the state says
  void showRange();
  int ourSteps() const;
  void redrawLane();
  Slider* slider(View* row, const char* name, const char* tip, double* v, double lo, double hi, double rest, const char* tag);

  ArrangeScreen* fS;
  std::string fTrack, fKey, fClip;
  bool fParam = false, fBusy = false, fDone = false, fSendLater = false;
  Range fRange = Range::Free;
  int fBars = 4;
  double fDotsA = 0, fDotsB = 0;                 // the dots that were selected when the window opened
  double fMovedAt = -1;                          // when the range last followed the playhead
  std::string fTag;
  DotsBy fOrig, fBase, fOut;                     // as opened; what the pipeline starts from; as last written
  std::vector<Step> fSteps;                      // [0] = as opened, then one per undo step
  int fAt = 0;
  std::deque<Left> fStash;                       // clips that were left with changes, newest first

  struct Knob { Slider* s; double* v; double lo, hi; };
  std::vector<Knob> fKnobs;
  std::vector<std::pair<std::string, Button*>> fGenBtns;
  std::vector<std::pair<Range, Button*>> fRangeBtns;
  Button *fFlipBtn = nullptr, *fRevBtn = nullptr, *fBarsBtn = nullptr, *fBackBtn = nullptr, *fResetBtn = nullptr;
  Label *fWhat = nullptr, *fInfo = nullptr;
  Button *fDice = nullptr, *fUnits[3] = {}, *fUndo = nullptr, *fRedo = nullptr;
  std::vector<std::pair<int, Button*>> fLenBtns;
  std::vector<std::pair<double, Button*>> fRates;
  Slider *fLo = nullptr, *fHi = nullptr, *fSpeed = nullptr, *fCurve = nullptr;
  Toggle* fRecSimp = nullptr;
  View* fLib = nullptr;                          // the Shapes window
  NumberField *fCycles = nullptr, *fRate = nullptr, *fLen = nullptr;
  AutoGraph* fGraph = nullptr;
  BendPad* fPad = nullptr;
};

}  // namespace fn::ui
