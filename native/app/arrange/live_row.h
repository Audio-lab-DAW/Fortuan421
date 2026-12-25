// Fortuan Native: Live on the screen (Ilja, 25 Dec 2026; docs/native-ui/live-screen.md). What plays, waits and is held is
// song::LivePlay's business (song/live_play.h); these three views show it and pass clicks on:
// - LiveRow: the parts of the song as buttons, above the ruler
// - LiveCell: the word "Live" and when a part takes over, left of the row, over the track headers
// - HoldCol: a Hold button per track, between the headers and the arrangement (it is the thin gap there while Live is off)
// They are there only while Live is on; ArrangeScreen::stepLiveScreen (live_screen.cpp) slides them in and out.
#pragma once
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "song/song.h"

namespace fn::ui {
class ArrangeScreen;

void playArrow(SkCanvas* c, SkPoint mid, float r, SkColor ink);  // the small arrow that starts a part
std::string partSays(ArrangeScreen* a, const song::Section& s);  // the small line on a part's button: its bars, how often it plays, or when it takes over
std::string cutTo(const Ctx& x, std::string s, float size, float room);  // as much of it as fits, then …
SkPaint partDashes(SkColor col, float w);                     // the outline of a part that waits, or stands beside the song
void drawPartTag(SkCanvas* c, const Ctx& x, const SkRect& at, const song::Section& s);

class LiveRow : public View {
 public:
  static constexpr float kH = 44, kPad = 6, kGap = 4, kButtonH = 34, kLeast = 84, kMost = 164, kPlus = 30, kRec = 30, kTime = 44, kNext = 132;
  explicit LiveRow(ArrangeScreen* s) : fS(s) { clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // how far the playing part is
  SkRect overlayArea() const override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  std::string hintAt(SkPoint p) const override;

  void sync();                   // the song, or what plays, waits and is held, changed
  void beatTo(double beat);      // the playhead moved
  int count() const { return (int)fIds.size(); }
  SkRect partRect(int n) const;  // the n-th button (0 = key 1), in this view
  SkRect plusRect() const;
  SkRect recRect() const;        // empty while there is nothing to record with
  SkRect nextRect() const;       // the next song of the set list; empty = there is none
  const std::string& idAt(int n) const { return fIds[(size_t)n]; }
  std::string under(int n) const;  // the small line on the n-th button: its bars, or when it takes over
  static void drawLayers(SkCanvas* c, const Ctx& x, const SkRect& button, int layers);

 private:
  int partAt(SkPoint p) const;
  float buttonW() const;
  float endX() const;            // the parts have the room up to here
  float most() const;            // how far the row can be scrolled
  void reveal(int n);
  void setHot(int h);
  void dragTo(SkPoint p, bool drop);
  ArrangeScreen* fS;
  std::vector<std::string> fIds;
  std::string fPlaying;          // the part last brought into sight
  float fX = 0;                  // scrolled to the right, points
  int fHot = -1;                 // the button under the pointer; -2 the plus, -3 record, -4 the next song
  int fPress = -1;               // a part beside the song in the hand
  bool fDrags = false;
  SkPoint fP0{0, 0};
  double fTo = -1;               // the beat it would go to in the song
  LinePos fLine;
  int fRound = -1, fSecond = -1;
};

class LiveCell : public View {
 public:
  explicit LiveCell(ArrangeScreen* s) : fS(s) { outset = 0; clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void covers(std::vector<SkRRect>&) const override {}
  void hoverChanged() override { View::hoverChanged(); invalidate(); }

 private:
  ArrangeScreen* fS;
};

class HoldCol : public View {
 public:
  static constexpr float kW = 48;       // beside the usual gap
  explicit HoldCol(ArrangeScreen* s) : fS(s) { outset = 0; clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool hitSelf(SkPoint p) const override { return trackAt(p) >= 0; }
  void covers(std::vector<SkRRect>& out) const override;
  void hoverChanged() override;
  std::string hintAt(SkPoint p) const override;
  SkRect holdRect(int track) const;     // its button in this view; empty = none (hidden, a return, no room)
  int trackAt(SkPoint p) const;

 private:
  ArrangeScreen* fS;
  int fHot = -1;
};

}  // namespace fn::ui
