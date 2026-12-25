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
#include "platform/logi_receiver.h"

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
  check(frame::writeButtonMap(frame::readButtonMap("5=b6;7=key.F13")) == "5=b6;7=key.F13" && frame::writeButtonMap(frame::readButtonMap("4=none;6=middle")) == "4=none;6=middle" && frame::readButtonMap("x=b6;=b6;5=").empty(), "Setting: what a mouse's buttons send");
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
  std::set<std::string> brands;
  std::string brand, apart, none;
  for (const mice::Model& m : mice::models()) {
    if (m.brand != brand && !brands.insert(brand = m.brand).second) apart += " " + brand;
    if (!*m.groups) none += std::string(" ") + m.id;
  }
  check(apart.empty() && none.empty(), "Mice: each brand stands together and each mouse has a group" + apart + none);
  check(!twice && ids.size() >= 150, "Mice: " + std::to_string(ids.size()) + " of them, each id once");
  check(!bad, "Mice: each of the " + std::to_string(spots) + " buttons is hit where its line ends");
  auto name = [](uint16_t v, uint16_t p, const char* n) { const mice::Model* m = mice::modelOf({v, p, n}); return std::string(m ? m->id : ""); };
  check(name(0x046d, 0xb034, "") == "mx-master-3", "Mice: found by its Bluetooth number");
  check(name(0, 0, "MX Master 3S") == "mx-master-3" && name(0, 0, "MX Master 2S") == "mx-master-2", "Mice: found by its name, the longer name first");
  check(name(0x1234, 0x5678, "E9 PRO") == "e9", "Mice: the Solakaka E9 by its name");
  check(name(0x05ac, 0x0323, "Magic Mouse") == "magic-mouse", "Mice: Apple's Magic Mouse");
  check(name(0x1234, 0x5678, "USB Optical Mouse").empty(), "Mice: an unknown one is not taken for another");
  // mice without a drawing of their own: the name they are sold by, on the drawing that comes closest
  int wrong = 0;
  uint32_t last = 0;
  for (const mice::Known& k : mice::knownMice()) {
    wrong += k.id <= last || k.model < 0 || k.model >= (int)mice::models().size() || !*k.name || usb.count(k.id);
    last = k.id;
  }
  check(!wrong && mice::knownMice().size() > 400, "Mice: " + std::to_string(mice::knownMice().size()) + " more are known by their number");
  // the finder
  auto plain = [](std::vector<int> codes) {
    std::vector<int> sends;
    const mice::Model& m = mice::modelFor(codes, &sends);
    for (int c : codes) if (std::find(sends.begin(), sends.end(), c) == sends.end()) return std::string("lost a button");
    return std::string(m.id);
  };
  const int f13 = ui::kKeyButton + (int)Key::F13;
  check(plain({0, 1, 2}) == "generic-3" && plain({0, 1, 2, 3, 4}) == "generic-5" && plain({1, 0, 2, 4, 3, 5}) == "generic-6" && plain({0, 1, 2, 3, 4, 5, 6, f13}) == "generic-8" &&
            plain({0, 1, 2, 3, 4, f13, f13 + 1, f13 + 2, f13 + 3}) == "generic-12",
        "Mice: the finder takes the plain mouse with as many buttons, and every button has its place");
}

// a Logitech receiver with a mouse, a keyboard and a mouse that is switched off
void testReceiver() {
  using namespace platform;
  int asked = 0;
  auto ask = [&](const HidQuestion& q) {
    ++asked;
    HidAnswer a(20, 0);
    a[0] = 0x11; a[1] = q[1]; a[2] = q[2]; a[3] = q[3]; a[4] = q[4];
    const HidAnswer no{0x10, q[1], 0x8f, q[2], q[3], 0x03, 0};
    if (q[1] != 0xff) return q[1] == 1 ? HidAnswer{0x10, 1, 0x8f, 0x00, 0x1a, 0x08, 0} : HidAnswer{0x11, q[1], 0x00, 0x1a, 4, 5, 0x5a};
    const int what = q[4];
    if (what >= 0x20 && what <= 0x22) {
      const uint16_t p[] = {0x4051, 0x405c, 0x4082};
      a[4 + 3] = uint8_t(p[what - 0x20] >> 8), a[4 + 4] = uint8_t(p[what - 0x20]), a[4 + 7] = what == 0x21 ? 1 : 2;
      return a;
    }
    if (what == 0x40 || what == 0x42) {
      const std::string n = what == 0x40 ? "M510" : "Wireless Mouse";
      a[5] = (uint8_t)n.size();
      for (size_t i = 0; i < n.size(); ++i) if (6 + i < a.size()) a[6 + i] = (uint8_t)n[i];
      return a;
    }
    return no;
  };
  const auto m = pairedMice(ask);
  check(m.size() == 2 && m[0].product == 0x4082 && m[1].name == "M510", "Receiver: its two mice without the keyboard, the one that is switched on first");
  check(!m.empty() && mice::modelOf(m[0]) && std::string(mice::modelOf(m[0])->id) == "mx-master-3", "Receiver: it is an MX Master 3, by the number it has on the receiver");
  check(pairedMice([](const HidQuestion&) { return HidAnswer(); }).empty(), "Receiver: one that says nothing has no mice");
  check(logiReceiver(0x046d, 0xc548) && !logiReceiver(0x046d, 0xc077), "Receiver: a Bolt one is a receiver, a plain mouse is not");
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
  KeyboardInfo mx = be;
  mx.device = "MX MCHNCL M";
  check(frame::keyboardName(mx) == "Logitech MX Mechanical Mini" && frame::keyboardName(be).empty(), "Keyboards: called by the name it is sold by");
}

void testPage(Rig& R) {
  R.fresh();
  give(R, "");
  auto& p = R.app->frame().prefs;
  p.set("keys.layout", frame::Json(std::string("be")));
  R.host.plugged = {{0x05ac, 0x0324, "Magic Trackpad"}, {0x04f3, 0x026f, "2.4G Wireless mouse"}};
  R.app->frame().cmds.run("tool.more");
  R.settle();
  check(R.layer("Mouse: Solakaka E9") != nullptr, "Page: the plugged in E9 is on it, not the trackpad beside it");
  R.shot("page-e9");
  R.host.plugged = {{0x046d, 0xb034, "MX Master 3S"}};
  R.settle(2.5);
  ui::View* m = R.layer("Mouse: Logitech MX Master 3");
  check(m != nullptr, "Page: another mouse is plugged in, the picture follows");
  check(R.layer("Keyboard: AZERTY, Belgian") != nullptr, "Page: the keyboard is the AZERTY one");
  if (!m) return;
  auto keys = [&] { return static_cast<ui::KeyboardPic*>(R.layer("Keyboard: ")); };
  auto middle = [](ui::View* v, SkRect r) { r.offset(v->winRect().left(), v->winRect().top()); return SkPoint{r.centerX(), r.centerY()}; };
  check(keys()->capOfMod(kShift).width() < keys()->capOfMod(kShift).height() * 1.6f, "Page: with the short left Shift of a European keyboard");
  std::string shown = "mx-master-3";
  auto spot = [&](int b) {  // the button in the picture
    ui::View* v = R.layer("Mouse: ");
    const mice::Picture pic(*mice::model(shown));
    const SkRect r = v->winRect();
    const float side = std::min(176.f, r.width() * 0.29f) + 26;
    SkPoint s = pic.spot(SkRect::MakeLTRB(side, 14, r.width() - side, r.height() - 22), b);
    return SkPoint{s.x() + r.left(), s.y() + r.top()};
  };
  auto pad = [&] { const SkRect r = R.layer("Mouse: ")->winRect(); return SkPoint{r.centerX(), r.bottom() - 26}; };  // on the picture, on no button of it
  auto text = [&] { return p.text(kSet); };
  auto pull = [&](SkPoint a, SkPoint b) { R.drag(a.x(), a.y(), b.x(), b.y()); R.settle(.1); };
  auto chip = [&](T t) { auto* v = R.layer("Tools to drag"); return middle(v, frame::toolPlate(v, t)); };
  const std::string map = "mouse.map.mx-master-3";

  // press it over the picture, choose
  SkPoint s = pad();
  R.hit(s.x(), s.y(), 2);
  check(R.click("Scissors") && text() == "middle=scissors", "Page: the wheel is pressed over the picture, its tools open there: " + text());
  R.hit(s.x(), s.y(), 1);
  check(R.click("Eraser") && R.A->toolRight == T::Eraser, "Page: a right click there is about the right button");
  R.A->setToolRight(T::Menu);
  s = spot(3);
  R.hit(s.x(), s.y());
  check(R.click("Mute") && text() == "middle=scissors;b4=mute", "Page: a click on a button in the picture does the same: " + text());
  // a key held over the mouse
  s = spot(0);
  R.at(PointerEvent::Move, s.x(), s.y(), kPrimary);
  R.shot("page-held");
  R.hit(s.x(), s.y(), 0, kPrimary);
  check(R.click("Marquee") && text() == "middle=scissors;b4=mute;mod+left=marquee", "Page: with Cmd/Ctrl held the left button gets one more: " + text());
  // a modifier clicked on the keyboard
  SkPoint k = middle(keys(), keys()->capOfMod(kAlt));
  R.hit(k.x(), k.y());
  s = spot(0);
  R.hit(s.x(), s.y());
  check(R.click("Eraser") && text().find("alt+left=eraser") != std::string::npos, "Page: a click on Alt in the picture holds it: " + text());
  R.shot("page-mx");
  R.hit(k.x(), k.y());

  // a button that sends a key, never heard of before: it takes the first free place and its tools open
  give(R, "");
  p.set(map, frame::Json(std::string()));
  R.settle();
  s = pad();
  R.at(PointerEvent::Move, s.x(), s.y());
  R.tap(Key::F13);
  R.settle(.1);
  check(p.text(map).find("=key.F13") == 1, "Page: a button that sends F13 finds its place by one press: " + p.text(map));
  R.shot("page-press");
  check(R.click("Glue") && text() == "key.F13=glue", "Page: and has its tool with one click: " + text());
  // it was another one: say which
  const std::string first = p.text(map).substr(0, 1);
  s = pad();
  R.at(PointerEvent::Move, s.x(), s.y());
  R.tap(Key::F13);
  R.settle(.1);
  R.click("This is another button of my mouse…");
  s = spot(4);
  R.hit(s.x(), s.y());
  check(p.text(map).find("4=key.F13") != std::string::npos && p.text(map).find(first + "=b5") != std::string::npos, "Page: it was another button, the two change places: " + p.text(map));
  R.tap(Key::Escape);
  p.set(map, frame::Json(std::string()));
  // the other way round: a button in the picture that is not known yet, then the press
  R.settle();
  int blank = -1;
  for (int b = 0; b < (int)mice::model(shown)->buttons.size(); ++b) if (*mice::model(shown)->buttons[(size_t)b].name && mice::model(shown)->buttons[(size_t)b].code < 0) blank = b;
  s = spot(blank);
  R.hit(s.x(), s.y());
  check(R.layer("Now press ") != nullptr, "Page: a button that isn't known yet asks to be pressed");
  R.hit(s.x(), s.y(), 7);
  check(p.text(map) == std::to_string(blank) + "=b8" && R.click("Fade") && text() == "key.F13=glue;b8=fade", "Page: pressed, known, a tool on it: " + p.text(map) + ", " + text());

  // dragging
  give(R, "");
  pull(chip(T::Scissors), spot(2));
  check(text() == "middle=scissors", "Page: a tool dragged onto the wheel: " + text());
  pull(chip(T::Mute), middle(keys(), keys()->capOfMod(kShift)));
  check(text() == "middle=scissors;shift+left=mute", "Page: one dragged onto Shift is Shift + click: " + text());
  pull(chip(T::Pencil), spot(0));
  check(R.A->tool == T::Pencil, "Page: one dragged onto the left button is the left tool");
  R.A->setTool(T::Pointer);
  pull(spot(2), spot(3));
  check(text().find("b4=scissors") != std::string::npos && text().find("middle") == std::string::npos, "Page: a tool dragged from the wheel to a side button moves: " + text());
  s = spot(3);
  R.press(s.x(), s.y());
  for (int i = 1; i < 6; ++i) R.at(PointerEvent::Move, s.x() + 30.f * (float)i, s.y() + 10);
  R.shot("page-drag");
  R.at(PointerEvent::Up, chip(T::Glue).x(), chip(T::Glue).y());
  check(text() == "shift+left=mute", "Page: dropped beside everything it is gone: " + text());
  // the keyboard: press a key over it, or drop a tool on a letter
  k = middle(keys(), keys()->capOf(Key::K));
  R.at(PointerEvent::Move, k.x(), k.y() + 2);
  R.tap(Key::J);
  R.settle(.1);
  R.shot("page-key");
  R.click("Fade");
  const frame::CommandDef* c = R.app->frame().cmds.keyed("arrange", Key::J, 0);
  check(c && c->id == "tool.fade", "Page: J pressed over the keyboard, Fade is on J");
  pull(chip(T::Glue), middle(keys(), keys()->capOf(Key::K)));
  c = R.app->frame().cmds.keyed("", Key::K, 0);
  check(c && c->id == "tool.glue", "Page: Glue dropped on K, Glue is on K" + (c ? ": " + c->id : std::string()));
  R.shot("page-all");

  // a mouse nobody knows: the finder
  give(R, "");
  R.host.plugged = {{0x1234, 0x5678, "USB Optical Mouse"}};
  R.settle(2.5);
  check(R.layer("Mouse: Two buttons and a wheel") && R.layer("That's all of them"), "Finder: an unknown mouse is asked for by itself");
  s = pad();
  for (int b : {0, 1, 2, 3, 4}) R.hit(s.x(), s.y(), b);
  R.shot("finder");
  check(R.layer("Mouse: With two side buttons") != nullptr, "Finder: after five buttons it is the mouse with two side buttons");
  R.tap(Key::F14);
  R.settle(.1);
  R.hit(s.x(), s.y(), 0);
  R.click("That's all of them");
  R.settle();
  check(p.text("mouse.find.12345678") == "generic-6|USB Optical Mouse" && R.layer("Mouse: With side buttons and a DPI button") && !R.layer("That's all of them"), "Finder: with a sixth, one more: " + p.text("mouse.find.12345678"));
  s = pad();
  R.at(PointerEvent::Move, s.x(), s.y());
  R.tap(Key::F14);
  R.settle(.1);
  check(R.click("Scissors") && text() == "key.F14=scissors", "Finder: and that one takes a tool: " + text());
  R.hit(s.x(), s.y(), 5);
  check(p.text("mouse.find.12345678").rfind("generic-8", 0) == 0 && p.text("mouse.map.12345678").find("key.F14") != std::string::npos, "Finder: a button that was forgotten is added later: " + p.text("mouse.find.12345678") + " " + p.text("mouse.map.12345678"));
  R.tap(Key::Escape);
  R.host.plugged = {{0x046d, 0xb034, "MX Master 3S"}};
  R.settle(2.5);
  check(R.layer("Mouse: Logitech MX Master 3") != nullptr, "Finder: the known mouse again is itself again");
  R.host.plugged = {{0x1234, 0x5678, "USB Optical Mouse"}};
  R.settle(2.5);
  check(R.layer("Mouse: With eight buttons") && !R.layer("That's all of them"), "Finder: and the found one is remembered");

  // the list behind the dots
  R.click("⋯");
  auto type = [&](const std::string& t) { R.app->text({t}); R.settle(.1); };
  type("superlight");
  R.shot("list");
  R.tap(Key::Enter);
  R.settle();
  check(p.text("mouse.find.12345678").rfind("superlight", 0) == 0 && R.layer("Mouse: Logitech G Pro X Superlight"), "List: a mouse by its name: " + p.text("mouse.find.12345678"));
  R.click("⋯");
  R.shot("list-all");
  R.click("Ball mice");
  R.settle(.1);
  R.shot("list-ball");
  type("mx");
  R.shot("list-ball-mx");
  R.tap(Key::Enter);
  R.settle();
  check(p.text("mouse.find.12345678").rfind("mx-ergo", 0) == 0, "List: with Ball mice, MX is the MX Ergo and no other: " + p.text("mouse.find.12345678"));
  R.click("⋯");
  R.click("Ball mice");
  R.click("All");
  type("rx 250");
  R.shot("list-known");
  R.tap(Key::Enter);
  R.settle();
  check(p.text("mouse.find.12345678").find("|Logitech RX 250") != std::string::npos, "List: one without a drawing of its own keeps its name: " + p.text("mouse.find.12345678"));
  R.click("⋯");
  type("find it");
  R.tap(Key::Enter);
  R.settle();
  check(R.layer("That's all of them") != nullptr, "List: the finder can be asked for");
  R.click("Never mind");
  R.settle();
  check(!R.layer("That's all of them"), "List: and left again");

  R.host.plugged = {{0x1532, 0x0067, "Razer Naga Trinity"}};
  R.settle(2.5);
  R.shot("page-naga");
  R.host.plugged = {{0x04f3, 0x026f, "2.4G Wireless mouse"}};
  p.set("look.theme", frame::Json(std::string("light")));
  R.settle(2.5);
  R.shot("page-light");
  for (auto* l : R.app->ui().layers()) if (R.find(l, "Mouse tools…: the page")) { R.app->ui().closeLayer(l); break; }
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
  testReceiver();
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
