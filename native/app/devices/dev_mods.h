// Fortuan Native: a device's own modulators, inside its frame between the side rail and the picture (the rail's
// button with the dot and the arrow). Slots in columns of three with the wave, the name, a map button and a bin;
// a click opens the slot's controls beside them; the empty slots add one.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/mods.h"
#include "devices/panel.h"

namespace fn::dev {

class DeviceMods : public ui::View {
 public:
  explicit DeviceMods(DevicePanel* panel, DeviceHost* host);
  void sync();  // the track's modulators as the song has them now
  void setBeat(double beat);  // the waves move with the song (called at most 30 times a second)
  bool updateLooks(bool moving);  // the open one's own dials: what moves them; true: one of them goes on moving
  int count() const { return (int)fMine.size(); }
  const std::string& opened() const { return fOpened; }  // the modulator whose controls show, "" = none
  void open(const std::string& modId);                   // again or "" = close
  void addMod(const std::string& type);
  void remove(const std::string& modId);
  void map(const std::string& modId, View* from);
  ModulatorsView* controls() const { return fEdit; }
  uint64_t wavesDrawn = 0;
  std::string describe() const override { return "device modulators"; }

 private:
  class Slot;
  void later();
  void wake(double now) override;
  void rebuild();
  void addMenu(View* from);
  int indexOf(const std::string& modId) const;  // in the track's list
  DevicePanel* fPanel;
  DeviceHost* fHost;
  fm::Value fMods;             // the track's whole list
  std::vector<int> fMine;      // this device's, their place in it
  std::vector<Slot*> fSlots;
  std::string fOpened, fMapping;
  ModulatorsView* fEdit = nullptr;
  double fBeat = 0;
  View *fGrid, *fBox;
  bool fDirty = false, fBuilt = false;
};

// While a modulator waits to be mapped: over the whole window, a line from its button to the pointer that snaps to the
// knob under it. A click there links it; a click elsewhere, right-click or Escape stops. The line is drawn over the
// finished picture, so following the pointer repaints nothing.
class ModMapper : public ui::View {
 public:
  struct Target { std::string pid; SkRect r; };
  ModMapper(SkRect from, SkColor color);
  std::function<std::vector<Target>()> targets;            // the knobs that show now, window coordinates
  std::function<bool(SkPoint)> passes;                     // a tab: usable while mapping
  std::function<void(const std::string& pid)> onDone;      // "" = stopped
  std::string describe() const override { return "map a modulator"; }
  bool canFocus() const override { return true; }
  bool hitSelf(SkPoint p) const override;
  void fitTo(SkSize space) override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOverlay(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  std::string snapped() const { return fOn; }

 private:
  void done(const std::string& pid);
  void aim(SkPoint p);
  SkRect fFrom, fSnap = SkRect::MakeEmpty();
  SkColor fCol;
  SkPoint fAt;
  std::string fOn;
  bool fDone = false;
};

}  // namespace fn::dev
