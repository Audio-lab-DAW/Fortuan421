#include "frame/frame.h"
#include "frame/settings_keys.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "core/ui/theme_maker.h"
#include "frame/splash.h"
#include "frame/settings_theme.h"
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
    more |= fF.hueStep(now);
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
  prefs.define("updates.olderStayed", Json(""));  // the older copies of the app that could not go to the Trash
  prefs.define("updates.checked", Json(0));  // when the update page last answered
  prefs.define("live.recordTo", Json("auto"));  // what Record does while Live is on: auto, song or part (files/live_rec.h)
  prefs.define("updates.skip", Json(""));    // the version the user went back from: not offered by itself any more
  prefs.define("look.ownThemes", Json::array());  // the saved themes of Settings > Look > Theme
  prefs.define("window.w", Json(0));
  prefs.define("window.h", Json(0));
  registerCommands();
  settingsKeys() = {&cmds, &fHost};
}

std::filesystem::path AppFrame::safeNextFile() const {
  const std::string d = fHost.settingsDir() + "/safe-next";
  return std::filesystem::path(std::u8string(d.begin(), d.end()));
}

AppFrame::~AppFrame() {
  shutdown();
  if (settingsKeys().cmds == &cmds) settingsKeys() = {};
}

// What older versions saved for the look, carried over once: the default was called "flat" before 1.853, the theme "ilja" was
// there from 1.853 to 1.857 (a setting that names it goes back to its own default), and the background
// sliders are the theme's own Brightness and Warmth now.
static void carryOldLook(Prefs& p) {
  if (p.text("look.theme") == "flat") p.reset("look.theme");
  for (const char* id : {"look.theme", "look.dayTheme", "look.nightTheme"}) if (p.text(id) == "ilja") p.reset(id);
  const bool shade = !p.isDefault("look.bright") || !p.isDefault("look.tint") || !p.isDefault("look.tintHue");
  if (!shade) return;
  ThemeCode c = themeCodeOf(p.text("look.theme"));
  const bool light = c.light();
  auto had = [&](const char* id, double def) { return p.isDefault(id) ? def : p.number(id); };
  const double by = had("look.bright", 35) - 35, tint = had("look.tint", 25), hue = had("look.tintHue", 215);
  if (by) c.b = std::clamp((int)std::lround(c.b + by * (by > 0 ? 0.5 : 0.6)), light ? 55 : 0, light ? 100 : 54);
  if (tint != 25 || hue != 215) c.w = (int)std::lround(tint) * (hue < 110 || hue > 300 ? 1 : -1);
  for (const char* id : {"look.bright", "look.tint", "look.tintHue"}) p.reset(id);
  if (c != themeCodeOf(p.text("look.theme"))) p.set("look.theme", Json(printThemeCode(c)));
}

void AppFrame::begin() {
  fCrashed = guard.start();
  fSafe = guard.safeModeAdvised();
  std::error_code ec;
  if (std::filesystem::remove(safeNextFile(), ec)) fSafe = true;  // the last run asked for it
  prefs.load();
  carryOldLook(prefs);
  offerThemes();
  bool found = false;
  session = loadSession(host().settingsDir(), &found);
  perf.setDisplayHz(fHost.displayHz());
  if (fSafe) fWin.setTheme(Theme::kDefault);
  else applyLook();
  prefs.observe([this](const std::string& id) {
    if (id == "look.theme" && !fSwitching) {
      if (fLive) fLiveOwn = true;
      if (const int dark = fHost.systemDark(); dark >= 0 && prefs.flag("look.follow"))  // picked by hand: this half's theme from now on
        prefs.set(dark ? "look.nightTheme" : "look.dayTheme", Json(prefs.text("look.theme")));
    }
    if (id == "look.follow" || id == "look.dayTheme" || id == "look.nightTheme") followDay(true);
    if (id == "look.ownThemes") offerThemes();
    if (id == "look.stageLive") fLiveOwn = false;
    if (id == "look.theme" || id == "look.zoom" || id == "look.stageLive" || id == "look.safe" || id == "look.accentTrack") applyLook();
    if (fClock) static_cast<ClockView*>(fClock)->saveSoon();
  });
  if (fWin.root() && !fClock) fClock = fWin.root()->add<ClockView>(*this);
  cmds.install(fWin);
  updater.setFeeds({"https://github.com/Fortuan-Audio/Fortuan/releases/latest/download/fortuan-native-manifest.json",
                    "https://github.com/Audio-lab-DAW/Fortuan421/releases/latest/download/fortuan-native-manifest.json"});  // and the name before the rename
  updater.setOlderFeed("https://github.com/Fortuan-Audio/Fortuan/releases/download/older-versions/older-versions.json");
  updater.setOrigin("https://github.com/Audio-lab-DAW/", "https://github.com/Fortuan-Audio/");  // the account before and after its rename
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

void AppFrame::followDay(bool now) {
  const int dark = fHost.systemDark();
  if (dark == fWasDark && !now) return;
  fWasDark = dark;
  if (dark < 0 || !prefs.flag("look.follow")) return;
  fSwitching = true;
  prefs.set("look.theme", Json(prefs.text(dark ? "look.nightTheme" : "look.dayTheme")));
  fSwitching = false;
}

void AppFrame::applyLook() {
  followDay(false);
  std::string id = prefs.text("look.theme");
  if (fLive && !fLiveOwn && prefs.flag("look.stageLive")) id = "stage";
  const ThemeFlags f{prefs.flag("look.safe"), prefs.flag("look.accentTrack") ? fHue : -1};
  if (id != fWin.theme().id || !(f == themeFlags)) {
    themeFlags = f;
    fWin.setTheme(id);
  }
  float z = (float)prefs.number("look.zoom");
  if (z >= Window::kZoomMin && z <= Window::kZoomMax) fWin.setZoom(z);
}

void AppFrame::liveView(bool on) {
  if (on == fLive) return;
  fLive = on;
  fLiveOwn = false;
  if (prefs.flag("look.stageLive")) applyLook();
}

void AppFrame::trackColor(uint32_t color) {
  float L = 0, C = 0, h = -1;
  if (color) toOklch(color, L, C, h);
  if (C < 0.03f) h = -1;  // a grey track has no hue to give
  if (h == fHueTo) return;
  fHueFrom = fHue;
  fHueTo = h;
  if (!prefs.flag("look.accentTrack")) { fHue = h; fHueAt = -1; return; }
  if (fHueFrom < 0 || h < 0 || prefs.flag("look.reduceMotion") || !fClock) { fHue = h; fHueAt = -1; applyLook(); return; }
  fHueAt = 0;  // a short way round the circle in four steps, then nothing is asked for any more
  fHueStep = 0;
  fClock->animate();
}

bool AppFrame::hueStep(double now) {
  if (fHueAt < 0) return false;
  if (fHueAt == 0) fHueAt = now;
  const int step = std::min(4, (int)((now - fHueAt) / 0.04) + 1);
  if (step != fHueStep) {
    fHueStep = step;
    const float way = std::fmod(fHueTo - fHueFrom + 540.f, 360.f) - 180.f;
    fHue = step == 4 ? fHueTo : std::fmod(fHueFrom + way * (float)step / 4 + 360.f, 360.f);
    applyLook();
  }
  if (step == 4) fHueAt = -1;
  return step < 4;
}

void AppFrame::offerThemes() {
  const auto all = themeChoices(prefs);
  settingChoices()["look.dayTheme"] = all;
  settingChoices()["look.nightTheme"] = all;
}

void AppFrame::useThemeCode(const ThemeCode& c, const std::string& said) {
  prefs.set("look.theme", Json(printThemeCode(c)));
  if (!said.empty()) fWin.notify(said, 1);
}

bool AppFrame::themePicture(const std::string& path) {
  std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  ThemeCode c;
  if (bytes.empty() || !themeFromPicture(bytes, c)) return false;
  useThemeCode(c, "Theme from the picture. The sliders change it, Save as keeps it");
  return true;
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
    if (!openFirst.empty() && openProject && !fSafe) { openProject(std::exchange(openFirst, {})); *reopened = true; }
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
      int group = 0;
      for (auto& id : Theme::ids()) {
        if (const int g = builtInTheme(id)->group; g != group) {  // the main ones, the colours of other software, more
          group = g;
          ui::MenuItem line;
          line.label = "-";
          items.push_back(std::move(line));
        }
        ui::MenuItem m;
        m.label = builtInTheme(id)->name;
        m.check = true;
        m.checked = id == fWin.theme().id;
        m.run = [this, id] { prefs.set("look.theme", Json(id)); };
        items.push_back(std::move(m));
      }
      for (auto& o : ownThemes(prefs)) {  // the person's own, after the main ones
        ui::MenuItem m;
        m.label = o.name;
        m.check = true;
        m.checked = o.code == fWin.theme().id;
        m.run = [this, code = o.code] { prefs.set("look.theme", Json(code)); };
        const auto line = std::find_if(items.begin(), items.end(), [](const ui::MenuItem& i) { return i.label == "-"; });
        items.insert(line, std::move(m));
      }
      openMenu(fWin, std::move(items), {fWin.size().width() / 2 - 100, 80});
    }, Key::Unknown, 0, "colour skin look");
  C("theme.copyCode", "Copy the theme code", "View", [this] {
      fHost.setClipboardText(printThemeCode(themeCodeOf(prefs.text("look.theme"))));
      notices.post("Theme code copied", 1, Notices::Loud);
    }, Key::Unknown, 0, "share colour look");
  C("theme.pasteCode", "Use the theme code on the clipboard", "View", [this] {
      ThemeCode c;
      if (parseThemeCode(fHost.clipboardText(), c)) useThemeCode(c, "Theme " + printThemeCode(c));
      else notices.post("There is no theme code on the clipboard", 2, Notices::Loud);
    }, Key::Unknown, 0, "share colour look apply");
  C("theme.fromPicture", "Theme from a picture…", "View", [this] {
      fHost.openFileDialog([this](std::vector<std::string> p) {
        if (!p.empty() && !themePicture(p[0])) notices.post("That picture could not be read. PNG, JPEG and WebP work", 2, Notices::Loud);
      });
    }, Key::Unknown, 0, "image photo colours look");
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
  C("help.revert", "Revert to older version…", "Help", [this] {
      if (const std::string by = fHost.updatesBy(); !by.empty()) { notices.post("The " + by + " keeps this copy of Fortuan up to date.", 0, Notices::Loud); return; }
      if (!updater.hasIO()) { notices.post("Older versions are not available in this build", 0, Notices::Quiet); return; }
      openUpdates(fWin, updater, true);
    }, Key::Unknown, 0, "downgrade go back previous version old");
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
      fHost.setClipboardText("https://github.com/Fortuan-Audio/Fortuan/issues");
      notices.post("Address copied: github.com/Fortuan-Audio/Fortuan/issues. Open it in your browser and tell us there.", 0, Notices::Loud);
    }, Key::Unknown, 0, "bug issue feedback assistant ai inappropriate support");
  C("help.shortcuts", "Keyboard shortcuts", "Help", [this] { openKeySettings(fWin, prefs, [this](const std::string& id) { runFromSettings(id); }); },
    Key::Unknown, 0, "keys key sheet hotkeys change key set daw keyboard");
  C("view.notifications", "Notifications…", "View", [this] { notices.openList(); });
  C("edit.settingsSearch", "Search settings…", "View", [this] { openSettings(fWin, prefs, [this](const std::string& id) { runFromSettings(id); }, "", " "); });
}

}  // namespace fn::frame
