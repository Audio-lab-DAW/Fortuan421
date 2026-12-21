// Fortuan Native (task NUI stage 9): the devices dock under the arrangement. One track's device chain (instrument, then
// effects, then "+ Add effect"), and the browser drawer that slides up from behind the devices for live add.
// The dock reads the song value and writes whole track keys ("inst", "fx") through write(); small value moves go to the
// engine through params() as 'params' entries, so turning a dial never loads a new scene.
#pragma once
#include <functional>
#include <string>

#include "devices/browser.h"
#include "devices/mods.h"
#include "devices/panel.h"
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
  // the Modulators tab (a device's Map button): the track's modulators, mapping offered for that device's knobs
  void openModulators(const std::string& deviceId);
  void closeModulators();
  bool modulatorsOpen() const { return !fMods->hidden(); }
  ModulatorsView* modulatorsView() const { return fMods; }
  bool browserOpen() const { return !fBrowser->hidden(); }
  DeviceChain* chain() const { return fChain; }
  BrowserDrawer* browser() const { return fBrowser; }

  // out: a track key changes in the song (reload = the engine needs a new scene: devices added, removed, switched
  // on or off, a choice changed); params: live values for the engine ('params' list JSON)
  std::function<void(int track, const char* key, fm::Value v, bool reload)> write;
  std::function<void(const std::string& listJson)> params;
  std::function<void(const std::string& deviceId)> modulators;
  std::function<void(const DeviceState& plugin)> openPlugin;  // a VST3 slot's Open button
  uint64_t paramsSent = 0, writes = 0;

 private:
  void rebuild();
  void changed(const DeviceState& s, const std::string& key);
  void remove(const std::string& id);
  void addDevice(const DeviceDef& d);
  void pickTrack();
  void put(const char* key, const fm::Value& v, bool reload);
  std::string shape() const;  // ids and types of the shown devices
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
};

}  // namespace fn::dev
