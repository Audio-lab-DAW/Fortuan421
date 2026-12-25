// Fortuan Native: the Gain and the Mix in the corner of every device (Ilja, 25 Dec 2026; docs/native-ui/devices.md, "Gain, Mix and
// the level of every device"). Two numbers in a dark box that follows the bent line round the controls, the device's level as a line
// under the Gain. Drag up or down, double-click = as it was, right click = the card with the rest: Match level, what part of the sound
// the effect touches, Difference, Compare, Set back.
#pragma once

#include <functional>
#include <string>

#include "core/ui/anim.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"

namespace fn::dev {
struct DeviceHost;
class DevicePanel;

// what the engine tells of a device's level while it is in sight (song::Engine::DeviceLevel)
struct LevelNow { float peak = 0, louder = 0, in = -120, out = -120; };  // peak: 0..1 and over; louder, in, out: dB
float levelPlace(float peak);  // a peak on the level line, 0..1

class CornerValue : public ui::ValueView {
 public:
  CornerValue(const ParamDef& q, std::string name, float w, bool line);
  double real() const;
  void setReal(double v) { setValue((float)fQ.toNorm(v)); }
  double db() const { return real(); }
  bool held() const { return fDragging; }
  const ParamDef& def() const { return fQ; }
  void setMarks(const ui::DialLook& l);
  const ui::DialLook& marks() const { return fMarks; }
  void setLevel(float peak);
  float level() const { return fLevel; }
  float fillShown() const { return fFill.at(now()); }  // tests: how much of the faint fill shows
  std::function<void()> onPress, onLetGo;
  std::function<void(SkPoint)> onMenu;
  std::string describe() const override { return "device " + fName; }
  std::string hintAt(SkPoint) const override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void wake(double now) override;
  void hoverChanged() override { invalidate(); }
  void valueChanged() override { invalidate(); }

 private:
  float shown() const { return fMarks.lane && fMarks.on && !fDragging ? fMarks.v : fV; }
  void fill(bool on);
  SkRect line() const;
  ParamDef fQ;
  std::string fName;
  bool fLine, fHot = false, fTurnFill = false;
  float fLevel = 0;
  double fTold = 0;
  ui::DialLook fMarks;
  ui::Tween fFill;
};

class DeviceCorner : public ui::View {
 public:
  static constexpr float kH = 22;
  static float widest(const DeviceDef& d);  // with the mark for a big jump
  DeviceCorner(const DeviceDef& d, bool bent);
  CornerValue* gain() const { return fGain; }
  CornerValue* mix() const { return fMix; }  // null: the device has a balance of its own, or is no effect
  void setLevel(const LevelNow& l);
  bool jumps() const;                        // the amber number shows: the device adds more than 6 dB
  std::function<void()> onMatch;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "device corner"; }

 private:
  class Jump;
  bool fBent;
  Jump* fJump = nullptr;
  CornerValue *fGain = nullptr, *fMix = nullptr;
};

// what the effect touches: low to high from left to right, left over the middle to right from top to bottom. The part it works on is
// lit and says "Effect", the rest is dark and says "Untouched". Dragging moves the nearer cut.
class TouchPicture : public ui::View {
 public:
  explicit TouchPicture(SkColor color);
  void set(int part, double lo, double hi);
  std::function<void(bool high, double hz, int phase)> onCut;  // phase 0 taken, 1 moved, 2 let go
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "what the effect touches"; }
  std::string hintAt(SkPoint) const override;

 private:
  float at(double hz) const;
  SkColor fColor;
  int fPart = 0, fDrag = -1;
  double fLo = 20, fHi = 20000;
};
std::string touchText(const DeviceState& s, const DeviceDef& d);  // the same in one sentence

// the card of the right click. It looks its device up each time, so it stays right when the chain is made anew
class CornerCard : public ui::Box {
 public:
  static CornerCard* open(DevicePanel& p, DeviceHost* host, SkRect corner);  // over the numbers (window points)
  CornerCard(DevicePanel& p, DeviceHost* host);
  const std::string& deviceId() const { return fId; }
  void sync();                          // after any change of the device
  void setLevel(const LevelNow& l);
  TouchPicture* picture() const { return fPic; }
  ui::Slider* slider(const std::string& k) const;
  ui::Button* button(const std::string& what) const;  // "match", "diff", "compare", "auto", "back"
  SkPoint part(const std::string& v) const;  // where that part of Works on is pressed, window points
  const std::string& says() const { return fSays->text(); }

 private:
  DevicePanel* who() const;
  void addSlider(View* to, const ParamDef* q, const char* name);
  void put(const std::string& k, double v);
  DeviceHost* fHost;
  std::string fId;
  bool fSyncing = false;
  std::vector<std::pair<std::string, ui::Slider*>> fSliders;
  std::vector<std::pair<std::string, ui::Button*>> fButtons;
  TouchPicture* fPic = nullptr;
  class ChoiceStrip* fPart = nullptr;
  ui::Label *fSays = nullptr, *fLouder = nullptr;
  class Bars;
  Bars* fBars = nullptr;
};

}  // namespace fn::dev
