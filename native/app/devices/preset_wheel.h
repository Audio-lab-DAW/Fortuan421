// Fortuan Native: the preset wheel, opened with a click on a device's preset name. A cross of two wheels: the presets of a
// group up and down, the groups left and right, both endless.
// Ilja's rules (19 Dec 2026): Up / Down load each preset at once, so it is heard while the song plays; Left / Right change
// the group and load nothing; the mouse wheel and the arrows on the wheel only browse; a click on a row loads it, on the
// middle row it also closes. Enter keeps the highlighted one, Esc puts the sound from before back, a click outside keeps
// what plays. Everything loaded in one visit is one undo step.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/view.h"
#include "devices/panel.h"

namespace fn::dev {

class PresetWheel : public ui::View {
 public:
  PresetWheel(DevicePanel& p, DeviceHost* host);
  ~PresetWheel() override;
  // opens it with the middle row over `box` (window points); null = the device has no presets
  static PresetWheel* open(DevicePanel& p, DeviceHost* host, SkRect box);

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool tick(double now) override;
  void wake(double now) override;
  void hoverChanged() override;
  std::string describe() const override { return "preset wheel"; }
  std::string hintAt(SkPoint) const override;

  const std::string& group() const { return fG[(size_t)fGi].name; }
  int highlighted() const { return fG[(size_t)fGi].at[(size_t)fPi]; }  // its place in the device's list
  enum Part { None, Up, Down, Left, Right, Close, Save, More, Group, Row };
  SkRect rect(Part p, int rel = 0) const;  // rel: rows and groups away from the middle

 private:
  struct Hit { Part part = None; int rel = 0; bool operator==(const Hit& o) const { return part == o.part && rel == o.rel; } };
  Hit hitAt(SkPoint p) const;
  int before(int n) const;  // how many rows show above and below the middle one
  int after(int n) const;
  void turn(int d, bool groups);
  void load();
  void revert();
  void close();
  DevicePanel* panel() const;  // null once another track or device stands there
  void act(Hit h);

  DeviceHost* fHost;
  std::weak_ptr<int> fLife;  // the host is still there
  std::string fId, fTrack, fType;
  std::vector<PresetGroup> fG;
  int fGi = 0, fPi = 0, fRows = 7;
  bool fUntouched = false;   // no preset plays and nothing was turned: the first Up / Down starts at the first one
  bool fOwn = false;         // it comes from one of the user's own presets: "..." offers Rename and Delete
  bool fPressed = false, fLoaded = false, fPending = false;
  fm::Value fWas;            // the device as it was
  DeviceState fWasState;
  ui::Tween fMoveY, fMoveX;  // in rows / groups, runs to 0
  Hit fHot, fDown;
  float fAcc = 0;
};

}  // namespace fn::dev
