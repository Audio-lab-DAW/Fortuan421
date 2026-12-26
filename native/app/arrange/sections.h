// Fortuan Native (task W1-C): the row under the ruler with the song's sections and markers. Off until asked for (the flag
// button over the track headers, or the first section or marker added).
//   sections: drag = the block moves with everything under it, Alt = a copy of it, Cmd / Ctrl = the label alone;
//             an edge drags the length; a click loops it, once more ends that; double click = rename;
//             on an empty place a drag draws one and a double click adds 8 bars
//   markers:  click = go there, drag = move, double click = rename
#pragma once
#include <string>

#include "core/ui/widgets.h"

namespace fn::ui {

class ArrangeScreen;

class ArrSectionRow : public View {
 public:
  static constexpr float kSecH = 20, kMarkH = 15;
  explicit ArrSectionRow(ArrangeScreen* s) : fS(s) { clips = true; outset = 0; height(kSecH); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  std::string hintAt(SkPoint p) const override;  // ease/hints.cpp
  void sync();                       // the song changed: room for markers when there are some
  SkRect sectionRect(int i) const;   // in this view (the tests drive the real pointer through these)
  SkRect markerRect(int i) const;
  SkRect playMark(int i) const;      // the small arrow on the section under the pointer: Live from this part
  void hoverChanged() override;
  SkRect mixMark(int i) const;       // the small faders on a section with a mix of its own

 private:
  enum class G { None, Block, Label, EdgeL, EdgeR, Marker, Draw } fG = G::None;
  int sectionHit(SkPoint p, G* zone) const;
  int markerHit(SkPoint p) const;
  double dropAt(float x, bool copy) const;  // where the dragged block would go (< 0 = it stays)
  double edgeSnap(double b, bool free) const;
  void preview(double drop, bool copy);
  float markH() const;
  ArrangeScreen* fS;
  int fIdx = -1, fNext = -1;          // the section in the hand, the one that touches the dragged edge
  std::string fId;                    // the marker in the hand
  double fA = 0, fLen = 0, fNextA = 0, fNextLen = 0, fGrab = 0;
  float fX0 = 0;
  bool fMoved = false;
  int fHot = -1;                      // the section under the pointer
  void setHot(int i);
};

}  // namespace fn::ui
