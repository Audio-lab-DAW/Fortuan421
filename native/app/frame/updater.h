// Fortuan Native (task NUI stage 14, connected in task IAU): the native app's updater.
// Feed = fortuan-native-manifest.json of the newest release (tools/native-app/make_manifest.py): version, build, notes, and
// url, size, sha256 per platform (top level = Apple Silicon, blocks `macx64` and `win`). The network, the worker thread and
// the file work are injected (core/app_update.cpp connects them), so everything here runs headless:
// check -> available -> download -> checked (size, sha256), unpacked, tried out -> ready -> install on the user's click.
// Never restarts by itself: the window says "Restart and update", and only that click closes the app.
// Going back takes the same way with an older build out of older-versions.json (tools/native-app/keep_older.py).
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
  std::string version, url, sha256, notes, date;  // date: older versions only
  double size = 0;
  int build = 0;
  bool valid = false;
  std::string label() const { return version + (build ? " (build " + std::to_string(build) + ")" : ""); }
  // platform = "mac-arm64" | "mac-x64" | "win-x64": picks the matching block of the manifest (like forPlat in native-update.js)
  static Manifest parse(const Json& j, const std::string& platform);
};

// What the platform gives the updater.
struct UpdateIO {
  using Done = std::function<void(bool ok, std::string err)>;
  std::function<void(const std::string& url, std::function<void(bool ok, std::string body)>)> fetch;
  std::function<void(const std::string& url, const std::string& dest, std::function<void(double share)> progress, Done done)> download;
  // runs `work` on a worker thread and what it returns on the UI thread (empty: at once, as in the tests)
  std::function<void(std::function<std::function<void()>()> work)> background;
  // worker thread, the zip has passed the check: unpack and try it; fills `payload`, or returns false with a reason
  std::function<bool(const std::string& zip, const Manifest& m, std::string* payload, std::string* err)> prepare;
  std::function<double()> appSize;                       // worker thread: bytes of this copy of the app
  std::function<std::string()> whyNot;                   // "" = this copy of the app can be replaced
  std::function<std::string()> notNow;                   // "" = the app may close now ("Stop the recording first")
  std::function<void()> beforeInstall;                   // keeps a version of the song
  std::function<void()> quit;                            // asks the app to close, the normal way
  std::function<void(const std::string& payload, const std::string& label)> install;  // the app is closing: start the swap
};

class Updater {
 public:
  enum State { Idle, Checking, UpToDate, Available, Downloading, Preparing, Ready, Failed };
  Updater(std::string current, std::string platform, std::string dir, UpdateIO io);
  void setIO(UpdateIO io) { fIO = std::move(io); }
  bool hasIO() const { return bool(fIO.fetch); }
  void setFeeds(std::vector<std::string> urls) { fFeeds = std::move(urls); }  // tried in order (the repo's old names)
  void setOrigin(std::string prefix, std::string other = {}) { fOrigin = std::move(prefix); fOtherOrigin = std::move(other); }  // downloads come only from these
  void setBuild(int n) { fBuild = n; }
  bool fromCI() const { return fBuild > 0; }  // a copy built by hand does not look by itself
  // quiet = the app looks by itself: a failure says nothing, and onFound runs when there is something new
  void check(bool quiet = false);
  void download();     // Available -> Downloading -> Preparing -> Ready
  void installNow();   // Ready -> closes the app; the swap starts once it really closes (closing)
  bool armed() const { return fArmed; }  // the app was asked to close for an update
  void disarm();  // the user did not want to close after all
  void closing();      // the app is closing for good
  // Revert to older version: the list (newest first, only what is older than this copy), then one of it instead of the newest
  enum OlderState { NotAsked, Asking, Listed, NoAnswer };
  void setOlderFeed(std::string url) { fOlderFeed = std::move(url); }
  void findOlder();
  OlderState olderState() const { return fOlderState; }
  const std::vector<Manifest>& older() const { return fOlder; }
  void revert(const Manifest& m);  // downloads and checks it, then Ready
  void cancelRevert();             // Ready, but the user stays with this version
  bool reverting() const { return fBack; }
  // the user goes back: the version not to offer by itself any more ("" = they stayed after all)
  std::function<void(const std::string& skip)> onRevert;
  State state() const { return fState; }
  const Manifest& manifest() const { return fMan; }
  const std::string& error() const { return fError; }
  const std::string& file() const { return fFile; }
  const std::string& current() const { return fCur; }
  std::string whyNot() const { return fIO.whyNot ? fIO.whyNot() : ""; }
  double progress() const { return fShare; }  // of the download, 0..1
  bool newer(const Manifest& m) const;
  // what the window's boxes show
  int build() const { return fBuild; }
  const Manifest& newest() const { return fTop; }  // of the last answer (not valid: none yet)
  double lastCheck = 0;                            // unix time of the last answer
  std::function<void()> onChecked;                 // there was an answer: lastCheck is new
  void measure();                                  // finds appSize once, for the window
  double appSize() const { return fAppSize; }      // 0 = not known (yet)
  std::function<void()> onChange;  // the window follows this
  std::function<void()> onFound;   // a quiet check found a new version
  std::function<void()> onReady;   // downloaded and checked (onChange runs too)
  std::function<void()> onLater;   // the user said Later to a new version
  const void* view = nullptr;      // the open window (it owns onChange)
  // short "New since X" lines from the notes: one per release newer than the running version
  std::vector<std::string> newSince() const;
  static const char* stateName(State s);

 private:
  void set(State s) { fState = s; if (onChange) onChange(); }
  void fail(const std::string& why) { fError = why; set(Failed); }
  void tryFeed(size_t i);
  void start();
  void verify();
  bool fromOrigin(const std::string& url) const {
    return url.rfind(fOrigin, 0) == 0 || (!fOtherOrigin.empty() && url.rfind(fOtherOrigin, 0) == 0);
  }
  std::string fCur, fPlat, fDir, fError, fFile, fPayload, fOrigin, fOtherOrigin, fOlderFeed, fNewest;
  UpdateIO fIO;
  std::vector<std::string> fFeeds;
  Manifest fMan, fTop;
  std::vector<Manifest> fOlder;
  OlderState fOlderState = NotAsked;
  State fState = Idle;
  int fBuild = 0;
  double fShare = 0, fAppSize = 0;
  bool fMeasured = false;
  bool fQuiet = false, fArmed = false, fBack = false;
};

// "Updates" window: New update available, three short bullets, Later / Update now, the list of older versions; progress; errors in plain words. Opens once.
// older = straight to the menu of older versions.
ui::View* openUpdates(ui::Window& w, Updater& u, bool older = false);

}  // namespace fn::frame
