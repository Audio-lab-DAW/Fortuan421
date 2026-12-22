// Fortuan Native (task NUI stage 9): the devices dock under the arrangement. One track's device chain (instrument, then
// effects, then "+ Add effect"), and the browser drawer that slides up from behind the devices for live add.
// The dock reads the song value and writes whole track keys ("inst", "fx") through write(); small value moves go to the
// engine through params() as 'params' entries, so turning a dial never loads a new scene.
#pragma once
#include <functional>
#include <memory>
#include <vector>
#include <string>

#include "devices/browser.h"
#include "devices/mods.h"
#include "devices/own_presets.h"
#include "devices/panel.h"
#include "devices/track_strip.h"
#include "value.h"

namespace fn::dev {

class DevicesDock : public ui::View {
 public:
  DevicesDock();
  // the song's tracks array (the song value's "tracks"); call again after any change made elsewhere
  void setTracks(const fm::Value& tracks);
  void setTrack(int i);  // which track's devices show
  int track() const { return fTrack; }
  std::string trackId() const;
  void openBrowser(bool inst);
  void closeBrowser();
  // "+ Instrument": the browser opens to choose one; `made` runs with the choice, closing it without one adds nothing.
  // `done` runs first in both cases (the app hides the dock again if it was hidden).
  void chooseInstrument(std::function<void(const DeviceDef&)> made, std::function<void()> done = {});
  bool choosing() const { return (bool)fChosen; }
  // the Modulators tab (a device's Map button): the track's modulators, mapping offered for that device's knobs
  void openModulators(const std::string& deviceId);
  void closeModulators();
  bool modulatorsOpen() const { return !fMods->hidden(); }
  ModulatorsView* modulatorsView() const { return fMods; }
  bool browserOpen() const { return !fBrowser->hidden(); }
  // stage 9b: drawers of their own beside the device browser (Ilja 17 Dec, task BTS: Samples and Chord sets are not
  // browser modes). The app gives each page; a button in the dock's bar opens it. One drawer shows at a time.
  void addDrawer(const std::string& name, std::unique_ptr<ui::View> page, const std::string& tip = "");
  void openDrawer(const std::string& name);  // "" or an unknown name closes them
  void closeDrawers() { openDrawer(""); }
  std::string drawerOpen() const { return fDrawerOn; }
  ui::View* drawer(const std::string& name) const;
  void clearDrawers();  // the app's shutdown: pages go before the features they point into (Sample library)
  // stage 9b: the shown track's levels from the engine's meters (every frame is fine: unchanged values cost nothing);
  // analysis devices draw them
  void setLive(float l, float r, float corr, const std::vector<int8_t>* scope = nullptr);
  bool wantsLive() const;
  bool wantsNotes() const;  // an instrument's picture is on the screen that moves while it plays
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report = nullptr);  // once a frame while it does
  uint64_t liveSets = 0;
  DeviceChain* chain() const { return fChain; }
  void remove(const std::string& id);  // a device's bin button
  BrowserDrawer* browser() const { return fBrowser; }
  void gridEditor();  // opens the Grid's big editor for this track, or closes it
  void closeGrid();
  GridWindow* gridWindow() const { return fGridWin; }

  // out: a track key changes in the song (reload = the engine needs a new scene: devices added, removed, switched
  // on or off, a choice changed); params: live values for the engine ('params' list JSON)
  std::function<void(int track, const char* key, fm::Value v, bool reload)> write;
  std::function<void(const std::string& listJson)> params;
  std::function<void(const std::string& deviceId)> modulators;
  std::function<void(const std::string& pid, std::vector<ui::MenuItem>& items)> knobItems;  // MIDI learn's rows of a knob's menu
  // a knob by its id (song/knobs.h), n = 0..1: 0 press, 1 move, 2 release, 3 one step without a press. 0 = the dock sets the
  // engine and the song, 1 = the engine has it already (a modulated knob), 2 = its lane is being written, the song's value stays
  std::function<int(const std::string& pid, double n, int phase)> touch;
  std::function<ui::DialLook(const std::string& pid)> look;
  std::function<void(const std::string& pid)> showLane;
  std::function<void(const std::string& pid, bool off)> laneOff;
  std::function<void(int track, fm::Value mods, bool done)> mods;  // a modulator changed: heard at once, done = one undo step ends
  void updateLooks(double beat);  // every frame is fine: asks at most 30 times a second, only for dials that move
  std::function<void(const DeviceState& plugin)> openPlugin;  // a VST3 slot's Open button
  // task WLP: the track strip at the left: vol / pan live while dragging (commit = one undo step), other track keys
  // (trim, width, phase) as one step with a new scene, mute / solo, the record button
  std::function<void(int track, const char* key, double v, bool commit)> trackNum;
  std::function<void(int track, const char* key, fm::Value v)> trackKey;
  std::function<void(int track, char act)> trackAB;                      // the strip's A / B (Song::fxAB)
  std::function<void(int track, const char* key)> toggleTrack;
  std::function<void()> record;
  // the user's own presets: the text the prefs keep (own_presets.h), and asking for a name
  void setOwnPresets(const std::string& json);
  const OwnPresets& ownPresets() const { return fOwn; }
  std::function<void(const std::string& json)> saveOwn;
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  bool fxOff() const;  // the track's "FX off" (t.fxByp)
  std::function<std::vector<std::pair<std::string, std::string>>()> samples;   // the Sampler: the song's own audio (id, name)
  std::function<void(std::function<void(const std::string& id)>)> loadSample;  // and a file for it
  std::function<void(const std::string& trackId)> zones, tablesEditor;         // the Sampler's Zones, Wavetable's and Venom's Tables
  std::function<std::vector<std::pair<std::string, std::string>>()> tables;    // the song's own wavetables (number, name)
  void tablesChanged();  // a table has another name or shape: the instrument on show says so
  std::function<void(const std::string& trackId, int pitch, bool on)> hear;  // a click in an instrument's picture plays it
  TrackStrip* strip() const { return fStrip; }
  void devicesMenu();  // the "Devices" drop-down: browsers, drawers, which track
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  // right click: on an effect (Turn off, Copy, Paste after this, Duplicate, Delete), on the empty area (Add effect, Paste)
  std::vector<ui::MenuItem> effectMenu(const std::string& id);
  std::vector<ui::MenuItem> areaMenu();
  void knobSpots(std::vector<KnobSpot>& out) const override;
  uint64_t paramsSent = 0, writes = 0;

 private:
  int gridTrack() const;     // the track the big editor works on, -1 = its Grid is gone
  GridView* gridView() const;
  GridWindow* fGridWin = nullptr;
  std::string fGridOn;       // that track's id
  bool fAside = false;       // an edit of a track the dock does not show
  std::map<std::string, GridLook> fGridLooks;
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
  void rebuild();
  void changed(const DeviceState& s, const std::string& key);
  std::string pidOf(const std::string& id, const std::string& key) const;
  void looks();
  void knobMenu(const DeviceState& s, const std::string& key, SkPoint at);
  std::vector<std::string> fHeldKnobs;
  double fLookBeat = -1, fLookT = -1;
  void addDevice(const DeviceDef& d);
  void pickTrack();
  void browserHeight(float h);
  float browserRoom(bool withDevices) const;
  std::function<void(const DeviceDef&)> fChosen;
  std::function<void()> fAskDone;
  void fxOnOff();
  void editFx(const std::function<void(std::vector<fm::Value>&)>& f);  // the effects list changed: one step, a new scene
  OwnPresets fOwn;
  fm::Value deviceValue(const std::string& id) const;  // the device as the song holds it
  void ownSave(const DeviceState& s, const std::string& name);
  void ownApply(const std::string& id, const std::string& name);
  TrackStrip* fStrip = nullptr;
  View* fMain = nullptr;
  void put(const char* key, const fm::Value& v, bool reload);
  std::string shape() const;
  static std::vector<DeviceState> shownDevices(const fm::Value& t);  // ids and types of the shown devices
  void later();
 public:
  void flush();  // a waiting dial value goes into the song now
 private:
  struct Pending { bool on = false; int track = -1; std::string key; fm::Value v; } fPending;
  double fFlushAt = 0;
  void wake(double now) override;
  std::string fShape;
  bool fDirty = false;
  fm::Value trackValue() const { return fTracks.at((size_t)fTrack); }
  DeviceHost fHost;
  fm::Value fTracks;
  int fTrack = -1;
  ui::Button* fTrackBtn = nullptr;
  ui::Label* fInfo = nullptr;
  BrowserDrawer* fBrowser = nullptr;
  DeviceChain* fChain = nullptr;
  ModulatorsView* fMods = nullptr;
  std::string fModsFor;
  struct Drawer { std::string name; ui::View* page; ui::Button* btn; };
  std::vector<Drawer> fDrawers;
  std::string fDrawerOn;
  View *fBar = nullptr, *fDrawerBtns = nullptr, *fDrawerBox = nullptr;
  float fLastL = -1, fLastR = -1;
};

}  // namespace fn::dev
