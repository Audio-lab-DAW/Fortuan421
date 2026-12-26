// Fortuan Native (Ilja, 22 Dec 2026): the transport bar's own buttons: the Mixer button in five looks, and Capture, whose
// face is the notes it holds. Flat, no light: they repaint only when a level moves by a point or a note comes in.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "arrange/live_icons.h"
#include "core/ui/anim.h"
#include "core/ui/live_sign.h"

namespace fn::ui {

// Settings > Look > Mixer button. The wheel on it turns the master up and down
class MixerButton : public WebButton {
 public:
  enum class Look { Sliders, Faders, Bars, Line, Volume };
  static constexpr int kGroups = 4;  // the song's tracks in four groups, in their order: one fader or bar each
  MixerButton(ArrangeScreen* s, std::function<void()> click);
  Look look = Look::Sliders;
  static Look lookOf(const std::string& id);
  void setLook(Look l);  // the levels start again: each look has its own scale
  bool small = false;     // a narrow window: the picture alone
  float room() const { return room(small); }  // the width it wants
  float room(bool narrow) const;
  void levels(const std::vector<song::Meter>& tracks, float l, float r);  // 30 a second while something sounds
  int level(int side) const { return fLr[side]; }  // Line: 0..88, Sliders: 0..32
  bool scroll(const ScrollEvent& e, SkPoint) override;
  void wake(double) override;
  // A key under the finger (Ilja, 26 Dec 2026): under the pointer it stands up from its place and the rings turn into fader
  // caps; pressed, it is down at once.
  static constexpr float kLift = 1.5f;
  float grip() const { return fGrip.to; }
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override;
  void paint(SkCanvas* c, const Ctx& x) override;
  // Sliders (Ilja's pick M7, 25 Dec 2026): they stand where the Mixer's faders stand, and stay there (Ilja, 26 Dec 2026).
  // They move once when the Mixer opens; when it closes they run together into one stream and come out of it again.
  void windowMoved(bool open);
  void faders(const float (&pos)[3]);  // 0..1 on the fader's scale, one for each third of the tracks
  SlidersMove move() const { return fMove; }
  SlidersPose pose() const;

 private:
  void face(SkCanvas* c, const Ctx& x);  // the key's face and what is on it
  void begin(SlidersMove m);
  bool stepSliders(double now);  // true = goes on
  SkRect slidersBox() const;
  SlidersMove fMove = SlidersMove::None;
  double fMoveAt = -1, fDrawn = -1;  // fMoveAt < 0 = from its first frame
  float fT = 0, fRest[3] = {10.3f, 10.3f, 10.3f};
  Glide fGrip;
  double fNow = 0;
  ArrangeScreen* fS;
  int fPx[kGroups] = {0, 0, 0, 0}, fLr[2] = {0, 0};  // heights in points of 16, the master in half points of kLine
};

struct BarNote { double a, b; int p; };  // seconds of playing time, MIDI note

class CaptureButton : public WebButton {
 public:
  explicit CaptureButton(std::function<void()> click);
  // the phrase waiting to be captured; held = a key is still down, so it grows
  std::function<std::vector<BarNote>(bool* held)> read;
  // what Capture keeps the sound of, and the input's highest level since the last look (asked for only while it keeps the input)
  enum Keeps { NoSound, Mix, Input };
  std::function<Keeps()> keeps;
  std::function<float()> inputPeak;
  void refresh();
  void mixLevel(float peak) { if (peak >= kHeard && keeps && keeps() == Mix) came(); }  // the master's level, as the meters bring it
  void listen();                                                                        // another choice of what is kept
  int count() const { return (int)fNotes.size(); }
  void paint(SkCanvas* c, const Ctx& x) override;
  void wake(double) override { refresh(); fListens = false; listen(); }
  void stilled() override { fListens = fTurns = false; fRun.rest(); }
  bool tick(double now) override;  // its reel turns only while a key is held or sound comes in (Ilja, 25 Dec 2026)
  double turned() const { return fRun.turned(); }
  bool turns() const { return fTurns; }
  std::shared_ptr<bool> alive = std::make_shared<bool>(true);

 private:
  static constexpr float kSignH = 15;
  static constexpr float kHeard = 0.002f;  // -54 dBFS: quieter is no stretch of sound either (midiwin::SoundBuffer::parts)
  static constexpr double kLast = 0.4;     // a short note still shows, and the reel does not stutter between two looks
  void came() { fCame = true; if (!fTurns) { fTurns = true; animate(); } }
  SkRect signBox() const;
  std::vector<BarNote> fNotes;
  SignRun fRun;
  double fUntil = 0;
  bool fCame = false, fTurns = false, fListens = false;
};

}  // namespace fn::ui
