// Fortuan Native: the buttons of the top row and the transport bar whose picture moves (Ilja's picks, 25 Dec 2026,
// docs/native-ui/design-language.md "Moving buttons"). The rule behind all of them: they stand still, and move only when
// there is a reason: a snap, a note, a message, a change, the pointer.
// Cost: a move paints its own button, 30 times a second at most, and ends by itself; at rest there is no frame and no timer.
// The few that move "now and then" are asked by ArrangeScreen::nowAndThen, which waits on the platform's timer. With Fewer
// animations nothing moves, the states still show.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "core/ui/anim.h"
#include "core/ui/live_sign.h"

namespace fn::ui {

// a button with a short move. `fT` is how many seconds of it have gone by, -1 = it stands
class MovingButton : public WebButton {
 public:
  using WebButton::WebButton;
  inline static bool calm = false;  // Low latency mode acts: the moves that only decorate stay away
  bool running() const { return fLen > 0; }
  float ran() const { return fT; }
  bool tick(double now) override;
  void stilled() override { fLen = 0; fT = fStart = fDrawn = -1; }

 protected:
  bool run(double len, bool always = false);  // from its beginning; false = nothing may move
  virtual void ended() {}
  double fStep = 0.030;                       // seconds between two pictures (a little under a thirtieth)

 private:
  double fLen = 0, fStart = -1, fDrawn = -1;
  float fT = -1;
};

// Browser: a book slides out of the shelf while the Browser is open, and a little under the pointer
class ShelfButton : public WebButton {
 public:
  ShelfButton(std::string text, std::function<void()> click);
  std::function<bool()> isOpen;
  float out() const { return fOut.to; }
  std::string describe() const override { return fLabel->text().empty() ? "Browser" : fLabel->text(); }  // it shows no name unless the user gives it one
  void sync();  // the Browser may have opened or closed
  void hoverChanged() override { WebButton::hoverChanged(); sync(); }
  void laidOut() override { WebButton::laidOut(); sync(); }
  bool tick(double now) override;
  void stilled() override { fOut.end(); }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;

 private:
  Glide fOut;
  double fNow = 0;
};

// Archive: the lid lifts under the pointer; something goes in when a track or an automation is archived
class BoxButton : public MovingButton {
 public:
  explicit BoxButton(std::function<void()> click);
  void holds(size_t n);  // how many things are archived
  void hoverChanged() override;

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;
  void ended() override { fIn = false; }

 private:
  size_t fN = SIZE_MAX;
  bool fIn = false;  // it takes something in; false = the lid alone
};

// Snap: a piece jumps to the magnet at the moment something snaps. Fast, at the screen's own rate
class MagnetButton : public MovingButton {
 public:
  explicit MagnetButton(std::string text);
  static constexpr double kJump = 0.16;
  void snapped(double at);  // the place it holds to; the same place again is no new snap
  void letGo() { fAt = -1e18; }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;

 private:
  double fAt = -1e18;
};

// Time Machine: its hands run back when the song changes, under the pointer and when another version is picked in its window
class HistoryButton : public WebButton {
 public:
  explicit HistoryButton(std::function<void()> click);
  void turn();  // once round; asked again while it turns it goes on for one turn from there
  float left() const { return fLeft; }
  void hoverChanged() override { WebButton::hoverChanged(); if (hovered()) turn(); }
  bool tick(double now) override;
  void stilled() override { fLeft = 0; fLast = -1; }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;

 private:
  float fLeft = 0;  // turns still to go
  double fLast = -1;
};

// Messages: the bell rings once for an error. For what must not be missed (a song that
// could not be saved) it rings again every few seconds (nowAndThen), until the list is opened
class BellButton : public MovingButton {
 public:
  explicit BellButton(std::function<void()> click);
  static constexpr double kRing = 1.7;
  std::function<bool()> urgent;  // something that must not be missed has not been looked at
  void ring() { run(kRing, true); }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;
};

// The keyboard window: four white and three black keys, hollow. A key fills while its note is held
class KeysButton : public MovingButton {
 public:
  explicit KeysButton(std::function<void()> click);
  static uint32_t keyOf(int pitch);  // the bit of the key that stands for a note: 0 to 3 the white ones, 4 to 6 the black ones
  void hold(uint32_t keys);
  uint32_t shown() const { return fShown; }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;
  void ended() override { fShown = fHeld; }

 private:
  uint32_t fHeld = 0, fShown = 0;
};

// Low latency: a solid bolt. While the mode acts, two streaks pass it now and then
class BoltButton : public MovingButton {
 public:
  BoltButton(std::string text, std::function<void()> click);
  static constexpr double kPass = 0.9;
  void pass() { run(kPass, true); }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;
};

// Record automation: the line is the automation that plays now, as far as the last second and a half; while a control is
// written down the dot at its end becomes a red pen
class CurveButton : public WebButton {
 public:
  CurveButton(std::string text, std::function<void()> click);
  static constexpr int kN = 25;           // one place a point
  static constexpr double kStep = 0.064;  // seconds between two of them
  void heard(double now, double v, bool writing);  // the value now, 0..1; below 0 = nothing plays
  void rest();                                     // another song: the line it has without one
  bool writing() const { return fPen; }
  const std::vector<float>& line() const { return fY; }

 protected:
  void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const override;

 private:
  std::vector<float> fY;
  double fLast = -1;
  bool fPen = false;
};

// the assistant's axolotl, `t` seconds into its move (a blink, a look to both sides, its gills wave); -1 = it stands
inline constexpr double kAxolotlMove = 2.8;
void drawAxolotl(SkCanvas* c, const SkRect& r, SkColor ink, float t);

// The Mixer's three sliders on a field 28 wide and 24 high: y = where each cap stands (6 = up, 18 = down), as the Mixer's
// faders do. bend 0 = three rails; 1 = the three run together into one stream, and the caps are drops in it. grip 0 = rings;
// 1 = solid fader caps over a mark at 0 dB (under the pointer).
struct SlidersPose {
  static constexpr float kUp = 5.5f, kDown = 18.5f, kWide = 28;
  float y[3] = {10.3f, 10.3f, 10.3f};
  float bend = 0, grip = 0;
  static float at(float pos) { return kDown + (kUp - kDown) * pos; }  // pos 0..1 on the fader's scale
};
enum class SlidersMove { None, Open, Close };
double slidersLength(SlidersMove m);
SlidersPose slidersAt(SlidersMove m, float t, const float (&rest)[3]);  // t = seconds into the move; rest = the y they stand at
void drawSliders(SkCanvas* c, const SkRect& r, const SlidersPose& p, SkColor ink);

// "T+" at k = 0, a moon that goes round its planet at k = 1. In between the T becomes the planet and the + flies off as the
// moon. at = the middle, r = the planet's radius, turn = how far round the moon is, plus = where the + stands at rest.
struct TimeSign {
  SkPoint at, plus;
  float r = 4.4f, size = 9.5f;  // size: of the letters
};
void drawTimeSign(SkCanvas* c, const Ctx& x, const TimeSign& s, float k, float turn, SkColor amber, SkColor planet);

}  // namespace fn::ui
