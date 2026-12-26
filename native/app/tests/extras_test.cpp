// Fortuan Native: device extras in the whole app (own presets, track effects on / off, effect and device area menus).
//   fortuan_native_extras_test --out DIR [--engine SECONDS]      (exit 0 = every check passed)
// --engine (FN_ENGINE builds): with 421Thalamus, the Pro EQ's part plays that long and its live spectrum must show the note.
// Real pointer events on the app with a song open; what is kept is read back from the song and from a second start.
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "pianoroll/piano_roll.h"
#include "arrange/frame_bars.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "core/ui/widgets.h"
#include "devices/inst_pics.h"
#include "devices/note_lengths.h"
#include "devices/dev_mods.h"
#include "devices/dock.h"
#include "devices/quick_add.h"
#include "mixer/cables.h"
#include "mixer/mixer.h"
#include "devices/duck.h"
#include "devices/pic_controls.h"
#include "frame/frame.h"
#include "song/knobs.h"
#include "song/vector_map.h"
#include "song/tide_mod.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "scene.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
const char* const kMap = "Map: let an LFO, envelope or sidechain move this device's knobs";
int gFails = 0, gChecks = 0;
double gEngine = 0;  // seconds of playing with 421Thalamus
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
SkRect panelOf(const dev::DevicesDock* d) {  // from the first floating device to the last, window points
  SkRect r = SkRect::MakeEmpty();
  d->eachCard([&](const SkRect& k, float, bool) { r.join(k); });
  const SkRect at = d->winRect();
  const float s = d->winScale();
  return SkRect::MakeXYWH(at.left() + r.left() * s, at.top() + r.top() * s, r.width() * s, r.height() * s);
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

const char* kSong = R"({"bpm":120,"master":0,"tracks":[
 {"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],
  "fx":[{"id":"f1","type":"filter","on":true,"p":{"freq":800,"q":1}},{"id":"f2","type":"chorus","on":false,"p":{}}]},
 {"id":"tb","name":"Bass","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],
  "fx":[{"id":"g1","type":"filter","on":true,"p":{"freq":3000,"q":1}}]}
]})";

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const int W, H = 900;
  App(const std::string& o, const std::string& file, int width = 1500) : out(o), W(width) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    if (const char* e = std::getenv("FN_TEST_SCALE")) scale = std::max(1.f, (float)std::atof(e));  // pictures as a Retina screen shows them; the pixel checks count points
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)(W * scale), (int)(H * scale), SkColorSpace::MakeSRGB()));
    settle(0.2);
    if (const char* t = std::getenv("FN_TEST_THEME")) app->frame().prefs.set("look.theme", frame::Json(std::string(t)));  // for the eye
    check(app->openSong(file), "the app opens the song");
    app->showArrangement(true);
    app->showDevices(true);
    app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);  // the panel beside the song has its test in browser_test
    settle(0.4);
  }
  void glass() { app->frame().prefs.set("look.theme", frame::Json(std::string("classic"))); settle(0.3); }  // the flat look, the default, has no glass and no soft shadow
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++frames;
    app->draw(surf->getCanvas(), (int)(W * scale), (int)(H * scale), scale, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  float scale = 1;
  long frames = 0;
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  dev::DevicesDock* dock() { return app->devicesDock(); }
  void click(SkPoint p, int button = 0) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    app->pointer({PointerEvent::Down, p.x(), p.y(), button, 1, 0});
    app->pointer({PointerEvent::Up, p.x(), p.y(), button, 1, 0});
    settle(0.25);
  }
  Value fx(int track) { return song()->value().get("tracks").at((size_t)track).get("fx"); }
  Value param(int track, int slot, const char* key) { return fx(track).at((size_t)slot).get("p").get(key); }
  // right click on the title edge of a device
  void deviceMenu(const std::string& id) {
    SkRect r = dock()->chain()->panel(id)->winRect();
    click({r.left() + 8, r.bottom() - 12}, 1);
  }
  // a menu entry or button in the open layers (menus, dialogs), newest layer first
  ui::View* find(const std::string& label) {
    std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
      if (v->hidden()) return nullptr;
      if (v->describe() == label) return v;
      for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
      return nullptr;
    };
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = go(L[i])) return r;
    return nullptr;
  }
  bool pick(const std::string& label) {  // with the mouse
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" open\n", label.c_str()); return false; }
    SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    return true;
  }
  void type(const std::string& t) { app->key({true, false, Key::A, kPrimary}); app->text({t}); settle(0.1); }
  void part(dev::TrackStrip::Part p) {
    SkRect s = dock()->strip()->winRect(), r = dock()->strip()->rect(p);
    click({s.left() + r.centerX(), s.top() + r.centerY()});
  }
};
// lets the app run for s seconds; with the real engine in real time, its sound has to be made
void run(App& a, double s) {
  for (double t = 0; t < s; t += 1 / 60.0) {
    a.frame();
    if (gEngine > 0) std::this_thread::sleep_for(std::chrono::milliseconds(16));
  }
}
// a song file made from its text
void seed(const std::string& json, const std::string& file) {
  song::Song s;
  Value v;
  std::string err;
  fm::json::read(json, v, err);
  check(s.openValue(v, "Extras") && s.save(file, err), "the test song saves " + err);
}

#include "note_length_checks.h"

// Step FX and Tape Stop: their steps are clicked on the picture and go to the song (p.steps, what the engines play)
void testFxSteps(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[{"id":"sf","type":"ftsf","on":true,"p":{}},{"id":"ts","type":"tstop","on":true,"p":{}}]}]})",
       out + "/steps0.421");
  App a(out, out + "/steps0.421", 2400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  auto click = [&](dev::PictureView* G, float x, float y) {
    const SkRect w = G->winRect();
    const SkPoint p{w.left() + x * w.width() / G->bounds().width(), w.top() + y * w.height() / G->bounds().height()};
    a.app->pointer({PointerEvent::Move, p.x(), p.y()});
    a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0});
    a.settle(0.3);
  };
  auto* F = a.dock()->chain()->panel("sf")->picture();
  check(a.param(0, 0, "steps").size() == 0 && F->handles().empty(), "Step FX: a song saved without steps opens without them");
  const float cw = (F->bounds().width() - 10 - 56) / 16, rh = (F->bounds().height() - 12 - 26) / 4;
  click(F, 56 + 4.5f * cw, 26 + 1.5f * rh);
  check(a.param(0, 0, "steps").size() == 16 && a.param(0, 0, "steps").at(4).get("t").num() == 2, "Step FX: a click in the second row makes the step play backwards, and the song has it");
  F = a.dock()->chain()->panel("sf")->picture();
  {
    const SkRect w = F->winRect();
    const float x = w.left() + (56 + 4.5f * cw) * w.width() / F->bounds().width(), ky = w.height() / F->bounds().height();
    const float y = w.top() + (26 + 1.5f * rh + rh * .3f) * ky;
    a.app->pointer({PointerEvent::Move, x, y});
    a.app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
    a.app->pointer({PointerEvent::Move, x, y - rh * .15f * ky, 0, 1, 0});
    a.app->pointer({PointerEvent::Move, x, y - rh * .3f * ky, 0, 1, 0});
    a.app->pointer({PointerEvent::Up, x, y - rh * .3f * ky, 0, 1, 0});
    a.settle(0.3);
    const fm::Value q = a.param(0, 0, "steps").at(4);
    check(q.get("t").num() == 2 && q.get("a").num() > .75, "Step FX: pulled inside its bar, the step gets more of its effect and stays on: " + fm::json::toText(q));
  }
  F = a.dock()->chain()->panel("sf")->picture();
  click(F, 56 + 4.5f * cw, 26 + 1.5f * rh + rh * .3f);
  check(a.param(0, 0, "steps").at(4).get("t").num() == 0, "Step FX: a second click on the step takes the effect away");
  auto* T = a.dock()->chain()->panel("ts")->picture();
  click(T, 10 + (T->bounds().width() - 20) / 16 * 2.5f, T->bounds().height() - 15);
  check(a.param(0, 1, "steps").size() == 16 && a.param(0, 1, "steps").at(2).num() == 1 && a.param(0, 1, "steps").at(3).num() == 0, "Tape Stop: a click on the third step lights it in the song");
  a.png("fx-steps.png");
}

// Chord's notes are clicked on its picture and go to the song (p.notes, what the engine plays); the Tape delay's
// ping-pong from an older song shows as it plays
void testChordKeys(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[{"id":"ch","type":"chord","on":true,"p":{"strum":0,"vel":85}},{"id":"td","type":"tdelay","on":true,"p":{"time":0.3,"sync":"1/8","ping":"0"}},{"id":"pc","type":"pcorr","on":true,"p":{"speed":40,"amount":80,"key":0,"scaleN":"major"}}]}]})",
       out + "/chord0.421");
  App a(out, out + "/chord0.421", 2400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  a.dock()->chain()->panel("inst")->showParams(false);  // room for the effect
  a.settle(.6);
  auto click = [&](dev::PictureView* G, float x, float y) {
    const SkRect w = G->winRect();
    const SkPoint p{w.left() + x * w.width() / G->bounds().width(), w.top() + y * w.height() / G->bounds().height()};
    a.app->pointer({PointerEvent::Move, p.x(), p.y()});
    a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0});
    a.settle(0.3);
  };
  auto* C = a.dock()->chain()->panel("ch")->picture();
  check(a.param(0, 0, "notes").size() == 0, "Chord: a song saved without notes opens without them");
  const float cw = (C->bounds().width() - 10 - 34) / 12, rh = (C->bounds().height() - 12 - 28) / 3;
  click(C, 34 + .5f * cw, 28 + 1.5f * rh);
  C = a.dock()->chain()->panel("ch")->picture();
  click(C, 34 + 3.5f * cw, 28 + 1.5f * rh);
  C = a.dock()->chain()->panel("ch")->picture();
  click(C, 34 + 7.5f * cw, 28 + 1.5f * rh);
  const fm::Value n = a.param(0, 0, "notes");
  check(n.size() == 3 && n.at(0).num() == 0 && n.at(1).num() == 3 && n.at(2).num() == 7, "Chord: three clicks on the picture's keys make a minor chord in the song");
  C = a.dock()->chain()->panel("ch")->picture();
  click(C, 34 + 3.5f * cw, 28 + 1.5f * rh);
  check(a.param(0, 0, "notes").size() == 2, "Chord: a second click on a key takes its note out");
  check(a.param(0, 1, "ping").isStr() && a.param(0, 1, "sync").str() == "1/8", "Tape delay: opening an older song changes nothing in it");
  a.png("fx-chord.png");
  // Pitch Correction: a press on its row of notes is a click there, one above it takes the nearest grab point along
  auto* T = a.dock()->chain()->panel("pc")->picture();
  check(a.param(0, 2, "cus").isNull() && a.param(0, 2, "mask").isNull(), "Pitch Correction: a song without own notes opens without them");
  click(T, 10 + 1.5f * (T->bounds().width() - 18) / 12, T->bounds().height() - 17);
  const fm::Value own = a.param(0, 2, "mask");
  check(a.param(0, 2, "cus").isBool() && a.param(0, 2, "cus").boolean() && own.size() == 12 && own.at(0).boolean() && own.at(1).boolean() && !own.at(3).boolean() && own.at(4).boolean(),
        "Pitch Correction: a click on C sharp adds it to C major in the song");
  check(a.param(0, 2, "speed").num() == 40, "Pitch Correction: that click moves no dial");
}

// Keystone in the real app: the song's key, a click on a note of its picture and a track picked from its list reach the scene
// (p.kp, p.tl: the notes the reverb keeps), and an effect added in the Mixer is as whole as one added in the dock
void testKeystone(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"prKey":{"root":4,"scale":"major"},"tracks":[{"id":"ta","name":"Pad","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[{"id":"ks","type":"kstone","on":true,"p":{"kv":1,"src":"song"}}]},
       {"id":"tb","name":"Ghost chords","kind":"inst","color":"#5fd08a","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"fx":[],"clips":[{"id":"c1","start":0,"len":4,"off":0,"notes":[{"id":"n1","p":60,"s":0,"l":4,"v":0.8}]}]}]})",
       out + "/keystone0.421");
  App a(out, out + "/keystone0.421", 2400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  auto sent = [&](const char* k) { return fm::scene::build(a.song()->value()).get("nodes").at(0).get("fx").at(0).get("p").get(k); };
  auto click = [&](SkPoint p) {
    a.app->pointer({PointerEvent::Move, p.x(), p.y()});
    a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0});
    a.settle(0.4);
  };
  check(sent("kp").num() == 2906, "Keystone: the scene has the song's key (E major)");
  const int loads = (int)a.app->arrangement()->stats.loads;
  a.app->arrangement()->pianoRoll()->onKey(9, "minor");
  a.settle(0.4);
  check(sent("kp").num() == 2741 && (int)a.app->arrangement()->stats.loads > loads, "Keystone: another key for the song goes to the engine at once (A minor)");
  a.png("fx-keystone.png");
  auto* K = a.dock()->chain()->panel("ks")->picture();
  const SkRect w = K->winRect();
  const float sx = w.width() / K->bounds().width(), sy = w.height() / K->bounds().height();
  const size_t steps = a.song()->history().undoSteps().size();
  click({w.left() + (12 + 2.5f * (K->bounds().width() - 24) / 12) * sx, w.top() + (K->bounds().height() - 15) * sy});
  check(a.param(0, 0, "src").str() == "scale" && a.param(0, 0, "root").str() == "2" && a.param(0, 0, "scale").str() == "minor" && sent("kp").num() == 1717, "Keystone: a click on D in its picture keeps D minor");
  check(a.song()->history().undoSteps().size() == steps + 1, "Keystone: that click is one step to undo");
  a.png("fx-keystone-own.png");
  // the Mixer's "+ Add" list: the LFO Shaper needs its curve to do anything
  auto* A = a.app->arrangement();
  if (A->mixer()->hidden()) A->toggleMixer();
  a.settle(0.4);
  A->mixer()->openAddEffect(1, {500, 200});
  a.settle(0.3);
  ui::View* tile = nullptr;
  std::function<void(ui::View*)> find = [&](ui::View* v) { if (v->tip == "LFO Shaper") tile = v; for (auto& k : v->children()) find(k.get()); };
  if (A->mixer()->lastLayer) find(A->mixer()->lastLayer);
  check(tile != nullptr, "the Mixer's add list has the LFO Shaper");
  if (tile) click({tile->winRect().centerX(), tile->winRect().centerY()});
  check(a.param(1, 0, "pts").size() == 17, "an LFO Shaper added in the Mixer starts with its curve, as one added in the dock");
}

// Volume Shaper in the real app: its Start, the note it starts from and its bands are clicked, reach the scene, and the mark
// of the song's place runs over the curve without drawing the picture again
void testVolumeShaper(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Bass","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[{"id":"vs","type":"ftvs","on":true,"p":{"cyc":"1/4","pts":[{"x":0,"y":0,"c":-0.35},{"x":0.5,"y":1,"c":0},{"x":1,"y":1,"c":0}]}}]},
       {"id":"tk","name":"Kick 909","kind":"inst","color":"#5fd08a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"fx":[],"clips":[{"id":"c1","start":0,"len":4,"off":0,"notes":[{"id":"n1","p":36,"s":0,"l":0.5,"v":0.8},{"id":"n2","p":48,"s":1.5,"l":0.5,"v":0.8},{"id":"n3","p":36,"s":3,"l":0.5,"v":0.8}]}]},
       {"id":"td","name":"Pad","kind":"inst","color":"#d08a5f","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"fx":[],"clips":[{"id":"c2","start":0,"len":4,"off":0,"notes":[{"id":"n4","p":60,"s":2,"l":1,"v":0.8}]}]}]})",
       out + "/volshape.421");
  App a(out, out + "/volshape.421", 1500);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  a.dock()->chain()->panel("inst")->showParams(false);  // room for the effect
  a.settle(.6);
  auto sent = [&](const char* k) { return fm::scene::build(a.song()->value()).get("nodes").at(0).get("fx").at(0).get("p").get(k); };
  auto beats = [&] { std::string o; const Value t = sent("tb"); for (size_t i = 0; i < t.size(); ++i) { char b[24]; std::snprintf(b, sizeof b, "%g;", t.at(i).num()); o += b; } return o; };
  auto panel = [&] { return a.dock()->chain()->panel("vs"); };
  auto strip = [&](const std::string& what) {  // a click on "Start: Notes"
    ui::View* at = nullptr;
    SkPoint p{0, 0};
    std::function<void(ui::View*)> go = [&](ui::View* v) {
      if (v->describe() == "choice " + what.substr(0, what.find(':')))
        for (float x = 2; x < v->bounds().width(); x += 3) if (v->hintAt({x, v->bounds().height() - 8}) == what) { at = v; p = {x + 4, v->bounds().height() - 8}; break; }
      for (auto& k : v->children()) go(k.get());
    };
    go(panel());
    if (!at) { std::printf("     no %s\n", what.c_str()); return false; }
    const SkRect w = at->winRect();
    a.click({w.left() + p.x() * w.width() / at->bounds().width(), w.top() + p.y() * w.height() / at->bounds().height()});
    return true;
  };
  auto button = [&](const std::string& text) {  // the button that says this
    ui::View* at = nullptr;
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (!v->hidden() && v->describe() == text) at = v; for (auto& k : v->children()) go(k.get()); };
    go(panel());
    if (!at) { std::printf("     no button %s\n", text.c_str()); return false; }
    a.click({at->winRect().centerX(), at->winRect().centerY()});
    return true;
  };
  a.png("fx-volshape.png");
  check(!a.param(0, 0, "trig").isStr() && beats().empty(), "Volume Shaper: opening an older song changes nothing in it");
  const size_t steps = a.song()->history().undoSteps().size();
  bool ok = strip("Start: Notes");
  check(ok && a.param(0, 0, "trig").str() == "note" && a.param(0, 0, "src").str() == "tk" && beats() == "0;1.5;3;", "Volume Shaper: Start on Notes takes the kick by itself, and the engine gets its beats: " + beats());
  check(a.song()->history().undoSteps().size() == steps + 1, "Volume Shaper: that is one step to undo");
  a.png("fx-volshape-notes.png");
  ok = button("Note: Every note") && a.pick("C2");
  check(ok && a.param(0, 0, "nf").str() == "48" && beats() == "1.5;", "Volume Shaper: it can start from one note only: " + beats());
  ok = button("Sidechain: Kick 909") && a.pick("Pad");
  check(ok && a.param(0, 0, "src").str() == "td" && a.param(0, 0, "nf").str().empty() && beats() == "2;", "Volume Shaper: another track from its list, with all of its notes: " + beats());
  {
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle(0.4);
    check(a.param(0, 0, "src").str() == "tk" && beats() == "1.5;", "Volume Shaper: undo brings the track back: " + beats());
  }
  check(strip("Start: Hits") && a.param(0, 0, "sc").get("src").str() == "tk", "Volume Shaper: Start on Hits listens to that track");
  a.png("fx-volshape-hits.png");
  check(strip("Start: Bar lines") && a.param(0, 0, "src0").str() == "tk" && !a.param(0, 0, "sc").isObj(), "Volume Shaper: back on the bar lines it stops listening and keeps the track in mind");
  check(strip("Bands: 3") && a.param(0, 0, "bnd").str() == "3", "Volume Shaper: three bands");
  auto* P = panel()->picture();
  const SkRect w = P->winRect();
  const float kx = w.width() / P->bounds().width(), ky = w.height() / P->bounds().height();
  a.click({w.left() + (10 + (P->bounds().width() - 20) * .55f) * kx, w.top() + (P->bounds().height() - 18) * ky});
  check(a.param(0, 0, "bs").str() == "110", "Volume Shaper: a click on Mid under the curve lets it follow too: " + std::string(a.param(0, 0, "bs").str()));
  a.png("fx-volshape-bands.png");
  // the song's place: a mark over the still picture
  const int still0 = P->stillPaints();
  a.app->arrangement()->locate(.25);
  a.settle(.2);
  const int still1 = P->stillPaints(), moved = P->movePaints;
  for (int i = 1; i <= 10; ++i) { a.app->arrangement()->locate(.25 + i * .05); a.settle(.1); }
  check(P->place() > .7 && P->place() < .8 && P->movePaints >= moved + 8 && P->stillPaints() == still1 && still1 <= still0 + 2, "Volume Shaper: the song's place moves over the curve, the picture under it is drawn once: " + std::to_string(P->place()) + ", " + std::to_string(P->movePaints - moved) + " marks, " + std::to_string(P->stillPaints() - still0) + " pictures");
  a.png("fx-volshape-place.png");
}

// the LFO Shaper's curve is drawn on its picture and goes to the song (p.pts, what the engine plays)
void testShaperCurve(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[{"id":"sh","type":"shaper","on":true,"p":{}}]}]})",
       out + "/shaper0.421");
  App a(out, out + "/shaper0.421", 1400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  auto* G = a.dock()->chain()->panel("sh")->picture();
  const SkRect w = G->winRect();
  const float kx = w.width() / G->bounds().width(), ky = w.height() / G->bounds().height();
  auto at = [&](float x, float y) { return SkPoint{w.left() + x * kx, w.top() + y * ky}; };
  auto pts = [&] { return a.param(0, 0, "pts"); };
  check(G->handles().empty() && pts().size() == 0, "LFO Shaper: a song saved without a curve opens without one");
  const SkPoint mid = at(G->bounds().width() / 2, 60);
  a.app->pointer({PointerEvent::Move, mid.x(), mid.y()});
  a.app->pointer({PointerEvent::Down, mid.x(), mid.y(), 0, 2, 0});
  a.app->pointer({PointerEvent::Up, mid.x(), mid.y(), 0, 2, 0});
  a.settle(0.3);
  check(pts().size() == 3 && G->handles().size() >= 3, "LFO Shaper: a double-click starts a curve, and the song has it");
  SkPoint dot{0, 0};
  for (auto& h : G->handles()) if (h.id == "p1") dot = at(h.x, h.y);
  const double y0 = pts().at(1).get("y").num();
  a.app->pointer({PointerEvent::Move, dot.x(), dot.y()});
  a.app->pointer({PointerEvent::Down, dot.x(), dot.y(), 0, 1, 0});
  for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, dot.x(), dot.y() + 40 * ky * i / 5, 0, 1, 0}); a.frame(); }
  check(pts().at(1).get("y").num() == y0, "LFO Shaper: while a point is held only the picture follows");
  a.app->pointer({PointerEvent::Up, dot.x(), dot.y() + 40 * ky, 0, 1, 0});
  a.settle(0.3);
  check(dot.x() > 0 && pts().at(1).get("y").num() < y0 - .1, "LFO Shaper: a point dragged down lowers the curve in the song once it is let go");
  a.png("shaper-curve.png");
}

// the row of tools beside a drawn picture: a click on its sign and the same name in the picture's right-click menu change the
// whole curve or row of steps in the song, each with one step to undo; Tape Stop's Trigger
void testPicTools(const std::string& out) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[
       {"id":"ar","type":"arp","on":true,"p":{"steps":[{"v":0.5,"tr":12},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0},{"v":1,"tr":0}]}},
       {"id":"sq","type":"nseq","on":true,"p":{"n1":7,"n2":0,"n3":0,"n4":0,"n5":0,"n6":0,"n7":0,"n8":0,"steps":8}},
       {"id":"sh","type":"shaper","on":true,"p":{"pts":[{"x":0,"y":0.25,"c":0.5},{"x":0.25,"y":1,"c":0},{"x":1,"y":0.25,"c":0}]}},
       {"id":"ts","type":"tstop","on":true,"p":{"steps":[1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]}}]}]})",
       out + "/tools0.421");
  App a(out, out + "/tools0.421", 3400);  // wide enough for all four
  a.app->arrangement()->selectTrack(0);
  a.settle();
  a.dock()->chain()->panel("inst")->showParams(false);  // room for the effect
  a.settle(.6);
  auto tool = [&](const char* dev, const std::string& name) {  // a click on the sign whose hint starts with this name
    ui::View* at = nullptr;
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (!v->hidden() && v->describe() == "picture tools") at = v; for (auto& k : v->children()) go(k.get()); };
    go(a.dock()->chain()->panel(dev));
    if (!at) { std::printf("     no tools in %s\n", dev); return false; }
    for (float x = 3; x < at->bounds().width(); x += 4)
      if (at->hintAt({x, 11}).rfind(name + ":", 0) == 0) {
        const SkRect w = at->winRect();
        a.click({w.left() + (x + 6) * w.width() / at->bounds().width(), w.centerY()});
        return true;
      }
    std::printf("     no tool %s in %s\n", name.c_str(), dev);
    return false;
  };
  auto undos = [&] { return a.song()->history().undoSteps().size(); };
  auto undo = [&] { a.song()->undo(); a.app->arrangement()->edited(true); a.settle(.4); };
  auto pts = [&](size_t i, const char* k) { return a.param(0, 2, "pts").at(i).get(k).num(); };
  a.png("fx-tools.png");
  size_t n = undos();
  check(tool("sh", "Invert") && std::fabs(pts(0, "y") - .75) < 1e-9 && pts(1, "y") == 0 && undos() == n + 1, "LFO Shaper: a click on Invert turns the song's curve upside down, one step to undo");
  undo();
  check(pts(0, "y") == .25 && a.dock()->chain()->panel("sh")->picture()->handles().size() >= 3, "LFO Shaper: undo brings it back");
  n = undos();
  auto* P = a.dock()->chain()->panel("sh")->picture();
  a.click({P->winRect().centerX(), P->winRect().centerY()}, 1);
  check(a.find("Invert") && a.find("Reverse") && a.find("Double") && a.find("Flat") && a.find("Random"), "LFO Shaper: a right-click on the picture lists the same tools by name");
  a.png("fx-tools-menu.png");
  check(a.pick("Reverse") && a.param(0, 2, "pts").size() == 3 && pts(1, "x") == .75 && pts(1, "c") == -.5 && undos() == n + 1, "LFO Shaper: Reverse from that menu");
  n = undos();
  check(tool("ts", "Later") && a.param(0, 3, "steps").at(0).num() == 0 && a.param(0, 3, "steps").at(1).num() == 1 && undos() == n + 1, "Tape Stop: Later moves its step on");
  check(tool("ar", "Later") && a.param(0, 0, "steps").at(1).get("tr").num() == 12 && a.param(0, 0, "steps").at(0).get("tr").num() == 0 && undos() == n + 2, "Arpeggiator: Later moves its steps, one step to undo");
  check(tool("sq", "Earlier") && a.param(0, 1, "n8").num() == 7 && a.param(0, 1, "n1").num() == 0 && undos() == n + 3, "Step Sequencer: Earlier moves its row, one step to undo");
  undo();
  check(a.param(0, 1, "n1").num() == 7 && a.param(0, 1, "n8").num() == 0, "Step Sequencer: undo brings the whole row back");
  // Trigger: the effect goes on for as long as the button is lit, whatever the steps do
  ui::View* trig = nullptr;
  std::function<void(ui::View*)> go = [&](ui::View* v) { if (!v->hidden() && v->describe() == "Trigger") trig = v; for (auto& k : v->children()) go(k.get()); };
  go(a.dock()->chain()->panel("ts"));
  check(trig != nullptr, "Tape Stop has its Trigger");
  if (trig) {
    auto sent = [&] { const Value fx = fm::scene::build(a.song()->value()).get("nodes").at(0).get("fx"); for (size_t i = 0; i < fx.size(); ++i) if (fx.at(i).get("type").str() == "tstop") return fx.at(i).get("p").get("hold"); return Value(); };
    a.click({trig->winRect().centerX(), trig->winRect().centerY()});
    check(a.param(0, 3, "hold").isBool() && a.param(0, 3, "hold").boolean() && sent().isBool() && sent().boolean(), "Tape Stop: Trigger holds the effect on, and the engine hears of it");
    a.click({trig->winRect().centerX(), trig->winRect().centerY()});
    check(!a.param(0, 3, "hold").boolean(), "Tape Stop: a second click lets go");
  }
}

// the picture button's menu: Hover reveal and On the picture
void testPictureControls(const std::string& out) {
  std::string err;
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  std::string fx;
  for (auto* t : {"comp", "eq", "gate", "reverb", "measure"}) fx += std::string(fx.empty() ? "" : ",") + R"({"id":")" + t + R"(","type":")" + t + R"(","on":true,"p":{}})";
  const std::string head = R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[)";
  seed(head + fx + "]}]}", out + "/pic0.421");
  {
    App a(out, out + "/pic0.421", 3400);  // wide enough for all five devices
    auto* D = a.dock();
    a.app->arrangement()->selectTrack(0);
    a.settle();
    auto P = [&](const char* id) { return D->chain()->panel(id); };
    auto C = [&](const char* id) { return P(id)->picControls(); };
    auto spot = [&](const char* id, const std::string& what) {
      const SkRect w = C(id)->winRect();
      for (auto& s : C(id)->spots()) if (s.what == what) return s.r.makeOffset(w.left(), w.top());
      return SkRect::MakeEmpty();
    };
    auto twin = [&](const char* id, bool right) {
      std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
        if (v->hidden()) return nullptr;
        if (v->describe() == "twin button") return v;
        for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
        return nullptr;
      };
      const SkRect r = go(P(id))->winRect();
      return SkPoint{right ? r.right() - 8 : r.left() + 8, r.centerY()};
    };
    auto to = [&](SkPoint p) { a.app->pointer({PointerEvent::Move, p.x(), p.y()}); };
    auto par = [&](int slot, const char* k) { return a.param(0, slot, k).num(); };
    check(C("comp")->hidden() && C("eq")->hidden(), "with the parameters shown the pictures stay as they are");
    for (auto* id : {"comp", "eq", "gate", "reverb"}) a.click(twin(id, true));
    to({5, 5});
    a.settle(0.8);
    check(!C("comp")->hidden() && C("comp")->spots().empty() && !C("comp")->onPicture(), "parameters hidden: a clean picture (Hover reveal)");
    check(C("eq")->onPicture() && !spot("eq", "more").isEmpty(), "the Pro EQ starts with On the picture");
    a.png("pic-rest.png");
    const long rest = a.frames;
    a.settle(1);
    check(a.frames - rest <= 1, "at rest it draws nothing: " + std::to_string(a.frames - rest));
    to(P("comp")->picture()->winRect().center());
    a.settle(0.4);
    a.png("pic-hover.png");
    const SkRect th = spot("comp", "threshold");
    check(C("comp")->open() && !th.isEmpty(), "the mouse over the device brings up the controls");
    const double t0 = P("comp")->dial("threshold")->value();
    auto drag = [&](SkRect r, float dy) {
      const SkPoint c = r.center();
      to(c);
      a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 1, 0});
      for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, c.x(), c.y() + dy * i / 5}); a.frame(); }
      a.app->pointer({PointerEvent::Up, c.x(), c.y() + dy, 0, 1, 0});
      a.settle(0.6);
    };
    drag(th, -30);
    check(std::fabs(P("comp")->dial("threshold")->value() - t0 - 0.2) < 0.01 && std::fabs(par(0, "threshold") - P("comp")->state().v.at("threshold")) < 1e-6, "a drag on one turns the knob in the song");
    a.song()->undo(); a.app->arrangement()->edited(true); a.settle(0.6);
    check(std::fabs(P("comp")->dial("threshold")->value() - t0) < 0.001, "one Undo takes it back");
    to(P("comp")->picture()->winRect().center());
    a.settle(0.3);
    const SkRect pg = spot("comp", "page");
    a.click({pg.right() - 10, pg.centerY()});
    // (the Compressor's picture is wide enough for all its controls on one page; then Gain is there at once)
    check((pg.isEmpty() ? !spot("comp", "threshold").isEmpty() : spot("comp", "threshold").isEmpty()) && !spot("comp", "og").isEmpty(), "the next page of controls, or all of them on one");
    a.png("pic-page2.png");
    drag(spot("comp", "og"), -15);
    check(P("comp")->gain()->db() > 2, "Gain turns as well");
    to({5, 5});
    a.settle(0.8);
    check(!C("comp")->open(), "the mouse goes away, so do the controls");
    // a choice, its menu open outside the device
    to(P("gate")->picture()->winRect().center());
    a.settle(0.3);
    for (int i = 0; i < 4 && spot("gate", "c:mode").isEmpty(); ++i) { const SkRect pg = spot("gate", "page"); a.click({pg.right() - 10, pg.centerY()}); }
    a.click(spot("gate", "c:mode").center());
    a.settle(0.8);
    a.png("pic-choice.png");
    check(C("gate")->open(), "a list of its own keeps the controls open");
    const auto& opts = P("gate")->def().choice("mode")->opts;
    a.pick(opts.back().second);
    check(a.param(0, 2, "mode").str() == opts.back().first, "the choice is in the song");
    // the menu
    a.click(twin("comp", true), 1);
    a.png("pic-menu.png");
    const size_t undo = a.song()->history().undoSteps().size();
    check(a.pick("On the picture"), "right click on the button, On the picture");
    to({5, 5});
    a.settle(0.8);
    a.png("pic-on.png");
    check(C("comp")->onPicture() && !spot("comp", "threshold").isEmpty() && !spot("comp", "ratio").isEmpty() && spot("comp", "rms").isEmpty(), "the knobs with a place are on the picture without the mouse, the others not");
    check(a.song()->history().undoSteps().size() == undo, "it is no undo step");
    a.click(spot("comp", "more").center());
    a.settle(0.3);
    a.png("pic-more.png");
    check(!spot("comp", "rms").isEmpty(), "More shows the others");
    a.click(spot("comp", "more").center());
    drag(spot("comp", "ratio"), -30);
    check(par(0, "ratio") > 4.2, "a chip turns its knob");
    // the EQ: the band's chips follow its dot
    auto* E = P("eq")->picture();
    E->addBand(200, 0);
    a.settle(0.5);
    const SkRect f0 = spot("eq", "band.f");
    check(!f0.isEmpty(), "the picked band's Freq, Gain and Q stand beside its dot");
    drag(f0, -45);
    const SkRect f1 = spot("eq", "band.f");
    check(P("eq")->state().bands.back().f > 500 && f1.left() > f0.left() + 10, "they follow it");
    a.png("pic-eq.png");
    // a click between the chips goes to the picture
    // (the Gate has grab points of its own since fx_pics2.cpp, so its knobs have places; the Meter only shows what it hears)
    a.click(twin("measure", true), 1);
    check(a.pick("On the picture") && !C("measure")->onPicture(), "a device without places shows Hover reveal until then");
    a.click(twin("gate", true), 1);
    check(a.pick("On the picture") && C("gate")->onPicture() && !spot("gate", "thr").isEmpty(), "a picture's own grab points are places too: the Gate's threshold stands beside its dot");
    {  // the dot itself is taken with the mouse, through the chips' layer; a press beside it takes the nearest dot along
      auto* G = P("gate")->picture();
      const SkRect w = G->winRect();
      const float kx = w.width() / G->bounds().width(), ky = w.height() / G->bounds().height();
      SkPoint dot{0, 0};
      for (auto& h : G->handles()) if (h.id == "thr") dot = {w.left() + h.x * kx, w.top() + h.y * ky};
      auto pull = [&](SkPoint from, float dx) {
        to(from);
        a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
        for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, from.x() + dx * i / 5, from.y(), 0, 1, 0}); a.frame(); }
        a.app->pointer({PointerEvent::Up, from.x() + dx, from.y(), 0, 1, 0});
        a.settle(0.3);
      };
      const double t0 = par(2, "thr");
      pull(dot, 30 * kx);
      const double t1 = par(2, "thr");
      check(dot.x() > 0 && t1 > t0 + 8, "the Gate's threshold dot dragged to the right raises the threshold");
      pull({w.right() - 14 * kx, w.top() + 40 * ky}, -20 * kx);
      check(par(2, "thr") < t1 - 5, "a press beside the dots takes the nearest one along");
      a.png("pic-gate.png");
    }
    check(a.song()->save(out + "/pic.421", err), "saved " + err);
  }
  {
    App a(out, out + "/pic.421", 2400);
    a.app->arrangement()->selectTrack(0);
    a.settle();
    auto* p = a.dock()->chain()->panel("comp");
    p->showParams(false);
    a.settle();
    check(p->picControls()->onPicture(), "opened again it is still On the picture");
  }
  // every effect: the chips stay inside the picture, off each other and off the twin button
  fx.clear();
  int n = 0;
  for (auto& d : dev::Catalog::get().effects()) if (d.type != "vst3") fx += std::string(n++ ? "," : "") + R"({"id":")" + d.type + R"(","type":")" + d.type + R"(","on":true,"p":{}})";
  // pictures that show more grab points with other settings
  for (auto* more : {R"("mutil","on":true,"p":{"echo":5,"etr":3,"h1":4,"h2":7,"trans":7,"lo":36,"hi":84})", R"("nrep","on":true,"p":{"pat":"euclid"})", R"("nlfo","on":true,"p":{"delay":400,"fade":900})",
                     R"("nfilt","on":true,"p":{"lo":48,"hi":71,"vlo":40,"vhi":110})"})
    fx += R"(,{"id":"more)" + std::to_string(n++) + R"(","type":)" + more + "}";
  seed(head + fx + "]}]}", out + "/picall.421");
  App a(out, out + "/picall.421", 2400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  int places = 0;
  std::string bad;
  for (auto* p : a.dock()->chain()->panels()) { p->showParams(false); p->setPicMode("picture"); }
  a.settle();
  for (auto* p : a.dock()->chain()->panels()) {
    auto* c = p->picControls();
    places += c->onPicture();
    const auto S = c->spots();
    for (size_t i = 0; i < S.size(); ++i) {
      const SkRect r = S[i].r;
      if (!c->bounds().contains(r)) bad += " " + p->state().type + ":" + S[i].what + " outside";
      if (r.right() > c->bounds().right() - 52 && r.top() < 29) bad += " " + p->state().type + ":" + S[i].what + " on the button";
      for (size_t j = 0; j < i; ++j) if (SkRect::Intersects(r, S[j].r)) bad += " " + p->state().type + ":" + S[i].what + "/" + S[j].what;
    }
  }
  check(n > 40 && places >= 20 && bad.empty(), std::to_string(places) + " of " + std::to_string(n) + " effects have controls on the picture, none over another:" + bad);
  const std::string told = "," + a.app->arrangement()->engine().reportIds + ",";
  check(told.find(",duck,") != std::string::npos && told.find(",snps,") != std::string::npos && told.find(",comp,") != std::string::npos && told.find(",trans,") == std::string::npos, "the engine is asked for the reports of the effects whose picture shows them:" + told);
  a.png("pic-all.png");
  // every instrument, one per track: also clear of the picture's own grab points where there is room
  std::string tracks;
  std::vector<std::string> kinds;
  for (auto& d : dev::Catalog::get().instruments()) if (d.type != "vst3") {
    tracks += std::string(tracks.empty() ? "" : ",") + R"({"id":"t_)" + d.type + R"(","name":")" + d.type + R"(","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":")" + d.type + R"("},"sends":{},"lanes":[],"clips":[],"fx":[]})";
    kinds.push_back(d.type);
  }
  seed(R"({"bpm":120,"master":0,"tracks":[)" + tracks + "]}", out + "/picinst.421");
  App b(out, out + "/picinst.421", 1500);
  places = 0;
  bad.clear();
  std::string on;
  for (int t = 0; t < (int)kinds.size(); ++t) {
    b.app->arrangement()->selectTrack(t);
    b.settle(0.2);
    auto* p = b.dock()->chain()->panel("inst");
    if (!p) { bad += " " + kinds[t] + " no panel"; continue; }
    p->showParams(false);
    p->setPicMode("picture");
    b.settle(0.2);
    auto* c = p->picControls();
    if (!c->onPicture() || c->hidden()) continue;
    ++places;
    on += " " + kinds[t];
    const auto S = c->spots();
    for (size_t i = 0; i < S.size(); ++i) {
      const SkRect r = S[i].r;
      if (!c->bounds().contains(r)) bad += " " + kinds[t] + ":" + S[i].what + " outside";
      if (r.right() > c->bounds().right() - 52 && r.top() < 29) bad += " " + kinds[t] + ":" + S[i].what + " on the button";
      for (size_t j = 0; j < i; ++j) if (SkRect::Intersects(r, S[j].r)) bad += " " + kinds[t] + ":" + S[i].what + "/" + S[j].what;
      for (auto& h : p->picture()->handles())
        if (h.look != dev::PicHandle::Box && h.look != dev::PicHandle::Throw && r.contains(h.x, h.y)) bad += " " + kinds[t] + ":" + S[i].what + " on handle " + h.id;
    }
    b.png("pi-" + kinds[t] + ".png");
  }
  check(places >= 9 && bad.empty(), std::to_string(places) + " instruments have controls on the picture (" + on + " ), clear of each other and of its grab points:" + bad);
}
}  // namespace

// the devices panel and the transport bar float over the foot of the arrangement (arrange/float_glass.h)
void testFloating(const std::string& out) {
  std::string tr;
  for (int i = 0; i < 14; ++i) {
    const std::string n = std::to_string(i);
    tr += std::string(i ? "," : "") + R"({"id":"t)" + n + R"(","name":"T)" + n + R"(","kind":"inst","color":")" + (i % 2 ? "#ff5a5a" : "#3ecf8e") +
          R"(","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"fx":[{"id":"c)" + n + R"(","type":"comp","on":true,"p":{}}],"clips":[{"id":"k)" + n +
          R"(","start":0,"len":600,"notes":[]}]})";
  }
  seed(R"({"bpm":120,"master":0,"tracks":[)" + tr + "]}", out + "/float.421");
  fn::WithLiveParts parts;  // this part is also about the Arrange / Clips / Live switch, which is put away for now (core/live_parts.h)
  App a(out, out + "/float.421", 2300);  // wide enough for the glass right of the last card (the designed panels are wider)
  a.glass();
  auto* D = a.dock();
  auto* A = a.app->arrangement();
  auto& W = a.app->ui();
  A->selectTrack(1);
  a.settle(1);
  const SkRect panel = panelOf(D), bar = A->transportRow()->children()[0]->winRect(), map = A->mapPanel()->winRect();
  auto in = [&](SkPoint p, const ui::View* v) { for (const ui::View* k = W.viewAt(p); k; k = k->parent()) if (k == v) return true; return false; };
  check(std::fabs(A->timeline()->winArea().bottom() - map.top()) < 1, "the tracks go on behind the devices and the transport bar, down to the Map");
  check(A->timeline()->winRect().bottom() <= panel.top(), "scrolling counts only what is in the clear");
  check(in({900, panel.top() - 12}, A->timeline()), "right of the Devices button there is the arrangement, no bar");
  check(in({900, (panel.bottom() + bar.top()) / 2}, A->timeline()) && in({panel.right() + 40, panel.centerY()}, A->timeline()), "and beside the panels");
  check(in(D->chain()->panels()[0]->winRect().center(), D) && in({900, bar.centerY()}, A->transportRow()), "the panels take their own clicks");
  a.click({900, panel.top() - 12});
  check(A->selTrack >= 0 && A->selTrack != 1, "a click beside the button lands on the track there");
  A->selectTrack(1);
  a.settle(1);
  for (auto* p : D->chain()->panels()) {
    const SkRect r = p->winRect();
    check(r.top() - panel.top() <= 1.5f && panel.bottom() - r.bottom() <= 1.5f, "a device fills the panel from top to bottom");
  }
  auto px = [&](float x, float y) { SkPixmap pm; a.surf->peekPixels(&pm); return pm.getColor((int)x, (int)y); };
  auto off = [](SkColor p, SkColor q) { return std::abs((int)SkColorGetR(p) - (int)SkColorGetR(q)) + std::abs((int)SkColorGetG(p) - (int)SkColorGetG(q)) + std::abs((int)SkColorGetB(p) - (int)SkColorGetB(q)); };
  const float fx = panel.right() + 40, fy = panel.centerY() + 30;  // right of the last card
  const SkColor before = px(fx, fy);
  a.png("float.png");
  auto light = [&](float x, float y) { const SkColor p = px(x, y); return (int)SkColorGetR(p) + (int)SkColorGetG(p) + (int)SkColorGetB(p); };
  check(light(panel.right() + 3, fy) < light(fx, fy) * 0.9f && light(panel.right() + 3, fy) < light(panel.right() + 12, fy), "a soft shadow lies around a device: " +
        std::to_string(light(panel.right() + 3, fy)) + ", " + std::to_string(light(panel.right() + 12, fy)) + ", " + std::to_string(light(fx, fy)));
  A->scrollBy(0, 74);  // a red row stands where a green one was
  a.settle(1);
  check(off(before, px(fx, fy)) > 12, "the arrangement shows beside the devices and follows a scroll");
  const int pics = A->foot()->pictures;
  a.settle(1);
  const long idle = a.frames;
  a.settle(1);
  check(a.frames == idle && A->foot()->pictures == pics, "standing still it draws nothing");
  {  // Ilja, 23 Dec: what is blurred behind the glass must not flicker while it scrolls. Brightness at fixed places of the
     // glass, frame by frame, while the tracks behind it move by a few points a frame: the glass follows in every frame
     // and in even steps (a kept picture that is renewed late shows as frames without change and then a jump).
    const SkRect bar0 = A->transportRow()->children()[0]->winRect();
    auto lumAt = [&](float x, float y) { const SkColor c = px(x, y); return (int)SkColorGetR(c) + (int)SkColorGetG(c) + (int)SkColorGetB(c); };
    auto glide = [&](const char* what, float dx, float dy, int frames) {
      const float x = bar0.left() + 300, y = bar0.top() + 4;
      std::vector<int> v;
      const int p0 = A->foot()->pictures;
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < frames; ++i) { A->scrollBy(dx, dy); a.frame(); v.push_back(lumAt(x, y) + lumAt(x + 37, y) + lumAt(x + 91, y)); }
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / frames;
      const int taken = A->foot()->pictures - p0;
      int biggest = 0;
      for (size_t i = 1; i < v.size(); ++i) biggest = std::max(biggest, std::abs(v[i] - v[i - 1]));
      A->scrollBy(-dx * frames, -dy * frames);
      a.settle(0.5);
      std::printf("     glass, %s: a new picture in %d of %d frames, biggest step in brightness %d, %.2f ms a frame\n", what, taken, frames, biggest, ms);
      return taken;
    };
    const int slow = glide("tracks scroll 3 points a frame", 0, 3, 90);
    const int fast = glide("tracks scroll 11 points a frame", 0, 11, 60);
    const int side = glide("sideways 2 points a frame", 2, 0, 90);
    check(slow >= 88 && fast >= 58 && side >= 88, "the glass of the bar and of the devices panel (one picture) follows a scroll in every frame");
    // The glass is renewed by itself: the devices are not painted for it, and the bar's buttons are one finished picture.
    // Beside it the cost of painting all of that with it, as it was; and frame by frame it must look as painted in one go,
    // also when a button under the pointer lights up, is pressed or the levels move while the tracks glide by.
    int bars = 0, cards = 0;
    const ui::View* barV = A->transportRow()->children()[0].get();
    W.onPaint = [&](const ui::View* v) { for (const ui::View* p = v; p; p = p->parent()) { bars += p == barV; cards += p == D->chain(); } };
    auto painted = [&] {
      a.frame();
      for (int i = 0; i < 21; ++i) { A->scrollBy(2, 0); a.frame(); if (!i) bars = cards = 0; }
      return std::pair(bars, cards);
    };
    const auto apart = painted();
    ui::Window::glassApart = false;
    const auto with = painted();
    W.onPaint = nullptr;
    // (the strips between the devices are the arrangement's own: a device beside one is asked, not redrawn as a whole)
    check(apart.first == 0 && with.first > 0 && apart.second < with.second, "a sideways scroll paints no button of the bar, and the devices are not painted for the glass (" +
          std::to_string(apart.first) + " of " + std::to_string(with.first) + ", " + std::to_string(apart.second) + " of " + std::to_string(with.second) + ")");
    glide("the same with all that lies on it painted again", 2, 0, 90);
    ui::Window::glassApart = true;
    glide("sideways again", 2, 0, 90);
    auto grab = [&] { SkBitmap b; b.allocPixels(a.surf->imageInfo()); a.surf->readPixels(b, 0, 0); return b; };
    int worst = 0;
    std::string at;
    const auto& groups = barV->children();
    for (int i = 0; i < 24; ++i) {
      A->scrollBy(3, i % 5 == 4 ? 2 : 0);
      const SkRect g = groups[(size_t)i % groups.size()]->winRect();
      a.app->pointer({PointerEvent::Move, g.left() + 12, g.centerY()});  // lights up what is there
      if (i == 9) A->toggleLoop();
      for (auto* m : A->headers()->meterViews()) m->setLevel(0.2f + 0.03f * i, 0.5f);
      a.frame();
      if (i % 4 != 3) continue;  // some frames in a row by themselves, then beside the whole
      const SkBitmap one = grab();
      W.invalidateAll();
      ui::Window::glassApart = false;  // the whole pane, all buttons painted
      W.draw(a.surf->getCanvas(), a.surf->width(), a.surf->height(), a.scale, a.now);
      ui::Window::glassApart = true;
      const SkBitmap two = grab();
      int n = 0;
      SkIRect in = SkIRect::MakeEmpty();
      for (int y = 0; y < one.height(); ++y) for (int x = 0; x < one.width(); ++x) if (one.getColor(x, y) != two.getColor(x, y) && off(one.getColor(x, y), two.getColor(x, y)) > 6) { ++n; in.join(SkIRect::MakeXYWH(x, y, 1, 1)); }
      if (n > worst) { worst = n; at = " in frame " + std::to_string(i) + " at " + std::to_string(in.left()) + ", " + std::to_string(in.top()) + " (" + std::to_string(in.width()) + " x " + std::to_string(in.height()) + ")"; a.png("float-apart-whole.png"); }
    }
    check(worst < 200, "renewed by itself the glass and the bar look as painted in one go, at most " + std::to_string(worst) + " pixels differ" + at);
    A->toggleLoop();
    a.app->pointer({PointerEvent::Move, 900, 300});
    a.settle(1);
  }
  const int picsNow = A->foot()->pictures;
  // a change under the panel paints nothing at once, the glass follows
  const SkRect dev0 = D->chain()->panels()[0]->winRect(), tl0 = A->timeline()->winRect();
  const SkRect spot = SkRect::MakeXYWH(dev0.centerX() - tl0.left(), dev0.centerY() - tl0.top(), 60, 40);
  A->timeline()->invalidate(spot);
  a.frame();
  a.frame();
  A->timeline()->invalidate(spot);
  const uint64_t drawn = W.stats().framesDrawn;
  a.frame();
  check(W.stats().framesDrawn == drawn, "a change behind the panel does not paint the devices again");
  a.settle(1);
  check(A->foot()->pictures == picsNow + 2, "it goes into the next picture");
  // parts of a picture equal the whole one, but for the smoothed edges of curves: cut off at a gap between the devices they come
  // out a shade different
  SkBitmap part;
  part.allocPixels(a.surf->imageInfo());
  a.surf->readPixels(part, 0, 0);
  W.invalidateAll();
  a.settle(0.2);
  SkBitmap whole;
  whole.allocPixels(a.surf->imageInfo());
  a.surf->readPixels(whole, 0, 0);
  int bad = 0;
  SkIRect where = SkIRect::MakeEmpty();
  for (int y = 0; y < part.height(); ++y) for (int x = 0; x < part.width(); ++x) if (off(part.getColor(x, y), whole.getColor(x, y)) > 6) { ++bad; where.join(SkIRect::MakeXYWH(x, y, 1, 1)); }
  check(bad < 200, "drawn in parts it looks as drawn at once, " + std::to_string(bad) + " pixels differ, from " + std::to_string(where.left()) + ", " + std::to_string(where.top()) + " (" + std::to_string(where.width()) + " x " + std::to_string(where.height()) + ")");
  // the track headers' levels stay behind the panels: they are drawn in one pass of their own, which must not come last
  auto shot = [&](float level) {
    for (auto* m : A->headers()->meterViews()) m->setLevel(level, level);
    for (int i = 0; i < 12; ++i) a.frame();
    SkBitmap b;
    b.allocPixels(a.surf->imageInfo());
    a.surf->readPixels(b, 0, 0);
    return b;
  };
  auto levels = [&](const char* name, bool mustBeBehind = true) {  // the bar's islands may stand beside the levels
    const SkBitmap quiet = shot(0), loud = shot(0.95f);
    a.png(name);
    int over = 0, open = 0, behind = 0;
    for (auto* m : A->headers()->meterViews()) {
      if (m->hidden()) continue;
      const SkRect r = m->winRect();
      for (int y = std::max(0, (int)r.top()); y < std::min(loud.height(), (int)r.bottom()); ++y) for (int x = (int)r.left(); x < (int)r.right(); ++x) {
        bool under = false;
        for (const SkRect& f : W.floating.rects) under |= f.contains(SkRect::MakeXYWH((float)x, (float)y, 1, 1));
        const bool lit = off(quiet.getColor(x, y), loud.getColor(x, y)) > 120;
        behind += under;
        (under ? over : open) += lit;
      }
    }
    check(open > 100 && (behind > 100 || !mustBeBehind) && over == 0, std::string(name) + ": levels stay behind the floating panels, " + std::to_string(over) + " of " + std::to_string(behind) + " pixels over them, " + std::to_string(open) + " in the clear");
    shot(0);
  };
  levels("float-levels.png");
  {  // scrolled all the way down, the last track and the Master row stand clear of the panels
    const float y = A->view().y0;
    A->scrollBy(0, 1e6f);
    a.settle(0.3);
    const float foot = A->timeline()->winRect().top() + A->contentHeight() - A->view().y0;
    check(foot <= panelOf(D).top() - 20, "the last tracks scroll clear of the devices panel (" + std::to_string(panelOf(D).top() - foot) + " points)");
    a.png("float-end.png");
    A->scrollBy(0, y - A->view().y0);
    a.settle(1);
  }
  // the devices put away: the transport bar floats alone; the Map gone: it floats over the tracks at the window's foot
  a.app->showDevices(false);
  A->showMap(false);
  a.settle(0.5);
  check(std::fabs(A->timeline()->winArea().bottom() - a.H) < 1 && W.floating.rects.size() == 1, "without the Map the tracks reach the window's foot behind the transport bar");
  a.app->frame().prefs.set("look.barIslands", frame::Json(true));
  a.settle(0.5);
  check(W.floating.rects.size() == 4, "Transport bar as three islands: three panes of glass, and Capture's between two of them");
  a.png("float-bar-islands.png");
  a.app->frame().prefs.reset("look.barIslands");
  a.settle(0.5);
  check(W.floating.rects.size() == 1, "and one again");
  a.png("float-bar.png");
  {  // the bar is frosted glass (grain, colour split, bevelled rim): what a repaint of the whole bar costs beside the plain soft glass
    const SkRect bar2 = A->transportRow()->children()[0]->winRect();
    auto cost = [&](bool frost) {
      ui::FloatHolder::frostOn = frost;
      W.invalidateAll();
      a.settle(0.2);
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < 40; ++i) { A->foot()->invalidate(); a.frame(); }
      return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
    };
    const SkColor rimPlain = (cost(false), px(bar2.left() + 60, bar2.top() + 1));
    const double plain = cost(false), frost = cost(true);
    int grain = 0;
    for (float x = bar2.left() + 20; x < bar2.right() - 20; x += 1) grain += off(px(x, bar2.top() + 2), px(x + 1, bar2.top() + 2)) > 2;
    std::printf("     frosted bar: %.2f ms a repaint, plain glass %.2f ms (CPU drawing, only for comparing)\n", frost, plain);
    check(grain > 200 && off(rimPlain, px(bar2.left() + 60, bar2.top() + 1)) > 4, "the transport bar is frosted glass: grain and a lit rim (" + std::to_string(grain) + " grains along the top)");
    a.png("float-bar-frost.png");
  }
  levels("float-bar-levels.png", false);
  {  // the hidden Map comes up while the pointer rests at the window's foot, and moves nothing
    auto move = [&](float x, float y) { a.app->pointer({PointerEvent::Move, x, y}); };
    auto up = [&] { return A->mapUp() && !A->mapPanel()->hidden(); };
    a.app->frame().prefs.set("layout.map", frame::Json(false));
    a.settle();
    const SkRect bar = A->transportRow()->winRect(), tl = A->timeline()->winRect();
    move(700, 300);
    a.settle(0.4);
    move(700, a.H - 2);
    a.settle(0.1);
    move(700, 300);
    a.settle(0.5);
    check(!up(), "Map hidden: passing over the edge does not bring it up");
    move(700, a.H - 2);
    a.settle(0.5);
    const SkRect m = A->mapPanel()->winRect();
    check(up() && std::fabs(m.bottom() - a.H) < 1 && m.height() > 50 && m.width() > a.W - 2, "resting at the foot of the window brings it up");
    check(A->transportRow()->winRect() == bar && A->timeline()->winRect() == tl && !a.app->frame().prefs.flag("layout.map"), "it lies over the bar and moves nothing");
    a.png("map-up.png");
    move(700, m.top() + 20);
    a.settle(0.6);
    check(up(), "it stays while the pointer is on it");
    move(700, 300);
    a.settle(0.4);
    check(!up() && A->mapPanel()->hidden() && A->transportRow()->winRect() == bar, "and goes when the pointer leaves");
    move(700, a.H - 2);
    a.settle(0.5);
    auto press = [&] {  // the Map's tab
      const SkRect o = A->mapHandle()->winRect();
      const float x = o.centerX(), y = o.centerY();
      move(x, y);
      a.app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
      a.app->pointer({PointerEvent::Up, x, y, 0, 1, 0});
      a.settle(0.5);
    };
    press();
    check(A->mapShown() && a.app->frame().prefs.flag("layout.map") && A->mapPanel()->winRect().top() >= A->transportRow()->winRect().bottom() - 1, "Keep puts it back in its place, under the bar");
    a.png("map-back.png");
    press();
    check(!A->mapShown() && !up() && !a.app->frame().prefs.flag("layout.map"), "Hide takes it away, and it stays away at first");
    move(700, 300);
    a.settle(0.2);
    move(700, a.H - 2);
    a.settle(0.5);
    check(up(), "and comes up again the next time");
    a.app->frame().prefs.set("layout.mapHover", frame::Json(false));
    a.settle(0.2);
    move(700, 300);
    a.settle(0.3);
    move(700, a.H - 2);
    a.settle(0.5);
    check(!up(), "switched off in Settings it stays hidden");
    a.app->frame().prefs.set("layout.mapHover", frame::Json(true));
    a.app->frame().prefs.set("layout.map", frame::Json(true));  // as the next parts of this test expect it
    A->showMap(false);
    move(700, 300);
    a.settle(0.2);
  }
  a.app->showDevices(true);
  D->openBrowser(false);
  a.settle(0.5);
  a.png("float-browser.png");
  D->closeBrowser();
  {  // what floats over the arrangement and what lets it through (Ilja, 23 Dec 2026)
    A->scrollBy(-1e5f, -1e5f);
    A->scrollBy(0, -A->view().y0);  // from the free space over the tracks to the first one
    a.settle(0.3);
    const SkRect T = A->timeline()->winRect(), H = A->headers()->winRect();
    auto at = [&](const char* id) { const auto* k = A->findControl(id); return k && k->view ? k->view->winRect() : SkRect::MakeEmpty(); };
    const SkRect follow = at("top.follow"), back = A->backButton()->winRect(), rec = A->recButton()->winRect(), arch = A->archiveButton()->winRect();
    const SkRect R = A->ruler()->winArea(), modes = at("view.arrange"), live = at("view.live");
    check(std::fabs(T.right() - follow.right() - 8) < 4 && follow.left() >= at("top.toolRight").right() && std::fabs(follow.centerY() - at("top.toolRight").centerY()) < 1, "Follow is the last button at the right end, after the tools");
    check(in({3, R.top() + 8}, A->ruler()) && in({a.W - 3.f, R.top() + 8}, A->ruler()) && in({live.right() + 12, R.top() + 8}, A->ruler()), "the ruler goes from edge to edge, behind what floats over it");
    A->scrollBy(-A->view().x0 - (live.right() + 140 - T.left()) / A->view().ppb, 0);  // the playhead in sight (it stands at the song's start), clear of what floats at the ruler's left
    a.settle(0.3);
    {  // the playhead's head on the ruler: see-through in the middle, nothing drawn in it, also while the view follows
      const float hx = T.left() + float((A->beatNow() - A->view().x0) * A->view().ppb), hy = R.top() + ui::ArrRuler::kRowA;
      auto lum = [&](float x, float y) { const SkColor c = px(x, y); return (SkColorGetR(c) * 3 + SkColorGetG(c) * 6 + SkColorGetB(c)) / 10; };
      int white = 0, dark = 0, all = 0;
      for (float dx : {-3.f, -2.f, -1.f, 1.f, 2.f, 3.f})
        for (float dy = 2; dy <= 7; ++dy) {
          ++all;
          white += off(px(hx + dx, hy + dy), SK_ColorWHITE) < 12;
          dark += lum(hx + dx, hy + dy) + 6 < lum(hx + dx - 14, hy + dy);  // the old follow mark was nearly black
        }
      check(A->follow && hx > live.right() + 40 && hx < a.W - 40 && white < all / 3, "the playhead's head is see-through in the middle (" + std::to_string(white) + " of " + std::to_string(all) + " points are white)");
      check(dark == 0, "nothing is drawn in the playhead's head (" + std::to_string(dark) + " dark points)");
      int rim = 0;
      for (float dy = 2; dy <= 7; ++dy) rim += lum(hx - 5.5f, hy + dy) > lum(hx - 14, hy + dy) + 40 || lum(hx - 5, hy + dy) > lum(hx - 14, hy + dy) + 40;
      check(rim >= 4, "and it has a clear rim (" + std::to_string(rim) + " of 6 rows)");
    }
    {  // the playhead's parts (Ilja's pick of 23 Dec 2026, 22:11Z): the marker's choices, the flag, what it shows, the mouse
      auto& P = a.app->frame().prefs;
      auto set = [&](const char* id, frame::Json v) { P.set(id, std::move(v)); a.settle(0.25); };
      auto text = [&](const char* id, const char* v) { set(id, frame::Json(std::string(v))); };
      auto mv = [&](float x, float y) { a.app->pointer({PointerEvent::Move, x, y}); };
      auto lum = [&](float x, float y) { const SkColor c = px(x, y); return (SkColorGetR(c) * 3 + SkColorGetG(c) * 6 + SkColorGetB(c)) / 10; };
      auto lineLum = [&](float x, float y) { return std::max({lum(x - 1, y), lum(x, y), lum(x + 1, y)}); };
      auto region = [&](float x0, float x1, float y0, float y1) { std::vector<SkColor> v; for (float y = y0; y <= y1; ++y) for (float x = x0; x <= x1; ++x) v.push_back(px(x, y)); return v; };
      auto differs = [&](const std::vector<SkColor>& p, const std::vector<SkColor>& q) { int n = 0; for (size_t i = 0; i < p.size() && i < q.size(); ++i) n += off(p[i], q[i]) > 24; return n; };
      song::Song* S = a.song();
      const bool f0 = A->follow, l0 = S->loopOn;
      const double la0 = S->loopA, lb0 = S->loopB, beat0 = A->beatNow();
      A->setFollow(false);
      S->setLoop(false, la0, lb0, true);
      const float ry = R.top(), rowA = ui::ArrRuler::kRowA, rowB = ui::ArrRuler::kRowB;
      auto xOf = [&](double b) { return T.left() + float((b - A->view().x0) * A->view().ppb); };
      const double ppb0 = A->view().ppb;
      A->zoomTo(20 / ppb0, 0, 0, false);  // 20 points a beat: a beat is wider than the marker
      a.settle(0.4);
      A->scrollBy(-A->view().x0 - (live.right() + 140 - T.left()) / A->view().ppb, 0);
      a.settle(0.3);
      const double ppb = A->view().ppb, b0 = 4;
      mv(700, 500);
      A->locate(b0);
      a.settle(0.8);
      const float hx = xOf(b0);
      std::printf("     the playhead for these checks: beat %.1f at x %.1f, %.1f points a beat, the view from beat %.1f\n", b0, hx, ppb, A->view().x0);
      {  // the marker
        const auto shield = region(hx - 8, hx + 34, ry + rowA, ry + rowB);
        int own = 0;
        for (const char* h : {"outline", "tint", "slim", "flag", "none"}) {
          text("arrange.phHead", h);
          own += A->phLook.head == h && differs(shield, region(hx - 8, hx + 34, ry + rowA, ry + rowB)) > 3;
          a.png(std::string("playhead-head-") + h + ".png");
        }
        check(own == 5, "Settings choose the marker: outline, tinted, slim, flag and none each look their own way (" + std::to_string(own) + " of 5)");
        text("arrange.phHead", "flag");
        std::map<std::string, std::string> says;
        std::string all;
        for (const char* k : {"bar", "time", "both", "part", "tempo", "left"}) {
          text("arrange.phFlag", k);
          says[k] = A->phFlagText(A->beatNow());
          all += std::string(all.empty() ? "" : " | ") + says[k];
        }
        const auto np = std::string::npos;
        check(says["bar"].find('.') != np && says["time"].find(':') != np && says["both"].rfind(says["bar"], 0) == 0 && says["both"].find(':') != np && says["tempo"].find("bpm") != np &&
              !says["part"].empty() && !says["left"].empty(), "the flag says the bar, the time, both, the song's part, the tempo or the bars to go: " + all);
        P.reset("arrange.phFlag");
        P.reset("arrange.phHead");
        a.settle(0.3);
        check(A->phLook.head == "shield" && differs(shield, region(hx - 8, hx + 34, ry + rowA, ry + rowB)) == 0, "and the clear shield is the standard");
      }
      {  // it stays visible on every colour: where the line would sink into what it crosses it turns darker or lighter
        {  // the picture in Settings: the same choice, worked out in colours
          auto L = [](SkColor c) { return int(SkColorGetR(c) * 3 + SkColorGetG(c) * 6 + SkColorGetB(c)) / 10; };
          const SkColor line = SkColorSetRGB(232, 234, 239), light = SkColorSetRGB(240, 200, 200), dark = SkColorSetRGB(30, 32, 38), blue = SkColorSetRGB(50, 60, 90);
          check(L(ui::ph::seenOn(line, light, 0.9f)) < L(light) - 100 && ui::ph::seenOn(line, dark, 0.9f) == line && L(ui::ph::seenOn(blue, dark, 0.9f)) > L(dark) + 100,
                "a light line turns dark on a light ground and stays as it is on a dark one, a dark line turns light on a dark ground");
        }
        const std::string wore = P.text("look.theme");
        const float y0 = R.bottom() + 30, y1 = std::min(R.bottom() + 440, T.bottom() - 4);  // six clips, one of them selected: its name strip is light
        for (const char* th : {"dark", "light", "studio-ableton"}) {
          text("look.theme", th);
          int sunk[2] = {}, hard = 0, moved = 0, points = 0;
          for (double b : {b0 + 0.3, b0 + 1.1, b0 + 2.6, b0 + 5.2}) {
            const float x = xOf(b);
            A->locate(b0 + 30);
            a.settle(0.6);
            const auto ground = region(x - 2, x + 2, y0, y1);
            A->locate(b);
            a.settle(0.6);
            const auto on = region(x - 2, x + 2, y0, y1);
            set("arrange.phContrast", frame::Json(false));
            const auto plain = region(x - 2, x + 2, y0, y1);
            P.reset("arrange.phContrast");
            a.settle(0.2);
            auto L = [](SkColor c) { return int(SkColorGetR(c) * 3 + SkColorGetG(c) * 6 + SkColorGetB(c)) / 10; };
            size_t col = 0;  // the line's column: where the playhead changed most
            long most = -1;
            for (size_t k = 0; k < 5; ++k) {
              long sum = 0;
              for (size_t i = k; i < ground.size(); i += 5) sum += off(ground[i], plain[i]);
              if (sum > most) { most = sum; col = k; }
            }
            int last = -1;
            for (size_t i = col; i < ground.size(); i += 5) {
              ++points;
              const int g = L(ground[i]), o = L(on[i]), p = L(plain[i]);
              sunk[0] += std::abs(p - g) < 34;
              sunk[1] += std::abs(o - g) < 34;
              moved += std::abs(o - p) > 6;
              hard += last >= 0 && std::abs(o - last) > 170;  // from white to black in one step, as Ableton's does
              last = o;
            }
            a.png(std::string("playhead-seen-") + th + "-" + std::to_string(int(b * 10)) + ".png");
          }
          std::printf("     the line on %s: %d of %d points sunk in without it, %d with it, %d changed, %d hard steps\n", th, sunk[0], points, sunk[1], moved, hard);
          check(sunk[1] * 2 <= sunk[0] && sunk[1] * 20 <= points && !hard, std::string("theme ") + th + ": the line stays visible on what it crosses, without hard steps (" + std::to_string(sunk[0]) + " -> " + std::to_string(sunk[1]) + " of " + std::to_string(points) + ")");
        }
        text("look.theme", wore.c_str());
        P.reset("look.theme");
        if (!wore.empty() && P.text("look.theme") != wore) text("look.theme", wore.c_str());
        A->locate(b0);
        a.settle(0.6);
      }
      {  // stopped, playing, the start mark, the veil over what has played
        const int still = lineLum(hx, ry + rowB + 2);
        std::vector<float> ys;
        for (float y = R.bottom() + 24; y < R.bottom() + 200; y += 16) ys.push_back(y);
        A->play(b0);
        a.settle(1.2);
        const float hp = xOf(A->beatNow());
        const int going = lineLum(hp, ry + rowB + 2);
        check(A->playing() && hp > hx + 16 && going > still + 20, "the playhead is quieter while the song stands and full while it plays (" + std::to_string(still) + ", " + std::to_string(going) + ")");
        std::vector<int> played;
        for (float y : ys) played.push_back(lum(hx + 8, y));
        a.png("playhead-playing.png");
        A->stop();
        a.settle(0.5);
        int veil = 0;
        for (size_t i = 0; i < ys.size(); ++i) veil += played[i] > lum(hx + 8, ys[i]);
        check(veil * 10 >= (int)ys.size() * 6, "a faint veil lies over what has played, and goes with Stop (" + std::to_string(veil) + " of " + std::to_string(ys.size()) + " points)");
        const float low = R.bottom() - 8;  // the time's figures end above this
        const auto mark = region(hx - 6, hx + 6, low, R.bottom() - 1), times = region(hx - 6, hx + 6, ry + rowA, low - 1);
        set("arrange.phStartMark", frame::Json(false));
        const int seen = differs(mark, region(hx - 6, hx + 6, low, R.bottom() - 1)), over = differs(times, region(hx - 6, hx + 6, ry + rowA, low - 1));
        check(xOf(A->beatNow()) > hx + 16 && seen > 12 && !over, "a small arrow stays where Play starts from, under the times and never on them (" + std::to_string(seen) + ", " + std::to_string(over) + ")");
        P.reset("arrange.phStartMark");
        a.png("playhead-stopped.png");
      }
      {  // a take: the playhead is red
        auto take = A->takeRunning;
        A->takeRunning = [&](double& from) { from = b0; return true; };
        A->playheadLookChanged();
        a.settle(0.2);
        const float x = xOf(A->beatNow());
        int red = 0;
        for (float dx : {-1.f, 0.f, 1.f}) { const SkColor c = px(x + dx, ry + rowB + 2); red = std::max(red, (int)SkColorGetR(c) - (int)SkColorGetG(c)); }
        a.png("playhead-recording.png");
        A->takeRunning = take;
        A->playheadLookChanged();
        a.settle(0.2);
        check(red > 60, "while a take runs the playhead is red (" + std::to_string(red) + ")");
      }
      {  // the loop: yellow inside it, and the marker shows up at its start before the jump back
        S->setLoop(true, b0, b0 + 8, true);
        A->ruler()->invalidate();
        A->locate(b0 + 4);
        a.settle(0.5);
        A->play(b0 + 4);
        for (int i = 0; i < 400 && !(S->loopB - A->beatNow() < 0.5 && A->beatNow() >= b0 + 4); ++i) a.frame();
        const float x = xOf(A->beatNow());
        int yellow = 0;
        for (float dx = -6; dx <= 6; ++dx) for (float y = ry + rowA + 2; y <= ry + rowB - 4; ++y) { const SkColor c = px(x + dx, y); yellow += (int)SkColorGetR(c) > (int)SkColorGetB(c) + 50; }
        const auto ghost = region(hx - 6, hx + 6, ry + rowA + 2, ry + rowB);
        a.png("playhead-loop.png");
        P.set("arrange.phLoopLook", frame::Json(false));
        a.frame();
        a.frame();
        const int gone = differs(ghost, region(hx - 6, hx + 6, ry + rowA + 2, ry + rowB));
        const bool inside = A->beatNow() > b0 + 4 && A->beatNow() < b0 + 8;
        A->stop();
        P.reset("arrange.phLoopLook");
        S->setLoop(false, la0, lb0, true);
        A->ruler()->invalidate();
        a.settle(0.4);
        check(inside && yellow > 3 && gone > 3, "inside the loop the marker is yellow, and it shows up at the loop's start just before the jump back (" + std::to_string(yellow) + ", " + std::to_string(gone) + ")");
      }
      {  // out of sight
        A->locate(b0);
        a.settle(0.6);
        const double ahead = (hx - T.left()) / ppb + 12;  // ("far" is a macro on Windows)
        A->scrollBy(ahead, 0);
        a.settle(0.4);
        bool left = false;
        std::string says;
        const bool out = A->ruler()->offscreen(&left, &says);
        const SkRect at = A->ruler()->offRect(), rw = A->ruler()->winRect();
        a.png("playhead-offscreen.png");
        a.click({rw.left() + at.centerX(), rw.top() + at.centerY()});
        a.settle(0.4);
        check(out && left && !says.empty() && !at.isEmpty() && !A->ruler()->offscreen(), "out of sight, a pointer at the ruler's edge says which way and how far (" + says + "), and a click shows the playhead");
        A->scrollBy(-A->view().x0 - (live.right() + 140 - T.left()) / A->view().ppb, 0);
        mv(700, 500);
        a.settle(0.6);
      }
      {  // the mouse: the faint line, the read-out while dragging, the quick actions, the menu, the streak
        float x = xOf(A->beatNow());
        const float y = ry + rowA + 6;
        mv(x + 90, y);
        a.settle(0.2);
        const bool skim = A->phFx.skim >= 0;
        a.png("playhead-skim.png");
        mv(700, 500);
        a.settle(0.2);
        check(skim && A->phFx.skim < 0, "in the ruler a faint line shows where a click would put the playhead, and leaves with the pointer");
        const double was = A->beatNow();
        mv(x, y);
        a.settle(0.1);
        a.app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        mv(x + 60, y);
        a.settle(0.2);
        const std::string read = A->phReadText(A->beatNow());
        const bool dragged = A->beatNow() > was + 0.2;
        a.png("playhead-drag.png");
        a.app->pointer({PointerEvent::Up, x + 60, y, 0, 1, 0});
        a.settle(0.6);
        check(dragged && !read.empty() && A->phFx.jumpT < 0, "dragged, it says the bar and the time (" + read + "), and leaves no streak");
        mv(700, 500);
        a.settle(0.3);
        x = xOf(A->beatNow());
        mv(x, y);
        a.settle(0.9);
        const bool open = A->phFx.actOpen;
        a.png("playhead-actions.png");
        const SkRect pill = A->ruler()->actionsRect(), rw = A->ruler()->winRect();
        const double here = A->beatNow();
        a.click({rw.left() + pill.left() + 2.5f * ui::ph::kActW / ui::ph::kActs, rw.top() + pill.centerY()});
        check(open && S->loopOn && std::fabs(S->loopA - here) < 1e-6, "the pointer resting on the marker brings the quick actions, and Loop starts here sets the loop's start");
        S->setLoop(false, la0, lb0, true);
        A->ruler()->invalidate();
        mv(700, 500);
        a.settle(0.4);
        check(!A->phFx.actOpen && A->phFx.act == 0, "they go when the pointer leaves");
        a.click({x, y}, 1);
        bool menu = a.find("Split here") && a.find("New song part here") && a.find("Loop starts here") && a.find("Loop ends here") && a.find("Marker") && a.find("Playhead settings…");
        a.png("playhead-menu.png");
        a.app->key({true, false, Key::Escape, 0});
        a.settle(0.3);
        a.click({x, R.bottom() + 90}, 1);  // on its line in the tracks
        menu = menu && a.find("Split here") && a.find("Playhead settings…");
        check(menu, "a right-click on the playhead, in the ruler or on its line, has the quick actions by name and its settings");
        check(a.pick("Playhead settings…") && (a.settle(0.6), a.find("Playhead picture") != nullptr), "Playhead settings… opens Settings on the page with the small playhead");
        a.png("playhead-settings.png");
        while (!W.layers().empty()) { const size_t n = W.layers().size(); a.app->key({true, false, Key::Escape, 0}); a.settle(0.3); if (W.layers().size() == n) break; }
        mv(700, 500);
        A->locate(A->beatNow() + 220 / ppb);
        a.frame();
        a.frame();
        const bool streak = A->phFx.jumpT >= 0;
        a.png("playhead-streak.png");
        a.settle(0.7);
        check(streak && A->phFx.jumpT < 0, "a jump leaves a short streak that fades");
      }
      {  // the count-in
        auto cin = A->countIn;
        A->countIn = [] { return 2000.0; };
        A->play(A->beatNow());
        a.settle(0.8);
        const bool counting = A->phFx.cinT >= 0 && A->phFx.cinAt >= 0;
        a.png("playhead-countin.png");
        A->stop();
        A->countIn = cin;
        a.settle(0.5);
        check(counting && A->phFx.cinT < 0, "the count-in's beats show over the playhead and end with Stop");
      }
      {  // at rest nothing of it asks for a frame
        mv(700, 500);
        a.settle(1.2);
        const long n = a.frames;
        a.settle(1.0);
        check(a.frames == n, "at rest the playhead asks for no frame (" + std::to_string(a.frames - n) + " in a second)");
      }
      S->setLoop(l0, la0, lb0, true);
      A->ruler()->invalidate();
      A->locate(beat0);
      A->setFollow(f0);
      A->zoomTo(ppb0 / A->view().ppb, 0, 0, false);
      a.settle(0.4);
      A->scrollBy(-1e5, 0);  // as the next checks found it
      a.settle(0.6);
    }
    check(modes.top() > R.top() && modes.bottom() < R.bottom() && modes.left() < 12 && in({modes.centerX(), modes.centerY()}, A->findControl("view.arrange")->view), "Arrange, Clips and Live float over the ruler, at the far left");
    {
      a.click({live.centerX(), live.centerY()});
      a.settle(0.3);
      check(A->mode() == ui::ArrangeScreen::Mode::Live, "Live answers there");
      check(at("view.live") == live && at("view.arrange") == modes, "the three buttons stand in the same place in Live");
      check(A->ruler()->winArea() == R, "and the ruler stays where it is");
      const SkRect ab = A->archiveButton()->winRect();
      check(ab.top() > live.bottom() && ab.bottom() < A->headers()->winRect().top() + A->rowTop(0), "the header buttons and the archive stand between the Live bar and the first track");
      A->scrollBy(0, 60);
      a.settle(0.3);
      check(at("view.live") == live, "in Live they do not scroll away");
      A->scrollBy(0, -A->view().y0);
      a.settle(0.3);
      a.png("float-live.png");
      const SkRect clips = at("view.clips");
      a.click({clips.centerX(), clips.centerY()});
      a.settle(0.3);
      check(A->mode() == ui::ArrangeScreen::Mode::Clips && at("view.clips") == clips && at("view.live") == live && at("view.arrange") == modes, "and in Clips");
      a.png("float-clips.png");
      a.click({modes.centerX(), modes.centerY()});
      a.settle(0.3);
      const bool f0 = A->follow;
      a.click({follow.centerX(), follow.centerY()});
      check(A->mode() == ui::ArrangeScreen::Mode::Arrangement && A->follow != f0, "so do Arrange and Follow");
      a.click({follow.centerX(), follow.centerY()});
      A->setSectionRow(true);
      a.settle(0.3);
      for (auto m : {ui::ArrangeScreen::Mode::Clips, ui::ArrangeScreen::Mode::Live}) {
        A->setMode(m);
        a.settle(0.3);
        check(at("view.arrange") == modes, "with a row under the ruler too they stand in the same place in every view");
        a.png(m == ui::ArrangeScreen::Mode::Clips ? "float-clips-rows.png" : "float-live-rows.png");
      }
      A->setMode(ui::ArrangeScreen::Mode::Arrangement);
      A->setHeadersRight(true);
      a.settle(0.3);
      const SkRect scrolled = at("view.arrange");
      check(at("view.live").right() > a.W - 12, "with the track headers on the right they stand at the right");
      A->setMode(ui::ArrangeScreen::Mode::Clips);
      a.settle(0.3);
      check(at("view.arrange") == scrolled, "in Clips too");
      A->setMode(ui::ArrangeScreen::Mode::Arrangement);
      A->setHeadersRight(false);
      A->setSectionRow(false);
      a.settle(0.3);
      A->togglePlay();
      a.settle(0.5);
      auto lit = [&] { return static_cast<ui::WebButton*>(A->findControl("top.follow")->view)->onFn(); };
      const bool before = lit();
      A->scrollBy(200, 0);
      a.settle(0.3);
      check(before && A->follow && !lit(), "moving the view while the song plays lets Follow rest");
      a.click({follow.centerX(), follow.centerY()});
      check(A->follow && lit() && A->view().x0 < 100, "one click brings the view back to the playhead and follows again");
      A->stop();
      A->scrollBy(-1e5f, 0);
      a.settle(0.3);
    }
    // one pill (Ilja, 23 Dec 2026): Back to automation is a part of it that shows only while a lane is off
    check(A->backButton()->hidden() && A->backButton()->parent() == A->recButton()->parent() && in({rec.centerX(), rec.centerY()}, A->transportRow()),
          "Back to automation and Record automation are one pill on the transport bar; Back waits until a lane is off");
    for (const char* id : {"top.snap", "top.drag", "top.toolLeft", "top.toolRight", "top.follow"})
      {
        const SkRect r = at(id);
        check(r.top() >= T.top() && r.bottom() <= T.top() + ui::ArrangeScreen::kBand && r.left() >= T.left(), std::string(id) + " floats over the arrangement");
      }
    check(std::fabs(T.right() - at("top.follow").right() - 8) < 4 && at("top.snap").left() > H.right() + 300, "and they stand together at its right end");
    a.click({at("top.snap").centerX(), at("top.snap").centerY()});
    a.settle(0.3);
    check(!W.layers().empty(), "Grid opens its menu there");
    a.png("float-grid-menu.png");
    while (!W.layers().empty()) { const size_t n = W.layers().size(); a.app->key({true, false, Key::Escape, 0}); a.settle(0.3); if (W.layers().size() == n) break; }
    check(arch.right() <= H.right() + 1 && arch.top() >= T.top() && arch.top() > modes.bottom() && arch.bottom() < T.top() + ui::ArrangeScreen::kBand, "the archive at the top right over the tracks");
    const SkRect dev = D->foldButton()->winRect();
    check(dev.left() < panelOf(D).left() + 8 && dev.bottom() <= panelOf(D).top() + 1, "the Devices button at the left, over the track's strip");
    {  // the buttons on the first track go up with it, over the ruler, and so do the track headers
      const float g0 = at("top.snap").top(), h0 = arch.top();
      A->scrollBy(0, 10);
      a.settle(0.3);
      check(std::fabs(A->archiveButton()->winRect().top() - h0 + 10) < 0.6f, "the header buttons and the archive scroll with the first track");
      check(std::fabs(at("view.arrange").top() - modes.top() + 10) < 0.6f, "so do Arrange, Clips and Live");
      check(at("top.snap").top() == g0, "Grid and the tools stay where they are");
      {
        SkBitmap moved, fresh;
        moved.allocPixels(a.surf->imageInfo());
        fresh.allocPixels(a.surf->imageInfo());
        a.surf->readPixels(moved, 0, 0);
        W.invalidateAll();
        a.settle(0.2);
        a.surf->readPixels(fresh, 0, 0);
        int other = 0;
        for (int y = (int)R.top(); y < (int)T.top() + 60; ++y) for (int x = 0; x < moved.width(); ++x) other += off(moved.getColor(x, y), fresh.getColor(x, y)) > 6;
        check(other == 0, "and leave nothing behind where they were, " + std::to_string(other) + " pixels");
      }
      A->scrollBy(0, 20);
      a.settle(0.3);
      a.png("float-over.png");
      {  // on their way up they lie over the ruler and answer there
        const SkRect ar = A->archiveButton()->winRect();
        check(ar.top() < R.bottom() - 10 && in({ar.centerX(), ar.top() + 4}, A->archiveButton()), "the header buttons and the archive go over the ruler");
      }
      A->scrollBy(0, 60);
      a.settle(0.3);
      a.png("float-up.png");
      check(in({at("top.snap").centerX(), T.top() + 3}, A->timeline()) && in({H.left() + 60, T.top() + 3}, A->headers()), "scrolled up, clips and track headers go all the way to the ruler");
      {
        const float rowTop = T.top() + A->rowTop(0) - A->view().y0;
        check(rowTop < R.top() && in({H.left() + 60, R.top() + 8}, A->headers()) && in({H.left() + 60, R.bottom() - 4}, A->headers()), "the track headers go on over the ruler");
        check(in({H.right() + 60, R.top() + 8}, A->ruler()) && in({H.right() + 60, R.bottom() - 4}, A->ruler()), "over the clips the ruler stays");
      }
      check(A->archiveButton()->winRect().bottom() < R.top() && at("view.arrange").bottom() < R.top(), "the header buttons, the archive, Arrange, Clips and Live are gone behind the top bar");
      a.app->frame().cmds.run("view.live");
      a.settle(0.3);
      const bool keyed = A->mode() == ui::ArrangeScreen::Mode::Live && at("view.arrange") == modes;
      a.app->frame().cmds.run("view.live");
      a.settle(0.3);
      check(keyed && A->mode() == ui::ArrangeScreen::Mode::Arrangement, "a command still changes the view then");
      bool stay = true;
      for (const char* id : {"top.snap", "top.drag", "top.toolLeft", "top.toolRight", "top.follow"}) {
        const SkRect r = at(id);
        const auto* k = A->findControl(id);
        stay = stay && r.top() >= T.top() && r.bottom() < T.top() + ui::ArrangeScreen::kBand && in({r.centerX(), r.centerY()}, k->view);
      }
      check(stay, "Grid, Overlap and the tools are still there over the tracks and take their clicks");
      const SkRect gr = at("top.snap");
      check(in({gr.centerX(), gr.bottom() + 5}, A->timeline()) && in({gr.left() - 6, gr.centerY()}, A->timeline()), "right under and beside them the clips take the clicks");
      a.click({gr.centerX(), gr.centerY()});
      a.settle(0.3);
      check(!W.layers().empty(), "Grid opens its menu while scrolled");
      while (!W.layers().empty()) { const size_t n = W.layers().size(); a.app->key({true, false, Key::Escape, 0}); a.settle(0.3); if (W.layers().size() == n) break; }
      A->scrollBy(0, -A->view().y0);
      a.settle(0.3);
    }
    A->scrollBy(300, 0);  // clips behind the headers
    a.settle(0.3);
    const float r0 = T.top() + A->rowTop(0) - A->view().y0;
    check(in({H.right() - 3, T.top() + 3}, A->timeline()) && in({a.W / 2.f, T.top() + 20}, A->timeline()), "between the buttons over the tracks there is the arrangement");
    check(!in({H.left() + 100, r0 + 20}, A->timeline()), "a track's header takes its own clicks");
    check(off(px(H.left() + 2, r0 + 30), SK_ColorBLACK) > 60, "beside the headers the clips show");
    A->scrollBy(0, 1e5f);
    a.settle(0.3);
    const SkRect M = A->headers()->masterRect(0).makeOffset(H.left(), H.top());
    check(in({H.centerX(), M.bottom() + 14}, A->timeline()), "nor is there anything behind the headers under the last one");
    const SkRect add = A->headers()->masterRect(6).makeOffset(H.left(), H.top());
    // the whole row takes the pointer, so that crossing its edges does not close "+ Add track"
    check(in({add.left() - 12, add.centerY()}, A->headers()) && in({add.centerX(), add.centerY()}, A->headers()), "+ Audio takes clicks, and the row around it belongs to it");
    // a wheel turn over a device stays with the devices when a gap comes under the pointer
    a.png("float-gaps.png");
    A->scrollBy(-1e5f, -1e5f);
    a.settle(0.3);
    const double x0 = A->view().x0;
    const float y0 = A->view().y0, wx = D->chain()->panels()[0]->winRect().right() - 20;
    for (int i = 0; i < 12; ++i) {
      ScrollEvent e;
      e.x = wx; e.y = panelOf(D).centerY(); e.dx = -9; e.precise = true;
      a.app->scroll(e);
      a.frame();
    }
    check(A->view().x0 == x0 && A->view().y0 == y0, "a long scroll over the devices never moves the arrangement");
  }
  a.app->frame().prefs.set("performance.lightest", frame::Json(true));
  a.settle(1);
  const int was = A->foot()->pictures;
  A->scrollBy(0, -74);
  a.settle(1);
  check(A->foot()->pictures == was, "the lightest look has plain panels");
  a.app->frame().prefs.reset("performance.lightest");
  // Settings > Layout with the devices over the tracks: a row of its own as before, nothing goes on behind it
  a.app->frame().prefs.set("layout.order", frame::Json(std::string("fx,arr,tr,map")));
  a.settle(0.5);
  if (D->winRect().top() < A->timeline()->winRect().top()) check(W.floating.rects.size() == 1, "devices above the tracks do not float: the bar alone");
  a.png("float-top.png");
  a.app->frame().prefs.reset("layout.order");
  {  // a dark, nearly empty song: the frosted bar is still seen as a pane of its own, lighter than what is behind it
    seed(R"({"bpm":120,"master":0,"tracks":[{"id":"t0","name":"T0","kind":"inst","color":"#3ecf8e","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"fx":[],"clips":[]}]})", out + "/float-empty.421");
    App e(out, out + "/float-empty.421", 1900);
    e.glass();
    e.app->showDevices(false);
    e.app->arrangement()->showMap(false);
    e.settle(0.5);
    const SkRect bar = e.app->arrangement()->transportRow()->children()[0]->winRect();
    SkPixmap pm;
    e.surf->peekPixels(&pm);
    auto lum = [&](float x, float y) { const SkColor c = pm.getColor((int)x, (int)y); return (int)SkColorGetR(c) + (int)SkColorGetG(c) + (int)SkColorGetB(c); };
    int pane = 0, behind = 0;
    int rim = 0;
    for (float x = bar.left() + 30; x < bar.right() - 30; x += 7) { rim += std::max(lum(x, bar.top()), std::max(lum(x, bar.top() + 1), lum(x, bar.top() + 2))); pane += lum(x, bar.top() + 5); behind += lum(x, bar.top() - 14); }
    check(rim <= behind * 1.1 && pane <= behind * 1.15, "on an empty song the bar is dark glass with no light outline and no white veil (rim " + std::to_string(rim) + ", pane " + std::to_string(pane) + ", behind " + std::to_string(behind) + ")");
    e.png("float-bar-empty.png");
  }
}

// the row of devices never opens scrolled into the middle of a device
// folding devices to their side strips: double-click, Alt, the menus; the song keeps it (Ilja, 26 Dec 2026)
void testFold(const std::string& out) {
  auto track = [](const std::string& id) {
    std::string fx;
    for (int i = 0; i < 4; ++i) fx += std::string(i ? "," : "") + R"({"id":")" + id + std::to_string(i) + R"(","type":"comp","on":true,"p":{}})";
    return R"({"id":")" + id + R"(","name":")" + id + R"(","kind":"inst","color":"#3ecf8e","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[)" + fx + "]}";
  };
  seed(R"({"bpm":120,"master":0,"tracks":[)" + track("a") + "," + track("b") + "]}", out + "/fold.421");
  App a(out, out + "/fold.421", 1200);
  auto* A = a.app->arrangement();
  auto* C = a.dock()->chain();
  auto twice = [&](const std::string& id, uint32_t mods = 0) {  // on the name in the side strip
    const SkRect r = C->panel(id)->winRect();
    const SkPoint p{r.left() + 8, r.centerY()};
    a.app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int n = 1; n <= 2; ++n) {
      a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, n, mods});
      a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, n, mods});
    }
    a.settle(0.6);
  };
  auto folded = [&] { std::string s; for (auto* p : C->panels()) s += p->folded() ? "f" : "o"; return s; };
  auto wide = [&](const std::string& id) { return C->panel(id)->winRect().width(); };
  A->selectTrack(0);
  a.settle();
  const float w = wide("inst"), ground = wide("a0");
  twice("inst");
  check(folded() == "foooo" && wide("inst") < 40, "fold: a double-click on the side strip leaves only the strip");
  a.png("fold-one.png");
  A->selectTrack(1);
  a.settle();
  check(folded() == "ooooo", "fold: the instrument of another track stays open");
  A->selectTrack(0);
  a.settle();
  check(folded() == "foooo", "fold: back on the track it is still folded");
  twice("inst");
  check(folded() == "ooooo" && std::fabs(wide("inst") - w) < 1, "fold: a second double-click opens it as wide as before");
  C->panel("a0")->showVisual(false);
  a.settle(0.6);
  twice("a0");
  twice("a0");
  check(folded() == "ooooo" && C->panel("a0")->picture()->hidden() && wide("a0") < ground, "fold: opened again, a hidden picture is still hidden");
  C->reveal("");  // the instrument was scrolled away at the left
  a.settle();
  twice("inst", kAlt);
  check(folded() == "fffff", "fold: Alt + double-click folds the whole row");
  a.png("fold-all.png");
  twice("a3");
  const SkRect r = C->panel("a3")->winRect(), c = C->winRect();
  check(folded() == "ffffo" && r.right() <= c.right() + 1 && r.left() >= c.left() - 1, "fold: a device that opens stands whole in the window");
  a.deviceMenu("a3");
  check(a.find("Fold") && a.find("Fold all") && a.find("Unfold all"), "fold: the menu folds this one, folds all and opens all");
  a.png("fold-menu.png");
  a.pick("Unfold all");
  a.settle(0.6);
  check(folded() == "ooooo", "fold: Unfold all");
  C->reveal("");
  a.settle();
  a.deviceMenu("inst");
  a.pick("Fold");
  a.settle(0.6);
  check(folded() == "foooo", "fold: Fold in the instrument's menu");
  a.app->frame().cmds.run("view.foldDevices");
  a.settle(0.6);
  check(folded() == "fffff", "fold: the command folds the rest");
  a.app->frame().cmds.run("view.foldDevices");
  a.settle(0.6);
  check(folded() == "ooooo", "fold: and opens all");
  twice("inst");
  const int bits = (int)a.song()->viewValue("devShown").get("a/inst").num();
  check(bits > 0 && (bits & 3) == 0, "fold: the song keeps it");
}

void testChainScroll(const std::string& out) {
  auto fx = [](const std::string& t, int n) {
    std::string s;
    for (int i = 0; i < n; ++i) s += std::string(i ? "," : "") + R"({"id":")" + t + std::to_string(i) + R"(","type":"comp","on":true,"p":{}})";
    return s;
  };
  auto track = [](const std::string& id, const std::string& fx) {
    return R"({"id":")" + id + R"(","name":")" + id + R"(","kind":"inst","color":"#3ecf8e","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[)" + fx + "]}";
  };
  seed(R"({"bpm":120,"master":0,"tracks":[)" + track("a", fx("a", 4)) + "," + track("b", "") + "," + track("c", fx("c", 4)) + "]}", out + "/chain.421");
  App a(out, out + "/chain.421", 1200);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  auto* C = D->chain();
  auto cut = [&](const std::string& id) {  // how much of this device is out of sight
    for (auto& s : C->spots()) if (s.id == id) {
      const SkRect r = s.v->winRect(), c = C->winRect();
      return std::max(0.f, c.left() - r.left()) + std::max(0.f, r.right() - c.right());
    }
    return 9999.f;
  };
  auto wheel = [&] {
    const SkRect c = C->winRect();
    ScrollEvent e{};
    e.x = c.centerX();
    e.y = c.top() + 3;
    e.dx = -5000;
    a.app->scroll(e);
    a.settle();
  };
  A->selectTrack(0);
  a.settle();
  check(cut("inst") < 1, "a track's devices open from the start");
  wheel();
  check(cut("inst") > 100 && cut("a3") < 1, "scrolled to the end of a long chain");
  A->selectTrack(1);
  a.settle();
  check(cut("inst") < 1, "a short chain opens whole after a long one that was scrolled");
  a.png("chain-short.png");
  A->selectTrack(0);
  a.settle();
  wheel();
  A->selectTrack(2);
  a.settle();
  check(cut("inst") < 1, "another long chain opens from its start too");
  A->selectTrack(0);
  a.settle();
  wheel();
  for (int i = 0; i < 4; ++i) {
    C->panel("a" + std::to_string(i))->showVisual(false);
    C->panel("a" + std::to_string(i))->showParams(false);
  }
  a.settle();
  const float end = C->spots().back().v->winRect().right(), right = C->winRect().right();
  check(cut("inst") < 1 || end > right - 180, "a chain that gets narrower moves back into view");
  A->selectTrack(2);
  a.settle();
  wheel();
  a.deviceMenu("c3");
  a.pick("Copy device");
  a.deviceMenu("c3");
  a.pick("Paste after this");
  a.settle(0.6);
  const std::string added = C->spots().back().id;
  check(C->spots().size() == 6 && cut(added) < 1, "an effect that is added comes into view as a whole");
  a.png("chain-added.png");
  a.song()->undo();
  A->edited(true);
  a.settle();
  check(C->spots().size() == 5 && C->spots().back().v->winRect().right() > C->winRect().right() - 180, "taken away again there is no empty room at the end");
  D->showDevice("c1");
  a.settle();
  check(cut("c1") < 1, "a device picked elsewhere comes into view as a whole");
}

// the "+" before the instrument and between the devices (Ilja, 23 Dec 2026): note effects go before the instrument, in order
void testChainPlus(const std::string& out) {
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"a","name":"Keys","kind":"inst","color":"#3ecf8e","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],
    "fx":[{"id":"c0","type":"comp","on":true,"p":{}},{"id":"c1","type":"comp","on":true,"p":{}}]},
    {"id":"b","name":"Audio","kind":"audio","color":"#3ecf8e","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[{"id":"d0","type":"comp","on":true,"p":{}}]}]})", out + "/plus.421");
  App a(out, out + "/plus.421", 1500);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  auto* C = D->chain();
  A->selectTrack(0);
  a.settle();
  auto plus = [&](const std::string& what) {  // the "+" places of that kind, from left to right
    std::vector<ui::View*> v;
    std::function<void(ui::View*)> go = [&](ui::View* x) {
      if (x->hidden()) return;
      if (x->describe() == what) v.push_back(x);
      for (auto& k : x->children()) go(k.get());
    };
    go(D);
    std::sort(v.begin(), v.end(), [](ui::View* l, ui::View* r) { return l->winRect().left() < r->winRect().left(); });
    return v;
  };
  auto press = [&](ui::View* v) { const SkRect r = v->winRect(); a.click({r.centerX(), r.centerY()}); };
  auto add = [&](const std::string& type) {
    dev::QuickAdd* q = D->quickWindow();  // the small search the "+" opens
    if (q) for (int i = 0; i < (int)q->list()->count(); ++i) if (q->list()->at(i)->def->type == type) {
      q->use(i);
      a.settle(0.5);
      return true;
    }
    return false;
  };
  auto types = [&](int track) { std::string s; for (size_t i = 0; i < a.fx(track).size(); ++i) s += std::string(i ? " " : "") + std::string(a.fx(track).at(i).get("type").str()); return s; };
  auto shown = [&] { std::string s; for (auto& x : C->spots()) s += (s.empty() ? "" : " ") + (x.inst ? std::string("inst") : std::string(a.song()->value().get("tracks").at(0).get("fx").size() ? "" : "") + x.id.substr(0, 2)); return s; };
  auto first = plus("add note effect");
  check(first.size() == 1 && first[0]->winRect().right() <= C->spots()[0].v->winRect().left() + 1, "a \"+\" for note effects stands before the instrument");
  a.png("plus-rest.png");
  press(first[0]);
  dev::QuickAdd* Q = D->quickWindow();
  bool onlyNotes = Q != nullptr;
  if (Q) for (int i = 0; i < (int)Q->list()->count(); ++i) onlyNotes &= Q->list()->at(i)->def->midi;
  check(onlyNotes && Q->list()->count() >= 15, "it opens the small search with the note effects only");
  a.png("plus-browser.png");
  check(add("nrep") && types(0) == "nrep comp comp", "Note Repeats is added in front: " + types(0));
  check(C->spots().size() == 4 && !C->spots()[0].inst && C->spots()[1].inst, "and shows before the instrument");
  auto notes = plus("add note effect");
  check(notes.size() == 2, "now there is a \"+\" before it and one between it and the instrument");
  if (notes.size() == 2) {
    press(notes[1]);
    check(add("nstrum") && types(0) == "nrep nstrum comp comp", "the \"+\" beside the instrument adds after the last note effect: " + types(0));
    press(plus("add note effect")[0]);
    check(add("nlatch") && types(0) == "nlatch nrep nstrum comp comp", "the first \"+\" adds before the first note effect: " + types(0));
  }
  a.png("plus-notes.png");
  D->showDevice("c1");  // the chain is longer than the window by now
  a.settle(0.6);
  auto mid = plus("add effect here");
  check(mid.size() == 2, "a \"+\" before each effect after the instrument: " + std::to_string(mid.size()));
  if (mid.size() == 2) {
    press(mid[1]);
    Q = D->quickWindow();
    check(Q && Q->list()->count() > 40, "between two effects it has every effect");
    if (Q) Q->setQuery("limiter");
    a.settle();
    check(add("limit") && types(0) == "nlatch nrep nstrum comp limit comp", "an effect is added between the two: " + types(0));
  }
  const size_t steps = a.song()->history().undoSteps().size();
  a.song()->undo();
  A->edited(true);
  a.settle();
  check(types(0) == "nlatch nrep nstrum comp comp" && a.song()->history().undoSteps().size() == steps - 1, "one undo step takes it away again");
  a.app->key({true, false, Key::Escape, 0});
  a.settle();
  A->selectTrack(1);
  a.settle();
  check(plus("add note effect").empty() && plus("add effect here").size() == 1, "an audio track has no place for note effects, only a \"+\" before its first effect");
  press(plus("add effect here")[0]);
  D->browser()->setQuery("limiter");
  a.settle();
  check(add("limit") && types(1) == "limit comp", "it adds before the first effect: " + types(1));
  (void)shown;
  // part 2: the four devices are in the list, Harmonize gets the chord lane, the Step Sequencer has its own tabs
  a.app->key({true, false, Key::Escape, 0});
  A->selectTrack(0);
  a.settle();
  press(plus("add note effect")[0]);
  std::string have;
  if (dev::QuickAdd* q = D->quickWindow()) for (int i = 0; i < (int)q->list()->count(); ++i) if (q->list()->at(i)->def) have += q->list()->at(i)->def->type + " ";
  bool four = true;
  for (const char* t : {"nharm ", "nseq ", "nbend ", "nlfo "}) four &= have.find(t) != std::string::npos;
  check(four, "Harmonize, Step Sequencer, Bend and Note LFO are among the note effects");
  check(add("nharm") && types(0).rfind("nharm", 0) == 0, "Harmonize is added: " + types(0));
  a.song()->setChords({{0, 4, 0, "maj"}, {4, 4, 9, "min"}, {8, 2, 7, "dom7"}});
  const std::string scene = fm::json::toText(fm::scene::build(a.song()->value(), fm::scene::Options{}));
  check(scene.find("\"hcl\":\"0,4,145;4,4,529;8,2,2212\"") != std::string::npos, "the scene gives Harmonize the chord lane as beat, length and notes");
  {
    // it knows every kind of chord the chord window offers; one from an older song keeps its major for those it did not know
    a.song()->setChords({{0, 4, 0, "m7b5"}, {4, 4, 9, "min"}});
    auto laneOf = [&](const Value& song) {
      const std::string s = fm::json::toText(fm::scene::build(song, fm::scene::Options{})), k = "\"hcl\":\"";
      const size_t i = s.find(k);
      return i == std::string::npos ? std::string("none") : s.substr(i + k.size(), s.find('"', i + k.size()) - i - k.size());
    };
    const Value now = a.song()->value(), fxs = now.get("tracks").at(0).get("fx"), h = fxs.at(0);
    const Value older = fm::objWith(h, fm::key("p"), fm::objWithout(h.get("p"), fm::key("kv")));
    const Value was = fm::objWith(now, fm::key("tracks"), fm::makeArr({fm::objWith(now.get("tracks").at(0), fm::key("fx"), fm::makeArr({older}))}));
    const Value kept = dev::fxValue(older, dev::stateOf(older, false));
    check(laneOf(now) == "0,4,1097;4,4,529" && laneOf(was) == "0,4,145;4,4,529" && !kept.get("p").find("kv"), "Harmonize knows a half-diminished chord, one from an older song keeps its sound: " + laneOf(now) + " / " + laneOf(was));
    a.song()->setChords({{0, 4, 0, "maj"}, {4, 4, 9, "min"}, {8, 2, 7, "dom7"}});
  }
  a.app->key({true, false, Key::Escape, 0});
  a.settle();
  press(plus("add note effect")[0]);
  check(add("nseq"), "the Step Sequencer is added");
  if (const auto* d = dev::Catalog::get().fx("nseq"))
    check(d->tabs.size() == 3 && d->tabs[0].name == "Play" && d->tabs[1].name == "Steps 1-8" && d->tabs[2].name == "Steps 9-16", "its tabs are Play and two with the pitches and levels of eight steps each");
  else check(false, "the Step Sequencer is in the catalog");
  a.png("plus-part2.png");
  a.app->key({true, false, Key::Escape, 0});
  a.settle();
}

// the devices stand close together, a gap opens under the pointer, and the row scrolls as one from edge to edge (Ilja, 23 Dec 2026)
void testCloseRow(const std::string& out) {
  seed(R"({"bpm":120,"master":0,"tracks":[{"id":"a","name":"Kick","kind":"inst","color":"#ff8a6a","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],
    "fx":[{"id":"c0","type":"filter","on":true,"p":{}},{"id":"c1","type":"comp","on":true,"p":{}},{"id":"c2","type":"clip","on":true,"p":{}}]},
    {"id":"b","name":"Audio","kind":"audio","color":"#3ecf8e","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]}]})", out + "/close.421");
  App a(out, out + "/close.421", 1500);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  auto* C = D->chain();
  A->selectTrack(0);
  a.settle();
  C->panel("inst")->showParams(false);  // short enough for several gaps on the screen
  C->panel("c0")->showParams(false);
  C->panel("c1")->showParams(false);
  a.settle(0.6);
  std::vector<dev::ChainPlus*> plus;
  auto find = [&] {
    plus.clear();
    std::function<void(ui::View*)> go = [&](ui::View* v) {
      if (v->describe() == "add note effect" || v->describe() == "add effect here") plus.push_back(static_cast<dev::ChainPlus*>(v));
      for (auto& k : v->children()) go(k.get());
    };
    go(C);
  };
  find();
  auto cards = [&] {  // the whole row, also what is scrolled away
    std::vector<SkRect> v{D->strip()->winRect()};
    for (auto& s : C->spots()) v.push_back(s.v->winRect());
    return v;
  };
  auto R = cards();
  bool close = R.size() == 5;
  for (size_t i = 1; i < R.size(); ++i) close &= std::fabs(R[i].left() - R[i - 1].right() - 8) < 0.6f;
  check(close, "the strip and the devices stand 8 points apart");
  check(plus.size() == 4, "a \"+\" in each gap: " + std::to_string(plus.size()));
  a.png("close-rest.png");
  auto move = [&](float x, float y) { a.app->pointer({PointerEvent::Move, x, y}); };
  {  // at rest only a small "+" floats between two devices, in the middle of the gap
    SkBitmap with, none;
    with.allocPixels(a.surf->imageInfo());
    none.allocPixels(a.surf->imageInfo());
    a.surf->readPixels(with, 0, 0);
    for (auto* p : plus) p->setHidden(false), p->set(p->note(), p->before(), false);
    a.settle(0.3);
    a.surf->readPixels(none, 0, 0);
    int off = 0, wide = 0;
    for (auto* p : plus) {
      const SkRect g = p->winRect();
      for (int y = (int)g.top(); y < (int)g.bottom(); ++y) for (int x = (int)g.left(); x < (int)g.right(); ++x) if (with.getColor(x, y) != none.getColor(x, y)) { ++off; wide += std::fabs(y + 0.5f - g.centerY()) > 7; }
      p->set(p->note(), p->before(), true);
    }
    check(off > 20 && off < 4 * 80 && wide == 0, "at rest a small \"+\" floats between the devices: " + std::to_string(off) + ", " + std::to_string(wide));
  }
  for (size_t i : {size_t(0), size_t(1), size_t(2)}) {
    const SkRect g = plus[i]->winRect();
    a.settle(1);  // the clock rested: the wait counts from the next frame
    move(g.centerX(), g.centerY() - 60);
    a.frame(); a.frame();
    check(cards() == R, "nothing moves at once on gap " + std::to_string(i));
    move(g.centerX(), g.top() - 60);
    a.settle(0.4);
    check(cards() == R, "a pointer that only passes over gap " + std::to_string(i) + " moves nothing");
    move(g.centerX(), g.centerY() + 70);
    float seam = 0;
    for (int f = 0; f < 30; ++f) { a.frame(); seam = std::max(seam, std::fabs(plus[i]->winRect().centerX() - g.centerX())); }
    auto O = cards();
    check(std::fabs(O[i + 1].left() - O[i].right() - 30) < 0.6f, "resting anywhere on gap " + std::to_string(i) + " opens it");
    check(seam < 0.6f && std::fabs(R[i].left() - O[i].left() - 11) < 0.6f && std::fabs(O[i + 1].left() - R[i + 1].left() - 11) < 0.6f, "the devices go apart to both sides, the seam stays under the pointer");
    check(plus[i]->hovered(), "the pointer is still on it");
    a.png("close-open-" + std::to_string(i) + ".png");
    const long still = a.frames;
    a.settle(0.5);
    check(a.frames - still <= 1, "open it takes no frames: " + std::to_string(a.frames - still));
    move(g.centerX() + 200, g.top() - 60);
    a.settle(0.6);
    check(cards() == R, "it closes again when the pointer leaves");
  }
  {  // the playhead never goes over "Add note effect" or the small "+" (Ilja, 26 Dec 2026), and still shows in the rest of the gap
    auto shot = [&](SkBitmap& b) { b.allocPixels(a.surf->imageInfo()); a.surf->readPixels(b, 0, 0); };
    auto over = [&](SkRect r, const std::string& png) {  // the points in r that change when the playhead stands in its middle; .second: those over the tracks
      const float x = r.centerX() - A->timeline()->winRect().left();
      A->locate(A->view().x0 + x / A->view().ppb);
      a.settle(0.4);
      SkBitmap on, off;
      shot(on);
      a.png(png);
      A->locate(A->view().x0 + (x + 260) / A->view().ppb);
      a.settle(0.4);
      shot(off);
      auto count = [&](const SkRect& q) { int n = 0; for (int y = (int)std::ceil(q.top()); y < (int)q.bottom(); ++y) for (int px = (int)std::ceil(q.left()); px < (int)q.right(); ++px) n += on.getColor(px, y) != off.getColor(px, y); return n; };
      const float foot = D->winRect().top();
      return std::pair(count(r), count(SkRect::MakeLTRB(r.left(), foot - 60, r.right(), foot - 20)));
    };
    for (size_t i : {size_t(0), size_t(2)}) {
      const std::string n = "gap " + std::to_string(i) + ": ";
      move(700, 200);
      a.settle(0.8);
      const SkRect g = plus[i]->winRect();
      if (i) {  // (the first gap stands left of the song's start here: no playhead gets there while it is closed)
        const auto sign = over(SkRect::MakeLTRB(g.left(), g.centerY() - 6, g.right(), g.centerY() + 6), "plus-playhead-rest-" + std::to_string(i) + ".png");
        check(sign.first == 0 && sign.second > 20, n + "the playhead stops at the small \"+\" (" + std::to_string(sign.first) + ", " + std::to_string(sign.second) + " over the tracks)");
        const auto gap = over(SkRect::MakeLTRB(g.left(), g.top() + 10, g.right(), g.centerY() - 20), "plus-playhead-gap.png");
        check(gap.first > 20, n + "beside it the song shows between the devices, with the playhead (" + std::to_string(gap.first) + ")");
      }
      move(g.centerX(), g.centerY() + 70);
      a.settle(0.6);
      const auto card = over(plus[i]->winRect(), "plus-playhead-open-" + std::to_string(i) + ".png");
      check(card.first == 0 && card.second > 20, n + "the playhead stops at the open card (" + std::to_string(card.first) + ", " + std::to_string(card.second) + " over the tracks)");
    }
    A->locate(0);
    move(700, 200);
    a.settle(1);
  }
  {  // found a little beyond the gap, over its whole height
    const SkRect g = plus[2]->winRect();
    check(a.app->ui().viewAt({g.left() - 3, g.centerY() - 60}) == plus[2], "the pointer finds the seam on the edge of the device before it");
    check(a.app->ui().viewAt({g.left() - 8, g.centerY()}) != plus[2] && a.app->ui().viewAt({g.right() + 5, g.centerY()}) != plus[2], "but not further in");
  }
  {  // with effect plug-ins on this computer an effect's place has two buttons, one over the other; before the instrument one
    dev::DeviceDef pl = *dev::Catalog::get().fx("limit");
    pl.type = "vst3~test";
    pl.name = "Test plug-in";
    pl.group = "VST3";
    pl.path = "/none.vst3";
    pl.uid = "0";
    dev::Catalog::setPlugins({pl});
    const SkRect g = plus[2]->winRect(), n = plus[0]->winRect();
    move(n.centerX(), n.centerY());
    a.settle(0.5);
    check(!plus[0]->both(), "before the instrument there is one button");
    a.png("plus-note.png");
    move(g.centerX(), g.centerY() + 50);
    a.settle(1);
    check(plus[2]->both(), "between effects there are two");
    a.png("plus-two.png");
    a.click({g.centerX(), g.centerY() + 50});
    a.settle(0.5);
    check(D->quickWindow() && D->quickWindow()->list()->count() == 1 && D->quickWindow()->list()->at(0)->def->plug(), "the lower one opens the small search with the plug-ins only");
    auto width = [&](int i) { return plus[(size_t)i]->winRect().width() / plus[(size_t)i]->winScale(); };
    move(700, 200);
    a.settle(1);
    check(std::fabs(width(2) - 30) < 0.6f && width(0) < 9 && width(1) < 9, "it stays expanded while the search is open for it, the others do not");
    a.png("plus-held.png");
    D->focus();  // away from the search field, whose caret blinks
    a.settle(0.7);
    const long held = a.frames;
    a.settle(1);
    check(a.frames - held <= 1, "and takes no frames: " + std::to_string(a.frames - held));
    D->quickWindow()->close();
    a.settle(0.5);
    const SkRect now = plus[2]->winRect();
    move(now.centerX(), now.centerY() - 50);
    a.settle(0.5);
    a.click({now.centerX(), now.centerY() - 50});
    a.settle(0.5);
    check(D->quickWindow() && D->quickWindow()->list()->count() > 40, "the upper one with every effect");
    D->quickWindow()->close();
    a.app->arrangement()->selectTrack(1);
    a.settle(0.5);
    a.app->arrangement()->selectTrack(0);
    a.settle(0.6);
    C->panel("inst")->showParams(false);
    find();
    move(plus[0]->winRect().centerX(), plus[0]->winRect().centerY());
    a.settle(0.6);
    a.click({plus[0]->winRect().centerX(), plus[0]->winRect().centerY()});
    move(700, 200);
    a.settle(0.6);
    check(width(0) > 29 && width(2) < 9, "another \"+\" takes over");
    a.png("plus-held-note.png");
    D->browser()->onAlso(*dev::Catalog::get().fx("nrep"), "");
    a.settle(0.6);
    find();
    check(C->spots().size() == 5 && plus.size() == 5 && width(1) > 29 && width(0) < 9, "after a note effect was added the place behind it stands open for the next one");
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle(0.6);
    find();
    check(width(0) > 29, "undone, it stands open before the instrument again");
    dev::Catalog::setPlugins({});
    if (dev::QuickAdd* q = D->quickWindow()) q->close();
    move(700, 200);
    a.settle(0.6);
    if (const auto now = cards(); now != R) {
      std::printf("     %zu cards, %zu before\n", now.size(), R.size());
      for (size_t i = 0; i < std::min(now.size(), R.size()); ++i) std::printf("     %.2f %.2f %.2f %.2f, before %.2f %.2f %.2f %.2f\n", now[i].left(), now[i].top(), now[i].right(), now[i].bottom(), R[i].left(), R[i].top(), R[i].right(), R[i].bottom());
    }
    check(cards() == R, "closed again");
  }
  {  // a device in the hand: the row opens where it lands
    auto ids = [&] { std::string s; for (auto& x : C->spots()) s += (s.empty() ? "" : " ") + x.id; return s; };
    auto gapOf = [&] { auto O = cards(); int k = -1; for (size_t i = 1; i < O.size(); ++i) if (O[i].left() - O[i - 1].right() > 40) k = (int)i - 1; return k; };
    auto hold = [&](SkPoint from, SkPoint to) {
      move(from.x(), from.y());
      a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
      for (int i = 1; i <= 10; ++i) { a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 10, from.y() + (to.y() - from.y()) * i / 10, 0, 1, 0}); a.frame(); }
      a.settle(0.4);
    };
    auto drop = [&](SkPoint p) { a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0}); a.settle(0.5); };
    check(ids() == "inst c0 c1 c2", "the row to start with: " + ids());
    const SkPoint rail{R[4].left() + 14, R[4].top() + 120}, onC0{R[2].left() + 30, R[2].centerY()}, onInst{R[1].left() + 30, R[1].centerY()};
    hold(rail, onC0);
    check(gapOf() == 1, "a device dragged along the row: the devices part before the filter, " + std::to_string(gapOf()));
    a.png("drag-row.png");
    const long still = a.frames;
    a.settle(0.5);
    check(a.frames - still <= 1 && gapOf() == 1, "held still it takes no frames and stays: " + std::to_string(a.frames - still));
    for (int f = 0; f < 12; ++f) { a.app->pointer({PointerEvent::Move, onInst.x(), onInst.y(), 0, 1, 0}); a.frame(); }
    a.settle(0.4);
    check(gapOf() == -1, "an effect opens nothing before the instrument");
    a.app->pointer({PointerEvent::Move, onC0.x(), onC0.y(), 0, 1, 0});
    a.settle(0.4);
    drop(onC0);
    check(ids() == "inst c2 c0 c1", "let go it stands there: " + ids());
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle();
    check(ids() == "inst c0 c1 c2", "one undo brings it back: " + ids());
    // out of the browser
    auto card = [&](const std::string& type) { SkRect r = SkRect::MakeEmpty(); for (auto* c : D->browser()->visibleCards()) if (c->def().type == type) r = c->winRect(); return r; };
    D->openBrowser(false);
    a.settle(0.6);
    const auto Q = cards();
    const SkRect lim = card("limit"), rep = card("nrep");
    const SkPoint before1{Q[3].left() + 30, Q[3].centerY()}, first{Q[1].left() + 30, Q[1].centerY()};
    check(!lim.isEmpty() && !rep.isEmpty(), "the browser shows a limiter and the note repeats");
    hold(lim.center(), before1);
    check(gapOf() == 2, "a device out of the browser opens the place it lands in, " + std::to_string(gapOf()));
    a.png("drag-browser.png");
    drop(before1);
    check(C->spots().size() == 5 && C->panel(C->spots()[2].id) && C->panel(C->spots()[2].id)->def().type == "limit", "and lands there: " + ids());
    check(D->browserOpen(), "the browser stays open");
    D->showDevice("");
    a.settle(0.6);
    hold(rep.center(), {cards()[2].centerX() + 30, first.y()});
    check(gapOf() == -1, "a note effect opens nothing after the instrument");
    a.app->pointer({PointerEvent::Move, first.x(), first.y(), 0, 1, 0});
    a.settle(0.4);
    check(gapOf() == 0, "but before it");
    a.png("drag-note.png");
    drop(first);
    check(!C->spots()[0].inst && C->panel(C->spots()[0].id)->def().type == "nrep", "the note effect stands before the instrument: " + ids());
    const size_t n = C->spots().size();
    hold(lim.center(), {700, 200});
    drop({700, 200});
    check(C->spots().size() == n && gapOf() == -1, "let go outside the row: nothing happens");
    D->closeBrowser();
    while (a.song()->history().undoSteps().size() > 0) a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle();
    find();
    check(ids() == "inst c0 c1 c2", "back to the start: " + ids());
  }
  C->panel("inst")->showParams(true);
  C->panel("c0")->showParams(true);
  a.settle(0.6);
  R = cards();
  const SkRect st = D->strip()->winRect();
  auto wheel = [&](float x, float y, float dx) {
    a.settle(0.4);
    move(x, y);
    ScrollEvent e{};
    e.x = x; e.y = y; e.dx = dx; e.precise = true;
    a.app->scroll(e);
    a.settle(0.1);
  };
  const double vol = D->strip()->vol();
  const SkRect fad = D->strip()->rect(dev::TrackStrip::Fader);
  wheel(st.left() + fad.centerX(), st.top() + fad.centerY(), -90);
  check(std::fabs(D->strip()->winRect().left() - st.left() + 90) < 1 && D->strip()->vol() == vol, "a sideways scroll on the strip moves the whole row, not the volume");
  check(std::fabs(cards()[1].left() - R[1].left() + 90) < 1, "the devices go with it");
  a.png("close-scrolled.png");
  const SkRect c = C->winRect();
  check(c.left() < 0.5f && c.right() > a.W - 0.5f, "the row goes from edge to edge of the window");
  auto px = [&](float x, float y) { SkPixmap pm; a.surf->peekPixels(&pm); return pm.getColor((int)x, (int)y); };
  check(a.app->ui().viewAt({1, c.centerY()}) && px(0, c.centerY()) != SK_ColorBLACK, "the strip is cut by the window's edge only");
  wheel(c.centerX(), c.top() + 3, -5000);
  a.png("close-end.png");
  check(D->strip()->winRect().right() < 0, "scrolled on, the strip is gone at the left");
  A->selectTrack(1);
  a.settle();
  check(D->strip()->winRect().left() >= 0, "another track starts at the beginning, with its strip");
  find();
  check(plus.empty(), "an empty chain has only + Add effect");
  a.png("close-empty.png");
}

// ---- the Sigil modulator: a dot on a shape, and a modulator's own dials moved like any knob
void testSigil(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  A->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
  auto mod = [&] { return mods().at(0); };
  auto num = [&](const char* k) { return mod().get("p").get(k).num(); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what, int button = 0) {
    ui::View* v = in(root, what);
    check(v, "there is \"" + what + "\"");
    if (v) a.click(v->winRect().center(), button);
  };
  auto drag = [&](std::vector<SkPoint> to, int clicks = 1) {
    a.app->pointer({PointerEvent::Move, to[0].x(), to[0].y()});
    a.app->pointer({PointerEvent::Down, to[0].x(), to[0].y(), 0, clicks, 0});
    for (size_t i = 1; i < to.size(); ++i) {
      a.app->pointer({PointerEvent::Move, to[i].x(), to[i].y(), 0, clicks, 0});
      a.frame();
    }
    a.app->pointer({PointerEvent::Up, to.back().x(), to.back().y(), 0, clicks, 0});
    a.settle();
  };
  auto E = [&] { return P()->modsColumn()->controls(); };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.png("sigil-menu.png");
  a.pick("Sigil");
  check(song::isSg(mod()) && E() && E()->sigil(), "a Sigil is added, its shape and controls show");
  if (!E() || !E()->sigil()) return;
  a.settle(2);
  a.png("sigil-empty.png");
  auto mapTo = [&](const char* key) { hit(E(), "Click here, then click any knob in the devices, also one of another modulator"); a.click(P()->dial(key)->winRect().center()); a.settle(); };
  mapTo("freq");
  mapTo("q");
  check(mod().get("routes").size() == 2 && mod().get("routes").at(0).get("at").str() == "x" && mod().get("routes").at(1).get("at").str() == "y", "the first output follows X, the second Y");
  // it rests, moves under the pointer, and follows the song
  a.app->pointer({PointerEvent::Move, 900, 300});
  a.settle(2);
  uint64_t d0 = E()->sigil()->drawn;
  a.settle(1);
  check(E()->sigil()->drawn == d0, "stopped and untouched it rests");
  const SkPoint mid = E()->sigil()->winRect().center();
  a.app->pointer({PointerEvent::Move, mid.x(), mid.y()});
  a.settle(1);
  const uint64_t dh = E()->sigil()->drawn - d0;
  check(dh > 15 && dh <= 33, "under the pointer it moves, at most 30 pictures a second (" + std::to_string(dh) + ")");
  a.app->pointer({PointerEvent::Move, 900, 300});
  A->play(0);
  a.settle(1);
  d0 = E()->sigil()->drawn;
  a.settle(1);
  const uint64_t dp = E()->sigil()->drawn - d0;
  const song::SgOut o0 = song::sgOut(mod(), 0);
  const auto now = E()->sigil()->dot(0).at, want = song::sgPlace(mod(), &o0, A->beatNow(), a.song()->tempo.secOf(A->beatNow()));
  check(dp > 10 && dp <= 33 && std::fabs(now.x - want.x) < .1 && std::fabs(now.y - want.y) < .1, "playing it stands at the song's own place, at most 30 pictures a second (" + std::to_string(dp) + ")");
  const auto L = A->knobLook("f:ta:f1:freq");
  check(L.mod.any && L.mod.live && L.mod.lo < -.3 && L.mod.hi > .3, "the knob shows the range and where it is now");
  a.png("sigil-play.png");
  A->stop();
  a.settle(.5);
  // an output: its value, speed, centre and place ahead
  hit(E(), song::kSgValues[0].tip);
  a.pick("Diagonal");
  check(mod().get("routes").at(0).get("at").str() == "g", "an output follows the Diagonal");
  hit(E(), "How many times as fast as the dot this knob travels");
  a.pick("4\xC3\x97");
  check(mod().get("routes").at(0).get("x").num() == 2, "four times as fast as the dot");
  if (auto* v = in(E(), "depth on Ahead")) { const SkPoint c = v->winRect().center(); drag({c, {c.x() + 10, c.y()}, {c.x() + 21, c.y()}}); }
  check(std::fabs(mod().get("routes").at(0).get("s").num() - .25) < .02, "a quarter lap ahead (" + std::to_string(mod().get("routes").at(0).get("s").num()) + ")");
  if (auto* v = in(E(), "depth on Centre")) { const SkPoint c = v->winRect().center(); drag({c, {c.x() + 5, c.y()}, {c.x() + 11, c.y()}}); }
  check(mod().get("routes").at(0).get("c").num() > .15, "its centre moves up (" + std::to_string(mod().get("routes").at(0).get("c").num()) + ")");
  a.png("sigil-outputs.png");
  // ---- how the dot moves
  hit(E(), "How the dot travels");
  a.settle(2);
  a.png("sigil-movement.png");
  hit(E(), "Which way the dot travels");
  a.pick("Back and forth");
  check(mod().get("p").get("dir").str() == "p", "the dot goes back and forth");
  hit(E(), "In time: a lap is a note length, and every bar of the song always sounds the same. Free: a speed in Hz");
  check(!mod().get("p").get("syn").boolean() && E()->dial("hz") && !E()->dial("sync"), "Free has a speed in Hz");
  hit(E(), "In time: a lap is a note length, and every bar of the song always sounds the same. Free: a speed in Hz");
  auto turn = [&](const char* key, float by) { const SkPoint c = E()->dial(key)->winRect().center(); drag({c, {c.x(), c.y() - by / 2}, {c.x(), c.y() - by}}); };
  const double sync0 = num("sync");
  turn("sync", 30);
  check(num("sync") < sync0, "Speed turned up: a lap is shorter (" + std::to_string(sync0) + " to " + std::to_string(num("sync")) + " beats)");
  auto noteLength = [&](const char* key, const char* kind, const char* name) {
    a.click(E()->dial(key)->winRect().center(), 1);
    check(a.find("Show automation") && a.find("Modulate with") && a.find("Note length"), std::string("the menu of ") + key + " has its lane, the modulators and the note lengths");
    for (const char* w : {"Note length", kind}) if (auto* v = a.find(w)) { const SkPoint c = v->winRect().center(); a.app->pointer({PointerEvent::Move, c.x(), c.y()}); a.settle(.6); }
    a.png(std::string("sigil-note-") + key + ".png");
    a.pick(name);
    a.settle(.5);
  };
  noteLength("sync", "Dotted", "1/4 dotted");
  check(!mod().get("p").get("syn").boolean() && std::fabs(num("hz") - 4 / 3.0) < 1e-6 && E()->dial("hz") && E()->dial("hz")->format(E()->dial("hz")->value()) == "1/4D", "a lap of a dotted quarter, which its own list does not have, is held in Hz and reads 1/4D");
  noteLength("hz", "Note length", "1/2");
  check(mod().get("p").get("syn").boolean() && num("sync") == 2 && E()->dial("sync"), "a lap of 1/2 is its own time again");
  turn("re", 60);
  check(num("re") > .1, "it waits at the corners");
  // ---- a dial of the Sigil is a knob: its menu, its lane, another modulator on it
  a.click(E()->dial("turn")->winRect().center(), 1);
  a.png("sigil-dial-menu.png");
  check(a.find("Show automation") && a.find("Back to the default"), "right click on one of its dials opens a knob's menu");
  a.pick("Show automation");
  const std::string sid(mod().get("id").str()), lane = "p:m:ta:" + sid + ":turn";
  bool shown = false;
  for (auto& l : a.song()->tracks[0].lanes) shown = shown || l.key == lane;
  check(shown, "Show automation opens its lane");
  a.settle(1);
  a.click(E()->dial("turn")->winRect().center(), 1);
  if (auto* v = a.find("Modulate with")) { const SkPoint c = v->winRect().center(); a.app->pointer({PointerEvent::Move, c.x(), c.y()}); a.settle(.6); }
  a.png("sigil-dial-mods.png");
  a.pick("New LFO");
  check(mods().size() == 2 && mods().at(1).get("type").str() == "lfo" && mods().at(1).get("routes").at(0).get("pid").str() == "m:ta:" + sid + ":turn", "a new LFO moves its Turn");
  a.settle(.5);
  check(E()->dial("turn") && E()->dial("turn")->look().mod && E()->dial("turn")->look().lo < -.3, "the dial shows how far");
  a.png("sigil-modulated.png");
  // the Sigil moves the LFO? That LFO moves the Sigil: refused
  { const size_t n = mod().get("routes").size(); D->openModulators("f1"); a.settle(); D->modulatorsView()->select(0); a.settle(); D->modulatorsView()->addPid("m:ta:" + std::string(mods().at(1).get("id").str()) + ":amt"); a.settle(); check(mod().get("routes").size() == n, "a circle of modulators is refused"); a.png("sigil-tab.png"); D->openModulators("f1"); a.settle(); }
  // ---- the shape, and drawing one
  hit(E(), "The shape, and drawing your own");
  hit(E(), "The shape the dot travels on");
  a.png("sigil-shapes.png");
  a.pick("Star");
  check(mod().get("p").get("sa").str() == "star", "a star");
  a.settle(2);
  a.png("sigil-shape.png");
  hit(E(), "Draw your own shape in the picture, or move its points");
  check(E()->sigil()->drawing() == 'a' && E()->sigil()->points().size() == 20, "the star's ten corners are its points (" + std::to_string(E()->sigil()->points().size() / 2) + ")");
  a.png("sigil-draw-star.png");
  auto at = [&](double x, double y) { const SkPoint p = E()->sigil()->toView(x, y); const SkRect r = E()->sigil()->winRect(); return SkPoint{r.left() + p.x(), r.top() + p.y()}; };
  drag({at(0, 1), at(.1, .8), at(.3, .6)});
  check(mod().get("p").get("sa").str() == "own" && mod().get("p").get("da").size() == 20 && std::fabs(mod().get("p").get("da").at(0).num() - .3) < .03, "a dragged corner makes it an own shape");
  check(in(E(), "The shape the dot travels on") && song::sgShapeName(mod().get("p"), 'a') == "Own drawing", "and its name says so");
  { std::vector<SkPoint> l; for (int i = 0; i <= 60; ++i) { const double t = i / 60.0 * 2 * 3.14159265; l.push_back(at(.5 * std::sin(t) * (1 + .5 * std::cos(3 * t)) - .02, .5 * std::cos(t) * (1 + .5 * std::cos(3 * t)) - .13)); } drag(l); }
  const size_t pts = E()->sigil()->points().size() / 2;
  check(pts > 8 && pts <= 64 && mod().get("p").get("da").size() == pts * 2, "a line drawn on the ground is the new shape (" + std::to_string(pts) + " points)");
  a.png("sigil-drawn.png");
  { const auto xy = E()->sigil()->points(); const SkPoint p = at(xy[4], xy[5]); drag({p, p}, 2); }
  check(E()->sigil()->points().size() / 2 == pts - 1, "a double-click takes a point away");
  a.settle(.6);  // (edits within 0.3 s of each other are one step)
  { const auto xy = E()->sigil()->points(); size_t best = 0; double most = 0; for (size_t i = 0; i + 3 < xy.size(); i += 2) if (const double d = std::hypot(xy[i] - xy[i + 2], xy[i + 1] - xy[i + 3]); d > most) { most = d; best = i; } const SkPoint p = at((xy[best] + xy[best + 2]) / 2, (xy[best + 1] + xy[best + 3]) / 2); drag({p, p}, 2); }
  check(E()->sigil()->points().size() / 2 == pts, "on the line it adds one");
  a.settle(.6);
  a.song()->undo(); A->edited(true); a.settle();
  check(E()->sigil()->points().size() / 2 == pts - 1, "Undo works on a drawing");
  hit(E(), "Draw your own shape in the picture, or move its points");
  hit(E(), "The shape that Morph goes to");
  a.pick("Heart");
  turn("mo", 75);
  check(mod().get("p").get("sb").str() == "heart" && num("mo") > .2, "a second shape, and Morph on the way to it");
  a.settle(2);
  a.png("sigil-morph.png");
  hit(E(), "Ready-made movements. Your outputs and your drawings stay as they are");
  a.png("sigil-presets.png");
  a.pick("Pyramid steps");
  check(mod().get("p").get("sa").str() == "pyramid" && mod().get("p").get("da").size() == (pts - 1) * 2 && mod().get("routes").size() == 2, "a ready-made movement keeps the outputs and the drawing");
  hit(E(), "The knobs it moves");
  D->openModulators("f1");
  a.settle();
  D->modulatorsView()->select(0);
  a.settle();
  for (const auto& k : song::knobsOf(a.song()->value().get("tracks"), 0)) D->modulatorsView()->addPid(k.pid);
  a.settle();
  check(mod().get("routes").size() == 8, "at most eight outputs");
  D->openModulators("f1");
  a.settle();
  A->play(0);
  a.settle(1.5);
  a.png("sigil-eight.png");
  A->stop();
  std::string err;
  check(a.song()->save(out + "/sigil.421", err), "the song saves");
  song::Song b;
  check(b.open(out + "/sigil.421", err) && b.value().get("tracks").at(0).get("mods").at(0).get("routes").size() == 8 && b.value().get("tracks").at(0).get("mods").at(0).get("p").get("da").size() == (pts - 1) * 2, "and opens again with all of it " + err);
}

void testWeather(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  A->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
  auto mod = [&] { return mods().at(0); };
  auto num = [&](const char* k) { return mod().get("p").get(k).num(); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what) {
    ui::View* v = in(root, what);
    check(v, "there is \"" + what + "\"");
    if (v) a.click(v->winRect().center(), 0);
  };
  auto drag = [&](std::vector<SkPoint> to, int clicks = 1) {
    a.app->pointer({PointerEvent::Move, to[0].x(), to[0].y()});
    a.app->pointer({PointerEvent::Down, to[0].x(), to[0].y(), 0, clicks, 0});
    for (size_t i = 1; i < to.size(); ++i) {
      a.app->pointer({PointerEvent::Move, to[i].x(), to[i].y(), 0, clicks, 0});
      a.settle(.1);
    }
    a.app->pointer({PointerEvent::Up, to.back().x(), to.back().y(), 0, clicks, 0});
    a.settle();
  };
  auto E = [&] { return P()->modsColumn()->controls(); };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.png("weather-menu.png");
  a.pick("Weather");
  check(song::isWt(mod()) && E() && E()->weather(), "a Weather is added, its map and forecast show");
  if (!E() || !E()->weather()) return;
  auto W = [&] { return E()->weather(); };
  a.settle(2);
  a.png("weather-empty.png");
  auto mapTo = [&](const char* key) { hit(E(), "Click here, then click any knob in the devices, also one of another modulator"); a.click(P()->dial(key)->winRect().center()); a.settle(); };
  mapTo("freq");
  mapTo("q");
  check(mod().get("routes").size() == 2 && mod().get("routes").at(0).get("at").str() == "wind" && mod().get("routes").at(1).get("at").str() == "warm", "the first output gets the wind, the second the warmth");
  // it rests, moves under the pointer, and follows the song
  a.app->pointer({PointerEvent::Move, 900, 300});
  a.settle(2);
  uint64_t d0 = W()->drawn;
  a.settle(1);
  check(W()->drawn == d0, "stopped and untouched it rests");
  const SkPoint mid = W()->winRect().center();
  a.app->pointer({PointerEvent::Move, mid.x(), mid.y()});
  a.settle(1);
  const uint64_t dh = W()->drawn - d0;
  check(dh > 15 && dh <= 33, "under the pointer it moves, at most 30 pictures a second (" + std::to_string(dh) + ")");
  a.app->pointer({PointerEvent::Move, 900, 300});
  A->play(0);
  a.settle(1);
  d0 = W()->drawn;
  a.settle(1);
  const uint64_t dp = W()->drawn - d0;
  const double b = A->beatNow(), want = song::wtWay(mod().get("p"), b, a.song()->tempo.secOf(b));
  check(dp > 10 && dp <= 33 && std::fabs(W()->sight().t - want) < .02, "playing it stands at the song's own place, at most 30 pictures a second (" + std::to_string(dp) + ")");
  const auto L = A->knobLook("f:ta:f1:freq");
  check(L.mod.any && L.mod.live && L.mod.hi > .3, "the knob shows the range and where it is now");
  a.png("weather-play.png");
  A->stop();
  a.settle(.5);
  // the cross and the forecast in the hand
  auto at = [&](double x, double y) { const SkRect r = W()->winRect(), m = W()->map(); return SkPoint{r.left() + (float)x * m.width(), r.top() + (1 - (float)y) * m.height()}; };
  drag({at(.5, .4), at(.4, .5), at(.25, .7)});
  check(std::fabs(num("px") - .25) < .02 && std::fabs(num("py") - .7) < .02, "a drag on the map moves the place");
  a.settle(.6);
  { const SkRect r = W()->winRect(), f = W()->forecast(); const SkPoint c{r.left() + f.centerX(), r.centerY()}; drag({c, {c.x() - 20, c.y()}, {c.x() - 45, c.y()}}); }
  const double ph = num("ph");
  check(ph > .5 && ph < 2, "a drag on the forecast brings the weather earlier (" + std::to_string(ph) + " lows)");
  a.settle(.6);
  a.song()->undo(); A->edited(true); a.settle();
  check(num("ph") == 0 && std::fabs(num("px") - .25) < .02, "one step of Undo each");
  a.png("weather-place.png");
  // a pull on the map while the lanes record: both lanes, one step
  const std::string id(mod().get("id").str()), lx = "m:ta:" + id + ":px", ly = "m:ta:" + id + ":py";
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
  A->play(0);
  a.settle(.3);
  { std::vector<SkPoint> l; for (int i = 0; i <= 16; ++i) l.push_back(at(.25 + i * .03, .7 - i * .03)); drag(l); }
  a.settle(.3);
  A->stop();
  a.settle(.3);
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
  auto& PA = a.song()->pauto;
  check(PA.count(lx) && PA.count(ly) && PA[lx].size() > 2 && PA[ly].size() > 2, "a pull while the song records writes both lanes");
  if (PA.count(lx) && PA.count(ly) && !PA[lx].empty() && !PA[ly].empty()) {
    double x1 = 0, y1 = 1;
    for (auto& p : PA[lx]) x1 = std::max(x1, p.v);
    for (auto& p : PA[ly]) y1 = std::min(y1, p.v);
    check(std::fabs(x1 - .73) < .03 && std::fabs(y1 - .22) < .03 && std::fabs(PA[lx].front().b - PA[ly].front().b) < .1, "from the same moment, as far as the hand went (" + std::to_string(x1) + ", " + std::to_string(y1) + ")");
  }
  a.png("weather-recorded.png");
  a.song()->undo(); A->edited(true); a.settle();
  check(!PA.count(lx) && !PA.count(ly), "and one Undo takes both away");
  // an output
  hit(E(), song::kWtValues[0].tip);
  a.png("weather-values.png");
  a.pick("Drops");
  check(mod().get("routes").at(0).get("at").str() == "drops", "an output gets single drops");
  if (auto* v = in(E(), "depth on Ahead")) { const SkPoint c = v->winRect().center(); drag({c, {c.x() + 20, c.y()}, {c.x() + 42, c.y()}}); }
  check(std::fabs(mod().get("routes").at(0).get("s").num() - .5) < .03, "half a low ahead (" + std::to_string(mod().get("routes").at(0).get("s").num()) + ")");
  // the tabs
  hit(E(), "How stormy it is and how fast it passes");
  a.settle(1);
  a.png("weather-weather.png");
  auto turn = [&](const char* key, float by) { ui::View* v = E()->dial(key); check(v, std::string("a dial ") + key); if (!v) return; const SkPoint c = v->winRect().center(); drag({c, {c.x(), c.y() - by / 2}, {c.x(), c.y() - by}}); };
  turn("storm", 60);
  check(num("storm") > .7, "Storm is turned up");
  const double s0 = num("sync");
  turn("sync", 40);
  check(num("sync") < s0, "Pace turned up: a low passes faster");
  hit(E(), "The next sky");
  check(num("sky") == 31, "the next sky");
  hit(E(), "In time: a low passes in a note length, and every bar of the song always has the same weather. Free: a speed in Hz");
  check(E()->dial("hz") && !E()->dial("sync"), "Free has a speed in Hz");
  hit(E(), "Where it is listened to, and the single drops");
  a.settle(1);
  check(E()->dial("px") && E()->dial("py") && E()->dial("dlen"), "the place and the drops have dials");
  hit(E(), "The grid that single drops fall on");
  a.pick("1/8");
  check(num("dg") == .5, "drops on eighths");
  hit(E(), "Drops fall a little after the grid, never twice the same way, but the same each time the song plays");
  check(mod().get("p").get("lo").boolean(), "and a little loose");
  a.png("weather-drops.png");
  // the drops as notes: on an empty track over the loop
  {
    song::Song& S = *a.song();
    const size_t n = S.tracks.size();
    for (size_t t = 0; t < n; ++t) {
      if (S.tracks[t].kind == "audio" || S.tracks[t].bus || S.tracks[t].group) continue;
      std::string why;
      Value rainy = fm::objWith(mod(), fm::key("p"), fm::objWith(mod().get("p"), fm::key("syn"), Value::boolean(true)));
      const std::string id = song::wtNotes(S, (int)t, rainy, 400, 464, &why);
      const auto N = id.empty() ? std::vector<song::Song::ENote>() : S.clipNotes(id);
      bool on = !N.empty();
      for (auto& q : N) on = on && song::wtValue(rainy, {al::weather::DROPS}, 400 + q.s + .02, S.tempo.secOf(400 + q.s + .02)) > (q.v - .3) / .65 * .5;
      check(on && N.size() > 5, "the drops as notes fall where the forecast has them, " + std::to_string(N.size()) + " in 16 bars " + why);
      check(song::wtNotes(S, (int)t, rainy, 410, 420, &why).empty() && !why.empty(), "and never over a clip");
      S.undo();
      int ti, ci;
      check(!S.findClip(id, ti, ci), "one Undo takes them away");
      break;
    }
    A->edited(true);
    a.settle();
  }
  hit(E(), "Ready-made weather. Your outputs stay as they are");
  a.png("weather-presets.png");
  a.pick("Hurricane");
  check(num("storm") == 1 && mod().get("routes").size() == 2, "a ready-made weather keeps the outputs");
  hit(E(), "The knobs it moves");
  D->openModulators("f1");
  a.settle();
  D->modulatorsView()->select(0);
  a.settle();
  for (const auto& k : song::knobsOf(a.song()->value().get("tracks"), 0)) D->modulatorsView()->addPid(k.pid);
  a.settle();
  check(mod().get("routes").size() == 8, "at most eight outputs");
  a.png("weather-tab.png");
  D->openModulators("f1");
  a.settle();
  A->play(0);
  a.settle(1.5);
  a.png("weather-eight.png");
  A->stop();
  std::string err;
  check(a.song()->save(out + "/weather.421", err), "the song saves");
  song::Song c;
  check(c.open(out + "/weather.421", err) && c.value().get("tracks").at(0).get("mods").at(0).get("routes").size() == 8 && c.value().get("tracks").at(0).get("mods").at(0).get("p").get("sky").num() == num("sky"), "and opens again with all of it " + err);
}

// ---- the Tide modulator: water with a float for every knob
void testTide(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  A->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mod = [&] { return a.song()->value().get("tracks").at(0).get("mods").at(0); };
  auto num = [&](const char* k) { return mod().get("p").get(k).num(); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what) {
    ui::View* v = in(root, what);
    check(v, "there is \"" + what + "\"");
    if (v) a.click(v->winRect().center());
  };
  auto drag = [&](std::vector<SkPoint> to) {
    a.app->pointer({PointerEvent::Move, to[0].x(), to[0].y()});
    a.app->pointer({PointerEvent::Down, to[0].x(), to[0].y(), 0, 1, 0});
    for (size_t i = 1; i < to.size(); ++i) { a.app->pointer({PointerEvent::Move, to[i].x(), to[i].y(), 0, 1, 0}); a.frame(); }
    a.app->pointer({PointerEvent::Up, to.back().x(), to.back().y(), 0, 1, 0});
    a.settle();
  };
  auto E = [&] { return P()->modsColumn()->controls(); };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.png("tide-menu.png");
  a.pick("Tide");
  check(song::isTm(mod()) && E() && E()->tide(), "a Tide is added, its water and controls show");
  if (!E() || !E()->tide()) return;
  a.settle(2);
  a.png("tide-empty.png");
  for (const char* key : {"freq", "q"}) { hit(E(), "Click here, then click any knob in the devices, also one of another modulator"); a.click(P()->dial(key)->winRect().center()); a.settle(); }
  const Value R = mod().get("routes");
  check(R.size() == 2 && R.at(0).get("at").str() == "h" && std::fabs(R.at(0).get("s").num() - R.at(1).get("s").num()) > .3, "two floats, far from each other");
  a.app->pointer({PointerEvent::Move, 900, 300});
  a.settle(2);
  uint64_t d0 = E()->tide()->drawn;
  a.settle(1);
  check(E()->tide()->drawn == d0, "stopped and untouched the water rests");
  A->play(0);
  a.settle(1);
  d0 = E()->tide()->drawn;
  a.settle(1);
  const uint64_t dp = E()->tide()->drawn - d0;
  const double v = E()->tide()->value(0), want = al::tidemod::value(song::tmSea(mod().get("p")), song::tmOut(mod(), 0).s, song::tmCycles(mod().get("p"), A->beatNow(), 0), 0, 0);
  check(dp > 10 && dp <= 33 && std::fabs(v - want) < .1, "playing it stands at the song's own place, at most 30 pictures a second (" + std::to_string(dp) + ")");
  const auto L = A->knobLook("f:ta:f1:freq");
  check(L.mod.any && L.mod.live && L.mod.lo < -.3 && L.mod.hi > .3, "the knob shows the range and where it is now");
  a.png("tide-play.png");
  A->stop();
  a.settle(.5);
  // a float dragged along the water, and the water itself
  auto at = [&](SkPoint p) { const SkRect r = E()->tide()->winRect(); return SkPoint{r.left() + p.x(), r.top() + p.y()}; };
  const double s0 = mod().get("routes").at(0).get("s").num();
  const SkPoint f = at(E()->tide()->floatAt(0));
  drag({f, {f.x() + 15, f.y()}, {f.x() + 42, f.y()}});
  check(std::fabs(mod().get("routes").at(0).get("s").num() - s0 - .2) < .02, "a dragged float has a new place (" + std::to_string(mod().get("routes").at(0).get("s").num()) + ")");
  const double ph0 = num("ph");
  const SkPoint free = at({120, 150});
  drag({free, {free.x() + 10, free.y() - 5}, {free.x() + 30, free.y() - 15}});
  check(num("ph") != ph0 && num("lv") > .1, "the dragged water has another start and level (" + std::to_string(num("ph")) + ", " + std::to_string(num("lv")) + ")");
  hit(E(), song::kTmValues[0].tip);
  a.pick("Over the line");
  check(mod().get("routes").at(0).get("at").str() == "o", "an output only follows what is over the line");
  hit(E(), "Pitch and frequency knobs move in steps of the song's scale, counted from where the knob stands. The song needs a key");
  check(mod().get("p").get("key").boolean(), "In key");
  a.png("tide-outputs.png");
  hit(E(), "How the waves run");
  a.settle(1);
  a.png("tide-water.png");
  auto turn = [&](const char* key, float by) { const SkPoint c = E()->dial(key)->winRect().center(); drag({c, {c.x(), c.y() - by / 2}, {c.x(), c.y() - by}}); };
  for (const char* key : {"sync", "wa", "ri", "de", "re", "lv", "ph", "q", "amt"}) check(E()->dial(key), std::string("its dial ") + key);
  const double wa0 = num("wa");
  turn("wa", 40);
  check(num("wa") > wa0, "more waves");
  hit(E(), "Which way the waves run");
  a.pick("To the left");
  check(mod().get("p").get("dir").str() == "l", "they run to the left");
  hit(E(), "Notes or a sound throw stones in, and their rings move the knobs");
  turn("st", 80);
  check(num("st") > .2, "stones");
  hit(E(), "What throws the stones");
  a.pick("Every hit in a sound");
  check(mod().get("p").get("by").str() == "s" && in(E(), "The track whose hits throw the stones"), "a sound throws them");
  a.settle(1);
  a.png("tide-stones.png");
  hit(E(), "Ready-made waters. Your outputs stay as they are");
  a.png("tide-presets.png");
  a.pick("Standing wave");
  check(num("re") == 1 && mod().get("routes").size() == 2, "a ready-made water keeps the outputs");
  hit(E(), "The knobs it moves, a float for each");
  D->openModulators("f1");
  a.settle();
  D->modulatorsView()->select(0);
  a.settle();
  for (const auto& k : song::knobsOf(a.song()->value().get("tracks"), 0)) D->modulatorsView()->addPid(k.pid);
  a.settle();
  check(mod().get("routes").size() == 8, "at most eight floats");
  D->openModulators("f1");
  a.settle();
  A->play(0);
  a.settle(1.5);
  a.png("tide-eight.png");
  A->stop();
  std::string err;
  check(a.song()->save(out + "/tide.421", err), "the song saves");
  song::Song b;
  check(b.open(out + "/tide.421", err) && b.value().get("tracks").at(0).get("mods").at(0).get("routes").size() == 8 && b.value().get("tracks").at(0).get("mods").at(0).get("p").get("re").num() == 1, "and opens again with all of it");
}

// ---- the tools and shapes behind an LFO, looping envelopes, In key and copies (25 Dec 2026)
void testMovement(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  A->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what) {
    ui::View* v = in(root, what);
    check(v, "there is \"" + what + "\"");
    if (v) a.click(v->winRect().center());
  };
  auto E = [&] { return P()->modsColumn()->controls(); };
  auto p = [&](size_t i) { return mods().at(i).get("p"); };
  const std::string kTool = "Changes the wave before it moves the knobs. The faint line is the wave without it", kTool2 = "A second tool, after the first one", kKey = "The pitch it moves goes from note to note of the song and never stands between them",
                    kCopy = "Makes a second modulator that follows this one, with one difference. Change this one and the copy changes too";
  auto fits = [&](const char* what) {  // nothing of the controls sticks out
    bool ok = true;
    SkRect r = E()->winRect();
    if (ui::View* m = in(E(), "Choose a knob this modulator moves (or right-click a dial)")) while (m && m->parent() != E()) m = m->parent(), r.fBottom = std::min(r.fBottom, m->winRect().top());  // the knobs it moves lie under the controls
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (v->hidden() || v->tip == "Choose a knob this modulator moves (or right-click a dial)" || v->tip == "Stop moving this knob" || v->tip.rfind("Depth on", 0) == 0) return; if (!v->tip.empty() && v != E() && !r.makeOutset(1, 1).contains(v->winRect())) { ok = false; std::printf("  sticks out: %s\n", v->tip.c_str()); } for (auto& k : v->children()) go(k.get()); };
    go(E());
    check(ok, std::string("everything fits: ") + what);
  };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.pick("LFO");
  a.settle(1);
  check(E() && !in(E(), kKey) && !in(E(), kTool2), "an LFO without a target: no In key, one tool button");
  if (!E()) return;
  E()->addPid("f:ta:f1:freq");
  a.settle();
  hit(E(), kTool);
  a.png("move-tools.png");
  a.pick("Spring");
  hit(E(), kTool2);
  a.pick("Fold");
  check(p(0).get("f1").str() == "spring" && p(0).get("f2").str() == "fold" && E()->dial("a1") && E()->dial("a2"), "two tools, a dial each");
  hit(E(), "Wave shape");
  a.png("move-shapes.png");
  a.pick("Alternate");
  check(p(0).get("sh").num() == 9 && E()->dial("sa"), "a new shape has a Shape dial");
  hit(E(), kKey);
  a.pick("The song's key");
  check(p(0).get("key").num() == 1, "In key is there for the filter's frequency");
  a.settle(1);
  a.png("move-lfo.png");
  fits("LFO with two tools, a shape and In key");
  hit(E(), kCopy);
  a.png("move-copy-menu.png");
  a.pick("Later");
  a.settle(1);
  check(mods().size() == 2 && mods().at(1).get("of").str() == mods().at(0).get("id").str() && E() && E()->dial("by") && !E()->dial("sync"), "a copy opens with its Later dial and nothing of the first one's");
  E()->addPid("f:ta:f1:q");
  a.settle();
  a.png("move-copy.png");
  fits("a copy");
  A->play(0);
  a.settle(1.2);
  check(A->knobLook("f:ta:f1:q").mod.any && A->knobLook("f:ta:f1:q").mod.live, "the copy's knob moves");
  a.png("move-play.png");
  A->stop();
  a.settle(.5);
  // the first one goes: the copy stays as it is
  const ui::View* bin = nullptr;
  std::function<void(ui::View*)> find = [&](ui::View* v) { if (!bin && v->tip == "Remove this modulator (undo brings it back)") bin = v; for (auto& k : v->children()) find(k.get()); };
  find(P());
  if (bin) a.click(bin->winRect().center());
  a.settle(1);
  check(mods().size() == 1 && !mods().at(0).get("of").isStr() && p(0).get("f1").str() == "spring" && p(0).get("how").str() == "later", "the first one removed, the copy has its settings");
  a.png("move-alone.png");
  fits("a copy that stands alone");
  std::string err;
  check(a.song()->save(out + "/movement.421", err), "the song saves");
  song::Song b;
  check(b.open(out + "/movement.421", err) && b.value().get("tracks").at(0).get("mods").at(0).get("p").get("f2").str() == "fold", "and opens again with it");
  for (const char* t : {"Random", "Steps", "Envelope"}) {
    hit(P(), "add a modulator");
    a.pick(t);
    a.settle(1);
    E()->addPid("f:ta:f1:freq");
    a.settle();
    if (std::string(t) == "Envelope") { hit(E(), "Loop: attack, decay and release again and again while the note is held. Loop, no sustain: attack, then decay down to nothing, again and again"); a.pick("Loop"); }
    else { hit(E(), kTool); a.pick(std::string(t) == "Steps" ? "Smooth" : "Ripple"); hit(E(), kTool2); a.pick("Mirror"); }
    a.settle(1);
    a.png("move-" + std::string(t) + ".png");
    fits(t);
  }
  D->openModulators("f1");
  a.settle();
  D->modulatorsView()->select(0);
  a.settle(1);
  a.png("move-tab.png");
}

void testMorph(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* D = a.dock();
  a.app->arrangement()->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mod = [&] { return a.song()->value().get("tracks").at(0).get("mods").at(0); };
  auto dots = [&] { return mod().get("p").get("dots"); };
  auto num = [&](const char* k) { return mod().get("p").get(k).num(); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what) { ui::View* v = in(root, what); check(v, "there is \"" + what + "\""); if (v) a.click(v->winRect().center(), 0); a.settle(); };
  auto E = [&] { return P()->modsColumn()->controls(); };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.pick("Morph pad");
  check(song::isMp(mod()) && E() && E()->morph(), "a Morph pad is added");
  if (!E() || !E()->morph()) return;
  a.settle(1);
  a.png("morph-empty.png");
  auto at = [&](double x, double y) { const SkPoint q = E()->morph()->toView(x, y); const SkRect r = E()->morph()->winRect(); return SkPoint{r.left() + q.x(), r.top() + q.y()}; };
  auto press = [&](std::vector<SkPoint> to, int clicks = 1, int button = 0) {
    a.app->pointer({PointerEvent::Move, to[0].x(), to[0].y()});
    a.app->pointer({PointerEvent::Down, to[0].x(), to[0].y(), button, clicks, 0});
    for (size_t i = 1; i < to.size(); ++i) { a.app->pointer({PointerEvent::Move, to[i].x(), to[i].y(), button, clicks, 0}); a.settle(.05); }
    a.app->pointer({PointerEvent::Up, to.back().x(), to.back().y(), button, clicks, 0});
    a.settle();
  };
  const double f0 = a.param(0, 0, "freq").num();
  press({at(.2, .8)});
  press({at(.2, .8)}, 2);
  check(dots().size() == 1 && std::fabs(num("px") - .2) < .02 && std::fabs(num("py") - .8) < .02, "a double-click keeps the sound as a dot there");
  P()->setValue("freq", f0 > 2000 ? 300 : 6000);
  a.settle();
  press({at(.8, .25)});
  press({at(.8, .25)}, 2);
  check(dots().size() == 2 && mod().get("routes").size() == 1 && std::fabs(a.param(0, 0, "freq").num() - f0) < f0 * .001, "the changed device is the second dot, its own dial is back");
  const uint64_t d0 = E()->morph()->drawn;
  a.settle(1);
  check(E()->morph()->drawn == d0, "untouched it rests");
  press({at(.8, .25), at(.6, .4), at(.5, .5)});
  check(std::fabs(num("px") - .5) < .02 && std::fabs(num("py") - .5) < .02 && dots().size() == 2, "dragged from a dot the finger glides away from it");
  a.png("morph-two.png");
  press({at(.2, .8), at(.15, .6)});
  check(std::fabs(dots().at(0).get("x").num() - .15) < .02 && std::fabs(num("px") - .5) < .02, "a dot is dragged, the finger stays");
  press({at(.15, .6)});
  check(std::fabs(num("px") - .15) < .02, "a click on a dot takes the finger there");
  hit(E(), "Five dots at once: from the device's own presets, or variations of the sound as it is now");
  a.png("morph-menu.png");
  a.pick("Cousins");
  check(dots().size() == 5 && mod().get("routes").size() >= 2, "Fill the pad makes five dots");
  press({at(.5, .5), at(.62, .55), at(.7, .6)});
  a.app->pointer({PointerEvent::Move, 1500, 200});
  a.settle(.5);
  a.png("morph-five.png");
  press({at(.12, .15)}, 1, 1);
  check(a.find("Store this sound here") && a.find("Rename"), "right click on a dot has its menu");
  a.pick("Remove");
  check(dots().size() == 4, "Remove takes the dot away");
}

void testWeb(const std::string& out, const std::string& file) {
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  App a(out, file, 2400);
  auto* A = a.app->arrangement();
  auto* D = a.dock();
  A->selectTrack(0);
  a.settle();
  auto P = [&] { return D->chain()->panel("f1"); };
  auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
  auto mod = [&] { return mods().at(0); };
  auto num = [&](const char* k) { return mod().get("p").get(k).num(); };
  std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
    return nullptr;
  };
  auto hit = [&](ui::View* root, const std::string& what) {
    ui::View* v = in(root, what);
    check(v, "there is \"" + what + "\"");
    if (v) a.click(v->winRect().center(), 0);
  };
  auto drag = [&](std::vector<SkPoint> to, int clicks = 1) {
    a.app->pointer({PointerEvent::Move, to[0].x(), to[0].y()});
    a.app->pointer({PointerEvent::Down, to[0].x(), to[0].y(), 0, clicks, 0});
    for (size_t i = 1; i < to.size(); ++i) {
      a.app->pointer({PointerEvent::Move, to[i].x(), to[i].y(), 0, clicks, 0});
      a.settle(.1);
    }
    a.app->pointer({PointerEvent::Up, to.back().x(), to.back().y(), 0, clicks, 0});
    a.settle();
  };
  auto E = [&] { return P()->modsColumn()->controls(); };
  hit(P(), "Show this device's modulators");
  hit(P(), "add a modulator");
  a.png("web-menu.png");
  a.pick("Web");
  check(song::isWb(mod()) && E() && E()->web(), "a Web is added, its net shows");
  if (!E() || !E()->web()) return;
  auto W = [&] { return E()->web(); };
  a.settle(2);
  a.png("web-empty.png");
  auto mapTo = [&](const char* key) { hit(E(), "Click here, then click any knob in the devices, also one of another modulator"); a.click(P()->dial(key)->winRect().center()); a.settle(); };
  mapTo("freq");
  mapTo("q");
  check(mod().get("routes").size() == 2 && mod().get("routes").at(0).get("kn").num() == 1 && mod().get("routes").at(1).get("kn").num() == 2, "every output hangs on a knot of its own");
  a.app->pointer({PointerEvent::Move, 900, 300});
  a.settle(12);
  uint64_t d0 = W()->drawn;
  a.settle(1);
  check(W()->drawn == d0, "stopped and untouched it rests");
  a.png("web-rest.png");
  // pull a knot, hold it, let go
  auto at = [&](int k) { const auto N = song::wbNet(mod().get("p")); const auto p = W()->knot(k); const SkPoint q = W()->toView(N->x[k] + p.x, N->y[k] + p.y); const SkRect r = W()->winRect(); return SkPoint{r.left() + q.x(), r.top() + q.y()}; };
  a.app->pointer({PointerEvent::Move, 900, 300});
  {
    const SkPoint c = at(1);
    a.app->pointer({PointerEvent::Move, c.x(), c.y()});
    a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 1, 0});
    for (int i = 1; i <= 10; ++i) { a.app->pointer({PointerEvent::Move, c.x() + i * 4, c.y() - i * 2, 0, 1, 0}); a.frame(); }
    a.settle(.6);
    check(W()->held() == 1 && std::fabs(W()->knot(1).x - .25) < .01 && std::fabs(W()->knot(1).y - .125) < .01, "a pulled knot stays in the hand (" + std::to_string(W()->knot(1).x) + ")");
    check(W()->knot(2).x > .01 && W()->knot(2).x < .24, "its neighbour follows (" + std::to_string(W()->knot(2).x) + ")");
    a.png("web-pulled.png");
    d0 = W()->drawn;
    a.app->pointer({PointerEvent::Up, c.x() + 40, c.y() - 20, 0, 1, 0});
    a.app->pointer({PointerEvent::Move, 900, 300});
    double low = 0;
    for (int i = 0; i < 90; ++i) { a.frame(); low = std::min(low, W()->knot(1).x); }
    check(W()->held() < 0 && low < -.08, "let go, it swings to the other side (" + std::to_string(low) + ")");
    const uint64_t n = W()->drawn - d0;
    check(n > 20 && n <= 50, "at most 30 pictures a second (" + std::to_string(n) + ")");
    a.app->pointer({PointerEvent::Move, 900, 300});  // under the pointer the beat goes on plucking it, as a preview
    a.settle(12);
    d0 = W()->drawn;  // (the hand's pull of .25 is gone; the beat's last pluck stands where the preview stopped)
    a.settle(1);
    check(W()->drawn == d0 && std::fabs(W()->knot(1).x) < .02, "and then all of it rests (" + std::to_string(W()->drawn - d0) + " pictures, " + std::to_string(W()->knot(1).x) + ")");
    check(!a.song()->pauto.size(), "nothing was written");
  }
  {
    const SkPoint c = at(3);  // (App::click waits until the knot is on its way back)
    a.app->pointer({PointerEvent::Move, c.x(), c.y()});
    a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Up, c.x(), c.y(), 0, 1, 0});
  }
  double most = 0;
  for (int i = 0; i < 60; ++i) { a.frame(); most = std::max(most, std::hypot(W()->knot(3).x, W()->knot(3).y)); }
  check(most > .12 && W()->held() < 0, "a click plucks a knot (" + std::to_string(most) + ")");
  a.settle(8);
  // while the song records, a pull is written
  const std::string id(mod().get("id").str());
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
  A->play(0);
  a.settle(.4);
  {
    const SkPoint c = at(2);
    std::vector<SkPoint> l;
    for (int i = 0; i <= 12; ++i) l.push_back({c.x() - i * 3, c.y() + i});
    drag(l);
  }
  a.settle(.5);
  A->stop();
  a.settle(.3);
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
  auto& PA = a.song()->pauto;
  auto lane = [&](const char* k) { const auto i = PA.find("m:ta:" + id + ":" + k); return i == PA.end() ? std::vector<song::Pt>() : i->second; };
  check(lane("gk").size() >= 4 && lane("gx").size() >= 2 && lane("gy").size() >= 2, "a pull while the song records writes the hand in three lanes (" + std::to_string(lane("gk").size()) + ", " + std::to_string(lane("gx").size()) + ")");
  if (lane("gk").size() >= 4) {
    double top = 0;
    for (auto& p : lane("gk")) top = std::max(top, p.v);
    check(top == 3 / 16.0 && lane("gk").front().v == 0 && lane("gk").back().v == 0, "on the knot that was held, and nowhere before or after");
    double low = 1;
    for (auto& p : lane("gx")) low = std::min(low, p.v);
    check(low < .42 && low > .3, "as far as it was pulled (" + std::to_string(low) + ")");
  }
  a.png("web-recorded.png");
  a.song()->undo(); A->edited(true); a.settle();
  check(!PA.size(), "one Undo takes the pull away");
  A->play(0);
  a.settle(2.2);
  a.png("web-play.png");
  const auto L = A->knobLook("f:ta:f1:freq");
  check(L.mod.any && L.mod.hi > .3, "the knob shows how far it goes");
  A->stop();
  a.settle(1);
  // the outputs, the net, who plucks
  hit(E(), "The knot this knob hangs on");
  a.pick("Knot 6");
  check(mod().get("routes").at(0).get("kn").num() == 5, "an output hangs on knot 6");
  hit(E(), song::kWbValues[0].tip);
  a.pick("Up and down");
  check(mod().get("routes").at(0).get("at").str() == "y", "and follows it up and down");
  hit(E(), "The net, and how it swings");
  a.settle(1);
  a.png("web-net.png");
  hit(E(), "What the net is tied like");
  a.png("web-nets.png");
  a.pick("Net");
  hit(E(), "How many knots the net has");
  a.pick("16 knots");
  check(mod().get("p").get("net").str() == "mesh" && num("num") == 16, "a net of sixteen knots");
  check(E()->dial("sync") && E()->dial("sw") && E()->dial("ho") && E()->dial("wi"), "the net has its dials");
  E()->setNote(*dev::modTime("web", "hz"), .5);
  a.settle();
  check(mod().get("p").get("syn").boolean() && num("sync") == .5, "a note length from the right-click menu is the net's own");
  hit(E(), "Who plucks it");
  hit(E(), "Who plucks the net besides your hand");
  a.png("web-who.png");
  a.pick("A sound plucks");
  check(mod().get("p").get("by").str() == "s" && in(E(), "The track whose hits pluck the net"), "a sound plucks it, its track can be chosen");
  a.settle(1);
  a.png("web-plucks.png");
  hit(E(), "The knobs it moves");
  D->openModulators("f1");
  a.settle();
  D->modulatorsView()->select(0);
  a.settle();
  for (const auto& k : song::knobsOf(a.song()->value().get("tracks"), 0)) D->modulatorsView()->addPid(k.pid);
  a.settle();
  check(mod().get("routes").size() == 16, "sixteen outputs (" + std::to_string(mod().get("routes").size()) + ")");
  a.png("web-tab.png");
  D->openModulators("f1");
  a.settle();
  for (const auto& [pre, name] : song::wbPresets()) {
    hit(E(), "Ready-made webs. Your outputs stay as they are");
    a.pick(name);
    a.settle(.6);
    a.png(("web-pre-" + pre + ".png").c_str());
  }
  check(mod().get("routes").size() == 16, "ready-made webs keep the outputs");
  std::string err;
  check(a.song()->save(out + "/web.421", err), "the song saves");
  song::Song c;
  check(c.open(out + "/web.421", err) && c.value().get("tracks").at(0).get("mods").at(0).get("routes").size() == 16, "and opens again with all of it " + err);
}

int main(int argc, char** argv) {
  std::string out = "extras-out", err;
  bool pictures = false, floating = false, chain = false, sigil = false, weather = false, web = false, morph = false, tide = false, movement = false;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--pictures") pictures = true;  // only the controls on the pictures
    else if (std::string(argv[i]) == "--float") floating = true;  // only the floating panels
    else if (std::string(argv[i]) == "--chain") chain = true;  // only the scrolling of the devices
    else if (std::string(argv[i]) == "--sigil") sigil = true;  // only the Sigil modulator
    else if (std::string(argv[i]) == "--weather") weather = true;  // only the Weather modulator
    else if (std::string(argv[i]) == "--tide") tide = true;  // only the Tide modulator
    else if (std::string(argv[i]) == "--movement") movement = true;  // only the tools, shapes and copies of the plain modulators
    else if (std::string(argv[i]) == "--web") web = true;  // only the Web modulator
    else if (std::string(argv[i]) == "--morph") morph = true;  // only the Morph pad
    else if (std::string(argv[i]) == "--engine") gEngine = std::atof(argv[++i]);
  }
#ifdef FN_EXTRAS_ENGINE
  if (gEngine > 0) song::useThalamus(argv[0]);
#endif
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const std::string file = out + "/extras.421";
  {
    song::Song seed;
    Value v;
    fm::json::read(kSong, v, err);
    check(seed.openValue(v, "Extras") && seed.save(file, err), "the test song saves " + err);
  }
  if (sigil || weather || web || morph || tide || movement) {
    if (movement) testMovement(out, file);
    if (sigil) testSigil(out, file);
    if (weather) testWeather(out, file);
    if (web) testWeb(out, file);
    if (tide) testTide(out, file);
    if (morph) testMorph(out, file);
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  if (pictures) {
    testPictureControls(out);
    testShaperCurve(out);
    testPicTools(out);
    testFxSteps(out);
    testNoteLengths(out);
    testChordKeys(out);
    testKeystone(out);
    testVolumeShaper(out);
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  if (floating || (gEngine <= 0 && !chain)) testFloating(out);
  if (chain || (gEngine <= 0 && !floating)) testChainScroll(out);
  if (chain || (gEngine <= 0 && !floating)) { testChainPlus(out); testCloseRow(out); testFold(out); }
  if (floating || chain) {
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  // --engine SECONDS: only the Pro EQ part, because 421Thalamus opens its sound output once per process
  if (gEngine <= 0) {
    App a(out, file);
    a.app->arrangement()->selectTrack(0);
    a.settle();
    dev::DevicesDock* D = a.dock();
    if (!a.song() || !D || !D->chain()->panel("f1")) { check(false, "the filter shows in the devices"); return 1; }

    // ---- right click on an effect
    a.deviceMenu("f1");
    a.png("effect-menu.png");
    check(a.find("Copy device") && a.find("Turn off") && a.find("Delete"), "right click on an effect opens its menu");
    a.pick("Turn off");
    check(!a.fx(0).at(0).get("on").boolean(), "Turn off switches this effect off in the song");
    a.deviceMenu("f1");
    a.pick("Turn on");
    check(a.fx(0).at(0).get("on").boolean(), "Turn on switches it back on");
    a.deviceMenu("f1");
    a.pick("Copy device");
    a.app->arrangement()->selectTrack(1);
    a.settle();
    a.deviceMenu("g1");
    a.pick("Paste after this");
    check(a.fx(1).size() == 2 && a.param(1, 1, "freq").num() == 800 && a.fx(1).at(1).get("id").str() != "f1", "Copy, then Paste after this on another track: the settings come along, with an id of its own");
    D->chain()->panel("g1")->showParams(false);  // room for the second one in this window
    a.settle();
    a.deviceMenu(std::string(a.fx(1).at(1).get("id").str()));
    a.pick("Delete");
    check(a.fx(1).size() == 1 && a.fx(1).at(0).get("id").str() == "g1", "Delete takes only that effect");
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle();
    check(a.fx(1).size() == 2, "Undo brings it back");
    D->chain()->panel("g1")->showParams(true);

    // ---- track effects on / off: each device keeps its own switch
    a.app->arrangement()->selectTrack(0);
    a.settle();
    a.part(dev::TrackStrip::Dry);
    Value t = a.song()->value().get("tracks").at(0);
    check(fm::scene::truthy(t.get("fxByp")) && a.fx(0).at(0).get("on").boolean() && !a.fx(0).at(1).get("on").boolean(), "FX off: the track skips its effects, every device keeps its own switch");
    a.part(dev::TrackStrip::A);
    t = a.song()->value().get("tracks").at(0);
    check(!fm::scene::truthy(t.get("fxByp")) && a.fx(0).at(0).get("on").boolean() && !a.fx(0).at(1).get("on").boolean(), "FX on again: the device that was off stays off");

    // ---- Change: one click swaps, Escape brings the old one back, a double-click keeps it as one undo step
    {
      auto railButton = [&](const std::string& id, const std::string& starts) -> ui::View* {
        std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
          if (v->describe().rfind(starts, 0) == 0) return v;
          for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
          return nullptr;
        };
        dev::DevicePanel* q = D->chain()->panel(id);
        return q ? go(q) : nullptr;
      };
      auto press = [&](ui::View* v) { if (v) { SkRect r = v->winRect(); a.click({r.centerX(), r.centerY()}); } return v != nullptr; };
      auto card = [&](const std::string& type) -> ui::View* {
        for (auto* c : D->browser()->visibleCards()) if (c->def().type == type) return c;
        return nullptr;
      };
      const size_t steps = a.song()->history().undoSteps().size();
      check(press(railButton("f1", "Change:")) && D->changing() && D->browserOpen(), "Change in the device's side rail opens the browser");
      a.png("change.png");
      D->browser()->setQuery("limiter");
      a.settle();
      press(card("limit"));
      check(a.fx(0).at(0).get("type").str() == "limit" && a.fx(0).size() == 2 && D->changing(), "one click puts that effect in the old one's place, the browser stays");
      a.app->key({true, false, Key::Escape, 0});
      a.settle();
      check(!D->browserOpen() && a.fx(0).at(0).get("id").str() == "f1" && a.param(0, 0, "freq").num() == 800, "Escape brings the old effect back with its settings");
      check(a.song()->history().undoSteps().size() == steps, "and leaves no undo step");
      press(railButton("f1", "Change:"));
      a.app->key({true, false, Key::Right, 0});
      a.settle();
      check(a.fx(0).at(0).get("type").str() != "filter", "an arrow key tries the next one");
      D->browser()->setQuery("limiter");
      a.settle();
      press(card("limit"));
      a.app->key({true, false, Key::Enter, 0});
      a.settle();
      check(!D->browserOpen() && a.fx(0).at(0).get("type").str() == "limit" && a.song()->history().undoSteps().size() == steps + 1, "Enter keeps it: one undo step for the whole visit");
      a.app->frame().cmds.run("edit.undo");
      a.settle();
      check(a.fx(0).at(0).get("id").str() == "f1" && a.param(0, 0, "freq").num() == 800, "Undo brings the first effect back");
      D->browser()->setQuery("");
      D->chain()->reveal("inst");  // the swapped effect was brought into view, the instrument may be scrolled off
      a.settle();
      press(railButton("inst", "Change:"));
      ui::View* other = nullptr;
      for (auto* c : D->browser()->visibleCards()) if (!other && c->def().type != "saw") other = c;
      press(other);
      const std::string got(a.song()->value().get("tracks").at(0).get("inst").get("preset").str());
      check(D->browser()->instMode() && got != "saw", "Change on an instrument swaps the instrument (" + got + ")");
      a.app->key({true, false, Key::Escape, 0});
      a.settle();
      check(a.song()->value().get("tracks").at(0).get("inst").get("preset").str() == "saw", "Escape brings the instrument back");

      // ---- the Gain in the corner
      dev::CornerValue* g = D->chain()->panel("f1")->gain();
      D->chain()->reveal("f1");
      a.settle(0.6);
      SkRect r = g->winRect();
      a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
      const size_t layers0 = a.app->ui().layers().size();
      a.app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
      a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY() + 40});
      a.settle(0.1);
      check(a.app->ui().layers().size() == layers0, "nothing pops up over the Gain while it is dragged");
      check(g->fillShown() > 0.9f, "a faint fill shows how far it is turned, while a hand turns it");
      a.png("device-gain-drag.png");
      a.app->pointer({PointerEvent::Up, r.centerX(), r.centerY() + 40, 0, 1, 0});
      a.settle(0.8);
      const double og = a.param(0, 0, "og").num();
      check(og < -3 && og > -24 && std::abs(og - g->db()) < 0.06, "the Gain turns the device down in the song (" + std::to_string(og) + " dB)");
      a.png("device-gain.png");
      a.app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 2, 0});
      a.app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 2, 0});
      a.settle(0.8);
      check(a.param(0, 0, "og").num() == 0, "a double-click is 0 dB");
      check(g->fillShown() == 0, "the fill goes when the hand lets go");
      {  // its line, the jump and the card of the right click
        dev::DevicePanel* P = D->chain()->panel("f1");
        dev::DeviceCorner* K = P->corner();
        check(K->mix() && !K->jumps() && g->level() == 0, "a filter has a Mix beside its Gain, no level while nothing plays");
        const std::string tid(a.song()->value().get("tracks").at(0).get("id").str());
        D->setLevel(tid, "f1", {0.5f, 8.f, -20, -12});
        a.settle(0.05);
        check(g->level() > 0.7f && K->jumps(), "8 dB louder: the line moves and the number shows");
        a.png("device-corner-jump.png");
        a.settle(1);
        check(g->level() == 0, "the line goes back when nothing is told any more");
        const std::string was = P->state().preset;
        r = K->mix()->winRect();
        a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
        a.app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
        a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY() + 95});
        a.app->pointer({PointerEvent::Up, r.centerX(), r.centerY() + 95, 0, 1, 0});
        a.settle(0.8);
        check(a.param(0, 0, "omx").num() == 50 && P->state().preset == was, "the Mix goes to half, the preset keeps its name (" + std::to_string(a.param(0, 0, "omx").num()) + ")");
        a.click({r.centerX(), r.centerY()}, 1);
        a.settle(0.2);
        dev::CornerCard* C = D->cornerCard();
        check(C && C->deviceId() == "f1" && std::fabs(C->slider("omx")->value() - 0.5f) < 0.01f && C->winRect().bottom() <= r.top() + 1, "a right click opens the card over the numbers");
        if (C) {
          check(C->says() == "The effect works on the whole sound.", "the card says what the effect touches: " + C->says());
          D->setLevel(tid, "f1", {0.5f, 8.f, -20, -12});
          a.png("device-corner-card.png");
          C->slider("olc")->setValue((float)P->def().param("olc")->toNorm(200), true);
          a.settle(0.1);
          check(C->says() == "The effect works only above 200 Hz. The rest of the sound stays untouched.", C->says());
          P->setCommon("oms", 2);
          a.settle(0.1);
          check(C->says() == "The effect works only on the sides above 200 Hz. The rest of the sound stays untouched.", C->says());
          a.png("device-corner-card-sides.png");
          SkRect q = C->picture()->winRect();
          a.app->pointer({PointerEvent::Move, q.right() - 2, q.centerY()});
          a.app->pointer({PointerEvent::Down, q.right() - 2, q.centerY(), 0, 1, 0});
          a.app->pointer({PointerEvent::Move, q.right() - 60, q.centerY()});
          a.app->pointer({PointerEvent::Up, q.right() - 60, q.centerY(), 0, 1, 0});
          a.settle(0.8);
          const double hi = a.param(0, 0, "ohc").num();
          check(hi > 1500 && hi < 12000 && a.param(0, 0, "olc").num() == 200 && a.param(0, 0, "oms").num() == 2, "an edge of the picture is the High cut (" + std::to_string(hi) + ")");
          C->sync();
          P->matched(true, 8, 0);
          a.settle(0.8);
          check(a.param(0, 0, "og").num() == -8, "Match level: 8 dB louder makes a Gain of -8 dB");
          C->button("back")->onClick();
          a.settle(0.8);
          P = D->chain()->panel("f1");
          check(a.param(0, 0, "og").num() == 0 && a.param(0, 0, "omx").num() == 100 && a.param(0, 0, "olc").num() == 20 && a.param(0, 0, "ohc").num() == 20000 && a.param(0, 0, "oms").num() == 0 && D->cornerCard() == C, "Set back puts all of it back, the card stays");
          a.app->key({true, false, Key::Escape, 0});
          a.settle(0.3);
          check(!D->cornerCard(), "Escape closes it");
        }
      }
      check(press(railButton("f1", kMap)) && D->modulatorsOpen(), "the modulators button in the rail opens them");
      press(railButton("f1", kMap));
      check(!D->modulatorsOpen(), "and closes them");

      // ---- Remote Controls, with real clicks
      auto F1 = [&] { return D->chain()->panel("f1"); };
      auto under = [&](ui::View* top, const std::string& what, int nth) -> ui::View* {
        std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
          if (v->hidden()) return nullptr;
          if (v->describe() == what && nth-- == 0) return v;
          for (auto& k : v->children()) if (ui::View* x = go(k.get())) return x;
          return nullptr;
        };
        return go(top);
      };
      auto rightClick = [&](ui::View* v) { const SkRect q = v->winRect(); a.click({q.centerX(), q.centerY()}, 1); };
      const float w0 = F1()->winRect().width();
      size_t undo = a.song()->history().undoSteps().size();
      check(press(railButton("f1", "Show Remote Controls")) && F1()->remotesOpen() && F1()->picture()->hidden() && F1()->remoteDial(0) && F1()->remoteDial(1) && !F1()->remoteDial(2),
            "Remote Controls in the rail opens 8 dials in the picture's place, the first ones mapped");
      a.png("remotes.png");
      ui::Dial* rd = F1()->remoteDial(0);
      r = rd->winRect();
      const double f0 = a.param(0, 0, "freq").num();
      a.app->pointer({PointerEvent::Move, r.centerX(), r.top() + 18});
      a.app->pointer({PointerEvent::Down, r.centerX(), r.top() + 18, 0, 1, 0});
      a.app->pointer({PointerEvent::Move, r.centerX(), r.top() - 22});
      check(std::fabs(F1()->dial("freq")->value() - rd->value()) < 1e-6 && rd->value() > 0.4f, "the device's own dial turns with it");
      a.app->pointer({PointerEvent::Up, r.centerX(), r.top() - 22, 0, 1, 0});
      a.settle(0.8);
      check(a.param(0, 0, "freq").num() > f0 * 1.2 && a.song()->history().undoSteps().size() == undo + 1, "and the song has the value, one undo step");
      F1()->setValue("freq", 300);
      a.settle(0.8);
      check(std::fabs(F1()->remoteDial(0)->value() - F1()->dial("freq")->value()) < 1e-6, "it follows the device's own dial");
      // map a free one
      check(press(under(F1()->remotesView(), "free remote", 1)) && F1()->mappingRemote() == 3, "a click on a free dial waits for a dial of the device");
      a.png("remotes-map.png");
      const double res = a.param(0, 0, "q").num();
      press(F1()->dial("q"));
      a.settle(0.8);
      check(F1()->mappingRemote() < 0 && F1()->remoteDial(3) && F1()->remotes()[0].s[3] == "q" && a.param(0, 0, "q").num() == res, "the clicked dial is mapped and does not turn");
      check(a.fx(0).at(0).get("rc").get("pages").at(0).get("s").at(3).str() == "q", "the song keeps it");
      press(under(F1()->remotesView(), "free remote", 0));
      a.app->key({true, false, Key::Escape, 0});
      a.settle();
      check(F1()->mappingRemote() < 0 && !F1()->remoteDial(2), "Escape stops waiting");
      rightClick(F1()->remoteDial(3));
      check(a.pick("Clear") && (a.settle(0.8), !F1()->remoteDial(3)), "right-click, Clear");
      a.app->frame().cmds.run("edit.undo");
      a.settle();
      check(F1()->remoteDial(3) != nullptr, "Undo brings it back");
      // pages
      check(press(under(F1()->remotesView(), "\xEF\xBC\x8B", 0)) && F1()->remotes().size() == 2 && F1()->remotePage() == 1 && !F1()->remoteDial(0), "+ adds an empty page and shows it");
      a.settle(0.5);
      rightClick(under(F1()->remotesView(), "2", 0));
      check(a.pick("Rename page\xE2\x80\xA6"), "right-click a page: Rename");
      a.type("Live");
      a.app->key({true, false, Key::Enter, 0});
      a.settle(0.8);
      check(F1()->remotes()[1].name == "Live", "it has its new name");
      check(a.song()->save(out + "/remotes.421", err), "saved " + err);
      rightClick(under(F1()->remotesView(), "2", 0));
      check(a.pick("Remove page") && (a.settle(0.8), F1()->remotes().size() == 1 && F1()->remotePage() == 0 && F1()->remoteDial(0)), "Remove page");
      check(press(railButton("f1", "Hide Remote Controls")) && !F1()->remotesOpen() && !F1()->picture()->hidden() && std::fabs(F1()->winRect().width() - w0) < 1, "the button closes them, the picture is back");
      {
        App b(out + "/again", out + "/remotes.421");
        b.settle();
        dev::DevicePanel* q = b.dock()->chain()->panel("f1");
        check(q->remotesOpen() && q->remotePage() == 1 && q->remotes()[1].name == "Live" && q->remotes()[0].s[3] == "q", "opened again: the pages, the names and the open page are there");
      }
      F1()->setValue("freq", 800);
      a.settle(0.8);
    }

    // ---- own presets, with the real name box
    ui::View* P = D->chain()->panel("f1");
    ui::openMenu(a.app->ui(), D->chain()->panel("f1")->presetMenu(), {P->winRect().left(), 60});
    a.settle();
    a.png("preset-menu.png");
    std::string save;
    for (auto& m : D->chain()->panel("f1")->presetMenu()) if (m.label.rfind("Save as", 0) == 0) save = m.label;
    check(a.pick(save), "the preset list offers " + save);
    a.type("Dark room");
    a.png("preset-name.png");
    a.app->key({true, false, Key::Enter, 0});
    a.settle();
    check(D->ownPresets().names("filter", false) == std::vector<std::string>{"Dark room"}, "a name and Enter keep it");
    check(a.song()->save(out + "/extras2.421", err), "the song saves " + err);
    a.settle(1.5);  // the preferences are written a moment later
  }
  if (gEngine <= 0) {
    App a(out, out + "/extras2.421");
    a.app->arrangement()->selectTrack(1);
    a.settle();
    dev::DevicePanel* p = a.dock()->chain()->panel("g1");
    check(a.dock()->ownPresets().names("filter", false).size() == 1, "after a restart of the app the preset is still there");
    check(p && a.param(1, 0, "freq").num() == 3000, "the other track's filter has its own settings");
    ui::openMenu(a.app->ui(), p->presetMenu(), {p->winRect().left(), 60});
    a.settle();
    a.pick("My presets");
    a.pick("Dark room");
    check(a.param(1, 0, "freq").num() == 800, "picking it on another track sets it");
  }
  // ---- a device in its own window: pinned, moved, turned, on another track, undo, reopened
  if (gEngine <= 0) {
    App a(out, file, 1900);  // the track's effect and its pin stand in the window
    ui::ArrangeScreen* A = a.app->arrangement();
    dev::DevicesDock* D = a.dock();
    A->selectTrack(0);
    a.settle();
    auto pinButton = [&](ui::View* root) {  // the pin on a device, a placeholder or a window
      std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
        const std::string d = v->describe();
        if (d.rfind("Pin:", 0) == 0 || d.rfind("Unpin:", 0) == 0) return v;
        for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
        return nullptr;
      };
      ui::View* b = go(root);
      if (b) { SkRect r = b->winRect(); a.click({r.centerX(), r.centerY()}); }
      return b != nullptr;
    };
    auto drag = [&](SkPoint from, SkPoint to) {
      a.app->pointer({PointerEvent::Move, from.x(), from.y()});
      a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
      for (int i = 1; i <= 8; ++i) { a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 8, from.y() + (to.y() - from.y()) * i / 8, 0, 1, 0}); a.frame(); }
      a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
      a.settle(0.6);
    };
    auto dialAt = [&](dev::DevicePanel* p, const char* k) { ui::Dial* d = p->dial(k); SkRect r = d->winRect(); return SkPoint{r.centerX(), r.top() + 2 + d->size() / 2}; };

    D->showDevice("f1");  // the chain is a little longer since the "+" places: the pin must be in view to be clicked
    a.settle(0.6);
    check(pinButton(D->chain()->panel("f1")), "every device has a pin button");
    dev::FloatWindow* W = D->floatWindow("ta", "f1");
    a.png("pinned.png");
    check(W && !D->chain()->panel("f1") && D->floats() == 1, "the pin takes the device out of the panel into its own window");
    if (!W) return 1;
    const float dockTop = D->winRect().top();
    check(W->winRect().bottom() <= dockTop + 1, "the window opens over the arrangement, not over the devices");
    a.app->key({true, false, Key::Escape, 0});
    a.settle();
    check(a.app->ui().hasLayer(W) && D->floatWindow("ta", "f1") == W, "Escape leaves a pinned device open");
    check(W->panel()->dial("freq") && W->panel()->picture(), "it is the whole device: picture, dials, presets");

    // another track in the dock: the window stays, and its dial still turns its own track's filter
    A->selectTrack(1);
    a.settle();
    W = D->floatWindow("ta", "f1");
    check(W && D->trackId() == "tb", "it stays when another track is selected");
    const double bass = a.param(1, 0, "freq").num();
    SkPoint c = dialAt(W->panel(), "freq");
    drag(c, {c.x(), c.y() - 24});
    const double turned = a.param(0, 0, "freq").num();
    check(turned > 850 && a.param(1, 0, "freq").num() == bass, "its dial turns the device on its own track (" + std::to_string((int)turned) + " Hz), the shown track is left alone");
    if (gEngine <= 0) check(A->engine().lastParams.find("\"ta\"") != std::string::npos, "and is heard at once on that track");
    a.song()->undo();
    A->edited(true);
    a.settle();
    check(a.param(0, 0, "freq").num() == 800 && D->floatWindow("ta", "f1") && D->floatWindow("ta", "f1")->panel()->state().v.at("freq") == 800, "Undo turns the dial in the window back and leaves the window open");

    // its own menu works on its own track
    SkRect r = D->floatWindow("ta", "f1")->panel()->winRect();
    a.click({r.left() + 8, r.top() + 130}, 1);
    a.pick("Duplicate");
    check(a.fx(0).size() == 3 && a.fx(1).size() == 1, "right click in the window: Duplicate adds to its own track");
    a.song()->undo();
    A->edited(true);
    a.settle();

    // moved by its title
    W = D->floatWindow("ta", "f1");
    r = W->winRect();
    drag({r.centerX() + 60, r.top() + 14}, {r.centerX() + 160, r.top() + 74});
    SkRect r2 = D->floatWindow("ta", "f1")->winRect();
    check(std::fabs(r2.left() - r.left() - 100) < 2 && std::fabs(r2.top() - r.top() - 60) < 2, "dragged by its title it moves");
    a.png("pinned-moved.png");

    // the placeholder
    A->selectTrack(0);
    a.settle();
    std::function<ui::View*(ui::View*)> ph = [&](ui::View* v) -> ui::View* {
      if (v->describe() == "pinned filter") return v;
      for (auto& k : v->children()) if (ui::View* q = ph(k.get())) return q;
      return nullptr;
    };
    ui::View* card = ph(D);
    check(card != nullptr, "a slim card stands in its place");
    a.png("pinned-card.png");

    // removed and undone
    a.song()->setTrackDevices(0, "fx", fm::makeArr({a.fx(0).at(1)}), false);
    a.song()->endGesture();
    A->edited(true);
    a.settle();
    check(D->floats() == 0, "a removed device's window closes");
    a.song()->undo();
    A->edited(true);
    a.settle();
    check(D->floats() == 1, "undoing that brings it back");

    // a second window, then the song saved and opened again
    pinButton(D->chain()->panel("inst"));
    check(D->floats() == 2 && a.song()->dirty(), "an instrument can be pinned too");
    SkRect i1 = D->floatWindow("ta", "inst")->winRect(), i2 = D->floatWindow("ta", "f1")->winRect(), o = i1;
    check(!o.intersect(i2) || o.width() * o.height() < 0.5f * i2.width() * i2.height(), "the second window does not hide the first");
    a.png("pinned-two.png");
    check(a.song()->save(out + "/pins.421", err), "saves " + err);
    r2 = D->floatWindow("ta", "f1")->winRect();
    check(a.app->openSong(file) && (a.settle(), D->floats() == 0), "another song has no windows");
    check(a.app->openSong(out + "/pins.421") && (a.settle(), D->floats() == 2), "the song brings its windows back");
    if (auto* w = D->floatWindow("ta", "f1")) check(std::fabs(w->winRect().left() - r2.left()) < 2 && std::fabs(w->winRect().top() - r2.top()) < 2, "where they were left");
    // unpinned, from the window and from the card
    a.app->arrangement()->selectTrack(0);
    a.settle();
    pinButton(D->floatWindow("ta", "f1"));
    check(!D->floatWindow("ta", "f1") && D->chain()->panel("f1"), "Unpin puts the device back in the panel");
    pinButton(D->chain());
    check(D->floats() == 0 && D->chain()->panel("inst"), "so does the pin on the card");
    // the devices hidden: a window still works
    D->showDevice("f1");
    a.settle(0.6);
    pinButton(D->chain()->panel("f1"));
    a.app->showDevices(false);
    a.settle();
    c = dialAt(D->floatWindow("ta", "f1")->panel(), "freq");
    drag(c, {c.x(), c.y() - 24});
    check(a.param(0, 0, "freq").num() > 850, "with the devices hidden a pinned device still turns");
  }
  // ---- macros: added, linked by moving a knob, turned, followed back, designed, saved
  if (gEngine <= 0) {
    App a(out, file, 2300);  // the filter shows beside the macros
    ui::ArrangeScreen* A = a.app->arrangement();
    dev::DevicesDock* D = a.dock();
    using M = dev::MacroPanel;
    A->selectTrack(0);
    a.settle();
    check(D->macros()->hidden(), "a track without macros shows none");
    D->devicesMenu();
    a.settle();
    a.pick("Add macros");
    M* m = D->macros();
    check(!m->hidden() && m->items() == 4 && m->design(), "Devices, Add macros: four dials, ready to design");
    a.png("macros-design.png");
    auto spot = [&](M::Part p, int i = -1, float fx = .5f, float fy = .5f) {
      SkRect w = m->winRect(), r = m->rect({p, i});
      return SkPoint{w.left() + r.left() + r.width() * fx, w.top() + r.top() + r.height() * fy};
    };
    auto drag = [&](SkPoint from, SkPoint to, uint32_t mods = 0) {
      a.app->pointer({PointerEvent::Move, from.x(), from.y()});
      a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, mods});
      for (int i = 1; i <= 8; ++i) { a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 8, from.y() + (to.y() - from.y()) * i / 8, 0, 1, mods}); a.frame(); }
      a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, mods});
      a.settle(0.9);
    };
    auto dialAt = [&](const char* dev, const char* k) { ui::Dial* d = D->chain()->panel(dev)->dial(k); SkRect r = d->winRect(); return SkPoint{r.centerX(), r.top() + 2 + d->size() / 2}; };
    auto item = [&](int i) { return a.song()->value().get("tracks").at(0).get("macro").get("items").at((size_t)i); };
    auto undo = [&] { a.song()->undo(); A->edited(true); a.settle(); };
    a.click(spot(M::Design));
    check(!m->design(), "Done ends designing");

    // link: the button, then a knob
    a.click(spot(M::Link, 0));
    SkPoint c = dialAt("f1", "freq");
    drag(c, {c.x(), c.y() - 40});
    check(item(0).get("routes").size() == 1 && item(0).get("routes").at(0).get("pid").str() == "f:ta:f1:freq", "the link button, then a turned knob: linked");
    double f1 = a.param(0, 0, "freq").num(), v1 = item(0).get("v").num();
    check(f1 > 900 && v1 > .6 && v1 < 1, "the knob keeps its value and the macro stands where the knob is (" + std::to_string(v1) + ")");
    // Shift adds one more, here on another track's fader
    c = dialAt("f1", "q");
    drag(c, {c.x(), c.y() - 40}, kShift);
    check(item(0).get("routes").size() == 2, "Shift adds a second knob");
    a.click(spot(M::Link, 0));
    a.png("macros-linked.png");

    // the macro moves both, heard at once, one undo step
    const double q1 = a.param(0, 0, "q").num();
    f1 = a.param(0, 0, "freq").num();  // (the first knob went along with the one just added)
    v1 = item(0).get("v").num();
    c = spot(M::Body, 0);
    drag(c, {c.x(), c.y() - 60});
    const double f2 = a.param(0, 0, "freq").num(), q2 = a.param(0, 0, "q").num();
    check(f2 > f1 && q2 > q1 && item(0).get("v").num() > v1, "turning the macro moves both knobs (" + std::to_string((int)f1) + " to " + std::to_string((int)f2) + " Hz)");
    check(D->chain()->panel("f1")->state().v.at("freq") == f2, "and their dials show it");
    undo();
    check(a.param(0, 0, "freq").num() == f1 && a.param(0, 0, "q").num() == q1 && std::fabs(item(0).get("v").num() - v1) < 1e-6, "one Undo takes the whole move back");

    // a linked knob moves its macro back, and the other knob with it
    c = dialAt("f1", "freq");
    drag(c, {c.x(), c.y() - 30});
    check(a.param(0, 0, "freq").num() > f1 && item(0).get("v").num() > v1 + .05 && a.param(0, 0, "q").num() > q1, "a linked knob moved by hand takes the macro and the other knob along");
    undo();
    check(a.param(0, 0, "freq").num() == f1 && a.param(0, 0, "q").num() == q1 && std::fabs(item(0).get("v").num() - v1) < 1e-6, "also one Undo");

    // design: an XY pad, moved and sized on the grid, renamed; a button
    a.click(spot(M::Design));
    a.click(spot(M::Add, 3));
    check(m->items() == 5 && item(4).get("kind").str() == "xy", "Design adds an XY pad");
    const int x0 = (int)item(4).get("x").num(), w0 = (int)item(4).get("w").num();
    c = spot(M::Body, 4);
    drag(c, {c.x() + 48, c.y()});
    check((int)item(4).get("x").num() == x0 + 1, "dragged one place to the right");
    c = spot(M::Corner, 4);
    drag(c, {c.x() + 48, c.y()});
    check((int)item(4).get("w").num() == w0 + 1, "and made wider at its corner");
    a.click(spot(M::Add, 4));
    check(m->items() == 6 && item(5).get("kind").str() == "btn", "and a button");
    a.click(spot(M::Name, 0));
    a.settle();
    std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& d) -> ui::View* {
      if (v->describe() == d) return v;
      for (auto& k : v->children()) if (ui::View* r = in(k.get(), d)) return r;
      return nullptr;
    };
    ui::View* nm = in(m, "Macro name");
    check(nm != nullptr, "a picked control shows its name, colour and knobs");
    if (nm) {
      SkRect r = nm->winRect();
      a.click({r.centerX(), r.centerY()});
      a.type("Sweep");
      a.settle(1);
      check(item(0).get("name").str() == "Sweep", "typing renames it");
    }
    a.png("macros-inspector.png");
    if (ui::View* inv = in(m, "Invert")) {
      SkRect r = inv->winRect();
      a.click({r.centerX(), r.centerY()});
      check(item(0).get("routes").at(0).get("inv").boolean(), "a knob can run the other way round");
    } else check(false, "Invert shows");
    a.click(spot(M::Design));

    // the pad and the button
    a.click(spot(M::Link, 4));
    c = dialAt("f1", "freq");
    drag(c, {c.x(), c.y() - 30});
    a.click(spot(M::Link, 4));
    drag(spot(M::Body, 4, .5f, .5f), spot(M::Body, 4, .1f, .9f));
    check(std::fabs(item(4).get("v").num() - .1) < .03 && std::fabs(item(4).get("v2").num() - .1) < .03 && a.param(0, 0, "freq").num() < 200, "the XY pad follows the pointer and moves its knob");
    a.click(spot(M::Body, 5));
    check(item(5).get("v").num() == 1, "the button switches on");
    a.png("macros.png");

    // another track's fader, moved in its header
    a.click(spot(M::Link, 1));
    A->touchParam(1, "vol", .8, 0);
    A->touchParam(1, "vol", .3, 1);
    A->touchParam(1, "vol", .3, 2);
    a.settle(0.9);
    a.click(spot(M::Link, 1));
    check(item(1).get("routes").size() == 1 && item(1).get("routes").at(0).get("pid").str() == "t:tb:vol", "another track's fader can be linked");
    c = spot(M::Body, 1);
    drag(c, {c.x(), c.y() - 60});
    check(a.song()->tracks[1].vol > .5, "and moved from here");

    // collapsed, kept in the song
    a.click(spot(M::Close));
    check(m->closed() && m->winRect().width() < 40, "it collapses to a slim bar");
    check(a.song()->save(out + "/macros.421", err), "saves " + err);
    check(a.app->openSong(file) && (a.settle(), D->macros()->hidden()), "another song has none");
    check(a.app->openSong(out + "/macros.421") && (a.settle(), D->macros()->items() == 6 && D->macros()->closed()), "opened again, all of it is there, collapsed as it was left");
    a.click(spot(M::Close));
    a.click(spot(M::Remove));
    a.pick("Remove");
    check(D->macros()->hidden() && !a.song()->value().get("tracks").at(0).get("macro").isObj(), "removing asks first, then it is gone");
    undo();
    check(!D->macros()->hidden() && D->macros()->items() == 6, "Undo brings it back");
  }
  // ---- Pro EQ: what older songs hold stays, the graph's hands, menus, the live spectrum, the presets
  {
    const std::string eqs = out + "/eq.421";
    {
      song::Song seed;
      Value v;
      fm::json::read(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],
"clips":[{"id":"c1","name":"a","start":0,"len":16,"off":0,"loop":false,"notes":[{"s":0,"l":16,"p":45,"v":0.9},{"s":0,"l":16,"p":57,"v":0.9}]}],
"fx":[{"id":"q1","type":"eq","on":true,"p":{"out":0,"gs":100,"an":"post","auto":false,"lin":false,"eqs":{"tilt":3},"bands":[
{"t":"highpass","f":90,"g":0,"q":0.7,"on":true,"sl":48,"pl":"s"},{"t":"peaking","f":250,"g":3,"q":1,"on":true,"sl":12,"pl":"st","dyn":1,"dr":-10,"th":-34},
{"t":"peaking","f":2000,"g":-4,"q":1,"on":true,"sl":12,"pl":"m"},{"t":"highshelf","f":9000,"g":2,"q":0.7,"on":true,"sl":12,"pl":"st"}]}}]}]})", v, err);
      check(seed.openValue(v, "EQ") && seed.save(eqs, err), "an older song with a Pro EQ " + err);
    }
    if (gEngine <= 0) song::setSimMeters(true);
    App a(out, eqs, 2000);
    ui::ArrangeScreen* A = a.app->arrangement();
    A->selectTrack(0);
    a.settle();
    dev::DevicesDock* D = a.dock();
    auto P = [&] { return D->chain()->panel("q1"); };
    auto graph = [&] { SkRect w = P()->picture()->winRect(); return dev::eqmap::inner(w); };
    auto dot = [&](int i) { return P()->picture()->eq()->dot(graph(), P()->state(), i); };
    auto band = [&](int i) { return a.param(0, 0, "bands").at((size_t)i); };
    auto at = [&](double hz, double db) { return SkPoint{dev::eqmap::x(graph(), hz), dev::eqmap::y(graph(), db)}; };
    auto press = [&](PointerEvent::Kind k, SkPoint p, int clicks = 1, uint32_t mods = 0) { a.app->pointer({k, p.x(), p.y(), 0, clicks, mods}); };
    auto drag = [&](SkPoint from, SkPoint to, uint32_t mods = 0) {
      press(PointerEvent::Move, from);
      press(PointerEvent::Down, from, 1, mods);
      for (int i = 1; i <= 6; ++i) press(PointerEvent::Move, {from.x() + (to.x() - from.x()) * i / 6, from.y() + (to.y() - from.y()) * i / 6}, 1, mods);
      press(PointerEvent::Up, to, 1, mods);
      a.settle(0.6);
    };
    auto twice = [&](SkPoint p) {
      press(PointerEvent::Move, p);
      for (int n = 1; n <= 2; ++n) { press(PointerEvent::Down, p, n); press(PointerEvent::Up, p, n); }
      a.settle(0.6);
    };
    auto wheel = [&](SkPoint p, float dy) { ScrollEvent s; s.x = p.x(); s.y = p.y(); s.dy = dy; a.app->scroll(s); a.settle(0.6); };
    auto button = [&](const char* l) { ui::View* v = nullptr; std::function<void(ui::View*)> go = [&](ui::View* x) { if (x->hidden() || v) return; if (x->describe() == l) { v = x; return; } for (auto& k : x->children()) go(k.get()); }; go(P()); return v; };
    auto push = [&](const char* l) { ui::View* v = button(l); if (!v) { std::printf("     no button \"%s\"\n", l); return; } SkRect r = v->winRect(); a.click({r.centerX(), r.centerY()}); a.settle(0.4); };

    check(P()->dial("band.f") && button("48"), "the first band shows its slope");
    a.click(dot(1));
    check(P()->dial("band.dr") && P()->dial("band.th") && std::fabs(P()->state().bands[1].dr + 10) < .01, "a click on a dot selects it; a reacting band has Range and Thresh");
    check(!a.song()->canUndo(), "selecting a band changes nothing in the song");
    drag(dot(1), at(400, 6));
    check(std::fabs(band(1).get("f").num() - 400) < 12 && std::fabs(band(1).get("g").num() - 6) < .5, "dragging the dot moves frequency and gain");
    check(band(0).get("sl").num() == 48 && band(0).get("pl").str() == "s" && band(1).get("dr").num() == -10 && band(1).get("th").num() == -34 && band(1).get("dyn").boolean() && band(2).get("pl").str() == "m",
          "slope, mid / side and the reacting band's settings of an older song stay");
    check(a.param(0, 0, "eqs").get("tilt").num() == 3, "so do the analyser's settings");
    if (gEngine <= 0) check(A->engine().lastParams.find("\"sl\":48,\"pl\":\"s\"") != std::string::npos && A->engine().lastParams.find("\"dr\":-10") != std::string::npos, "and the engine hears them while a dot moves");
    // a box selects several, dragging one moves all, the buttons act on all
    drag(at(150, 12), at(4000, -12));
    check(P()->picture()->eq()->sel == std::set<int>({1, 2}) && button("2 bands selected"), "a box over the graph selects the bands in it");
    a.png("eq-box.png");
    const double f1 = band(1).get("f").num(), f2 = band(2).get("f").num();
    drag(dot(1), {dot(1).x() + 28, dot(1).y()});
    check(std::fabs(band(1).get("f").num() / f1 - band(2).get("f").num() / f2) < .02 && band(1).get("f").num() > f1 * 1.5, "one of them moves them all");
    push("Gain 0");
    check(band(1).get("g").num() == 0 && band(2).get("g").num() == 0, "Gain 0 for all of them");
    a.song()->undo(); A->edited(true); a.settle();
    check(band(1).get("g").num() > 3, "one Undo brings them back");
    // wheel, double-click, menus
    const double q0 = band(3).get("q").num();
    a.click(dot(2));
    const double q2 = band(2).get("q").num();
    wheel(dot(2), 60);
    check(band(2).get("q").num() > q2 && band(3).get("q").num() == q0, "the wheel over a dot makes its band narrower");
    wheel(dot(0), -30);
    check(band(0).get("sl").num() == 36, "and changes a cut's slope");
    twice(dot(3));
    check(!band(3).get("on").boolean(), "a double-click on a dot switches the band off");
    twice(at(6000, -8));
    check(a.param(0, 0, "bands").size() == 5 && std::fabs(band(4).get("g").num() + 8) < .6 && band(4).get("t").str() == "peaking", "on the empty graph it adds one");
    a.click(dot(4), 1);
    check(a.find("Make dynamic") && a.find("Side only") && a.find("Delete band"), "right-click on a dot: the band's menu");
    a.png("eq-band-menu.png");
    a.pick("Make dynamic");
    a.settle(0.5);
    check(band(4).get("dyn").boolean() && P()->dial("band.th"), "Make dynamic");
    a.click(dot(4), 1);
    a.pick("Delete band");
    a.settle(0.5);
    check(a.param(0, 0, "bands").size() == 4, "Delete band");
    a.click(dot(2));
    push("Solo");
    check(band(2).get("solo").boolean(), "Solo");
    push("Solo");
    check(!band(2).get("solo").isBool() || !band(2).get("solo").boolean(), "and back");
    push("Side");
    check(band(2).get("pl").str() == "s", "Side");
    push("Auto gain");
    check(a.param(0, 0, "auto").boolean(), "Auto gain");

    // its own large window: the same device with a big graph, and back
    {
      push("Window");
      a.settle(0.6);
      dev::FloatWindow* W = D->floatWindow("ta", "q1");
      check(W && !D->chain()->panel("q1") && W->panel()->picture()->winRect().width() >= 880 && W->panel()->picture()->winRect().height() >= 360, "Window opens the EQ in its own window with a large graph");
      if (W) {
        check(W->winRect().right() <= a.app->ui().size().width() + 1 && W->winRect().bottom() <= a.app->ui().size().height() + 1 && W->winRect().top() >= 0, "the whole window is on the screen");
        auto* pic = W->panel()->picture();
        const SkRect g = dev::eqmap::inner(pic->winRect());
        const SkPoint d2 = pic->eq()->dot(g, W->panel()->state(), 2);
        drag(d2, {d2.x() + 60, d2.y() - 40});
        check(band(2).get("g").num() > -3.5 && band(2).get("f").num() > 2000, "a dot dragged in the large graph changes the song");
        a.png("eq-window.png");
        ui::View* un = nullptr;
        std::function<void(ui::View*)> go = [&](ui::View* x) { if (un || x->hidden()) return; if (x->describe().rfind("Unpin", 0) == 0) { un = x; return; } for (auto& k : x->children()) go(k.get()); };
        go(W);
        check(un != nullptr, "the window has its unpin button");
        if (un) { a.click(un->winRect().center()); a.settle(0.6); }
        check(!D->floatWindow("ta", "q1") && D->chain()->panel("q1") && std::fabs(P()->picture()->winRect().width() - 440) < 1, "unpinned it is back in the devices panel, small again");
      }
    }

    a.click(at(40, 18), 1);
    a.png("eq-graph-menu.png");
    check(a.find("Add band") && a.find("Tilt, dB an octave"), "right-click on the empty graph: Add band and the analyser's settings");
    a.app->key({true, false, Key::Escape, 0});
    a.settle();
    // the live spectrum
    auto& E = A->engine();
    auto* g = P()->picture()->eq();
    check(E.eqIds == "q1" && E.eqPre.empty(), "the engine is asked for this EQ's spectrum");
    for (int i = 0; i < 600 && gEngine > 0 && (i < 60 || E.loading()); ++i) run(a, 1 / 60.0);
    A->play(0);
    run(a, gEngine > 0 ? gEngine : 1);
    check(A->beatNow() > 1, "the playhead moves with the sound, also when the engine starts a few frames late (beat " + std::to_string(A->beatNow()) + ")");
    check(g->shows() && g->levelAt(110) > -70, "while the song plays its spectrum shows (" + std::to_string(g->levelAt(110)) + " dB at 110 Hz)");
    if (gEngine > 0) check(g->levelAt(110) > g->levelAt(70) + 12, "110 Hz (the note played) stands out");
    a.png("eq-spectrum.png");
    push("Display...");
    check(a.find("Analyser speed") && a.find("Peak line"), "Display: the analyser's settings");
    a.png("eq-display-menu.png");
    const auto loads = A->stats.loads;
    auto chip = [&](const char* head, float x) {  // the small button x points into the row under a heading
      ui::View* v = a.find(head);
      if (v) { SkRect r = v->winRect(); a.click({r.left() + x, r.bottom() + 13}); }
    };
    chip("Spectrum", 130);
    chip("Peak line", 123);
    chip("Analyser speed", 137);
    a.app->key({true, false, Key::Escape, 0});
    a.app->key({true, false, Key::Escape, 0});
    run(a, 1.0);
    check(E.eqPre == "q1" && a.param(0, 0, "an").str() == "prepost" && a.param(0, 0, "eqs").get("pk").str() == "freeze" && a.param(0, 0, "eqs").get("sp").str() == "f", "Pre+Post, Fast and Freeze are kept in the song");
    check(A->stats.loads == loads, "without a new scene for the sound");
    check(g->peakAt(110) > -70, "the peak line holds the loudest level");
    a.png("eq-prepost.png");
    if (A->playing()) A->togglePlay();
    run(a, 6);
    check(!g->shows() || g->levelAt(110) < -150, "after Stop it falls away");
    const auto drawn = a.frames;
    run(a, 0.5);
    check(a.frames - drawn < 4, "and nothing is drawn any more (" + std::to_string(a.frames - drawn) + " frames in half a second)");
    push("Analyser: Pre+Post");
    a.pick("Off");
    a.settle();
    check(E.eqIds.empty(), "Analyser off: the engine measures nothing");
    push("Linear phase");
    check(a.param(0, 0, "lin").boolean(), "Linear phase");
    // whole-EQ presets as they were
    int de = -1;
    const dev::DeviceDef& d = P()->def();
    for (int i = 0; i < (int)d.presets.size(); ++i) if (d.presets[i].name == "Dynamic de-ess") de = i;
    P()->applyPreset(de);
    a.settle(0.6);
    check(a.param(0, 0, "bands").size() == 1 && band(0).get("dyn").boolean() && band(0).get("dr").num() == -10 && band(0).get("th").num() == -34, "the preset Dynamic de-ess reacts again");
    a.png("eq-deess.png");
    check(a.song()->save(out + "/eq-saved.421", err) && a.app->openSong(out + "/eq-saved.421") && (a.settle(), band(0).get("dyn").boolean() && P()->state().bands[0].th == -34), "saved and opened again");
  }
  // ---- the Ducker's sidechain window: opened from the device, live, turned, presets, swapped, removed, undone
  if (gEngine <= 0) {
    const std::string file = out + "/duck.421";
    {
      song::Song seed;
      Value v;
      fm::json::read(R"({"bpm":120,"master":0,"tracks":[
{"id":"tk","name":"Kick","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],"fx":[]},
{"id":"tb","name":"Bass","kind":"inst","color":"#4cc9f0","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],
"clips":[{"id":"c1","name":"a","start":0,"len":16,"off":0,"loop":false,"notes":[{"s":0,"l":16,"p":45,"v":0.9}]}],
"fx":[{"id":"d1","type":"duck","on":true,"p":{"src":"tk","amt":70,"th":-30,"gain":0,"at":1,"hd":30,"rl":200,"cv":0,"la":0,"ff":120,"fo":"low","ls":false}}]}]})", v, err);
      check(seed.openValue(v, "Duck") && seed.save(file, err), "a song with a Ducker " + err);
    }
    song::setSimMeters(true);
    App a(out, file, 2100);
    ui::ArrangeScreen* A = a.app->arrangement();
    dev::DevicesDock* D = a.app->devicesDock();
    A->selectTrack(1);
    a.settle();
    auto fxOf = [&](int t) { return a.song()->value().get("tracks").at((size_t)t).get("fx"); };
    auto p = [&](const char* k) { return fxOf(1).at(0).get("p").get(k); };
    auto W = [&] { return D->duckWindow("d1"); };
    auto inside = [&](ui::View* in, const std::string& text) -> ui::View* {  // a button in there by its text
      ui::View* got = nullptr;
      std::function<void(ui::View*)> walk = [&](ui::View* v) {
        if (v->hidden()) return;
        if (v != in && v->describe() == text && !v->asLabel()) got = v;
        for (auto& k : v->children()) walk(k.get());
      };
      if (in) walk(in);
      return got;
    };
    auto inWin = [&](const std::string& text) { return inside(W(), text); };
    auto hit = [&](const std::string& text) {
      ui::View* v = inWin(text);
      check(v != nullptr, "the window has " + text);
      if (v) a.click(v->winRect().center());
      a.settle();
    };
    a.png("duck-device.png");
    if (ui::View* b = inside(D->chain(), "Window")) a.click(b->winRect().center());
    a.settle();
    check(W() && a.find("Bass ducks every time Kick plays"), "the Ducker's Window button opens the sidechain window: who ducks for whom");
    a.png("duck-window.png");
    const int loads = A->stats.loads;
    A->play(0);
    a.settle(2);
    check(A->engine().reportIds == "d1", "the engine is asked for this Ducker's reports, once");
    check(W()->graph().live(a.now) && W()->graph().mostDb() < -6, "while the song plays the window shows the trigger and the ducking (" + std::to_string(W()->graph().mostDb()) + " dB)");
    a.png("duck-live.png");
    A->selectTrack(0);
    a.settle();
    check(W() && W()->graph().live(a.now), "the window stays, live, while another track is picked");
    A->stop();
    a.settle(4.5);  // the Map's spectrum line falls to its bottom edge first (21 dB a second)
    const long f0 = a.frames;
    a.settle(1);
    check(!W()->graph().live(a.now) && a.frames - f0 < 5, "after Stop it shows the shape again and rests (" + std::to_string(a.frames - f0) + " frames in a second)");
    // a dial
    ui::Dial* d = W()->dial("amt");
    const SkPoint c = d->winRect().center();
    a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Move, c.x(), c.y() - 30, 0, 1, 0});
    a.app->pointer({PointerEvent::Up, c.x(), c.y() - 30, 0, 1, 0});
    a.settle(0.6);  // the song gets it 0.3 s after the last move
    check(p("amt").num() > 75 && A->stats.loads == loads, "Duck amount turns in the window, heard at once without a new scene (" + std::to_string(p("amt").num()) + ")");
    a.song()->undo(); A->edited(true); a.settle();
    check(p("amt").num() == 70 && std::fabs(W()->state().v.at("amt") - 70) < 1e-6, "Undo turns it back, in the window too");
    hit("Band");
    check(p("fo").str() == "band" && inWin("Only this band"), "Listen to: Band, with Focus and Only this band");
    hit("Only this band");
    check(p("bd").boolean() || p("bd").num() == 1, "Only this band is kept in the song");
    a.png("duck-band.png");
    hit("Spectral");
    check(p("fo").str() == "spec", "Listen to: Spectral");
    hit("Hear it");
    check(inWin("Hearing it") && (p("ls").boolean() || p("ls").num() == 1), "Hear it plays the trigger");
    hit("Hearing it");
    hit("Presets");
    a.png("duck-presets.png");
    a.pick("Big pump");
    a.settle();
    check(p("amt").num() == 95 && p("src").str() == "tk", "a preset changes the settings and keeps the trigger");
    hit("\xE2\x87\x84");
    check(fxOf(1).size() == 0 && fxOf(0).size() == 1 && fxOf(0).at(0).get("p").get("src").str() == "tb" && a.find("Kick ducks every time Bass plays"), "Swap: now Kick ducks when Bass plays, the window follows");
    a.song()->undo(); A->edited(true); a.settle();
    check(fxOf(1).size() == 1 && fxOf(0).size() == 0 && a.find("Bass ducks every time Kick plays"), "one Undo swaps back");
    hit("Remove");
    check(fxOf(1).size() == 0 && !W(), "Remove takes the Ducker off and closes the window");
    a.song()->undo(); A->edited(true); a.settle();
    check(fxOf(1).size() == 1 && W(), "Undo brings both back");
    hit("Show device");
    check(A->selTrack == 1, "Show device picks its track");
    // moved by its background, closed, opened again from the menu
    const SkRect r0 = W()->winRect();
    const SkPoint g{r0.left() + 5, r0.top() + 60};
    a.app->pointer({PointerEvent::Down, g.x(), g.y(), 0, 1, 0});
    for (int i = 1; i <= 5; ++i) a.app->pointer({PointerEvent::Move, g.x() - 20.f * i, g.y(), 0, 1, 0});
    a.app->pointer({PointerEvent::Up, g.x() - 100, g.y(), 0, 1, 0});
    a.settle();
    check(std::fabs(W()->winRect().left() - r0.left() + 100) < 2, "the window moves");
    D->closeDuck("d1");
    a.settle();
    check(!W() && fxOf(1).size() == 1 && A->engine().reportIds.empty() == false, "closed: the sidechain stays (its picture in the device goes on)");
    D->openDuck("tb", "d1");
    a.settle();
    const bool again = W() != nullptr;
    D->closeDuck("d1");
    a.settle();
    // a click on its cable in the Mixer opens it too
    if (A->mixer()->hidden()) A->toggleMixer();
    A->mixer()->opts.cables = true;
    A->mixer()->optsChanged();
    a.settle();
    ui::CableLane* L = A->mixer()->cableLane();
    int duck = -1;
    for (size_t i = 0; i < L->drawn(); ++i) if (L->drawnCable(i).kind == ui::Cable::Side) duck = (int)i;
    check(duck >= 0 && !W(), "the Ducker's cable shows in the Mixer");
    if (duck >= 0) {
      const SkRect lr = L->winRect();
      const SkPoint cp = L->onCable((size_t)duck);
      for (auto k : {PointerEvent::Down, PointerEvent::Up}) a.app->pointer({k, lr.left() + cp.x(), lr.top() + cp.y(), 0, 1, 0});
      a.settle();
      check(W() != nullptr, "a click on the cable opens the sidechain window");
      a.png("duck-cable.png");
    }
    A->toggleMixer();
    a.settle();
    check(again && W() && std::fabs(W()->winRect().left() - r0.left() + 100) < 2, "it opens where it was left (" + std::to_string(r0.left()) + " to " + std::to_string(W() ? W()->winRect().left() : -1) + ")");
  }
  // ---- the modulators inside a device
  if (gEngine <= 0) {
    fs::remove_all(out + "/state");
    fs::create_directories(out + "/state");
    App a(out, file, 2300);  // the effect and its modulators column stand in the window behind the wider instrument
    auto* A = a.app->arrangement();
    auto* D = a.dock();
    A->selectTrack(0);
    a.settle();
    auto P = [&] { return D->chain()->panel("f1"); };
    auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
    auto in = [](ui::View* root, const std::string& what) {  // its first shown view that is called this
      std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
        if (v->hidden()) return nullptr;
        if (v->describe() == what) return v;
        for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
        return nullptr;
      };
      return go(root);
    };
    auto hit = [&](ui::View* root, const std::string& what, int button = 0) {
      ui::View* v = root ? in(root, what) : nullptr;
      check(v, "there is \"" + what + "\"");
      if (v) a.click(v->winRect().center(), button);
    };
    const std::string mapTip = "Map: click, then click any knob in the devices to modulate it";
    const float w0 = P()->bounds().width();
    hit(P(), "Show this device's modulators");
    check(P()->modsOpen() && P()->bounds().width() > w0 + 90 && P()->picture()->winRect().left() > P()->modsColumn()->winRect().right() - 1, "the rail's button opens them inside the device, left of the picture");
    check(!D->modulatorsOpen(), "the Modulators tab stays closed");
    a.png("mods-empty.png");
    hit(P(), "add a modulator");
    a.png("mods-menu.png");
    a.pick("LFO");
    check(mods().size() == 1 && mods().at(0).get("type").str() == "lfo" && mods().at(0).get("dev").str() == "f1", "an LFO is added and belongs to this device");
    check(P()->modsColumn()->controls() && P()->modsColumn()->count() == 1, "its slot and its controls show");
    // map it: the line, the snap, the link
    ui::View* slot = in(P(), "modulator LFO 1");
    check(slot, "the slot has its name");
    hit(slot, mapTip);
    auto* M = static_cast<dev::ModMapper*>(a.find("map a modulator"));
    check(M && M->targets().size() > 4, "the map button waits for a knob");
    const SkPoint k = P()->dial("freq")->winRect().center();
    const uint64_t drawn = a.app->ui().stats().framesDrawn;
    for (int i = 0; i < 10; ++i) { a.app->pointer({PointerEvent::Move, k.x() - 100 + 10 * i, k.y()}); a.frame(); }
    a.app->pointer({PointerEvent::Move, k.x(), k.y()});
    a.frame();
    check(M && M->snapped() == "f:ta:f1:freq", "the line snaps to the knob under the pointer");
    std::printf("     frames that painted while the line moved: %d of 11\n", (int)(a.app->ui().stats().framesDrawn - drawn));
    a.png("mods-map.png");
    const double freq = a.param(0, 0, "freq").num();
    a.click(k);
    check(!a.find("map a modulator") && mods().at(0).get("routes").size() == 1 && mods().at(0).get("routes").at(0).get("pid").str() == "f:ta:f1:freq", "a click links it");
    check(a.param(0, 0, "freq").num() == freq, "the knob did not turn by it");
    check(P()->dial("freq")->look().mod, "the knob shows what moves it");
    a.png("mods-linked.png");
    hit(in(P(), "modulator LFO 1"), mapTip);
    a.click(P()->dial("freq")->winRect().center(), 1);  // ("q" can lie outside the window here)
    std::string open;
    for (ui::View* l : a.app->ui().layers()) open += " [" + l->describe() + "]";
    check(!a.find("map a modulator") && mods().at(0).get("routes").size() == 1 && open.empty(), "right-click stops it and opens no menu" + open);
    hit(in(P(), "modulator LFO 1"), mapTip);
    a.app->key({true, false, Key::Escape, 0});
    a.settle();
    check(!a.find("map a modulator"), "Escape stops it");
    // playing: the wave moves, nothing else is asked for it
    A->play(0);
    a.settle(0.3);
    const uint64_t w1 = P()->modsColumn()->wavesDrawn;
    a.settle(1);
    const uint64_t perS = P()->modsColumn()->wavesDrawn - w1;
    check(perS > 10 && perS <= 33, "while the song plays its wave moves, at most 30 times a second (" + std::to_string(perS) + ")");
    a.png("mods-play.png");
    A->stop();
    a.settle(1);
    const uint64_t w2 = P()->modsColumn()->wavesDrawn;
    a.settle(1);
    check(P()->modsColumn()->wavesDrawn == w2, "stopped it rests");
    // on / off
    hit(P()->modsColumn()->controls(), "On / off");
    check(mods().at(0).get("off").boolean() && !A->knobLook("f:ta:f1:freq").mod.any, "off: it moves nothing");
    hit(P()->modsColumn()->controls(), "On / off");
    check(!mods().at(0).get("off").boolean() && A->knobLook("f:ta:f1:freq").mod.any, "on again");
    // a second, in the next slot; the other device has none of them
    hit(P(), "add a modulator");
    a.pick("Steps");
    check(mods().size() == 2 && P()->modsColumn()->count() == 2 && D->chain()->panel("f2")->modsColumn()->count() == 0, "a second one; the other device has none");
    a.png("mods-steps.png");
    for (const char* n : {"Random", "Envelope", "Sidechain"}) { hit(P(), "add a modulator"); a.pick(n); a.png(std::string("mods-") + n + ".png"); }
    check(P()->modsColumn()->count() == 5, "five in two columns");
    // the tab shows the same list
    hit(in(P(), "modulator Sidechain 5"), "modulator Sidechain 5");
    check(!P()->modsColumn()->controls(), "a click on the open slot closes its controls");
    hit(P(), kMap);
    check(D->modulatorsOpen() && D->modulatorsView()->count() == 5, "the Map button still opens the Modulators tab, with the same ones");
    hit(P(), kMap);
    // the bin and undo
    hit(in(P(), "modulator LFO 1"), "Remove this modulator (undo brings it back)");
    check(mods().size() == 4 && P()->modsColumn()->count() == 4, "the bin removes it");
    a.song()->undo(); A->edited(true); a.settle();
    check(mods().size() == 5 && P()->modsColumn()->count() == 5 && in(P(), "modulator LFO 1"), "Undo brings it back");
    // its own window
    D->floatDevice("f1");
    a.settle();
    auto* F = D->floatWindow("ta", "f1");
    check(F && F->panel()->modsOpen() && F->panel()->modsColumn()->count() == 5, "pinned in its own window it keeps them");
    if (F) {
      hit(in(F->panel(), "modulator LFO 1"), mapTip);
      a.click(F->panel()->dial("q")->winRect().center());
      check(mods().at(0).get("routes").size() == 2, "and maps there too");
      a.png("mods-window.png");
    }
    // saved with the song
    check(a.song()->save(out + "/mods.421", err), "the song saves");
  }
  if (gEngine <= 0) {
    App a(out, out + "/mods.421", 1800);
    a.app->arrangement()->selectTrack(0);
    a.settle();
    auto* F = a.dock()->floatWindow("ta", "f1");
    check(F && F->panel()->modsOpen() && F->panel()->modsColumn()->count() == 5, "opened again: the same modulators, still open");
  }
  // ---- the Vector Map modulator: moving particles
  if (gEngine <= 0) {
    fs::remove_all(out + "/state");
    fs::create_directories(out + "/state");
    App a(out, file, 2400);
    auto* A = a.app->arrangement();
    auto* D = a.dock();
    A->selectTrack(0);
    a.settle();
    auto P = [&] { return D->chain()->panel("f1"); };
    auto mod = [&] { return a.song()->value().get("tracks").at(0).get("mods").at(0); };
    std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& what) -> ui::View* {
      if (!v || v->hidden()) return nullptr;
      if (v->describe() == what || (!v->tip.empty() && v->tip == what)) return v;
      for (auto& k : v->children()) if (ui::View* r = in(k.get(), what)) return r;
      return nullptr;
    };
    auto hit = [&](ui::View* root, const std::string& what) {
      ui::View* v = in(root, what);
      check(v, "there is \"" + what + "\"");
      if (v) a.click(v->winRect().center());
    };
    auto E = [&] { return P()->modsColumn()->controls(); };
    hit(P(), "Show this device's modulators");
    hit(P(), "add a modulator");
    a.png("vmap-menu.png");
    a.pick("Vector Map");
    check(song::isVm(mod()) && E() && E()->field(), "a Vector Map is added, its field and controls show");
    a.settle(2);
    a.png("vmap-empty.png");
    auto mapTo = [&](const char* key) { hit(E(), "Click here, then click any knob in the devices"); a.click(P()->dial(key)->winRect().center()); a.settle(); };
    mapTo("freq");
    mapTo("q");
    check(mod().get("routes").size() == 2 && mod().get("routes").at(0).get("at").str() == "x" && mod().get("routes").at(1).get("pt").num() == 1, "each new output follows the next particle");
    a.settle(2);
    // nothing touched, the song stands: nothing is drawn
    a.app->pointer({PointerEvent::Move, 900, 300});
    a.settle(2);
    const uint64_t d0 = E()->field()->drawn;
    const long f0 = a.frames;
    a.settle(1);
    check(E()->field()->drawn == d0, "stopped and untouched it rests (" + std::to_string(a.frames - f0) + " frames)");
    const auto dot0 = E()->field()->dot(0);
    const SkPoint mid = E()->field()->winRect().center();
    a.app->pointer({PointerEvent::Move, mid.x(), mid.y()});
    a.settle(1);
    const uint64_t dh = E()->field()->drawn - d0;
    check(dh > 15 && dh <= 33 && std::fabs(E()->field()->dot(0).x - dot0.x) > 1e-3, "under the pointer the particles fly, at most 30 pictures a second (" + std::to_string(dh) + ")");
    a.app->pointer({PointerEvent::Move, 900, 300});
    a.settle(1);
    const uint64_t d1 = E()->field()->drawn;
    a.settle(1);
    check(E()->field()->drawn == d1, "and rest when it leaves");
    // while the song plays the picture is the engine's movement
    al::vmap::get(song::vmPar(mod()), 120);
    A->play(0);
    a.settle(1);
    const uint64_t d2 = E()->field()->drawn;
    a.settle(1);
    const uint64_t dp = E()->field()->drawn - d2;
    check(E()->field()->follows() && dp > 10 && dp <= 33, "playing it follows the song, at most 30 pictures a second (" + std::to_string(dp) + ")");
    const auto now = E()->field()->dot(0), want = al::vmap::find(song::vmPar(mod()))->at(a.song()->tempo.secOf(A->beatNow()), 0);
    check(std::fabs(now.x - want.x) < .1 && std::fabs(now.y - want.y) < .1, "at the song's own place");
    const auto L = A->knobLook("f:ta:f1:freq");
    check(L.mod.any && L.mod.live && L.mod.lo < -.3 && L.mod.hi > .3, "the knob shows the range and where it is now");
    a.png("vmap-play.png");
    A->stop();
    a.settle(1);
    // which particle, which of its values
    check(in(E(), song::kVmAttrs[0].tip), "the output says X");
    hit(E(), song::kVmAttrs[0].tip);
    a.png("vmap-attr.png");
    a.pick("Distance");
    check(mod().get("routes").at(0).get("at").str() == "d" && A->knobLook("f:ta:f1:freq").mod.lo == 0, "Distance only pushes one way");
    hit(E(), "Which particle this output follows. The numbers are shown in the picture. If there are fewer particles than this number, the last one is used");
    a.pick("Particle 3");
    check(mod().get("routes").at(0).get("pt").num() == 2, "the output follows particle 3");
    // its depth: drag, double-click
    auto* bar = in(E(), "depth on Cutoff");
    check(bar, "the output's depth bar");
    if (bar) {
      const SkPoint c = bar->winRect().center();
      a.app->pointer({PointerEvent::Move, c.x(), c.y()});
      a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 1, 0});
      for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, c.x() + 5.f * i, c.y(), 0, 1, 0}); a.frame(); }
      a.app->pointer({PointerEvent::Up, c.x() + 25, c.y(), 0, 1, 0});
      a.settle();
      const double d = mod().get("routes").at(0).get("d").num();
      check(d > .4, "dragging it sideways moves the knob further (" + std::to_string(d) + ")");
      a.app->pointer({PointerEvent::Down, c.x(), c.y(), 0, 2, 0});
      a.app->pointer({PointerEvent::Up, c.x(), c.y(), 0, 2, 0});
      a.settle();
      check(std::fabs(mod().get("routes").at(0).get("d").num() + d) < 2e-3, "a double-click turns it round");
    }
    // the range bar under the field
    {
      auto* f = E()->field();
      const SkRect r = f->winRect(), sq = f->square();
      const SkPoint p{r.left() + sq.right(), r.top() + sq.bottom() + 11};
      a.app->pointer({PointerEvent::Move, p.x(), p.y()});
      a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
      for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, p.x() - 10.f * i, p.y(), 0, 1, 0}); a.frame(); }
      a.app->pointer({PointerEvent::Up, p.x() - 50, p.y(), 0, 1, 0});
      a.settle();
      const double x1 = mod().get("p").get("x1").num();
      check(x1 > .5 && x1 < .75, "the bar's end keeps the particles further left (" + std::to_string(x1) + ")");
    }
    // the particles' knobs
    hit(E(), "The knobs for the movement of the particles");
    a.settle(2);
    a.png("vmap-particles.png");
    hit(E(), "A slowly changing stream carries the particles");
    check(mod().get("p").get("mot").str() == "w" && in(E(), std::string("Drift: ") + song::vmKey("dri").tip) && !in(E(), std::string("Gravity: ") + song::vmKey("grav").tip), "Flow has its own knobs");
    a.settle(2);
    a.png("vmap-flow.png");
    hit(E(), "Ready-made movements. Your outputs stay as they are");
    a.png("vmap-presets.png");
    a.pick("Swarm");
    check(mod().get("p").get("num").num() == 8 && mod().get("p").get("mot").str() == "f" && mod().get("p").get("tab").str() == "p" && mod().get("routes").size() == 2, "a ready-made movement keeps the outputs");
    // never more than eight
    hit(E(), "The knobs it moves");
    D->openModulators("f1");
    a.settle();
    for (const auto& k : song::knobsOf(a.song()->value().get("tracks"), 0)) D->modulatorsView()->addPid(k.pid);
    a.settle();
    check(mod().get("routes").size() == 8, "at most eight outputs");
    check(D->modulatorsView()->field(), "the Modulators tab shows it too");
    a.png("vmap-tab.png");
    D->openModulators("f1");
    a.settle();
    a.png("vmap-eight.png");
    a.song()->undo(); A->edited(true); a.settle();
    check(mod().get("routes").size() < 8, "Undo works on it");
    check(a.song()->save(out + "/vmap.421", err), "the song saves");
    song::Song b;
    check(b.open(out + "/vmap.421", err) && song::isVm(b.value().get("tracks").at(0).get("mods").at(0)), "and opens again with it " + err);
  }
  if (gEngine <= 0) testSigil(out, file);
  if (gEngine <= 0) testWeather(out, file);
  if (gEngine <= 0) testWeb(out, file);
  if (gEngine <= 0) testTide(out, file);
  if (gEngine <= 0) testMovement(out, file);
  if (gEngine <= 0) testPictureControls(out);
  if (gEngine <= 0) testShaperCurve(out);
  if (gEngine <= 0) testPicTools(out);
  if (gEngine <= 0) testFxSteps(out);
  if (gEngine <= 0) testNoteLengths(out);
  if (gEngine <= 0) testChordKeys(out);
  if (gEngine <= 0) testKeystone(out);
  if (gEngine <= 0) testVolumeShaper(out);
  // ---- an own preset of a Sampler keeps its sample, for every song
  if (gEngine <= 0) {
    fs::remove_all(out + "/state");
    fs::create_directories(out + "/state");
    std::string buf, kept;
    auto sampler = [](App& a, const std::string& id) {
      Value T = a.song()->value().get("tracks").at(0), I = fm::objWith(T.get("inst"), fm::key("preset"), Value::str("sampler"));
      if (!id.empty()) I = fm::objWith(fm::objWith(I, fm::key("buf"), Value::str(id)), fm::key("sname"), Value::str("Snare 7"));
      a.song()->setTrackDevices(0, "inst", I, false);
      a.app->arrangement()->edited(true);
      a.app->arrangement()->selectTrack(0);
      a.settle();
    };
    auto inst = [](App& a) { return a.song()->value().get("tracks").at(0).get("inst"); };
    auto files = [&] { int n = 0; std::error_code ec; for (auto& f : fs::directory_iterator(out + "/state/preset-sounds", ec)) { (void)f; ++n; } return n; };
    std::vector<float> snd(24000);
    for (size_t i = 0; i < snd.size(); ++i) snd[i] = 0.5f * std::sin((float)i * 0.05f) * (1 - (float)i / 24000);
    {
      App a(out, file);
      buf = a.song()->addAudio(snd, {}, 48000, err);
      check(!buf.empty(), "a sample is in the song " + err);
      sampler(a, buf);
      auto* P = a.dock()->chain()->panel("inst");
      check(P && P->state().type == "sampler", "the Sampler shows");
      std::string save;
      ui::openMenu(a.app->ui(), P->presetMenu(), {P->winRect().left(), 60});
      a.settle();
      for (auto& m : P->presetMenu()) if (m.label.rfind("Save as", 0) == 0) save = m.label;
      a.pick(save);
      a.app->text({"Tight snare"});  // the suggested name is selected: typing replaces it
      a.settle(0.1);
      a.app->key({true, false, Key::Enter, 0});
      a.settle();
      check(files() == 1 && inst(a).get("buf").str() == buf, "saving keeps the sample in a file; the song's Sampler is as it was");
      a.settle(1.5);
    }
    {
      App a(out, file);  // another song, without the sample
      check(a.song()->wavPath(buf).empty(), "the other song has no such sample");
      sampler(a, "");
      auto* P = a.dock()->chain()->panel("inst");
      ui::openMenu(a.app->ui(), P->presetMenu(), {P->winRect().left(), 60});
      a.settle();
      a.pick("My presets");
      a.pick("Tight snare");
      kept = std::string(inst(a).get("buf").str());
      const auto it = a.song()->audio.find(kept);
      check(!kept.empty() && it != a.song()->audio.end() && it->second.len == 24000 && !a.song()->wavPath(kept).empty(), "the preset brings its sample into that song");
      check(inst(a).get("sname").str() == "Snare 7", "with its name");
      check(a.song()->save(out + "/sampler.421", err), "the song saves " + err);
      a.dock()->chain()->panel("inst")->presetMenu();
      check(files() == 1, "nothing is left behind beside the preset's file");
    }
    {
      song::Song s;
      check(s.open(out + "/sampler.421", err) && s.audio.count(kept) && s.audio[kept].len == 24000, "saved and opened again the song has the sample itself");
    }
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
