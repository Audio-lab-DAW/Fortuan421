// Fortuan Native: the Settings button at the left end of the transport bar, the old app's moving 4-2-1 mark (its task SM,
// commit 8264f85b): three orbits, the inner moon goes round four times and the middle one twice while the outer one goes
// round once (24 s). The pointer on it tilts the orbits and sends the moons round once; while Settings is open the sun
// shines and the mark comes closer.
// Cost: the moons are an overlay (View::paintOverlay), nothing under them is painted again. At rest it asks for a frame 20
// times a second through Host::callLater, so the display clock stops in between; only the short moves after a pointer
// or a click run on the frame clock. It stands still in the lightest look, with Fewer animations or the computer's Reduce
// motion, while another app is in front, when hidden, and while OLED care has dimmed the picture.
#pragma once
#include <functional>

#include "arrange/frame_bars.h"
#include "core/ui/anim.h"

namespace fn::ui {

class SettingsMark : public WebButton {
 public:
  explicit SettingsMark(std::function<void()> onClick);
  void turn();                          // Host::callLater came due, or something that decides whether it moves changed
  bool moves() const;                   // it may move now
  double phase() const { return fPhi; }  // degrees of the outer moon since the start
  float tilt() const { return fTilt.to; }
  float shine() const { return fLight.to; }

  std::function<void(double)> later;    // set by AppCore: Host::callLater
  std::function<bool()> front;          // the app is in front and nobody has left it alone for long
  std::function<bool()> settingsOpen;
  std::function<double()> clock;        // seconds that always run on (tests set their own)

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override;

  static constexpr double kStep = 0.05;     // between two pictures at rest: the fastest moon goes a quarter of a point
  static constexpr double kDegrees = 15;    // the outer moon, a second

 private:
  void arm(double in);
  void aim();  // tilt, light and size go where they belong now
  double fPhi = 0, fLast = -1, fDue = -1;
  double fLap = -1;  // start of the quick round, frame clock
  double fNow = 0;   // frame clock of the picture shown
  bool fOpen = false;
  Tween fTilt, fLight, fNear;
};

}  // namespace fn::ui
