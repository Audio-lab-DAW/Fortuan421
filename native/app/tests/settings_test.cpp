// Fortuan Native (task NGP, worker "settings"): checks of the added Settings rows and the small frame windows.
//   fortuan_native_settings_test --out DIR   (exit code 0 = every check passed; PNGs of each window go to DIR)
// Schema has the page's rows, every row round-trips through Prefs (save + load), search finds sample rows, Snap and Follow
// reach the arrangement, keyboard shortcuts / CPU box / What is new open and are drawn (UI ms per window printed).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <random>
#include <set>
#include <string>

#include "core/app_core.h"
#include "core/track_presets.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "files/audio.h"
#include "files/files.h"
#include "zip.h"
#include "midiwin/midiwin.h"
#include "midiwin/sound.h"
#include "frame/frame.h"
#include "frame/windows_more.h"
#include "frame/settings_backup.h"
#include "frame/settings_look.h"
#include "frame/settings_mouse.h"
#include "frame/settings_theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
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
  int quits = 0;
  void quit() override { ++quits; }
  std::vector<std::string> saveTo;  // what the save dialogs answer, one after the other; "" = cancelled
  int saveAsked = 0;
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override {
    ++saveAsked;
    std::string p;
    if (!saveTo.empty()) { p = saveTo.front(); saveTo.erase(saveTo.begin()); }
    done(p);
  }
  bool trashWorks = true;
  bool moveToTrash(const std::string& p) override {
    std::error_code ec;
    fs::create_directories(dir + "/Trash");
    if (trashWorks) fs::rename(p, dir + "/Trash/" + fs::path(p).filename().string(), ec);
    return trashWorks && !ec;
  }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double hz = 60;
  double displayHz() override { return hz; }
};

constexpr auto Keep = AppCore::Close::Keep;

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
  void click(View* v, int button = 0) {
    if (!v) { check(false, "a view to click is there"); return; }
    const SkRect b = v->winRect();
    app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
    app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), button, 1, 0});
    app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), button, 1, 0});
    frame();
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
      {"general", "Notifications"}, {"general", "Interface size"}, {"general", "Fewer animations"}, {"audio", "Output device"},
      {"midi", "Count-in length"}, {"midi", "Click during the count-in"}, {"midi", "Sound buffer keeps"}, {"midi", "Place it"},
      {"mixer", "Loudness and peak"}, {"mixer", "Picture"}, {"mixer", "New sends are"},
      {"arrange", "Zoom speed"}, {"arrange", "Sideways"}, {"arrange", "Trackpad pinch zooms"},
      {"project", "Keep backups"}, {"project", "Time Machine snapshots"},
      {"export", "Preset"}, {"export", "True-peak ceiling"}, {"export", "Tail (reverb and delay ring-out)"}, {"export", "Dither"},
      {"performance", "Lightest look"}, {"performance", "Frame limit"},
      {"keys", "Shortcuts like"}, {"keys", "Keyboard"}, {"general", "What is new"}, {"layout", "Customise the buttons"}, {"plugins", "ARA plug-ins edit audio clips"},
      {"performance", "Processing threads"}, {"look", "Grid after the song end"}};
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
  check(hit("shortcuts", "keys.set") && hit("azerty", "keys.layout") && hit("macros", "view.commandsTab") && hit("update notes", "help.whatsNew"), "Search: the new windows have rows");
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
      if (!hasValue(r) || r.id.rfind("glass.", 0) == 0) continue;  // the glass switches are read in one loop (app_settings.cpp)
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
  check(o.fx && !o.sends && o.pic == 1 && o.stripW == 88 && o.masterW == 108, "Mixer: the defaults look as before");
  P.set("mixer.showFx", Json(false)); P.set("mixer.picture", Json("0")); P.set("mixer.stripPx", Json(120.0)); P.set("mixer.sendMode", Json("pre"));
  check(!o.fx && !o.picture && o.stripW == 120 && o.sendPre, "Mixer: rows change the strips");
  o.sends = true; A->mixer()->optsChanged();
  check(P.flag("mixer.showSends") && P.text("mixer.picture") == "0" && P.number("mixer.stripPx") == 120, "Mixer: its own menu writes the rows");
  // what only menus and small windows had before (25 Dec 2026)
  P.set("arrange.sections", Json(true)); P.set("arrange.tempoLane", Json(true)); P.set("arrange.autozoom", Json(true));
  check(A->sectionRowOn && A->autoZoom && P.flag("arrange.tempoLane"), "Arrange: the section strip, the tempo lane and the tall selected track follow their rows");
  P.reset("arrange.sections"); P.reset("arrange.tempoLane"); P.reset("arrange.autozoom");
  check(!A->sectionRowOn && !A->autoZoom, "and go again");
  P.set("automation.mode", Json("touch")); P.set("automation.glide", Json("500")); P.set("automation.simplify", Json(false));
  check(A->autoMode == ui::ArrangeScreen::AutoRec::Touch && A->autoGlideMs == 500 && !A->autoSimplify, "Recording automation: the rows reach the arrangement");
  P.reset("automation.mode"); P.reset("automation.glide"); P.reset("automation.simplify");
  check(A->autoMode == ui::ArrangeScreen::AutoRec::Write && A->autoSimplify, "and go back");
  P.set("arrange.snapEdges", Json(true)); check(A->snapOpt.edges, "Snap to clip edges"); P.reset("arrange.snapEdges");
  P.set("capture.sound", Json("off")); check(midiwin::hub().sound.source() == midiwin::SoundBuffer::Off, "Capture keeps no sound");
  P.reset("capture.sound"); check(P.text("capture.sound") == "mix", "and is asked for the mix again");
  check(settingChoices()["project.newTemplate"].size() > builtinTemplates().size(), "New songs: every template can be chosen");
  P.set("general.tooltips", Json(false)); check(!a.ui().tipsOn, "Tooltips off");
  P.set("look.reduceMotion", Json(true)); check(ui::Tween::instant, "Fewer animations");
  P.set("look.reduceMotion", Json(false));
  P.set("look.dragChange", Json(false)); check(!ui::Dial::turnNumber, "Change while turning a dial off");
  P.set("look.dragChange", Json(true)); check(ui::Dial::turnNumber, "and on");
  P.set("performance.lightest", Json(true));
  check(ui::Tween::instant && !ui::texturesOn && ui::MeterView::rate == 15, "Lightest look: no lights, texture or motion, slower meters");
  P.set("performance.lightest", Json(false));
  check(!ui::Tween::instant && ui::texturesOn && ui::MeterView::rate == 30, "Lightest look off again");
  a.appShown(false); check(ui::MeterView::rate == 8, "In the back: meters rest"); a.appShown(true); check(ui::MeterView::rate == 30, "In front: full rate");
  // the Mixer's levels and pictures: as fast as the screen, or what the one drop-down says (Ilja, 23 Dec 2026)
  check(P.text("performance.mixerRate") == "display" && ui::MixerRate::hz == 0, "Mixer levels: as fast as the screen to start with");
  P.set("performance.mixerRate", Json("60")); check(ui::MixerRate::hz == 60 && ui::MeterView::rate == 30, "Mixer levels 60 a second: only the Mixer's");
  P.set("performance.mixerRate", Json("120")); check(ui::MixerRate::hz == 120, "Mixer levels 120 a second");
  P.set("performance.lightest", Json(true)); check(ui::MixerRate::hz == 15, "Lightest look: the Mixer's levels 15 a second too");
  P.set("performance.lightest", Json(false));
  a.appShown(false); check(ui::MixerRate::hz == 8, "In the back: the Mixer rests too"); a.appShown(true);
  P.reset("performance.mixerRate"); check(ui::MixerRate::hz == 0, "Mixer levels: as fast as the screen again");
  P.set("performance.frameLimit", Json("30"));
  r.frame();
  const double t = a.ui().now();
  check(!a.frameDue(t + 1 / 60.0) && a.frameDue(t + 2 / 60.0), "Frame limit 30: every second refresh of a 60 Hz screen");
  P.reset("performance.frameLimit"); check(a.frameDue(t + 0.001), "No frame limit");
  P.set("audio.output", Json("card-1")); P.set("audio.buffer", Json("128")); P.set("audio.sampleRate", Json("96000"));
  check(A->engine().outputUid == "card-1" && A->engine().outputBuffer == 128 && A->engine().outputRate == 96000, "Audio: card, buffer and rate reach the engine");
  P.set("arrange.zoomKey", Json("alt")); P.set("arrange.heightKey", Json("ctrl")); P.set("arrange.zoomInvert", Json(true));
  check(A->wheel.zoom == kAlt && A->wheel.height == kCtrl && A->wheelZoom(10) < 1, "Arrange: zoom keys");
  check(!A->wheel.pinchFlip, "Arrange: the pinch goes as on a touch screen");
  P.set("arrange.pinchFlip", Json(true)); check(A->wheel.pinchFlip, "Arrange: the pinch turned round");
  P.reset("arrange.pinchFlip"); check(!A->wheel.pinchFlip, "Arrange: and back");

  // a song on disk: backups, versions, autosave, the question before quitting
  const std::string song = dir + "/Test.421";
  std::string err;
  song::Song* S = A->song();
  if (!S) { a.newSong(""); S = A->song(); }
  check(S && S->save(song, err), "a song is saved " + err);
  S->setBpm(131); S->save("", err); S->setBpm(132); S->save("", err);
  size_t n = 0;
  for (auto& e : fs::directory_iterator(dir + "/song backups")) { (void)e; ++n; }
  check(!fs::exists(dir + "/Test backups"), "Backups: one set of them, not a second folder beside it");
  check(n >= 1, "Backups: the files before a save are kept (" + std::to_string(n) + ")");
  auto& tm = r.fr().timeMachine;
  check(tm.list().size() >= 3, "Time Machine: a version at each save");
  std::string data;
  int v131 = 0;
  for (auto& s : tm.list()) if (s.song == song && s.bpm == 131) v131 = s.id;
  tm.read(v131, &data);
  r.fr().restoreProject(data, "the version at 131 BPM");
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
  r.settle(5);  // earlier notices are gone
  r.fr().cmds.run("project.save");
  check(kept().empty(), "A save removes its autosave");
  {
    int n = 0;
    std::function<void(View*)> walk = [&](View* v) { n += v->describe().rfind("Saved", 0) == 0; for (auto& k : v->children()) walk(k.get()); };
    for (View* l : r.win().layers()) walk(l);
    check(n == 1 && r.findAny("Saved Test.421"), "Saving says so once, with the file's name (" + std::to_string(n) + ")");
  }
  check(a.closeAsked() && !r.asks() && kept().empty(), "Nothing unsaved: quits at once");

  // ended from outside (kill, a script): no question, the changes stay in the autosave, and it does not count as a crash
  A->song()->setBpm(141);
  check(fs::exists(dir + "/running.lock"), "A running app has its mark");
  a.endNow();
  check(kept().size() == 1, "Ended from outside: the unsaved changes are in the autosave");
  check(!fs::exists(dir + "/running.lock"), "Ended from outside: not marked as a crash");

  // the question switched off: the app closes, and the autosave has the changes (a fresh app: the one above has ended)
  {
    const std::string dir2 = dir + "-noask";
    fs::remove_all(dir2);
    Rig r2(dir2, out);
    AppCore& b = *r2.app;
    b.openSong(song);
    b.frame().prefs.set("project.askSave", Json(false));
    b.arrangement()->song()->setBpm(133);
    check(b.closeAsked(), "Ask before closing off: quits without a question");
    check(!b.frame().session.extra.get("kept").empty(), "Ask before closing off: the unsaved changes are kept for the next start");
  }
}

// a log-off (as an update or a crash) asks nothing: what was open comes back as it was, a never-saved song too (Ilja, 14 Dec 2026)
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
    check(r.app->closeAsked(true) && !r.asks(), "Log-off with a never-saved song: nothing is asked");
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
    check(r.app->closeAsked(true) && count() == 1, "Quit again without a change: still one kept file");
    check(s->save(file, err) && count() == 0, "Saved: the kept file goes " + err);
    s->setBpm(141);
    check(r.app->closeAsked(true) && count() == 1, "Quit with changes to a saved song");
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);
    auto* A = start(r);
    check(A->song()->bpm == 141 && A->song()->path == file && A->song()->dirty(), "Next start: the saved song is back with its unsaved changes and its file");
    song::Song onDisk;
    check(onDisk.open(file, err) && onDisk.bpm == 133, "The song's own file was not touched");
    // ✕ on the tabs: two songs of the same name, both kept
    r.fr().newProject({"", "Empty", "", 120});
    check(A->song()->path.empty() && count() == 1 && r.app->tabCount() == 2, "New: a tab of its own, the open song waits in the other");
    r.app->closeTab(0, Keep);
    check(r.app->tabCount() == 1 && A->song()->path.empty() && count() == 1 && !r.asks(), "Closed without the question: the song is kept");
    A->song()->setBpm(90);
    r.fr().newProject({"", "Empty", "", 120});
    A->song()->setBpm(91);
    r.fr().newProject({"", "Empty", "", 120});
    r.app->closeTab(1, Keep);
    r.app->closeTab(0, Keep);
    check(count() == 3, "Two songs called Untitled do not write over each other (" + std::to_string(count()) + ")");
    r.fr().cmds.run("project.openAutosave");
    r.settle(0.2);
    r.shot("bring-back");
    check(r.layers() >= 1, "Bring back an unsaved song: a list");
    r.closeAll();
    check(r.app->closeAsked(true), "Quit on an untouched new song");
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
    check(!r.app->closeTab(0, Keep) && A->song()->bpm == 78, "The kept copy cannot be written: the song stays open");
    check(!r.app->closeAsked(true) && r.app->closeAsked(true), "Quit says so once, then closes");
    r.fr().shutdown();
  }
}

// several songs in tabs, as in the web app
void testTabs(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "tabs").string();
  fs::remove_all(dir);
  auto start = [&](Rig& r) { r.fr().prefs.set("general.splash", Json(false)); r.app->newSong(""); r.fr().showStartup(); r.settle(0.2); return r.app->arrangement(); };
  std::string err;
  const std::string one = dir + "/One.421";
  {
    Rig r(dir, out);
    auto* A = start(r);
    AppCore& a = *r.app;
    A->song()->setBpm(101);
    A->song()->save(one, err);
    A->song()->name = "One";
    A->song()->setBpm(102);
    A->view().ppb = 22;
    A->locate(6);
    check(a.newSong("beat", 128) && a.tabCount() == 2 && a.tab() == 1 && A->song()->tracks.size() > 5, "A new song opens in a second tab");
    A->song()->setBpm(129);
    a.newSong("mix", 120);
    r.settle(0.2);
    r.shot("song-tabs");
    r.click(r.find(r.win().root(), "tab • One"));
    check(a.tab() == 0 && A->song()->bpm == 102 && A->song()->dirty() && A->view().ppb == 22 && A->cursor() == 6, "A click: the first song as it was left, with its place and zoom");
    {  // the Time Machine keeps each tab's versions with its own song
      a.switchTab(1);
      A->song()->setBpm(131);
      const std::string mine = A->song()->name;
      a.switchTab(0);
      int of1 = 0, wrong = 0;
      for (const frame::Snapshot& v : r.fr().timeMachine.list()) {
        of1 += v.bpm == 131 && v.song.find(mine) != std::string::npos;
        wrong += (v.bpm == 131 || v.bpm == 129) && v.song == one;
      }
      check(of1 == 1 && wrong == 0, "Leaving a tab with changes keeps a version of that song, not of the other one");
      a.switchTab(1);
      A->song()->setBpm(129);
      a.switchTab(0);
    }
    A->undo();
    check(A->song()->bpm == 101, "Its undo steps are still there");
    A->redo();
    check(a.openSong(one) && a.tabCount() == 3 && a.tab() == 0 && A->song()->bpm == 102, "Opening a song that is open already goes to its tab");
    a.moveTab(0, 2);
    check(a.tab() == 2 && A->song()->bpm == 102, "A tab moves to another place");
    r.settle(0.1);
    {  // drag it back to the front with the pointer
      const SkRect f = r.find(r.win().root(), "tab • One")->winRect(), g = r.find(r.win().root(), "tab • Untitled")->winRect();
      a.pointer({PointerEvent::Move, f.left() + 12, f.centerY()});
      a.pointer({PointerEvent::Down, f.left() + 12, f.centerY(), 0, 1, 0});
      for (float x = f.left() + 12; x > g.left() + 4; x -= 6) { a.pointer({PointerEvent::Move, x, f.centerY()}); r.frame(); }
      a.pointer({PointerEvent::Up, g.left() + 4, f.centerY(), 0, 1, 0});
      check(a.tab() == 0 && A->song()->bpm == 102, "Dragged to the front");
    }
    r.settle(0.1);
    r.click(r.find(r.win().root(), "tab • One"), 1);
    r.settle(0.1);
    r.shot("song-tab-menu");
    r.click(r.findAny("Duplicate"));
    check(a.tabCount() == 4 && A->song()->name == "One copy" && A->song()->path.empty() && A->song()->dirty() && A->song()->bpm == 102, "Right-click > Duplicate: a copy in its own tab");
    a.duplicateTab(3); a.duplicateTab(4); a.duplicateTab(5);
    check(a.tabCount() == 7 && !a.newSong("") && a.tabCount() == 7, "Seven songs at most");
    r.closeAll();
    while (a.tabCount() > 3) a.closeTab(a.tabCount() - 1, Keep);
    r.closeAll();
    a.switchTab(1);
    A->locate(3);
    check(a.closeAsked(true), "Quit with three songs open");
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);
    auto* A = start(r);
    AppCore& a = *r.app;
    check(a.tabCount() >= 2 && A->song()->bpm == 129 && A->cursor() == 3, "Next start: the tabs are back (" + std::to_string(a.tabCount()) + "), the one on screen too");
    check(a.switchTab(0) && A->song()->bpm == 102 && A->song()->path == one && A->song()->dirty() && A->view().ppb == 22, "A waiting tab opens with its unsaved change, file and zoom");
    A->song()->save("", err);
    A->song()->setBpm(103);
    A->song()->save("", err);
    r.fr().cmds.run("project.openBackup");
    r.settle(0.1);
    r.shot("backups");
    check(r.layers() >= 1, "Open a backup: a list");
    r.closeAll();
    r.fr().cmds.run("project.checkFile");
    bool fine = false;
    std::function<void(View*)> look = [&](View* v) { fine |= v->describe().rfind("The file is fine: all ", 0) == 0; for (auto& k : v->children()) look(k.get()); };
    for (View* l : r.win().layers()) look(l);
    check(fine && !r.findAny("OK"), "Check file reads it and says so in the corner, with nothing to click away");
    r.shot("check-file");
    r.closeAll();
    while (a.tabCount() > 1) a.closeTab(0, Keep);
    a.keyPiano()->setPlay(true);
    a.keyPiano()->toggleWindow();
    a.closeTab(0, Keep);
    r.settle(0.1);
    a.capsLock(true);
    check(!a.keyPiano()->active() && a.keyPiano()->hidden(), "The keyboard piano goes with the song, Caps Lock does not bring it");
    View* empty = r.find(r.win().root(), "No song");
    check(a.noSong() && a.tabCount() == 0 && empty && A->hidden() && a.devicesDock()->hidden() && a.bottomBar()->hidden() && r.findAny("Open a file…"),
          "✕ on the last tab: a grey window with the start screen, no song behind it");
    r.shot("no-song-start");
    r.closeAll();
    r.shot("no-song");
    auto grey = [&] {
      SkPixmap pm;
      r.surf->peekPixels(&pm);
      const SkColor c = pm.getColor(r.W / 2, r.H / 2);
      bool same = std::abs((int)SkColorGetR(c) - (int)SkColorGetB(c)) <= 4;  // the flat theme's greys have a breath of blue
      for (int y = 2; y < r.H; y += 7) for (int x = 2; x < r.W; x += 7) same &= pm.getColor(x, y) == c;
      return same;
    };
    check(grey(), "The start screen closed: every pixel is the same grey");
    auto key = [&](Key k, uint32_t mods) { a.key({true, false, k, mods}); a.key({false, false, k, mods}); r.settle(0.1); };
    for (Key k : {Key::Space, Key::R, Key::M, Key::X, Key::Tab, Key::Delete, Key::Num3}) key(k, 0);
    for (auto& c : r.fr().cmds.all()) if (!r.fr().cmds.allowed(c)) check(!r.fr().cmds.run(c.id), "off without a song: " + c.id);
    for (int c = 0; c < (int)Command::FirstById + (int)AppCore::menuIds().size(); ++c) if (!a.menuEnabled((Command)c)) a.command((Command)c);
    r.settle(0.2);
    check(a.noSong() && !A->playing() && r.layers() == 0 && grey(), "Keys and menu items that need a song do nothing");
    check(!a.menuEnabled(Command::Save) && !a.menuEnabled(Command::Undo) && !a.menuEnabled(Command::Export) && a.menuEnabled(Command::OpenFile) &&
              a.menuEnabled(Command::StartScreen) && a.menuEnabled(Command::Settings) && a.menuEnabled(Command::Quit) && a.menuEnabled(Command::BringBack),
          "The menu bar: Save, Undo and Export are grey; Open, Start screen, Settings and Quit are not");
    a.command(Command::Settings);
    r.settle(0.2);
    check(r.layers() == 1, "Settings open without a song");
    r.closeAll();
    a.filesDropped({"/nowhere/kick.wav"}, 400, 300);
    check(a.noSong(), "A sound dropped on it makes no song");
    r.closeAll();
    a.pointer({PointerEvent::Down, 400, 300, 0, 2, 0});
    a.pointer({PointerEvent::Up, 400, 300, 0, 2, 0});
    r.settle(0.1);
    check(r.findAny("Open a file…"), "Double-click on the grey: the start screen");
    r.closeAll();
    check(a.openSong(one) && !a.noSong() && a.tabCount() == 1 && !A->hidden() && A->song()->bpm == 103, "A song opens from there, in the only tab");
    r.settle(0.2);
    check(!r.find(r.win().root(), "No song") && a.keyPiano()->active() && !a.keyPiano()->hidden(), "The grey is gone, the keyboard piano is back");
    a.keyPiano()->setPlay(false);  // and its window with it
    check(a.keyPiano()->hidden(), "The keyboard piano off: its window goes too");
    a.closeTab(0, Keep);
    r.closeAll();
    check(!a.openSong(std::string("/nowhere/x.421")) && a.noSong() && a.tabCount() == 0, "A file that cannot be read: still no song");
    r.closeAll();
    key(Key::N, kPrimary);
    check(r.findAny("Open a file…"), "Cmd+N: the start screen");
    r.closeAll();
    r.fr().newProject({"", "Empty", "", 120});
    check(!a.noSong() && a.tabCount() == 1 && A->song()->tracks.size() == 2, "A new project from there");
    a.closeTab(0, Keep);
    r.closeAll();
    A->song()->setBpm(99);
    A->edited(false);
    check(!a.noSong() && a.tabCount() == 1 && !A->hidden(), "Something made all the same (from a controller) is a new song that shows");
    a.closeTab(0, Keep);
    r.closeAll();
    check(a.closeAsked(true), "Quit with no song open");
    r.fr().shutdown();
  }
  {
    Rig r(dir, out);
    start(r);
    check(r.app->noSong() && r.app->tabCount() == 0 && r.findAny("Open a file…"), "Next start: no song, with the start screen");
    r.closeAll();
    r.app->newSong("beat", 128);
    check(!r.app->noSong() && r.app->tabCount() == 1 && r.app->closeAsked(true), "And a new song from there");
    r.fr().shutdown();
  }
}

// the question before a song closes, and the songs that were not saved (Ilja, 26 Dec 2026)
struct Closing {
  std::string dir;
  int kept() const {
    int n = 0;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir + "/autosave", ec)) n += e.path().extension() == ".421";
    return n;
  }
  static double bpmOf(const std::string& file) {
    song::Song s;
    std::string err;
    return s.open(file, err) ? s.bpm : -1;
  }
  std::vector<double> keptBpms() const {
    std::vector<double> v;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir + "/autosave", ec)) if (e.path().extension() == ".421") v.push_back(bpmOf(e.path().string()));
    return v;
  }
  // every kept copy looks as if it was written and closed `days` ago
  void age(double days) const {
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir + "/autosave", ec)) {
      if (e.path().extension() == ".json") {
        std::string t;
        bool ok = false;
        readFile(e.path().string(), &t);
        Json j = Json::parse(t, &ok);
        if (j.getNum("closed") > 0) j.set("closed", Json((double)std::time(nullptr) - days * 86400));
        writeFileAtomic(e.path().string(), j.dump(true));
      }
      fs::last_write_time(e.path(), fs::file_time_type::clock::now() - std::chrono::seconds((long long)(days * 86400)), ec);
    }
  }
};

ui::ArrangeScreen* startApp(Rig& r) {
  r.fr().prefs.set("general.splash", Json(false));
  r.app->newSong("");
  r.fr().showStartup();
  r.settle(0.1);
  return r.app->arrangement();
}

void testAskSave(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "ask").string();
  fs::remove_all(dir);
  Closing C{dir};
  std::string err;
  const std::string one = dir + "/One.421", two = dir + "/Two.421", three = dir + "/Three.421";
  {
    Rig r(dir, out);
    AppCore& a = *r.app;
    auto* A = startApp(r);
    auto press = [&](const char* b) { r.settle(0.05); r.click(r.findAny(b)); r.settle(0.05); };
    // a new song: ✕, Cancel, Escape, Don't save
    std::vector<float> L(48000, 0.25f);
    const std::string buf = A->song()->addAudio(L, {}, 48000, err);
    A->song()->addAudioClip(1, buf, 8, "Hum");
    A->song()->setBpm(101);
    check(!a.closeTab(0) && r.asks() && a.tabCount() == 1 && A->song()->bpm == 101, "✕ on a song with unsaved work: a question, the song stays meanwhile");
    check(C.kept() == 1, "The copy is written before the question shows");
    r.shot("ask-one");
    a.closeTab(0); a.closeAsked();
    check(r.layers() == 1, "One question at a time");
    press("Cancel");
    check(!r.asks() && a.tabCount() == 1 && A->song()->bpm == 101 && A->song()->dirty(), "Cancel: nothing happened");
    a.closeTab(0);
    a.key({true, false, Key::Escape, 0});
    check(!r.asks() && a.tabCount() == 1, "Escape = Cancel");
    a.closeTab(0);
    press("Don't save");
    check(a.noSong() && C.kept() == 1, "Don't save: closed, and put away");
    r.closeAll();
    // the window with the unsaved songs
    r.fr().cmds.run("project.openAutosave");
    r.settle(0.1);
    r.shot("unsaved-songs");
    check(r.findAny("Unsaved songs") && r.findAny("Untitled"), "File > Unsaved songs shows it");
    press("Open");
    int ti = -1, ci = -1;
    std::string clip;
    for (auto& t : A->song()->tracks) for (auto& c : t.clips) if (c.name == "Hum") clip = c.id;
    check(!a.noSong() && A->song()->bpm == 101 && A->song()->dirty() && A->song()->findClip(clip, ti, ci) && !A->song()->wavPath(A->song()->tracks[ti].clips[ci].buf).empty(),
          "Open: it is back, its recording too");
    check(!r.findAny("Unsaved songs"), "The window is gone");
    r.fr().cmds.run("project.openAutosave");
    r.settle(0.1);
    check(r.findAny("Nothing here") && !r.findAny("Nothing here")->hidden(), "A song in a tab is not listed");
    r.shot("unsaved-none");
    r.closeAll();
    // Save on a song without a file: it asks where; cancelled there = nothing is closed
    a.closeTab(0);
    press("Save");
    check(r.host.saveAsked == 1 && a.tabCount() == 1 && !a.noSong() && A->song()->bpm == 101 && A->song()->dirty(), "Save, then the file dialog is cancelled: the song stays open, unsaved");
    r.host.saveTo = {dir + "/nowhere/deep/x.421"};
    std::ofstream(dir + "/nowhere", std::ios::binary) << "a file where the folder should be";
    a.closeTab(0);
    press("Save");
    check(a.tabCount() == 1 && !a.noSong() && A->song()->dirty() && C.kept() == 1, "Save where nothing can be written: the song stays open");
    r.closeAll();
    r.host.saveTo = {one};
    a.closeTab(0);
    a.key({true, false, Key::Enter, 0});
    r.settle(0.05);
    check(a.noSong() && C.kept() == 0 && C.bpmOf(one) == 101, "Enter = Save: in its file, closed, no copy left");
    r.closeAll();
    // a song with a file
    a.openSong(one);
    check(a.closeTab(0) && !r.asks(), "Nothing unsaved: ✕ closes at once");
    r.closeAll();
    a.openSong(one);
    A->song()->setBpm(102);
    a.closeTab(0);
    press("Save");
    check(a.noSong() && C.bpmOf(one) == 102 && C.kept() == 0, "Save on a song with a file: no dialog, saved and closed");
    r.closeAll();
    a.openSong(one);
    A->song()->setBpm(103);
    a.closeTab(0);
    press("Don't save");
    check(C.bpmOf(one) == 102 && C.keptBpms() == std::vector<double>{103}, "Don't save: the file as it was, the changes put away");
    r.closeAll();
    r.fr().cmds.run("project.openAutosave");
    press("Open");
    check(A->song()->bpm == 103 && A->song()->path == one, "Open: the changes are back on the song's own file");
    a.closeTab(0);
    press("Don't save");
    r.closeAll();
    a.openSong(one);
    A->song()->setBpm(104);
    A->song()->save("", err);
    fs::last_write_time(one, fs::file_time_type::clock::now() + std::chrono::seconds(5));
    r.fr().cmds.run("project.openAutosave");
    press("Open");
    check(a.tabCount() == 2 && A->song()->bpm == 103 && A->song()->path.empty() && A->song()->name == "One (unsaved)" && C.bpmOf(one) == 104,
          "The file was saved since then: the old changes open as a song of their own, so no Save writes over the newer one");
    // two songs at once: other tabs
    a.closeTab(1, Keep);
    r.closeAll();
    a.newSong("");
    A->song()->setBpm(110);
    A->song()->save(two, err);
    A->song()->setBpm(111);
    a.newSong("");
    A->song()->setBpm(120);
    a.switchTab(0);
    r.settle(0.05);
    r.click(r.find(r.win().root(), "tab • One") ? r.find(r.win().root(), "tab • One") : r.find(r.win().root(), "tab One"), 1);
    press("Close other tabs");
    r.shot("ask-two");
    check(r.findAny("Save all") && a.tabCount() == 3, "Close other tabs: one question for both");
    r.host.saveTo = {""};
    press("Save all");
    check(a.tabCount() == 3 && C.bpmOf(two) == 111, "The new one's file dialog is cancelled: all tabs stay, what was saved is saved");
    r.settle(0.1);
    r.closeAll();
    // quit with several: cancelled, then saved
    a.switchTab(1);
    A->song()->setBpm(112);
    r.host.saveTo = {three};
    check(!a.closeAsked() && r.asks() && r.host.quits == 0, "Quit with two unsaved songs: the question, the app still runs");
    press("Cancel");
    check(r.host.quits == 0 && !r.fr().down() && a.tabCount() == 3, "Cancel: the app goes on");
    r.fr().cmds.run("app.quit");
    press("Save all");
    check(r.host.quits == 1 && r.fr().down() && C.bpmOf(two) == 112 && C.bpmOf(three) == 120, "Save all: every song is in its file, then the app ends");
    check(a.closeAsked(), "The system's own question after that: yes, end");
  }
  {
    Rig r(dir, out);
    AppCore& a = *r.app;
    auto* A = startApp(r);
    check(a.tabCount() == 3 && !A->song()->dirty(), "Next start: the three songs, all saved");
    auto press = [&](const char* b) { r.settle(0.05); r.click(r.findAny(b)); r.settle(0.05); };
    a.switchTab(1);
    A->song()->setBpm(113);
    a.newSong("");
    A->song()->setBpm(130);
    a.switchTab(0);
    a.closeAsked();
    press("Don't save");
    check(r.host.quits == 1 && r.fr().down(), "Quit, Don't save: the app ends");
  }
  {
    Rig r(dir, out);
    AppCore& a = *r.app;
    auto* A = startApp(r);
    a.switchTab(1);
    check(a.tabCount() == 3 && A->song()->bpm == 112 && !A->song()->dirty(), "Next start: the song's file as it was saved last, the new one is not there (" + std::to_string(a.tabCount()) + ")");
    std::vector<double> k = C.keptBpms();
    check(std::count(k.begin(), k.end(), 113) == 1 && std::count(k.begin(), k.end(), 130) == 1, "Both are among the unsaved songs");
    // a power cut while the question waits
    a.newSong("");
    A->song()->setBpm(131);
    a.closeAsked();
    check(r.asks(), "The question is open");
  }
  {
    fs::remove(dir + "/running.lock");
    Rig r(dir, out);
    AppCore& a = *r.app;
    auto* A = startApp(r);
    check(A->song()->bpm == 131 && A->song()->dirty(), "Power cut while the question waits: the song is back");
    // a restart asks nothing and brings everything back
    r.fr().relaunch = [] { return true; };
    r.fr().cmds.run("app.restart");
    check(r.host.quits == 1 && !r.asks(), "Restart Fortuan: no question");
    (void)a;
  }
  {
    Rig r(dir, out);
    AppCore& a = *r.app;
    auto* A = startApp(r);
    check(A->song()->bpm == 131 && A->song()->dirty(), "After the restart: the unsaved song is open again");
    auto press = [&](const char* b) { r.settle(0.05); r.click(r.findAny(b)); r.settle(0.05); };
    // 30 days
    const int before = C.kept();
    C.age(29);
    r.fr().cmds.run("project.openAutosave");
    r.settle(0.1);
    check(C.kept() == before && r.findAny("Unsaved songs"), "29 days: all still there");
    r.closeAll();
    C.age(31);
    r.host.trashWorks = false;
    r.fr().cmds.run("project.openAutosave");
    r.closeAll();
    check(C.kept() == before, "31 days, and the Trash does not take them: they stay");
    r.host.trashWorks = true;
    r.fr().cmds.run("project.openAutosave");
    r.closeAll();
    int trash = 0;
    for (auto& e : fs::directory_iterator(dir + "/Trash")) { (void)e; ++trash; }
    check(C.keptBpms() == std::vector<double>{131} && trash == before - 1, "31 days: in the Trash, but never the one that is open in a tab");
    // Delete in the window
    a.closeTab(a.tab());
    press("Don't save");
    r.closeAll();
    r.fr().cmds.run("project.openAutosave");
    press("Delete");
    check(C.kept() == 0, "Delete: to the Trash");
    r.closeAll();
    // no copy can be written
    fs::remove_all(dir + "/autosave");
    std::ofstream(dir + "/autosave", std::ios::binary) << "a file where the folder should be";
    a.newSong("");
    A->song()->setBpm(140);
    const int n = a.tabCount();
    a.closeTab(a.tab());
    press("Don't save");
    check(a.tabCount() == n && A->song()->bpm == 140 && r.findAny("Close anyway"), "Don't save, but no copy can be written: it says so first");
    r.shot("ask-no-copy");
    a.key({true, false, Key::Enter, 0});
    check(a.tabCount() == n && A->song()->bpm == 140, "Enter there keeps the song open");
    a.closeAsked();
    press("Don't save");
    press("Close anyway");
    check(r.host.quits == 1, "Close anyway: the app ends");
  }
  fs::remove(dir + "/autosave");
  {  // the switch in Settings
    Rig r(dir, out);
    auto* A = startApp(r);
    r.fr().prefs.set("project.askSave", Json(false));
    r.app->newSong("");
    A->song()->setBpm(150);
    check(r.app->closeTab(r.app->tab()) && !r.asks() && C.kept() == 1, "Ask to save off: ✕ closes at once, the song is kept");
    r.fr().shutdown();
  }
}

// Hundreds of random edits, closes, quits, log-offs and power cuts: the last state of every song is always in a tab, in its
// file or among the kept ones. Every edit writes a tempo that no other edit has.
void testNeverLost(const std::string& out) {
  int lost = 0, events = 0, starts = 0, answers[3] = {0, 0, 0};
  for (int seed = 1; seed <= 6; ++seed) {
    const std::string dir = (fs::path(out) / "state" / ("lost" + std::to_string(seed))).string();
    fs::remove_all(dir);
    Closing C{dir};
    std::minstd_rand rnd((unsigned)seed);
    auto roll = [&](int n) { return (int)(rnd() / 7 % (unsigned)n); };
    std::set<long> want;  // tempo x 100 of the last state of every song
    long next = 4000;
    int files = 0;
    std::unique_ptr<Rig> r;
    auto key = [](double bpm) { return std::lround(bpm * 100); };
    auto verify = [&](const char* after) {
      std::set<long> have;
      for (double b : C.keptBpms()) have.insert(key(b));
      std::error_code ec;
      for (auto& e : fs::directory_iterator(dir, ec)) if (e.path().extension() == ".421") have.insert(key(C.bpmOf(e.path().string())));
      if (r && !r->fr().down() && !r->app->noSong()) have.insert(key(r->app->arrangement()->song()->bpm));
      for (long w : want)
        if (!have.count(w)) { ++lost; std::printf("     seed %d, event %d: tempo %.2f is lost after %s\n", seed, events, w / 100.0, after); }
    };
    auto start = [&] {
      std::error_code ec;
      fs::remove(dir + "/running.lock", ec);
      r = std::make_unique<Rig>(dir, out);
      startApp(*r);
      r->closeAll();
      ++starts;
    };
    // the answer to the question, if there is one; a save dialog gives a new file, or is cancelled
    auto answer = [&] {
      r->settle(0.03);
      if (!r->asks()) return;
      const int k = roll(3);
      ++answers[k];
      r->host.saveTo.clear();
      for (int i = 0; i < 8; ++i) r->host.saveTo.push_back(roll(4) ? dir + "/F" + std::to_string(++files) + ".421" : "");
      r->click(k == 0 ? r->findAny("Cancel") : k == 1 ? r->findAny("Don't save") : r->findAny("Save all") ? r->findAny("Save all") : r->findAny("Save"));
      r->settle(0.03);
    };
    start();
    for (int e = 0; e < 60 && lost < 5; ++e, ++events) {
      AppCore& a = *r->app;
      const char* what = "";
      switch (roll(10)) {
        case 0: case 1: case 2: case 3: {
          what = "an edit";
          if (a.noSong()) { a.newSong(""); r->closeAll(); }
          song::Song* s = a.arrangement()->song();
          want.erase(key(s->bpm));
          s->setBpm(++next / 100.0);
          want.insert(next);
          break;
        }
        case 4: what = "a new song"; a.newSong(""); break;
        case 5: what = "another tab"; if (a.tabCount() > 1) a.switchTab(roll(a.tabCount())); break;
        case 6: what = "closing a tab"; if (a.tabCount()) { a.closeTab(roll(a.tabCount())); answer(); } break;
        case 7: {
          what = "opening an unsaved song";
          r->fr().cmds.run("project.openAutosave");
          r->settle(0.03);
          if (View* o = r->findAny("Open")) r->click(o);
          break;
        }
        case 8: {
          what = "Quit";
          if (a.closeAsked()) r->fr().shutdown();
          else answer();
          if (r->fr().down()) { verify("Quit, before the next start"); start(); }
          break;
        }
        case 9: {
          const int how = roll(3);
          what = how == 0 ? "a log-off" : how == 1 ? "a kill" : "a power cut while the question waits";
          if (how == 0) { a.closeAsked(true); r->fr().shutdown(); }
          else if (how == 1) a.endNow();
          else a.closeAsked();
          start();
          break;
        }
      }
      r->closeAll();
      verify(what);
    }
    r->fr().shutdown();
  }
  check(lost == 0, "Never lost: " + std::to_string(events) + " random events, " + std::to_string(starts) + " starts, " + std::to_string(answers[0]) + " x Cancel, " +
                       std::to_string(answers[1]) + " x Don't save, " + std::to_string(answers[2]) + " x Save");
}

// your own templates
size_t gKept = 0;  // the tracks of the song that is saved as one
void testTemplates(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "templates").string();
  fs::remove_all(dir);
  auto start = [&](Rig& r) { r.fr().prefs.set("general.splash", Json(false)); r.app->newSong(""); r.fr().showStartup(); r.settle(0.2); return r.app->arrangement(); };
  auto named = [](song::Song* s, const std::string& n) { for (auto& t : s->tracks) if (t.name == n) return &t; return (song::Track*)nullptr; };
  std::string err;
  {
    Rig r(dir, out);
    auto* A = start(r);
    check(r.app->newSong("beat", 128), "Beatmaking opens");
    song::Song* s = A->song();
    auto *kit = named(s, "Drum kit"), *bass = named(s, "Bass");
    check(kit && bass && kit->clips.empty() && s->loopOn && s->loopA == 0 && s->loopB == 16 && s->bpm == 128, "Its tracks are empty, with a 4-bar loop");
    check(kit && !kit->grp.empty() && named(s, "Reverb") && named(s, "Reverb")->fx.size() == 1 && named(s, "Chords") && !named(s, "Chords")->sends.empty(),
          "Groups, returns and sends are set up");
    check(!s->dirty(), "An untouched template is not unsaved work");
    s->save(out + "/beat.421", err);
    r.shot("template-beat");
    r.app->newSong("mix", 120);
    check(A->song()->masterFx.size() == 3 && named(A->song(), "Drum bus") && named(A->song(), "Drum bus")->group, "Mix session: a master chain and group buses");

    r.app->newSong("beat");
    s = A->song();
    // save as a template
    std::vector<float> L(48000, 0.25f);
    const std::string buf = A->song()->addAudio(L, {}, 48000, err);
    check(!A->song()->addAudioClip(1, buf, 8, "Hum").empty(), "An audio clip goes in " + err);
    A->song()->setBpm(97);
    gKept = A->song()->tracks.size();
    r.fr().cmds.run("project.saveTemplate");
    r.settle(0.1);
    r.shot("save-template");
    r.click(r.findAny("OK"));
    r.settle(0.1);
    r.shot("template-what");
    r.click(r.findAny("Everything, with clips"));
    check(fs::exists(dir + "/templates/My template.421") && A->song()->path.empty(), "Save as template writes a template, the song itself stays unsaved");
    r.fr().cmds.run("project.saveTemplate");
    r.settle(0.1);
    r.click(r.findAny("OK"));
    r.settle(0.1);
    r.click(r.findAny("Tracks, devices and mixer"));
    r.settle(0.1);
    check(r.findAny("Replace") != nullptr, "The same name asks before it replaces");
    r.closeAll();
    r.fr().cmds.run("file.start");
    r.settle(0.1);
    r.shot("start-screen");
    check(r.findAny("My template Your template") != nullptr && r.findAny("Empty song One instrument and one audio track") != nullptr, "The start screen lists it");
    r.click(r.findAny("My template Your template"));
    s = A->song();
    check(s->bpm == 97 && s->tracks.size() == gKept && s->path.empty() && s->name == "Untitled" && !s->dirty(), "A click opens a new song from it");
    int ti = -1, ci = -1;
    std::string clip;
    for (auto& t : s->tracks) for (auto& c : t.clips) if (c.name == "Hum") clip = c.id;
    check(s->findClip(clip, ti, ci) && !s->wavPath(s->tracks[ti].clips[ci].buf).empty(), "With its audio");
    // the New project window, as in the web app
    r.fr().cmds.run("project.saveTemplate");
    r.settle(0.1);
    static_cast<ui::TextField*>(r.findAny("Name"))->setValue("Setup");
    r.click(r.findAny("OK"));
    r.settle(0.1);
    r.click(r.findAny("Tracks, devices and mixer"));
    r.closeAll();
    r.fr().cmds.run("project.new");
    r.settle(0.1);
    r.shot("new-project");
    r.click(r.findAny("card Setup"));
    static_cast<ui::TextField*>(r.findAny("Project name"))->setValue("Sketch");
    r.click(r.findAny("Create"));
    {
      int clips = 0;
      for (auto& t : A->song()->tracks) clips += (int)t.clips.size();
      check(A->song()->name == "Sketch" && A->song()->tracks.size() == gKept && clips == 0 && A->song()->bpm == 97, "New project: your template without clips, with the name you typed");
    }
    r.fr().cmds.run("project.new");
    r.settle(0.1);
    r.click(r.findAny("card Songwriter"));
    check(static_cast<ui::TextField*>(r.findAny("Project name"))->value() == "Songwriter", "A template's card gives its name and tempo");
    r.click(r.findAny("Create"));
    check(A->song()->bpm == 100 && A->song()->tracks.size() == 7 && A->song()->sections.size() == 10, "Songwriter opens with its song form");
    r.fr().cmds.run("project.new");
    r.settle(0.1);
    r.click(r.findAny("Create"));
    check(A->song()->tracks.size() == 2 && A->song()->name.rfind("Project ", 0) == 0, "Empty: one audio and one instrument track");
    r.fr().cmds.run("project.songInfo");
    r.settle(0.1);
    static_cast<ui::TextField*>(r.findAny("Who made it"))->setValue("Ilja");
    r.shot("song-info");
    r.click(r.findAny("Done"));
    check(std::string(A->song()->value().get("info").get("artist").str()) == "Ilja" && A->song()->dirty(), "Song info is saved in the song");
    r.closeAll();
    {  // the cover: into the file, and gone from it when it is removed
      song::Song* q = A->song();
      sk_sp<SkSurface> big = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(3000, 1500));
      big->getCanvas()->clear(0xffff9a3c);
      SkPixmap pm;
      big->peekPixels(&pm);
      const std::string pic = r.out + "/cover-in.png", file = r.out + "/With cover.421";
      { SkFILEWStream w(pic.c_str()); SkPngEncoder::Encode(&w, pm, {}); }
      const std::string id = r.app->takeCover(pic);
      check(id.size() == 64, "A picture is taken as the cover");
      auto im = files::decodePicture(q->cover(id));
      check(im && im->width() == 2048 && im->height() == 1024, "A big picture is made 2048 pixels wide");
      q->setSongKey("info", fm::objWith(q->value().get("info"), fm::key("coverId"), fm::Value::str(id)));
      r.fr().cmds.run("project.songInfo");
      r.settle(0.1);
      r.shot("song-info-cover");
      r.closeAll();
      std::string err;
      check(q->save(file, err), "It is saved");
      song::Song back;
      check(back.open(file, err) && back.cover(id) == q->cover(id), "The cover is in the file");
      check(back.save(file, err) && back.open(file, err) && !back.cover(id).empty(), "Saving again keeps it");
      back.setSongKey("info", fm::objWithout(back.value().get("info"), fm::key("coverId")));
      song::Song none;
      check(back.save(r.out + "/No cover.421", err) && none.open(r.out + "/No cover.421", err) && none.cover(id).empty(), "Removing it takes it out of the file");
    }
    {  // Settings > Project: the song's own buttons, where backups go, the song's picture
      song::Song* q = A->song();
      auto& p = r.fr().prefs;
      std::string err;
      openSettings(r.win(), p, [&r](const std::string& id) { r.fr().cmds.run(id); }, "project");
      r.settle(0.1);
      r.shot("settings-Project");
      check(r.findAny("Collect all samples") && r.findAny("Song info…"), "Settings: the Project page has the song's buttons");
      r.closeAll();
      p.set("project.backupsInApp", Json(true));
      const std::string dir = r.app->backupFolder(q->path);
      check(q->save("", err) && fs::exists(fs::path(dir)) && !fs::is_empty(fs::path(dir)), "Backups go into the app's folder when it is on");
      p.set("project.backupsInApp", Json(false));
      auto has = [&](const char* part) { std::string b; fm::zip::Reader z; return readFile(q->path, &b) && z.open(b, err) && z.find(part) != nullptr; };
      check(has("preview/wide.png"), "The song's picture is in its file");
      p.set("project.pictures", Json(false));
      check(q->save("", err) && !has("preview/wide.png") && !has("preview/icon.png"), "Switched off, the picture is gone from the file");
      p.set("project.pictures", Json(true));
      p.set("project.pngNext", Json(true));
      check(q->save("", err) && has("preview/wide.png") && fs::exists(fs::path(q->path).replace_extension(".png")), "The picture beside the song");
      p.set("project.pngNext", Json(false));
    }
    {  // Undo and Redo work again after the song was closed and opened (the web app's history in the file)
      song::Song* q = A->song();
      auto& p = r.fr().prefs;
      std::string err;
      const std::string file = r.out + "/With undo.421", again = r.out + "/With undo 2.421";
      auto part = [&](const std::string& f, const char* n) { std::string b, t; fm::zip::Reader z; return readFile(f, &b) && z.open(b, err) && z.get(n, 1u << 24, t, err) ? t : std::string(); };
      auto pieces = [&](const std::string& f) { std::string b; fm::zip::Reader z; int n = 0; if (readFile(f, &b) && z.open(b, err)) for (auto& e : z.entries()) n += e.name.rfind("obj/", 0) == 0; return n; };
      song::Song w;
      check(w.openValue(q->value(), "undo") && !w.canUndo(), "A fresh song has no steps");
      const std::string was = fm::json::toText(w.value().get("tracks"));
      for (int i = 0; i < 50; ++i) w.setBpm(100 + i);
      w.setTrackFlag(0, "mute", !w.tracks[0].mute);
      w.setBpm(60);
      w.undo();
      w.undo();
      check(w.bpm == 149 && w.saveCopy(file, err), "Saved with steps to undo and two to redo " + err);
      song::Song b;
      check(b.open(file, err) && b.bpm == 149 && !b.dirty(), "It opens as it was saved " + err);
      check(b.history().undoSteps().size() == 40 && b.history().redoSteps().size() == 2, "40 steps back and 2 forward came with it");
      check(b.undoLabel() == w.undoLabel() && b.redoLabel() == w.redoLabel(), "The steps keep their names");
      check(b.undo() && b.bpm == 148 && b.undo() && b.bpm == 147 && b.dirty(), "Undo goes back through them");
      check(b.redo() && b.redo() && b.bpm == 149, "Redo comes forward again");
      check(fm::json::toText(b.value().get("tracks")) == was, "The tracks are the same after it");
      check(b.redo() && b.tracks[0].mute != w.tracks[0].mute && b.redo() && b.bpm == 60 && !b.canRedo(), "Redo reaches the newest step");
      b.undo();
      check(b.save(again, err), "It is saved a second time " + err);
      song::Song c;
      check(c.open(again, err) && c.history().undoSteps().size() == 40 && c.history().redoSteps().size() == 1 && c.undo() && c.bpm == 149, "The second file has the steps too");
      c.setBpm(77);
      check(!c.canRedo() && c.undo() && c.bpm == 149, "A new change after opening is a step of its own");
      const int n0 = pieces(again);
      for (int i = 0; i < 3; ++i) { song::Song d; d.open(again, err); d.save(again, err); }
      check(pieces(again) == n0, "Saving again and again does not make the file grow");
      p.set("project.undoKeep", Json("20"));
      check(w.saveCopy(file, err) && b.open(file, err) && b.history().undoSteps().size() == 20, "Settings: 20 steps");
      p.set("project.undoKeep", Json("40"));
      p.set("project.undoInFile", Json(false));
      check(w.saveCopy(file, err) && part(file, "history/index.json").empty() && b.open(file, err) && !b.canUndo() && b.bpm == 149, "Switched off, the file has no history");
      p.set("project.undoInFile", Json(true));
      check(w.saveCopy(file, err, false) && part(file, "history/index.json").empty(), "A template gets none");
    }
    {  // Start me a loop: three tracks, one undo
      song::Song* q = A->song();
      const size_t n = q->tracks.size();
      size_t back = 0;
      while (back < n && q->tracks[n - 1 - back].kind == "return") ++back;
      const size_t at = n - back;
      A->locate(9);
      r.fr().cmds.run("project.startLoop");
      check(q->tracks.size() == n + 3 && q->tracks[at].name == "Drums" && q->tracks[at].clips.size() == 1 && q->tracks[at].clips[0].start == 8 && q->tracks[at + 2].clips[0].notes.size() >= 12,
            "Start me a loop: drums, bass and chords at the playhead's bar");
      check(q->loopOn && q->loopA == 8 && q->loopB == 24, "The loop is around them");
      r.settle(0.1);
      r.shot("start-loop");
      A->undo();
      check(A->song()->tracks.size() == n && !(q->loopOn && q->loopB == 24), "One undo takes it all back");
      q = A->song();
      check(q->addSig(0, 3, 4), "The song in 3/4");
      A->locate(7);
      r.fr().cmds.run("project.startLoop");
      check(q->tracks[at].name == "Drums" && q->tracks[at].clips[0].start == 6 && q->loopA == 6, "In 3/4 it starts at the bar's own start");
      A->undo();
      A->undo();
      check(A->song()->tracks.size() == n && A->song()->sigs.flat(), "Both undone");
    }
    {  // a whole track as a preset: its sound, effects, mixer settings and samples, without the clips
      std::string err;
      song::Song from, to;
      const std::string file = r.out + "/Track preset.421", dir = r.out + "/preset-tmp";
      auto V = [](const char* json) { fm::Value v; std::string e; fm::json::read(json, v, e); return v; };
      check(from.openValue(V(R"({"bpm":120,"tracks":[
        {"id":"g","kind":"group","name":"Bus","vol":0.5,"clips":[],"fx":[{"id":"f1","type":"eq","p":{"g":3}},{"id":"f2","type":"comp","p":{"sc":{"src":"a"}}},{"id":"f3","type":"comp","p":{"sc":{"src":"b"}}},{"id":"f4","type":"duck","p":{"src":"r1"}}]},
        {"id":"a","kind":"audio","name":"Kick","grp":"g","mute":true,"vol":0.7,"sends":{"r1":0.4,"r9":0.2},"inst":{"buf":"smp1"},"clips":[{"id":"c1","start":0,"len":4}],"fx":[]},
        {"id":"b","kind":"audio","name":"Other","clips":[],"fx":[]},
        {"id":"r1","kind":"return","name":"Echo","clips":[],"fx":[]},{"id":"r9","kind":"return","name":"Gone","clips":[],"fx":[]}]})"), "from"), "a song with a group");
      fs::create_directories(r.out + "/preset-from");
      from.writeAudio(r.out + "/preset-from", err);
      std::vector<float> L(4800);
      for (size_t i = 0; i < L.size(); ++i) L[i] = std::sin(i * 0.05f) * 0.5f;
      check(!from.addAudioAs("smp1", L, {}, 48000, err).empty(), "with a sample " + err);
      check(trackpresets::saveTrack(from, 0, file, err), "The group is saved as a track preset " + err);
      to.openValue(V(R"({"bpm":90,"tracks":[{"id":"a","kind":"audio","name":"Mine","clips":[],"fx":[]},{"id":"zz","kind":"return","name":"Echo","clips":[],"fx":[]}]})"), "to");
      fs::create_directories(r.out + "/preset-to");
      to.writeAudio(r.out + "/preset-to", err);
      fs::create_directories(dir);
      err.clear();
      auto got = trackpresets::loadTracks(to, file, dir, err);
      check(got.size() == 2 && got[0].get("name").str() == "Bus" && got[1].get("name").str() == "Kick", "It comes back with the tracks inside it " + err);
      if (got.size() == 2) {
        check(got[1].get("id").str() != "a" && got[1].get("grp").str() == got[0].get("id").str(), "The ids are new and the track is still in its group");
        check(got[1].get("clips").size() == 0 && got[1].get("vol").num() == 0.7 && got[0].get("fx").at(0).get("p").get("g").num() == 3, "No clips, the same mixer settings and effects");
        check(got[1].get("sends").get("zz").num() == 0.4 && got[1].get("sends").size() == 1, "Sends go to the return with the same name, others are left out");
        fm::Value F = got[0].get("fx");
        check(F.at(1).get("p").get("sc").get("src").str() == got[1].get("id").str() && F.at(2).get("p").get("sc").get("src").str().empty() && F.at(3).get("p").get("src").str() == "zz",
              "Sidechains follow: a track inside, none, a track with the same name");
        check(!to.wavPath(std::string(got[1].get("inst").get("buf").str())).empty(), "The sample came along");
      }
      check(fs::is_empty(dir), "Nothing is left behind");
      // by hand: the track menu's list
      song::Song* q = A->song();
      const size_t n = q->tracks.size();
      const std::string nm = q->tracks[0].name;
      A->onTrackPresets(0, {300, 120});
      r.settle(0.2);
      r.shot("track-presets-empty");
      check(r.findAny("No track presets yet") != nullptr, "The menu says when there are none");
      r.closeAll();
      const std::string own = r.host.settingsDir() + "/User Library/Tracks/My kick.421";
      fs::create_directories(fs::path(own).parent_path());
      check(trackpresets::saveTrack(*q, 0, own, err), "A track of the open song is saved " + err);
      A->selTrack = 0;
      A->onTrackPresets(0, {300, 120});
      r.settle(0.2);
      r.shot("track-presets");
      check(r.findAny("My kick") != nullptr, "It is in the menu");
      r.closeAll();
      trackpresets::add(*r.app, own);
      check(q->tracks.size() == n + 1 && q->tracks[1].name == nm, "Choosing it adds the track under the selected one");
      check(q->undo() && q->tracks.size() == n, "One Undo takes it away");
      A->edited(true);
      {  // channel presets: a channel's effects, sends, pan and the modulators of its effects, onto another channel
        song::Song a, b;
        a.openValue(V(R"({"bpm":120,"tracks":[
          {"id":"k","kind":"audio","name":"Vocal","vol":0.5,"pan":-0.3,"mute":true,"sends":{"r":0.4,"x":0.2},"sendPre":{"r":true},"clips":[],"inst":{"preset":"saw"},
           "fx":[{"id":"f1","type":"eq","on":true,"p":{"g":3}},{"id":"f2","type":"comp","on":true,"p":{}}],
           "mods":[{"id":"m1","type":"lfo","p":{},"routes":[{"pid":"f:k:f1:g","d":0.5},{"pid":"i:k:cut","d":1}]},{"id":"m2","type":"lfo","p":{},"routes":[{"pid":"i:k:cut","d":1}]}]},
          {"id":"r","kind":"return","name":"Echo","clips":[],"fx":[]},{"id":"x","kind":"return","name":"Not there","clips":[],"fx":[]}]})"), "a");
        b.openValue(V(R"({"bpm":90,"tracks":[
          {"id":"g1","kind":"audio","name":"Guitar","vol":0.9,"clips":[],"inst":{"preset":"pad"},"out":"zz2","fx":[{"id":"old","type":"gate","on":true,"p":{}}],
           "mods":[{"id":"n1","type":"lfo","p":{},"routes":[{"pid":"f:g1:old:thr","d":1}]},{"id":"n2","type":"lfo","p":{},"routes":[{"pid":"i:g1:cut","d":1}]}]},
          {"id":"g2","kind":"audio","name":"Bass","vol":0.7,"clips":[],"fx":[]},
          {"id":"zz","kind":"return","name":"Echo","clips":[],"fx":[]}]})"), "b");
        for (auto* s : {&a, &b}) { const std::string d = r.out + (s == &a ? "/chan-a" : "/chan-b"); fs::create_directories(d); s->writeAudio(d, err); }
        const std::string f = r.out + "/Vocal chain.421";
        err.clear();
        check(trackpresets::saveChannel(a, 0, f, err), "A channel is saved as a preset " + err);
        check(trackpresets::applyChannel(b, {0, 1}, f, dir, err) == 2, "and put on two channels " + err);
        const fm::Value T = b.value().get("tracks"), g = T.at(0), h = T.at(1);
        check(g.get("fx").size() == 2 && g.get("fx").at(0).get("p").get("g").num() == 3 && g.get("pan").num() == -0.3 && g.get("sends").get("zz").num() == 0.4 && g.get("sends").size() == 1,
              "its effects, pan and the send to the return of the same name are there");
        check(g.get("vol").num() == 0.9 && g.get("name").str() == "Guitar" && g.get("id").str() == "g1" && g.get("inst").get("preset").str() == "pad" && g.get("mute").isNull(), "volume, name, instrument and mute stay as they were");
        const std::string fx0(g.get("fx").at(0).get("id").str()), hx0(h.get("fx").at(0).get("id").str());
        check(fx0 != "f1" && fx0 != hx0, "every effect has an id of its own");
        const fm::Value M = g.get("mods");
        check(M.size() == 2 && M.at(0).get("id").str() == "n2" && M.at(1).get("routes").size() == 1 && M.at(1).get("routes").at(0).get("pid").str() == "f:g1:" + fx0 + ":g",
              "a modulator of an effect comes along and moves the effect on its new channel; the instrument's own stays");
        check(b.undo() && b.value().get("tracks").at(0).get("fx").at(0).get("id").str() == "old" && b.value().get("tracks").at(1).get("fx").size() == 0, "One Undo takes it off both");
        check(b.value().get("tracks").at(0).get("mods").size() == 2, "with the modulators it had");
      }
      {  // from the Mixer's menu: save, put on the selected channel, delete
        auto* mx = A->mixer();
        const std::string file = r.host.settingsDir() + "/User Library/Channels/My chain.421";
        fs::create_directories(fs::path(file).parent_path());
        q->addFx(0, "eq", {});
        A->edited(true);
        const size_t fx0 = q->tracks[0].fx.size(), fx1 = q->tracks[1].fx.size();
        check(trackpresets::saveChannel(*q, 0, file, err) && mx->presets.names() == std::vector<std::string>{"My chain"}, "The Mixer's menu lists the channel presets");
        A->selectTrack(1);
        mx->presets.apply("My chain");
        check(q->tracks[1].fx.size() == fx0 && A->selTrack == 1, "A click puts it on the selected channel");
        check(q->undo() && q->tracks[1].fx.size() == fx1, "and one Undo takes it off");
        A->onChannelPresets(1, {300, 120});
        r.settle(0.2);
        r.shot("channel-presets");
        check(r.findAny("My chain") != nullptr, "They are in the channel's own menu too");
        r.closeAll();
        mx->presets.remove("My chain");
        r.settle(0.2);
        if (View* d = r.findAny("Delete")) r.click(d);
        r.settle(0.2);
        check(mx->presets.names().empty(), "Deleted after a yes");
        r.closeAll();
        q->undo();
        A->edited(true);
      }
    }
    {  // Settings > Export: presets of your own
      auto& p = r.fr().prefs;
      p.set("export.preset", Json("cd"));
      check(p.text("export.bitDepth") == "16", "A preset sets the rows");
      p.set("export.bitDepth", Json("24"));
      check(p.text("export.preset") == "custom", "Changing a row by hand: your own choices");
      p.set("export.format", Json("flac"));
      p.set("export.tail", Json("4"));
      files::saveExportPreset(p, "For the band");
      check(p.text("export.preset") == "own:For the band", "Saved under a name, and picked");
      p.set("export.preset", Json("club"));
      check(p.text("export.format") == "wav", "Another preset");
      p.set("export.preset", Json("own:For the band"));
      check(p.text("export.format") == "flac" && p.text("export.tail") == "4" && p.text("export.preset") == "own:For the band", "Your own preset comes back");
      openSettings(r.win(), p, [](const std::string&) {}, "export");
      r.settle(0.1);
      r.shot("settings-Export-own");
      r.closeAll();
      r.fr().cmds.run("file.export");
      r.settle(0.1);
      r.shot("export-window");
      r.closeAll();
      check(files::deleteExportPreset(p) && !files::deleteExportPreset(p) && p.text("export.preset") == "custom", "Deleted again; the built-in ones stay");
      for (const char* id : {"export.format", "export.bitDepth", "export.tail"}) p.reset(id);
    }
    {  // a clip whose sound is gone, and the file that brings it back
      while (r.app->tabCount() > 3) r.app->closeTab(r.app->tabCount() - 1, Keep);
      auto lost = std::make_unique<song::Song>();
      std::string err;
      fm::Value v;
      const std::string js = R"({"bpm":120,"tracks":[{"id":"t1","kind":"audio","name":"Take","vol":0.8,"clips":[{"id":"c1","buf":"gone1","start":0,"len":4,"name":"Lost take"}]}]})";
      check(fm::json::read(js, v, err) && lost->openValue(v, "Lost") && r.app->openInNewTab(std::move(lost)), "A song whose sample is missing opens");
      song::Song* q = A->song();
      check(r.app->missingSounds().size() == 1, "Find missing samples sees it");
      r.fr().cmds.run("project.missingSamples");
      r.settle(0.1);
      check(r.findAny("Pick files…") != nullptr, "It asks for the file");
      r.shot("missing-samples");
      r.closeAll();
      const std::string wav = r.out + "/Lost take.wav";
      files::Pcm x;
      x.L = x.R = std::vector<float>(4800, 0.25f);
      check(files::writeAudio(wav, x, {}, err), "a sound file");
      r.app->foundSounds({wav});
      check(r.app->missingSounds().empty() && !q->wavPath("gone1").empty(), "The picked file fills it in");
    }
    while (r.app->tab() + 1 >= r.app->tabCount() && r.app->tabCount() > 3) r.app->closeTab(r.app->tab(), Keep);
    r.app->newSong("my:My template.421");
    s = A->song();
    s->setBpm(60);
    r.fr().cmds.run("file.start");
    r.settle(0.1);
    r.click(r.findAny("My template Your template"), 1);
    r.shot("template-menu");
    r.closeAll();
    r.fr().prefs.set("general.restoreSession", Json(false));
    r.app->closeAsked();
    r.fr().shutdown();
  }
}

// Settings > Layout by hand: the blocks of the small window move the real rows (the old app's Layout page)
void testLayout(const std::string& out, const std::string& song) {
  const std::string dir = out + "/state/layout";
  fs::remove_all(dir);
  {
    Rig r(dir, out);
    if (song.empty()) r.app->newSong(""); else r.app->openSong(song);
    r.settle();
    ui::ArrangeScreen* A = r.app->arrangement();
    auto top = [&](View* v) { return v->winRect().top(); };
    View *map = A->mapPanel(), *tr = A->transportRow(), *body = A->timeline(), *heads = A->headers();
    auto dock = [&]() -> View* { return r.app->devicesDock(); };
    if (dock()->hidden()) { r.app->showDevices(true); r.settle(); }
    check(top(body) < top(dock()) && top(dock()) < top(tr) && top(tr) < top(map), "Layout: tracks, devices, transport, Map from top to bottom");
    auto open = [&] { openSettings(r.win(), r.fr().prefs, nullptr, "layout"); r.settle(); return r.findAny("Miniature layout"); };
    auto drag = [&](SkPoint a, SkPoint b) {
      r.app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
      for (int i = 1; i <= 8; ++i) { r.app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / 8, a.y() + (b.y() - a.y()) * i / 8, 0, 0, 0}); r.frame(); }
      r.app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0});
      r.settle();
    };
    View* mini = open();
    check(mini != nullptr, "Layout: the small window is on the page");
    if (!mini) return;
    SkRect m = mini->winRect();
    drag({m.centerX(), m.bottom() - 20}, {m.centerX(), m.top() + 6});
    check(r.fr().prefs.text("layout.order") == "map,arr,fx,tr" && top(map) < top(body) && map->winRect().bottom() <= top(body), "Layout: the Map dragged above the tracks");
    m = mini->winRect();
    // the track headers' handle is the left part of the tracks block, wherever that block now sits
    for (float y = m.top() + 40; y < m.bottom() - 10 && !A->headersRight(); y += 14) drag({m.left() + 70, y}, {m.right() - 70, y});
    check(r.fr().prefs.text("layout.order") == "map,arr,fx,tr", "Layout: dragging sideways moves no block");
    check(A->headersRight() && heads->winRect().left() >= body->winRect().right(), "Layout: the track headers dragged to the right");
    r.shot("layout_settings");
    r.closeAll();
    r.shot("layout_map_top_headers_right");
    const SkRect mr = map->winRect();
    drag({mr.left() + mr.width() * 0.25f, mr.bottom() - 1.5f}, {mr.left() + mr.width() * 0.25f, mr.bottom() + 38.5f});   // beside the Map's tab, which only clicks
    check(std::fabs(map->winRect().height() - mr.height() - 40) < 1.5f && map->winRect().top() == mr.top(), "Layout: the Map above the tracks grows from its lower edge");
    // the Map dragged to an end of the tracks stands there as a column, and back
    if (View* small = open()) {
      m = small->winRect();
      drag({m.centerX(), m.top() + 45}, {m.right() - 30, m.centerY()});
      check(r.fr().prefs.text("layout.mapSide") == "right" && map->winRect().left() >= heads->winRect().right() - 1, "Layout: the Map dragged to the right end of the tracks");
      r.shot("layout_settings_map_right");
      r.closeAll();
      r.shot("layout_map_right");
      if ((small = open())) {
        drag({m.right() - 30, m.top() + 120}, {m.left() + 30, m.top() + 120});
        check(r.fr().prefs.text("layout.mapSide") == "left" && map->winRect().right() <= body->winRect().left() + 1, "Layout: and to the left end");
        drag({m.left() + 30, m.top() + 120}, {m.centerX(), m.bottom() - 12});
        check(r.fr().prefs.text("layout.mapSide") == "bottom" && r.fr().prefs.text("layout.order") == "arr,fx,tr,map" && top(map) > top(tr), "Layout: and under the bars again (" + r.fr().prefs.text("layout.order") + ")");
        r.closeAll();
      }
    }
    r.fr().prefs.set("layout.order", Json(std::string("tr,fx,arr,map")));
    r.settle();
    check(top(tr) < top(dock()) && top(dock()) < top(body) && top(body) < top(map), "Layout: transport and devices above the tracks");
    r.shot("layout_devices_top");
    A->toggleMap();
    r.settle();
    check(map->hidden() && !r.fr().prefs.flag("layout.map"), "Layout: hiding the Map is remembered");
    r.fr().prefs.save();
  }
  Rig r(dir, out);
  if (song.empty()) r.app->newSong(""); else r.app->openSong(song);
  r.settle();
  ui::ArrangeScreen* A = r.app->arrangement();
  check(A->mapPanel()->hidden() && A->headersRight() && A->transportRow()->winRect().top() < A->timeline()->winRect().top() &&
            std::fabs(A->mapPanel()->panelHeight - 150) < 1.5f, "Layout: the next start has the same layout");
  openSettings(r.win(), r.fr().prefs, nullptr, "layout");
  r.settle();
  View* b = r.findAny("Classic");
  if (b) { const SkRect w = b->winRect(); r.app->pointer({PointerEvent::Down, w.centerX(), w.centerY(), 0, 1, 0}); r.app->pointer({PointerEvent::Up, w.centerX(), w.centerY(), 0, 1, 0}); r.settle(); }
  check(b && !A->headersRight() && A->transportRow()->winRect().top() > A->timeline()->winRect().top(), "Layout: Classic brings the usual order back");
  r.closeAll();
}

// the Time Machine's versions travel in the song file (as the web app did it), the ones it made too
void testVersionsInFile(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "versions").string(), file = dir + "/Song.421";
  fs::remove_all(dir);
  std::string err;
  auto index = [&](const std::string& f) { std::string b, t; fm::zip::Reader z; return readFile(f, &b) && z.open(b, err) && z.get("history/index.json", 1u << 24, t, err) ? t : std::string(); };
  auto of = [](Rig& r, const std::string& f) { return r.fr().timeMachine.listOf(f); };
  auto named = [&](Rig& r, const std::string& f, const std::string& label) { for (auto& s : of(r, f)) if (s.label == label) return s; return Snapshot(); };
  auto bpmOf = [&](Rig& r, int id) { std::string d; fm::Value v; return r.fr().timeMachine.read(id, &d) && fm::json::read(std::string_view(d).substr(d.find('\n') + 1), v, err) ? v.get("bpm").num() : -1; };
  size_t kept = 0;
  std::string tracks;
  {
    Rig r(dir + "/one", out);
    r.app->newSong("beat");
    song::Song* S = r.app->arrangement()->song();
    tracks = fm::json::toText(S->value().get("tracks"));
    auto keep = [&](double bpm, const char* name) {
      S->setBpm(bpm);
      r.app->arrangement()->edited(true);
      r.fr().keepVersion();
      Snapshot s = r.fr().timeMachine.list().back();
      s.label = name;
      r.fr().timeMachine.change(s);
    };
    keep(101, "First idea");
    keep(102, "Second idea");
    {
      Snapshot s = r.fr().timeMachine.list().back();
      s.fav = true;
      s.stars = 3;
      r.fr().timeMachine.change(s);
    }
    S->setBpm(110);
    check(S->save(file, err), "Versions: a song with versions is saved " + err);
    kept = of(r, file).size();
    check(kept >= 3 && of(r, file).back().kind == "save" && of(r, file).back().head, "Versions: the save is one of them");
    const auto t = index(file);
    size_t n = 0;
    for (size_t p = 0; (p = t.find("\"nv-", p)) != std::string::npos; ++p) n += t.compare(p - 5, 5, "\"id\":") == 0;
    check(n == kept, "Versions: all of them are in the file, " + std::to_string(n) + " of " + std::to_string(kept));
    r.fr().shutdown();
  }
  {  // another computer: an empty settings folder
    Rig r(dir + "/two", out);
    check(r.app->openSong(file), "Versions: the song opens on another computer");
    song::Song* S = r.app->arrangement()->song();
    check(of(r, file).size() == kept, "Versions: they are all there, and opening adds none");
    const Snapshot a = named(r, file, "First idea"), b = named(r, file, "Second idea");
    check(a.kind == "manual" && b.fav && b.stars == 3 && !a.fav && b.parent == a.id && b.bpm == 102 && b.tracks > 0, "Versions: names, heart, stars and order came with them");
    check(of(r, file).back().head && of(r, file).back().kind == "save", "Versions: the song is at the save");
    check(bpmOf(r, a.id) == 101 && bpmOf(r, b.id) == 102, "Versions: each one can be read");
    r.fr().cmds.run("project.timeMachine");
    r.settle(1);
    r.shot("versions-in-file");
    KeyEvent e;
    e.key = Key::Left;
    r.win().key(e);
    r.settle(0.3);
    check(r.findAny("In the song file") != nullptr, "Versions: the window shows where it is kept");
    e.key = Key::Enter;
    r.win().key(e);
    r.settle(0.3);
    check(S->bpm == 102 && S->undo() && S->bpm == 110, "Versions: go back to one, and Undo returns");
    S->redo();
    check(fm::json::toText(S->value().get("tracks")) == tracks, "Versions: with its tracks as they were");
    r.closeAll();
    S->setBpm(120);
    r.app->arrangement()->edited(true);
    const std::string moved = dir + "/Moved.421";
    r.fr().timeMachine.remove(named(r, file, "First idea").id);
    check(S->save("", err) && S->save("", err), "Versions: saved again");
    fs::rename(file, moved);
    r.app->newSong("");
    check(r.app->openSong(moved), "Versions: the file under another name");
    check(named(r, moved, "Second idea").stars == 3 && !named(r, moved, "First idea").id, "Versions: they follow the file; a removed one is gone");
    check(bpmOf(r, named(r, moved, "Second idea").id) == 102, "Versions: and can be read");
    S = r.app->arrangement()->song();
    S->setUnsaved();
    S->save("", err);
    const auto size = fs::file_size(moved);
    const size_t n = of(r, moved).size();
    for (int i = 0; i < 4; ++i) { S->setUnsaved(); S->save("", err); }
    check(of(r, moved).size() == n && fs::file_size(moved) < size + 400, "Versions: saving again and again adds nothing");
    // switched off: the file loses them, this computer does not
    r.fr().prefs.set("project.undoInFile", Json(false));
    check(S->save("", err) && index(moved).empty() && bpmOf(r, named(r, moved, "Second idea").id) == 102, "Versions: switched off, they stay in the settings folder");
    r.fr().prefs.set("project.undoInFile", Json(true));
    check(S->save("", err) && index(moved).find("Second idea") != std::string::npos, "Versions: switched on again, they are back in the file");
    // a second song in a tab does not get them, and a copy opened as a song of its own has none of the others
    r.app->newSong("beat");
    r.app->arrangement()->song()->setBpm(90);
    r.fr().keepVersion();
    const std::string other = dir + "/Other.421";
    check(r.app->arrangement()->song()->save(other, err) && index(other).find("Second idea") == std::string::npos, "Versions: each song has its own");
    r.fr().shutdown();
    fs::rename(moved, file);
  }
  {  // a file as the web app left it: its own ids, undo steps and a branch among the versions, a daily one
    std::string b, t, e2;
    fm::zip::Reader z;
    readFile(file, &b);
    z.open(b, err);
    z.get("history/index.json", 1u << 24, t, err);
    auto all = [&](const std::string& a, const std::string& c) { for (size_t p = 0; (p = t.find(a, p)) != std::string::npos; p += c.size()) t.replace(p, a.size(), c); };
    all("\"nv-", "\"m");
    all("\"nu-", "\"u");
    fm::Value I;
    fm::json::read(t, I, err);
    std::vector<fm::Value> N;
    for (uint32_t i = 0; i < I.get("nodes").size(); ++i) N.push_back(I.get("nodes").at(i));
    const fm::Value base = N.back();
    for (int i = 0; i < 130; ++i) {  // more than "Versions kept of each song"
      fm::Value q = fm::objWith(fm::objWith(base, fm::key("id"), fm::Value::str("d" + std::to_string(i))), fm::key("k"), fm::Value::str(i ? "auto" : "daily"));
      if (!i) q = fm::objWith(q, fm::key("dy"), fm::Value::str("2026-11-30"));
      N.push_back(fm::objWith(q, fm::key("t"), fm::Value::num(1764500000000.0 + i * 60000)));
    }
    N.push_back(fm::objWith(fm::objWith(base, fm::key("id"), fm::Value::str("broken")), fm::key("r"), fm::Value()));
    const size_t good = N.size() - 1;
    I = fm::objWith(I, fm::key("nodes"), fm::makeArr(std::move(N)));
    fm::zip::Writer w(0);
    for (auto& e : z.entries()) if (e.name == "history/index.json") w.add(e.name, fm::json::toText(I), true); else w.addRaw(e, z.raw(e));
    w.finish();
    const std::string old = dir + "/Old app.421";
    writeFileAtomic(old, w.bytes());
    Rig r(dir + "/three", out);
    check(r.app->openSong(old), "Versions of the web app: its song opens");
    const auto L = of(r, old);
    check(L.size() >= good && L.size() <= good + 1, "Versions of the web app: all listed, none thinned out, " + std::to_string(L.size()) + " of " + std::to_string(good));
    check(named(r, old, "Second idea").kind == "manual" && bpmOf(r, named(r, old, "Second idea").id) == 102, "Versions of the web app: a named one opens");
    r.fr().cmds.run("project.timeMachine");
    r.settle(1);
    r.shot("versions-web-app");
    r.closeAll();
    song::Song* S = r.app->arrangement()->song();
    S->setBpm(99);
    check(S->save("", err), "Versions of the web app: saved with this app " + err);
    song::Song back;
    check(back.open(old, err) && back.fileVersions().size() >= good && index(old).find("\"dy\":\"2026-11-30\"") != std::string::npos, "Versions of the web app: still in the file, the daily one as it was");
    r.fr().prefs.set("project.timeMachine", Json(false));
    S->setBpm(98);
    S->save("", err); back.open(old, err); 
    check(back.fileVersions().size() >= good, "Versions: with the Time Machine off the file keeps what it has");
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
  check(r.app->arrangement()->snap == "auto" && r.app->arrangement()->follow, "Arrange: reset puts them back");

  // keyboard shortcuts from the Registry
  auto rows = keyRows(r.fr().cmds);
  int withKey = 0;
  for (auto& c : r.fr().cmds.all()) if (c.key != Key::Unknown && !c.title.empty()) ++withKey;
  check((int)rows.size() == withKey && withKey >= 8, "Keys: one row per command with a key (" + std::to_string(withKey) + ")");
  bool conflict = false;
  for (auto& k : rows) conflict |= k.conflict;
  check(!conflict, "Keys: no conflicts");
  auto th = keyRows(r.fr().cmds, "crossfade");
  check(std::any_of(th.begin(), th.end(), [](auto& k) { return k.id == "clip.fade" && !k.keys.empty(); }), "Keys: search 'crossfade' finds Create fade or crossfade");
  check(r.fr().cmds.find("help.shortcuts") && r.fr().cmds.find("view.cpu") && r.fr().cmds.find("help.whatsNew"), "Commands: the three windows are in the Registry");
  check(!r.fr().cmds.search("what is new").empty() && r.fr().cmds.search("what is new")[0].cmd->id == "help.whatsNew", "Palette: finds What is new");

  // Interface size: 50 to 200 %, only when the mouse lets go; Settings fits at every size
  {
    auto& P = r.fr().prefs;
    openSettings(r.win(), P, nullptr, "general");  // the first row of the first tab (Ilja, 24 Dec 2026)
    r.settle(0.3);
    View* sv = r.win().layers().back();
    View* row = r.find(sv, "Interface size");
    ui::Slider* sl = row ? static_cast<ui::Slider*>(r.find(row, "Slider")) : nullptr;
    check(sl != nullptr, "Interface size: has a slider");
    if (sl) {
      SkRect b = sl->winRect();
      auto ev = [&](PointerEvent::Kind k, float x) { r.app->pointer({k, x, b.centerY(), 0, 1, 0}); r.settle(0.05); };
      ev(PointerEvent::Move, b.centerX()); ev(PointerEvent::Down, b.centerX()); ev(PointerEvent::Move, b.right() - 3);
      check(r.win().zoom() == 1 && P.number("look.zoom") == 1 && sl->winRect() == b && sl->read() == "2.00 ×", "Interface size: dragging shows the number and moves nothing");
      ev(PointerEvent::Up, b.right() - 3);
      check(r.win().zoom() == 2 && P.number("look.zoom") == 2, "Interface size: 200 % when the mouse lets go");
    }
    for (double z : {0.5, 1.0, 1.5, 2.0}) {
      P.set("look.zoom", Json(z));
      r.settle(0.3);
      SkRect w = sv->winRect();
      View* done = r.findAny("Close");  // the X of its pill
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

  // Shortcuts > Mouse tools: which button is this, at every size (the page's own checks are in mouse_test)
  for (double z : {0.5, 1.0, 2.0}) {
    r.fr().prefs.set("look.zoom", Json(z));
    openMouseSettings(r.win(), r.fr().prefs);
    r.settle(0.3);
    const std::string at = "Mouse tools at " + std::to_string((int)std::lround(z * 100)) + " %: ";
    View* m = r.findAny("Mouse: With two side buttons");  // what stands there while the computer names no mouse
    const SkRect sq = mouseSquare(m);
    check(m && !sq.isEmpty() && r.findAny("Last presses show here.") != nullptr, at + "the mouse, the square and the empty line of presses");
    if (m) {
      const float k = m->winScale(), px = (m->winRect().left() + sq.centerX() * k) * r.win().zoom(), py = (m->winRect().top() + sq.centerY() * k) * r.win().zoom();
      const int open = r.layers();
      auto hit = [&](int b) { for (auto e : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) r.app->pointer({e, px, py, e == PointerEvent::Move ? 0 : b, 1, 0}); r.settle(0.1); };
      hit(2);
      check(mousePill(m).rfind("Wheel, pressed", 0) == 0 && r.layers() == open && r.findAny("Last presses: Wheel, pressed") != nullptr, at + "the first press of the wheel shows it: " + mousePill(m));
      hit(2);
      check(r.layers() == open + 1, at + "the second opens its tools");
    }
    r.closeAll();
  }
  r.fr().prefs.reset("look.zoom");
  r.settle(0.3);

  r.fr().cmds.run("help.shortcuts");
  check(r.layers() == 1 && r.findAny("List of shortcuts") != nullptr && r.findAny("Shortcuts page") != nullptr, "Keys: Settings opens on Shortcuts");
  check(r.findAny(r.fr().cmds.find("clip.fade")->title + ": " + r.fr().cmds.keysText("clip.fade")) != nullptr, "Keys: lists Create fade or crossfade");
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
    cpu->read = nullptr;  // both point at this block
    cpu->playing = nullptr;
  }

  r.fr().cmds.run("help.whatsNew");
  check(r.layers() == 1 && r.findAny("What is new") != nullptr, "What is new: opens");
  double msNew = r.shot("whats-new");
  r.closeAll();

  // Settings pages with the new rows
  {  // the Mixer page: the channel, the pictures above the fader and the fader designs are pictures to click, every
     // plain switch and choice is one line; every setting of the page can be reached there
    Prefs& P = r.fr().prefs;
    openSettings(r.win(), P, nullptr, "mixer");
    r.settle(0.3);
    r.shot("settings-mixer-top");
    auto bring = [&](View* v) {  // into view
      for (View* q = v; q; q = q->parent()) if (q->scrolls == 2 || q->scrolls == 3) { static_cast<ui::ScrollView*>(q)->scrollTo(std::max(0.f, static_cast<ui::ScrollView*>(q)->offset() + v->winRect().top() - q->winRect().top() - 60)); break; }
      r.settle(0.05);
    };
    auto tap = [&](const char* t) {
      View* v = r.findAny(t);
      if (!v) { check(false, std::string("Mixer page: ") + t + " is there"); return; }
      bring(v);
      r.click(v);
    };
    tap("Level speed: Slow");
    check(P.text("mixer.meterBallistics") == "slow" && ui::MeterView::fall == 0.7f, "Mixer page: the speed of the levels is the first line on it");
    for (auto [t, id, v] : {std::tuple{"Hold peaks", "mixer.peakHold", "false"}, {"Level meters view", "mixer.levelWells", "true"}, {"Keep the Master in view", "mixer.pinMaster", "false"},
                            {"Flash a channel red when it clips", "mixer.clipFlash", "false"}, {"Group colour band", "mixer.groupBand", "true"}, {"EQ curve", "mixer.picture", "\"8\""}, {"Neon", "mixer.fader", "\"10\""},
                            {"New sends are: Pre-fader", "mixer.sendMode", "\"pre\""}, {"Show sends when the Mixer opens", "mixer.sendsOnOpen", "true"}, {"Compact", "mixer.compact", "true"}}) {
      tap(t);
      check(P.get(id).dump() == v, std::string("Mixer page: ") + t);
    }
    {  // a longer choice is a drop-down in its line
      View* row = r.findAny("Pan control");
      View* drop = row ? r.find(row, "Line inside  ▾") : nullptr;
      check(drop != nullptr, "Mixer page: Pan control is a drop-down that says what is chosen");
      if (drop) {
        bring(drop);
        r.click(drop);
        r.settle(0.3);
        if (View* it = r.findAny("Half dial")) r.click(it);
        r.settle(0.3);
        check(P.text("mixer.panControl") == "half", "Mixer page: Half dial");
      }
    }
    // the pictures in two rows; the stereo picture is a drop-down in its line, each kind with its small picture
    for (const char* t : {"Tone", "Clash", "Punch", "Ride", "Wave", "Spectrum", "Spectrogram", "EQ curve", "Stereoscope"})
      check(r.findAny(t) != nullptr, std::string("Mixer page: has the picture ") + t);
    if (View* it = r.findAny("Ride")) { r.click(it); r.settle(0.2); }
    check(P.text("mixer.picture") == "12", "Mixer page: a click on Ride chooses it (" + P.text("mixer.picture") + ")");
    if (auto* m = static_cast<ui::ChannelMap*>(r.findAny("Parts of a channel"))) {  // the small channel's Picture: off is None, on brings Ride back
      bring(m);
      int k = -1;
      for (int i = 0; i < (int)m->parts().size(); ++i) if (m->parts()[(size_t)i].id == "pic.on") k = i;
      auto press = [&] {
        const SkRect w = m->winRect(), q = m->partRect(k);
        for (auto e : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) r.app->pointer({e, w.left() + q.centerX(), w.top() + q.centerY(), 0, 1, 0});
        r.settle(0.1);
      };
      press();
      const std::string off = P.text("mixer.picture");
      press();
      check(k >= 0 && off == "0" && P.text("mixer.picture") == "12", "Mixer page: the picture is switched in the channel, and comes back as it was");
    }
    tap("Names: At the bottom");
    check(P.text("mixer.names") == "bottom", "Mixer page: the names at the bottom");
    {
      View* row = r.findAny("Effect tiles");
      View* drop = row ? r.find(row, "Tiles  ▾") : nullptr;
      check(drop != nullptr, "Mixer page: Effect tiles is a drop-down");
      if (drop) {
        r.click(drop);
        r.settle(0.3);
        r.shot("settings-mixer-tiles");
        if (View* it = r.findAny("Edge")) r.click(it);
        r.settle(0.3);
        check(P.text("mixer.tileLook") == "edge", "Mixer page: a look of the effect tiles");
      }
    }
    {
      View* row = r.findAny("Stereo picture");
      View* drop = row ? r.find(row, "Cross  ▾") : nullptr;
      check(P.text("mixer.stereoPicture") == "cross" && drop != nullptr, "Mixer page: Stereo picture is a drop-down that says Cross");
      if (drop) {
        r.click(drop);
        r.settle(0.3);
        r.shot("settings-mixer-stereo");
        for (const char* t : {"Dots", "Outline", "Rays", "Bar", "Curve", "Over time", "By pitch"}) check(r.findAny(t) != nullptr, std::string("Mixer page: the stereo picture ") + t);
        if (View* it = r.findAny("By pitch")) r.click(it);
        r.settle(0.3);
        check(P.text("mixer.stereoPicture") == "pitch", "Mixer page: By pitch (" + P.text("mixer.stereoPicture") + ")");
      }
    }
    r.shot("settings-mixer-end");
    for (const char* t : {"Strip width", "Master strip width", "Fader height"}) check(r.findAny(t) != nullptr, std::string("Mixer page: has ") + t);
    std::vector<std::string> ids;
    for (const char* t : {"Parts of a channel", "Parts of the Master"})
      if (auto* m = static_cast<ui::ChannelMap*>(r.findAny(t))) for (auto& q : m->parts()) if (q.id != "pic.on") ids.push_back(q.id);  // (pic.on = mixer.picture, which has its tiles)
    for (const char* q : {"mixer.meterBallistics", "mixer.peakHold", "mixer.levelWells", "mixer.pinMaster", "mixer.clipFlash", "mixer.groupBand", "mixer.names", "mixer.tileLook", "mixer.picture", "mixer.stereoPicture", "mixer.fader", "mixer.panControl", "mixer.panGhost", "mixer.levelShows", "mixer.scaleNumbers", "mixer.sendMode",
                          "mixer.sendsOnOpen", "mixer.stripPx", "mixer.compact", "mixer.masterPx", "mixer.faderPx"}) ids.push_back(q);
    for (auto& t : settingsSchema())
      if (t.id == "mixer") for (auto& q : t.rows) if (q.kind != SettingRow::Header) check(std::count(ids.begin(), ids.end(), q.id) == 1, "Mixer page: shows " + q.id);
    for (auto& q : ids) P.reset(q);
    r.closeAll();
  }
  r.fr().cmds.run("app.settings");
  r.settle(0.3);
  for (const char* t : {"Mixer", "Export", "Performance", "Record and MIDI", "Chord sets", "Arrange"}) {
    if (View* v = r.findAny(t)) {
      SkRect b = v->winRect();
      r.app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
      r.app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), 0, 1, 0});
      r.app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), 0, 1, 0});
      r.settle(0.2);  // task VMN: the page's short fade is over
    }
    if (std::string(t) == "Chord sets") {  // task VMN: the sets are on the page, a click loads one, the star keeps it
      View* tile = r.findAny("Chord set Pop four");
      check(tile != nullptr, "Settings > Chord sets: the sets are listed");
      check(r.findAny("Hold Note on the Push shows") != nullptr, "Settings > Chord sets: its rows are there");
      if (tile) {
        const SkRect b = tile->winRect();
        r.app->pointer({PointerEvent::Move, b.right() - 12, b.centerY()});
        r.app->pointer({PointerEvent::Down, b.right() - 12, b.centerY(), 0, 1, 0});
        r.app->pointer({PointerEvent::Up, b.right() - 12, b.centerY(), 0, 1, 0});
        r.settle(0.1);
        check(r.fr().prefs.get("cmb.pins").dump().find("Pop four") != std::string::npos, "Settings > Chord sets: the star keeps a set in Favourites");
        check(r.findAny("Chord set Pop four") != nullptr, "Settings > Chord sets: the page is rebuilt after a click");
      }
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

  // controls hidden or renamed with a right-click are customisations too
  P.set("ui.hide.transport.home", Json("1"));
  P.set("ui.name.transport.capture", Json("Catch"));
  C.run("settings.backupNow");
  auto ch = describeChanges(P);
  auto has = [&](const std::string& t) { return std::any_of(ch.begin(), ch.end(), [&](const std::string& l) { return l.find(t) != std::string::npos; }); };
  check(has("Hidden control: transport.home") && has("Renamed control: transport.capture"), "What is changed names hidden and renamed controls");
  B.resetAll(false);
  check(P.text("ui.hide.transport.home").empty() && B.differences(B.list()[0]).size() >= 2, "A reset shows them again, and the backup knows them");
  B.restore(B.list()[0]);
  C.run("view.workshop");
  r.settle(0.4);
  check(r.findAny("ui.hide.transport.home") != nullptr, "The list of every setting names them too");
  r.closeAll();
  check(P.text("ui.hide.transport.home") == "1" && P.text("ui.name.transport.capture") == "Catch", "A restore brings them back");
  P.reset("ui.hide.transport.home");
  P.reset("ui.name.transport.capture");
  P.reset("general.tooltips");
  P.set("general.tooltips", Json(false));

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
// A view that lands at the address of a freed one: the pointer is on it, so it has to hear of that. A list that is filled anew
// under the pointer (Settings, a device panel) gets such views whenever the allocator hands the same block out again; here it always does.
struct ReusedSpot : View {
  alignas(16) static inline unsigned char block[4096];
  static inline int within = 0;
  static void* operator new(size_t) { return block; }
  static void operator delete(void*) {}
  void hoverWithin(bool in) override { within += in ? 1 : -1; }
};
void testHoverOfReusedView(const std::string& out) {
  static_assert(sizeof(ReusedSpot) <= sizeof(ReusedSpot::block));
  Rig r(out + "/prefs-hover", out);
  r.settle(0.3);
  for (int round = 0; round < 3; ++round) {
    ReusedSpot::within = 0;
    auto spot = std::make_unique<ReusedSpot>();
    spot->width(80).height(40);
    View* v = r.win().openLayer(std::move(spot), {300, 300}, false, false);
    r.settle(0.1);
    r.app->pointer({PointerEvent::Move, v->winRect().centerX(), v->winRect().centerY()});
    check(ReusedSpot::within == 1, "A view at a freed view's address hears that the pointer is on it (" + std::to_string(round + 1) + " of 3)");
    r.win().closeLayer(v);
    r.settle(0.1);
  }
}

}  // namespace

// The page last looked at belongs to one set of settings. Within a run Settings opens there again; a new set of settings
// opens on its first page, whatever page an earlier set was left on (it was once kept under the settings' address, which
// the next set of settings can get: the Windows checks then opened Settings on another page)
void testLastPage(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "lastpage").string();
  const std::string general = "Show tooltips with short explanations when hovering";  // a row of the first page
  bool fresh = true, back = true;
  for (int round = 0; round < 3; ++round) {
    fs::remove_all(dir);
    Rig r(dir, out);
    r.fr().prefs.set("general.splash", Json(false));
    r.fr().cmds.run("app.settings");
    r.settle(0.3);
    fresh &= r.findAny(general) != nullptr;
    r.closeAll();
    openSettings(r.win(), r.fr().prefs, nullptr, "audio");
    r.settle(0.3);
    r.closeAll();
    r.fr().cmds.run("app.settings");
    r.settle(0.3);
    back &= r.findAny("Done") && !r.findAny(general);
    r.closeAll();
    r.fr().shutdown();
  }
  check(fresh, "New settings open on the first page, whatever page earlier settings were left on");
  check(back, "Settings opens again on the page last looked at");
}

// "As fast as the screen" says how fast that is (Ilja, 25 Dec 2026: "In my case, it's 240 frames a second"), in the closed
// button, in the open list and in the CPU menu, and follows the window to another screen
void testScreenRate(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "screenrate").string();
  fs::remove_all(dir);
  Rig r(dir, out);
  r.host.hz = 240;
  r.app->newSong("");
  openSettings(r.win(), r.fr().prefs, nullptr, "performance");
  r.settle(0.3);
  auto closed = [&](const char* row, const std::string& text) { View* v = r.findAny(row); return v && r.find(v, text + "  ▾"); };
  check(closed("Frame limit", "As fast as the screen (240 a second)") && closed("Mixer levels and pictures", "As fast as the screen (240 a second)"),
        "Frame limit and Mixer levels: the closed button says the screen's rate");
  if (View* row = r.findAny("Frame limit")) if (View* drop = r.find(row, "As fast as the screen (240 a second)  ▾")) r.click(drop);
  r.settle(0.3);
  r.shot("settings-screen-rate");
  check(r.findAny("As fast as the screen (240 a second)") && r.findAny("120 a second"), "Frame limit: the open list says it too");
  r.closeAll();
  openSettings(r.win(), r.fr().prefs, nullptr, "performance");
  r.settle(0.3);
  r.host.hz = 59.94;  // the window went to another screen
  r.settle(1.2);
  check(closed("Frame limit", "As fast as the screen (60 a second)"), "Frame limit: another screen, another rate, while the page is open");
  r.host.hz = 0;
  r.settle(1.2);
  check(closed("Frame limit", "As fast as the screen"), "Frame limit: no number where the rate is not known");
  r.closeAll();
  r.host.hz = 144;
  const ui::MenuItem m = r.app->arrangement()->prefItem("performance.frameLimit", "Frame limit");
  check(m.value == "As fast as the screen (144 a second)" && !m.kids.empty() && m.kids[0].label == m.value, "The CPU menu says it too");
  r.fr().shutdown();
}

// Every Settings page in pictures. Each row of each tab has its place on one of the tab's pages (a row says its whole
// label, a choice that stands side by side "label: option"), nothing overlaps the page's width, and the pages are pictured
// at 2x: page-<tab>-<n>.png, the pages inside a tab one after the other
std::string gPagesTheme;  // --theme ID: the pages are pictured in this theme
void testPages(const std::string& out) {
  const std::string dir = (fs::path(out) / "state" / "pages").string();
  fs::remove_all(dir);
  Rig r(dir, out);
  r.W = 1100; r.H = 920;
  const float k = 2;
  r.host.hz = 240;  // the widest text of the Frame limit
  r.fr().prefs.set("general.splash", Json(false));
  if (!gPagesTheme.empty()) r.fr().prefs.set("look.theme", Json(gPagesTheme));
  r.app->newSong("");
  r.settle(0.3);
  auto big = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)(r.W * k), (int)(r.H * k), SkColorSpace::MakeSRGB()));
  int missing = 0, wide = 0, tiles = 0, moving = 0, cut = 0, apart = 0, beside = 0, twoLines = 0, crooked = 0;
  double slowest = 0;
  std::set<std::string> rowNames;
  for (auto& t : settingsSchema()) for (auto& row : t.rows) if (row.kind != SettingRow::Header) rowNames.insert(row.label);
  for (auto& t : settingsSchema()) {
    View* set = openSettings(r.win(), r.fr().prefs, nullptr, t.id);
    r.settle(0.4);
    {  // an open page costs nothing while nothing moves: no frame is asked for, also with the pointer on it
      r.settle(1.0);
      r.app->pointer({PointerEvent::Move, r.W * 0.6f, r.H * 0.4f});
      r.settle(1.0);
      bool live = false;  // rows that say what is going on now are read twice a second (liveRows): that is their wake, not a moving picture
      for (auto& row : t.rows) live |= settingLive().count(row.id) > 0;
      if (!live && (r.app->needsFrame(r.now) || r.app->needsFrame(r.now + 5))) { ++moving; std::printf("     never comes to rest: %s\n", t.id.c_str()); }
      r.win().root()->invalidate();
      const auto t0 = std::chrono::steady_clock::now();
      r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now);
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      slowest = std::max(slowest, ms);
      std::printf("     %s: %.1f ms for the whole window drawn anew (on the processor alone)\n", t.id.c_str(), ms);
    }
    std::vector<std::string> said;
    const auto subs = settingSubPages(t.id);
    int shot = 0;
    for (size_t sub = 0; sub < std::max<size_t>(1, subs.size()); ++sub) {
      if (!subs.empty()) {  // the pages inside the tab: a click on the page's name in the head
        View* tabIn = r.findAny("Page: " + subs[sub]);
        if (!tabIn) { ++missing; std::printf("     no page %s in %s\n", subs[sub].c_str(), t.id.c_str()); continue; }
        r.click(tabIn);
        r.settle(0.4);
        r.app->pointer({PointerEvent::Move, r.W * 0.6f, r.H * 0.4f});
        r.settle(0.6);
      }
      View* page = nullptr;
      std::function<void(View*)> walk = [&](View* v) {
        if (v->hidden()) return;
        const std::string d = v->describe();
        if (!d.empty()) said.push_back(d);
        if (d == "Settings page in pictures") page = v;
        // the control stands right behind the column of names (Ilja, 24 Dec 2026: at the far edge it was "way too far from
        // the text"): never more than the gap of a row away from it, and the column is never wider than kNameMost
        if (!v->children().empty() && rowNames.count(d))
          if (NameLabel* n = nameOfRow(v); n && n->parent() && n->parent()->parent()) {
            const auto& kids = n->parent()->parent()->children();
            for (size_t i = 0; i + 1 < kids.size(); ++i) {
              if (kids[i].get() != n->parent()) continue;
              const float gap = kids[i + 1]->winRect().left() - n->winRect().right();
              ++beside;
              // name and control of a row stand at one height (Ilja, 25 Dec 2026: "it's hard to see at which height everything is")
              if (const float off = std::fabs(kids[i + 1]->winRect().centerY() - n->winRect().centerY()); off > 1.01f) { ++crooked; std::printf("     name and control not at one height on %s: %s (%.1f points)\n", t.id.c_str(), d.c_str(), off); }
              if (n->winRect().height() > 24) { ++twoLines; std::printf("     a name on two lines on %s: %s (give it a short name: briefs() in settings_pics.cpp)\n", t.id.c_str(), d.c_str()); }
              if (gap > 12.5f || gap < -0.5f || n->winRect().width() > kNameMost + 1) { ++apart; std::printf("     control not right behind its name on %s: %s (%.1f points away, name %.1f wide)\n", t.id.c_str(), d.c_str(), gap, n->winRect().width()); }
            }
          }
        for (auto& c : v->children()) walk(c.get());
      };
      walk(set);
      if (page) {
        const SkRect pr = page->winRect();
        std::function<void(View*)> fit = [&](View* v) {
          if (v->hidden()) return;
          const SkRect w = v->winRect();
          // a point of play: in two columns of uneven width a text's box is rounded up to whole points
          if (w.right() > pr.right() + 1.01f || w.left() < pr.left() - 1.01f) { ++wide; std::printf("     wider than its page: %s (%.1f to %.1f, the page %.1f to %.1f)\n", v->describe().c_str(), w.left(), w.right(), pr.left(), pr.right()); }
          if (const ui::Label* l = v->asLabel(); l && l->cut()) { ++cut; std::printf("     cut short on %s: %s\n", t.id.c_str(), l->text().c_str()); }
          tiles += v->canFocus();
          for (auto& c : v->children()) fit(c.get());
        };
        fit(page);
      }
      std::vector<uint32_t> last;
      for (int n = 0; n < 9; ++n) {
        r.settle(0.3);
        r.app->draw(big->getCanvas(), (int)(r.W * k), (int)(r.H * k), k, r.now, true);
        SkPixmap pm;
        big->peekPixels(&pm);
        std::vector<uint32_t> now((const uint32_t*)pm.addr(), (const uint32_t*)pm.addr() + pm.width() * pm.height());
        if (now == last) break;
        SkFILEWStream f((out + "/page-" + t.id + "-" + std::to_string(++shot) + ".png").c_str());
        SkPngEncoder::Encode(&f, pm, {});
        last = std::move(now);
        ScrollEvent e; e.x = r.W * 0.6f; e.y = r.H * 0.5f; e.dy = -640; e.precise = true;
        r.app->scroll(e);
      }
    }
    if (t.id != "mixer" && t.id != "plugins")
      for (auto& row : t.rows) {
        if (row.kind == SettingRow::Header || row.id == "layout.order" || row.id == "layout.headersRight") continue;
        bool has = false;
        for (auto& d : said) has |= d == row.label || d.rfind(row.label + ": ", 0) == 0 || (row.id == "look.theme" && d.rfind("Theme: ", 0) == 0);
        if (!has) { ++missing; std::printf("     no place on its page: %s\n", row.id.c_str()); }
      }
    r.closeAll();
  }
  // a small window (the laptop of a guest musician): the two columns go under each other, nothing sticks out or is cut;
  // and one light theme, for the eye
  {
    const int W0 = r.W, H0 = r.H;
    r.W = 700; r.H = 640;
    int wideS = 0, cutS = 0;
    for (auto& t : settingsSchema()) {
      if (t.id == "plugins") continue;
      View* set = openSettings(r.win(), r.fr().prefs, nullptr, t.id);
      r.settle(0.4);
      const auto subs = settingSubPages(t.id);
      for (size_t sub = 0; sub < std::max<size_t>(1, subs.size()); ++sub) {
        if (!subs.empty()) {
          if (View* in = r.findAny("Page: " + subs[sub])) r.click(in);
          r.settle(0.4);
        }
        View* page = nullptr;
        std::function<void(View*)> walk = [&](View* v) {
          if (v->hidden()) return;
          const std::string d = v->describe();
          if (d == "Settings page in pictures" || d == "Mixer page") page = v;
          for (auto& c : v->children()) walk(c.get());
        };
        walk(set);
        if (!page) continue;
        const SkRect pr = page->winRect();
        std::function<void(View*)> fit = [&](View* v) {
          if (v->hidden()) return;
          const SkRect w = v->winRect();
          if (w.right() > pr.right() + 1.01f || w.left() < pr.left() - 1.01f) { ++wideS; std::printf("     small window, wider than its page (%s): %s\n", t.id.c_str(), v->describe().c_str()); }
          if (const ui::Label* l = v->asLabel(); l && l->cut()) { ++cutS; std::printf("     small window, cut short on %s: %s\n", t.id.c_str(), l->text().c_str()); }
          for (auto& c : v->children()) fit(c.get());
        };
        fit(page);
        if (sub == 0 && (t.id == "general" || t.id == "look" || t.id == "mixer")) r.shot("page-small-" + t.id);
      }
      r.closeAll();
    }
    check(wideS == 0 && cutS == 0, "Pages in pictures: in a small window nothing sticks out or is cut short");
    r.W = W0; r.H = H0;
    const std::string was = r.fr().prefs.text("look.theme");
    for (const char* id : {"light"})
      if (ui::Theme::load(id).light) { r.fr().prefs.set("look.theme", Json(std::string(id))); break; }
    for (const char* tab : {"general", "look", "audio", "mixer"}) {
      openSettings(r.win(), r.fr().prefs, nullptr, tab);
      r.settle(0.4);
      if (const auto subs = settingSubPages(tab); !subs.empty()) { if (View* in = r.findAny("Page: " + subs[0])) r.click(in); r.settle(0.4); }
      r.settle(0.4);
      r.app->draw(big->getCanvas(), (int)(r.W * k), (int)(r.H * k), k, r.now, true);
      SkPixmap pm;
      big->peekPixels(&pm);
      SkFILEWStream f((out + "/page-light-" + tab + ".png").c_str());
      SkPngEncoder::Encode(&f, pm, {});
      r.closeAll();
    }
    r.fr().prefs.set("look.theme", Json(was));
    r.settle(0.3);
  }
  check(missing == 0, "Pages in pictures: every row of every tab has its place on its page");
  check(wide == 0 && tiles > 150, "Pages in pictures: nothing is wider than its page (" + std::to_string(tiles) + " controls)");
  check(cut == 0, "Pages in pictures: no name or value is cut short");
  check(moving == 0, "Pages in pictures: every page comes to rest, no frame is asked for while nothing moves");
  check(apart == 0 && beside > 150, "Pages in pictures: every control stands right behind the column of names (" + std::to_string(beside) + " rows)");
  check(crooked == 0, "Pages in pictures: the name and the control of every row stand at one height");
  check(twoLines == 0, "Pages in pictures: every name of a row stands on one line at the full window");
  {  // the size of everything is the first row of the first tab, above all others (Ilja, 24 Dec 2026)
    const auto& first = settingsSchema().front();
    View* set = openSettings(r.win(), r.fr().prefs, nullptr, first.id);
    r.settle(0.4);
    View* size = r.find(set, "Interface size");
    int above = 0;
    for (auto& row : first.rows)
      if (row.kind != SettingRow::Header && row.id != "look.zoom")
        if (View* v = r.find(set, row.label); v && size && v->winRect().top() < size->winRect().bottom() - 1) { ++above; std::printf("     above Interface size: %s\n", row.label.c_str()); }
    check(first.id == "general" && size && above == 0, "Interface size is the first row of the first tab");
    r.closeAll();
  }
  {  // a search shows what it found as on its page: under the name of the page, with the control right behind the name
    View* set = openSettings(r.win(), r.fr().prefs, nullptr, "", "grid");
    r.settle(0.4);
    View* head = r.find(set, "Section Look › Clips and grid");
    View* row = r.find(set, "Grid lines brightness");
    NameLabel* n = row ? nameOfRow(row) : nullptr;
    check(head && row && n && r.find(row, "Slider") && r.find(row, "Slider")->winRect().left() - n->winRect().right() < 12.5f, "Search: what is found stands under the name of its page, the control right behind the name");
    r.shot("search-grid");
    r.closeAll();
  }
  // a switch is one line with its picture in the strip at its left: a click anywhere on the line turns it, a right-click
  // offers the way back, and so does the ↺ that a changed row draws between its picture and its name
  openSettings(r.win(), r.fr().prefs, nullptr, "general");
  r.settle(0.4);
  View* tile = r.findAny("Always start in full screen");
  check(tile && tile->winRect().height() <= 30 && tile->winRect().width() > 200, "Pages in pictures: a switch is one line");
  if (tile) {
    const SkRect w = tile->winRect();
    r.app->pointer({PointerEvent::Move, w.centerX(), w.centerY()});
    r.settle(0.2);
    View* about = nullptr;
    std::function<void(View*)> find = [&](View* v) {
      if (v->describe().rfind("About: Always start in full screen", 0) == 0) about = v;
      for (auto& c : v->children()) find(c.get());
    };
    for (View* l : r.win().layers()) find(l);
    check(about != nullptr, "The foot of the window tells about the row under the pointer");
    r.click(tile);
    r.settle(0.1);
    check(r.fr().prefs.flag("general.fullScreen"), "A click on the line turns the switch");
    r.click(tile, 1);
    r.settle(0.3);
    View* back = r.findAny("Put back to the default");
    check(back != nullptr, "A right-click offers the default");
    if (back) r.click(back);
    r.settle(0.3);
    check(!r.fr().prefs.flag("general.fullScreen"), "And it is back");
    r.click(tile);
    r.settle(0.1);
    const SkRect w2 = tile->winRect();
    const float bx = w2.left() + 49, by = w2.centerY();
    r.app->pointer({PointerEvent::Move, bx, by});
    r.app->pointer({PointerEvent::Down, bx, by, 0, 1, 0});
    r.app->pointer({PointerEvent::Up, bx, by, 0, 1, 0});
    r.settle(0.2);
    check(!r.fr().prefs.flag("general.fullScreen"), "A click on the row's ↺ puts the default back");
  }
  // the theme is one drop-down: the app wears a theme while the pointer is on its row, a click keeps it
  {
    openSettings(r.win(), r.fr().prefs, nullptr, "look");
    r.settle(0.4);
    // the Theme page: buttons for the saved themes, five sliders, the code
    if (View* in = r.findAny("Page: " + settingSubPages("look")[0])) { r.click(in); r.settle(0.4); }  // Settings opens on the page last looked at
    {
      Prefs& P = r.fr().prefs;
      P.reset("look.theme");
      r.settle(0.3);
      r.shot("page-theme");
      r.click(r.findAny("Theme Light"));
      r.settle(0.3);
      check(P.text("look.theme") == "light" && r.win().theme().light, "Theme page: a click on Light wears it");
      r.shot("page-theme-light");
      check(!r.findAny("Theme Chalkboard"), "Theme page: the old themes are folded away");
      r.click(r.findAny("More themes…"));
      r.settle(0.3);
      check(r.findAny("Theme Chalkboard") != nullptr, "... until More themes is pressed");
      r.click(r.findAny("Theme Dark"));
      r.settle(0.3);
      View* sl = r.findAny("Theme slider Brightness");
      check(sl != nullptr, "Theme page: has the sliders");
      if (sl) {
        const SkRect b = sl->winRect();
        const float y = b.centerY();
        r.app->pointer({PointerEvent::Move, b.centerX(), y});
        r.app->pointer({PointerEvent::Down, b.centerX(), y, 0, 1, 0});
        r.app->pointer({PointerEvent::Move, b.right() - 60, y, 0, 0, 0});
        r.settle(0.2);
        check(r.win().theme().light && P.text("look.theme").rfind("FT-", 0) == 0, "Theme page: dragging Brightness to the right makes a light theme (" + P.text("look.theme") + ")");
        r.app->pointer({PointerEvent::Up, b.right() - 60, y, 0, 1, 0});
        r.click(r.findAny("Undo changes"));
        r.settle(0.3);
        check(P.isDefault("look.theme"), "Undo changes: the theme from before the page was opened");
        r.shot("page-theme-more");
      }
      saveOwnTheme(P, "Evening", ui::themeCodeOf("FT-40.60.20.80.30"));
      r.settle(0.3);
      check(r.findAny("Theme Evening") != nullptr, "Theme page: a theme of one's own gets its button at once");
      removeOwnTheme(P, "Evening");
      r.settle(0.3);
      check(!r.findAny("Theme Evening"), "... and loses it when it is deleted");
    }
    r.closeAll();
    openSettings(r.win(), r.fr().prefs, nullptr, "", "theme");  // a search shows the theme as a drop-down
    r.settle(0.4);
    const std::string was = r.fr().prefs.text("look.theme");
    std::string wasName;  // the drop-down says "Theme: <name>"
    {
      std::function<void(View*)> walk = [&](View* v) {
        if (v->describe().rfind("Theme: ", 0) == 0) wasName = v->describe();
        for (auto& c : v->children()) walk(c.get());
      };
      for (View* l : r.win().layers()) walk(l);
    }
    View* drop = wasName.empty() ? nullptr : r.findAny(wasName);
    check(drop != nullptr && drop->winRect().height() <= 44, "A search shows the theme as one drop-down");
    if (drop) {
      r.click(drop);
      r.settle(0.3);
      View* row = r.findAny("Chalkboard");
      View* other = r.findAny("Orbit night");
      check(row != nullptr && other != nullptr, "The open list names the themes");
      if (row && other) {
        const SkRect a = row->winRect(), b = other->winRect();
        r.app->pointer({PointerEvent::Move, a.centerX(), a.centerY()});
        r.settle(0.2);
        const std::string on = r.fr().prefs.text("look.theme");
        r.app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
        r.settle(0.2);
        check(on == "chalk" && r.fr().prefs.text("look.theme") == "orbit", "The app wears the theme under the pointer");
        {  // the open list, for the eye
          r.app->draw(big->getCanvas(), (int)(r.W * k), (int)(r.H * k), k, r.now, true);
          SkPixmap pm;
          big->peekPixels(&pm);
          SkFILEWStream f((out + "/theme-list.png").c_str());
          SkPngEncoder::Encode(&f, pm, {});
        }
        { KeyEvent e; e.key = Key::Escape; r.app->key(e); }
        r.settle(0.3);
        check(r.fr().prefs.text("look.theme") == was, "Closing the list without a choice brings the old theme back");
        r.click(r.findAny(wasName));
        r.settle(0.3);
        if (View* pick = r.findAny("Chalkboard")) r.click(pick);
        r.settle(0.3);
        check(r.fr().prefs.text("look.theme") == "chalk" && r.findAny("Theme: Chalkboard") != nullptr, "A click keeps the theme");
        r.fr().prefs.set("look.theme", Json(was));
        r.settle(0.3);
      }
    }
    r.closeAll();
  }
  r.closeAll();
  {  // "Reset this page" means the page in sight: a changed setting on another page inside the tab stays as it is
    Prefs& P = r.fr().prefs;
    const SettingRow *a = nullptr, *b = nullptr;  // a switch on the first and one on the second page of Look
    for (auto& t : settingsSchema())
      if (t.id == "look")
        for (auto& row : t.rows) {
          if (row.kind != SettingRow::Toggle) continue;
          if (!a && settingSubPage("look", row.id) == 0) a = &row;
          if (!b && settingSubPage("look", row.id) == 1) b = &row;
        }
    check(a && b, "Look has switches on two pages");
    if (a && b) {
      for (const char* id : {"general.splash", "look.theme"}) P.reset(id);
      P.set(a->id, Json(!a->def.boolean()));
      P.set(b->id, Json(!b->def.boolean()));
      openSettings(r.win(), P, nullptr, "look");
      r.settle(0.4);
      if (View* in = r.findAny("Page: " + settingSubPages("look")[0])) { r.click(in); r.settle(0.4); }
      View* reset = r.findAny("Reset this page (1)");
      check(reset != nullptr, "Reset this page counts the changed settings of the page in sight");
      if (reset) r.click(reset);
      r.settle(0.2);
      check(P.isDefault(a->id) && !P.isDefault(b->id), "Reset this page leaves the other page of the tab alone");
      P.reset(b->id);
      r.closeAll();
    }
  }
  // a short choice stands side by side in one sunk-in row
  openSettings(r.win(), r.fr().prefs, nullptr, "general");
  r.settle(0.4);
  View* roomy = r.findAny("Density: Roomy");
  check(roomy != nullptr && roomy->winRect().height() <= 24, "A short choice stands side by side in one row");
  if (roomy) { r.click(roomy); r.settle(0.1); check(r.fr().prefs.text("look.density") == "roomy", "A click on one chooses it"); r.fr().prefs.reset("look.density"); }
  r.closeAll();
}

int main(int argc, char** argv) {
  std::string out = "settings-out", song;
  bool pagesOnly = false, askOnly = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (std::string(argv[i]) == "--pages") pagesOnly = true;  // only the Settings pages, pictured (--pages 1)
    else if (std::string(argv[i]) == "--closing") askOnly = true;  // only what happens to songs when they close (--closing 1)
    else if (std::string(argv[i]) == "--theme") gPagesTheme = argv[i + 1];  // with --pages: pictured in this theme
    else (std::string(argv[i]) == "--song" ? song : out) = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out);
  out = fs::absolute(out).string();
  if (askOnly) { testComesBack(out); testTabs(out); testAskSave(out); testNeverLost(out); std::printf("%d failed\n", gFails); return gFails ? 1 : 0; }
  if (pagesOnly) { testPages(out); std::printf("%d failed\n", gFails); return gFails ? 1 : 0; }
  testSchema(out);
  testWired();
  testLayout(out, song);
  testApplied(out);
  testComesBack(out);
  testTemplates(out);
  testTabs(out);
  testAskSave(out);
  testNeverLost(out);
  testVersionsInFile(out);
  testNotesAndKeys();
  testWindows(out);
  testHoverOfReusedView(out);
  testTools(out);
  testLastPage(out);
  testScreenRate(out);
  testPages(out);
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
