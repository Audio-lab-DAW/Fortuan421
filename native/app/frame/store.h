// Fortuan Native (task NUI stage 14): the app's own files in its settings folder ("Fortuan Native", never the Electron
// app's): settings.json (Prefs), session.json (what to restore), and the crash guard's marker.
// All writes are atomic (temp file + rename) so a crash never leaves half a file.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "frame/json.h"

namespace fn::frame {

bool readFile(const std::string& path, std::string* out);
bool writeFileAtomic(const std::string& path, const std::string& data);

// One setting: id "tab.key", a default, and what it is (the Settings window is built from these).
struct PrefDef {
  std::string id;
  Json def;
};

class Prefs {
 public:
  explicit Prefs(std::string dir);
  const std::string& dir() const { return fDir; }
  void define(const std::string& id, Json def) { fDefs[id] = std::move(def); }
  Json get(const std::string& id) const;  // the user's value, else the default, else null
  bool flag(const std::string& id) const { return get(id).boolean(); }
  double number(const std::string& id) const { return get(id).num(); }
  std::string text(const std::string& id) const { return get(id).str(); }
  bool isDefault(const std::string& id) const { return fVals.find(id) == fVals.end(); }
  void set(const std::string& id, Json v);  // equal to the default = removed (the file holds only changes)
  void reset(const std::string& id);
  int changedCount() const { return (int)fVals.size(); }
  std::vector<std::string> changedIds() const;
  std::vector<std::string> definedIds() const;
  const Json* defaultOf(const std::string& id) const { auto it = fDefs.find(id); return it == fDefs.end() ? nullptr : &it->second; }
  // observers: called with the id after a change (no polling anywhere)
  int observe(std::function<void(const std::string&)> f);
  void unobserve(int token);
  bool save();   // writes settings.json when something changed since the last save
  bool load();   // reads it; a damaged file is moved aside to settings.json.bad and defaults are used
  bool dirty() const { return fDirty; }
  // view state of this run, never saved and gone with these settings (the Settings page looked at last)
  std::map<std::string, int> run;

 private:
  std::string fDir;
  std::map<std::string, Json> fDefs, fVals;
  std::vector<std::pair<int, std::function<void(const std::string&)>>> fObs;
  int fNext = 1;
  bool fDirty = false;
};

// What the app reopens: the last project, window zoom/theme live in Prefs; this holds the working state.
struct Session {
  std::string project;                  // path of the open project ("" = none)
  std::vector<std::string> recent;      // newest first, at most 12
  std::string view = "";                // last view / tab id
  double scroll = 0, zoom = 0;          // arrangement view (stage 6 fills these in)
  double playhead = 0;                  // beats
  Json extra = Json::object();          // other stages' view state, by key

  void addRecent(const std::string& path);
  void removeRecent(const std::string& path);
  Json toJson() const;
  static Session fromJson(const Json& j);
};

bool saveSession(const std::string& dir, const Session& s);
Session loadSession(const std::string& dir, bool* found = nullptr);

// Crash guard: start() writes running.lock; a clean quit calls finish() which removes it. If the lock is still there at the
// next start, the last run did not end cleanly: the app offers safe mode (no plug-ins, default look) and keeps the notes.
class CrashGuard {
 public:
  explicit CrashGuard(std::string dir) : fDir(std::move(dir)) {}
  // true = the previous run ended without finish() (crash, kill, power loss)
  bool start();
  void finish();
  void note(const std::string& line);        // appended to crash-notes.txt (kept to the last 200 lines)
  std::string notes() const;
  int consecutiveCrashes() const { return fCrashes; }  // 3 in a row = start in safe mode by itself
  bool safeModeAdvised() const { return fCrashes >= 3; }

 private:
  std::string fDir;
  int fCrashes = 0;
};

}  // namespace fn::frame
