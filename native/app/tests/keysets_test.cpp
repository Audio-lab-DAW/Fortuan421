// Fortuan Native: the shortcuts of other DAWs (ease/key_sets.h, ease/set_commands.cpp).
//   fortuan_native_keysets_test --out DIR      (exit 0 = every check passed; pictures of the setting and of the window in DIR)
// Every line of every table is pressed as a key, once with the table of the Mac and once with that of Windows, and has to
// reach its command; the functions that came with the sets are run on a song; own keys and Fortuan's own table have to be
// the same after any number of changes.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "ease/daw_util.h"
#include "ease/key_sets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "workshop/workshop.h"

namespace fs = std::filesystem;
using namespace fn;
using ui::View;
using Screen = ui::ArrangeScreen;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  ++gChecks;
  if (!ok) ++gFails;
}

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  int quits = 0, menus = 0;
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override { ++quits; }
  void menusChanged() override { ++menus; }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

const char* kSong = R"({"bpm":120,"tracks":[
 {"id":"t1","name":"Bass","color":"#7209b7","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],
  "clips":[{"id":"c1","name":"Line","start":0,"len":8,"notes":[{"p":40,"s":0,"l":1,"v":0.8},{"p":43,"s":1,"l":2,"v":0.8},{"p":47,"s":1,"l":2,"v":0.8}]},
           {"id":"c2","name":"Fill","start":32,"len":4,"notes":[{"p":45,"s":0,"l":1,"v":0.8}]}]},
 {"id":"t2","name":"Drums","color":"#f72585","kind":"audio","vol":0.8,"fx":[],
  "clips":[{"id":"a1","name":"Loop A","start":8,"len":8,"off":0,"dur":5,"buf":"b1"},{"id":"a2","name":"Loop B","start":16,"len":8,"off":0,"dur":5,"buf":"b1"}]},
 {"id":"t3","name":"Pad","color":"#4cc9f0","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],"clips":[]}],
 "sections":[{"name":"Intro","start":0,"len":16}]})";

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  static constexpr int W = 1440, H = 900;
  Rig(const std::string& dir, const std::string& o) : out(o) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 0, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ~Rig() { app->frame().shutdown(); }
  frame::Registry& R() { return app->frame().cmds; }
  Screen* A() { return app->arrangement(); }
  void open() {
    fm::Value v;
    std::string err;
    fm::json::read(kSong, v, err);
    auto s = std::make_unique<song::Song>();
    s->openValue(v, "Test");
    app->showArrangement(true);
    A()->openSong(std::move(s));
    settle();
    song::Peaks pk;  // two hits in the recording, at 1 s and 2.5 s
    pk.sr = 48000;
    pk.frames = 5 * 48000;
    pk.mm.assign(1000, 0);
    for (int at : {100, 250}) for (int k = 0; k < 8; ++k) { pk.mm[2 * (at + k)] = -30000; pk.mm[2 * (at + k) + 1] = 30000; }
    A()->song()->peaks["b1"] = pk;
    A()->focus();
  }
  void frame() { now += 1 / 60.0; if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now); }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void key(Key k, uint32_t m = 0) { app->key({true, false, k, m}); app->key({false, false, k, m}); frame(); }
  void type(const std::string& s) { app->text({s, false}); frame(); }
  void set(const std::string& id) { R().useKeySet(id); frame(); }
  void shot(const std::string& name) {
    settle();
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
  View* inLayers(const std::string& t) {  // the top one first: Settings behind the window has the same button
    const auto all = app->ui().layers();
    for (auto l = all.rbegin(); l != all.rend(); ++l) if (View* f = find(*l, t)) return f;
    return nullptr;
  }
  void click(View* v) {
    PointerEvent e;
    e.x = v->winRect().centerX();
    e.y = v->winRect().centerY();
    for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = k; app->pointer(e); frame(); }
    settle();
  }
  void editor(bool on) {
    if (A()->pianoRoll()->isOpen() != on) { A()->select({"c1"}, false); R().run("view.noteEditor"); settle(); }
    if (on) A()->pianoRoll()->focus(); else A()->focus();
  }
};

// a key as the keyboard sends it: the number pad's keys also carry the character (or Enter) they type
KeyEvent event(Key k, uint32_t mods) {
  KeyEvent e{true, false, k, mods};
  if (k < Key::Pad0 || k > Key::PadPeriod) return e;
  static const Key kTyped[] = {Key::Num0, Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5, Key::Num6, Key::Num7, Key::Num8, Key::Num9,
                               Key::Enter, Key::Plus, Key::Minus, Key::Unknown, Key::Slash, Key::Period};
  e.key = kTyped[(int)k - (int)Key::Pad0];
  e.pad = k;
  return e;
}

using Table = std::map<std::string, std::string>;
Table tableNow(frame::Registry& R) {
  Table t;
  for (auto& c : R.all()) t[c.id] = R.keysText(c.id) + " @" + c.where;
  return t;
}

int clashes(const frame::Registry& R) {  // a second key that steps aside for an own key is none
  int n = 0;
  for (auto& c : R.conflicts()) if (c.rfind("second key of", 0) != 0) { ++n; std::printf("     %s\n", c.c_str()); }
  return n;
}

// ---------------------------------------------------------------------------------------------------- the tables

void testTables(Rig& r) {
  frame::Registry& R = r.R();
  check(ease::keySets().size() == 10 && std::string(ease::keySets()[0].id) == "fortuan", "Tables: Fortuan and nine other DAWs");
  for (const ease::KeySet& s : ease::keySets()) for (bool mac : {true, false}) {
    const std::string name = std::string(s.name) + (mac ? " (Mac)" : " (Windows)");
    std::vector<std::string> bad;
    const auto lines = ease::keySetLines(s.id, mac, &bad);
    for (auto& b : bad) std::printf("     cannot read: %s\n", b.c_str());
    int missing = 0, twice = 0;
    std::map<std::string, std::string> seen;
    for (const ease::SetKey& l : lines) {
      if (!fn::liveParts && l.id == "view.clips") continue;  // put away for now (core/live_parts.h): its key waits in the lists
      if (!l.id.empty() && !R.find(l.id)) { ++missing; std::printf("     no such command: %s\n", l.id.c_str()); }
      if (l.key == Key::Unknown) continue;
      const std::string k = frame::Registry::shortcutText(l.key, l.mods) + " @" + l.where, who = l.id.empty() ? "? " + l.what : l.id;
      if (auto [it, fresh] = seen.emplace(k, who); !fresh) { ++twice; std::printf("     %s: %s and %s\n", k.c_str(), it->second.c_str(), who.c_str()); }
      if (frame::Registry::shortcutText(l.key, l.mods).empty()) { ++twice; std::printf("     %s has a key without a name\n", who.c_str()); }
    }
    if (std::string(s.id) == "fortuan") { check(lines.empty(), "Tables: Fortuan's own keys are no set of lines"); continue; }
    check(bad.empty() && !missing && !twice && lines.size() > 15, "Tables: " + name + ", " + std::to_string(lines.size()) + " keys, every one names a command and stands once");
    ease::applyKeySet(*r.app, s.id, mac);
    const auto two = R.conflicts();
    for (auto& c : two) std::printf("     %s\n", c.c_str());
    check(two.empty(), "Tables: " + name + ", no key does two jobs");
    check(!R.keyText("app.palette").empty() && !R.keyText("help.shortcuts").empty(), "Tables: " + name + ", the palette and the list of the keys can be reached");
  }
  ease::applyKeySet(*r.app, "fortuan", false);
}

// every key of every set, pressed. A press runs only a note of which command it reached.
void testPresses(const std::string& dir, const std::string& out) {
  Rig r(dir, out);
  r.open();
  frame::Registry& R = r.R();
  std::string last;
  std::vector<frame::CommandDef> all(R.all().begin(), R.all().end());
  r.editor(true);
  for (frame::CommandDef& c : all) {
    c.run = [&last, id = c.id] { last = id; };
    c.enabled = nullptr;
    R.add(c);
  }
  R.onQuiet = [&last](const std::string& what) { last = "? " + what; };
  for (const ease::KeySet& s : ease::keySets()) for (bool mac : {true, false}) {
    if (std::string(s.id) == "fortuan") continue;
    r.set(s.id);
    ease::applyKeySet(*r.app, s.id, mac);  // and the table of the other system
    R.install(r.app->ui());
    const auto lines = ease::keySetLines(s.id, mac);
    int n = 0, wrong = 0;
    for (const char* area : {"", "arrange", "notes"}) {
      r.editor(true);
      if (std::string(area) != "notes") r.A()->focus();
      for (const ease::SetKey& l : lines) {
        if (l.key == Key::Unknown || (l.where != area && !(l.where.empty() && std::string(area) == "arrange"))) continue;
        // a key that works everywhere gives way to the same key of the area
        const bool own = !l.where.empty() || std::none_of(lines.begin(), lines.end(), [&](const ease::SetKey& o) {
          return (o.where == "arrange") && o.key == l.key && o.mods == l.mods; });
        if (!own) continue;
        if (!fn::liveParts && l.id == "view.clips") continue;  // put away for now: the key does nothing until the view is back
        last.clear();
        KeyEvent press = event(l.key, l.mods);
        r.app->key(press);
        press.down = false;  // a key that may be held acts when it is let go
        r.app->key(press);
        const std::string want = l.id.empty() ? "? " + l.what : l.id;
        ++n;
        if (last != want) { ++wrong; std::printf("     %s [%s]: \"%s\", should be \"%s\"\n", frame::Registry::shortcutText(l.key, l.mods).c_str(), area, last.c_str(), want.c_str()); }
      }
    }
    check(!wrong && r.host.quits == 0, std::string("Presses: ") + s.name + (mac ? " (Mac)" : " (Windows)") + ", " + std::to_string(n) + " keys pressed, each reaches its command");
  }
}

// ---------------------------------------------------------------------------------------------------- switching

void testSwitch(Rig& r) {
  frame::Registry& R = r.R();
  const Table home = tableNow(R);
  r.editor(false);
  for (const ease::KeySet& s : ease::keySets()) r.set(s.id);
  r.set("fortuan");
  Table back = tableNow(R);
  int off = 0;
  for (auto& [id, k] : home) if (back[id] != k) { ++off; std::printf("     %s: %s, was %s\n", id.c_str(), back[id].c_str(), k.c_str()); }
  check(!off, "Switch: through all sets and back, Fortuan's own keys are what they were");

  // own keys: on a command of the set, on one the set leaves alone, and one taken away
  R.ownKey("clip.duplicate", Key::G, kShift);
  R.ownKey("view.themeNext", Key::F7, kPrimary | kAlt);
  R.ownKey("clip.reverse", Key::Unknown, 0);
  int lost = 0;
  for (const ease::KeySet& s : ease::keySets()) {
    r.set(s.id);
    if (R.keyText("clip.duplicate") != frame::Registry::shortcutText(Key::G, kShift) || R.keyText("view.themeNext") != frame::Registry::shortcutText(Key::F7, kPrimary | kAlt) ||
        !R.keyText("clip.reverse").empty() || !R.keyed("arrange", Key::G, kShift) || R.keyed("arrange", Key::G, kShift)->id != "clip.duplicate" || clashes(R)) { ++lost; std::printf("     lost in %s: %s, %s, %s\n", s.name, R.keyText("clip.duplicate").c_str(), R.keyText("view.themeNext").c_str(), R.keyText("clip.reverse").c_str()); }
  }
  check(!lost, "Switch: keys changed by hand stay in every set, and share their key with nothing");
  r.set("logic");
  R.resetKey("");
  std::vector<ease::SetKey> logic = ease::keySetLines("logic", kPrimary == kCmd);
  int unlike = 0;
  for (auto& l : logic) if (!l.id.empty() && l.key != Key::Unknown && R.keysText(l.id).find(frame::Registry::shortcutText(l.key, l.mods)) == std::string::npos) { ++unlike; std::printf("     %s\n", l.id.c_str()); }
  check(!unlike, "Switch: Reset all goes back to the keys of the set that is on");
  r.set("fortuan");
  back = tableNow(R);
  check(back == home, "Switch: and Fortuan's table is whole again after that");

  // the menu bar follows
  r.host.menus = 0;
  r.set("protools");
  check(r.host.menus > 0, "Switch: the menu bar is built again");
  int stale = 0;
  for (auto& m : AppCore::menuItems(r.app->menusNow())) {
    const char* id = AppCore::menuCommand(m.cmd);
    if (!id || m.key == Key::Unknown) continue;
    const uint32_t mods = kPrimary | (m.shiftShortcut ? kShift : 0) | (m.altShortcut ? kAlt : 0);
    for (const char* area : {"", "arrange", "notes"})
      if (const frame::CommandDef* c = R.keyed(area, m.key, mods); c && c->id != id) { ++stale; std::printf("     %s: %s\n", id, c->id.c_str()); }
  }
  check(!stale, "Switch: a key in the Mac's menu bar never stands for another command");
  check(r.app->keyUsed(Key::H, kPrimary), "Switch: Cmd+H heals in Pro Tools, so the Mac's Hide gives it up");
  r.set("fortuan");
  check(!r.app->keyUsed(Key::H, kPrimary), "Switch: with Fortuan's keys Hide has it back");
}

// ---------------------------------------------------------------------------------------------------- the functions

void testFunctions(Rig& r) {
  frame::Registry& R = r.R();
  Screen* A = r.A();
  auto S = [&] { return A->song(); };
  auto clip = [&](const std::string& id) -> const song::Clip* { int t, c; return S()->findClip(id, t, c) ? &S()->tracks[t].clips[c] : nullptr; };
  auto is = [](double a, double b) { return std::fabs(a - b) < 1e-4; };
  auto run = [&](const char* id) { const bool ok = R.run(id); r.frame(); if (!ok) check(false, std::string("Functions: there is ") + id); };
  auto undo = [&](const std::string& what) {  // one undo takes the whole step back
    const size_t n = S()->history().undoSteps().size();
    A->undo();
    check(S()->history().undoSteps().size() + 1 == n, what + ": one undo step");
  };
  r.open();
  A->snap = "1/4";
  r.frame();
  const double g = A->snapStep();
  check(g > 0, "Functions: the grid is on");

  // transport
  A->locate(6);
  run("transport.barForward"); check(is(A->cursor(), 8), "transport.barForward");
  run("transport.barBack"); check(is(A->cursor(), 4), "transport.barBack");
  run("transport.barsForward"); check(is(A->cursor(), 20), "transport.barsForward: four bars");
  run("transport.barsBack"); check(is(A->cursor(), 4), "transport.barsBack");
  run("transport.barBack"); run("transport.barBack"); check(is(A->cursor(), 0), "transport.barBack stops at the start");
  run("transport.stepForward"); check(is(A->cursor(), g), "transport.stepForward: a grid step");
  run("transport.stepBack"); check(is(A->cursor(), 0), "transport.stepBack");
  run("transport.toEnd"); check(is(A->cursor(), 36), "transport.toEnd: the end of the last clip");
  A->locate(5);
  run("transport.start"); check(A->playing(), "transport.start plays");
  run("transport.start"); check(A->playing(), "transport.start again goes on playing");
  run("transport.pause"); check(!A->playing(), "transport.pause stops");
  run("transport.playPause"); check(A->playing(), "transport.playPause plays");
  run("transport.playPause"); check(!A->playing(), "transport.playPause stops");
  A->locate(5);
  run("transport.start"); run("transport.stopHome"); check(!A->playing() && A->cursor() > 1, "transport.stopHome stops first");
  run("transport.stopHome"); check(is(A->cursor(), 0), "transport.stopHome again goes to the start");

  // the loop
  A->select({"c2"}, false);
  run("loop.locators"); check(!S()->loopOn && is(S()->loopA, 32) && is(S()->loopB, 36), "loop.locators: around the selection, still off");
  run("transport.loopStart"); check(is(A->cursor(), 32), "transport.loopStart");
  run("transport.loopEnd"); check(is(A->cursor(), 36), "transport.loopEnd");
  run("loop.double"); check(is(S()->loopB, 40), "loop.double");
  run("loop.half"); check(is(S()->loopB, 36), "loop.half");
  run("loop.earlier"); check(is(S()->loopA, 28) && is(S()->loopB, 32), "loop.earlier: by its length");
  run("loop.later"); check(is(S()->loopA, 32), "loop.later");
  run("loop.earlierBar"); check(is(S()->loopA, 28), "loop.earlierBar");
  run("loop.laterBar"); check(is(S()->loopA, 32) && is(S()->loopB, 36), "loop.laterBar");
  A->locate(34); run("loop.setStart"); check(is(S()->loopA, 34) && is(S()->loopB, 36), "loop.setStart");
  A->locate(40); run("loop.setEnd"); check(is(S()->loopA, 34) && is(S()->loopB, 40), "loop.setEnd");
  A->select({}, false);
  A->setRange({5, 7, ease::rowKey(*S(), 0), ease::rowKey(*S(), 0)});
  run("loop.selBars"); check(S()->loopOn && is(S()->loopA, 4) && is(S()->loopB, 8), "loop.selBars: the whole bars, on");
  run("loop.selPlay"); check(A->playing() && is(S()->loopA, 5) && is(S()->loopB, 7), "loop.selPlay"); A->stop();
  run("transport.playLoop"); check(A->playing(), "transport.playLoop"); A->stop();
  run("transport.toSelEnd"); check(is(A->cursor(), 7), "transport.toSelEnd");
  run("transport.toSel"); check(is(A->cursor(), 5), "transport.toSel");
  run("transport.playSel"); check(A->playing(), "transport.playSel"); A->stop();
  run("transport.playSelEnd"); check(A->playing(), "transport.playSelEnd"); A->stop();
  run("transport.playView"); check(A->playing(), "transport.playView"); A->stop();
  A->setRange({});
  if (S()->loopOn) A->toggleLoop();

  // markers and tempo
  A->locate(12); run("marker.set3");
  A->locate(4); run("marker.set1");
  A->locate(20); run("marker.set2");
  run("marker.go1"); check(is(A->cursor(), 4), "marker.go1");
  run("marker.go3"); check(is(A->cursor(), 12), "marker.go3: by its number, not by its place");
  A->locate(24); run("marker.set3"); A->locate(0); run("marker.go3");
  check(is(A->cursor(), 24) && S()->markers.size() == 3, "marker.set3 again moves it");
  run("marker.delete"); check(S()->markers.size() == 2, "marker.delete: the one at the playhead");
  const double bpm = S()->tempo.bpmAt(0);
  run("tempo.up"); check(is(S()->tempo.bpmAt(0), bpm + 1), "tempo.up");
  run("tempo.down"); check(is(S()->tempo.bpmAt(0), bpm), "tempo.down");

  // the selection
  A->selectTrack(1);
  A->select({}, false);
  A->locate(0);
  run("clip.selNext"); check(A->selected() == std::vector<std::string>{"a1"}, "clip.selNext");
  run("clip.selNextAdd"); check(A->sel.size() == 2, "clip.selNextAdd");
  A->select({"a2"}, false);
  run("clip.selPrev"); check(A->selected() == std::vector<std::string>{"a1"}, "clip.selPrev");
  run("edit.invertSel"); check(A->sel == std::set<std::string>({"a2", "c1", "c2"}), "edit.invertSel");
  run("edit.selectNone"); check(A->sel.empty(), "edit.selectNone");
  run("clip.selTrack"); check(A->sel == std::set<std::string>({"a1", "a2"}), "clip.selTrack");
  A->select({"c1"}, false);
  run("clip.selFollowing"); check(A->sel == std::set<std::string>({"c1", "c2"}), "clip.selFollowing: on the same track");
  S()->setLoop(false, 8, 12);
  run("clip.selLoop"); check(A->sel == std::set<std::string>({"a1"}), "clip.selLoop");
  run("clip.muteOn"); check(clip("a1")->mute, "clip.muteOn");
  run("clip.muteOn"); check(clip("a1")->mute, "clip.muteOn again leaves it muted");
  A->select({}, false);
  run("clip.selMuted"); check(A->sel == std::set<std::string>({"a1"}), "clip.selMuted");
  run("clip.muteOff"); check(!clip("a1")->mute, "clip.muteOff");

  // the time range
  A->selectTrack(0);
  A->select({}, false);
  A->locate(2); run("range.markIn");
  A->locate(6); run("range.markOut"); check(A->range.on() && is(A->range.a, 2) && is(A->range.b, 6), "range.markIn and markOut");
  run("range.nextLen"); check(is(A->range.a, 6) && is(A->range.b, 10), "range.nextLen");
  run("range.prevLen"); check(is(A->range.a, 2), "range.prevLen");
  run("range.right"); check(is(A->range.a, 2 + g), "range.right");
  run("range.left"); check(is(A->range.a, 2), "range.left");
  A->setRange({});
  A->locate(4); run("range.stepForward"); run("range.stepForward"); check(is(A->range.a, 4) && is(A->range.b, 4 + 2 * g), "range.stepForward twice");
  run("range.stepBack"); check(is(A->range.b, 4 + g), "range.stepBack takes one off");
  A->setRange({});
  A->locate(4); run("range.toStart"); check(is(A->range.a, 0) && is(A->range.b, 4), "range.toStart");
  A->setRange({});
  A->locate(30); run("range.toEnd"); check(is(A->range.a, 30) && is(A->range.b, 36), "range.toEnd");
  A->setRange({});
  A->select({"c1", "a1"}, false);
  run("range.fromClips"); check(is(A->range.a, 0) && is(A->range.b, 16) && A->sel.empty(), "range.fromClips");
  A->setRange({});

  // moving and shaping clips
  A->select({"c2"}, false);
  run("clip.right"); check(is(clip("c2")->start, 32 + g), "clip.right"); run("clip.left"); check(is(clip("c2")->start, 32), "clip.left");
  run("clip.rightBeat"); check(is(clip("c2")->start, 33), "clip.rightBeat"); run("clip.leftBeat");
  run("clip.rightBig"); check(is(clip("c2")->start, 36), "clip.rightBig: a bar"); run("clip.leftBig"); check(is(clip("c2")->start, 32), "clip.leftBig");
  run("clip.rightFine"); check(is(clip("c2")->start, 32 + 1 / 16.0), "clip.rightFine"); run("clip.leftFine");
  A->locate(50); run("clip.toPlayhead"); check(is(clip("c2")->start, 50), "clip.toPlayhead");
  run("clip.endToPlayhead"); check(is(clip("c2")->start, 46), "clip.endToPlayhead");
  undo("clip.endToPlayhead"); undo("clip.toPlayhead");
  check(is(clip("c2")->start, 32), "and back again");
  A->locate(34);
  run("clip.trimStart"); check(is(clip("c2")->start, 34) && is(clip("c2")->len, 2), "clip.trimStart"); undo("clip.trimStart");
  run("clip.trimEnd"); check(is(clip("c2")->start, 32) && is(clip("c2")->len, 2), "clip.trimEnd"); undo("clip.trimEnd");
  run("clip.longer"); check(is(clip("c2")->len, 4 + g), "clip.longer"); run("clip.shorter"); check(is(clip("c2")->len, 4), "clip.shorter");
  run("clip.startLeft"); check(is(clip("c2")->start, 32 - g) && is(clip("c2")->len, 4 + g), "clip.startLeft"); run("clip.startRight"); check(is(clip("c2")->start, 32), "clip.startRight");
  run("clip.octUp"); check(S()->clipNotes("c2")[0].p == 57, "clip.octUp"); run("clip.octDown"); run("clip.semiUp"); check(S()->clipNotes("c2")[0].p == 46, "clip.semiUp"); run("clip.semiDown");
  check(S()->clipNotes("c2")[0].p == 45, "clip.octDown and semiDown");
  A->select({"a1"}, false);
  A->locate(10); run("clip.fadeInHere"); check(is(clip("a1")->fi, 2), "clip.fadeInHere");
  A->locate(15); run("clip.fadeOutHere"); check(is(clip("a1")->fo, 1) && is(clip("a1")->fi, 2), "clip.fadeOutHere keeps the fade in");
  const double gain = clip("a1")->gain;
  run("clip.gainUp"); check(is(clip("a1")->gain, gain + 1), "clip.gainUp"); run("clip.gainDown"); check(is(clip("a1")->gain, gain), "clip.gainDown");
  size_t n = S()->tracks[1].clips.size();
  run("clip.splitHits"); check(S()->tracks[1].clips.size() > n, "clip.splitHits"); undo("clip.splitHits");
  S()->setLoop(false, 10, 14);
  A->select({"a1"}, false);
  run("clip.splitLoop"); check(S()->tracks[1].clips.size() == n + 2, "clip.splitLoop: at both ends"); undo("clip.splitLoop");
  A->select({"c1"}, false);
  n = S()->tracks[0].clips.size();
  run("clip.loop"); check(S()->tracks[0].clips.size() > n && S()->chainOf("c1").size() == 4, "clip.loop: up to the next clip (" + std::to_string(S()->chainOf("c1").size()) + ")");
  run("clip.loop"); check(S()->tracks[0].clips.size() == n, "clip.loop again: it stands alone");
  A->select({"c2"}, false);
  R.run("edit.copy"); A->locate(3);
  run("edit.pasteOrigin");
  int same = 0;
  for (auto& c : S()->tracks[0].clips) same += is(c.start, 32);
  check(same >= 1 && A->sel.size() == 1 && is(clip(A->selected()[0])->start, 32), "edit.pasteOrigin: at the time it came from"); A->undo();
  run("edit.undoToggle"); const bool redone = !S()->canRedo(); run("edit.undoToggle");
  check(redone && S()->canRedo(), "edit.undoToggle: redo, then undo");
  A->redo();

  // tracks
  run("track.last"); check(A->selTrack == (int)S()->tracks.size() - 1, "track.last"); run("track.first"); check(A->selTrack == 0, "track.first");
  run("track.selNextAdd"); check(A->selTrack == 1 && A->trackSel.size() == 2, "track.selNextAdd"); run("track.selPrevAdd"); check(A->selTrack == 0 && A->trackSel.size() <= 1, "track.selPrevAdd takes it off again");
  A->setTrackSel({});
  run("track.mute2"); check(S()->tracks[1].mute, "track.mute2"); run("track.mute1"); run("track.clearMutes"); check(!S()->tracks[0].mute && !S()->tracks[1].mute, "track.clearMutes");
  A->selectTrack(0);
  const double vol = S()->tracks[0].vol;
  run("track.louder"); check(is(S()->tracks[0].vol, vol * std::pow(10, 0.05)), "track.louder: 1 dB"); run("track.softer"); check(is(S()->tracks[0].vol, vol), "track.softer");
  n = S()->tracks.size();
  run("track.newLike"); check(S()->tracks.size() == n + 1 && S()->tracks[1].clips.empty() && !S()->tracks[0].clips.empty(), "track.newLike: the same track without clips"); undo("track.newLike");
  A->selectTrack(2);
  run("track.delete"); check(S()->tracks.size() == n - 1, "track.delete"); A->undo();
  run("auto.write"); check(A->autoRec != Screen::AutoRec::Off, "auto.write on"); run("auto.write"); check(A->autoRec == Screen::AutoRec::Off, "auto.write off");

  // modes and tools
  run("mode.shuffle"); check(A->dragMode == 3, "mode.shuffle"); run("mode.slip"); check(A->dragMode == 0 && A->snapStep() <= 0, "mode.slip: off the grid");
  run("mode.grid"); check(A->snapStep() > 0, "mode.grid"); run("mode.xfade"); check(A->dragMode == 2, "mode.xfade"); run("mode.xfade"); check(A->dragMode == 0, "mode.xfade off");
  run("mode.next"); check(A->dragMode == 3, "mode.next"); run("mode.next"); run("mode.next"); check(A->dragMode == 0 && A->snapStep() > 0, "mode.next: three times round");
  run("tool.glue"); check(A->tool == Screen::Tool::Glue, "tool.glue"); run("tool.glue"); check(A->tool == Screen::Tool::Pointer, "tool.glue again: the pointer");
  run("tool.next"); check(A->tool == Screen::Tool::Marquee, "tool.next"); run("tool.prev"); check(A->tool == Screen::Tool::Pointer, "tool.prev");
  r.set("logic");
  run("tool.mute"); run("tool.mute"); check(A->tool == Screen::Tool::Mute, "tool.mute: with another DAW's keys a tool stays");
  A->focus();
  r.key(Key::T); r.settle(); check(r.app->ui().topLayer() != nullptr, "Logic: T opens the tool menu"); r.shot("logic-tools");
  r.key(Key::E); r.settle(); check(A->tool == Screen::Tool::Eraser && !r.app->ui().topLayer(), "Logic: T, E is the eraser");
  r.key(Key::T); r.key(Key::T); r.settle(); check(A->tool == Screen::Tool::Pointer && !r.app->ui().topLayer(), "Logic: T, T is the pointer");
  r.set("fortuan");

  // view
  const double ppb = A->view().ppb;
  run("view.zoom5"); r.settle(); const double in = A->view().ppb; run("view.zoom1"); r.settle(); check(in > A->view().ppb && in > ppb, "view.zoom1 to 5"); run("view.zoom4"); r.settle();
  A->locate(30); run("view.playheadCentre"); check(is(A->view().x0, 30 - A->timelineWidth() / A->view().ppb / 2), "view.playheadCentre");
  double x0 = A->view().x0; run("view.pageRight"); check(A->view().x0 > x0, "view.pageRight"); run("view.pageLeft"); check(A->view().x0 < x0 + 0.01, "view.pageLeft");
  x0 = A->view().x0; run("view.scrollRight"); check(A->view().x0 > x0, "view.scrollRight"); run("view.scrollLeft"); check(is(A->view().x0, x0), "view.scrollLeft");
  A->select({"c2"}, false); run("view.toSelStart"); const double s0 = A->view().x0; run("view.toSelEnd"); check(is(A->view().x0 - s0, 4), "view.toSelStart and toSelEnd");
  const float sc = A->trackScale(); run("view.tracksTall"); check(A->trackScale() > sc, "view.tracksTall"); run("view.tracksTall"); check(is(A->trackScale(), sc), "view.tracksTall again: as before");
  run("view.tracksSmall"); check(A->trackScale() < sc, "view.tracksSmall"); run("view.tracksSmall"); check(is(A->trackScale(), sc), "view.tracksSmall again: as before");

  // menus show the key that works now
  auto menuSays = [&](const std::string& spec) { return r.app->ui().menuKey(spec); };
  check(menuSays("clip.split") == frame::Registry::shortcutText(Key::E, kPrimary) && menuSays("note.longer|x") == "x", "Menus: Fortuan's keys");
  r.set("logic");
  check(menuSays("clip.split") == frame::Registry::shortcutText(Key::T, kPrimary) && menuSays("note.longer|x") == frame::Registry::shortcutText(Key::Right, kAlt | kShift), "Menus: Logic's keys");
  r.set("fortuan");

  // the note editor
  r.editor(true);
  ui::PianoRoll* p = A->pianoRoll();
  check(p->isOpen() && p->notes.size() == 3 && ease::noteEditorHasKeys(*r.app), "Notes: the editor is open and has the keyboard");
  auto pick = [&](int i) { p->selectAll(false); p->sel[(size_t)i] = 1; };
  auto low = [&] { int m = 999; for (auto& x : p->notes) m = std::min(m, (int)x.p); return m; };
  p->setSnap(0.25);
  p->selectAll(true);
  run("note.up"); check(low() == 41, "note.up"); run("note.down"); run("note.octUp"); check(low() == 52, "note.octUp"); run("note.octDown"); check(low() == 40, "note.octDown");
  auto first = [&] { double m = 1e9; for (auto& x : p->notes) m = std::min(m, (double)x.s); return m; };
  run("note.right"); check(is(first(), 0.25), "note.right"); run("note.left"); check(is(first(), 0), "note.left");
  run("note.rightBeat"); check(is(first(), 1), "note.rightBeat"); run("note.leftBeat"); check(is(first(), 0), "note.leftBeat");
  run("note.rightBig"); check(is(first(), 4), "note.rightBig: a bar"); run("note.leftBig"); check(is(first(), 0), "note.leftBig");
  run("note.rightFine"); check(first() > 0 && first() < 0.25, "note.rightFine"); run("note.leftFine"); check(is(first(), 0), "note.leftFine");
  const double l0 = p->notes[0].l; run("note.longer"); check(p->notes[0].l > l0, "note.longer"); run("note.shorter"); check(is(p->notes[0].l, l0), "note.shorter");
  run("note.selectNone"); check(p->selCount() == 0, "note.selectNone");
  p->selectAll(true); run("note.selTop"); check(p->selCount() >= 1 && p->selCount() < 3, "note.selTop"); p->selectAll(true); run("note.selLow"); check(p->selCount() >= 1 && p->selCount() < 3, "note.selLow");
  A->locate(2); p->selectAll(false); run("note.split"); check(p->notes.size() == 5, "note.split: both notes under the playhead"); A->undo(); r.settle(); check(p->notes.size() == 3, "note.split: undo");
  pick(0); run("note.copy"); run("note.paste"); check(p->notes.size() == 4, "note.copy and paste"); A->undo(); r.settle();
  p->selectAll(true); run("note.cut"); check(p->notes.empty(), "note.cut"); A->undo(); r.settle(); check(p->notes.size() == 3, "note.cut: undo");
  p->selectAll(true); run("note.chop"); check(p->notes.size() > 3, "note.chop"); p->selectAll(true); run("note.glue"); check(p->notes.size() == 3, "note.glue: whole again");
  const double sn = p->snap; run("note.snap"); check(p->snap <= 0, "note.snap off"); run("note.snap"); check(is(p->snap, sn), "note.snap on: the grid it had");
  run("note.stepIn"); check(p->stepIn(), "note.stepIn"); run("note.stepIn"); check(!p->stepIn(), "note.stepIn off");
  r.editor(false);
  for (const char* id : {"note.up", "note.legato", "note.split"}) { const size_t k = S()->history().undoSteps().size(); run(id); check(S()->history().undoSteps().size() == k, std::string(id) + " without the editor changes nothing"); }

  // the Chords window, closed with all windows, is really gone (it was a crash)
  run("note.chords"); r.editor(true); run("note.chords"); run("view.closeWindows"); r.settle(); run("chord.track"); r.settle();
  check(p->chordsWindow() != nullptr, "view.closeWindows, then the Chords window opens again"); run("view.closeWindows"); r.editor(false);

  // no command of the sets falls over without a song or a selection
  A->select({}, false);
  A->setRange({});
  std::set<std::string> ids;
  for (const ease::KeySet& s : ease::keySets()) for (auto& l : ease::keySetLines(s.id, false)) if (!l.id.empty()) ids.insert(l.id);
  for (const std::string& id : ids) {
    static const std::set<std::string> skip = {"app.quit", "file.export", "file.open", "file.saveAs", "project.save", "project.saveCopy", "project.close", "file.start", "project.exportMidi", "file.importMidi"};
    if (skip.count(id)) continue;
    R.run(id);
    r.frame();
    for (int i = 0; i < 6 && r.app->ui().topLayer(); ++i) r.app->ui().closeLayer(r.app->ui().topLayer());
  }
  if (A->playing()) A->stop();
  check(true, "Functions: all " + std::to_string(ids.size()) + " commands of the sets run with nothing selected");
}

// ---------------------------------------------------------------------------------------------------- Settings, the window, typing

void testChoice(const std::string& dir, const std::string& out) {
  {
    Rig r(dir, out);
    r.open();
    frame::Registry& R = r.R();
    R.run("app.settings");
    r.settle();
    if (View* p = r.inLayers("Page: Help and updates")) r.click(p);
    r.shot("settings");
    R.run("help.shortcuts");
    r.settle();
    r.shot("window-fortuan");
    View* b = r.inLayers("Fortuan  ▾");
    check(b != nullptr, "Window: the choice stands at the top");
    if (!b) return;
    r.click(b);
    r.shot("window-menu");
    View* row = r.inLayers("Logic Pro");
    check(row != nullptr, "Window: a click lists the DAWs");
    if (!row) return;
    r.click(row);
    r.settle();
    r.shot("window-logic");
    check(ease::keySetNow(*r.app) == "logic" && r.inLayers("Logic Pro  ▾"), "Window: Logic Pro is on and the list shows its keys");
    auto* find = static_cast<ui::TextField*>(r.inLayers("Find a shortcut or a key"));
    if (find) {
      find->setValue(R.quiet.empty() ? "" : R.quiet[0].what);
      if (find->onChange) find->onChange(find->value());
      r.settle();
      check(r.inLayers("In Logic Pro, not in Fortuan") != nullptr, "Window: a key without a function here is found and says so");
    }
    // typing stays typing, whatever the set does with letters
    int hits = 0;
    if (find) {
      for (const ease::KeySet& s : ease::keySets()) {
        r.set(s.id);
        r.settle();
        find = static_cast<ui::TextField*>(r.inLayers("Find a shortcut or a key"));
        if (!find) { ++hits; break; }
        find->focus();
        const auto tool = r.A()->tool;
        const size_t steps = r.A()->song()->history().undoSteps().size();
        for (Key k : {Key::A, Key::B, Key::C, Key::D, Key::E, Key::F, Key::G, Key::K, Key::L, Key::M, Key::P, Key::Q, Key::R, Key::S, Key::T, Key::X, Key::Z, Key::Num1, Key::Num5, Key::Space, Key::Comma, Key::Pad1, Key::PadPlus, Key::PadStar})
          r.app->key(event(k, 0));
        if (r.A()->playing() || r.A()->tool != tool || r.A()->song()->history().undoSteps().size() != steps || r.app->ui().focused() != find) { ++hits; std::printf("     typing did something in %s\n", s.name); }
      }
    }
    check(!hits, "Typing: letters, digits and the number pad in a text field stay text in every set");
    while (r.app->ui().topLayer()) r.app->ui().closeLayer(r.app->ui().topLayer());
    r.set("fl");
  }
  Rig r(dir, out);
  r.open();
  check(ease::keySetNow(*r.app) == "fl" && r.R().keyText("view.mixer") == frame::Registry::shortcutText(Key::F9, 0), "Start: the set is on again after a restart");
  r.A()->focus();
  r.key(Key::Q, kPrimary);
  check(kPrimary == kCmd || r.host.quits == 0, "FL Studio: Ctrl+Q never quits on Windows");
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "keysets-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[++i];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out);
  out = fs::absolute(out).string();
  {
    Rig r(out + "/state", out);
    r.open();
    testTables(r);
    testSwitch(r);
    testFunctions(r);
  }
  testPresses(out + "/state-press", out);
  testChoice(out + "/state-choice", out);
  std::printf("%s (%d checks)\n", gFails ? "FAILED" : "PASS", gChecks);
  return gFails ? 1 : 0;
}
