// The loop on a ruler: one look and one hand for the arrangement's ruler and the note editor's (Ilja, 25 Dec 2026: looping in
// the note editor works "the same as looping inside of the arrangement with the yellow"). A new thing the loop can do goes here.
// The look is Ilja's pick of 25 Dec 2026, 02:15Z: a soft band that fills as the loop plays, a small flag and a thin line at
// each end, faint stripes and dimmer numbers beside it, two hairlines behind the clips; no shade over the tracks.
#pragma once
#include <functional>
#include <string>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"

namespace fn::ui {
class ArrangeScreen;
class View;

// the loop's colour (Settings > Arrange > Loop: yellow, grey or blue): the ruler, its lines, the loop button and the playhead
// inside the loop
void setLoopColour(const std::string& id);
SkColor loopCol();
SkColor loopColOf(const std::string& id);
SkColor loopHi(bool onDark = false);  // for thin things: lighter on a dark theme, or always (onDark: a box that is dark in every theme)
SkColor loopInk();  // what is written on a face in the loop's colour

// the loop as shown and played now, and where it stands on a ruler
struct LoopSpan {
  bool has = false, on = false;
  double a = 0, b = 0;      // song beats
  float x1 = 0, x2 = 0;
};
LoopSpan loopSpan(const ArrangeScreen* A, double beat0, double ppb);  // beat0 = the song beat at x 0

LoopSpan roundSpan(const ArrangeScreen* A, double beat0, double ppb);  // what the arrangement shows: in Live the part that goes round, else loopSpan (live_paint.cpp)

// what lights up under the pointer or in the hand: 1 / 2 = the loop's start / end, 3 = its band
struct LoopGlow {
  int at = 0;
  float h[4] = {0, 0, 0, 0};  // each 0..1, eased
  bool ends() const { return h[1] > 0 || h[2] > 0; }
  bool step(float dt, bool& changed);  // true = still on its way
};

constexpr float kLoopAway = 0.55f;  // numbers and bar lines beside a loop that is on
inline float loopShare(const LoopSpan& L, double beat) { return L.on && (beat < L.a - 1e-6 || beat >= L.b - 1e-6) ? kLoopAway : 1; }
float loopLabelAt(const LoopSpan& L, const LoopGlow& g, double beat, float own);  // how far right of its line a number begins: clear of the flags

// faint diagonal stripes beside the loop, light and dark equally wide; they go along with the song
void drawLoopHatch(SkCanvas* c, const Theme& th, float left, float right, float top, float height, double beat0, double ppb);
// what a number on the ruler is written with: beside a loop that is on the stripes go on through it, very faintly (Ilja, 26 Dec
// 2026), a little lighter on a light stripe and a little darker between them. top to ppb as for drawLoopHatch
SkPaint loopNumber(const LoopSpan& L, double beat, SkColor col, float top, float height, double beat0, double ppb);
void drawLoopBand(SkCanvas* c, const Theme& th, const View* v, const LoopSpan& L, float top, float bottom, const LoopGlow& g);
// only in an overlay: the part of the band that has been played. Numbers and flags under it stay as they are
void drawLoopFill(SkCanvas* c, const Theme& th, View* v, const LoopSpan& L, double beat, float top, float bottom);
void drawPlayed(SkCanvas* c, const Theme& th, View* v, const SkRect& r, SkColor col, float share);  // the same for any strip that fills as it plays
void drawLoopLines(SkCanvas* c, const View* v, const LoopSpan& L, float top, float bottom);                     // the hairlines behind the clips
void drawLoopReach(SkCanvas* c, const View* v, const LoopSpan& L, const LoopGlow& g, float top, float bottom);  // the lit end's line over them

struct LoopHand {
  // what a press became: undecided (a click there is the ruler's own), a new loop, an end of the loop, the band
  enum class D { None, Pending, NewLoop, EdgeA, EdgeB, Band } d = D::None;
  bool moved = false;
  double beat0 = 0;         // the song beat pressed
  float x0 = 0;
  static constexpr float kReach = 8;

  static int edgeAt(const LoopSpan& L, float x);  // 1 / 2 = on its start / end, 0 = neither
  static bool inBand(const LoopSpan& L, float x) { return L.has && x > L.x1 && x < L.x2; }
  // row: the press is in the loop's own row (the band answers); edges: its ends answer here
  void down(const LoopSpan& L, float x, double beat, bool row, bool edges);
  // the pointer went on; snap = the ruler's grid. A pending press turns into a new loop only through newLoop()
  void drag(ArrangeScreen* A, float x, double ppb, double beat, const std::function<double(double)>& snap, double least);
  void newLoop(ArrangeScreen* A);
  D up(ArrangeScreen* A);   // what it was; Pending = nothing of the loop's, a click
  int hot() const;          // LoopGlow::at while it is held
  static void off(ArrangeScreen* A);  // a right-click on the band: looping off, the next one takes the loop away

 private:
  bool fOn = false;
  int fNewEnd = 0;          // the end of a new loop that goes along with the pointer
  double fA = 0, fB = 0;    // the loop at the press
};

}  // namespace fn::ui
