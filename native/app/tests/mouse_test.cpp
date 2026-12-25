// Fortuan Native: more mouse tools (arrange/mouse_tools.h), their page in the settings with the user's own mouse and keyboard
// (frame/settings_mouse.h), the pictures of the mice (mice/mice.h) and the keyboard (frame/keyboard_pic.h).
//   fortuan_native_mouse_test --out DIR      (exit 0 = every check passed)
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
#include "arrange/mouse_tools.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "ease/holds.h"
#include "frame/keyboard_pic.h"
#include "frame/settings_mouse.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mice/mice.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using T = ui::ArrangeScreen::Tool;

namespace {
int gFails = 0;
std::string gOut;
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
  std::vector<MouseDevice> mice() override { return plugged; }
  KeyboardInfo keyboard() override { return keys; }
  std::vector<MouseDevice> plugged;
  KeyboardInfo keys;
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
  // the open windows
  ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe().rfind(t, 0) == 0) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  ui::View* layer(const std::string& t) {
    auto ls = app->ui().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (ui::View* f = find(*it, t)) return f;
    return nullptr;
  }
  void hit(float px, float py, int button = 0, uint32_t mods = 0) {
    app->pointer({PointerEvent::Move, px, py, 0, 1, mods});
    app->pointer({PointerEvent::Down, px, py, button, 1, mods});
    app->pointer({PointerEvent::Up, px, py, button, 1, mods});
    settle(.1);
  }
  bool click(const std::string& t, int button = 0) {
    ui::View* v = layer(t);
    if (!v) { check(false, "there is \"" + t + "\" to click"); return false; }
    const SkRect b = v->winRect();
    hit(b.centerX(), b.centerY(), button);
    return true;
  }
};


const std::string kSet = "arrange.mouseTools";
void give(Rig& R, const std::string& tools) {
  R.app->frame().prefs.set(kSet, frame::Json(tools));
  R.settle();
}

void testSetting() {
  auto back = [](const std::string& s) { return ui::writeMouseTools(ui::readMouseTools(s)); };
  for (const char* s : {"mod+left=marquee", "middle=scissors/slice", "b4=mute", "alt+shift+right=pencil/-", "key.F13=eraser", "key.Plus=glue;key.Semicolon=mute", "mod+b5=listen"})
    check(back(s) == s, std::string("Setting: comes back as it was: ") + s);
  check(back("left=scissors").empty() && back("right=mute").empty(), "Setting: a plain left or right click can't have an added tool");
  check(back("mod+left=marquee;mod+left=mute") == "mod+left=marquee", "Setting: one tool for one press");
  check(back("nonsense;mod+=x;b99=mute;key.=mute;middle=mute") == "middle=mute", "Setting: what can't be read is left out");
  check(frame::writeButtonMap(frame::readButtonMap("5=b6;7=key.F13")) == "5=b6;7=key.F13" && frame::readButtonMap("x=b6;=b6;5=").empty(), "Setting: what a mouse's buttons send");
}

void testTracks(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  check(A->moreTools().empty(), "Tracks: no added tools until the user adds one");
  give(R, "mod+left=scissors;middle=eraser;b4=mute;key.F13=mute");
  check(A->moreTools().size() == 4, "Tracks: the setting is taken over at once");
  R.hit(R.x(2), R.y(0), 0, kPrimary);
  check(R.S->tracks[0].clips.size() == 3 && A->tool == T::Pointer, "Tracks: Cmd/Ctrl+click cuts with the Scissors, the left tool stays the Pointer");
  R.tap(Key::Z, kPrimary);
  R.hit(R.x(2), R.y(0));
  check(R.S->tracks[0].clips.size() == 2 && A->sel.count("c1"), "Tracks: a plain click still picks the clip");
  R.hit(R.x(34), R.y(0), 2);
  check(!R.clip("c2"), "Tracks: the middle button erases");
  R.tap(Key::Z, kPrimary);
  check(R.clip("c2") != nullptr, "Tracks: one undo brings it back");
  R.hit(R.x(34), R.y(0), 3);
  check(R.clip("c2") && R.clip("c2")->mute, "Tracks: a side button mutes");
  R.hit(R.x(34), R.y(0), 4);
  check(R.clip("c2")->mute, "Tracks: another side button does nothing to it");
  R.at(PointerEvent::Move, R.x(2), R.y(0));
  R.down(Key::F13);
  R.down(Key::F13, 0, true);
  R.up(Key::F13);
  check(R.clip("c1")->mute, "Tracks: a mouse button that sends F13 mutes the clip under the pointer, once");
  const std::string was = R.song();
  R.at(PointerEvent::Move, 400, 12);
  R.tap(Key::F13);
  check(R.song() == was, "Tracks: the same key away from the tracks changes nothing");
  // what the keys always did stays where the tool is not meant
  give(R, "alt+left=marquee");
  R.at(PointerEvent::Move, R.x(3), R.y(1), kAlt);
  R.settle(.05);
  check(A->toolShown() == T::Marquee && A->tool == T::Pointer, "Tracks: while its key is held the tool shows");
  R.at(PointerEvent::Move, R.x(3), R.y(1));
  check(A->toolShown() == T::Pointer, "Tracks: and goes with the key");
}

void testBar(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  auto shown = [&] {
    int n = 0;
    for (auto& c : A->barControls()) if ((c.id == "top.tool3" || c.id == "top.tool4") && !c.gone) ++n;
    return n;
  };
  give(R, "");
  check(shown() == 0, "Bar: two tool buttons without added tools");
  R.shot("bar-2");
  give(R, "mod+left=scissors");
  check(shown() == 1, "Bar: a third one with one added tool");
  R.shot("bar-3");
  give(R, "mod+left=scissors;middle=eraser");
  check(shown() == 2, "Bar: a fourth one with two");
  R.shot("bar-4");
  give(R, "mod+left=scissors;middle=eraser;b4=mute;alt+left=marquee");
  check(shown() == 2 && A->moreShown() == 1, "Bar: with more it stays at four, the fourth is the second added one");
  R.hit(R.x(34), R.y(0), 3);
  check(A->moreShown() == 2, "Bar: after the side button the fourth shows Mute");
  R.shot("bar-6");
  R.hit(R.x(2), R.y(0), 0, kPrimary);
  check(A->moreShown() == 2, "Bar: a use of the third tool leaves the fourth as it is");
  give(R, "");
}

void testNotes(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  give(R, "mod+left=eraser;middle=mute/-;b4=scissors/slice");
  A->select({"m1"}, false);
  A->openPianoRoll("m1");
  R.settle();
  ui::PianoRoll* P = A->pianoRoll();
  P->focus();
  P->setTool(ui::PianoRoll::Tool::Select);
  ui::PrCanvas* C = P->canvas();
  const size_t n = R.clip("m1")->notes.size();
  const SkRect r = C->noteRect(P->notes[0]), w = C->winRect();
  R.hit(w.left() + r.centerX(), w.top() + r.centerY(), 0, kPrimary);
  check(R.clip("m1")->notes.size() == n - 1 && P->tool == ui::PianoRoll::Tool::Select, "Notes: Cmd/Ctrl+click with the Eraser takes the note away, the tool stays Select");
  R.tap(Key::Z, kPrimary);
  const SkRect q = C->noteRect(P->notes[0]);
  R.hit(w.left() + q.centerX(), w.top() + q.centerY(), 3);
  check(R.clip("m1")->notes.size() == n + 1, "Notes: the side button slices");
  R.shot("notes");
  R.tap(Key::Z, kPrimary);
  P->close();
  give(R, "");
}

void testMice() {
  std::set<std::string> ids;
  std::set<uint32_t> usb;
  int bad = 0, twice = 0, spots = 0;
  for (const mice::Model& m : mice::models()) {
    if (!ids.insert(m.id).second) ++twice;
    for (uint32_t i : m.ids) if (!usb.insert(i).second) { ++twice; std::printf("  id %08x of %s is there twice\n", i, m.id); }
    const mice::Picture p(m);
    const SkRect box = SkRect::MakeWH(300, 300);
    for (size_t b = 0; b < m.buttons.size(); ++b) {
      if (!*m.buttons[b].name) continue;
      ++spots;
      const SkPoint s = p.spot(box, (int)b);
      if (p.at(box, s) != (int)b) { ++bad; std::printf("  %s: %s is not where its line ends (%d)\n", m.id, m.buttons[b].name, p.at(box, s)); }
    }
  }
  check(!twice && ids.size() > 70, "Mice: " + std::to_string(ids.size()) + " of them, each id once");
  check(!bad, "Mice: each of the " + std::to_string(spots) + " buttons is hit where its line ends");
  auto name = [](uint16_t v, uint16_t p, const char* n) { const mice::Model* m = mice::modelOf({v, p, n}); return std::string(m ? m->id : ""); };
  check(name(0x046d, 0xb034, "") == "mx-master-3", "Mice: found by its Bluetooth number");
  check(name(0, 0, "MX Master 3S") == "mx-master-3" && name(0, 0, "MX Master 2S") == "mx-master-2", "Mice: found by its name, the longer name first");
  check(name(0x1234, 0x5678, "E9 PRO") == "e9", "Mice: the Solakaka E9 by its name");
  check(name(0x05ac, 0x0323, "Magic Mouse") == "magic-mouse", "Mice: Apple's Magic Mouse");
  check(name(0x1234, 0x5678, "USB Optical Mouse").empty(), "Mice: an unknown one is not taken for another");
  check(mice::manyMice({0x046d, 0xc52b, "USB Receiver"}), "Mice: a Logitech receiver does not say which mouse it is");
}

void testKeyboards() {
  int bad = 0;
  frame::Prefs p(gOut + "/keys");
  TestHost h;
  for (auto& [id, name] : frame::keyboardLayouts()) {
    if (id.empty()) continue;
    p.set("keys.layout", frame::Json(id));
    const KeyboardInfo k = frame::keyboardInUse(h, p);
    std::set<std::string> seen;
    for (int i = 1; i < 48; ++i) if (k.label[i].empty() || !seen.insert(k.label[i]).second) { ++bad; std::printf("  %s: place %d is \"%s\"\n", id.c_str(), i, k.label[i].c_str()); }
  }
  check(!bad, "Keyboards: every layout has all its keys, none twice");
  p.set("keys.layout", frame::Json(std::string("be")));
  const KeyboardInfo be = frame::keyboardInUse(h, p);
  check(be.shape == KeyboardInfo::Iso && frame::keyAtPlace(be, 14) == Key::A && frame::keyAtPlace(be, 26) == Key::Q && frame::keyAtPlace(be, 37) == Key::W && frame::capText(be, 3) == "É",
        "Keyboards: a Belgian one has A, Q and W where AZERTY has them, and prints É");
  ui::KeyboardPic pic(be);
  check(pic.capOfMod(kShift).width() < pic.capOfMod(kShift).height() * 3, "Keyboards: its left Shift is the short one");
}

void testPage(Rig& R) {
  R.fresh();
  give(R, "");
  auto& p = R.app->frame().prefs;
  p.set("keys.layout", frame::Json(std::string("be")));
  R.host.plugged = {{0x1234, 0x0001, "E9 PRO"}};
  R.app->frame().cmds.run("tool.more");
  R.settle();
  check(R.layer("Mouse: Solakaka E9") != nullptr, "Page: the plugged in E9 is on it");
  R.shot("page-e9");
  R.host.plugged = {{0x046d, 0xb034, "MX Master 3S"}};
  R.settle(2.5);
  ui::View* m = R.layer("Mouse: Logitech MX Master 3");
  check(m != nullptr, "Page: another mouse is plugged in, the picture follows");
  check(R.layer("Keyboard: AZERTY, Belgian") != nullptr, "Page: the keyboard is the AZERTY one");
  if (!m) return;
  const mice::Model& M = *mice::model("mx-master-3");
  auto spot = [&](int b) {  // the button in the picture
    ui::View* v = R.layer("Mouse: ");
    const mice::Picture pic(M);
    const SkRect r = v->winRect();
    const float side = std::min(176.f, r.width() * 0.29f) + 26;
    SkPoint s = pic.spot(SkRect::MakeLTRB(side, 14, r.width() - side, r.height() - 22), b);
    return SkPoint{s.x() + r.left(), s.y() + r.top()};
  };
  auto text = [&] { return p.text(kSet); };
  SkPoint s = spot(2);
  R.hit(s.x(), s.y());
  check(R.click("Scissors") && text() == "middle=scissors", "Page: a click on the wheel opens the tools, Scissors sits on it: " + text());
  // a key held over the mouse
  s = spot(0);
  R.at(PointerEvent::Move, s.x(), s.y(), kPrimary);
  R.shot("page-held");
  R.hit(s.x(), s.y(), 0, kPrimary);
  check(R.click("Marquee") && text() == "middle=scissors;mod+left=marquee", "Page: with Cmd/Ctrl held the left button gets one more: " + text());
  // a modifier clicked on the keyboard
  auto* K = static_cast<ui::KeyboardPic*>(R.layer("Keyboard: "));
  SkRect k = K->capOfMod(kAlt);
  k.offset(K->winRect().left(), K->winRect().top());
  R.hit(k.centerX(), k.centerY());
  s = spot(0);
  R.hit(s.x(), s.y());
  check(R.click("Eraser") && text() == "middle=scissors;mod+left=marquee;alt+left=eraser", "Page: a click on Alt in the picture holds it: " + text());
  R.shot("page-mx");
  R.hit(k.centerX(), k.centerY());
  // a button Fortuan doesn't know: click it, press it
  s = spot(6);
  R.hit(s.x(), s.y());
  check(R.app->ui().keyCapture, "Page: the button behind the wheel waits to be pressed");
  R.hit(s.x(), s.y(), 5);
  check(p.text("mouse.map.mx-master-3") == "6=b6" && !R.app->ui().keyCapture, "Page: it is known after one press: " + p.text("mouse.map.mx-master-3"));
  s = spot(5);
  R.hit(s.x(), s.y());
  R.tap(Key::F13);
  check(p.text("mouse.map.mx-master-3") == "5=key.F13;6=b6", "Page: one that sends a key too: " + p.text("mouse.map.mx-master-3"));
  R.hit(s.x(), s.y());
  check(R.click("Mute") && text().find("key.F13=mute") != std::string::npos, "Page: and it takes a tool: " + text());
  // the other way round: a press nobody knows, then a click on the picture
  R.hit(s.x(), s.y(), 7);
  s = spot(4);
  R.hit(s.x(), s.y());
  check(p.text("mouse.map.mx-master-3").find("4=b8") == 0, "Page: a press first, then the button in the picture: " + p.text("mouse.map.mx-master-3"));
  // a letter
  K = static_cast<ui::KeyboardPic*>(R.layer("Keyboard: "));
  k = K->capOf(Key::K);
  k.offset(K->winRect().left(), K->winRect().top());
  R.hit(k.centerX(), k.centerY());
  R.click("Fade");
  const frame::CommandDef* c = R.app->frame().cmds.keyed("arrange", Key::K, 0);
  check(c && c->id == "tool.fade", "Page: a letter on the keyboard picks a tool up");
  R.shot("page-all");
  // taking one away
  s = spot(2);
  R.hit(s.x(), s.y());
  check(R.click("Take the tool away") && text().find("middle") == std::string::npos, "Page: a tool is taken away again: " + text());
  // the list of mice
  p.set("mouse.model", frame::Json(std::string("g502")));
  R.settle();
  check(R.layer("Mouse: Logitech G502") != nullptr, "Page: a mouse chosen from the list goes before the one that is plugged in");
  R.shot("page-g502");
  p.set("mouse.model", frame::Json(std::string("naga")));
  R.settle();
  R.shot("page-naga");
  p.set("look.theme", frame::Json(std::string("light")));
  R.settle();
  R.shot("page-light");
  for (auto* l : R.app->ui().layers()) if (R.find(l, "Mouse tools page")) { R.app->ui().closeLayer(l); break; }
  R.settle();
}
}  // namespace

int main(int argc, char** argv) {
  gOut = "mouse-out";
  for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--out" && i + 1 < argc) gOut = argv[++i];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(gOut);
  fs::create_directories(gOut);
  gOut = fs::absolute(gOut).string();
  ease::holdClock = [] { return gClock; };
  testSetting();
  testMice();
  testKeyboards();
  {
    Rig R(gOut + "/app");
    testTracks(R);
    testBar(R);
    testNotes(R);
    testPage(R);
  }
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
