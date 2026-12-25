// Fortuan Native: the Map's stereo picture and levels, each in several looks (Ilja, 25 Dec 2026: "different ways of showing
// it", "all of them to be colored", black and white hidden in the right-click menu).
//   MapStereo: Shape (as wide as the sound, red when it is out of phase) and Width (one bar) are drawn here; the others are
//     the Mixer's stereo pictures (mixer/pic_view.h). Under them the line that says whether left and right agree.
//   MapLevels: One number, Loudness line, Five wells, Needles, Punch. The levels themselves are the app's meters.
// Both move only while there is sound and until they have come to rest.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/materials.h"
#include "core/ui/view.h"
#include "mixer/pic_view.h"
#include "song/engine.h"

namespace fn::ui {

class LoudModel;

class MapStereo : public View {
 public:
  enum Style { Shape, Cross, Half, Width, Outline, Rays, Curve, Time, Pitch, kStyles };
  static const char* styleName(int s);
  static const char* styleSub(int s);
  MapStereo();
  Style style = Shape;
  bool grid = true, agree = true, mono = false;
  float top = 17;               // the row of switches stands above it
  void changed();               // a switch or the look changed
  void push(const song::Meter& m);
  void clear();
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fMoving = false; }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "stereo picture"; }
  float correlation() const { return fCorr; }
  float width01() const { return fWide; }
  int frames = 0;

 private:
  void laidOut() override;
  SkRect box() const;           // where the picture stands
  void paintAgree(SkCanvas* c, const Ctx& x);
  PicView* fPic = nullptr;
  float fCorr = 0, fWide = 0, fLv = 0, fCorrTo = 0, fWideTo = 0, fLvTo = 0;
  bool fMoving = false;
  double fLast = -1, fPushed = -9;
};

class MapLevels : public View {
 public:
  enum Style { Number, Line, Wells, Needles, Punch, kStyles };
  static const char* styleName(int s);
  static const char* styleSub(int s);
  explicit MapLevels(LoudModel& m);
  Style style = Number;
  bool mono = false;
  void changed();
  void push(const song::Meter& m, double now);
  void clear();
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "levels"; }
  float peakDb() const { return fPeak; }
  SkRect wellRect(int i) const;  // Five wells: L R, then the loudness M S I
  static SkColor loudColor(float overTarget);  // LU over (or under) the target
  int frames = 0;

 private:
  void laidOut() override;
  void placeMeters();
  SkColor ink(const Ctx& x, SkColor c) const;
  void paintNumber(SkCanvas* c, const Ctx& x);
  void paintLine(SkCanvas* c, const Ctx& x);
  void paintWells(SkCanvas* c, const Ctx& x);
  void paintNeedles(SkCanvas* c, const Ctx& x);
  void paintPunch(SkCanvas* c, const Ctx& x);
  LoudModel& fM;
  MeterView* fBar[2] = {nullptr, nullptr};
  float fPeak = -200, fShownS = -70, fShownM = -70, fShownI = -70, fPunch = 0;
  float fVu[2] = {-60, -60};
  double fNumbersAt = -1, fAt = -1;
};

}  // namespace fn::ui
