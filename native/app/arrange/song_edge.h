// Fortuan Native: what lies outside the song in the arrangement.
//
//   Grid      the space before bar 1 and after the song's end (Settings > Arrange).
//   Notch     on the line at the song's start: a track that plays a clip started from a controller has one; a click hands the
//             track back to the song.
//   The hand  a clip dragged in from a floating window (the small Push), until it lands on a track.
//
// Not a view: the timeline and the ruler own the pixels and ask this class to draw and to take presses, so there is one scroll,
// one frame and one set of dirty rectangles. (The loop dock and the clip dock stood here until 25 Dec 2026; clips that are kept
// out of the song are in the Browser's Stash tab now, arrange/stash_page.h.)
#pragma once
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class ArrTimeline;

class SongEdge {
 public:
  SongEdge(ArrangeScreen* s, ArrTimeline* t) : fS(s), fT(t) {}

  struct Style { const char *id, *name; };
  static const std::vector<Style>& styles();               // the grid after the song's end
  std::string gridR = "fade";

  SkRect notchRect(int track) const;
  bool notchLit(int track) const;                          // the track plays a launched clip instead of the song

  // ---- the timeline's calls
  void paintGrid(SkCanvas* c, const Ctx& x, const SkRect* rows = nullptr);               // under the clips
  void paint(SkCanvas* c, const Ctx& x);                   // the notches
  void paintOver(SkCanvas* c, const Ctx& x);               // the clip in the hand
  void paintRuler(SkCanvas* c, const Ctx& x);
  bool pointer(const PointerEvent& e, SkPoint p);          // true = taken

  // a launcher clip from a floating window; p in timeline points, over = nothing covers the timeline there
  void carrySlot(int track, const std::string& scene, SkPoint p, bool over);
  void dropSlot(SkPoint p, bool over);
  bool busy() const { return fTrack >= 0; }

 private:
  float xOf(double beat) const;
  double beatAt(float x) const;
  void grid(SkCanvas* c, const std::string& style, float xa, float xb, float ya, float yb, double origin);
  std::vector<std::pair<float, float>> rows(float ya, float yb) const;  // visible track rows (top, height)
  struct Target { int track = -1; double beat = 0; bool ok = false; };
  Target target(SkPoint p, const song::Clip& k) const;
  SkRect landing(const Target& t, const song::Clip& k) const;
  const song::Clip* inHand() const;
  SkRect ghostRect() const;
  void carry(SkPoint p);                                   // moves the clip in the hand: dirty rectangles only

  ArrangeScreen* fS;
  ArrTimeline* fT;
  int fTrack = -1;                                         // the clip in the hand: its track (-1 = none) and scene
  std::string fScene;
  SkPoint fP{0, 0};
  SkRect fDirty = SkRect::MakeEmpty();
};

}  // namespace fn::ui
