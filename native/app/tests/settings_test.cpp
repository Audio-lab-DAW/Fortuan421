// Fortuan Native (task NGP, worker "settings"): checks of the added Settings rows and the small frame windows.
//   fortuan_native_settings_test --out DIR   (exit code 0 = every check passed; PNGs of each window go to DIR)
// Schema has the page's rows, every row round-trips through Prefs (save + load), search finds sample rows, Snap and Follow
// reach the arrangement, keyboard shortcuts / CPU box / What is new open and are drawn (UI ms per window printed).
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>

#include "core/app_core.h"
#include "frame/frame.h"
#include "frame/windows_more.h"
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
  std::string clip, dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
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
  Rig(const std::string& dir, const std::string& outDir) : out(outDir) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 200, false);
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
  // full redraw timed (UI ms of the window), then the PNG
  double shot(const std::string& name) {
    settle(0.4);
    auto t0 = std::chrono::steady_clock::now();
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
    std::printf("     %s: full redraw %.2f ms\n", name.c_str(), ms);
    return ms;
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
    return nullptr;
  }
  size_t layers() { return win().layers().size(); }
  void closeAll() { for (View* l : win().layers()) win().closeLayer(l); settle(0.3); }
};

const SettingTab* tabOf(const std::string& id) {
  for (auto& t : settingsSchema()) for (auto& r : t.rows) if (r.id == id) return &t;
  return nullptr;
}
const SettingRow* byLabel(const std::string& tab, const std::string& label) {
  for (auto& t : settingsSchema())
    if (t.id == tab) for (auto& r : t.rows) if (r.label == label) return &r;
  return nullptr;
}

// a value other than the default, of the row's kind
Json otherValue(const SettingRow& r) {
  switch (r.kind) {
    case SettingRow::Toggle: return Json(!r.def.boolean());
    case SettingRow::Choice: {
      for (auto it = r.options.rbegin(); it != r.options.rend(); ++it) {
        std::string v = it->substr(0, it->find('|'));
        if (v != r.def.str()) return Json(v);
      }
      return Json("x");  // the theme row: options come from the theme files
    }
    case SettingRow::Slider: case SettingRow::Number: return Json(r.def.num() == r.hi ? r.lo : r.hi);
    case SettingRow::Text: return Json(std::string("changed ") + r.id);
    default: return Json();
  }
}

void testSchema(const std::string& out) {
  int rows = 0;
  std::set<std::string> ids;
  bool unique = true;
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) {
      if (r.kind == SettingRow::Header) continue;
      ++rows;
      if (!ids.insert(r.id).second) { unique = false; std::printf("     duplicate id %s\n", r.id.c_str()); }
    }
  check(rows >= 175, "Schema: " + std::to_string(rows) + " rows (stage 14 had 78)");
  check(unique, "Schema: every id once");
  // sample rows of every tab from the parity list (tab, label)
  const char* want[][2] = {
      {"general", "Lorenz attractor"}, {"general", "Fortuan splash W2: a wave on the circles"},
      {"look", "Follow system appearance"}, {"look", "Icon follows theme"}, {"look", "Also recolour the tracks in this project"},
      {"audio", "Switch to Recording when I arm"}, {"audio", "When the listening device is unplugged"},
      {"midi", "Count-in length"}, {"midi", "Click during the count-in"}, {"midi", "Sound buffer keeps"}, {"midi", "Place it"},
      {"mixer", "Stereo correlation"}, {"mixer", "Fader height"}, {"mixer", "Pan control"}, {"mixer", "Keep the master in view"},
      {"arrange", "Zoom speed"}, {"arrange", "Sideways"}, {"arrange", "Trackpad pinch zooms"},
      {"project", "Samples from files"}, {"project", "Undo steps kept in the file"},
      {"export", "Preset"}, {"export", "True-peak ceiling"}, {"export", "Tail (reverb and delay ring-out)"}, {"export", "Dither"},
      {"performance", "Lighter Mixer"}, {"performance", "Visualizer 10 a second"}, {"performance", "Frame limit"},
      {"developer", "Keyboard shortcuts"}, {"developer", "What is new"}};
  int found = 0;
  for (auto& w : want) {
    if (byLabel(w[0], w[1])) ++found;
    else std::printf("     missing: %s › %s\n", w[0], w[1]);
  }
  check(found == (int)(sizeof want / sizeof want[0]), "Schema: page rows in their tabs (" + std::to_string(found) + ")");
  const SettingRow* u = findSetting("audio.unplug");
  check(u && u->def.str() == "ask" && u->options.size() == 3, "Schema: unplug has the page's three choices, default Stop and ask");
  const SettingRow* d = findSetting("export.dither");
  check(d && d->kind == SettingRow::Choice && d->def.str() == "tpdf", "Schema: Dither is the page's choice (TPDF)");
  check(!findSetting("midi.armSwitch") && !findSetting("mixer.stripWidth"), "Schema: first-draft duplicates gone");

  // every row round-trips through Prefs (set, save, load in a fresh Prefs)
  std::string dir = (fs::path(out) / "state" / "roundtrip").string();
  fs::remove_all(dir);
  fs::create_directories(dir);
  int n = 0, ok = 0;
  {
    Prefs p(dir);
    defineSettings(p);
    for (auto& t : settingsSchema())
      for (auto& r : t.rows) {
        if (r.kind == SettingRow::Header || r.kind == SettingRow::Action) continue;
        p.set(r.id, otherValue(r));
      }
    p.save();
  }
  Prefs q(dir);
  defineSettings(q);
  q.load();
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) {
      if (r.kind == SettingRow::Header || r.kind == SettingRow::Action) continue;
      ++n;
      if (q.get(r.id).dump() == otherValue(r).dump() && !q.isDefault(r.id)) ++ok;
      else std::printf("     no round trip: %s\n", r.id.c_str());
    }
  check(n > 0 && ok == n, "Prefs: every row round-trips through settings.json (" + std::to_string(ok) + "/" + std::to_string(n) + ")");
  for (auto& id : q.changedIds()) q.reset(id);
  check(q.changedCount() == 0 && q.flag("general.draw.lorenz-attractor"), "Prefs: reset brings the defaults back");

  // search
  auto hit = [](const std::string& q, const std::string& id) {
    for (auto& h : searchSettings(q)) if (h.second->id == id) return true;
    return false;
  };
  check(hit("stereo corr", "mixer.masterCorrelation"), "Search: 'stereo corr' finds Mixer › Stereo correlation");
  check(hit("count-in", "midi.countBars") && hit("count-in", "midi.clickCount"), "Search: 'count-in' finds the Record and MIDI rows");
  check(hit("lorenz", "general.draw.lorenz-attractor"), "Search: 'lorenz' finds a start screen drawing");
  check(hit("true-peak", "export.tpCeiling"), "Search: 'true-peak' finds the export ceiling");
  check(hit("pinch", "arrange.pinch"), "Search: 'pinch' finds Arrange › Trackpad pinch zooms");
  check(hit("shortcuts", "help.shortcuts") && hit("update notes", "help.whatsNew"), "Search: the new windows have rows");
  check(tabOf("performance.xlt.viz") && tabOf("performance.xlt.viz")->id == "performance", "Search: rows keep their tab");
}

void testNotesAndKeys() {
  auto notes = parseUpdateNotes(embeddedUpdateNotes());
  check(notes.size() >= 10, "What is new: update-notes.txt compiled in (" + std::to_string(notes.size()) + " lines)");
  bool sorted = true;
  for (size_t i = 1; i < notes.size(); ++i) if (std::atof(notes[i].version.c_str()) > std::atof(notes[i - 1].version.c_str())) sorted = false;
  check(sorted && !notes.empty() && !notes[0].text.empty() && notes[0].text[0] != ':', "What is new: newest first, 'v1.785 x' and '1.787: x' both read");
  auto p = parseUpdateNotes("v1.2 Old\n\n1.10: Newer\nnot a line\n");
  check(p.size() == 2 && p[0].version == "1.10" && p[0].text == "Newer", "What is new: parser (1.10 after 1.2)");
  check(snapForArrangement("bar") == "1 bar" && snapForArrangement("off") == "Off" && snapForArrangement("1/8") == "1/8",
        "Snap: setting values in the arrangement's words");
}

void testWindows(const std::string& out) {
  std::string dir = (fs::path(out) / "state" / "app").string();
  fs::remove_all(dir);
  Rig r(dir, out);
  // Snap and Follow reach the arrangement
  r.fr().prefs.set("arrange.snap", Json("1/8"));
  r.fr().prefs.set("arrange.follow", Json(false));
  check(r.app->arrangement()->snap == "1/8" && !r.app->arrangement()->follow, "Arrange: Snap and Follow settings reach the arrangement");
  r.fr().prefs.reset("arrange.snap");
  r.fr().prefs.reset("arrange.follow");
  check(r.app->arrangement()->snap == "1/16" && r.app->arrangement()->follow, "Arrange: reset puts them back");

  // keyboard shortcuts from the Registry
  auto rows = keyRows(r.fr().cmds);
  int withKey = 0;
  for (auto& c : r.fr().cmds.all()) if (c.key != Key::Unknown && !c.title.empty()) ++withKey;
  check((int)rows.size() == withKey && withKey >= 8, "Keys: one row per command with a key (" + std::to_string(withKey) + ")");
  bool conflict = false;
  for (auto& k : rows) conflict |= k.conflict;
  check(!conflict, "Keys: no conflicts");
  auto th = keyRows(r.fr().cmds, "theme");
  check(!th.empty() && th[0].id == "view.themeNext", "Keys: search 'theme' finds Next theme");
  check(r.fr().cmds.find("help.shortcuts") && r.fr().cmds.find("view.cpu") && r.fr().cmds.find("help.whatsNew"), "Commands: the three windows are in the Registry");
  check(!r.fr().cmds.search("what is new").empty() && r.fr().cmds.search("what is new")[0].cmd->id == "help.whatsNew", "Palette: finds What is new");

  r.fr().cmds.run("help.shortcuts");
  check(r.layers() == 1 && r.findAny("Keyboard shortcuts") != nullptr, "Keys: window opens");
  check(r.findAny("Next theme") != nullptr, "Keys: lists Next theme");
  double msKeys = r.shot("keys");
  r.closeAll();

  // CPU box: feed known frames
  for (int i = 0; i < 300; ++i) r.fr().perf.frame({4.0, -1, 1000 / 60.0}, 0.1);
  CpuNumbers n = cpuNumbers(r.fr().perf, 60);
  check(std::fabs(n.fps - 60) < 2 && std::fabs(n.load - 24) < 1 && n.dropped == 0, "CPU box: 60 fps, 4 ms UI = 24 % of a frame");
  r.fr().prefs.set("audio.buffer", Json("256"));
  r.fr().prefs.set("audio.sampleRate", Json("48000"));
  r.fr().cmds.run("view.cpu");
  check(r.layers() == 1 && r.findAny("CPU and frames") != nullptr, "CPU box: opens");
  double msCpu = r.shot("cpu-box");
  r.closeAll();

  r.fr().cmds.run("help.whatsNew");
  check(r.layers() == 1 && r.findAny("What is new") != nullptr, "What is new: opens");
  double msNew = r.shot("whats-new");
  r.closeAll();

  // Settings pages with the new rows
  r.fr().cmds.run("app.settings");
  r.settle(0.3);
  for (const char* t : {"Mixer", "Export", "Performance", "Record and MIDI", "Arrange"}) {
    if (View* v = r.findAny(t)) {
      SkRect b = v->winRect();
      r.app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
      r.app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), 0, 1, 0});
      r.app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), 0, 1, 0});
      r.frame();
    }
    std::string name = std::string("settings-") + t;
    for (char& c : name) if (c == ' ') c = '-';
    r.shot(name);
  }
  check(r.findAny("Zoom speed") != nullptr, "Settings: the Arrange page shows the new rows");
  r.closeAll();
  std::printf("     UI ms (full redraw, headless CPU): keys %.2f, cpu box %.2f, what is new %.2f\n", msKeys, msCpu, msNew);
  r.fr().shutdown();
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "settings-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out);
  out = fs::absolute(out).string();
  testSchema(out);
  testNotesAndKeys();
  testWindows(out);
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
