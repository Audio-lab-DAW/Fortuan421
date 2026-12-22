// Fortuan Native (task EASE): keys, palette and docs/commands.md.
//   fortuan_native_ease_test --out DIR [--commands FILE]      (exit 0 = every check passed; FILE is written from the registry)
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ease/ease.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using ui::View;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  Cursor cursor = Cursor::Arrow;
  int cursorSets = 0;
  void setCursor(Cursor c) override { cursor = c; ++cursorSets; }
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

const char* kSong = R"({"bpm":120,"tracks":[
 {"id":"t1","name":"Deep bass","color":"#7209b7","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[{"id":"f1","type":"comp","on":true,"p":{}}],
  "clips":[{"id":"c1","name":"Rolling line","start":0,"len":8,"notes":[{"p":40,"s":0,"l":1,"v":0.8},{"p":43,"s":1.1,"l":1,"v":0.8}]},
           {"id":"c2","name":"Fill","start":32,"len":4,"notes":[{"p":45,"s":0,"l":1,"v":0.8}]}]},
 {"id":"t2","name":"Vocals","color":"#f72585","kind":"audio","vol":0.8,"fx":[],"clips":[]}],
 "sections":[{"name":"Intro","start":0,"len":16},{"name":"Big drop","start":64,"len":32}]})";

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
  void open() {
    fm::Value v;
    std::string err;
    fm::json::read(kSong, v, err);
    auto s = std::make_unique<song::Song>();
    s->openValue(v, "Test");
    app->showArrangement(true);
    app->arrangement()->openSong(std::move(s));
    settle();
  }
  void frame() { now += 1 / 60.0; if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now); }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void key(Key k, uint32_t m = 0) { app->key({true, false, k, m}); frame(); }
  void type(const std::string& s) { app->text({s, false}); frame(); }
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
  View* inLayers(const std::string& t) { for (View* l : app->ui().layers()) if (View* f = find(l, t)) return f; return nullptr; }
  void pick(const std::string& q) { key(Key::K, kPrimary); type(q); key(Key::Enter); settle(); }
};

void testKeys(Rig& r) {
  frame::Registry& R = r.app->frame().cmds;
  auto bad = R.conflicts();
  for (auto& c : bad) std::printf("     %s\n", c.c_str());
  check(bad.empty(), "Keys: no key does two jobs in one area");
  // one job, one key: two commands with the same title and different keys would be a second key for one job
  std::map<std::string, int> titles;
  int keys = 0, blank = 0;
  for (auto& c : R.all()) if (c.key != Key::Unknown) { ++keys; ++titles[c.title]; if (R.keyText(c.id).empty()) ++blank; }
  check(std::none_of(titles.begin(), titles.end(), [](auto& t) { return t.second > 1; }), "Keys: no command is in the table twice");
  check(keys >= 45 && !blank, "Keys: every key of the app is in the registry and can be shown (" + std::to_string(keys) + ")");

  ui::ArrangeScreen* A = r.app->arrangement();
  A->focus();
  r.key(Key::C);
  check(A->tool == ui::ArrangeScreen::Tool::Scissors, "Keys: C picks the scissors");
  r.key(Key::C);
  check(A->tool == ui::ArrangeScreen::Tool::Pointer, "Keys: C again puts the pointer back");
  A->select({"c2"}, false);
  r.key(Key::D, kPrimary);
  check(A->song()->tracks[0].clips.size() == 3, "Keys: Cmd/Ctrl+D duplicates the clip through the registry");
  r.key(Key::Z, kPrimary);
  check(A->song()->tracks[0].clips.size() == 2, "Keys: Cmd/Ctrl+Z takes it back once");
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Clips, "Keys: Tab shows the Clips view");
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement, "Keys: Tab again shows the arrangement");
  // the second keys everybody knows, and every key the menus show
  A->locate(2);
  A->select({"c1"}, false);
  r.key(Key::S, kShift);
  check(A->song()->tracks[0].clips.size() == 3, "Keys: Shift+S splits like Cmd/Ctrl+E");
  r.key(Key::Z, kPrimary);
  bool menuKeys = true;
  for (const Menu& m : r.app->menus())
    for (const MenuItem& it : m.items) {
      if (it.key == Key::Unknown) continue;
      const uint32_t mods = kPrimary | (it.shiftShortcut ? kShift : 0);
      if (std::none_of(R.all().begin(), R.all().end(), [&](const frame::CommandDef& c) { return c.key == it.key && c.mods == mods; })) {
        menuKeys = false;
        std::printf("     no command has the key of the menu item %s\n", it.title.c_str());
      }
    }
  check(menuKeys, "Keys: every key a menu shows belongs to a command");
  // nothing focused: the arrangement still takes its keys
  r.app->ui().focus(nullptr);
  r.key(Key::C);
  check(A->tool == ui::ArrangeScreen::Tool::Scissors, "Keys: with nothing focused the arrangement takes the key");
  r.key(Key::C);
  // the same key does its other job in the note editor only
  A->select({"c1"}, false);
  r.key(Key::P);
  check(A->pianoRoll()->isOpen(), "Keys: P opens the note editor on the selected clip");
  A->pianoRoll()->focus();
  r.key(Key::Num2);
  check(A->pianoRoll()->tool == ui::PianoRoll::Tool::Draw, "Keys: 2 picks the Draw tool in the note editor");
  r.key(Key::Num1);
  const size_t clips = A->song()->tracks[0].clips.size();
  A->pianoRoll()->selectAll();
  r.app->command(Command::Duplicate);
  r.frame();
  check(A->song()->tracks[0].clips.size() == clips, "Keys: the menu's Duplicate works on the notes while the note editor has the keyboard");
  A->focus();
  r.key(Key::P);
  check(!A->pianoRoll()->isOpen(), "Keys: P closes it");
  r.key(Key::Num2);
  check(!A->pianoRoll()->isOpen(), "Keys: a note key does nothing in the arrangement");
  const bool mix = A->mixer()->hidden();
  r.key(Key::X);
  check(A->mixer()->hidden() != mix, "Keys: X shows the Mixer");
  r.key(Key::X);
  // an own key replaces the old one, in the area too
  R.setKey("tool.scissors", Key::T, 0, "arrange");
  r.key(Key::C);
  const bool still = A->tool == ui::ArrangeScreen::Tool::Pointer;
  r.key(Key::T);
  check(still && A->tool == ui::ArrangeScreen::Tool::Scissors, "Keys: a changed key works and the old one is free");
  r.key(Key::T);
  R.setKey("tool.scissors", Key::C, 0, "arrange");
}

// pointer shapes, the hint line, keys in tooltips, areas
void testPointer(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::Window& W = r.app->ui();
  auto at = [&](SkPoint p, uint32_t mods = 0) { r.app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 0, mods}); r.frame(); };
  auto in = [&](View* v, SkPoint q) { const SkRect w = v->winRect(); return SkPoint{w.left() + q.x(), w.top() + q.y()}; };
  auto hint = [&](const char* t) { return A->hintLine()->hint().find(t) != std::string::npos; };
  ui::ArrTimeline* T = A->timeline();
  const SkRect c = T->clipRect(0, 0);
  at(in(T, {c.centerX(), c.bottom() - 12}));
  check(r.host.cursor == Cursor::Grab && hint("Alt: copy"), "Pointer: over a clip a hand and what a drag does");
  r.shot("hint-clip");
  const int sets = r.host.cursorSets;
  at(in(T, {c.centerX() + 4, c.bottom() - 12}));
  check(r.host.cursorSets == sets, "Pointer: the shape is set only when it changes");
  r.app->modifiers(kAlt);
  check(r.host.cursor == Cursor::Copy, "Pointer: Alt over a clip shows the copy shape at once");
  r.shot("hint-clip-alt");
  r.app->modifiers(0);
  at(in(T, {c.right() - 2, c.bottom() - 6}));
  check(r.host.cursor == Cursor::SizeH && hint("length"), "Pointer: a clip's lower edge changes its length");
  at(in(T, {c.right() - 2, c.top() + 20}));
  check(hint("repeat"), "Pointer: a clip's upper edge repeats it");
  ui::ArrHeaders* H = A->headers();
  at(in(H, {H->volRect(0).centerX(), H->volRect(0).centerY()}));
  check(r.host.cursor == Cursor::SizeH && hint("Volume"), "Pointer: the volume box");
  // a press three points beside the small Mute button still mutes
  const SkRect m = H->buttonRect(0, 0);
  const bool mute0 = A->song()->tracks[0].mute;
  const SkPoint beside = in(H, {m.left() - 3, m.top() - 3});
  at(beside);
  check(hint("Mute"), "Headers: the small buttons react a little outside their edge");
  auto click = [&] {
    r.app->pointer({PointerEvent::Down, beside.x(), beside.y(), 0, 1, 0});
    r.app->pointer({PointerEvent::Up, beside.x(), beside.y(), 0, 1, 0});
    r.frame();
  };
  click();
  check(A->song()->tracks[0].mute != mute0, "Headers: a press beside M mutes");
  click();
  // the tooltip shows the key the command has now
  frame::Registry& R = r.app->frame().cmds;
  View* play = A->playButton();
  at(in(play, {8, 8}));
  r.settle(0.9);
  check(W.tooltip() && r.find(W.tooltip(), "Play / stop (Space)") && hint("(Space)"), "Tooltip: Play shows its key");
  R.setKey("transport.play", Key::P, kShift, "");
  at(in(T, {600, 300}));
  at(in(play, {8, 8}));
  check(hint("(Shift+P)"), "Tooltip: a changed key shows at once");
  R.setKey("transport.play", Key::Space, 0, "");
  at(in(T, {600, 300}));
  // areas
  A->focus();
  r.frame();
  check(W.activeArea() == A, "Areas: a click in the tracks makes them the active area");
  r.app->showDevices(true);
  r.settle();
  r.key(Key::F6);
  check(W.activeArea() == r.app->devicesDock(), "Areas: F6 jumps to the devices");
  r.shot("area-devices");
  r.key(Key::F6);
  check(W.activeArea() == r.app->bottomBar(), "Areas: F6 again jumps to the transport");
  r.key(Key::F6, kShift);
  check(W.activeArea() == r.app->devicesDock(), "Areas: Shift+F6 goes back");
  r.settle();
  const uint64_t drawn = W.stats().framesDrawn;
  r.settle(1);
  check(W.stats().framesDrawn == drawn, "Pointer and areas: nothing is drawn while nothing moves");
  A->focus();
  r.settle();
}

void testPalette(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  frame::Registry& R = r.app->frame().cmds;
  r.key(Key::K, kPrimary);
  View* p = r.inLayers("palette");
  check(p != nullptr, "Palette: opens");
  std::string first = r.app->ui().focused() ? r.app->ui().focused()->describe() : "";
  r.shot("palette-all");
  for (int i = 0; i < 40; ++i) r.key(Key::Down);
  View* count = nullptr;
  std::function<void(View*)> walk = [&](View* v) { if (v->describe().rfind("30 to 41 of ", 0) == 0) count = v; for (auto& k : v->children()) walk(k.get()); };
  walk(p);
  check(count != nullptr, "Palette: 40 steps down scrolls the list (" + (count ? count->describe() : std::string("no count")) + ")");
  SkRect b = p->winRect();
  r.app->scroll({b.centerX(), b.centerY(), 0, 20, false});
  r.frame();
  r.shot("palette-scrolled");
  r.key(Key::Escape);
  // the keys are in the rows
  r.key(Key::K, kPrimary);
  r.type("duplicate clip");
  check(r.inLayers(R.keyText("clip.duplicate")) != nullptr, "Palette: a row shows the command's key (" + R.keyText("clip.duplicate") + ")");
  r.key(Key::Escape);

  A->selectTrack(1);
  r.pick("deep bass");
  check(A->selTrack == 0, "Palette: finds a track and selects it");
  r.pick("big drop");
  check(std::abs(A->beatNow() - 64) < 0.01 || std::abs(A->cursor() - 64) < 0.01, "Palette: finds a section and goes there");
  A->select({}, false);
  r.pick("rolling line");
  check(A->sel.count("c1") == 1, "Palette: finds a clip and selects it");
  r.pick("snap: next step");
  r.key(Key::K, kPrimary);
  r.type("deep");
  r.shot("palette-find");
  r.key(Key::Escape);
  A->selectTrack(1);
  const size_t fx = A->song()->tracks[1].fx.size();
  r.key(Key::K, kPrimary);
  r.type("black hole");
  r.shot("palette-device");
  r.key(Key::Escape);
  for (auto& f : R.findThings("limiter")) if (f.kind.rfind("Effect", 0) == 0) { f.run(); break; }
  r.settle();
  check(A->song()->tracks[1].fx.size() == fx + 1, "Palette: finds a device and adds it to the selected track");
  bool setting = false;
  for (auto& f : R.findThings("interface size")) if (f.kind.rfind("Setting", 0) == 0) { f.run(); setting = true; break; }
  r.settle();
  check(setting && r.inLayers("Interface size"), "Palette: finds a setting and opens Settings on it");
  for (View* l : r.app->ui().layers()) r.app->ui().closeLayer(l);
  r.settle();
  check(R.findThings("x").empty(), "Palette: one letter searches commands only");
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "ease-out", md;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--commands" && i + 1 < argc) md = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out);
  out = fs::absolute(out).string();
  {
    Rig r(out + "/state", out);
    r.open();
    const std::string text = ease::commandsMarkdown(r.app->frame().cmds);
    std::ofstream(out + "/commands.md") << text;
    if (!md.empty()) std::ofstream(md) << text;
    check(text.find("`transport.play`") != std::string::npos, "commands.md is made from the registry");
    testKeys(r);
    testPointer(r);
    testPalette(r);
  }
  {
    Rig r(out + "/state", out);
    r.open();
    check(!r.app->frame().cmds.recent().empty(), "Palette: the last used commands are there after a restart");
  }
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
