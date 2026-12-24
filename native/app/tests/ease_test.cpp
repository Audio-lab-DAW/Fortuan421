// Fortuan Native (task EASE): keys, palette and docs/commands.md.
//   fortuan_native_ease_test --out DIR [--commands FILE]      (exit 0 = every check passed; FILE is written from the registry)
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>

#include <chrono>

#include "arrange/fortuan_logo.h"
#include "arrange/settings_mark.h"
#include "ai/ai.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ease/ease.h"
#include "frame/axolotl.h"
#include "frame/splash.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkBitmap.h"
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
  Cursor cursor = Cursor::Arrow;
  int cursorSets = 0;
  void setCursor(Cursor c) override { cursor = c; ++cursorSets; }
  int reduce = -1, dimFlash = -1;
  double later = -1;
  int reduceMotion() override { return reduce; }
  int dimFlashing() override { return dimFlash; }
  void callLater(double s) override { later = s; }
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
  void openText(const std::string& file) {
    std::ifstream f(file);
    open(std::string(std::istreambuf_iterator<char>(f), {}));
  }
  void open(const std::string& json = kSong) {
    fm::Value v;
    std::string err;
    fm::json::read(json, v, err);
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
  frame::Registry& C = R;
  const bool click = C.find("transport.metronome")->checked && C.find("transport.metronome")->checked();
  r.key(Key::C);
  check(A->tool == ui::ArrangeScreen::Tool::Pointer && C.find("transport.metronome")->checked() != click, "Keys: C is the metronome, as in the old app");
  r.key(Key::C);
  A->select({"c2"}, false);
  r.key(Key::D, kPrimary);
  check(A->song()->tracks[0].clips.size() == 3, "Keys: Cmd/Ctrl+D duplicates the clip through the registry");
  r.key(Key::Z, kPrimary);
  check(A->song()->tracks[0].clips.size() == 2, "Keys: Cmd/Ctrl+Z takes it back once");
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Clips, "Keys: Tab shows the Clips view");
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement, "Keys: Tab again shows the arrangement");
  r.key(Key::K, kPrimary);
  r.key(Key::Escape);
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Clips, "Keys: the first Tab after Cmd+K and Esc shows the Clips view");
  r.key(Key::Tab);
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement, "Keys: and the next one goes back");
  // the second keys everybody knows, and every key the menus show
  A->locate(2);
  A->select({"c1"}, false);
  r.key(Key::S, kShift);
  check(A->song()->tracks[0].clips.size() == 3, "Keys: Shift+S splits the clip");
  r.key(Key::Z, kPrimary);
  bool menuKeys = true;
  for (const std::vector<Menu>& bar : {AppCore::menus(), r.app->menusNow()})
    for (const MenuItem& it : AppCore::menuItems(bar)) {
      if (it.key == Key::Unknown) continue;
      const uint32_t mods = kPrimary | (it.shiftShortcut ? kShift : 0) | (it.altShortcut ? kAlt : 0);
      if (std::none_of(R.all().begin(), R.all().end(), [&](const frame::CommandDef& c) { return c.key == it.key && c.mods == mods; })) {
        menuKeys = false;
        std::printf("     no command has the key of the menu item %s\n", it.title.c_str());
      }
    }
  check(menuKeys, "Keys: every key a menu shows belongs to a command");
  // nothing focused: the arrangement still takes its keys
  r.app->ui().focus(nullptr);
  // the same key does its other job in the note editor only
  A->select({"c1"}, false);
  r.key(Key::P);
  check(A->pianoRoll()->isOpen(), "Keys: P opens the note editor on the selected clip, with nothing focused too");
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
  R.setKey("tool.scissors", Key::K, 0, "arrange");
  r.key(Key::K);
  const bool first = A->tool == ui::ArrangeScreen::Tool::Scissors;
  r.key(Key::K);
  R.setKey("tool.scissors", Key::J, 0, "arrange");
  r.key(Key::K);
  const bool still = first && A->tool == ui::ArrangeScreen::Tool::Pointer;
  r.key(Key::J);
  check(still && A->tool == ui::ArrangeScreen::Tool::Scissors, "Keys: a changed key works and the old one is free");
  r.key(Key::J);
  R.setKey("tool.scissors", Key::Unknown, 0);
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
  // the old palette's ways to the Assistant and the key sheet
  r.key(Key::K, kPrimary);
  r.type("make it loud");
  r.key(Key::K, kPrimary);
  r.settle();
  check(!r.inLayers("palette") && r.app->ai()->assistantView, "Palette: Cmd/Ctrl+K again opens the Assistant");
  for (View* l : r.app->ui().layers()) r.app->ui().closeLayer(l);
  r.settle();
  r.key(Key::K, kPrimary);
  r.key(Key::Slash, kShift);
  r.settle();
  check(!r.inLayers("palette") && r.inLayers("Keyboard shortcuts"), "Palette: ? opens the key sheet");
  for (View* l : r.app->ui().layers()) r.app->ui().closeLayer(l);
  r.settle();
  check(R.findThings("x").empty(), "Palette: one letter searches commands only");
}

// every key of the old web app (commit 8264f85b, its list SCA) runs what it ran there
void testOldKeys(Rig& r) {
  frame::Registry& R = r.app->frame().cmds;
  struct K { const char* id; const char* keys; };
  const K old[] = {
      {"transport.play", "Space"}, {"transport.stop", "Shift+Space"}, {"transport.home", "Home"}, {"transport.record", "Shift+R"},
      {"transport.loop", "Shift+L"}, {"transport.metronome", "C"}, {"project.save", "Ctrl+S"}, {"file.saveAs", "Ctrl+Shift+S"},
      {"file.open", "Ctrl+O"}, {"project.new", "Ctrl+Alt+N"}, {"file.export", "Ctrl+E"}, {"edit.undo", "Ctrl+Z"},
      {"edit.redo", "Ctrl+Shift+Z"}, {"edit.redoAlt", "Ctrl+Y"}, {"ref.flip", "Shift+X"}, {"clip.duplicate", "Ctrl+D"},
      {"clip.split", "Shift+S"}, {"edit.copy", "Ctrl+C"}, {"edit.cut", "Ctrl+X"}, {"edit.paste", "Ctrl+V"},
      {"view.mixer", "Shift+M"}, {"view.devices", "Shift+D"}, {"view.lightMode", "Ctrl+Shift+L"}, {"app.settings", "Ctrl+,"},
      {"help.shortcuts", "Ctrl+/"}, {"help.keySheet", "Shift+/"}, {"ctl.learn", "Ctrl+L"}, {"app.palette", "Ctrl+K"},
      {"project.timeMachine", "Ctrl+Shift+H"}, {"track.newAudio", "Ctrl+Shift+A"}, {"track.newInstrument", "Ctrl+Shift+I"},
      {"view.overview", "Shift+O"}, {"project.exportMidi", "Ctrl+Shift+E"}, {"track.group", "Ctrl+G"}, {"track.ungroup", "Ctrl+Shift+G"},
      {"help.tutorial", "F1"}, {"loop.sel", "Ctrl+U"}, {"tools.menu", "T"}, {"wz.tool", "W"}, {"transport.capture", "Ctrl+Shift+C"},
      {"note.tool2", "P"}, {"note.tool3", "B"}, {"note.tool5", "D"}, {"note.tool7", "T"}, {"note.tool6", "C"}, {"note.tool1", "E"},
      {"note.tool8", "H"}, {"note.quantize", "Q"}, {"note.quantizeWindow", "Shift+Q"}, {"note.duplicate", "Ctrl+B"}};
  auto norm = [](std::string s) {  // "Shift+Ctrl+E" and "Ctrl+Shift+E" are the same key
    std::vector<std::string> p;
    for (size_t i; (i = s.find('+')) != std::string::npos && i + 1 < s.size(); s = s.substr(i + 1)) p.push_back(s.substr(0, i));
    std::sort(p.begin(), p.end());
    for (auto& m : p) s += "+" + m;
    return s;
  };
  int bad = 0;
  for (const K& k : old)
    if (norm(R.keyText(k.id)) != norm(k.keys)) { ++bad; std::printf("     %s: %s, the old app had %s\n", k.id, R.keyText(k.id).c_str(), k.keys); }
  check(!bad, "Old keys: all " + std::to_string(std::size(old)) + " run what they ran in the old app");

  ui::ArrangeScreen* A = r.app->arrangement();
  auto startOf = [&](const char* id) { int t, c; return A->song()->findClip(id, t, c) ? A->song()->tracks[t].clips[c].start : -1; };
  A->focus();
  A->select({"c2"}, false);
  r.key(Key::Right, kAlt);
  check(std::fabs(startOf("c2") - 32 - 1 / 16.0) < 1e-9, "Old keys: Alt+Right moves the clip by 1/64 note");
  r.key(Key::Z, kPrimary);
  double st = 1 / 16.0;
  while (st * A->view().ppb < 12) st *= 2;
  r.key(Key::Right);
  check(std::fabs(startOf("c2") - 32 - st) < 1e-9, "Old keys: Right moves it by the step that follows the zoom");
  r.key(Key::Z, kPrimary);
  r.key(Key::Right, kShift);
  check(std::fabs(startOf("c2") - 32 - 4 * st) < 1e-9, "Old keys: Shift+Right moves it 4 steps");
  r.key(Key::Z, kPrimary);
  // Delete with no clip selected: the track
  A->select({}, false);
  A->selectTrack(0);
  r.key(Key::Backspace);
  r.settle();
  check(A->song()->tracks.size() == 2 && r.inLayers("Archive"), "Old keys: Delete on a track that holds something asks first");
  r.key(Key::Escape);
  r.settle();
  A->selectTrack(1);
  r.key(Key::Backspace);
  check(A->song()->tracks.size() == 1, "Old keys: Delete on an empty track removes it");
  r.key(Key::Z, kPrimary);
  check(A->song()->tracks.size() == 2, "Old keys: and undo brings it back");
  // the note editor
  A->selectTrack(0);
  A->openPianoRoll("c1");
  r.settle();
  ui::PianoRoll* P = A->pianoRoll();
  P->focus();
  const std::pair<Key, ui::PianoRoll::Tool> tools[] = {{Key::P, ui::PianoRoll::Tool::Draw}, {Key::B, ui::PianoRoll::Tool::Paint},
      {Key::D, ui::PianoRoll::Tool::Erase}, {Key::T, ui::PianoRoll::Tool::Mute}, {Key::C, ui::PianoRoll::Tool::Slice},
      {Key::H, ui::PianoRoll::Tool::Hand}, {Key::E, ui::PianoRoll::Tool::Select}};
  bool all = true;
  for (auto& [k, t] : tools) { r.key(k); all &= P->tool == t; }
  check(all, "Old keys: the note editor's tool letters");
  P->selectAll();
  const double l0 = P->notes[0].l, s1 = P->notes[1].s;
  r.key(Key::Right, kShift);
  check(P->notes[0].l > l0, "Old keys: Shift+Right makes the notes longer");
  r.key(Key::Left, kShift);
  P->selectAll(false);
  P->sel[1] = 1;
  r.key(Key::Left, kPrimary);
  check(P->notes[1].s < s1 && std::fabs(P->notes[1].s / P->snap - std::round(P->notes[1].s / P->snap)) < 1e-6, "Old keys: Cmd/Ctrl+Left puts the note on the grid line before it");
  const size_t n = P->notes.size();
  r.key(Key::B, kPrimary);
  check(P->notes.size() == n + 1, "Old keys: Cmd/Ctrl+B repeats the notes");
  P->close();
  r.settle();
}

// the pointer's shape (the old app's)
void testPointer(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  auto at = [&](SkPoint p, uint32_t mods = 0) { r.app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 0, mods}); r.frame(); return r.host.cursor; };
  auto in = [&](View* v, SkPoint q) { const SkRect w = v->winRect(); return SkPoint{w.left() + q.x(), w.top() + q.y()}; };
  ui::ArrTimeline* T = A->timeline();
  const SkRect c = T->clipRect(0, 0);
  check(at(in(T, {c.centerX(), c.bottom() - 12})) == Cursor::Move, "Pointer: the move shape over a clip");
  const int sets = r.host.cursorSets;
  at(in(T, {c.centerX() + 4, c.bottom() - 12}));
  check(r.host.cursorSets == sets, "Pointer: the shape is set only when it changes");
  r.app->modifiers(kAlt);
  check(r.host.cursor == Cursor::Text, "Pointer: Alt over a clip shows where it would cut at once");
  r.app->modifiers(0);
  check(at(in(T, {c.right() - 2, c.bottom() - 6})) == Cursor::SizeH, "Pointer: a clip's edge");
  ui::ArrHeaders* H = A->headers();
  check(at(in(H, {H->volRect(0).centerX(), H->volRect(0).centerY()})) == Cursor::SizeH, "Pointer: the volume box");
  check(at(in(H, {H->buttonRect(0, 0).centerX(), H->buttonRect(0, 0).centerY()})) == Cursor::Point, "Pointer: a hand on Mute");
  check(at(in(A->playButton(), {8, 8})) == Cursor::Point, "Pointer: a hand on a button");
  A->tool = ui::ArrangeScreen::Tool::Scissors;
  check(at(in(T, {c.centerX(), c.bottom() - 12})) == Cursor::Scissors, "Pointer: scissors");
  A->tool = ui::ArrangeScreen::Tool::Pointer;
  check(at(in(T, {600, 330})) == Cursor::Grab, "Pointer: a hand over empty room (drag to move around)");
  auto pic = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(160, 60));
  pic->getCanvas()->clear(0xff555555);
  bool ok = true;
  float x = 6;
  for (Cursor k : {Cursor::Pen, Cursor::Curve, Cursor::Scissors}) {
    std::vector<uint32_t> px;
    int side = 0;
    float hx = 0, hy = 0;
    ok = ok && cursorPicture(k, 2, px, side, hx, hy) && side == 48 && std::count_if(px.begin(), px.end(), [](uint32_t v) { return v >> 24; }) > 100;
    pic->getCanvas()->drawImage(SkImages::RasterFromPixmapCopy(SkPixmap(SkImageInfo::Make(side, side, kRGBA_8888_SkColorType, kPremul_SkAlphaType), px.data(), side * 4)), x, 6);
    x += 50;
  }
  check(ok, "Pointer: the pencil, the fade curve and the scissors are drawn");
  SkPixmap pm;
  pic->peekPixels(&pm);
  SkFILEWStream f((r.out + "/pointer-shapes.png").c_str());
  SkPngEncoder::Encode(&f, pm, {});
}

// the hint line, keys in tooltips, a little room around small buttons, areas
void testHints(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::Window& W = r.app->ui();
  auto at = [&](SkPoint p, uint32_t mods = 0) { r.app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 0, mods}); r.frame(); };
  auto in = [&](View* v, SkPoint q) { const SkRect w = v->winRect(); return SkPoint{w.left() + q.x(), w.top() + q.y()}; };
  auto hint = [&](const char* t) { return A->hintLine()->hint().find(t) != std::string::npos; };
  ui::ArrTimeline* T = A->timeline();
  const SkRect c = T->clipRect(0, 0);
  at(in(T, {c.centerX(), c.bottom() - 12}));
  check(hint("Shift: copy") && hint("Double-click"), "Hints: over a clip, what a drag and the keys do");
  r.shot("hint-clip");
  r.app->modifiers(kShift);
  r.frame();
  r.shot("hint-clip-shift");
  r.app->modifiers(0);
  at(in(T, {c.right() - 2, c.bottom() - 6}));
  check(hint("length"), "Hints: a clip's lower edge changes its length");
  at(in(T, {c.right() - 2, c.top() + 20}));
  check(hint("repeat"), "Hints: a clip's upper edge repeats it");
  // the song's setting row switches it off
  r.app->frame().prefs.set("general.hints", frame::Json(false));
  at(in(T, {c.centerX(), c.bottom() - 12}));
  check(A->hintLine()->hint().empty(), "Hints: Settings switches them off");
  r.app->frame().prefs.set("general.hints", frame::Json(true));
  ui::ArrHeaders* H = A->headers();
  at(in(H, {H->volRect(0).centerX(), H->volRect(0).centerY()}));
  check(hint("Volume"), "Hints: the volume box");
  // a press three points beside the small Mute button still mutes
  const SkRect m = H->buttonRect(0, 0);
  const bool mute0 = A->song()->tracks[0].mute;
  const SkPoint beside = in(H, {m.centerX(), m.top() - 3});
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
  // the launcher over the arrangement: the hint goes with the view, without a move of the mouse
  at(in(T, {c.centerX(), c.bottom() - 12}));
  r.app->frame().cmds.run("view.clips");
  r.settle();
  check(A->hintLine()->hint().empty(), "Hints: gone with the view they spoke of");
  r.app->frame().cmds.run("view.clips");
  r.settle();
  // the tooltip shows the key the command has now
  frame::Registry& R = r.app->frame().cmds;
  View* play = A->playButton();
  at(in(play, {8, 8}));
  r.settle(0.9);
  check(W.tooltip() && W.tipText(play).find("(Space)") != std::string::npos && hint("(Space)"), "Tooltip: Play shows its key");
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
  auto picture = [&] {
    r.settle();
    r.app->draw(r.surf->getCanvas(), W.size().width(), W.size().height(), 1, r.now, true);
    SkBitmap b;
    b.allocN32Pixels(r.surf->width(), r.surf->height());
    r.surf->readPixels(b, 0, 0);
    return b;
  };
  const SkBitmap was = picture();
  for (int i = 0; i < 3; ++i) r.key(Key::Tab);
  r.key(Key::F6);
  const SkBitmap is = picture();
  check(!std::memcmp(was.getPixels(), is.getPixels(), was.computeByteSize()), "Areas: F6 and Tab draw nothing around where the keys work");
  check(W.activeArea() == r.app->bottomBar(), "Areas: F6 again jumps to the transport");
  r.key(Key::F6, kShift);
  check(W.activeArea() == r.app->devicesDock(), "Areas: Shift+F6 goes back");
  A->mixer()->open(true);
  r.settle();
  r.key(Key::F6, kShift);
  check(W.activeArea() == A->mixer(), "Areas: and on to the Mixer");
  r.shot("area-mixer");
  A->mixer()->open(false);
  r.settle();
  const uint64_t drawn = W.stats().framesDrawn;
  r.settle(1);
  check(W.stats().framesDrawn == drawn, "Hints and areas: nothing is drawn while nothing moves");
  A->focus();
  r.settle();
}

// the Settings button is the logo: it costs nothing at rest and moves only under the pointer and when pressed
// The logo with the dots (the one inside the software): the pair of dots is on the middle line, the cartouche a little left.
void testLogoDots() {
  SkBitmap bm;
  bm.allocPixels(SkImageInfo::MakeN32Premul(400, 300));
  bm.eraseColor(0xff17191c);
  SkCanvas c(bm);
  ui::LogoLook k;
  k.dots = true;
  ui::drawFortuanLogo(&c, SkRect::MakeWH(400, 300), k);
  auto bright = [&](int x, int y) { const SkColor p = bm.getColor(x, y); return SkColorGetR(p) > 150 && SkColorGetG(p) > 120; };
  int l = 400, r = -1, t = 300, b = -1;
  for (int y = 0; y < 300; ++y)
    for (int x = 0; x < 400; ++x)
      if (bright(x, y)) { l = std::min(l, x); r = std::max(r, x); t = std::min(t, y); b = std::max(b, y); }
  check(r > l && l >= 0 && r <= 399 && t >= 0 && b <= 299 && (r - l > 380 || b - t > 280), "Logo with dots: it fills its box and stays inside");
  // the row of the dots: runs of bright pixels = 4 + 2 + 1 dots; the 5th and 6th are the pair
  const int row = b - (b - t) * 58 / 585;
  std::vector<std::pair<int, int>> runs;
  for (int x = 0; x < 400; ++x)
    if (bright(x, row)) { if (runs.empty() || runs.back().second != x - 1) runs.push_back({x, x}); else runs.back().second = x; }
  check(runs.size() == 7, "Logo with dots: four dots, two dots, one dot");
  if (runs.size() == 7) {
    check(std::abs((runs[4].first + runs[5].second) / 2.0 - 199.5) <= 1.5, "Logo with dots: the pair of dots is on the middle line");
    const SkColor one = bm.getColor((runs[6].first + runs[6].second) / 2, row);
    check(SkColorGetR(one) > 200 && SkColorGetB(one) < 140, "Logo with dots: the single dot is gold");
  }
  k.dots = false;
  bm.eraseColor(0xff17191c);
  ui::drawFortuanLogo(&c, SkRect::MakeWH(400, 300), k);
  int dark = 0;
  for (int x = 60; x < 300; ++x) dark += !bright(x, 150);
  check(bright(30, 150) && dark > 20, "Logo: the wave is cut out of the pill");
}

void testSettingsMark(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::Window& W = r.app->ui();
  ui::SettingsMark& M = *A->settingsMark();
  auto& P = r.app->frame().prefs;
  const SkRect at = M.winRect();
  auto picture = [&] {
    SkBitmap b;
    b.allocN32Pixels((int)at.width(), (int)at.height());
    r.surf->readPixels(b, (int)at.left(), (int)at.top());
    std::vector<SkColor> v;
    for (int y = 0; y < b.height(); ++y) for (int x = 0; x < b.width(); ++x) v.push_back(b.getColor(x, y));
    return v;
  };
  auto away = [&] { r.app->pointer({PointerEvent::Move, 700, 300, 0, 0, 0}); };
  auto onIt = [&] { r.app->pointer({PointerEvent::Move, at.centerX(), at.centerY(), 0, 0, 0}); };
  away();
  r.settle(2);
  const auto rest = picture();
  r.shot("settings-button-rest");
  r.host.later = -1;
  const uint64_t drawn = W.stats().framesDrawn;
  r.settle(1);
  check(W.stats().framesDrawn == drawn && !r.app->needsFrame(r.now) && r.host.later < 0, "Settings button: at rest no frame and no timer");
  int lit = 0;
  for (SkColor c : rest) lit += SkColorGetR(c) > 150 && SkColorGetB(c) > 150;
  check(lit > 40, "Settings button: the cartouche is drawn");
  // the pointer: the pill goes a little sideways and the gold line comes out
  auto gold = [&](const std::vector<SkColor>& v) { int n = 0; for (SkColor c : v) n += SkColorGetR(c) > 200 && SkColorGetG(c) > 150 && SkColorGetB(c) < 130; return n; };
  check(gold(rest) == 0, "Settings button: at rest only the pill, no line");
  onIt();
  check(M.lift() == 1 && M.moving(), "Settings button: the pointer brings the line out");
  r.settle(0.06);
  const uint64_t painted = W.stats().framesDrawn;
  const auto early = picture();
  r.settle(0.1);
  check(picture() != early && W.stats().framesDrawn == painted, "Settings button: while it moves nothing under it is painted again");
  r.settle(1.5);
  check(!M.moving() && !r.app->needsFrame(r.now), "Settings button: still again once the line is out, also under the pointer");
  const auto out = picture();
  check(gold(out) > 8, "Settings button: the gold line is there under the pointer");
  auto leftEdge = [&](const std::vector<SkColor>& v) {
    const int w = (int)at.width(), y = (int)at.height() / 2;
    for (int x = 0; x < w; ++x) if (SkColorGetR(v[(size_t)(y * w + x)]) > 150 && SkColorGetB(v[(size_t)(y * w + x)]) > 150) return x;
    return -1;
  };
  check(leftEdge(rest) >= 0 && leftEdge(rest) <= 2 && leftEdge(out) > leftEdge(rest), "Settings button: the pill stands at the far left and went a little sideways");
  r.shot("settings-button-pointer");
  // a press makes it smaller, the release opens Settings
  r.app->pointer({PointerEvent::Down, at.centerX(), at.centerY(), 0, 1, 0});
  check(M.squeeze() == 1, "Settings button: a press squeezes it");
  r.shot("settings-button-pressed");
  r.app->pointer({PointerEvent::Up, at.centerX(), at.centerY(), 0, 1, 0});
  auto isOpen = [&] { for (ui::View* l : W.layers()) if (l->winId == "settings") return true; return false; };
  check(M.squeeze() == 0 && isOpen(), "Settings button: the release opens Settings");
  // while Settings is open it stays out, also with the pointer away; it goes back when Settings closes
  away();
  r.settle(1.5);
  {
    int warm = 0;  // Settings dims what is behind it: the line is a darker gold there
    for (SkColor c : picture()) warm += SkColorGetR(c) > 80 && SkColorGetB(c) * 2 < SkColorGetR(c) && SkColorGetG(c) > SkColorGetB(c);
    check(M.lift() == 1 && warm > 8 && !M.moving(), "Settings button: the line stays out while Settings is open");
  }
  r.shot("settings-button-open");
  for (ui::View* l : W.layers()) if (l->winId == "settings") W.closeLayer(l);
  r.settle(0.05);
  check(M.lift() == 0, "Settings button: it goes back when Settings closes");
  r.settle(1.5);
  check(gold(picture()) == 0 && !M.moving() && !r.app->needsFrame(r.now), "Settings button: at rest again after Settings closed");
  r.app->frame().cmds.run("view.settings");  // another way in: the command
  r.settle(1);
  check(isOpen() && M.lift() == 1, "Settings button: also out when Settings opens another way");
  for (ui::View* l : W.layers()) if (l->winId == "settings") W.closeLayer(l);
  r.settle(1.5);
  check(M.lift() == 0, "Settings button: and back again");
  // where it does not move: the states change at once, the wave is not drawn again
  auto still = [&](const char* what) {
    away();
    r.settle(0.5);
    onIt();
    const bool ran = M.moving();
    r.settle(0.1);
    check(M.lift() == 1 && !ran, std::string("Settings button: no moving ") + what);
  };
  auto again = [&](const char* what) {
    away();
    r.settle(0.5);
    onIt();
    check(M.moving(), std::string("Settings button: moves again ") + what);
    r.settle(1.5);
  };
  P.set("performance.lightest", frame::Json(true));
  still("in the lightest look");
  P.set("performance.lightest", frame::Json(false));
  again("after the lightest look");
  P.set("look.reduceMotion", frame::Json(true));
  still("with Fewer animations");
  P.set("look.reduceMotion", frame::Json(false));
  again("with animations");
  r.app->appShown(false);
  still("behind another app");
  r.app->appShown(true);
  again("in front");
  away();
  r.settle();
}

// the computer's Reduce motion, Night, OLED care, Focus
// The wireframe axolotl from eight sides, in both looks: a picture to look at, and what one picture of it costs.
void testAxolotlPictures(const std::string& out) {
  const int n = 8, S = 420;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(n / 2 * S, 4 * S * 3 / 4, SkColorSpace::MakeSRGB()));
  SkCanvas* c = surf->getCanvas();
  c->clear(SkColorSetRGB(9, 11, 38));
  bool ok = true;
  for (int look = 0; look < 2; ++look)
    for (int i = 0; i < n; ++i) {
      frame::AxoLook k = look ? frame::axoWhiteGold() : frame::axoGold();
      const SkRect cell = SkRect::MakeXYWH((i % 4) * S, (look * 2 + i / 4) * S * 3 / 4, S, S * 3 / 4);
      if (look) { SkPaint p; p.setColor(SkColorSetRGB(0x1c, 0x21, 0x60)); c->drawRect(cell, p); }
      c->save();
      c->clipRect(cell);
      ok = frame::drawAxolotl(c, {cell.centerX(), cell.top() + S * 0.24f}, S * 0.3f, i * 360.f / n, k, 10, 8) && ok;
      c->restore();
    }
  check(ok, "Axolotl: the model is compiled in and drawn");
  SkPixmap pm;
  surf->peekPixels(&pm);
  SkFILEWStream f((out + "/axolotl-angles.png").c_str());
  SkPngEncoder::Encode(&f, pm, {});
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 60; ++i) frame::drawAxolotl(c, {100, 80}, 75, i * 6.f, frame::axoGold());
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 60;
  std::printf("     one picture of the axolotl at the Settings card's size: %.2f ms (CPU raster)\n", ms);
  check(ms < 8, "Axolotl: one picture is cheap");
  // the room it needs over a whole turn, gills and fins included, in units from its centre: the Settings card and the
  // splash place it by these numbers (frame::kAxoUp and friends), so nothing is cut off
  for (float dist : {8.f, 5.f}) {
    auto room = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(700, 700, SkColorSpace::MakeSRGB()));
    room->getCanvas()->clear(SK_ColorTRANSPARENT);
    for (int i = 0; i < 120; ++i) frame::drawAxolotl(room->getCanvas(), {350, 300}, 150, i * 3.f, frame::axoGold(), 10, dist);
    SkPixmap rp;
    room->peekPixels(&rp);
    int l = 700, t = 700, rr = -1, bb = -1;
    for (int y = 0; y < 700; ++y)
      for (int x = 0; x < 700; ++x)
        if (SkColorGetA(rp.getColor(x, y)) > 8) { l = std::min(l, x); rr = std::max(rr, x); t = std::min(t, y); bb = std::max(bb, y); }
    const float side = std::max(350 - l, rr - 350) / 150.f, up = (300 - t) / 150.f, down = (bb - 300) / 150.f;
    std::printf("     the axolotl's room over a turn at distance %.0f: %.2f sideways, %.2f up, %.2f down\n", dist, side, up, down);
    if (dist == 8) check(side <= frame::kAxoSide && up <= frame::kAxoUp && down <= frame::kAxoDown, "Axolotl: it stays inside the room the card gives it");
  }
}

// The Fortuan card in Settings (Ilja, 23 Dec 2026): the wireframe axolotl turns there, 20 pictures a second from the
// platform's timer, as an overlay: nothing under it is painted again and the frame clock stays asleep.
void testAxolotlCard(Rig& r) {
  ui::Window& W = r.app->ui();
  auto& P = r.app->frame().prefs;
  double clock = 500;
  frame::axolotlHost().clock = [&] { return clock; };
  r.app->pointer({PointerEvent::Move, 700, 300, 0, 0, 0});
  r.host.later = -1;
  r.app->frame().cmds.run("app.settings");
  r.settle(0.6);
  auto* card = static_cast<frame::AxolotlCard*>(r.inLayers("Fortuan " + frame::artVersionLine()));
  check(card != nullptr, "Settings card: the turning axolotl is there, with the name and the version");
  if (!card) return;
  const SkRect at = card->winRect();
  auto picture = [&] {
    SkBitmap b;
    b.allocN32Pixels((int)at.width(), (int)at.height());
    r.surf->readPixels(b, (int)at.left(), (int)at.top());
    std::vector<SkColor> v;
    for (int y = 0; y < b.height(); ++y) for (int x = 0; x < b.width(); ++x) v.push_back(b.getColor(x, y));
    return v;
  };
  check(card->moves() && card->waiting() && std::fabs(r.host.later - 0.05) < 1e-6, "Settings card: it asks the platform for the next picture, 20 a second");
  const auto first = picture();
  int gold = 0, white = 0;
  for (SkColor c : first) { gold += SkColorGetR(c) > 170 && SkColorGetB(c) < 150; white += SkColorGetR(c) > 220 && SkColorGetB(c) > 220; }
  check(gold > 150 && white > 60, "Settings card: the gold axolotl and the white name are drawn (" + std::to_string(gold) + ", " + std::to_string(white) + ")");
  const float a0 = card->turn();
  const uint64_t drawn = W.stats().framesDrawn;
  for (int i = 0; i < 20; ++i) { clock += 0.05; r.host.later = -1; r.app->timeUp(); r.settle(0.02); }
  check(std::fabs(card->turn() - a0 - 60) < 0.5 && r.host.later > 0, "Settings card: a sixth of a turn in a second");
  check(picture() != first && W.stats().framesDrawn == drawn, "Settings card: while it turns nothing under it is painted again");
  check(!r.app->needsFrame(r.now + 5), "Settings card: the frame clock sleeps while it turns");
  r.shot("settings-axolotl");
  // another timer's call in between changes nothing
  const float a1 = card->turn();
  clock += 0.01;
  r.app->timeUp();
  check(card->turn() == a1 && card->waiting(), "Settings card: an early call of another timer does not move it");
  // where it stands still
  auto still = [&](const char* what) {
    clock += 0.05;
    r.app->timeUp();
    r.host.later = -1;
    const float a = card->turn();
    for (int i = 0; i < 4; ++i) { clock += 0.05; r.app->timeUp(); }
    r.settle(0.1);
    check(card->turn() == a && !card->moves() && !card->waiting() && r.host.later < 0, std::string("Settings card: it stands still ") + what);
  };
  auto again = [&](const char* what) {
    r.settle(0.1);
    const float a = card->turn();
    for (int i = 0; i < 4; ++i) { clock += 0.05; r.app->timeUp(); }
    check(card->moves() && card->turn() > a && card->turn() < a + 13, std::string("Settings card: it turns on from where it stood ") + what);
  };
  P.set("look.reduceMotion", frame::Json(true));
  still("with Fewer animations");
  P.set("look.reduceMotion", frame::Json(false));
  again("after Fewer animations");
  r.app->appShown(false);
  still("behind another app");
  r.app->appShown(true);
  again("when the app is in front again");
  // closed: no timer is asked for any more
  for (ui::View* l : W.layers()) W.closeLayer(l);
  r.settle(0.5);
  r.host.later = -1;
  for (int i = 0; i < 4; ++i) { clock += 0.05; r.app->timeUp(); }
  check(r.host.later < 0, "Settings card: closed, it asks for nothing");
  frame::axolotlHost().clock = nullptr;
}

void testComfort(Rig& r) {
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::Window& W = r.app->ui();
  Comfort& C = r.app->comfort();
  auto& P = r.app->frame().prefs;
  auto color = [&](float x, float y) { r.settle(0.5); SkBitmap b; b.allocN32Pixels(1, 1); r.surf->readPixels(b, (int)x, (int)y); return b.getColor(0, 0); };
  auto num = [&](const char* k, double v) { P.set(k, frame::Json(v)); };
  // the system's switches count until the advanced setting is off
  r.host.reduce = r.host.dimFlash = 1;
  r.app->systemLookChanged();
  check(ui::Tween::instant && ui::calmFlash, "Motion: the computer's Reduce motion and Dim flashing lights are followed");
  P.set("look.systemMotion", frame::Json(false));
  check(!ui::Tween::instant && !ui::calmFlash, "Motion: the advanced setting switches that off");
  P.set("look.systemMotion", frame::Json(true));
  r.host.reduce = r.host.dimFlash = 0;
  r.app->systemLookChanged();
  check(!ui::Tween::instant && !ui::calmFlash, "Motion: the computer's switch counts at once");
  // Night: the last copy to the screen only
  const SkRect h = A->headers()->winRect();
  const float px = h.left() + 9, py = h.top() + 60;
  const SkColor day = color(px, py);
  r.shot("comfort-off");
  const uint64_t painted = W.stats().framesDrawn;
  num("comfort.brightness", 50);
  num("comfort.warmth", 0);
  P.set("comfort.night", frame::Json(true));
  const SkColor dark = color(px, py);
  check(W.veiled() && std::abs((int)SkColorGetR(dark) - (int)SkColorGetR(day) / 2) <= 2 && std::abs((int)SkColorGetB(dark) - (int)SkColorGetB(day) / 2) <= 2, "Night: 50 % brightness halves every colour");
  num("comfort.warmth", 100);
  const SkColor warm = color(px, py);
  check(SkColorGetB(warm) < SkColorGetB(dark) && std::abs((int)SkColorGetR(warm) - (int)SkColorGetR(dark)) <= 1, "Night: warmth takes the blue away");
  check(W.stats().framesDrawn == painted, "Night: nothing is painted again for it");
  num("comfort.brightness", 80);
  num("comfort.warmth", 40);
  r.settle(0.5);
  r.shot("comfort-night");
  int minute = 12 * 60;
  C.minuteOfDay = [&] { return minute; };
  P.set("comfort.nightWhen", frame::Json("clock"));
  check(!C.night() && std::fabs(r.host.later - 9 * 3600) < 1, "Night: between two hours, it waits for the first one");
  minute = 23 * 60;
  check(C.night(), "Night: on past the first hour");
  minute = 6 * 60 + 59;
  check(C.night(), "Night: over midnight");
  minute = 7 * 60;
  check(!C.night(), "Night: off at the second hour");
  P.set("comfort.night", frame::Json(false));
  r.settle(0.5);
  check(!W.veiled(), "Night: off, the picture is as it was");
  // dim when idle
  double clock = 1000;
  C.clock = [&] { return clock; };
  P.set("comfort.idleDim", frame::Json(true));
  check(std::fabs(r.host.later - 600) < 1, "OLED care: it asks to be called in ten minutes, no frame is drawn for it");
  clock += 300;
  r.app->pointer({PointerEvent::Move, 700, 400, 0, 0, 0});
  clock += 300;
  r.app->timeUp();
  check(!C.idle() && std::fabs(r.host.later - 300) < 1, "OLED care: a move in between starts the ten minutes again");
  clock += 300;
  r.app->timeUp();
  r.settle(2.5);
  check(C.idle() && W.veiled(), "OLED care: dark after ten minutes without input");
  r.shot("comfort-idle");
  r.app->pointer({PointerEvent::Move, 702, 400, 0, 0, 0});
  r.settle(0.5);
  check(!C.idle() && !W.veiled(), "OLED care: any input wakes it");
  P.set("comfort.idleDim", frame::Json(false));
  P.set("comfort.staticDim", frame::Json(true));
  r.settle(0.5);
  r.shot("comfort-static");
  P.set("comfort.staticDim", frame::Json(false));
  // Focus
  r.app->showDevices(true);
  r.settle();
  const float top = A->timeline()->winRect().top();
  frame::Registry& R = r.app->frame().cmds;
  R.run("view.focus");
  r.settle(0.5);
  r.shot("comfort-focus");
  check(r.app->devicesDock()->hidden() && A->timeline()->winRect().top() < top - 20 && !r.app->bottomBar()->hidden(), "Focus: only the arrangement, the transport and the Map");
  R.run("view.focus");
  r.settle(0.5);
  check(!r.app->devicesDock()->hidden() && std::fabs(A->timeline()->winRect().top() - top) < 0.5f, "Focus: off, everything is back");
}

// the lit "Back to automation" button: every lane that is off, at once
void testBack(const std::string& out, const std::string& tmp) {
  Rig r(tmp + "/back", out);
  std::ofstream(tmp + "/back.421") << R"({"bpm":120,"tracks":[
 {"id":"t1","name":"Bass","color":"#7209b7","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],"lanes":["p:t:t1:vol"],"clips":[{"id":"c1","name":"Line","start":0,"len":8,"notes":[]}]},
 {"id":"t2","name":"Pads","color":"#f72585","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],"lanes":["p:t:t2:vol"],"clips":[]}],
 "pauto":{"t:t1:vol":[{"b":0,"v":0.2},{"b":16,"v":0.6}],"t:t2:vol":[{"b":0,"v":0.8},{"b":16,"v":0.4}]}})";
  r.openText(tmp + "/back.421");
  ui::ArrangeScreen* A = r.app->arrangement();
  r.settle();
  song::Song* S = A->song();
  ui::Button* b = A->backButton();
  check(S->lanesOff() == 0 && !b->on(), "Back to automation: dark while every lane plays");
  r.shot("back-dark");
  A->knobLaneOff("t:t1:vol", true);
  A->knobLaneOff("t:t2:vol", true);
  r.settle();
  check(S->lanesOff() == 2 && b->on() && b->tip.find("2 lanes are off") != std::string::npos, "Back to automation: lit once lanes are off, and says how many");
  r.shot("back-lit");
  const size_t steps = S->history().undoSteps().size();
  b->onClick();
  r.settle();
  check(S->lanesOff() == 0 && !b->on() && S->history().undoSteps().size() == steps + 1, "Back to automation: one press, one undo step, every lane plays");
  A->undo();
  r.settle();
  check(S->lanesOff() == 2 && b->on(), "Back to automation: undo lights it again");
}

// empty places say what to do first
void testEmpty(const std::string& out, const std::string& tmp) {
  Rig r(tmp + "/empty", out);
  std::ofstream(tmp + "/empty.421") << R"({"bpm":120,"tracks":[
 {"id":"t1","name":"Bass","color":"#7209b7","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],"clips":[]},
 {"id":"t2","name":"Vocals","color":"#f72585","kind":"audio","vol":0.8,"fx":[],"clips":[]}],"ses":{"scenes":[{"id":"s1","name":"Scene 1"}]}})";
  r.openText(tmp + "/empty.421");
  ui::ArrangeScreen* A = r.app->arrangement();
  r.settle();
  A->selTrack = 1;
  A->select({}, false);
  r.app->showDevices(true);
  r.settle();
  r.shot("empty-song");
  check(A->timeline()->emptyHint.find("Double-click") == 0, "Empty places: the arrangement says how to make a clip");
  // it does what it says
  const SkPoint row{300, A->headers()->buttonRect(0, 0).centerY()};
  const SkRect w = A->timeline()->winRect();
  for (int n = 1; n <= 2; ++n) {
    r.app->pointer({PointerEvent::Down, w.left() + row.x(), w.top() + row.y(), 0, n, 0});
    r.app->pointer({PointerEvent::Up, w.left() + row.x(), w.top() + row.y(), 0, n, 0});
    r.frame();
  }
  r.settle();
  check(A->song()->tracks[0].clips.size() == 1 && A->timeline()->emptyHint.empty(), "Empty places: a double-click makes the clip, the line is gone");
  if (A->song()->tracks[0].clips.empty()) return;
  if (A->pianoRoll()->isOpen()) A->pianoRoll()->close();
  check(A->song()->dirty(), "Unsaved dot: a new clip lights it");
  A->undo();
  r.settle();
  check(A->song()->tracks[0].clips.empty() && !A->song()->dirty() && A->tabText().find("•") == std::string::npos, "Unsaved dot: undone back to the saved song, it is gone (" + A->tabText() + ")");
  A->redo();
  r.settle();
  check(A->song()->tracks[0].clips.size() == 1 && A->song()->dirty(), "Unsaved dot: redo brings the clip and the dot back");
  A->openPianoRoll(A->song()->tracks[0].clips[0].id);
  r.settle();
  r.shot("empty-notes");
  check(!A->pianoRoll()->canvas()->emptyHint.empty(), "Empty places: the note editor says how to make a note");
  A->pianoRoll()->close();
  r.app->frame().cmds.run("view.clips");
  r.settle();
  r.shot("empty-launcher");
}

// the shortcuts window: click a key, press a new one (the old app's Settings > Keyboard shortcuts)
void testKeyWindow(Rig& r) {
  frame::Registry& R = r.app->frame().cmds;
  auto click = [&](View* v) {
    const SkPoint p{v->winRect().centerX(), v->winRect().centerY()};
    PointerEvent e;
    e.x = p.x(); e.y = p.y();
    for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = k; r.app->pointer(e); r.frame(); }
    r.settle();
  };
  r.key(Key::Slash, kPrimary);
  r.settle();
  r.shot("shortcuts");
  auto* find = static_cast<ui::TextField*>(r.inLayers("Find a shortcut or a key"));
  check(find != nullptr, "Shortcuts: the window has a search field");
  if (!find) return;
  find->setValue(R.find("loop.sel")->title);
  if (find->onChange) find->onChange(find->value());
  r.settle();
  View* b = r.inLayers(R.keysText("loop.sel"));
  check(b != nullptr, "Shortcuts: a command's key is a button");
  if (!b) return;
  click(b);
  r.shot("shortcuts-press");
  check(r.app->ui().keyCapture && r.inLayers("Press the new keys… Esc to cancel"), "Shortcuts: it asks for the new keys");
  r.app->command(Command::Export);  // on the Mac the menu bar takes Cmd+E first
  r.settle();
  check(R.keyText("loop.sel") == "Ctrl+E" && R.find("file.export")->key == Key::Unknown, "Shortcuts: a key of the menu bar can be given too, its command loses it");
  bool gone = false;
  for (auto& it : AppCore::menuItems(r.app->menusNow())) if (it.cmd == Command::Export) gone = it.key == Key::Unknown;
  check(gone, "Shortcuts: the menu bar follows");
  // the menu bar: File, Edit, Track, Clip, Transport, Mix, View, Window, Help, the same list on the Mac and on Windows
  int byId = 0, dead = 0, dead2 = 0, twice = 0, taken = 0;
  Command mixerItem = Command::None;
  const std::vector<Menu> bar = AppCore::menus(), now = r.app->menusNow();
  for (auto& m : bar) {
    std::vector<std::string> seen;  // an id stands once in a menu (Mixer is in Mix and in View: two menus)
    for (auto& it : AppCore::menuItems({m})) {
      const char* id = AppCore::menuCommand(it.cmd);
      if (it.cmd >= Command::FirstById) {
        ++byId;
        if (!id || !R.find(id)) { ++dead; std::printf("     no command behind %s > %s\n", m.title.c_str(), it.title.c_str()); }
        if (id && std::string(id) == "view.mixer") mixerItem = it.cmd;
      }
      if (id && std::count(seen.begin(), seen.end(), id)) { ++twice; std::printf("     twice in %s: %s\n", m.title.c_str(), id); }
      if (id) seen.push_back(id);
    }
  }
  // a key the Mac's menu bar would take away from an area that uses it for something else
  for (auto& it : AppCore::menuItems(now)) {
    if (it.cmd < Command::FirstById || it.key == Key::Unknown) continue;
    const uint32_t mods = kPrimary | (it.shiftShortcut ? kShift : 0) | (it.altShortcut ? kAlt : 0);
    const std::string id = AppCore::menuCommand(it.cmd);
    for (auto& c : R.all())
      if (c.id != id && c.key == it.key && c.mods == mods) { ++taken; std::printf("     %s shows the key of %s\n", it.title.c_str(), c.id.c_str()); }
  }
  std::vector<std::string> titles;
  for (auto& m : bar) titles.push_back(m.title);
  check(titles == std::vector<std::string>{"File", "Edit", "Track", "Clip", "Transport", "Mix", "View", "Window", "Help"},
        "Menu bar: File, Edit, Track, Clip, Transport, Mix, View, Window, Help");
  const bool mixer = R.find("view.mixer")->checked && R.find("view.mixer")->checked();
  r.app->command(mixerItem);  // Mix > Mixer
  r.settle();
  if (r.app->menuChecked(mixerItem) == mixer) ++dead2;
  r.app->command(mixerItem);
  r.settle();
  check(byId == (int)AppCore::menuIds().size() && byId > 250 && !dead && !dead2 && mixerItem != Command::None,
        "Menu bar: every item has its command, it runs and shows a tick");
  check(!twice && !taken, "Menu bar: no command twice in one menu, no key taken from another command");
  // what the menus held before this list stays reachable from the menu bar
  int lost = 0;
  for (const char* id : {"file.start", "file.open", "project.save", "file.saveAs", "file.export", "arr.placeAudio", "project.timeMachine",
                         "project.openAutosave", "project.saveTemplate", "app.settings", "edit.undo", "edit.redo", "clip.duplicate", "clip.split",
                         "clip.glue", "view.hud", "view.arrangement", "view.themeNext", "app.palette", "view.performance", "help.benchmark",
                         "help.benchmarkTrace", "view.zoomIn", "view.zoomOut", "view.zoomReset", "view.fullScreen", "help.checkUpdates",
                         "view.mixer", "view.devices", "view.map", "view.noteEditor", "view.clips", "view.samples", "view.keyboard", "view.follow",
                         "view.focus", "view.night", "help.lessons", "help.shortcuts", "help.whatsNew", "help.showFolder"}) {
    bool there = false;
    for (auto& it : AppCore::menuItems(bar)) { const char* x = AppCore::menuCommand(it.cmd); there |= x && std::string(x) == id; }
    if (!there) { ++lost; std::printf("     no longer in the menu bar: %s\n", id); }
  }
  check(!lost, "Menu bar: everything the old menus held is still there");
  bool bench = false;  // the performance test is a first-level item of Help, not inside a submenu
  for (auto& m : bar) if (m.title == "Help") for (auto& it : m.items) bench |= it.cmd == Command::Benchmark;
  check(bench, "Menu bar: Help > Run the Performance Test");
  View* back = r.inLayers("↺");
  check(back != nullptr, "Shortcuts: a changed key can go back");
  if (back) click(back);
  check(R.keyText("loop.sel") == "Ctrl+U" && R.keyText("file.export") == "Ctrl+E", "Shortcuts: both have their default again");
  // no key at all, its second key included
  R.ownKey("transport.loop", Key::Unknown, 0);
  const bool l0 = r.app->arrangement()->song()->loopOn;
  for (View* l : r.app->ui().layers()) r.app->ui().closeLayer(l);
  r.settle();
  r.key(Key::L);
  r.key(Key::L, kShift);
  check(r.app->arrangement()->song()->loopOn == l0, "Shortcuts: a removed key does nothing, nor its second key");
  R.resetKey("");
  check(!R.keyChanged("") && R.keyText("transport.loop") == "Shift+L", "Shortcuts: Reset all");
  check(R.ownKey("loop.sel", Key::C, kPrimary) == "That key is reserved.", "Shortcuts: copy, paste and the like stay");
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "ease-out", md, menusMd;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--commands" && i + 1 < argc) md = argv[++i];
    else if (a == "--menus" && i + 1 < argc) menusMd = argv[++i];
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
    {  // docs/menu-bar.md: the menu bar as it is, written from the list in core/menu_bar.cpp
      std::string t = "# The menu bar\n\nMade from the list in native/app/core/menu_bar.cpp, do not edit by hand: "
                      "`fortuan_native_ease_test --out DIR --menus docs/menu-bar.md` writes it. The Mac and Windows show the same menus; "
                      "the Mac has Settings… in the app's own menu, and its menu bar shows Cmd keys only.\n";
      std::function<void(const std::vector<MenuItem>&, int)> lines = [&](const std::vector<MenuItem>& items, int depth) {
        for (const MenuItem& it : items) {
          if (it.title.empty()) { if (!depth) t += "\n"; continue; }
          const char* id = AppCore::menuCommand(it.cmd);
          t += std::string(depth * 2, ' ') + "- " + it.title;
          if (!it.keyText.empty()) t += " (" + it.keyText + ")";
          if (id) t += " `" + std::string(id) + "`";
          t += "\n";
          lines(it.sub, depth + 1);
        }
      };
      for (const Menu& m : r.app->menusNow()) { t += "\n## " + m.title + "\n\n"; lines(m.items, 0); }
      std::ofstream(out + "/menu-bar.md") << t;
      if (!menusMd.empty()) std::ofstream(menusMd) << t;
    }
    testKeys(r);
    testOldKeys(r);
    testKeyWindow(r);
    testPointer(r);
    testHints(r);
    testLogoDots();
    testSettingsMark(r);
    testAxolotlCard(r);
    testComfort(r);
    testPalette(r);
  }
  testAxolotlPictures(out);
  testBack(out, out + "/state");
  testEmpty(out, out + "/state");
  {
    Rig r(out + "/state", out);
    r.open();
    check(!r.app->frame().cmds.recent().empty(), "Palette: the last used commands are there after a restart");
  }
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
