// Fortuan Native (Ilja, 26 Dec 2026): the small mixer that stands over the transport bar's Mixer button while the pointer is
// there: the three faders the button's sliders stand for, to be moved without opening the Mixer. Only while the Mixer is closed.
#pragma once
#include <string>

#include "core/ui/anim.h"
#include "core/ui/view.h"

namespace fn::ui {

class ArrangeScreen;

class MiniMixer : public View {
 public:
  MiniMixer(ArrangeScreen* s, View* button);
  void button(bool over);  // the pointer came to the button, or left it
  void drop();             // gone at once: the Mixer opens, or another window comes from the button
  bool shown() const { return !hidden() && fUp.to > 0; }
  void faders();           // a fader moved: painted again if one of these did
  void levels();           // 30 a second while something sounds
  SkPoint cap(int i) const;  // the middle of fader i's cap, local points
  static constexpr float kFaderH = 64;

  void hoverChanged() override;
  bool tick(double now) override;
  void wake(double now) override;
  void stilled() override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override { return column(p) < 0 ? Cursor::Arrow : Cursor::SizeV; }
  std::string hintAt(SkPoint) const override { return "Drag: volume · Double-click: 0 dB · Shift: in small steps"; }
  std::string describe() const override { return "small mixer"; }
  void covers(std::vector<SkRRect>& out) const override;
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  void come();
  void leave();     // unless the pointer is on it or a fader is held
  void letGo();     // the fader in the hand is written
  void show(float to, double sec);
  int column(SkPoint p) const;
  std::string pid(int i) const;
  double gain(int i) const;  // as it is heard: automation and a move that is not in the song yet count
  void set(int i, float pos);
  ArrangeScreen* fS;
  View* fButton;
  std::string fTip;          // the button's own, put away while this stands where it would come up
  Glide fUp;
  double fNow = 0;
  int fCount = 3, fHot = -1, fHeld = -1, fLv[3] = {0, 0, 0};
  std::string fHeldPid;
  int fHeldTrack = -1;
  float fY0 = 0, fPos0 = 0, fDrawn[3] = {-1, -1, -1};
};

}  // namespace fn::ui
