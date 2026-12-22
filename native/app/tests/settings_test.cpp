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
  bool asks() { return findAny("Cancel") || findAny("Don't save") || findAny("Save"); }  // a question with buttons (notices are layers too)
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
      if (r.kind == SettingRow::Header || r.kind == SettingRow::Action) continue;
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
  auto kept = [&] {
    std::vector<std::string> v;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir + "/autosave", ec)) if (e.path().extension() == ".421") v.push_back(e.path().string());
    return v;
  };
  check(kept().size() == 1, "Autosave when the app goes to the back");
  {
    song::Song c;
    const bool ok = !kept().empty() && c.open(kept()[0], err);
    check(ok && c.bpm == 140 && c.tracks.size() == A->song()->tracks.size() && !c.empty(), "The autosave opens and holds the changes");
  }
  check(A->song()->dirty() && A->song()->path == song, "Autosave leaves the song where it was");
  A->save();
  check(kept().empty(), "A save removes its autosave");
  check(a.closeAsked() && !r.asks() && kept().empty(), "Nothing unsaved: quits at once");

  // ended from outside (kill, a script): no question, the changes stay in the autosave, and it does not count as a crash
  A->song()->setBpm(141);
  check(fs::exists(dir + "/running.lock"), "A running app has its mark");
  a.endNow();
  check(kept().size() == 1, "Ended from outside: the unsaved changes are in the autosave");
  check(!fs::exists(dir + "/running.lock"), "Ended from outside: not marked as a crash");
}

// quitting never asks: what was open comes back as it was, a never-saved song too (Ilja, 14 Dec 2026)
void testComesBack(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "back").string();
  fs::remove_all(dir);
  auto count = [&] {
    int n = 0;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir + "/autosave", ec)) n += e.path().extension() == ".421";
    return n;
  };
  auto start = [&](Rig& r) { r.fr().prefs.set("general.splash", Json(false)); r.app->newSong(""); r.fr().showStartup(); r.settle(0.2); return r.app->arrangement(); };
  std::string err;
  {
    Rig r(dir, out);
    auto* A = start(r);
    check(A->song() && !A->song()->dirty() && A->song()->path.empty(), "First start: an empty song");
    std::vector<float> L(48000, 0.25f);
    const std::string buf = A->song()->addAudio(L, {}, 48000, err);
    check(!buf.empty() && !A->song()->addAudioClip(1, buf, 8, "Hum").empty(), "A new song takes audio before its first save " + err);
    A->song()->setBpm(133);
    A->locate(12);
    A->view().ppb = 31;
    A->view().x0 = 5;
    check(r.app->closeAsked() && !r.asks(), "Quit with a never-saved song: nothing is asked");
    check(count() == 1, "It is kept");
    r.fr().shutdown();
  }
  const std::string file = dir + "/Mine.421";
  {
    Rig r(dir, out);
    auto* A = start(r);
    song::Song* s = A->song();
    int ti = -1, ci = -1;
    std::string clip;
    for (auto& t : s->tracks) for (auto& c : t.clips) if (c.name == "Hum") clip = c.id;
    check(s->bpm == 133 && s->name == "Untitled" && s->path.empty() && s->dirty(), "Next start: the never-saved song is back, still unsaved");
    check(s->findClip(clip, ti, ci) && !s->wavPath(s->tracks[ti].clips[ci].buf).empty(), "Its recording too");
    check(A->cursor() == 12 && std::fabs(A->view().ppb - 31) < 1e-6 && A->view().x0 == 5, "And the play position, zoom and scroll");
    check(r.app->closeAsked() && count() == 1, "Quit again without a change: still one kept file");
    check(s->save(file, err) && count() == 0, "Saved: the kept file goes " + err);
    s->setBpm(141);
    check(r.app->closeAsked() && count() == 1, "Quit with changes to a saved song");
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);
    auto* A = start(r);
    check(A->song()->bpm == 141 && A->song()->path == file && A->song()->dirty(), "Next start: the saved song is back with its unsaved changes and its file");
    song::Song onDisk;
    check(onDisk.open(file, err) && onDisk.bpm == 133, "The song's own file was not touched");
    // ✕ on the only tab, twice: two songs of the same name, both kept
    r.fr().newProject({"", "Empty", "", 120});
    check(A->song()->path.empty() && count() == 1 && !r.asks(), "✕ / New: the open song is kept, nothing is asked");
    A->song()->setBpm(90);
    r.fr().newProject({"", "Empty", "", 120});
    A->song()->setBpm(91);
    r.fr().newProject({"", "Empty", "", 120});
    check(count() == 3, "Two songs called Untitled do not write over each other (" + std::to_string(count()) + ")");
    r.fr().cmds.run("project.openAutosave");
    r.settle(0.2);
    r.shot("bring-back");
    check(r.layers() >= 1, "Bring back an unsaved song: a list");
    r.closeAll();
    check(r.app->closeAsked(), "Quit on an untouched new song");
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);  // no clean quit from here: the crash way
    auto* A = start(r);
    check(A->song()->path.empty() && !A->song()->dirty(), "Next start: the untouched new song, not an older one");
    A->song()->setBpm(77);
    r.app->appShown(false);
  }
  {
    fs::remove(dir + "/running.lock");
    Rig r(dir, out);
    auto* A = start(r);
    check(A->song()->bpm == 77 && A->song()->dirty(), "After a crash: the last autosave is what opens");
    std::ofstream(dir + "/bad", std::ios::binary) << "x";
    fs::remove_all(dir + "/autosave");
    std::ofstream(dir + "/autosave", std::ios::binary) << "a file where the folder should be";
    A->song()->setBpm(78);
    check(!r.app->newSong("") && A->song()->bpm == 78, "The kept copy cannot be written: the song stays open");
    check(!r.app->closeAsked() && r.app->closeAsked(), "Quit says so once, then closes");
    r.fr().shutdown();
  }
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
  check(r.layers() >= 1 && r.findAny("CPU and frames") != nullptr, "CPU box: opens");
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
  testWired();
  testApplied(out);
  testComesBack(out);
  testNotesAndKeys();
  testWindows(out);
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
