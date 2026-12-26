// Fortuan Native: the quick moves of tools and mouse, made with real keys and drags (arrange/quick.cpp, ease/holds.cpp): hold a
// tool's key, hear one clip alone, chop into pieces, paint copies, the zoom box, scrubbing.
//   fortuan_native_quick_test --out DIR [--engine]      (exit 0 = every check passed; --engine: with 421Thalamus)
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/quick.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "ease/holds.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using T = ui::ArrangeScreen::Tool;

namespace {
int gFails = 0;
std::string gOut;
bool gEngine = false;
double gClock = 100;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool same(double a, double b, double e = 1e-4) { return std::fabs(a - b) < e; }

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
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
  ui::ArrangeScreen* A;
  song::Song* S = nullptr;
  std::string dir;
  double now = 0;
  int W = 1440, H = 1000, songs = 0;
  explicit Rig(const std::string& d) : dir(d) {
    fs::create_directories(d + "/settings");
    host.dir = d + "/settings";
    app = std::make_unique<AppCore>(host, 50, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    app->showArrangement(true);
    A = app->arrangement();
  }
  ~Rig() { app->frame().shutdown(); }
  // an audio track (c1 at 0, 8 beats; c2 at 32), an instrument track (m1 at 4, 6 beats, three notes), an empty one, a muted one
  void fresh() {
    const std::string pluck = fm::json::toText(dev::newInst(*dev::Catalog::get().inst("pluck")));
    const std::string text = R"({"bpm":120,"tracks":[
      {"id":"t1","kind":"audio","name":"Beat","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[
        {"id":"c1","name":"Loop","buf":"b1","start":0,"len":8,"off":0,"dur":4},{"id":"c2","name":"Loop","buf":"b1","start":32,"len":4,"off":2,"dur":4}]},
      {"id":"t2","kind":"inst","name":"Pluck","color":"#80ed99","vol":0.8,"pan":0,"fx":[],"inst":)" + pluck + R"(,"clips":[
        {"id":"m1","name":"Notes","start":4,"len":6,"off":0,"notes":[{"s":0,"l":2,"p":57,"v":0.8},{"s":2,"l":1,"p":60,"v":0.8},{"s":3,"l":1,"p":64,"v":0.8}]}]},
      {"id":"t3","kind":"inst","name":"Empty","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"inst":)" + pluck + R"(,"clips":[]},
      {"id":"t4","kind":"audio","name":"Quiet","color":"#ffd166","vol":0.8,"pan":0,"mute":true,"fx":[],"clips":[
        {"id":"q1","name":"Loop","buf":"b1","start":16,"len":8,"off":0,"dur":4}]}]})";
    fm::Value v;
    std::string err;
    if (!fm::json::read(text, v, err)) { check(false, "the test song reads: " + err); return; }
    auto s = std::make_unique<song::Song>();
    s->openValue(v, "quick test " + std::to_string(++songs));
    s->writeAudio(dir + "/audio" + std::to_string(songs), err);
    std::vector<float> x(4 * 48000);
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.4f * (float)std::sin(i * 0.03);
    if (s->addAudioAs("b1", x, x, 48000, err).empty()) check(false, "the test audio: " + err);
    A->openSong(std::move(s));
    S = A->song();
    A->setTool(T::Pointer);
    A->focus();
    A->locate(60);  // out of the way: its line can be grabbed in the tracks
    settle();
    until([&] { return !A->engine().loading(); });
  }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    gClock += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  }
  void settle(double s = .3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  bool until(const std::function<bool()>& f, double secs = 20) {
    for (int i = 0; i < secs * 200; ++i) { if (f()) return true; frame(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    return f();
  }
  void shot(const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((gOut + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  void down(Key k, uint32_t m = 0, bool repeat = false) { app->key({true, repeat, k, m}); frame(); }
  void up(Key k, uint32_t m = 0) { app->key({false, false, k, m}); frame(); }
  void tap(Key k, uint32_t m = 0) { down(k, m); up(k, m); }
  void at(PointerEvent::Kind k, float x, float y, uint32_t mods = 0) { app->pointer({k, x, y, 0, 1, mods}); frame(); }
  void press(float x, float y, uint32_t mods = 0) { at(PointerEvent::Move, x, y, mods); at(PointerEvent::Down, x, y, mods); }
  void drag(float x0, float y0, float x1, float y1, uint32_t mods = 0) {
    press(x0, y0, mods);
    for (int i = 1; i <= 6; ++i) at(PointerEvent::Move, x0 + (x1 - x0) * i / 6, y0 + (y1 - y0) * i / 6, mods);
    at(PointerEvent::Up, x1, y1, mods);
  }
  float x(double beat) const { return A->timeline()->winRect().left() + float((beat - A->view().x0) * A->view().ppb); }
  float y(int track, float in = .6f) const { return A->timeline()->winRect().top() + A->rowTop(track) - A->view().y0 + A->rowHeight(track) * in; }
  const song::Clip* clip(const std::string& id) { int t, c; return S->findClip(id, t, c) ? &S->tracks[(size_t)t].clips[(size_t)c] : nullptr; }
  std::string song() const { return fm::json::toText(S->value()); }
  size_t steps() const { return S->history().undoSteps().size(); }
  bool even(int track, double from, double each, size_t n) const {  // n clips of this length, one after another
    std::vector<double> at;
    for (const song::Clip& c : S->tracks[(size_t)track].clips) if (c.start > from - 1e-3 && c.start < from + each * n - 1e-3) { if (!same(c.len, each, 1e-3)) return false; at.push_back(c.start); }
    std::sort(at.begin(), at.end());
    if (at.size() != n) return false;
    for (size_t i = 0; i < n; ++i) if (!same(at[i], from + each * i, 1e-3)) return false;
    return true;
  }
};

void testHoldKeys(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  R.tap(Key::B);
  check(A->tool == T::Pencil, "Hold: a short tap on B switches to the Pencil and stays");
  R.tap(Key::B);
  check(A->tool == T::Pointer, "Hold: the next tap goes back to the Pointer");
  R.down(Key::Num5);
  const bool lent = A->tool == T::Scissors;
  for (int i = 0; i < 40; ++i) R.down(Key::Num5, 0, true);
  const bool stays = A->tool == T::Scissors;
  R.up(Key::Num5);
  check(lent && stays && A->tool == T::Pointer, "Hold: 5 held for more than half a second lends the Scissors, the key's repeats change nothing, letting go brings the Pointer back");
  R.down(Key::Num5);
  R.press(R.x(2), R.y(0));
  R.at(PointerEvent::Up, R.x(2), R.y(0));
  R.up(Key::Num5);
  check(A->tool == T::Pointer && R.S->tracks[0].clips.size() == 3, "Hold: one quick cut while 5 is down, and the Pointer is back");
  R.tap(Key::Z, kPrimary);
  R.down(Key::Num5);
  R.press(R.x(2), R.y(0));
  R.up(Key::Num5);
  const bool during = A->tool == T::Scissors;
  R.at(PointerEvent::Up, R.x(2), R.y(0));
  check(during && A->tool == T::Pointer && R.S->tracks[0].clips.size() == 3, "Hold: the key let go before the mouse: the move is finished first");
  R.tap(Key::Z, kPrimary);
  R.tap(Key::Num4);
  R.down(Key::B);
  R.settle(.6);
  R.up(Key::B);
  check(A->tool == T::Eraser, "Hold: it goes back to the tool from before, not always to the Pointer");
  R.tap(Key::Num1);
  // what can go wrong with a key that is held: none of it leaves a tool in the hand
  auto wrong = [&](const std::string& what, const std::function<void()>& f) {
    R.at(PointerEvent::Move, R.x(3), R.y(0));
    R.down(Key::Num5);
    const bool lent2 = A->tool == T::Scissors;
    f();
    R.settle(.1);
    check(lent2 && A->tool == T::Pointer && !A->zoomKey, "Hold: " + what + ": the Pointer is back");
    R.up(Key::Num5);
    check(A->tool == T::Pointer, "Hold: " + what + ": a release that comes late changes nothing");
  };
  wrong("another program takes the keyboard", [&] { R.app->keysLost(); });
  wrong("a menu opens", [&] { ui::openMenu(R.app->ui(), {{"One", [] {}}}, {300, 300}); });
  R.tap(Key::Escape);
  R.settle(.1);
  wrong("the keyboard goes during a press", [&] { R.press(R.x(3), R.y(0)); R.app->keysLost(); });
  R.at(PointerEvent::Up, R.x(3), R.y(0));
  while (R.S->canUndo()) R.S->undo();
  A->edited(true);
  R.settle(.1);
  R.down(Key::Num5);
  R.settle(.6);
  R.down(Key::Num4);
  R.up(Key::Num5);
  R.settle(.6);
  R.up(Key::Num4);
  check(A->tool == T::Pointer, "Hold: two tools' keys, let go in the order they went down, end at the Pointer");
  R.down(Key::Z);
  R.app->keysLost();
  R.up(Key::Z);
  check(!A->zoomKey && A->tool == T::Pointer, "Hold: the zoom key that lost its release lets go");
  A->select({"c1"}, false);
  const std::string whole = R.song();
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  R.app->keysLost();
  check(!A->chopDrag, "Hold: a chop that lost its release is over");
  R.up(Key::Up, kPrimary);
  R.up(Key::E, kPrimary);
  while (R.S->canUndo() && R.song() != whole) R.S->undo();
  A->edited(true);
  R.settle(.1);
  // the note editor
  A->select({"m1"}, false);
  A->openPianoRoll("m1");
  R.settle();
  ui::PianoRoll* P = A->pianoRoll();
  P->focus();
  P->setTool(ui::PianoRoll::Tool::Select);
  R.down(Key::Num4);
  const bool erase = P->tool == ui::PianoRoll::Tool::Erase;
  R.settle(.6);
  R.up(Key::Num4);
  check(erase && P->tool == ui::PianoRoll::Tool::Select, "Hold: the same in the note editor");
  R.tap(Key::Num4);
  check(P->tool == ui::PianoRoll::Tool::Erase, "Hold: and a tap stays there too");
  P->setTool(ui::PianoRoll::Tool::Select);
  P->close();
  A->focus();
  R.settle();
}

void testChop(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  const std::string was = R.song();
  A->select({"c1"}, false);
  A->locate(4);
  R.tap(Key::E, kPrimary);
  check(R.even(0, 0, 4, 2), "Chop: a plain Cmd/Ctrl+E cuts at the playhead");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: one undo joins it again");
  const size_t n0 = R.steps();
  A->select({"c1"}, false);
  A->locate(3);
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  const bool two = R.even(0, 0, 4, 2) && A->chopN == 2;
  R.down(Key::Up, kPrimary);
  const bool three = R.even(0, 0, 8 / 3.0, 3) && A->chopN == 3;
  R.down(Key::Up, kPrimary);
  R.down(Key::Up, kPrimary);
  R.down(Key::Up, kPrimary);
  const bool eight = R.even(0, 0, 1, 8) && A->chopN == 8 && A->sel.size() == 8;
  R.shot("chop");
  R.down(Key::Down, kPrimary);
  const bool six = R.even(0, 0, 8 / 6.0, 6);
  R.up(Key::E, kPrimary);
  check(two && three && eight && six && A->chopN == 0, "Chop: Cmd/Ctrl+E held, Up and Down go through 2, 3, 4, 6, 8 equal pieces, the number shows and goes");
  check(R.steps() == n0 + 1 && same(R.S->tracks[0].clips.size(), 7), "Chop: one undo step, the other clip is untouched");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: one undo and the clip is whole");
  A->select({"c1", "m1"}, false);
  R.down(Key::E, kPrimary);
  R.press(R.x(20), R.y(0));
  R.at(PointerEvent::Move, R.x(20), R.y(0) - 14);
  R.at(PointerEvent::Move, R.x(20), R.y(0) - 28);
  R.at(PointerEvent::Move, R.x(20), R.y(0) - 42);
  R.at(PointerEvent::Up, R.x(20), R.y(0) - 42);
  R.app->modifiers(0);  // Command is let go first, as on a Mac
  check(R.even(0, 0, 2, 4) && R.even(1, 4, 1.5, 4) && A->chopN == 0, "Chop: dragging up does the same, for all selected clips, and letting go of Command ends it");
  R.up(Key::E);
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: and one undo again");
  A->select({"c1"}, false);
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  R.down(Key::Down, kPrimary);
  R.up(Key::E, kPrimary);
  check(R.song() == was, "Chop: back below two pieces the clip is as it was");
  A->setRange({2, 6, "t1|", "t1|"});
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  R.up(Key::E, kPrimary);
  check(R.even(0, 2, 2, 2) && R.S->tracks[0].clips.size() == 5, "Chop: with a time range only what lies in it");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: the range's cuts and the pieces are one undo step");
  A->setRange({0, 2, "t1|", "t1|"});
  A->addRange();  // Shift by hand
  A->setRange({4, 6, "t1|", "t1|"}, true);
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  R.up(Key::E, kPrimary);
  check(R.even(0, 0, 1, 2) && R.even(0, 4, 1, 2) && R.S->tracks[0].clips.size() == 7, "Chop: in several time ranges at once");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: one undo for all of them");
  A->setRange({});
  A->select({"c1"}, false);
  R.app->frame().cmds.run("clip.chop16");
  check(R.even(0, 0, .5, 16), "Chop: the menu's 16 pieces");
  R.tap(Key::Z, kPrimary);
  // notes
  A->select({"m1"}, false);
  A->openPianoRoll("m1");
  R.settle();
  ui::PianoRoll* P = A->pianoRoll();
  P->focus();
  P->selectIdx({0}, false);
  R.down(Key::E, kPrimary);
  R.down(Key::Up, kPrimary);
  R.down(Key::Up, kPrimary);
  R.down(Key::Up, kPrimary);
  R.shot("chop-notes");
  R.up(Key::E, kPrimary);
  const std::vector<song::Song::ENote> ns = R.S->clipNotes("m1");
  int half = 0;
  for (auto& k : ns) half += k.p == 57 && same(k.l, .5);
  check(ns.size() == 6 && half == 4 && R.S->tracks[1].clips.size() == 1, "Chop: selected notes in the note editor, the clip stays whole (" + std::to_string(ns.size()) + " notes)");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Chop: one undo for the notes");
  P->close();
  A->focus();
  R.settle();
}

void testPencil(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  const std::string was = R.song();
  const size_t n0 = R.steps();
  A->setTool(T::Pencil);
  A->select({"m1"}, false);
  R.drag(R.x(7), R.y(1), R.x(24), R.y(1));
  check(R.even(1, 4, 6, 4) && R.steps() == n0 + 1, "Pencil: a drag from a clip paints copies one after another, one undo step");
  bool notes = true;
  for (const song::Clip& c : R.S->tracks[1].clips) notes = notes && c.notes.size() == 3;
  check(notes, "Pencil: the copies hold the same notes");
  R.shot("copies");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Pencil: one undo takes all copies away");
  R.drag(R.x(33), R.y(0), R.x(25), R.y(0));
  check(R.even(0, 24, 4, 3), "Pencil: to the left the copies go in front, audio too");
  R.tap(Key::Z, kPrimary);
  R.press(R.x(17), R.y(2));
  R.at(PointerEvent::Up, R.x(17), R.y(2));
  check(R.even(2, 16, 4, 1), "Pencil: a click is the one-bar clip, as before");
  R.tap(Key::Z, kPrimary);
  R.app->frame().prefs.set("arrange.snap", frame::Json(std::string("1/4")));
  R.settle();
  R.drag(R.x(17.1), R.y(2), R.x(27), R.y(2));
  check(R.S->tracks[2].clips.size() == 1 && same(R.S->tracks[2].clips[0].start, 17) && same(R.S->tracks[2].clips[0].len, 10) && R.steps() == n0 + 1,
        "Pencil: a drag on empty ground draws a clip of that length, one undo step");
  R.tap(Key::Z, kPrimary);
  check(R.song() == was, "Pencil: and one undo takes it away");
  A->setTool(T::Pointer);
}

void testZoomBox(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  const ui::ArrView v0 = A->view();
  auto home = [&] { return same(A->view().x0, v0.x0) && same(A->view().ppb, v0.ppb) && same(A->view().y0, v0.y0) && same(A->view().scale, v0.scale); };
  R.down(Key::Z);
  R.press(R.x(4), R.y(1, .02f));
  R.at(PointerEvent::Move, R.x(8), R.y(1, .5f));
  R.at(PointerEvent::Move, R.x(12), R.y(1, .98f));
  R.shot("zoom-box");
  R.at(PointerEvent::Up, R.x(12), R.y(1, .98f));
  R.up(Key::Z);
  R.settle();
  const double w = A->timelineWidth() / A->view().ppb;
  check(same(A->view().x0, 4, .1) && same(w, 8, .1) && A->rowHeight(1) > 1.5 * 74, "Zoom box: Z held, the box fills the window in time and height (" + std::to_string(w) + " beats, row " + std::to_string(A->rowHeight(1)) + ")");
  R.shot("zoomed");
  R.tap(Key::Z);
  check(home(), "Zoom box: a tap on Z right after it goes back");
  A->select({"c2"}, false);
  R.down(Key::Z);
  const bool waits = home();
  R.up(Key::Z);
  R.settle();
  check(waits && A->view().ppb > v0.ppb && A->view().x0 > 20, "Zoom box: a tap on Z still zooms to the selection");
  R.tap(Key::X);
  check(home(), "Zoom box: X goes back");
  R.app->frame().cmds.run("view.zoomBox");
  R.drag(R.x(4), R.y(0), R.x(12), R.y(1));
  R.settle();
  const bool in = A->view().ppb > v0.ppb && !A->zoomOnce;
  R.tap(Key::X);
  check(in && home(), "Zoom box: from the menu, for one box; X goes back in time and height");
  R.down(Key::Z);
  R.press(R.x(4), R.y(0));
  R.at(PointerEvent::Move, R.x(12), R.y(1));
  R.tap(Key::Escape);
  R.at(PointerEvent::Up, R.x(12), R.y(1));
  R.up(Key::Z);
  check(home(), "Zoom box: Esc drops it");
}

void testListen(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  song::Engine& E = A->engine();
  A->select({"m1"}, false);
  A->locate(2);
  R.S->setLoop(true, 0, 4, false);
  R.settle();
  const std::string was = R.song();
  const size_t n0 = R.steps();
  // the scene has that clip and nothing else, also when its track is muted
  R.S->hearClip = "q1";
  const fm::Value N = R.S->sceneLive(48000, R.S->audioDir()).get("nodes");
  R.S->hearClip.clear();
  int heard = 0, other = 0;
  bool open = true;
  for (size_t i = 0; i < N.size(); ++i) {
    const fm::Value n = N.at(i);
    const size_t k = n.get("clips").size() + n.get("aclips").size();
    if (n.get("id").str() == "t4") { heard += (int)k; open = !(n.get("mute").isBool() && n.get("mute").boolean()); }
    else other += (int)k;
  }
  check(heard == 1 && other == 0 && open, "Listen: the sound engine gets only that clip, its muted track is open");
  R.down(Key::Y);
  check(A->tool == T::Listen, "Listen: Y held lends the Listen tool");
  R.press(R.x(6), R.y(1));
  const bool on = A->hearing().id == "m1";
  R.until([&] { return A->playing(); }, 10);
  R.settle(.5);
  check(on && A->playing() && A->beatNow() > 6 && A->beatNow() < 9.9, "Listen: a press on a clip plays it from that spot, the song's loop does not catch it (" + std::to_string(A->beatNow()) + ")");
  R.shot("listen");
  R.at(PointerEvent::Up, R.x(6), R.y(1));
  R.up(Key::Y);
  R.until([&] { return !A->playing() && !E.loading() && !A->hearing().settle; }, 10);
  R.settle();
  check(!A->playing() && same(A->beatNow(), 2) && same(A->cursor(), 2) && A->tool == T::Pointer && R.S->hearClip.empty(), "Listen: let go, everything is as before (" + std::to_string(A->beatNow()) + ")");
  check(R.song() == was && R.steps() == n0 && !R.S->tracks[1].solo && A->sel == std::set<std::string>{"m1"}, "Listen: nothing in the song changed, no solo, no undo step");
  // while the song plays: it goes on from where it was
  R.S->setLoop(false, 0, 4, false);
  A->hRestoreLoop();
  A->play(12);
  R.until([&] { return A->playing() && A->beatNow() > 12.2; }, 10);
  const double b = A->beatNow();
  R.down(Key::Y);
  R.press(R.x(33), R.y(0));
  R.until([&] { return A->playing() && A->beatNow() > 33.1; }, 10);
  const bool there = A->beatNow() > 33 && A->beatNow() < 36.1;
  R.until([&] { return !A->playing(); }, 10);  // two seconds of the clip, on the engine's own clock
  const bool over = !A->playing() && A->beatNow() <= 36.1;
  R.at(PointerEvent::Up, R.x(33), R.y(0));
  R.up(Key::Y);
  R.until([&] { return A->playing() && !E.loading(); }, 10);
  R.settle(.2);
  check(there && over && A->playing() && A->beatNow() >= b - .3 && A->beatNow() < b + 3, "Listen: it ends with the clip, and the song that played goes on from its place (" + std::to_string(b) + ", " + std::to_string(A->beatNow()) + ")");
  A->stop();
  R.settle();
  // a quick click: let go before the engine has the clip
  A->locate(2);
  R.down(Key::Y);
  R.press(R.x(6), R.y(1));
  R.at(PointerEvent::Up, R.x(6), R.y(1));
  R.up(Key::Y);
  R.until([&] { return !E.loading(); }, 10);
  R.settle(.5);
  check(!A->playing() && same(A->beatNow(), 2), "Listen: a quick click leaves nothing playing");
}

void testScrub(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  song::Engine& E = A->engine();
  const std::string was = R.song();
  const SkRect ru = A->ruler()->winRect();
  const float y = ru.bottom() - 10;
  const int s0 = E.scrubSounds;
  R.down(Key::Y);
  R.press(R.x(2), y);
  const bool on = A->scrubbing().on;
  const bool got = gEngine ? R.until([&] { return E.scrubSounds > s0; }, 20) : true;
  R.at(PointerEvent::Move, R.x(5), y);
  const double at = E.scrubAt;
  R.at(PointerEvent::Move, R.x(3), y);
  const double back = E.scrubAt;
  check(on && got && same(at, 2.5, .1) && same(back, 1.5, .1) && same(A->beatNow(), 3, .2), "Scrub: with Y held the ruler pulls the song's sound along, both ways (" + std::to_string(at) + " s, " + std::to_string(back) + " s)");
  if (gEngine) {
    const auto& L = A->scrubbing().L;
    double e = 0;
    if (L) for (float v : *L) e += v * v;
    check(L && L->size() > 5 * 48000 && e > 10, "Scrub: 421Thalamus rendered the sound around the hand (" + std::to_string(L ? L->size() / 48000.0 : 0) + " s, energy " + std::to_string(e) + ")");
    const double b0 = A->scrubbing().b;
    for (int i = 0; i < 20; ++i) R.at(PointerEvent::Move, R.x(3 + i * .8), y);
    check(R.until([&] { return A->scrubbing().b > b0 + 1; }, 20), "Scrub: and goes on rendering ahead of it");
  }
  const int stops = E.scrubStops;
  R.at(PointerEvent::Up, R.x(3), y);
  R.up(Key::Y);
  R.settle();
  check(!A->scrubbing().on && E.scrubStops == stops + 1 && A->tool == T::Pointer && !A->playing() && R.song() == was, "Scrub: let go, it is silent, the playhead stays there and the song is untouched");
  // on empty ground of the tracks too
  A->setTool(T::Listen);
  R.press(R.x(20), R.y(0));
  const bool ground = A->scrubbing().on && A->hearing().id.empty();
  R.at(PointerEvent::Up, R.x(20), R.y(0));
  check(ground && !A->scrubbing().on, "Scrub: on empty ground of the tracks too");
  A->setTool(T::Pointer);
}
}  // namespace

int main(int argc, char** argv) {
  gOut = "quick-out";
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) gOut = argv[++i];
    else if (a == "--engine") gEngine = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(gOut);
  fs::create_directories(gOut);
  gOut = fs::absolute(gOut).string();
#ifdef FN_ENGINE
  if (gEngine) song::useThalamus(argv[0]);
#else
  if (gEngine) check(false, "--engine needs a build with FN_ENGINE");
#endif
  ease::holdClock = [] { return gClock; };
  {
    Rig R(gOut + "/app");
    testHoldKeys(R);
    testChop(R);
    testPencil(R);
    testZoomBox(R);
    testListen(R);
    testScrub(R);
  }
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
