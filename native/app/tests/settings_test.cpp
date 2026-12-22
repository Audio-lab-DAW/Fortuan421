// Fortuan Native (task NGP, worker "settings"): checks of the added Settings rows and the small frame windows.
//   fortuan_native_settings_test --out DIR   (exit code 0 = every check passed; PNGs of each window go to DIR)
// Schema has the page's rows, every row round-trips through Prefs (save + load), search finds sample rows, Snap and Follow
// reach the arrangement, keyboard shortcuts / CPU box / What is new open and are drawn (UI ms per window printed).
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <string>

#include "core/app_core.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "frame/frame.h"
#include "frame/windows_more.h"
#include "frame/settings_backup.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "mixer/mixer.h"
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
  check(rows >= 80, "Schema: " + std::to_string(rows) + " rows");
  check(unique, "Schema: every id once");
  // sample rows of every tab from the parity list (tab, label)
  const char* want[][2] = {
      {"general", "Notifications"}, {"look", "Fewer animations"}, {"audio", "Output device"},
      {"midi", "Count-in length"}, {"midi", "Click during the count-in"}, {"midi", "Sound buffer keeps"}, {"midi", "Place it"},
      {"mixer", "Loudness and peak"}, {"mixer", "Picture"}, {"mixer", "New sends are"},
      {"arrange", "Zoom speed"}, {"arrange", "Sideways"}, {"arrange", "Trackpad pinch zooms"},
      {"project", "Keep backups"}, {"project", "Time Machine snapshots"},
      {"export", "Preset"}, {"export", "True-peak ceiling"}, {"export", "Tail (reverb and delay ring-out)"}, {"export", "Dither"},
      {"performance", "Lightest look"}, {"performance", "Frame limit"},
      {"developer", "Keyboard shortcuts"}, {"developer", "What is new"}};
  int found = 0;
  for (auto& w : want) {
    if (byLabel(w[0], w[1])) ++found;
    else std::printf("     missing: %s › %s\n", w[0], w[1]);
  }
  check(found == (int)(sizeof want / sizeof want[0]), "Schema: page rows in their tabs (" + std::to_string(found) + ")");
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
        if (!hasValue(r)) continue;
        p.set(r.id, otherValue(r));
      }
    p.save();
  }
  Prefs q(dir);
  defineSettings(q);
  q.load();
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) {
      if (!hasValue(r)) continue;
      ++n;
      if (q.get(r.id).dump() == otherValue(r).dump() && !q.isDefault(r.id)) ++ok;
      else std::printf("     no round trip: %s\n", r.id.c_str());
    }
  check(n > 0 && ok == n, "Prefs: every row round-trips through settings.json (" + std::to_string(ok) + "/" + std::to_string(n) + ")");
  for (auto& id : q.changedIds()) q.reset(id);
  check(q.changedCount() == 0 && q.flag("general.tooltips"), "Prefs: reset brings the defaults back");

  // search
  auto hit = [](const std::string& q, const std::string& id) {
    for (auto& h : searchSettings(q)) if (h.second->id == id) return true;
    return false;
  };
  check(hit("stereoscope", "mixer.picture"), "Search: 'stereoscope' finds Mixer › Picture");
  check(hit("count-in", "midi.countBars") && hit("count-in", "midi.clickCount"), "Search: 'count-in' finds the Record and MIDI rows");
  check(hit("true-peak", "export.ceiling"), "Search: 'true-peak' finds the export ceiling");
  check(hit("pinch", "arrange.pinch"), "Search: 'pinch' finds Arrange › Trackpad pinch zooms");
  check(hit("shortcuts", "help.shortcuts") && hit("update notes", "help.whatsNew"), "Search: the new windows have rows");
  check(tabOf("performance.lightest") && tabOf("performance.lightest")->id == "performance", "Search: rows keep their tab");
}

// no dead rows: every setting's id is named in the app's source outside the schema files
void testWired() {
  std::string all;
  for (auto& e : fs::recursive_directory_iterator(fs::path(FN_REPO_DIR) / "native" / "app")) {
    const std::string p = e.path().generic_string(), x = e.path().extension().string(), n = e.path().filename().string();
    if ((x != ".cpp" && x != ".mm" && x != ".h") || p.find("/app/tests/") != std::string::npos || n.rfind("settings_schema", 0) == 0 || n.rfind("settings_more", 0) == 0) continue;
    std::ifstream f(e.path(), std::ios::binary);
    all.append(std::istreambuf_iterator<char>(f), {});
  }
  int dead = 0;
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) {
      if (!hasValue(r)) continue;
      if (all.find("\"" + r.id + "\"") == std::string::npos) { ++dead; std::printf("     nothing reads %s\n", r.id.c_str()); }
    }
  check(all.size() > 100000 && dead == 0, "Every setting is read somewhere (" + std::to_string(dead) + " dead)");
}

// the rows reach the parts of the app they are about
void testApplied(const std::string& out) {
  std::string dir = (fs::path(out) / "state" / "applied").string();
  fs::remove_all(dir);
  Rig r(dir, out);
  auto& P = r.fr().prefs;
  AppCore& a = *r.app;
  auto* A = a.arrangement();
  ui::MixerOpts& o = A->mixer()->opts;
  // the button rows open something: each one's command exists
  int noCmd = 0;
  for (auto& t : settingsSchema())
    for (auto& w : t.rows)
      if (w.kind == SettingRow::Action && !r.fr().cmds.find(w.id)) { ++noCmd; std::printf("     no command %s\n", w.id.c_str()); }
  check(noCmd == 0, "Every button row has a command behind it");
  check(o.fx && !o.sends && o.pic == 1 && o.stripW == 84 && o.masterW == 108, "Mixer: the defaults look as before");
  P.set("mixer.showFx", Json(false)); P.set("mixer.picture", Json("0")); P.set("mixer.stripPx", Json(120.0)); P.set("mixer.sendMode", Json("pre"));
  check(!o.fx && !o.picture && o.stripW == 120 && o.sendPre, "Mixer: rows change the strips");
  o.sends = true; A->mixer()->optsChanged();
  check(P.flag("mixer.showSends") && P.text("mixer.picture") == "0" && P.number("mixer.stripPx") == 120, "Mixer: its own menu writes the rows");
  P.set("general.tooltips", Json(false)); check(!a.ui().tipsOn, "Tooltips off");
  P.set("look.reduceMotion", Json(true)); check(ui::Tween::instant, "Fewer animations");
  P.set("look.reduceMotion", Json(false));
  P.set("performance.lightest", Json(true));
  check(ui::Tween::instant && !ui::texturesOn && ui::MeterView::rate == 15, "Lightest look: no lights, texture or motion, slower meters");
  P.set("performance.lightest", Json(false));
  check(!ui::Tween::instant && ui::texturesOn && ui::MeterView::rate == 30, "Lightest look off again");
  a.appShown(false); check(ui::MeterView::rate == 8, "In the back: meters rest"); a.appShown(true); check(ui::MeterView::rate == 30, "In front: full rate");
  P.set("performance.frameLimit", Json("30"));
  r.frame();
  const double t = a.ui().now();
  check(!a.frameDue(t + 1 / 60.0) && a.frameDue(t + 2 / 60.0), "Frame limit 30: every second refresh of a 60 Hz screen");
  P.reset("performance.frameLimit"); check(a.frameDue(t + 0.001), "No frame limit");
  P.set("audio.output", Json("card-1")); P.set("audio.buffer", Json("128")); P.set("audio.sampleRate", Json("96000"));
  check(A->engine().outputUid == "card-1" && A->engine().outputBuffer == 128 && A->engine().outputRate == 96000, "Audio: card, buffer and rate reach the engine");
  P.set("arrange.zoomKey", Json("alt")); P.set("arrange.heightKey", Json("ctrl")); P.set("arrange.zoomInvert", Json(true));
  check(A->wheel.zoom == kAlt && A->wheel.height == kCtrl && A->wheelZoom(10) > 1, "Arrange: zoom keys");

  // a song on disk: backups, versions, autosave, the question before quitting
  const std::string song = dir + "/Test.421";
  std::string err;
  song::Song* S = A->song();
  if (!S) { a.newSong(""); S = A->song(); }
  check(S && S->save(song, err), "a song is saved " + err);
  S->setBpm(131); S->save("", err); S->setBpm(132); S->save("", err);
  size_t n = 0;
  for (auto& e : fs::directory_iterator(dir + "/song backups")) { (void)e; ++n; }
  check(n >= 1, "Backups: the files before a save are kept (" + std::to_string(n) + ")");
  auto& tm = r.fr().timeMachine;
  check(tm.list().size() >= 3, "Time Machine: a version at each save");
  std::string data;
  tm.read(tm.list().at(1).id, &data);
  r.fr().restoreProject(data, tm.list().at(1).label);
  check(A->song()->bpm == 131, "Time Machine: back to an earlier version");
  A->song()->undo(); check(A->song()->bpm == 132, "Time Machine: Undo returns");
  A->song()->setBpm(140);
  a.appShown(false);
  a.appShown(true);
  check(fs::exists(dir + "/autosave/" + A->song()->name + ".421"), "Autosave when the app goes to the back");
  {
    song::Song c;
    const bool ok = c.open(dir + "/autosave/" + A->song()->name + ".421", err);
    check(ok && c.bpm == 140 && c.tracks.size() == A->song()->tracks.size() && !c.empty(), "The autosave opens and holds the changes");
  }
  check(A->song()->dirty() && A->song()->path == song, "Autosave leaves the song where it was");
  check(!a.closeAsked() && r.layers() >= 1, "Quit with unsaved changes asks first");
  r.closeAll();
  A->save();
  check(!fs::exists(dir + "/autosave/" + A->song()->name + ".421"), "A save removes its autosave");
  check(a.closeAsked(), "Nothing unsaved: quits at once");

  // ended from outside (kill, a script): no question, the changes stay in the autosave, and it does not count as a crash
  A->song()->setBpm(141);
  check(fs::exists(dir + "/running.lock"), "A running app has its mark");
  a.endNow();
  check(fs::exists(dir + "/autosave/" + A->song()->name + ".421"), "Ended from outside: the unsaved changes are in the autosave");
  check(!fs::exists(dir + "/running.lock"), "Ended from outside: not marked as a crash");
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

  // Interface size: 50 to 200 %, only when the mouse lets go; Settings fits at every size
  {
    auto& P = r.fr().prefs;
    openSettings(r.win(), P, nullptr, "look");
    r.settle(0.3);
    View* sv = r.win().layers().back();
    View* row = r.find(sv, "Interface size");
    ui::Slider* sl = row ? static_cast<ui::Slider*>(r.find(row, "Slider")) : nullptr;
    check(sl != nullptr, "Interface size: has a slider");
    if (sl) {
      SkRect b = sl->winRect();
      auto ev = [&](PointerEvent::Kind k, float x) { r.app->pointer({k, x, b.centerY(), 0, 1, 0}); r.settle(0.05); };
      ev(PointerEvent::Move, b.centerX()); ev(PointerEvent::Down, b.centerX()); ev(PointerEvent::Move, b.right() - 3);
      check(r.win().zoom() == 1 && P.number("look.zoom") == 1 && sl->winRect() == b && r.findAny("2.00 ×"), "Interface size: dragging shows the number and moves nothing");
      ev(PointerEvent::Up, b.right() - 3);
      check(r.win().zoom() == 2 && P.number("look.zoom") == 2, "Interface size: 200 % when the mouse lets go");
    }
    for (double z : {0.5, 1.0, 1.5, 2.0}) {
      P.set("look.zoom", Json(z));
      r.settle(0.3);
      SkRect w = sv->winRect();
      View* done = r.findAny("Done");
      check(w.left() >= 0 && w.top() >= 0 && w.right() <= r.win().size().width() && w.bottom() <= r.win().size().height() && done && w.contains(done->winRect()),
            "Settings fits at " + std::to_string((int)std::lround(z * 100)) + " %");
      r.shot("settings-size-" + std::to_string((int)std::lround(z * 100)));
    }
    const int W0 = r.W, H0 = r.H;
    r.W = 640; r.H = 400;
    r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now, true);
    check(r.win().zoom() < 2 && r.win().size().width() >= 479, "A small window takes less than the size asked for");
    r.W = W0; r.H = H0;
    r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now, true);
    check(r.win().zoom() == 2, "A bigger window takes it again");
    P.reset("look.zoom");
    r.closeAll();
  }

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
  check(r.layers() >= 1 && r.findAny("CPU and frames") != nullptr, "CPU box: opens");
  check(r.findAny("Drawing 24 %") != nullptr, "CPU box: without a sound engine the big number is the drawing load");
  double msCpu = r.shot("cpu-box");
  r.closeAll();

  // the transport bar's CPU number is the sound engine's load, not the drawing's
  {
    ui::CpuMeter* cpu = r.app->arrangement()->cpuMeter();
    check(cpu && cpu->value() == -1, "CPU meter: no engine to measure = no number");
    int asked = 0;
    bool plays = true;
    cpu->read = [&] { ++asked; return 37.4; };
    cpu->playing = [&] { return plays; };
    for (int i = 0; i < 90; ++i) { cpu->invalidate(); r.settle(1 / 60.0); }  // 1.5 s of drawn frames: AppCore asks the meter
    cpu->wakeAt(r.now + 1.5);  // plays on: it wakes itself
    check(cpu->value() == 37 && asked >= 1 && asked <= 2, "CPU meter: shows the engine's load, asked at most once a second");
    r.fr().cmds.run("view.cpu");
    check(r.findAny("Sound 37 %") != nullptr, "CPU box: the big number is the one in the transport bar");
    r.shot("cpu-box-engine");
    r.closeAll();
    plays = false;
    r.settle(6);
    const int n6 = asked;
    r.settle(6);
    check(asked == n6, "CPU meter: a few seconds after Stop it rests (" + std::to_string(n6) + " readings)");
  }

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
// the Workshop's settings side: every setting by id, what is changed, backups, resets that can be undone, files
void testTools(const std::string& out) {
  fs::remove_all(out + "/tools");
  Rig r(out + "/tools", out);
  auto& P = r.fr().prefs;
  auto& C = r.fr().cmds;
  auto click = [&](View* v) {
    if (!v) return false;
    const SkRect b = v->winRect();
    r.app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
    r.app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), 0, 1, 0});
    r.app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), 0, 1, 0});
    r.settle(0.3);
    return true;
  };
  SettingsBackups B(P, "test");
  P.set("rack.presets", Json("[1]"));  // data of the app, not a setting
  P.set("general.tooltips", Json(false));
  P.set("audio.output", Json("card-a"));
  P.set("workshop.commands", Json("{\"keys\":{\"app.about\":\"Mod+Alt+Shift+Y\"}}"));
  auto aboutKey = [&] { auto* c = C.find("app.about"); return c && c->key == Key::Y; };
  check(aboutKey(), "An own shortcut works at once");
  C.run("settings.backupNow");
  check(B.list().size() == 1 && B.list()[0].why == "made by hand" && B.differences(B.list()[0]).empty(), "Back up now: one backup, the same as now");
  const SettingsBackup first = B.list()[0];
  P.set("general.tooltips", Json(true));
  P.set("mixer.compact", Json(true));
  auto diff = B.differences(first);
  check(diff.size() == 2, "What differs: " + (diff.empty() ? std::string() : diff[0]) + "; " + (diff.size() > 1 ? diff[1] : ""));

  C.run("settings.backups");
  r.settle(0.4);
  check(click(r.findAny("What differs")), "Backups: What differs opens the list");
  r.shot("workshop-backups");
  check(click(r.findAny("Restore…")), "Backups: Restore asks first");
  r.shot("workshop-restore");
  check(click(r.findAny("Restore")) && !P.flag("general.tooltips") && !P.flag("mixer.compact"), "Restore: the settings are as they were, at once");
  check(B.list().size() == 2 && B.list()[0].why == "before a restore", "Restore: a backup of the settings before it is kept");
  r.closeAll();

  // reset everything, and back
  C.run("view.whatIsChanged");
  r.settle(0.4);
  r.shot("workshop-changed");
  check(click(r.findAny("Reset my customisations…")) && click(r.findAny("Reset my customisations")), "Reset my customisations asks first");
  check(P.isDefault("general.tooltips") && P.isDefault("audio.output") && !aboutKey(), "Reset: settings and shortcuts are at the default");
  check(P.text("rack.presets") == "[1]", "Reset: the rack presets stay");
  check(click(r.findAny("Bring them back")) && click(r.findAny("Restore")), "Bring them back asks first");
  check(!P.flag("general.tooltips") && P.text("audio.output") == "card-a" && aboutKey(), "Bring them back: all of it, the shortcut too");
  check(B.list().size() == SettingsBackups::KEEP, "The last 3 backups are kept");
  r.closeAll();
  C.run("help.resetAll");
  r.settle(0.3);
  check(click(r.findAny("Reset")) && P.isDefault("general.tooltips") && aboutKey(), "Reset every setting: the shortcuts stay");
  r.closeAll();

  // a file
  P.set("audio.output", Json("card-b"));
  P.set("mixer.compact", Json(true));
  SettingsBackup f;
  std::string why;
  const std::string text = B.fileText(first);
  check(text.find("card-a") == std::string::npos && SettingsBackups::fromText(text, f, &why), "A file holds no sound card");
  B.restore(f);
  check(P.text("audio.output") == "card-b" && !P.flag("mixer.compact") && !P.flag("general.tooltips"), "A file: its settings, this computer's sound card");
  check(!SettingsBackups::fromText("{\"kind\":\"audiolab-settings-backup\",\"UI\":{}}", f, &why) && why.find("old app") != std::string::npos, "A file of the old app is refused: " + why);
  check(!SettingsBackups::fromText("oops", f, &why), "A broken file is refused: " + why);

  // every setting by id
  C.run("view.workshop");
  r.settle(0.4);
  r.shot("workshop-all");
  View* row = r.findAny("midi.sync.offsetMs");
  check(row && row->children().size() == 3, "Every setting: also the ones without a control, their value as text");
  if (row && row->children().size() == 3) {
    auto* field = static_cast<ui::TextField*>(row->children()[2].get());
    field->setValue("25");
    field->onEnter("25");
    check(P.number("midi.sync.offsetMs") == 25, "Enter takes the new value");
    field->onEnter("\"text\"");
    check(P.number("midi.sync.offsetMs") == 25 && field->value() == "25", "A value of the wrong kind is not taken");
    static_cast<ui::Button*>(row->children()[1].get())->onClick();
    check(P.isDefault("midi.sync.offsetMs"), "The arrow puts it back");
  }
  if (auto* q = static_cast<ui::TextField*>(r.findAny("Search by name or id"))) {
    q->setValue("sync offset");
    q->onChange("sync offset");
    r.settle(0.2);
    check(r.findAny("midi.sync.offsetMs") && !r.findAny("midi.sync.fps"), "The search finds it by its id");
    r.shot("workshop-search");
  }
  r.closeAll();

  // a page's reset and its undo
  P.set("general.tooltips", Json(false));
  P.set("general.splash", Json(false));
  P.set("mixer.compact", Json(true));
  C.run("app.settings");
  r.settle(0.3);
  r.shot("settings-reset-page");
  check(click(r.findAny("Reset this page (2)")) && P.isDefault("general.tooltips") && P.isDefault("general.splash") && P.flag("mixer.compact"), "Reset this page: only this page");
  check(click(r.findAny("Undo the reset")) && !P.flag("general.tooltips") && !P.flag("general.splash"), "Undo the reset");
  click(r.findAny("Reset this page (2)"));
  r.settle(11);
  check(!r.findAny("Undo the reset") && P.isDefault("general.tooltips"), "The undo goes after 10 seconds");
  r.closeAll();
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
  testWired();
  testApplied(out);
  testNotesAndKeys();
  testWindows(out);
  testTools(out);
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
