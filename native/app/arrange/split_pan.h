// Fortuan Native: the split stereo pan's control (24 Dec 2026). One box for the track headers, the Mixer, its Focus panel and
// the strip beside the devices: a bracket [ where the left channel sits, a bracket ] where the right one sits, a band between.
//   drag a bracket   that channel alone          drag the band, or Alt anywhere   both together (the track's pan)
//   Cmd / Ctrl       with several selected tracks only this one
//   Shift            fine                        double-click   that channel, or on the band both, back to where they start
// The band is orange while left and right have changed places. The song's side: song/split_pan.cpp.
#pragma once
#include <string>

#include "core/ui/view.h"

namespace fn::song { struct Track; }

namespace fn::ui {

class ArrangeScreen;

std::string panNumber(double pan);  // C, L12, R50

class SplitPan {
 public:
  enum Part { None, Left, Right, Both };
  struct Sides { double l = -1, r = 1; };
  static float spot(const SkRect& box, double at);  // the x of a place (-1..1) in the box
  static Part partAt(const SkRect& box, SkPoint p, Sides s, uint32_t mods);
  // the brackets, the band and, while one is held, its number on the free side. The box's ground is the caller's.
  static void draw(SkCanvas* c, const Ctx& x, const SkRect& box, Sides s, Part held, bool number = true);

  static Sides of(const ArrangeScreen& A, int track);          // for views that do not know the screen

  // the hand. down() is for a track whose pan is split; the others need held()
  void down(ArrangeScreen* A, int track, const SkRect& box, SkPoint p, const PointerEvent& e);
  bool drag(const PointerEvent& e, SkPoint p);  // Move and Up; false: nothing is held
  void drop() { if (!fMoving) fPart = None; }  // the press turned out to mean something else
  Part held(int track) const { return track >= 0 && track == fTrack ? fPart : None; }
  bool held() const { return fPart != None; }

 private:
  void put(int phase);
  ArrangeScreen* fA = nullptr;
  std::string fId;
  int fTrack = -1;
  Part fPart = None;
  double fV0 = 0;        // where it stood when it was taken: the other selected tracks go the same way (many_tracks.cpp)
  bool fAlone = false;   // Cmd / Ctrl held: only this track
  bool fMoving = false;  // the first step was sent: a click that does not move changes nothing
  float fX = 0, fUnit = 60;
  double fV = 0;         // where the held part stands, -1..1
};

}  // namespace fn::ui
