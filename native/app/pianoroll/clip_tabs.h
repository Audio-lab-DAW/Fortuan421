// Fortuan Native: the note editor's row of clip tabs (window only, several_clips.cpp).
#pragma once
#include <string>
#include <vector>

#include "pianoroll/piano_roll.h"

namespace fn::ui {

// one tab for every clip that is edited (its pencil is lit) or shown as a ghost. A click edits only that clip, Shift-click
// takes it in or out of the clips edited together, a right-click has the same in words and takes the tab away
class ClipTabs : public View {
 public:
  static constexpr float kH = 22;
  explicit ClipTabs(PianoRoll* r) : fR(r) { setHidden(true); outset = 0; }
  bool sync();                      // reads the clips again; false = one clip on its own, no tabs
  int count() const { return (int)fTabs.size(); }
  const PianoRoll::Tab& tab(int i) const { return fTabs[(size_t)i]; }
  SkRect rect(int i) const { return i >= 0 && i < (int)fRects.size() ? fRects[(size_t)i] : SkRect::MakeEmpty(); }  // since the last paint
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string hintAt(SkPoint p) const override;
  Cursor cursorAt(SkPoint p, uint32_t) const override { return at(p) >= 0 ? Cursor::Point : Cursor::Arrow; }

 private:
  int at(SkPoint p) const;
  PianoRoll* fR;
  std::vector<PianoRoll::Tab> fTabs;
  std::vector<SkRect> fRects;
};

}  // namespace fn::ui
