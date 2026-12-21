// Fortuan Native (task NUI stage 14): the native app's updater, the logic of desktop/native-update.js in C++.
// Feed = the manifest asset of the newest build (same JSON the Electron app reads: version, url, size, sha256, notes, and the
// per-platform blocks `macx64` / `win`). The network and the install step are injected (the platform layer supplies them), so
// everything here runs headless: check -> available -> download (size + sha256 checked) -> ready -> install on the user's click.
// Never installs by itself while the user works: the window says "Update now" and a quiet save runs before the restart.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/json.h"

namespace fn::frame {

int compareVersions(const std::string& a, const std::string& b);  // -1, 0, 1 ("1.12" > "1.9")
std::string sha256Hex(const std::string& bytes);
bool sha256File(const std::string& path, std::string* hex);

struct Manifest {
  std::string version, url, sha256, notes;
  double size = 0;
  bool valid = false;
  // platform = "mac-arm64" | "mac-x64" | "win-x64": picks the matching block of the manifest (like forPlat in native-update.js)
  static Manifest parse(const Json& j, const std::string& platform);
};

// What the platform gives the updater.
struct UpdateIO {
  std::function<void(const std::string& url, std::function<void(bool ok, std::string body)>)> fetch;
  std::function<void(const std::string& url, const std::string& dest, std::function<void(bool ok)>)> download;
  std::function<void(const std::string& file)> install;  // quits the app and runs the installer / swaps the bundle
  std::function<void()> beforeInstall;                   // quiet save: snapshot dirty projects, write the session
};

class Updater {
 public:
  enum State { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed };
  Updater(std::string current, std::string platform, std::string dir, UpdateIO io);
  void setIO(UpdateIO io) { fIO = std::move(io); }
  bool hasIO() const { return bool(fIO.fetch); }
  void setFeeds(std::vector<std::string> urls) { fFeeds = std::move(urls); }  // tried in order (the repo's old names)
  void check();
  void download();     // Available -> Downloading -> Ready (checks size and sha256)
  void installNow();   // Ready -> beforeInstall, install
  State state() const { return fState; }
  const Manifest& manifest() const { return fMan; }
  const std::string& error() const { return fError; }
  const std::string& file() const { return fFile; }
  std::function<void()> onChange;  // the window and the notification follow this
  // short "New since X" lines from the notes: one per release newer than the running version
  std::vector<std::string> newSince() const;
  static const char* stateName(State s);

 private:
  void set(State s) { fState = s; if (onChange) onChange(); }
  void tryFeed(size_t i);
  std::string fCur, fPlat, fDir, fError, fFile;
  UpdateIO fIO;
  std::vector<std::string> fFeeds;
  Manifest fMan;
  State fState = Idle;
};

// "Updates" window: New update available, three short bullets, Later / Update now; progress; errors in plain words.
ui::View* openUpdates(ui::Window& w, Updater& u);

}  // namespace fn::frame
