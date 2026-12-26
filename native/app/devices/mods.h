// Fortuan Native (task NUI stage 9): the Modulators tab, opened by a device's Map button.
// A track's modulators are the page's t.mods = [{id, type: lfo|rnd|steps|env|side|vmap|sigil|tide|weather|web|morph, p:{...}, routes:[{pid, d}]}];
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
#include "devices/morph.h"
#include "devices/sigil.h"
#include "devices/tide_mod.h"
#include "devices/vector_map.h"
#include "devices/weather.h"
#include "devices/web.h"

namespace fn::dev {

fm::Value newModulator(const std::string& type);  // a fresh one that moves nothing yet: lfo, rnd, steps, env, side

class ModPicture : public ui::View {
 public:
  ModPicture() { screen = true; cursor = Cursor::SizeV; width(180).height(112); useOverlay(); }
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
  void waves(SkCanvas* c, const SkRect& r, SkColor col) const;
  double fPhase = -1, fBpm = 120;
  bool fDrag = false;
};

class ModulatorsView : public ui::View {
 public:
  explicit ModulatorsView(bool inDevice = false);  // inDevice: one modulator's controls, beside its slot (dev_mods.h)
  // the track's mods; focus = the device whose Map button opened the tab (its knobs are offered for mapping)
  void set(const fm::Value& mods, const std::string& trackId, const DeviceDef* focusDef, const std::string& focusId);
  void select(int i);
  int selected() const { return fSel; }
  ModPicture* picture() const { return fPic; }
  int count() const { return (int)fMods.size(); }
  const fm::Value& mods() const { return fMods; }
  std::string pidFor(const std::string& key) const;  // the route id of a knob of the focused device
  void addMod(const std::string& type);  // it belongs to the focused device
  void removeSelected();
  void copySelected(const char* how);      // a second one that follows it with one difference: later, up (upside down), fast
  std::function<void(const std::string& id)> onCopy;  // the new one, before it is written
  bool toPitch() const;                    // it moves a pitch: In key has something to do
  double noteHeld(const std::string& key) const;       // the note length a dial is held to, in beats; 0 = none
  void setNote(const ParamDef& q, double beats);  // a time to a note length (note_lengths.h); 0 = the number stays
  static fm::Value modNew(const std::string& type, const std::string& device);
  static SkColor colorOf(const fm::Value& mod);
  // the device a modulator shows in: its own, else the one of the first knob it moves, else the track's first
  static std::string deviceOf(const fm::Value& track, const fm::Value& mod);
  void setTime(double beat, double sec);  // the song plays and is here: the picture of a Vector Map or a Sigil moves with it
  VectorField* field() const { return fField; }  // of a Vector Map that shows, else null
  SigilField* sigil() const { return fSigil; }   // of a Sigil that shows, else null
  TideField* tide() const { return fTide; }      // of a Tide that shows, else null
  WeatherField* weather() const { return fWeather; }  // of a Weather that shows, else null
  WebField* web() const { return fWeb; }          // of a Web that shows, else null
  MorphField* morph() const { return fMorph; }    // of a Morph pad that shows, else null
  static bool wide(const fm::Value& mod);        // its controls need more room
  // its own dials are knobs too (song/mod_dials.h): what they draw, the hand on one (2 = its lane takes it), right click
  std::function<ui::DialLook(const std::string& pid)> lookOf;
  std::function<int(const std::string& pid, double n, int phase)> touch;
  std::function<void(const std::string& mod)> rainNotes;               // a Weather's drops as a clip; empty where a track takes no notes
  std::function<bool(const std::vector<std::string>& pids)> pullKnobs;  // the hand moves these together from now on; true: they are recorded
  std::function<void(const char* label, const std::function<fm::Value(const fm::Value& tracks, int track)>& f)> editTrack;  // the track as f gives it back, one step to undo (null: nothing)
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  std::function<void(const std::string& pid, SkPoint at, std::vector<ui::MenuItem> more)> knobMenu;
  void updateLooks(bool moving);
  bool dialsMove() const { return fMove; }       // after updateLooks: one that shows is moved by something
  void eachDial(const std::function<void(const std::string& pid, const ui::View*)>& f) const;
  ui::Dial* dial(const std::string& key) const;
  std::function<void(View* button)> onMap;  // inDevice: click a knob to link it
  bool mapping = false;
  void addRoute(const std::string& key);   // a knob of the focused device
  void addPid(const std::string& pid);     // any knob of the track (song/knobs.h ids)
  void removePid(const std::string& pid);
  std::function<fm::Value()> tracks;       // the song's tracks: names of knobs, targets beyond the focused device, Sidechain sources
  static std::string modName(const fm::Value& mods, int i);                    // "LFO 1"
  static std::vector<std::pair<std::string, std::string>> types(bool pad = false);  // id, name; pad: also the Morph pad, which no knob is linked to by hand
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
  VectorField* fField = nullptr;
  std::vector<DepthBar*> fDepths;          // a Vector Map's outputs
  void buildVector();
  void vectorNow();
  void buildSigil();
  void sigilNow();
  void buildTide();                        // mods_tide.cpp
  void tideNow();
  std::vector<ui::MenuItem> noteItems(const std::string& key);
  void wire(ui::Dial* d, const std::string& key, std::function<void(float)> change);  // the dial of that key: also a knob
  void wire(DepthBar* b, const std::string& key, std::function<void(float)> change);
  std::string dialPid(const std::string& key) const;
  SigilField* fSigil = nullptr;
  TideField* fTide = nullptr;
  // devices/mods_move.cpp
  struct Choice { std::string name, tip; std::function<void()> run; bool on; };
  struct Tab { const char *id, *name, *tip; };
  struct DialTip { const char *key, *word, *tip; };  // word: null = the knob's own name
  struct Side;
  void buildWeather();
  void weatherNow();
  void setRoute(size_t i, const char* k, fm::Value v);
  void pull(const std::vector<std::pair<std::string, double>>& to, int phase);  // the hand in a picture moves these dials to these values
  WeatherField* fWeather = nullptr;
  void buildWeb();
  void webNow();
  WebField* fWeb = nullptr;
  void buildMorph();
  void morphNow();                         // where the finger is heard
  MorphField* fMorph = nullptr;
  bool fPulls = false;                     // the hand on a knot is recorded
  char fDraw = 0;                          // the shape of a Sigil that is drawn on
  std::vector<std::pair<std::string, ui::Dial*>> fKnobs;
  std::vector<std::pair<std::string, DepthBar*>> fBars;
  bool fMove = false;
  bool fIn = false;
  View *fTabs = nullptr, *fBody = nullptr, *fRoutes = nullptr;
};

}  // namespace fn::dev
