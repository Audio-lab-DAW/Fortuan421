// Fortuan Native (task W1-C): the song's sections and markers, right under the ruler. Closed they are a slim strip that belongs
// to the ruler: a tab with the name, a line to the section's end; the markers are small triangles over it. Open (the flag button
// over the track headers, or the first section or marker added) they have a row of their own. Both take the same gestures:
//   sections: click = go to its start and select it (Enter renames), double click = loop it, once more ends that;
//             drag = the block moves with everything under it, Alt = a copy of it, Cmd / Ctrl = the label alone;
//             an edge drags the length; on an empty place a drag draws one and a double click adds 8 bars
//   markers:  click = go there, drag = move, double click = rename
// What moves while the song plays (the played part, the playhead), the lines at the ends of the section under the pointer and the
// line where a dragged block lands are overlays: nothing is painted again for them.
#pragma once
#include <string>

#include "core/ui/widgets.h"

namespace fn::ui {

class ArrangeScreen;

class ArrSectionRow : public View {
 public:
  static constexpr float kSecH = 20, kMarkH = 15;       // open
  static constexpr float kSlimH = 13, kMarkSlim = 18;   // closed: the strip, and what the markers and their names use of the ruler
  explicit ArrSectionRow(ArrangeScreen* s) : fS(s) { clips = true; scrolls = 1; outset = 0; height(kSecH); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  std::string hintAt(SkPoint p) const override;  // ease/hints.cpp
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  bool hitSelf(SkPoint p) const override;  // closed, the ruler is seen and pressed between the markers
  void covers(std::vector<SkRRect>& out) const override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  void playheadTo(double beat);
  void sync();                       // the song or the row changed: its height, shown or not
  bool slim() const;                 // the row is closed
  bool strip() const;                // the slim strip shows (closed, and the song has sections)
  float room() const;                // what it takes between the ruler and the tracks
  int lit() const;                   // the section under the pointer or in the hand: its ends show through the tracks, -1 = none
  void linesMoved();                 // those lines, or the one where a block lands
  SkRect playedRect() const;         // the part of the section under the playhead that has been played; empty while stopped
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
  int fHot = -1, fHotMark = -1;       // the section, the marker (closed) under the pointer
  void setHot(int i);
  void setHotMark(int i);
  float xOf(double beat) const;
  void paintTab(SkCanvas* c, const Ctx& x, int i, SkRect r, bool held) const;
  void paintPins(SkCanvas* c, const Ctx& x) const;
  LinePos fPlay;
};

SkRect dropLine(const View* v, ArrangeScreen* A, float top, float bottom);  // where a dragged block lands; empty = none
SkColor dropInk(const Theme& th);

}  // namespace fn::ui
