#include "frame/frame.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "frame/splash.h"
#include "frame/settings_tools.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {
double unixNow() { return (double)std::time(nullptr); }
}  // namespace

// a zero-size child of the window root: receives the frame clock's wakes and ticks for the frame services
class ClockView : public View {
 public:
  explicit ClockView(AppFrame& f) : fF(f) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void wake(double now) override { fF.prefs.save(); }
  bool tick(double now) override {
    bool more = fF.fBench.tick(now);
    return more;
  }
  void saveSoon() { wakeAt(now() + 0.5); }

 private:
  AppFrame& fF;
};

AppFrame::AppFrame(Host& host, Window& win, FrameInfo i)
    : prefs(host.settingsDir()),
      guard(host.settingsDir()),
      notices(win, prefs),
      updater(i.product.empty() ? i.version : i.product, i.platform, host.settingsDir(), {}),
      timeMachine(host.settingsDir() + "/timemachine", 50),
      info(std::move(i)),
      fHost(host),
      fWin(win),
      fBench(win, perf) {
  defineSettings(prefs);
  setArtVersion(info.product.empty() ? info.version : info.product, info.release);  // task SPN
  prefs.define("updates.later", Json(""));   // the version the user said Later to, and when
  prefs.define("updates.laterAt", Json(0));
  prefs.define("updates.checked", Json(0));  // when the update page last answered
  prefs.define("updates.skip", Json(""));    // the version the user went back from: not offered by itself any more
  prefs.define("window.w", Json(0));
  prefs.define("window.h", Json(0));
  registerCommands();
}

std::filesystem::path AppFrame::safeNextFile() const {
  const std::string d = fHost.settingsDir() + "/safe-next";
  return std::filesystem::path(std::u8string(d.begin(), d.end()));
}

AppFrame::~AppFrame() { shutdown(); }

// the themes with a light and a dark half
static std::string otherHalf(const std::string& id) {
  static const char* pairs[][2] = {{"blueprint", "blueprint-light"}, {"patent", "patent-dark"}};
  for (auto& p : pairs) {
    if (id == p[0]) return p[1];
    if (id == p[1]) return p[0];
  }
  return "";
}

void AppFrame::begin() {
  fCrashed = guard.start();
  fSafe = guard.safeModeAdvised();
  std::error_code ec;
  if (std::filesystem::remove(safeNextFile(), ec)) fSafe = true;  // the last run asked for it
  prefs.load();
  bool found = false;
  session = loadSession(host().settingsDir(), &found);
  perf.setDisplayHz(fHost.displayHz());
  if (fSafe) fWin.setTheme(Theme::kDefault);
  else applyLook();
  fLookFader = fWin.theme().lkFader;
  prefs.observe([this](const std::string& id) {
    if (id == "look.theme" && prefs.flag("look.follow")) {  // the other half than the computer's was picked by hand: keep it
      const std::string now = prefs.text("look.theme");
      const int dark = fHost.systemDark();
      if (dark >= 0 && !otherHalf(now).empty() && Theme::load(now).light == (dark == 1)) prefs.set("look.follow", Json(false));
    }
    if (id == "look.theme" || id == "look.follow" || id == "look.zoom" || id == "look.bright" || id == "look.tintHue" || id == "look.tint") applyLook();
    if (id == "look.theme") {  // a look of another DAW brings its faders (each can still be changed); the other themes the usual ones
      const int was = fLookFader;
      fLookFader = fWin.theme().lkFader;
      const std::string now = prefs.text("mixer.fader");
      if (fLookFader) prefs.set("mixer.fader", Json(std::to_string(fLookFader)));
      else if (was && now == std::to_string(was)) prefs.reset("mixer.fader");
    }
    if (fClock) static_cast<ClockView*>(fClock)->saveSoon();
  });
  if (fWin.root() && !fClock) fClock = fWin.root()->add<ClockView>(*this);
  cmds.install(fWin);
  updater.setFeeds({"https://github.com/Audio-lab-DAW/Fortuan421/releases/latest/download/fortuan-native-manifest.json"});
  updater.setOlderFeed("https://github.com/Audio-lab-DAW/Fortuan421/releases/download/older-versions/older-versions.json");
  updater.setOrigin("https://github.com/Audio-lab-DAW/");
  updater.onFound = [this] {
    const std::string v = updater.manifest().label();
    if (saidLater(v)) return;
    fOffer = !offerUpdate();  // something is open or playing: a line now, the window when the user comes back to the app
    if (fOffer) notices.post("Fortuan " + v + " is out. Help > Check for Updates installs it.", 0, updateBusy && updateBusy() ? Notices::Once : Notices::Loud);
  };
  updater.onLater = [this] {
    prefs.set("updates.later", Json(updater.manifest().label()));
    prefs.set("updates.laterAt", Json(unixNow()));
  };
  updater.onRevert = [this](const std::string& skip) {
    prefs.set("updates.skip", Json(skip));
    prefs.set("updates.later", Json(skip));  // versions without this list know only this one: a day of quiet
    prefs.set("updates.laterAt", Json(unixNow()));
  };
  updater.lastCheck = prefs.number("updates.checked");
  updater.onChecked = [this] { prefs.set("updates.checked", Json(updater.lastCheck)); };
  updater.onReady = [this] {
    if (!updater.view) notices.post("Fortuan " + updater.manifest().version + " is ready. Help > Check for Updates puts it in place.", 1, Notices::Loud);
  };
}

void AppFrame::applyLook() {
  std::string id = prefs.text("look.theme");
  if (const int dark = fHost.systemDark(); dark >= 0 && prefs.flag("look.follow"))
    if (const std::string o = otherHalf(id); !o.empty() && Theme::load(id).light == (dark == 1)) id = o;
  const Shade want{(float)prefs.number("look.bright"), (float)prefs.number("look.tintHue"), (float)prefs.number("look.tint")};
  const bool other = want.bright != pageShade.bright || want.hue != pageShade.hue || want.tint != pageShade.tint;
  pageShade = want;
  if (other || id != fWin.theme().id) fWin.setTheme(id);
  float z = (float)prefs.number("look.zoom");
  if (z >= Window::kZoomMin && z <= Window::kZoomMax) fWin.setZoom(z);
}

void AppFrame::showStartup() {
  if (fCrashed) {
    std::string body = "Fortuan did not close properly last time.";
    if (fSafe) body += " It has happened " + std::to_string(guard.consecutiveCrashes()) + " times in a row, so it started in safe mode: the default look and no plug-ins.";
    else body += " You can start normally, or in safe mode with the default look and no plug-ins.";
    openDialog(fWin, "Start in safe mode?", body, {"Safe mode", "Start normally"}, [this](int i) {
      if (i == 0) { fSafe = true; notices.post("Safe mode: default look, plug-ins off", 2, Notices::Loud); }
      else { fSafe = false; applyLook(); }
      if (!fSafe) showStartup();  // the normal start continues
    });
    fCrashed = false;  // asked once
    return;
  }
  fStarting = true;  // the system says "in front" while the splash still covers the window
  auto reopened = std::make_shared<bool>(false);
  // step = true: under the splash, called on every frame until it says it is done, so that the splash goes on drawing
  auto work = [this, reopened](bool step) {
    if (!fSafe && prefs.flag("general.restoreSession")) {
      if (step && reopenStep) {
        const int r = reopenStep();
        if (!r) return false;  // the file is still being read
        *reopened = r > 0;
      }
      else if (reopenLast) *reopened = reopenLast();
      else if (!session.project.empty() && openProject && std::filesystem::exists(std::filesystem::u8path(session.project))) {
        openProject(session.project);
        *reopened = true;
      }
    }
    if (!*reopened && !fSafe && freshSong) freshSong();
    return true;
  };
  auto after = [this, reopened] {
    if (!*reopened && (prefs.flag("general.startScreen") || (noSong && noSong())) && !fSafe) cmds.run("file.start");
    fStarting = false;
    checkUpdatesQuietly();
  };
  // task SPN: the splash is the loading screen: it shows first, the project opens under it, the start screen follows it
  if (!fSplashShown && prefs.flag("general.splash")) {
    fSplashShown = true;
    openSplash(fWin, [work] { return work(true); }, after);
    return;
  }
  work(false);
  after();
}

bool AppFrame::saidLater(const std::string& v) const {
  if (prefs.text("updates.skip") == v) return true;
  return prefs.text("updates.later") == v && unixNow() - prefs.number("updates.laterAt") < 24 * 3600;
}

bool AppFrame::offerUpdate() {
  if ((updateBusy && updateBusy()) || fWin.topLayer()) return false;  // (a message in the corner is no open window)
  openUpdates(fWin, updater);
  return true;
}

void AppFrame::checkUpdatesQuietly() {
  if (fStarting || !prefs.flag("general.checkUpdates") || !updater.hasIO() || !updater.fromCI()) return;
  if (updateBusy && updateBusy()) return;
  if (fOffer && updater.state() == Updater::Available) {
    if (saidLater(updater.manifest().label()) || offerUpdate()) fOffer = false;
    return;
  }
  const double t = unixNow();
  if (fUpdateLook > 0 && t - fUpdateLook < 4 * 3600) return;
  fUpdateLook = t;
  updater.check(true);
}

void AppFrame::saveSession() {
  fn::frame::saveSession(fHost.settingsDir(), session);
}

void AppFrame::shutdown() {
  if (fDown) return;
  fDown = true;
  if (!fSafe) prefs.save();
  Json last = Json::array();
  for (auto& id : cmds.recent()) last.push(Json(id));
  session.extra.set("recentCommands", last);
  fn::frame::saveSession(fHost.settingsDir(), session);
  guard.finish();
  updater.closing();  // the user clicked Restart and update: the swap waits until this process is gone
  if (restart == NoRestart) return;
  if (restart == RestartSafe) std::ofstream(safeNextFile()) << "1";
  if (relaunch) relaunch();
}

void AppFrame::frameDone(const FrameTiming& t, double dirtyShare) { perf.frame(t, dirtyShare); }

ReportHeader AppFrame::reportHeader() {
  ReportHeader h;
  h.version = info.version;
  h.platform = info.platform;
  h.backend = fHost.backendName();
  SkSize s = fWin.size();
  h.window = std::to_string((int)s.width()) + "x" + std::to_string((int)s.height()) + " pt";
  h.displayHz = fHost.displayHz();
  if (engineLines) h.extra = engineLines();
  return h;
}

// a Settings row's command; without a song it says why nothing happens
void AppFrame::runFromSettings(const std::string& id) {
  if (!cmds.run(id) && noSong && noSong()) notices.post("Make or open a project first", 0, Notices::Loud);
}

void AppFrame::registerCommands() {
  auto C = [this](const char* id, const char* title, const char* group, std::function<void()> run, Key key = Key::Unknown,
                  uint32_t mods = 0, const char* kw = "") -> CommandDef& {
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.run = std::move(run); d.key = key; d.mods = mods; d.keywords = kw;
    return cmds.add(std::move(d));
  };
  C("file.start", "Start screen…", "File", [this] {
      std::vector<Template> own;
      if (myTemplates) own = myTemplates();
      View* start = openStart(fWin, session.recent, {
      [this](const Template& t) { if (newProject) newProject(t); else notices.post("New project: " + t.name, 0, Notices::Quiet); },
      [this](const std::string& p) { if (openProject) openProject(p); },
      [this] { cmds.run("file.open"); },
      [this](bool on) { prefs.set("general.startScreen", Json(on)); },
      std::move(own),
      prefs.text("project.newTemplate"),
      [this](const std::string& key) { prefs.set("project.newTemplate", Json(key)); },
      removeTemplate, songPicture}, prefs.flag("general.startScreen"));
      if (noSong && noSong()) start->dimsUnder = false; }, Key::N, kPrimary, "new project templates recent");
  C("file.open", "Open…", "File", [this] {
      fHost.openFileDialog([this](std::vector<std::string> p) {
        if (p.empty()) return;
        session.addRecent(p[0]);
        if (openProject) openProject(p[0]);
      });
    }, Key::O, kPrimary);
  C("mixer.customise", "Customise the Mixer's channels…", "View", [this] { openSettings(fWin, prefs, [this](const std::string& id) { runFromSettings(id); }, "mixer"); }, Key::Unknown, 0, "mixer channel strip hide show slot fader");
  C("app.settings", "Settings…", "File", [this] { openSettings(fWin, prefs, [this](const std::string& id) { runFromSettings(id); }); }, Key::Comma, kPrimary, "preferences options");
  C("app.palette", "Command palette…", "View", [this] { openPalette(fWin, cmds); }, Key::K, kPrimary, "search find run");
  C("app.about", "About Fortuan", "Help", [this] {
      AboutInfo a{info.version, info.release, info.engine, info.build, info.platform, info.product};
      a.checkUpdates = [this] { cmds.run("help.checkUpdates"); };
      if (fillAbout) fillAbout(a);
      openAbout(fWin, a); });
  C("app.quit", "Quit", "File", [this] { if (mayQuit && !mayQuit()) return; shutdown(); fHost.quit(); }, Key::Q, kPrimary);
  C("edit.undoHistory", "Undo history…", "Edit", [this] { if (history) openHistory(fWin, *history); else notices.post("Nothing to undo yet", 0, Notices::Quiet); },
    Key::Unknown, 0, "undo redo list");
  C("project.timeMachine", "Time Machine…", "File", [this] {
      TimeMachineHooks h;
      if (timeMachineFor) h = timeMachineFor();
      if (!h.restore) h.restore = [this](const Snapshot& s, const std::string& d) { if (restoreProject) restoreProject(d, s.label); };
      h.place = [this] { const Json* p = session.extra.find("timeMachine"); return p ? *p : Json(); };
      h.setPlace = [this](const Json& p) { session.extra.set("timeMachine", p); };
      openTimeMachine(fWin, timeMachine, std::move(h));
    }, Key::Unknown, 0, "versions snapshots go back");
  C("project.snapshot", "Keep this version now", "File", [this] {
      if (keepVersion && keepVersion()) notices.post("Version kept", 1, Notices::Quiet);
      else notices.post("No project is open", 0, Notices::Quiet);
    }, Key::Unknown, 0, "save version");
  C("view.themeNext", "Next theme", "View", [this] {
      auto ids = Theme::ids();
      auto it = std::find(ids.begin(), ids.end(), fWin.theme().id);
      prefs.set("look.theme", Json(ids[it == ids.end() ? 0 : (it - ids.begin() + 1) % ids.size()]));
    }, Key::T, kPrimary | kShift, "colour skin look");
  C("view.themePick", "Choose a theme…", "View", [this] {
      std::vector<ui::MenuItem> items;
      for (auto& id : Theme::ids()) {
        if (id == "studio-ableton") {  // from here: the looks of other DAWs
          ui::MenuItem line;
          line.label = "-";
          items.push_back(std::move(line));
        }
        ui::MenuItem m;
        m.label = Theme::load(id).name;
        m.check = true;
        m.checked = id == fWin.theme().id;
        m.run = [this, id] { prefs.set("look.theme", Json(id)); };
        items.push_back(std::move(m));
      }
      openMenu(fWin, std::move(items), {fWin.size().width() / 2 - 100, 80});
    }, Key::Unknown, 0, "colour skin look");
  auto zoomBy = [this](float d) { float z = std::round((float)(d == 0 ? 1.0 : prefs.number("look.zoom") + d) * 20) / 20; prefs.set("look.zoom", Json(std::clamp(z, Window::kZoomMin, Window::kZoomMax))); };
  C("view.zoomIn", "Bigger interface", "View", [zoomBy] { zoomBy(0.1f); }, Key::Plus, kPrimary);
  C("view.zoomOut", "Smaller interface", "View", [zoomBy] { zoomBy(-0.1f); }, Key::Minus, kPrimary);
  C("view.zoomReset", "Actual size", "View", [zoomBy] { zoomBy(0); }, Key::Num0, kPrimary);
  C("view.closeWindows", "Close all floating windows", "View", [this] {
      for (View* l : fWin.layers()) fWin.closeLayer(l);
    });
  C("view.performance", "Performance…", "View", [this] {
      openPerformance(fWin, perf, [this] { return reportHeader(); }, [this] { cmds.run("help.benchmark"); }); }, Key::Unknown, 0, "cpu gpu fps report");
  C("view.hud", "Frame-rate read-out", "View", [this] { prefs.set("performance.hud", Json(!prefs.flag("performance.hud"))); }, Key::H, kPrimary | kShift)
      .checked = [this] { return prefs.flag("performance.hud"); };
  addSettingsTools(*this, fHost, fWin);  // the Workshop: every setting by id, what is changed, backups, resets
  C("view.fullScreen", "Full screen", "View", [this] { fHost.toggleFullScreen(); }, Key::F, kPrimary | kShift);
  C("help.checkUpdates", "Check for updates…", "Help", [this] {
      if (const std::string by = fHost.updatesBy(); !by.empty()) { notices.post("The " + by + " keeps this copy of Fortuan up to date.", 0, Notices::Loud); return; }
      if (!updater.hasIO()) { notices.post("Updates are not available in this build", 0, Notices::Quiet); return; }
      openUpdates(fWin, updater);
      updater.check();
    });
  C("help.benchmark", "Run the benchmark…", "Help", [this] {
      if (!benchmarkSteps) { notices.post("No benchmark steps in this build yet", 2, Notices::Loud); return; }
      fBench.run(benchmarkSteps(), [this] {
        auto rep = makeReport(reportHeader(), perf);
        writeFileAtomic(fHost.settingsDir() + "/benchmark-report.txt", rep);
        writeFileAtomic(fHost.settingsDir() + "/benchmark-report.json", makeReportJson(reportHeader(), perf).dump(true));
        notices.post("Benchmark done; report saved", 1, Notices::Loud);
        cmds.run("view.performance");
      });
      if (fClock) fClock->animate();
    }, Key::Unknown, 0, "speed test");
  auto again = [this](Restart how) {
    if (!relaunch) { notices.post("This build cannot start itself again: quit and open Fortuan", 0, Notices::Loud); return; }
    restart = how;
    cmds.run("app.quit");
  };
  // (only the Mac and Windows apps can start themselves again: main_mac.mm, main_win.cpp)
  C("app.restart", "Restart Fortuan", "Help", [again] { again(RestartNormal); }, Key::Unknown, 0, "reload start again");
  C("help.safeMode", "Restart in safe mode…", "Help", [this, again] {
      openDialog(fWin, "Restart in safe mode?", "Fortuan starts as it came: the default look and no plug-ins. Nothing is deleted, and the next normal start brings everything back.",
                 {"Cancel", "Restart"}, [again](int i) { if (i == 1) again(RestartSafe); });
    });
  C("help.showFolder", "Show the settings folder", "Help", [this] { fHost.setClipboardText(fHost.settingsDir()); notices.post("Folder path copied: " + fHost.settingsDir(), 0, Notices::Loud); });
  C("help.report", "Report a problem or a wrong answer", "Help", [this] {
      fHost.setClipboardText("https://github.com/Audio-lab-DAW/Fortuan421/issues");
      notices.post("Address copied: github.com/Audio-lab-DAW/Fortuan421/issues. Open it in your browser and tell us there.", 0, Notices::Loud);
    }, Key::Unknown, 0, "bug issue feedback assistant ai inappropriate support");
  C("help.shortcuts", "Keyboard shortcuts", "Help", [this] {
      std::string body;
      for (auto& c : cmds.all()) {
        std::string k = Registry::shortcutText(c.key, c.mods);
        if (!k.empty() && !c.title.empty()) body += k + "   " + c.title + "\n";
      }
      openDialog(fWin, "Keyboard shortcuts", body, {"Close"}, nullptr);
    }, Key::Unknown, 0, "keys key sheet");
  C("view.notifications", "Notifications…", "View", [this] { notices.openList(); });
  C("edit.settingsSearch", "Search settings…", "View", [this] { openSettings(fWin, prefs, [this](const std::string& id) { runFromSettings(id); }, "", " "); });
}

}  // namespace fn::frame
