// Fortuan Native (stage 7b): the Automation editor window, the native take on the page's #asmWin (tasks ASM, ASM10, TLA).
// One pipeline, all live: base dots -> shape generator (in the range) -> Scale / Offset -> Flip / Reverse -> Simplify.
// Every control re-applies the pipeline from the base and writes the lane as one live edit; Apply keeps it as one undo
// step, Cancel (or Escape) puts the lane back. Editing the graph by hand makes the result the new base.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class AutoGraph;

class AutoEditor : public Box {
 public:
  AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId);
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void finish(bool keep);

  // the pipeline's state (tests drive these, then call apply())
  std::string gen;          // "" none, sine tri sawup sawdn square random rampup rampdn
  int cycles = 4;
  double lo = 0, hi = 1;    // the generator's range
  double scale = 0, offset = 0, simplify = 0;  // scale -1..1 around the middle, offset -0.5..0.5, simplify 0..1
  bool flip = false, reverse = false;
  double r0 = 0, r1 = 16;   // the range the generator and tools act on (lane beats)
  void apply();             // re-runs the pipeline and writes the lane
  void setBase(const std::vector<song::Pt>& p);  // the graph's hand edits: the result becomes the base, tools reset
  const std::vector<song::Pt>& result() const { return fOut; }
  const std::vector<song::Pt>& base() const { return fBase; }
  bool changed() const { return fChanged; }
  std::string describe() const override { return "Automation editor"; }

 private:
  friend class AutoGraph;
  void resetControls();
  ArrangeScreen* fS;
  int fTrack, fLane;
  std::string fClip, fKey;
  std::vector<song::Pt> fOrig, fBase, fOut;
  bool fChanged = false, fDone = false;
  std::vector<Button*> fGenBtns;
  Button *fFlipBtn = nullptr, *fRevBtn = nullptr;
  Slider *fScale = nullptr, *fOffset = nullptr, *fSimp = nullptr, *fLo = nullptr, *fHi = nullptr;
  NumberField* fCycles = nullptr;
  AutoGraph* fGraph = nullptr;
};

}  // namespace fn::ui
