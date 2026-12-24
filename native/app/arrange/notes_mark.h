// Fortuan Native: notes to oneself on tracks and clips (Ilja, 24 Dec 2026, number 46). A folded yellow corner shows there is
// one, its text stands beside it while the pointer is on it, a click edits it. A clip's note is c.note in the song, so it goes
// with every copy of the clip; a track's note is the one its Mixer channel shows (t.note).
#pragma once
#include <string>

#include "core/ui/widgets.h"

namespace fn::song { struct Clip; }
namespace fn::ui {
class ArrangeScreen;

class NoteMarks {
 public:
  explicit NoteMarks(ArrangeScreen* a) : fA(a) {}
  // the fold in the top right corner of `r`; empty = too small for one. A repeated clip has it on its last repeat
  static SkRect fold(const SkRect& r);
  static bool has(const song::Clip& c);
  static void draw(SkCanvas* c, const SkRect& r);  // r = the clip or the header's card; the caller has clipped to its shape

  // the pointer in the timeline (track false, id = the clip under it) or in the headers (track true); r = that clip's or
  // card's box in the view. move: shows or takes away the text. press / release: true = a click on the corner, the note opens
  void move(View* v, bool track, const std::string& id, const SkRect& r, SkPoint p);
  void press(View* v, bool track, const std::string& id, const SkRect& r, SkPoint p);
  bool release(View* v, SkPoint p);
  void leave();
  View* card() const;  // the text beside the corner (null = none)

  View* edit(bool track, const std::string& id, SkPoint at);  // window points

 private:
  std::string text(bool track, const std::string& id) const;
  ArrangeScreen* fA;
  View *fCard = nullptr, *fBox = nullptr;
  std::string fOver, fPress;
  bool fPressTrack = false;
  SkPoint fAt{0, 0}, fOpen{0, 0};
};

}  // namespace fn::ui
