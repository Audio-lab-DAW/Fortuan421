// Fortuan Native: backups of every setting, as in the web app's Settings > General: the last three on this computer
// (settings-backups.json beside settings.json), made by hand and before every reset and restore; one can be put back or
// saved as a file. A restore runs through Prefs, so it takes effect at once, without a restart.
#pragma once
#include <string>
#include <vector>

#include "frame/store.h"

namespace fn::frame {

struct SettingsBackup {
  long long at = 0;         // unix seconds
  std::string why, version;
  Json values = Json::object();
  bool fromFile = false;    // a file names no sound cards: the ones in use stay
};

// What the app keeps in the settings that is no setting (rack presets, the album list, lessons, window places): never
// part of a reset, a backup or "What is changed".
bool ownData(const Prefs& p, const std::string& id);

class SettingsBackups {
 public:
  SettingsBackups(Prefs& p, std::string version) : fP(p), fVersion(std::move(version)) {}
  static constexpr size_t KEEP = 3;
  std::vector<SettingsBackup> list() const;             // newest first
  bool keep(const std::string& why, long long now);     // false = the disk refused it
  // "Tab › Label: X now, Y in the backup"
  std::vector<std::string> differences(const SettingsBackup& b) const;
  int restore(const SettingsBackup& b);                 // how many settings changed; the caller keeps a backup first
  int resetAll(bool shortcutsToo);                      // the same
  std::string fileText(const SettingsBackup& b) const;
  static bool fromText(const std::string& text, SettingsBackup& b, std::string* why);

 private:
  std::string path() const { return fP.dir() + "/settings-backups.json"; }
  Json now() const;
  Prefs& fP;
  std::string fVersion;
};

std::string backupTime(long long at);  // "22 Dec 2026, 05:12"

}  // namespace fn::frame
