// Fortuan Native: the Settings button at the left end of the transport bar is the logo (Ilja, 23 Dec 2026): the cartouche,
// a solid pill with a wave cut out of it and the end line on its right. The wave doubles its pitch at each third and gets
// quieter as it rises (4 : 2 : 1 twice over). arrange/fortuan_logo.h draws it; docs/brand/README.md has its other versions.
// It moves only under the pointer and when pressed: the pointer draws the wave again from left to right, brightens the pill
// and pushes the end line out in gold; a press squeezes the mark, the release draws the wave once more.
// Cost: nothing while it stands still (no timer, no frame). The mark is an overlay (View::paintOverlay), so the short moves
// paint nothing under it. With Fewer animations, the lightest look or the computer's Reduce motion the states change at
// once and the wave is not drawn again; behind another app it does not move either.
#pragma once
#include <functional>

#include "arrange/frame_bars.h"
#include "core/ui/anim.h"

namespace fn::ui {

class SettingsMark : public WebButton {
 public:
  explicit SettingsMark(std::function<void()> onClick);
  void turn();                           // something that decides whether it may move changed
  bool moves() const;                    // it may move now
  float lift() const { return fHover.to; }   // 1 under the pointer
  float squeeze() const { return fPress.to; }  // 1 while pressed
  bool drawing() const { return fRun >= 0; }   // the wave is being drawn again

  std::function<bool()> front;           // the app is in front and nobody has left it alone for long

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override;

  static constexpr double kRun = 0.7;    // seconds the wave takes from left to right

 private:
  void go(Tween& w, float to, double d, bool wave);
  double fRun = -1;  // start of the wave's drawing, frame clock
  double fStamp = 0; // the window's clock when something started before a frame came
  bool fPend = false;
  double fNow = 0;   // frame clock of the picture shown
  Tween fHover, fPress;
};

}  // namespace fn::ui
