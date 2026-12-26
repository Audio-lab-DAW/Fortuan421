// Fortuan Native (task NUI stage 14): headless checks of the app frame (settings, palette, start screen, About, history,
// Time Machine, notifications, updater, performance report, crash guard, session restore).
//   fortuan_native_frame_test --out DIR      (exit code 0 = every check passed; PNGs of each window go to DIR)
#include "fn_version.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <thread>

#include "ai/net.h"
#include "core/app_core.h"
#include "core/shader_cache.h"
#include "frame/frame.h"
#include "frame/splash.h"
#include "pf421.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::frame;
using fn::ui::View;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

struct TestHost : Host {
  std::string clip, dir, app, by;
  std::string appPath() override { return app; }
  std::string updatesBy() override { return by; }
  bool quitAsked = false;
  std::string dialogPick = "/tmp/picked.421";
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({dialogPick}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override { quitAsked = true; }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int W = 1280, H = 800;
  Rig(const std::string& dir, const std::string& outDir, bool startup = false) : out(outDir) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 200, startup);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  AppFrame& fr() { return app->frame(); }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  }
  void settle(double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void shot(const std::string& name) {
    settle(0.4);
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  View* find(View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  View* findAny(const std::string& t) {
    auto ls = win().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (View* f = find(*it, t)) return f;
    return find(win().root(), t);
  }
  SkPoint centre(View* v) { SkRect r = v->winRect(); float z = win().zoom(); return {r.centerX() * z, r.centerY() * z}; }
  void click(View* v, int clicks = 1, int button = 0) {
    SkPoint p = centre(v);
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    app->pointer({PointerEvent::Down, p.x(), p.y(), button, clicks, 0});
    app->pointer({PointerEvent::Up, p.x(), p.y(), button, clicks, 0});
    frame();
  }
  void key(Key k, uint32_t mods = 0) { app->key({true, false, k, mods}); frame(); }
  void type(const std::string& s) { app->text({s, false}); frame(); }
  size_t layers() { return win().layers().size(); }
  void closeAll() { for (View* l : win().layers()) win().closeLayer(l); settle(0.3); }
};

fs::path gRoot;
std::string dirFor(const char* n) {
  fs::path p = gRoot / "state" / n;
  fs::remove_all(p);
  return p.string();
}

void testJsonAndStores() {
  bool ok = false;
  Json j = Json::parse(R"({"a":[1,2.5,true,null,"x\n\u00e9\ud83d\ude00"],"b":{"c":-3e2}})", &ok);
  check(ok && j.find("a")->a.size() == 5 && j.find("a")->a[4].s == "x\n\xc3\xa9\xf0\x9f\x98\x80", "JSON: escapes and surrogate pairs");
  check(Json::parse(j.dump(), &ok).dump() == j.dump() && ok, "JSON: dump then parse is stable");
  Json::parse("{\"a\":", &ok);
  check(!ok, "JSON: a cut-off file is refused");
  Json::parse("{\"a\":1} x", &ok);
  check(!ok, "JSON: trailing text is refused");

  std::string d = dirFor("prefs");
  {
    Prefs p(d);
    defineSettings(p);
    check(p.flag("general.splash") && p.number("look.zoom") == 1.0, "Prefs: defaults come from the schema");
    int seen = 0;
    p.observe([&](const std::string& id) { if (id == "look.zoom") ++seen; });
    p.set("look.zoom", Json(1.25));
    p.set("look.zoom", Json(1.25));
    check(seen == 1 && !p.isDefault("look.zoom"), "Prefs: observers hear a real change once");
    p.set("general.splash", Json(true));
    check(p.changedCount() == 1, "Prefs: a value equal to its default is not stored");
    check(p.save(), "Prefs: save");
    std::string t;
    readFile(d + "/settings.json", &t);
    check(t.find("splash") == std::string::npos && t.find("look.zoom") != std::string::npos, "Prefs: the file holds only changes");
  }
  {
    Prefs p(d);
    defineSettings(p);
    p.load();
    check(p.number("look.zoom") == 1.25, "Prefs: reload");
    writeFileAtomic(d + "/settings.json", "{ broken");
    Prefs q(d);
    defineSettings(q);
    check(!q.load() && q.number("look.zoom") == 1.0 && fs::exists(d + "/settings.json.bad"), "Prefs: a damaged file is moved aside, defaults used");
    writeFileAtomic(d + "/settings.json", R"({"values":{"look.zoom":"wide"}})");
    Prefs r(d);
    defineSettings(r);
    r.load();
    check(r.number("look.zoom") == 1.0, "Prefs: a value of the wrong kind is ignored");
  }
  {  // a saved theme, a theme code, and the default
    for (const char* id : {"dark", "orbit", "FT-60.40.-10.80.30"}) {
      std::ofstream(d + "/settings.json") << "{\"version\":1,\"values\":{\"look.theme\":\"" << id << "\"}}";
      Prefs r(d);
      defineSettings(r);
      r.load();
      check(r.text("look.theme") == id && r.isDefault("look.theme") == (std::string(id) == ui::Theme::kDefault), std::string("Prefs: a saved theme stays, ") + id);
    }
  }
  // schema sanity
  std::set<std::string> ids;
  bool unique = true;
  size_t rows = 0;
  for (auto& t : settingsSchema()) for (auto& r : t.rows) { rows++; if (hasValue(r)) { bool nw = ids.insert(r.id).second; if (!nw) std::printf("duplicate setting id %s\n", r.id.c_str()); unique &= nw; } }
  check(settingsSchema().size() >= 12 && unique && rows > 70, "Settings: 12 tabs or more, unique ids, " + std::to_string(rows) + " rows");

  Session s;
  for (int i = 0; i < 15; ++i) s.addRecent("/p/" + std::to_string(i % 13) + ".421");
  s.project = "/p/3.421";
  s.extra.set("arr", Json(5));
  d = dirFor("session");
  saveSession(d, s);
  bool found = false;
  Session s2 = loadSession(d, &found);
  check(found && s2.recent.size() == 12 && s2.recent[0] == "/p/1.421" && s2.project == "/p/3.421" && s2.extra.getNum("arr") == 5, "Session: recent list (12, newest first) and state round-trip");

  d = dirFor("crash");
  CrashGuard g(d);
  check(!g.start(), "CrashGuard: first start is clean");
  CrashGuard g2(d);
  check(g2.start() && g2.consecutiveCrashes() == 1, "CrashGuard: a start with no finish() is a crash");
  CrashGuard g3(d);
  g3.start();
  CrashGuard g4(d);
  g4.start();
  check(g4.safeModeAdvised() && g4.consecutiveCrashes() == 3, "CrashGuard: three in a row advise safe mode");
  g4.finish();
  CrashGuard g5(d);
  check(!g5.start() && g5.notes().find("did not end cleanly") != std::string::npos, "CrashGuard: a clean quit resets; notes are kept");
}

void testCommands(const std::string& out) {
  Rig r(dirFor("cmds"), out);
  Registry& reg = r.fr().cmds;
  check(reg.conflicts().empty(), "Commands: no two commands share a shortcut");
  auto m = reg.search("thm");
  check(!m.empty() && m[0].cmd->id.find("theme") != std::string::npos, "Palette search: 'thm' finds a theme command first (" + (m.empty() ? "" : m[0].cmd->id) + ")");
  check(fuzzyScore("zzz", "Next theme") < 0, "Palette search: letters that are not there match nothing");
  check(reg.search("settings").size() >= 1 && reg.search("").size() > 10, "Palette search: empty query lists everything");
  int ran = 0;
  CommandDef d;
  d.id = "test.run"; d.title = "Test run command"; d.group = "Test"; d.run = [&] { ++ran; };
  d.key = Key::J; d.mods = kPrimary;
  reg.add(d);
  reg.install(r.win());
  r.key(Key::J, kPrimary);
  check(ran == 1, "Commands: a registered shortcut runs the command");
  d.enabled = [] { return false; };
  reg.add(d);
  check(!reg.run("test.run") && ran == 1, "Commands: a disabled command does not run");
  d.enabled = nullptr;
  d.title = "Test run command";
  reg.add(d);

  r.key(Key::K, kPrimary);
  check(r.layers() == 1, "Palette: Cmd/Ctrl+K opens it");
  r.type("test run");
  r.shot("palette");
  r.key(Key::Enter);
  check(ran == 2 && r.layers() == 0, "Palette: typing then Enter runs the best match and closes");
  r.key(Key::K, kPrimary);
  r.key(Key::Down);
  r.key(Key::Escape);
  check(r.layers() == 0, "Palette: Escape closes it");
  r.key(Key::K, kPrimary);
  r.type("next theme");
  std::string t0 = r.win().theme().id;
  r.key(Key::Enter);
  check(r.win().theme().id != t0 && r.fr().prefs.text("look.theme") == r.win().theme().id, "Palette: 'next theme' changes the theme and the setting");
  auto items = reg.menuFor("View");
  check(!items.empty() && std::any_of(items.begin(), items.end(), [](const ui::MenuItem& i) { return i.label == "Command palette…" && !i.shortcut.empty(); }), "Menus: items and shortcut texts come from the registry");
}

void testSettings(const std::string& out) {
  std::string dir = dirFor("settings");
  {
    Rig r(dir, out);
    r.key(Key::Comma, kPrimary);
    check(r.layers() == 1, "Settings: Cmd/Ctrl+, opens the window");
    r.shot("settings-general");
    View* tg = r.findAny("Show tooltips with short explanations when hovering");
    check(tg != nullptr, "Settings: General rows are drawn from the schema");
    // the switch is a picture tile: a click turns it, a right-click offers the way back
    if (tg) r.click(tg);
    check(!r.fr().prefs.flag("general.tooltips"), "Settings: clicking a switch writes the setting");
    if (tg) r.click(tg, 1, 1);
    for (int i = 0; i < 20; ++i) r.frame();
    View* back = r.findAny("Put back to the default");
    check(back != nullptr, "Settings: a right-click on a changed switch offers its default");
    if (back) r.click(back);
    for (int i = 0; i < 20; ++i) r.frame();
    check(r.fr().prefs.flag("general.tooltips"), "Settings: that puts it back to the default");
    r.click(r.findAny("Look"));
    r.shot("settings-look");
    check(r.findAny("Interface size") != nullptr && r.findAny("Theme") != nullptr, "Settings: tabs switch the page");
    // search across tabs
    r.click(r.findAny("Search settings"));
    r.type("mono");
    check(r.findAny("Mono check: hear the mix in mono") != nullptr, "Settings: search finds a row of another tab");
    r.shot("settings-search");
    r.closeAll();
    // zoom and theme through the setting
    r.fr().prefs.set("look.zoom", Json(1.2));
    r.fr().prefs.set("look.theme", Json("light"));
    r.settle(1.0);
    check(std::fabs(r.win().zoom() - 1.2f) < 1e-4f, "Settings: Interface size changes the window");
    check(r.win().theme().id == "light" && r.win().theme().light, "Settings: Theme row switches the theme (" + r.win().theme().id + ")");
    auto ch = describeChanges(r.fr().prefs);
    check(ch.size() == 2 && ch[1].find("General › Interface size") == 0, "What is changed: lists every difference (" + (ch.empty() ? "" : ch[1]) + ")");
    r.settle(1.0);  // the debounced save
    check(fs::exists(dir + "/settings.json"), "Settings: saved 0.5 s after the last change");
    r.fr().shutdown();
  }
  Rig r2(dir, out);
  check(std::fabs(r2.win().zoom() - 1.2f) < 1e-4f, "Settings: the next start has the look from the file");
  r2.fr().shutdown();
  {  // the theme "ilja" was there from 1.853 to 1.857
    const std::string d = dirFor("gone-theme");
    fs::create_directories(d);
    std::ofstream(d + "/settings.json") << "{\"version\":1,\"values\":{\"look.theme\":\"ilja\",\"look.dayTheme\":\"ilja\",\"look.nightTheme\":\"ilja\"}}";
    Rig g(d, d);
    check(g.win().theme().id == ui::Theme::kDefault && g.fr().prefs.isDefault("look.theme") && g.fr().prefs.isDefault("look.dayTheme") && g.fr().prefs.isDefault("look.nightTheme") && !ui::builtInTheme("ilja"),
          "Prefs: a saved theme that is gone gives the default ones");
  }
}

void testPerf(const std::string& out) {
  PerfRecorder p;
  p.setDisplayHz(60);
  p.beginSegment("steady");
  for (int i = 0; i < 120; ++i) p.frame({1.0 + (i % 10) * 0.1, 0.5, 16.7}, 0.1);
  p.beginSegment("hitch");
  for (int i = 0; i < 60; ++i) p.frame({3.0, -1, i == 30 ? 50.0 : 16.7}, 0.5);
  p.endSegment();
  auto& segs = p.segments();
  check(segs.size() == 2 && std::fabs(segs[0].fps - 59.9) < 0.6 && segs[0].dropped == 0, "Perf: steady 60 fps, nothing dropped");
  check(segs[1].dropped == 1 && segs[1].intervalMax == 50.0 && segs[1].gpuAvg < 0, "Perf: one dropped frame found, GPU n/a when not reported");
  ReportHeader h{"0.1.0", "linux-x64", "CPU raster", "1280x800 pt", 60, {"engine: 12 % CPU"}};
  std::string rep = makeReport(h, p);
  check(rep.find("steady") != std::string::npos && rep.find("engine: 12 % CPU") != std::string::npos, "Perf: report text has steps and engine lines");
  check(makeReportJson(h, p).find("steps")->a.size() == 2, "Perf: report JSON");

  Rig r(dirFor("perf"), out);
  int started = 0, ended = 0;
  bool done = false;
  r.fr().benchmarkSteps = [&] {
    return std::vector<BenchStep>{{"idle", 0.5, [&] { ++started; }, [&] { ++ended; }}, {"open settings", 0.5, [&] { ++started; r.fr().cmds.run("app.settings"); }, [&] { ++ended; for (View* l : r.win().layers()) r.win().closeLayer(l); }}};
  };
  r.fr().cmds.run("help.benchmark");
  r.settle(2.5);
  done = !r.fr().benchmark().running();
  check(done && started == 2 && ended == 2 && r.fr().perf.segments().size() == 2, "Benchmark: steps run on the frame clock, one segment each");
  check(fs::exists(r.host.dir + "/benchmark-report.txt") && fs::exists(r.host.dir + "/benchmark-report.json"), "Benchmark: report files written");
  r.closeAll();
  r.fr().cmds.run("view.performance");
  r.shot("performance");
  check(r.layers() == 1, "Performance window opens");
  r.closeAll();
  r.fr().shutdown();
  const std::string rd = dirFor("restart");
  {  // Restart in safe mode: the next run starts as it came, the one after that normally
    Rig a(rd, out);
    int again = 0;
    a.fr().relaunch = [&] { ++again; return true; };
    a.fr().restart = AppFrame::RestartSafe;
    a.fr().shutdown();
    check(again == 1, "Restart starts a second copy after a clean end");
  }
  {
    Rig b(rd, out);
    check(b.fr().safeMode(), "Restart in safe mode: the next run is in safe mode");
    check(b.win().theme().id == ui::Theme::kDefault, "safe mode wears the default theme");
    int again = 0;
    b.fr().relaunch = [&] { ++again; return true; };
    b.fr().shutdown();
    check(again == 0, "a normal quit does not start the app again");
  }
  {
    Rig c(rd, out);
    check(!c.fr().safeMode(), "the run after safe mode starts normally");
    check(c.win().theme().id == "dark", "without a theme of the user's own the app starts in Dark");
    c.fr().shutdown();
  }
}

void testUpdater(const std::string& out) {
  check(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256: abc");
  check(sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256: empty");
  check(compareVersions("1.12", "1.9") > 0 && compareVersions("1.0", "1.0.0") == 0 && compareVersions("0.9.9", "1.0") < 0, "Versions compare by number, not text");
  std::string payload = "installer bytes";
  Json m = Json::object();
  m.set("version", "1.5").set("url", "https://x/y.zip").set("sha256", sha256Hex(payload)).set("size", (double)payload.size()).set("notes", "v1.5 New window\nv1.4 Older");
  Json win = Json::object();
  win.set("url", "https://x/y-setup.exe").set("sha256", sha256Hex(payload)).set("size", (double)payload.size());
  m.set("win", win);
  check(Manifest::parse(m, "mac-arm64").valid && Manifest::parse(m, "win-x64").url == "https://x/y-setup.exe", "Manifest: platform block picked (Windows reads 'win')");
  check(!Manifest::parse(m, "mac-x64").valid, "Manifest: an Intel Mac is never offered the Apple Silicon zip");
  Json bad = m; bad.set("sha256", "nothex");
  check(!Manifest::parse(bad, "mac-arm64").valid, "Manifest: an incomplete one reads 'still being published'");

  std::string d = dirFor("updater");
  fs::create_directories(d);
  int fetches = 0;
  bool installed = false, saved = false, corrupt = false;
  UpdateIO io;
  io.fetch = [&](const std::string& url, std::function<void(bool, std::string)> cb) {
    ++fetches;
    if (url.find("old-name") != std::string::npos) cb(false, "");
    else cb(true, m.dump());
  };
  io.download = [&](const std::string&, const std::string& dest, std::function<void(double)> progress, UpdateIO::Done cb) {
    std::ofstream(dest, std::ios::binary) << (corrupt ? "installer bytez" : payload);
    progress(0.5);
    cb(true, "");
  };
  io.beforeInstall = [&] { saved = !installed; };
  io.appSize = [] { return 212e6; };
  int quits = 0;
  io.quit = [&] { ++quits; };
  io.install = [&](const std::string&, const std::string&) { installed = true; };
  Updater u("1.2", "mac-arm64", d, io);
  u.setFeeds({"https://old-name/m.json", "https://new-name/m.json"});
  u.check();
  check(u.state() == Updater::Available && fetches == 2, "Updater: the second feed name is tried when the first fails");
  check(u.newSince().size() == 2 && u.newSince()[0].find("1.5") != std::string::npos, "Updater: 'new since' lists releases newer than this one");
  u.download();
  check(u.state() == Updater::Ready, "Updater: downloaded, size and sha256 checked");
  u.closing();
  check(!installed, "Updater: closing the app without the click installs nothing");
  u.installNow();
  check(!installed && saved && quits == 1, "Updater: the click keeps a version and asks the app to close; nothing is replaced yet");
  u.disarm();
  u.closing();
  check(!installed, "Updater: Cancel in the closing question keeps the old app");
  u.installNow();
  u.closing();
  check(installed, "Updater: the swap starts when the app closes");
  installed = false;
  u.closing();
  check(!installed, "Updater: it starts once");
  {
    // going back: only builds older than this one, checked like an update
    Json list = Json::object(), arr = Json::array();
    for (const char* v : {"1.3", "1.10", "1.2", "1.5"}) {
      Json e = m;
      e.set("version", v).set("build", 7).set("date", "2026-12-22").set("notes", std::string("v") + v + " Change");
      arr.push(e);
    }
    Json odd = m;
    odd.set("version", "1.1").set("url", "https://elsewhere/y.zip");
    arr.push(odd);
    list.set("versions", arr);
    UpdateIO bio = io;
    bio.fetch = [&](const std::string& url, std::function<void(bool, std::string)> cb) { cb(url.find("nothing") == std::string::npos, url.find("older") != std::string::npos ? list.dump() : m.dump()); };
    Updater b("1.5", "mac-arm64", d, bio);
    b.setBuild(9);
    b.setFeeds({"m.json"});
    b.setOrigin("https://x/");
    b.setOlderFeed("nothing");
    b.findOlder();
    check(b.olderState() == Updater::NoAnswer, "Going back: no answer is not an empty list");
    b.setOlderFeed("older.json");
    b.findOlder();
    check(b.olderState() == Updater::Listed && b.older().size() == 2 && b.older()[0].version == "1.3" && b.older()[1].version == "1.2", "Going back: only older versions from the project's page, newest first");
    std::string skip = "-";
    b.onRevert = [&](const std::string& s) { skip = s; };
    b.check();
    b.revert(b.older()[1]);
    check(b.state() == Updater::Ready && b.reverting() && b.manifest().version == "1.2" && skip == "-", "Going back: downloaded and checked, nothing changed yet");
    b.cancelRevert();
    check(b.state() == Updater::Idle && !b.reverting(), "Going back: Cancel stays with this version");
    b.revert(b.older()[0]);
    b.installNow();
    check(skip == "1.5 (build 9)", "Going back: the version left behind is not offered by itself any more");
    b.disarm();
    check(skip.empty(), "Going back: staying after all takes that away");
    corrupt = true;
    b.cancelRevert();
    b.revert(b.older()[0]);
    check(b.state() == Updater::Failed && b.reverting(), "Going back: a changed file is refused");
    corrupt = false;
    b.check();
    check(b.state() == Updater::UpToDate && !b.reverting(), "Going back: looking for updates starts over");
    installed = false;
  }
  {
    Updater o("1.2", "mac-arm64", d, io);
    o.setFeeds({"https://new-name/m.json"});
    o.setOrigin("https://github.com/Audio-lab-DAW/");
    o.check();
    check(o.state() == Updater::UpToDate && !o.error().empty(), "Updater: a download address outside the project's page is not offered");
    // the account may be renamed: a second address the project owns is accepted too
    Updater r("1.2", "mac-arm64", d, io);
    r.setFeeds({"https://new-name/m.json"});
    r.setOrigin("https://github.com/Audio-lab-DAW/", "https://x/");  // where the test's download lives
    r.check();
    check(r.state() == Updater::Available, "Updater: the second address is accepted");
    Updater b("1.5", "mac-arm64", d, io);
    b.setFeeds({"https://new-name/m.json"});
    m.set("build", 12);
    b.setBuild(11);
    b.check();
    check(b.state() == Updater::Available, "Updater: the same version built again is newer");
    Updater b2("1.5", "mac-arm64", d, io);
    b2.setFeeds({"https://new-name/m.json"});
    b2.setBuild(12);
    b2.check();
    check(b2.state() == Updater::UpToDate, "Updater: the same build is not");
    Updater q("1.2", "mac-arm64", d, io);
    q.setFeeds({"https://old-name/m.json"});
    q.check(true);
    check(q.state() == Updater::Idle && q.error().empty(), "Updater: looking by itself says nothing when offline");
  }
  Updater u2("1.2", "mac-arm64", d, io);
  u2.setFeeds({"https://new-name/m.json"});
  corrupt = true;
  u2.check();
  u2.download();
  check(u2.state() == Updater::Failed && u2.error().find("check") != std::string::npos && !fs::exists(u2.file()), "Updater: a changed file is refused and deleted");
  Updater u3("1.5", "mac-arm64", d, io);
  u3.setFeeds({"https://new-name/m.json"});
  u3.check();
  check(u3.state() == Updater::UpToDate, "Updater: same version = up to date");

  Rig r(dirFor("updwin"), out);
  corrupt = false;
  m.set("version", "99.5").set("notes", "v99.5 New window\nv99.4 A long line about something that got better in this version, longer than the window wants to show in one bullet\nv1.4 Older");
  r.fr().updater.setIO(io);
  r.fr().updater.setFeeds({"https://new-name/m.json"});
  r.fr().updater.setOrigin("");
  r.fr().updater.setBuild(0);  // this test program has a build number on a build machine
  r.fr().checkUpdatesQuietly();
  check(r.fr().updater.state() == Updater::Idle, "A copy built by hand does not look by itself");
  r.fr().updater.setBuild(1);
  bool playing = true;
  r.fr().updateBusy = [&] { return playing; };
  r.fr().checkUpdatesQuietly();
  check(r.fr().updater.state() == Updater::Idle, "It does not look while the song plays");
  playing = false;
  r.fr().prefs.set("general.checkUpdates", Json(false));
  r.fr().checkUpdatesQuietly();
  check(r.fr().updater.state() == Updater::Idle, "Settings: Look for new versions by itself = off");
  r.host.by = "Microsoft Store";
  r.fr().cmds.run("help.checkUpdates");
  r.settle(0.3);
  check(r.fr().updater.state() == Updater::Idle && r.findAny("The Microsoft Store keeps this copy of Fortuan up to date.") != nullptr,
        "The Store's copy: Check for updates says who does it");
  r.host.by.clear();
  r.fr().cmds.run("help.report");
  check(r.host.clip == "https://github.com/Fortuan-Audio/Fortuan/issues", "Report a problem copies the address");
  r.fr().prefs.set("general.checkUpdates", Json(true));
  r.fr().checkUpdatesQuietly();
  r.settle(0.3);
  check(r.findAny("Later") != nullptr, "It finds a new version by itself and shows it");
  r.click(r.findAny("Later"));
  r.settle(0.3);
  check(r.findAny("updates") == nullptr && r.fr().prefs.text("updates.later") == "99.5 (build 12)", "Later closes the window and remembers the version");
  r.fr().updater.onFound();
  r.settle(0.1);
  check(r.findAny("updates") == nullptr, "The same version does not come back by itself that day");
  r.fr().prefs.set("updates.later", Json(""));
  r.fr().cmds.run("app.about");
  r.settle(0.3);
  r.fr().updater.onFound();
  r.fr().checkUpdatesQuietly();
  r.settle(0.3);
  check(r.findAny("updates") == nullptr, "Found while another window is open: no second window on top");
  r.closeAll();
  r.settle(0.5);
  r.fr().checkUpdatesQuietly();
  r.settle(0.3);
  check(r.findAny("updates") != nullptr, "It is shown the next time the app comes to the front");
  r.closeAll();
  r.settle(0.3);
  r.fr().cmds.run("help.checkUpdates");
  r.settle(0.3);
  check(r.findAny("New update available") != nullptr, "Updates window: 'New update available'");
  r.shot("updates");
  check(r.findAny("Installed") != nullptr && r.findAny("99.5") != nullptr && r.findAny("Last checked") != nullptr && r.findAny("Today") != nullptr, "Updates window: installed, newest and last checked stand in their boxes");
  check(r.findAny("• New window") != nullptr && r.findAny("• Older") == nullptr, "Updates window: short points, only what is newer than this version");
  check(r.findAny("Fortuan is 212 MB on this computer") != nullptr, "Updates window: the size of the app");
  check(r.fr().prefs.number("updates.checked") > 1.6e9, "The time of the last look is kept");
  r.click(r.findAny("Update now"));
  r.settle(0.3);
  check(r.findAny("Ready to install 99.5") != nullptr, "Updates window: Update now downloads, then offers the restart");
  r.shot("updates-ready");
  r.click(r.findAny("Restart and update"));
  check(quits == 4, "Updates window: only Restart and update closes the app");
  r.closeAll();
  r.fr().shutdown();

  {
    Json list = Json::object(), arr = Json::array();
    const std::string cur = FN_DAW_VERSION;
    for (int i = 12; i > 0; --i) {
      const std::string v = "1.8" + std::string(i < 10 ? "0" : "") + std::to_string(i);
      Json e = m;
      std::string notes;
      for (int k = 0; k < 1 + i % 6; ++k) notes += "v" + v + " The devices panel and the transport bar float over the arrangement again, and the tracks show through behind them, number " + std::to_string(k) + "\n";
      e.set("version", v).set("build", 100 + i).set("date", "2026-12-22").set("notes", notes);
      arr.push(e);
    }
    list.set("versions", arr);
    UpdateIO wio = io;
    wio.fetch = [&](const std::string& url, std::function<void(bool, std::string)> cb) { cb(true, url.find("older-versions") != std::string::npos ? list.dump() : m.dump()); };
    m.set("version", cur).set("build", 1);
    Rig w(dirFor("updback"), out);
    w.fr().updater.setIO(wio);
    w.fr().updater.setOrigin("");
    w.fr().updater.setBuild(1);
    w.fr().cmds.run("help.checkUpdates");
    w.settle(0.3);
    w.shot("updates-newest");
    w.click(w.findAny("Revert to older version…"));
    w.settle(0.3);
    check(w.findAny("version 1.812") != nullptr && w.findAny("version 1.801") != nullptr && w.findAny("Revert to 1.812") != nullptr, "Older versions: one line each, the newest of them picked");
    w.shot("updates-older");
    w.click(w.findAny("Back"));
    w.settle(0.3);
    check(w.findAny("Revert to 1.812") == nullptr && w.findAny("updates") != nullptr, "Older versions: Back leaves the list, the window stays");
    w.closeAll();
    w.fr().cmds.run("help.revert");
    w.settle(0.3);
    w.click(w.findAny("Close"));
    check(w.findAny("updates") == nullptr, "Help > Revert to older version: Close closes the window");
    w.fr().cmds.run("help.revert");
    w.settle(0.3);
    const SkRect at = w.findAny("version 1.810")->winRect();
    w.click(w.findAny("version 1.810"));
    w.settle(0.3);
    check(w.findAny("Revert to 1.810") != nullptr && w.findAny("New in 1.810") != nullptr && w.fr().updater.state() != Updater::Ready, "Help > Revert to older version: a click picks a version and shows what was new in it");
    check(w.findAny("version 1.810")->winRect() == at, "Older versions: the list stays in its place when another line is picked");
    w.shot("updates-older-picked");
    for (int i = 0; i < 20; ++i) w.key(Key::Down);
    check(w.findAny("Revert to 1.801") != nullptr, "Older versions: the arrow keys go to the end of the list");
    w.settle(0.3);
    w.shot("updates-older-end");
    for (int i = 0; i < 20; ++i) w.key(Key::Up);
    w.settle(0.3);
    w.click(w.findAny("Revert to 1.812"));
    w.settle(0.3);
    check(w.findAny("Ready to go back to 1.812") != nullptr && quits == 4, "Older versions: the button downloads the picked one, nothing closes");
    w.shot("updates-back");
    w.click(w.findAny("Restart and go back"));
    check(quits == 5, "Older versions: only Restart and go back closes the app");
    const std::string left = cur + " (build 1)";
    check(w.fr().prefs.text("updates.skip") == left, "Older versions: the version left behind is remembered");
    w.closeAll();
    w.fr().shutdown();
    Rig k(dirFor("updback2"), out);
    k.fr().updater.setIO(wio);
    k.fr().updater.setOrigin("");
    k.fr().prefs.set("updates.skip", Json("99.5 (build 12)"));
    m.set("version", "99.5").set("build", 12);
    k.fr().updater.setBuild(1);
    k.fr().checkUpdatesQuietly();
    k.settle(0.3);
    check(k.findAny("updates") == nullptr, "After going back that version does not come up by itself");
    k.fr().cmds.run("help.checkUpdates");
    k.settle(0.3);
    check(k.findAny("Update now") != nullptr, "By hand it is still offered");
    k.closeAll();
    k.fr().shutdown();
  }

  // the real start: the system says "in front" before the first frame and again while the splash covers the window
  Rig s(dirFor("updstart"), out, true);
  s.fr().updater.setIO(io);
  s.fr().updater.setFeeds({"https://new-name/m.json"});
  s.fr().updater.setOrigin("");
  s.fr().updater.setBuild(1);
  s.app->appShown(true);
  s.settle(0.5);
  s.app->appShown(true);
  check(s.fr().updater.state() == Updater::Idle && s.findAny("Splash") != nullptr, "At the start it does not look before the splash is gone");
  if (View* v = s.findAny("Splash")) {
    const SkRect r = v->winRect();
    const SkSize w = v->window()->size();
    check(r.left() <= 0 && r.top() <= 0 && r.right() >= w.width() && r.bottom() >= w.height(), "The splash covers the window from edge to edge");
  }
  s.settle(5);
  check(s.findAny("updates") != nullptr, "After the splash it looks, and the window opens");
  s.closeAll();
  s.fr().shutdown();
}

#if defined(__linux__)
// The start as the platforms run it: prepare() decides whether a frame is drawn, and the answer comes from the worker thread.
void testUpdateAtStart(const std::string& out) {
  struct SlowHttp : fn::ai::Http {
    fn::ai::HttpResponse send(const fn::ai::HttpRequest& r) override {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      std::printf("     asked for %s\n", r.url.c_str());
      const std::string h(64, 'a');
      return {200, "{\"version\":\"99.5\",\"build\":12,\"url\":\"https://github.com/Audio-lab-DAW/x.zip\",\"sha256\":\"" + h + "\",\"size\":1000,\"notes\":\"v99.5 New\"}", ""};
    }
  };
  fn::ai::testHttp = []() -> std::unique_ptr<fn::ai::Http> { return std::make_unique<SlowHttp>(); };
  TestHost host;
  host.dir = dirFor("updreal");
  host.app = host.dir + "/app";
  fs::create_directories(host.app);
  auto app = std::make_unique<AppCore>(host, 200, true);
  app->frame().updater.setBuild(1);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1280, 800, SkColorSpace::MakeSRGB()));
  app->appShown(true);
  app->ui().notify("The sound output did not open", 3);  // a line in the corner is no open window
  int drawn = 0;
  bool open = false;
  for (double now = 100; now < 107 && !open; now += 1 / 60.0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
    if (!app->needsFrame(now) || !app->prepare(1280, 800, 1, now)) continue;
    app->draw(surf->getCanvas(), 1280, 800, 1, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
    ++drawn;
    for (View* l : app->ui().layers()) open |= l->describe() == "updates";
  }
  std::printf("     %d frames drawn, updater %s\n", drawn, Updater::stateName(app->frame().updater.state()));
  check(open, "The real start: the update window opens by itself once the answer is there");
  app->frame().shutdown();
  app.reset();
  fn::ai::testHttp = nullptr;
}
#endif

void testPanels(const std::string& out) {
  Rig r(dirFor("panels"), out);
  // history
  struct H : HistoryModel {
    std::vector<HistoryEntry> u{{"Moved", "Kick", "1 bar later"}, {"Added", "Track 2", ""}, {"Deleted", "Clip", "3 notes"}}, rd{{"Muted", "Bass", ""}};
    int jumped = 0;
    std::vector<HistoryEntry> undoList() const override { return u; }
    std::vector<HistoryEntry> redoList() const override { return rd; }
    void jump(int s) override { jumped = s; }
  } hm;
  r.fr().history = &hm;
  for (int dir : {-1, 1}) {  // the web app's two lists: right-click Undo, right-click Redo
    View* v = openHistory(r.app->ui(), hm, {40, 60}, dir, [] {});
    r.frame();
    r.shot(dir < 0 ? "history-undo" : "history-redo");
    r.app->ui().closeLayer(v);
    r.frame();
  }
  check(agoText(2) == "now" && agoText(130) == "2 min ago" && agoText(7300) == "2 h ago", "History: how long ago");
  r.fr().cmds.run("edit.undoHistory");
  r.shot("history");
  check(r.layers() == 1, "History: the pop-up opens");
  View* row = r.findAny("Added Track 2");
  r.click(row);
  check(hm.jumped == -2 && r.layers() == 0, "History: clicking a row goes back that many steps in one jump");

  // Time Machine
  std::string tmd = dirFor("tm");
  {
    TimeMachine tm(tmd, 3);
    for (int i = 0; i < 5; ++i) tm.add(i == 3 ? "Before update" : "Saved", "project v" + std::to_string(i), 1.7e9 + i * 600);
    check(tm.list().size() == 3 && tm.list().back().id == 5, "TimeMachine: keeps 3, the newest among them");
    check(tm.add("Saved", "project v4", 1.7e9 + 9999).id == 5 && tm.list().size() == 3, "TimeMachine: an unchanged song makes no new version");
    bool keptBefore = false;
    for (auto& s : tm.list()) keptBefore |= s.label == "Before update";
    check(keptBefore, "TimeMachine: 'Before…' versions are pruned last");
    TimeMachine tm2(tmd, 3);
    std::string data;
    check(tm2.list().size() == 3 && tm2.read(5, &data) && data == "project v4", "TimeMachine: the list and files survive a restart");
  }
  {  // a tree of versions: thinning, forks, hearts, what survives a restart
    std::string d2 = dirFor("tm2");
    TimeMachine tm(d2, 8);
    auto mk = [&](const char* kind, const std::string& label, int k, double t) {
      Snapshot s;
      s.kind = kind; s.label = label; s.song = "/a.421"; s.name = "a"; s.tracks = 2; s.clips = 3; s.bpm = 128;
      return tm.add(s, "/a.421\n{\"bpm\":" + std::to_string(120 + k) + ",\"tracks\":[{\"name\":\"Kick\",\"color\":\"#ff0000\",\"clips\":[{\"start\":0,\"len\":" + std::to_string(4 + k) + "}]}]}", t);
    };
    const Snapshot named = mk("manual", "First idea", 0, 1.7e9);
    for (int k = 1; k <= 30; ++k) mk("auto", "", k, 1.7e9 + k * 60);
    check(tm.list().size() == 8 && tm.find(named.id) && tm.list().back().bpm == 128, "TimeMachine: thinned to 8, the named one stays");
    check(tm.list()[7].time - tm.list()[6].time < tm.list()[2].time - tm.list()[1].time, "TimeMachine: recent work stays dense, old work sparse");
    tm.setHead(named.id);
    const Snapshot fork = mk("auto", "", 77, 1.7e9 + 9000);
    check(fork.parent == named.id && tm.find(fork.id)->head && !tm.find(named.id)->head, "TimeMachine: carrying on from an old version forks");
    std::string d;
    SongSketch sk;
    check(tm.read(fork.id, &d) && sketchSong(d, sk) && sk.bpm == 197 && sk.tracks.size() == 1 && sk.end == 81, "TimeMachine: a packed version reads back and gives its picture");
    Snapshot q = *tm.find(fork.id);
    q.fav = true; q.stars = 4;
    tm.change(q);
    TimeMachine again(d2, 8);
    check(again.find(fork.id) && again.find(fork.id)->fav && again.find(fork.id)->stars == 4 && again.find(fork.id)->parent == named.id && again.find(fork.id)->head,
          "TimeMachine: hearts, stars, forks survive a restart");
    again.moveSong("/a.421", "/b.421");
    check(again.listOf("/b.421").size() == again.list().size() && again.listOf("/a.421").empty(), "TimeMachine: the versions follow the song's file");
  }
  {  // the window, over a song edited in the app
    Rig a(dirFor("tmwin"), out);
    a.app->newSong("beat");
    song::Song* S = a.app->arrangement()->song();
    auto later = [&](double s) { a.settle(s); a.app->pointer({PointerEvent::Move, 700, 300}); a.settle(0.1); };  // versions wait for a frame, no timer
    auto& tm = a.fr().timeMachine;
    const size_t n0 = tm.list().size();
    S->setBpm(131);
    a.app->arrangement()->edited(true);
    a.settle(3);
    check(tm.list().size() == n0, "Time Machine: no version while you may still be editing");
    later(4);
    check(tm.list().size() == n0 + 1 && tm.list().back().head, "Time Machine: a version some seconds after the last change");
    later(8);
    check(tm.list().size() == n0 + 1, "Time Machine: and only one");
    S->setBpm(144);
    a.app->arrangement()->edited(true);
    later(7);
    a.fr().cmds.run("project.timeMachine");
    a.settle(1.5);
    View* w = a.win().topLayer();
    check(w && w->describe() == "Time Machine" && !a.findAny("Go back to this moment"), "Time Machine: opens at the version you are on");
    auto key = [&](Key k) { KeyEvent e; e.key = k; a.win().key(e); a.settle(0.3); };
    key(Key::Left);
    View* back = a.findAny("Go back to this moment");
    check(back != nullptr, "Time Machine: the arrow key goes to the older version");
    key(Key::Num4);
    key(Key::H);
    int starred = 0;
    for (auto& s : tm.list()) starred += s.stars == 4 && s.fav;
    check(starred == 1, "Time Machine: 4 and H give stars and a heart");
    const size_t n1 = tm.list().size();
    a.click(a.findAny("Go back to this moment"));
    a.settle(0.5);
    check(S->bpm == 131 && a.win().topLayer() == w, "Time Machine: back to that moment, the window stays");
    check(tm.list().size() == n1, "Time Machine: the present was kept already, no double");
    later(8);
    check(tm.list().size() == n1, "Time Machine: going back alone makes no version");
    S->setBpm(150);
    a.app->arrangement()->edited(true);
    later(7);
    a.fr().cmds.run("project.snapshot");
    std::map<int, int> kids;
    for (auto& s : tm.list()) if (s.parent) ++kids[s.parent];
    bool fork = false;
    for (auto& k : kids) fork |= k.second > 1;
    check(fork, "Time Machine: a change after going back grows a fork");
    a.settle(1.5);
    a.shot("timemachine");
    a.click(a.findAny("♥ Favourites"));
    a.settle(0.3);
    a.shot("timemachine-fav");
    a.click(a.findAny("All"));
    a.click(a.findAny("Name this version…"));
    a.settle(0.3);
    a.win().text({"Bright mix", false});
    key(Key::Enter);
    a.settle(0.3);
    bool nm = false;
    for (auto& s : tm.list()) nm |= s.label.find("Bright mix") != std::string::npos && s.kind == "manual";
    check(nm, "Time Machine: a version gets a name");
    SkRect r0 = w->winRect();
    PointerEvent e;
    e.x = r0.left() + 300; e.y = r0.top() + 20; e.kind = PointerEvent::Down;
    a.win().pointer(e);
    e.x -= 40; e.y += 15; e.kind = PointerEvent::Move;
    a.win().pointer(e);
    e.kind = PointerEvent::Up;
    a.win().pointer(e);
    a.settle(0.2);
    check(w->winRect().left() < r0.left() && a.fr().session.extra.find("timeMachine"), "Time Machine: its title moves the window and the place is remembered");
    a.fr().cmds.run("project.timeMachine");
    a.settle(0.2);
    check(a.layers() == 0, "Time Machine: its button again closes it");
    a.fr().shutdown();
  }

  // start screen
  std::string newKey, opened;
  r.fr().newProject = [&](const Template& t) { newKey = t.key; };
  r.fr().openProject = [&](const std::string& p) { opened = p; };
  const std::string songs = out + "/start/Music";
  fs::create_directories(songs);
  for (const char* n : {"/Fractals.421", "/Demo.421"}) std::ofstream(songs + n) << "song";
  r.fr().session.recent = {songs + "/Fractals.421", songs + "/Demo.421", "/gone/Old.421"};
  int asked = 0;
  r.fr().songPicture = [&](const std::string& p, int w) -> sk_sp<SkImage> {
    ++asked;
    if (p.find("Demo") != std::string::npos) return nullptr;
    auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, w * 9 / 16));
    s->getCanvas()->clear(0xff40a060);
    return s->makeImageSnapshot();
  };
  r.fr().cmds.run("file.start");
  r.settle(0.3);
  r.shot("start");
  check(asked == 2, "Start screen: each recent song is asked for its picture once, a missing file is not (" + std::to_string(asked) + ")");
  check(r.findAny("Old The file is not there any more") != nullptr, "Start screen: a song whose file is gone says so");
  {
    View* k = r.findAny("Fractals Music");
    check(k && k->winRect().width() > 280 && k->winRect().height() > 160, "Start screen: the song's picture is large");
  }
  check(r.findAny("Beatmaking Drums, bass and music groups, vocal chops, FX, reverb and delay returns.") != nullptr, "Start screen: the five built-in templates are listed");
  r.click(r.findAny("Songwriter Vocal, guitar, piano, drums and bass with the song form marked out."));
  check(newKey == "song" && r.layers() == 0, "Start screen: a template starts a new project");
  r.fr().cmds.run("file.start");
  r.settle(0.1);
  r.click(r.findAny("Fractals Music"));
  check(opened == songs + "/Fractals.421", "Start screen: a recent project opens");
  r.fr().cmds.run("file.start");
  r.settle(0.1);
  r.click(r.findAny("Open a file…"));
  check(opened == "/tmp/picked.421" && r.fr().session.recent[0] == "/tmp/picked.421", "Start screen: Open a file uses the dialog and joins the recent list");

  // About
  r.fr().cmds.run("app.about");
  r.shot("about");
  check(r.findAny("Mix in 3D") != nullptr && r.findAny("Stem splitter") != nullptr && r.findAny("Check for updates") != nullptr, "About: the main features and Check for updates are shown");
  check(r.findAny("Synapse") == nullptr && r.findAny("Copy details") == nullptr, "About: the rest waits behind More features");
  r.click(r.findAny("More features"));
  r.settle(0.4);
  r.shot("about-more");
  check(r.findAny("Synapse") != nullptr && r.findAny("421Thalamus") != nullptr && r.findAny("Mix in 3D") == nullptr, "About: More features shows the whole list instead");
  r.click(r.findAny("Copy details"));
  check(r.host.clip.find("Fortuan ") == 0 && r.host.clip.find("0.1.0") != std::string::npos, "About: Copy details");
  r.click(r.findAny("Back"));
  r.settle(0.4);
  check(r.findAny("Mix in 3D") != nullptr && r.findAny("Synapse") == nullptr, "About: Back shows the main features again");
  r.closeAll();

  // notifications
  Notices& n = r.fr().notices;
  check(n.post("Saved", 1) && r.layers() == 1, "Notices: a result shows a card");
  r.settle(0.3);
  check(!n.post("Tip: try Capture 3", 0, Notices::Once) == false, "Notices: a tip shows once");
  check(!n.post("Tip: try Capture 7", 0, Notices::Once), "Notices: the same tip (other digits) does not show again");
  check(!n.post("Autosaved", 0, Notices::Quiet) && n.unread() == 2, "Notices: quiet ones only go to the bell list");
  r.fr().prefs.set("general.notifications", Json("important"));
  check(!n.post("Done", 1) && n.post("Check the output", 2), "Notices: 'only warnings and errors'");
  r.fr().prefs.set("general.notifications", Json("off"));
  check(!n.post("Info", 2) && n.post("Disk full", 3), "Notices: off hides everything except errors");
  r.fr().prefs.reset("general.notifications");
  r.closeAll();
  r.fr().cmds.run("view.notifications");
  r.shot("bell");
  check(r.findAny("Autosaved") != nullptr, "Notices: the bell lists the quiet ones");
  r.closeAll();

  // accessibility basics
  auto tree = accessTree(r.win());
  check(tree.size() > 20 && focusableCount(r.win()) > 10, "Accessibility: the tree lists labelled and focusable views (" + std::to_string(tree.size()) + ")");
  r.fr().cmds.run("app.about");
  auto tree2 = accessTree(r.win());
  check(!tree2.empty() && tree2[0].modal, "Accessibility: an open window is read first");
  r.closeAll();
  r.fr().shutdown();
}

// The splash is the loading screen: the loading runs in steps and the cartouche of the wall wakes while a step waits (a
// song file being read on another thread), then the card stays a second and goes (Ilja, 23 and 24 Dec 2026).
void testSplashLoading(const std::string& out) {
  Rig r(dirFor("splash-loading"), out);
  r.settle(0.3);
  int calls = 0;
  bool loaded = false, gone = false;
  fn::frame::openSplash(r.win(), [&] { ++calls; return loaded; }, [&] { gone = true; });
  auto picture = [&] {
    r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now, true);
    SkPixmap pm;
    r.surf->peekPixels(&pm);
    return std::string((const char*)pm.addr(), pm.computeByteSize());
  };
  // how bright the wall is beside the cartouche and in it (the window is 1280 wide or so, the card in its middle)
  auto light = [&] {
    picture();
    SkPixmap pm;
    r.surf->peekPixels(&pm);
    double pill = 0, beside = 0;
    for (int i = -30; i <= 30; i += 3) {
      const SkColor p = pm.getColor(r.W / 2 - 90 + i, r.H / 2 - 95), b = pm.getColor(r.W / 2 + i, r.H / 2 - 122);
      pill += SkColorGetG(p) / 21.0;
      beside += SkColorGetG(b) / 21.0;
    }
    return std::pair<double, double>(pill, beside);
  };
  auto keep = [&](const char* name) {
    picture();
    SkPixmap pm;
    r.surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  r.settle(0.2);
  const std::string a = picture();
  const auto asleep = light();
  keep("splash-asleep");
  const int c0 = calls;
  r.settle(0.5);
  check(calls > c0 + 20 && r.findAny("Splash") != nullptr && !gone, "Splash: the loading is asked on every frame until it is done");
  check(picture() != a, "Splash: the light moves while the loading runs");
  r.app->pointer({PointerEvent::Down, 600, 400, 0, 1, 0});
  r.settle(1.5);
  check(r.findAny("Splash") != nullptr && !gone, "Splash: it stays while the loading runs, a click does not end it");
  loaded = true;
  r.settle(0.9);
  check(r.findAny("Splash") != nullptr && !gone, "Splash: loaded, it stays for a second");
  const auto awake = light();
  keep("splash-awake");
  check(awake.first > 225 && awake.first > asleep.first + 25 && awake.second > asleep.second + 25,
        "Splash: the cartouche is awake by then and lights the wall (" + std::to_string((int)asleep.first) + " to " + std::to_string((int)awake.first) + ", beside it " +
            std::to_string((int)asleep.second) + " to " + std::to_string((int)awake.second) + ")");
  r.settle(1.2);
  check(r.findAny("Splash") == nullptr && gone, "Splash: then it goes away");
  r.fr().shutdown();
}

void testStartup(const std::string& out) {
  std::string d = dirFor("startup");
  const std::string lastPath = (fs::temp_directory_path() / "fn_frame_last.421").string();
  {
    Rig r(d, out, true);
    r.settle(0.3);
    // the splash shows first (the start-up work runs under it): Ilja's wall whose cartouche wakes (24 Dec 2026)
    check(r.findAny("Splash") != nullptr && r.findAny("New project") == nullptr, "Start-up: the splash shows first");
    {
      r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now, true);
      SkPixmap a;
      r.surf->peekPixels(&a);
      SkBitmap first;
      first.allocPixels(a.info());
      a.readPixels(first.pixmap());
      int stone = 0, all = 0;
      for (int y = r.H / 2 - 200; y < r.H / 2 + 200; y += 4) for (int x = r.W / 2 - 300; x < r.W / 2 + 300; x += 4) { const SkColor c = first.getColor(x, y); ++all; stone += SkColorGetR(c) > SkColorGetB(c) + 25; }
      check(stone > all * 7 / 10, "Splash: the torch-lit wall is drawn (" + std::to_string(stone) + " of " + std::to_string(all) + ")");
      r.shot("splash");
      SkPixmap b;
      r.surf->peekPixels(&b);
      check(r.findAny("Splash") != nullptr && std::memcmp(first.getPixels(), b.addr(), b.computeByteSize()) != 0, "Splash: its light moves while the card stays");
    }
    check(r.findAny("Fortuan 4:2:1 " + fn::frame::artVersionLine()) == nullptr, "Start-up: the splash is one view (no labels)");
    r.settle(1.6);
    // Ilja 21 Dec: no start screen by default, the app goes straight into the arrangement
    check(r.findAny("Splash") == nullptr && r.findAny("New project") == nullptr, "Start-up: no start screen after the splash (off by default)");
    r.closeAll();
    r.fr().cmds.run("app.about");
    r.settle(0.2);
    check(r.findAny("Fortuan 4:2:1 " + fn::frame::artVersionLine()) != nullptr, "About: the window opens with the version (" + fn::frame::artVersionLine() + ")");
    r.shot("about-art");
    r.closeAll();
    r.fr().cmds.run("app.settings");
    r.settle(0.2);
    check(r.findAny("Fortuan " + fn::frame::artVersionLine()) != nullptr, "Settings: the card shows the turning axolotl, the name and the version");
    r.shot("settings-card");
    r.click(r.findAny("Fortuan " + fn::frame::artVersionLine()));
    r.settle(0.2);
    check(r.findAny("Check for updates") != nullptr && r.findAny("Mix in 3D") != nullptr, "Settings: a click on the card opens the About page");
    r.closeAll();
    r.fr().session.project = lastPath;
    r.fr().session.addRecent(lastPath);
    r.fr().prefs.set("general.startScreen", Json(false));
    r.fr().shutdown();
  }
  {  // a real (tiny) song: stage 6 opens it in the arrangement
    fm::Value song;
    std::string err, bytes;
    fm::json::read(R"({"bpm":120,"tracks":[{"id":"a","name":"Kick","kind":"inst","clips":[]}]})", song, err, fm::pf::fileJson());
    fm::pf::PieceCache cache;
    fm::pf::SaveInfo info;
    info.name = "t";
    fm::pf::pack(song, fm::Value(), nullptr, info, cache, bytes, err);
    std::ofstream(lastPath, std::ios::binary) << bytes;
  }
  {
    Rig r(d, out, true);
    r.settle(2.6);  // the splash dives out after 1.4 s + 0.8 s; the project opened under it
    check(r.app->files().size() == 1 && r.app->files()[0] == lastPath && r.layers() == 0, "Start-up: the last project is reopened (session restore)");
    // an unclean end: do not call shutdown
    r.fr().guard.note("simulated");
    r.host.dir = d;
    r.app.release();  // leaks on purpose: the destructor would finish() the guard
  }
  {
    Rig r(d, out, true);
    r.settle(0.3);
    check(r.findAny("Start in safe mode?") != nullptr, "Crash guard: the next start offers safe mode");
    r.shot("crash-offer");
    r.click(r.findAny("Start normally"));
    r.settle(0.2);
    check(!r.fr().safeMode(), "Crash guard: 'Start normally' keeps the look");
    r.fr().shutdown();
  }
}

// task W1-C: the parts the web app's menus had: headings, second lines, chips, colours, entries that stay
void testMenuParts(const std::string& out) {
  Rig r(dirFor("menuparts"), out);
  int chip = -1, kept = 0;
  SkColor got = 0;
  std::vector<ui::MenuItem> m(5);
  m[0].label = "Heading";
  m[0].head = true;
  m[1].label = "Two lines";
  m[1].sub = "The small second one";
  m[1].check = m[1].checked = m[1].keep = true;
  m[1].run = [&] { ++kept; };
  m[2].label = "Grid";
  m[2].chips = true;
  for (int k = 0; k < 4; ++k) {
    ui::MenuItem q;
    q.label = "1/" + std::to_string(4 << k);
    q.check = true;
    q.checked = k == 1;
    q.run = [&chip, k] { chip = k; };
    m[2].kids.push_back(q);
  }
  m[3].label = "Colour";
  m[3].swatches = {0xff4cc9f0, 0xff7a8bff, 0xffb583ff, 0xfff472b6};
  m[3].swatch = m[3].swatches[1];
  m[3].pick = [&](SkColor c) { got = c; };
  m[4].label = "Last";
  auto open = [&] { ui::openMenu(r.app->ui(), m, {300, 300}); r.settle(0.2); };
  auto click = [&](float x, float y) {
    r.app->pointer({PointerEvent::Move, 300 + x, 300 + y});
    r.app->pointer({PointerEvent::Down, 300 + x, 300 + y, 0, 1, 0});
    r.app->pointer({PointerEvent::Up, 300 + x, 300 + y, 0, 1, 0});
    r.settle(0.2);
  };
  const float two = 4 + 22 + 18, chips = 4 + 22 + 36 + 14, cols = 4 + 22 + 36 + 28 + 11;
  open();
  r.shot("menu-parts");
  click(40, 4 + 11);
  click(60, two);
  check(kept == 1, "Menus: an entry that stays runs");
  click(12 + 10, chips);
  check(chip == 0, "Menus: the menu was still open and a small choice in a row runs");
  open();
  click(14 + 18 * 2 + 7, cols);
  check(got == 0xffb583ff, "Menus: a colour square is picked");
  open();
  KeyEvent k;
  k.down = true;
  for (Key q : {Key::Down, Key::Down, Key::Right, Key::Right, Key::Right, Key::Enter}) { k.key = q; r.app->key(k); }
  check(chip == 2, "Menus: the arrow keys reach the small choices (" + std::to_string(chip) + ")");
  r.fr().shutdown();
}

// task MWA: every window moves by its empty space, stays where it was put and comes back there; the read-out too
void testMoving(const std::string& out) {
  const std::string dir = (gRoot / "state-moving").string();
  fs::remove_all(dir);
  auto ptr = [](Rig& r, PointerEvent::Kind k, float x, float y, int button = 0, int clicks = 1) {
    PointerEvent e;
    e.kind = k; e.x = x; e.y = y; e.button = button; e.clicks = clicks;
    r.app->pointer(e);
    r.settle(0.05);
  };
  auto drag = [&](Rig& r, SkPoint a, float dx, float dy) {
    ptr(r, PointerEvent::Move, a.x(), a.y());
    ptr(r, PointerEvent::Down, a.x(), a.y());
    ptr(r, PointerEvent::Move, a.x() + dx / 2, a.y() + dy / 2);
    ptr(r, PointerEvent::Move, a.x() + dx, a.y() + dy);
    ptr(r, PointerEvent::Up, a.x() + dx, a.y() + dy);
  };
  auto grabPoint = [](View* l) { SkRect f = l->winRect(); return SkPoint{f.x() + 5, f.y() + 5}; };  // the window's own edge
  SkRect left;
  {
    Rig r(dir, out);
    r.app->newSong("");
    r.settle(0.3);
    // Settings: dialog first, a floating window once moved
    r.fr().cmds.run("app.settings");
    r.settle(0.2);
    View* s = r.win().topLayer();
    SkRect a = s->winRect();
    ptr(r, PointerEvent::Down, a.x() + 5, a.y() + 5);
    ptr(r, PointerEvent::Move, a.x() + 6, a.y() + 5);
    ptr(r, PointerEvent::Up, a.x() + 6, a.y() + 5);
    check(s->winRect() == a, "Moving: a plain click does not move a window");
    drag(r, grabPoint(s), -90, 70);
    left = s->winRect();
    check(std::fabs(left.x() - a.x() + 90) < 1 && std::fabs(left.y() - a.y() - 70) < 1, "Moving: Settings follows the pointer");
    r.shot("moved-settings");
    r.fr().cmds.run("app.settings");
    r.settle(0.2);
    check(r.layers() == 1 && r.win().topLayer()->winRect() == left, "Moving: Settings opens once, where it was left");
    drag(r, grabPoint(r.win().topLayer()), 3000, 3000);
    SkRect e = r.win().topLayer()->winRect();
    check(e.x() <= r.W - 89 && e.y() <= r.H - 39, "Moving: a piece always stays on screen");
    drag(r, grabPoint(r.win().topLayer()), left.x() - e.x(), left.y() - e.y());
    r.closeAll();
    // every other window
    for (const char* id : {"help.assistant", "note.generate", "ni.mixCheck", "audio.splitStems", "audio.voiceAi", "smp.panel", 
                           "inst.cortex.models", "ctl.mappings", "view.push", "plugins.list", "view.performance", "view.cpu", "mix.whereClipped", "app.palette",
                           "help.whatsNew", "app.about", "edit.undoHistory", "file.export", 
                           "capture.history", "view.chordMemory", "project.timeMachine"}) {
      if (!r.fr().cmds.find(id)) { std::printf("     (no command %s)\n", id); continue; }
      r.closeAll();
      r.fr().cmds.run(id);
      r.settle(0.2);
      View* l = r.win().topLayer();
      if (!l) { std::printf("     (%s opens no window here)\n", id); continue; }
      SkRect b = l->winRect();
      drag(r, grabPoint(l), 40, 30);
      bool there = r.win().hasLayer(l);
      SkRect c = there ? l->winRect() : b;
      check(there && std::fabs(c.x() - b.x() - 40) < 1.5f && std::fabs(c.y() - b.y() - 30) < 1.5f, std::string("Moving: ") + id);
    }
    r.closeAll();
    // a pop-up moved aside stays open when the pointer goes elsewhere, and the pressed window comes to the front
    r.fr().cmds.run("help.assistant");
    r.settle(0.2);
    View* as = r.win().topLayer();
    drag(r, grabPoint(as), -200, 60);
    r.fr().cmds.run("app.settings");
    r.settle(0.2);
    check(r.win().topLayer() != as, "Moving: the newest window is in front");
    SkRect ar = as->winRect(), sr = r.win().topLayer()->winRect();
    SkPoint free{ar.right() - 4, ar.bottom() - 4};
    if (!sr.contains(free.x(), free.y())) {
      ptr(r, PointerEvent::Down, free.x(), free.y());
      ptr(r, PointerEvent::Up, free.x(), free.y());
      check(r.win().topLayer() == as && r.layers() == 2, "Moving: a click brings a window to the front");
    }
    r.closeAll();
    // the frame-rate read-out
    r.fr().prefs.set("performance.hud", Json(true));
    r.settle(0.2);
    SkRect h = r.app->hudBox();
    drag(r, {h.x() + 20, h.y() + 10}, -300, 200);
    SkRect h2 = r.app->hudBox();
    check(std::fabs(h2.x() - h.x() + 300) < 1 && std::fabs(h2.y() - h.y() - 200) < 1, "Frame rate: the read-out is dragged");
    r.shot("fps-full");
    ptr(r, PointerEvent::Down, h2.x() + 20, h2.y() + 10, 0, 2);
    ptr(r, PointerEvent::Up, h2.x() + 20, h2.y() + 10);
    check(r.app->hudSimple() && r.app->hudBox().width() < 100, "Frame rate: a double-click shows only the frame rate");
    r.shot("fps-simple");
    SkRect h3 = r.app->hudBox();
    ptr(r, PointerEvent::Down, h3.x() + 5, h3.y() + 5, 1);
    ptr(r, PointerEvent::Up, h3.x() + 5, h3.y() + 5, 1);
    check(r.findAny("Everything") != nullptr, "Frame rate: a right-click opens its menu");
    r.shot("fps-menu");
    r.closeAll();
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);
    r.fr().cmds.run("app.settings");
    r.settle(0.2);
    check(r.win().topLayer()->winRect() == left, "Moving: the next start opens Settings where it was left");
    check(r.app->hudVisible() && r.app->hudSimple() && std::fabs(r.app->hudBox().y() - 212) < 1, "Frame rate: its place and style come back too");
    r.fr().shutdown();
  }
}

// task ONE: the shaders kept between runs (the GPU side is checked by --selftest on Mac and Windows)
void testShaderCache(const std::string& out) {
  const std::string dir = out + "/shaders", file = dir + "/shader-cache.bin";
  fs::remove_all(dir);
  fs::create_directories(dir);
  auto D = [](const std::string& s) { return SkData::MakeWithCopy(s.data(), s.size()); };
  auto has = [&](ShaderCache& c, const std::string& k, const std::string& v) { auto d = c.load(*D(k)); return d && std::string((const char*)d->data(), d->size()) == v; };
  const std::string k2("b\0key", 5), v2(9000, 'x');
  {
    ShaderCache c;
    check(!c.load(*D("a")), "shader cache: empty before a folder is known");
    c.store(*D("early"), *D("kept in memory"), SkString());
    c.open(dir, "gpu 1");
    c.store(*D("a"), *D("one"), SkString());
    c.store(*D(k2), *D(v2), SkString());
    check(has(c, "early", "kept in memory") && has(c, "a", "one"), "shader cache: a new shader is there at once");
  }
  {
    ShaderCache c;
    c.open(dir, "gpu 1");
    check(c.loaded() == 2 && has(c, "a", "one") && has(c, k2, v2), "shader cache: the next run reads both back");
  }
  const auto whole = fs::file_size(file);
  fs::resize_file(file, whole - 10);
  {
    ShaderCache c;
    c.open(dir, "gpu 1");
    check(c.loaded() == 1 && has(c, "a", "one") && !c.load(*D(k2)), "shader cache: a cut-off end costs only that shader");
    c.store(*D(k2), *D(v2), SkString());
  }
  {
    ShaderCache c;
    c.open(dir, "gpu 1");
    check(c.loaded() == 2 && fs::file_size(file) == whole, "shader cache: and it is written again");
  }
  { std::fstream f(file, std::ios::in | std::ios::out | std::ios::binary); f.seekp((std::streamoff)whole - 100); f.put('y'); }
  { ShaderCache c; c.open(dir, "gpu 1"); check(c.loaded() == 1, "shader cache: a damaged shader is never used"); }
  { ShaderCache c; c.open(dir, "gpu 2"); check(c.loaded() == 0, "shader cache: another GPU or system starts over"); c.store(*D("a"), *D("two"), SkString()); }
  std::ofstream(dir + "/running.lock") << "1";
  { ShaderCache c; c.open(dir, "gpu 2"); check(c.loaded() == 0, "shader cache: after a crash it starts over"); }
}

}  // namespace

// --song FILE: the Time Machine over a real song, with the time one version takes
void testRealSong(const std::string& out, const std::string& path) {
  Rig a(dirFor("tmsong"), out);
  check(a.app->openSong(path), "Time Machine: the song opens");
  a.settle(0.2);
  song::Song* S = a.app->arrangement()->song();
  double worst = 0;
  for (int i = 0; i < 6; ++i) {
    S->setBpm(120 + i);
    const auto t0 = std::chrono::steady_clock::now();
    a.fr().keepVersion();
    worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  }
  auto& tm = a.fr().timeMachine;
  std::string d;
  tm.read(tm.list().back().id, &d);
  std::uintmax_t files = 0;
  for (auto& e : fs::recursive_directory_iterator(out + "/state/tmsong")) if (e.is_regular_file()) files += e.file_size();
  std::printf("     one version: at most %.0f ms, %zu KB of text; settings folder %ju KB for %zu versions\n", worst, d.size() / 1024, files / 1024, tm.list().size());
  a.fr().cmds.run("project.timeMachine");
  a.settle(1.5);
  a.shot("timemachine-song");
  a.fr().shutdown();
}

int main(int argc, char** argv) {
  std::string out = "frame-out", song;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--song") song = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out);
  gRoot = fs::absolute(out);
  testJsonAndStores();
  testCommands(out);
  testSettings(out);
  testPerf(out);
  testUpdater(out);
#if defined(__linux__)
  testUpdateAtStart(out);
#endif
  testPanels(out);
  testMenuParts(out);
  testStartup(out);
  testSplashLoading(out);
  testMoving(out);
  if (!song.empty()) testRealSong(out, song);
  testShaderCache(out);
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
