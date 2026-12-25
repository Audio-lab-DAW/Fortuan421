// Fortuan Native: the Settings button at the left end of the transport bar is the logo's pill (Ilja, 23 Dec 2026): the solid
// pill with the wave cut out of it is the whole button, with no button face around it. arrange/fortuan_logo.h draws it;
// docs/brand/README.md has the logo's other versions.
// The pill stands at the far left. Under the pointer it goes a little to the right and the logo's end line comes out on its
// right, in gold. While
// Settings is open it stays so, and goes back when Settings closes, however it was closed. A press makes it a little smaller.
// Cost: nothing while it stands still (no frame; ArrangeScreen::nowAndThen waits on the platform for the soft wave). It is an overlay (View::paintOverlay), so the short moves paint
// nothing under it, and it moves inside its own fixed room: its neighbours in the bar never move. With Fewer animations, the
// lightest look or the computer's Reduce motion the states change at once; behind another app it does not move either.
#pragma once
#include <functional>

#include "arrange/frame_bars.h"
#include "core/ui/anim.h"
#include "core/ui/live_sign.h"

namespace fn::ui {

class SettingsMark : public WebButton {
 public:
  explicit SettingsMark(std::function<void()> onClick);
  void turn();                           // something that decides whether it may move changed
  bool moves() const;                    // it may move now
  float lift() const { return fHover.to; }   // 1 under the pointer and while Settings is open: the line is out
  float squeeze() const { return fPress.to; }  // 1 while pressed
  // The wave runs through the pill like sound while the pointer is on it, and softly for a moment now and then (Ilja, 25 Dec 2026)
  void stir();
  bool waves() const { return fWaves; }
  static constexpr double kStir = 2.4;   // seconds of the soft one
  bool moving() const { return fPend || fHover.running(fNow) || fPress.running(fNow); }

  std::function<bool()> front;           // the app is in front and nobody has left it alone for long
  std::function<bool()> settingsOpen;    // the Settings window is open
  // Low latency mode (Ilja, 23 Dec 2026): a blue dot at the pill's corner. 0 = off, 1 = on Auto and waiting, 2 = it acts now
  std::function<int()> lowLatency;

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override;
  void laidOut() override;               // a window opened or closed: Settings may be one of them

  static constexpr float kWidth = 38;    // its room in the bar: the pill, and the line beside it

 private:
  void go(Tween& w, float to, double d);
  void aim();        // out under the pointer or while Settings is open, else back
  bool fOpen = false;
  double fStamp = 0; // the window's clock when something started before a frame came
  bool fPend = false;
  double fNow = 0;   // frame clock of the picture shown
  Tween fHover, fPress;
  float running() const;                 // how much the wave runs at fNow
  bool fWaves = false, fSoft = false;
  double fSoftAt = -1;
  Tween fRun;                            // 1 under the pointer
  SignRun fPhase;
};

}  // namespace fn::ui
