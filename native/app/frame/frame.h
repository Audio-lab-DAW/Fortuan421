// Fortuan Native (task NUI stage 14): the app frame. One object ties the app's own services together and registers the
// commands every menu, the palette and the keyboard use: Settings, start screen, About, command palette, notifications,
// undo history and Time Machine, updater, performance report, crash guard, session restore.
// It owns no loop or timer: its clock view takes wakes from the window's frame clock (a save 0.5 s after the last change,
// the benchmark steps) and nothing else.
#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "core/ui/theme_maker.h"
#include "core/ui/view.h"
#include "frame/commands.h"
#include "frame/notices.h"
#include "frame/panels.h"
#include "frame/perf.h"
#include "frame/settings.h"
#include "frame/store.h"
#include "frame/updater.h"

namespace fn::frame {

struct FrameInfo {
  std::string version = "0.1.0";
  std::string release = "Axolotl";  // the release name (task SPN: shown on the splash, About and the Settings card)
  std::string product = "";         // the version Fortuan shows (the page's numbering, e.g. 1.789; FN_DAW_VERSION)
  std::string platform = "";   // "mac-arm64" | "mac-x64" | "win-x64" | "linux-x64"
  std::string engine = "421Thalamus";
  std::string build = "";
};

class AppFrame {
 public:
  AppFrame(Host& host, ui::Window& win, FrameInfo info);
  ~AppFrame();

  // First thing at start-up: crash check, load settings and session, apply the look. No windows open here.
  void begin();
  // After the first frame is possible: crash offer, session restore or the start screen.
  void showStartup();
  std::string openFirst;  // a song the app was started with: opened when the start is done
  // Clean quit: saves settings and session, tells the crash guard. Safe to call twice.
  void shutdown();

  void frameDone(const FrameTiming& t, double dirtyShare);

  Prefs prefs;
  Registry cmds;
  Session session;
  CrashGuard guard;
  PerfRecorder perf;
  Notices notices;
  Updater updater;
  TimeMachine timeMachine;
  FrameInfo info;
  std::function<void(AboutInfo&)> fillAbout;  // the app adds what only it knows (counts, the sound card's rate)

  bool down() const { return fDown; }
  bool crashed() const { return fCrashed; }
  bool safeMode() const { return fSafe; }
  // start again once this run has ended cleanly (Restart Fortuan, Restart in safe mode)
  enum Restart { NoRestart, RestartNormal, RestartSafe } restart = NoRestart;
  std::function<bool()> relaunch;  // starts a second copy that waits for this one to end (frame/relaunch.cpp; tests replace it)
  // hooks the song layer (stage 2/6) and the platform fill in
  std::function<void(const std::string& path)> openProject;     // load a project file
  std::function<void(const Template&)> newProject;
  std::function<bool()> noSong;                                 // the last song tab was closed: nothing is behind the start screen
  std::function<void()> freshSong;                              // the app opens with nothing to bring back
  std::function<sk_sp<SkImage>(const std::string& path, int width)> songPicture;  // a song file's own picture (files/song_picture.cpp)
  std::function<std::vector<Template>()> myTemplates;           // your own templates, for the start screen
  std::function<void(const std::string& key)> removeTemplate;
  std::function<bool()> mayQuit;  // false = not yet (the song could not be kept, or a recording is being put away)
  std::function<bool()> reopenLast;  // a song with unsaved work comes back as it was; false = there is none, the project file opens
  std::function<int()> reopenStep;   // the same in steps, under the splash: 0 = still reading, call again; 1 = it is back; -1 = there is none
  std::function<std::string()> snapshotProject;                 // the project as bytes for the Time Machine ("" = none open)
  std::function<void(const std::string& data, const std::string& label)> restoreProject;
  std::function<TimeMachineHooks()> timeMachineFor;  // the open song's versions and what the window can do with them
  std::function<bool()> keepVersion;                 // a version by hand, now (false = no song is open)
  HistoryModel* history = nullptr;
  std::function<double()> engineLoad;   // the sound engine's load in %, as the CPU meter shows it (-1 or unset = no engine)
  std::function<int()> engineBlock;     // samples the sound card takes at once, as it really runs (0 = not known)
  std::function<std::vector<std::string>()> engineLines;        // report lines from the engine (CPU, heaviest tracks)
  std::function<std::vector<BenchStep>()> benchmarkSteps;       // set by the screens that exist
  ui::Window& window() { return fWin; }
  Host& host() { return fHost; }
  ReportHeader reportHeader();
  Benchmark& benchmark() { return fBench; }
  // The theme in use: look.theme, or Stage while the Live view is open (look.stageLive), in the day's or the night's theme
  // (look.follow), with what is laid over it (look.safe, look.accentTrack).
  void applyLook();
  void liveView(bool on);           // the Live view opened or closed
  void trackColor(uint32_t color);  // the selected track's colour (0 = none is selected)
  void useThemeCode(const ui::ThemeCode& c, const std::string& said);  // the theme of a code, with a line that says so
  bool themePicture(const std::string& path);  // a theme from a picture file (Settings > Look > Theme); false = it is none
  void saveSession();
  // Looks for a new version after the start and when the app comes to the front, at most every 4 hours; no timer.
  void checkUpdatesQuietly();
  std::function<bool()> updateBusy;  // true = no window by itself now (playing, recording, benchmark)

 private:
  void registerCommands();
  void runFromSettings(const std::string& id);
  Host& fHost;
  ui::Window& fWin;
  Benchmark fBench;
  bool saidLater(const std::string& version) const;
  bool offerUpdate();           // opens the Updates window; false = not now
  double fUpdateLook = -1;
  bool fStarting = false;       // the splash is up: no look for updates yet
  bool fOffer = false;          // a new version was found at a bad moment: its window is still to come
  ui::View* fClock = nullptr;
  void followDay(bool now);     // the theme of the half the computer is in; now = also when it did not change
  void offerThemes();           // the lists of look.dayTheme and look.nightTheme, the own themes too
  bool hueStep(double now);     // the accent on its way to the next track's hue
  int fWasDark = -2;
  bool fLive = false, fLiveOwn = false;  // the Live view is open; a theme was picked there: Stage steps aside until it closes
  bool fSwitching = false;
  float fHue = -1, fHueFrom = -1, fHueTo = -1;  // the selected track's hue (-1 = the theme's own accent)
  double fHueAt = -1;
  int fHueStep = 0;
  std::filesystem::path safeNextFile() const;  // its presence starts the next run in safe mode
  bool fCrashed = false, fSafe = false, fDown = false, fSplashShown = false;
  friend class ClockView;
};

}  // namespace fn::frame
