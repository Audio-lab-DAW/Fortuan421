// Fortuan Native (task NUI stage 9): the Modulators tab, opened by a device's Map button.
// A track's modulators are the page's t.mods = [{id, type: lfo|rnd|steps|env|side, p:{...}, routes:[{pid, d}]}];
// a route's pid names a knob: 'f:<track>:<fx id>:<key>' (an effect) or 'i:<track>:<key>' (the instrument).
// One tab per modulator, its picture and dials, its routes with a depth dial each, "Map to a knob" for the device that
// opened the tab. Changes go out as the whole new t.mods (write).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "value.h"

namespace fn::dev {

class ModPicture : public ui::View {
 public:
  ModPicture() { cursor = Cursor::SizeV; width(180).height(112); useOverlay(); }
  inline static bool orbit = true;           // Settings > Look > LFO orbit
  void follow(double beat, double bpm);      // the song is here: the dot of an LFO that follows it moves
  fm::Value mod;
  std::function<void(int step, double v)> onStep;  // Steps: click / drag sets a step
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOverlay(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "modulator picture"; }
  double phase() const { return fPhase; }    // 0..1, or -1 = none is shown

 private:
  double fPhase = -1, fBpm = 120;
  bool fDrag = false;
};

class ModulatorsView : public ui::View {
 public:
  ModulatorsView();
  // the track's mods; focus = the device whose Map button opened the tab (its knobs are offered for mapping)
  void set(const fm::Value& mods, const std::string& trackId, const DeviceDef* focusDef, const std::string& focusId);
  void select(int i);
  int selected() const { return fSel; }
  ModPicture* picture() const { return fPic; }
  int count() const { return (int)fMods.size(); }
  const fm::Value& mods() const { return fMods; }
  std::string pidFor(const std::string& key) const;  // the route id of a knob of the focused device
  void addMod(const std::string& type);
  void addRoute(const std::string& key);   // a knob of the focused device
  void addPid(const std::string& pid);     // any knob of the track (song/knobs.h ids)
  void removePid(const std::string& pid);
  std::function<fm::Value()> tracks;       // the song's tracks: names of knobs, targets beyond the focused device, Sidechain sources
  static std::string modName(const fm::Value& mods, int i);                    // "LFO 1"
  static std::vector<std::pair<std::string, std::string>> types();             // id, name
  std::function<void(const fm::Value& mods)> write;
  std::function<void()> onClose;
  std::string describe() const override { return "modulators"; }

 private:
  void rebuild();
  void later();
  void wake(double now) override;
  void put(const fm::Value& mod);  // the selected modulator changed
  void setP(const std::string& k, fm::Value v);
  std::string knobName(const std::string& pid) const;
  std::vector<ui::MenuItem> targets();     // the knobs a modulator can move, the focused device first
  std::vector<ui::MenuItem> sources();     // the tracks a Sidechain can listen to
  fm::Value fMods;
  std::string fTrack, fFocusId;
  const DeviceDef* fFocus = nullptr;
  int fSel = 0;
  bool fDirty = false;
  ModPicture* fPic = nullptr;
  View *fTabs = nullptr, *fBody = nullptr;
};

}  // namespace fn::dev
