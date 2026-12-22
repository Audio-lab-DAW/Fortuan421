// Fortuan Native: the master's loudness (the web app's #lufsB button and #lufsPop window).
//   - LoudModel: what 421Thalamus measured (short-term, momentary, gated integrated loudness, range, true peak maximum),
//     60 s of history at ten points a second, and the chosen target. One per arrangement screen, fed by its meter step.
//   - LoudButton: right of the Mixer button: small stereo meter, the last 30 s, the short-term number in the target's colour.
//   - LoudWindow: the read-outs, the history, the target and Reset; pinned it is small see-through glass that stays open.
// Drawing rules (docs/perf/cpu-rules.md): no timers. The button is redrawn at most four times a second and only when what
// it shows changed, the window's graph ten times a second and only while sound comes in.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "song/engine.h"

namespace fn::ui {

struct LoudTarget {
  const char *id, *name;
  float lufs, dbtp;
};
const std::vector<LoudTarget>& loudTargets();
std::string loudNumber(float lufs);  // "−14.2", "–" when there is no sound

class LoudWindow;

class LoudModel {
 public:
  static constexpr int kN = 600;  // 60 s at ten a second
  struct Pt { float m = -120, s = -120; };

  float M = -120, S = -120, I = -70, lra = 0, tpMax = 0;  // LUFS, LU, linear
  float pk[2] = {0, 0}, hold[2] = {-90, -90};             // the button's meter: peak (linear) and held peak (dB)
  int count() const { return fCount; }
  const Pt& at(int i, int of) const { return fRing[(size_t)((fHead - of + i + kN * 2) % kN)]; }  // i-th of the newest `of`

  inline static bool settle = true;  // Settings > Look > Plus-minus on the integrated loudness
  float plusMinus() const { return fPm; }  // LU the integrated loudness could still move, -1 = too little heard yet
  const LoudTarget& target() const;
  void setTarget(const std::string& id);
  std::function<void(const std::string&)> onTarget;  // the choice is kept (AppCore: prefs)
  std::function<void()> onReset;                     // the engine starts the integrated measurement again

  void step(double now, const song::Meter* master, bool playing);  // the arrangement's meter step (30 a second)
  void reset();   // integrated loudness, range, peak maximum and history start again
  std::vector<MenuItem> targetMenu();

  View* button = nullptr;       // set and cleared by the views themselves
  LoudWindow* window = nullptr;
  std::shared_ptr<bool> alive = std::make_shared<bool>(true);  // the arrangement can go before the bar with the button

 private:
  void push(float m, float s);
  void reckon();                // plusMinus()
  std::vector<uint32_t> fBlocks = std::vector<uint32_t>(800);  // how many momentary readings of each 0.1 LU from -70 up, since the reset
  float fPm = -1;
  double fPmAt = -1;
  std::string look() const;     // what the button shows, as text: redrawn when it differs
  std::vector<Pt> fRing = std::vector<Pt>(kN);
  int fHead = 0, fCount = 0;
  std::string fTarget = "spot", fLook;
  double fPushAt = -1, fButtonAt = -1, fHoldAt[2] = {0, 0};
};

// the loudness history drawn into r: `secs` of it, lo..hi LUFS. full = grid, numbers, momentary and integrated lines
void drawLoudHistory(SkCanvas* c, const Ctx& x, const LoudModel& m, const SkRect& r, float secs, float lo, float hi, bool full);

class LoudButton : public WebButton {
 public:
  LoudButton(LoudModel& m, std::function<void()> onClick);
  ~LoudButton() override;
  bool compact = false;  // a narrow window: the meter and the number only
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "Master loudness"; }

 private:
  LoudModel& fM;
  std::weak_ptr<bool> fAlive;
};

class LoudWindow : public View {
 public:
  LoudWindow(LoudModel& m, bool pinned, std::function<void()> onSpectrum);
  ~LoudWindow() override;
  bool pinned() const { return fPinned; }
  void sample();   // a new point in the history
  void numbers();  // the read-outs or the target changed
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag by the title or the read-outs
  std::string describe() const override { return "Master loudness window"; }
  float cornerRadius() const override { return 12; }
  std::string message() const;
  SkRect graphRect() const;

  // opens it over `anchor` (above it, inside the window), or closes the open one
  static void toggle(Window& w, LoudModel& m, View* anchor, std::function<void()> onSpectrum);

 private:
  void pin(bool on);
  LoudModel& fM;
  std::weak_ptr<bool> fAlive;
  bool fPinned, fDrag = false;
  SkPoint fGrab{0, 0};
  std::function<void()> fSpectrum;
  Label *fHead = nullptr, *fText = nullptr;
  Button* fTarget = nullptr;
  std::string fShown;
};

}  // namespace fn::ui
