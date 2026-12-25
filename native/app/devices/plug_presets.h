// Fortuan Native: the presets the plug-ins of this computer bring along (Ilja, 25 Dec 2026), as the Browser, the device
// panels and a plug-in's window show them.
//   - the store: per plug-in (its type in the catalog) its presets. The app fills it (plugins/preset_keeper.h).
//   - tidy names: many plug-ins write their presets as BA_FAT_REESE_01, "003 warm pad" or DarkDrone.vstpreset. They are shown as
//     "Fat Reese 01", "Warm Pad", "Dark Drone". Only what is shown changes: the plug-in's own names and files stay as they are,
//     a preset is loaded by its own name (id), and a search finds both.
// Nothing here reads a file. The UI thread's, but for the functions that only turn names into names.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "devices/catalog.h"

namespace fn::dev {

struct PlugPreset {
  std::string id;      // what loads it: "list:<name>" (the plug-in's own list) or "file:<path>" (host/plugin_api.h presetRefs)
  std::string name;    // as it is shown
  std::string raw;     // as the plug-in writes it, "" = the same
  std::string folder;  // its sound group ("Bass", "Pads", ... "Other")
};

// a preset as it was found
struct RawPreset {
  std::string id, name;
  std::string folder;  // the folder it lies in, "" = none that says anything
  std::string kind;    // what the file says of itself ("Synth Bass"), "" = nothing
};

// all presets of one plug-in as they are shown. tidy = false: with the plug-in's own names (they still get their group). Names
// that are no presets ("Program 12", a lone "Default") are left out.
std::vector<PlugPreset> showPresets(const std::vector<RawPreset>& all, const std::string& plugin, const std::string& maker, bool inst, bool tidy);
std::string tidyName(const std::string& raw);                         // one name by itself
std::string presetGroup(const std::string& words, bool inst);         // the sound group these words speak of, "" = none
RawPreset rawPreset(const std::string& id, const std::string& name);  // with the folder out of a file's path

// the store
void setPlugPresets(const std::string& type, std::vector<PlugPreset> v);
const std::vector<PlugPreset>& plugPresets(const std::string& type);
void clearPlugPresets();
uint64_t plugPresetsVersion();  // goes up when something in it changed
size_t plugPresetCount();
bool presetsTidied();           // Settings > Plug-ins: "Tidy up the names of plug-in presets"
void tidyPresets(bool on);

// the presets of a device as its panel and the Browser offer them: the catalog's, or a plug-in's from the store
size_t presetCount(const DeviceDef& d);

}  // namespace fn::dev
