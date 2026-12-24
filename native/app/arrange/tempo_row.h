// Fortuan Native (task RST-A, 22 Dec 2026): the tempo lane under the ruler, as the old web app had it: tempo changes as dots
// on a yellow line (they jump or glide), time signatures as purple tags on bar lines. Double-click an empty place adds a
// tempo change, drag a dot sideways for when and up or down for how fast (Shift = fine, Alt = no snap), double-click it to
// type the BPM, right-click for every other choice.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/tempo.h"

namespace fn::ui {
class ArrangeScreen;

class ArrTempoRow : public View {
 public:
  static constexpr float kH = 44;
  explicit ArrTempoRow(ArrangeScreen* s) : fS(s) { height(kH); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  SkPoint dotAt(int i) const;  // where a tempo point / a signature's tag is drawn (tests click there)
  SkRect tagAt(int i) const;

 private:
  void scale(double& lo, double& hi) const;
  int dotUnder(SkPoint p) const;
  int tagUnder(SkPoint p) const;
  ArrangeScreen* fS;
  int fSel = -1, fDot = -1, fTag = -1;  // selected dot; the one in the hand
  bool fMoved = false;
  SkPoint fP0{0, 0};
  double fLo = 0, fHi = 0;               // the scale stays put while a dot moves
  std::vector<song::TempoPt> fT0;
  std::vector<song::SigPt> fG0;
};

// left of the lane: TEMPO, the tempo and the time signature at the playhead
class ArrTempoHead : public View {
 public:
  explicit ArrTempoHead(ArrangeScreen* s) : fS(s) { height(ArrTempoRow::kH); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void beatTo(double beat);  // repaints only when a shown number changes

 private:
  ArrangeScreen* fS;
  std::string fBpm, fSig;
};

std::string bpmText(double bpm);  // "120", "93.25", "133.375"
// menu rows: the time signature from the bar nearest to the beat
std::vector<MenuItem> signatureItems(ArrangeScreen* s, double beat);
}  // namespace fn::ui
