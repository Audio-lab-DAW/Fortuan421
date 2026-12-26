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
#include "arrange/quick.h"
#include "arrange/range_box.h"
#include "song/arrange_range.h"
#include "workshop/workshop.h"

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
  for (const char* s : {"mod+left=marquee", "middle=scissors/slice", "b4=mute", "alt+shift+right=pencil/-", "key.F13=eraser", "key.Plus=glue;key.Semicolon=mute", "mod+b5=listen", "hold.Z=eraser", "hold.F5=mute/-;hold.Minus=glue", "hold.7=lasso;key.Z=mute"})
    check(back(s) == s, std::string("Setting: comes back as it was: ") + s);
  check(back("left=scissors").empty() && back("right=mute").empty(), "Setting: a plain left or right click can't have an added tool");
  check(back("hold.Space=mute;hold.Enter=mute;shift+hold.Z=mute;hold.=mute;hold.Esc=mute;hold.Left=mute").empty(), "Setting: Space, Enter and the like can't be a hold key, nor a key with Shift");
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
  auto row = [&](int b) { ui::View* v = R.layer("Mouse: "); return middle(v, frame::mouseRow(v, b)); };
  auto twice = [&](SkPoint a, int button, uint32_t mods = 0) { R.hit(a.x(), a.y(), button, mods); R.hit(a.x(), a.y(), button, mods); };  // the first press shows it, the second opens its tools
  auto text = [&] { return p.text(kSet); };
  auto pull = [&](SkPoint a, SkPoint b) { R.drag(a.x(), a.y(), b.x(), b.y()); R.settle(.1); };
  auto chip = [&](T t) { auto* v = R.layer("Tools to drag"); return middle(v, frame::toolPlate(v, t)); };
  const std::string map = "mouse.map.mx-master-3";

  // press it over the picture, choose
  SkPoint s = pad();
  twice(s, 2);
  check(R.click("Scissors") && text() == "middle=scissors", "Page: the wheel is pressed over the picture, its tools open there: " + text());
  twice(s, 1);
  check(R.click("Eraser") && R.A->toolRight == T::Eraser, "Page: a right click there is about the right button");
  R.A->setToolRight(T::Menu);
  s = row(3);
  R.hit(s.x(), s.y());
  check(R.click("Mute") && text() == "middle=scissors;b4=mute", "Page: a click on a button's row opens its tools at once: " + text());
  // a key held over the mouse
  s = spot(0);
  R.at(PointerEvent::Move, s.x(), s.y(), kPrimary);
  R.shot("page-held");
  twice(s, 0, kPrimary);
  check(R.click("Marquee") && text() == "middle=scissors;b4=mute;mod+left=marquee", "Page: with Cmd/Ctrl held the left button gets one more: " + text());
  // a modifier clicked on the keyboard
  SkPoint k = middle(keys(), keys()->capOfMod(kAlt));
  R.hit(k.x(), k.y());
  twice(spot(0), 0);
  check(R.click("Eraser") && text().find("alt+left=eraser") != std::string::npos, "Page: a click on Alt in the picture holds it: " + text());
  R.shot("page-mx");
  R.hit(k.x(), k.y());

  // a button that sends a key, never heard of before: it takes the first free place, and pressed again its tools open
  give(R, "");
  p.set(map, frame::Json(std::string()));
  R.settle();
  s = pad();
  R.at(PointerEvent::Move, s.x(), s.y());
  R.tap(Key::F13);
  R.settle(.1);
  check(p.text(map).find("=key.F13") == 1, "Page: a button that sends F13 finds its place by one press: " + p.text(map));
  R.tap(Key::F13);
  R.settle(.1);
  R.shot("page-press");
  check(R.click("Glue") && text() == "key.F13=glue", "Page: and has its tool with one click: " + text());
  // it was another one: say which
  const std::string first = p.text(map).substr(0, 1);
  s = pad();
  R.at(PointerEvent::Move, s.x(), s.y());
  R.settle(5);
  R.tap(Key::F13);
  check(!R.layer("Marquee"), "Page: five seconds later it only shows again");
  R.tap(Key::F13);
  R.settle(.1);
  R.click(R.layer("It is another one in the picture…") ? "It is another one in the picture…" : "This is another button of my mouse…");
  s = spot(4);
  R.hit(s.x(), s.y());
  check(p.text(map).find("4=key.F13") != std::string::npos && p.text(map).find(first + "=b5") != std::string::npos, "Page: it was another button, the two change places: " + p.text(map));
  R.tap(Key::Escape);
  p.set(map, frame::Json(std::string()));
  // the other way round: a button in the picture that is not known yet, then the press
  R.settle();
  int blank = -1;
  for (int b = 0; b < (int)mice::model(shown)->buttons.size(); ++b) if (*mice::model(shown)->buttons[(size_t)b].name && mice::model(shown)->buttons[(size_t)b].code < 0) blank = b;
  s = row(blank);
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
  check(text().find("hold.J=fade") != std::string::npos, "Page: J pressed over the keyboard, Fade is there while J is held: " + text());
  check(R.layer("Hold J: Fade while it is held") != nullptr, "Page: and it says so");
  check(!R.app->frame().cmds.keyed("arrange", Key::J, 0) || R.app->frame().cmds.keyed("arrange", Key::J, 0)->id != "tool.fade", "Page: the Fade command got no shortcut");
  pull(chip(T::Glue), middle(keys(), keys()->capOf(Key::K)));
  check(text().find("hold.K=glue") != std::string::npos, "Page: Glue dropped on K, Glue is on K while it is held: " + text());
  pull(chip(T::Mute), middle(keys(), keys()->capOf(Key::Space)));
  check(text().find("Space") == std::string::npos, "Page: the space bar keeps its own job: " + text());
  // the page's way of binding, then the use of it
  k = middle(keys(), keys()->capOf(Key::K));
  R.hit(k.x(), k.y());
  R.settle(.1);
  R.shot("page-key-menu");
  check(R.click("Take the tool away") && text().find("hold.K") == std::string::npos, "Page: and it can be taken away there: " + text());
  pull(chip(T::Eraser), middle(keys(), keys()->capOf(Key::Z)));
  R.shot("page-all");

  // the page beside it, with every key: the held tool stands on its key there too
  { R.hit(605, 118);  // the tab "Keys" of Shortcuts
    R.settle();
    auto* kp = static_cast<ui::KeyboardPic*>(R.layer("Keyboard: "));
    check(kp && kp->mark && kp->mark(Key::Z, 0).tip.find("Hold Z: Eraser") == 0 && kp->mark(Key::Z, 0).tip.find("waits") != std::string::npos, "Keys: Z shows the Eraser that is held with it, and what waits for the key: " + (kp ? kp->mark(Key::Z, 0).tip : ""));
    R.shot("page-keys");
    R.hit(662, 118);
    R.settle();
    check(R.layer("Tools to drag") != nullptr, "Keys: and back to the mouse"); }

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
  R.tap(Key::F14);
  R.settle(.1);
  check(R.click("Scissors") && text() == "key.F14=scissors", "Finder: and that one takes a tool: " + text());
  R.hit(s.x(), s.y(), 5);
  check(p.text("mouse.find.12345678").rfind("generic-8", 0) == 0 && p.text("mouse.map.12345678").find("key.F14") != std::string::npos, "Finder: a button that was forgotten is added later: " + p.text("mouse.find.12345678") + " " + p.text("mouse.map.12345678"));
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

  // the words beside the mouse: Left button, Wheel pressed, Right button together and first, whatever mouse it is
  { std::string bad;
    const std::string kept = p.text("mouse.find.12345678");
    for (const mice::Model& m2 : mice::models()) {
      p.set("mouse.find.12345678", frame::Json(std::string(m2.id)));
      R.settle(.1);
      ui::View* v = R.layer("Mouse: ");
      float x = -1, last = -1;
      bool ok = v != nullptr;
      for (int b : {0, 2, 1}) {
        if (!ok || b >= (int)m2.buttons.size() || !*m2.buttons[(size_t)b].name) continue;
        const SkRect r = frame::mouseRow(v, b);
        ok = !r.isEmpty() && (x < 0 || (r.left() == x && r.top() > last));
        x = r.left();
        last = r.top();
      }
      for (int b = 3; ok && b < (int)m2.buttons.size(); ++b)
        if (*m2.buttons[(size_t)b].name) { const SkRect r = frame::mouseRow(v, b); ok = !r.isEmpty() && (r.left() != x || r.top() > last) && r.bottom() <= v->bounds().height() + 1; }
      if (!ok) bad += std::string(" ") + m2.id;
    }
    p.set("mouse.find.12345678", frame::Json(kept));
    check(bad.empty(), "Page: on every mouse Left button, Wheel and Right button stand together, before all others" + bad); }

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

// ============================================================================================ which button is this

void testFinder(Rig& R) {
  R.fresh();
  give(R, "middle=lasso;b4=eraser");
  auto& p = R.app->frame().prefs;
  p.set("keys.layout", frame::Json(std::string("us")));
  const std::string map = "mouse.map.e9";
  p.set(map, frame::Json(std::string()));
  R.host.plugged = {{0x04f3, 0x026f, "2.4G Wireless mouse"}};
  R.app->frame().cmds.run("tool.more");
  R.settle();
  auto view = [&] { return R.layer("Mouse: "); };
  auto in = [&](SkRect r) { const float k = view()->winScale(); return SkPoint{view()->winRect().left() + r.centerX() * k, view()->winRect().top() + r.centerY() * k}; };
  auto row = [&](int b) { return in(frame::mouseRow(view(), b)); };
  auto button = [&] { int b = -1; frame::mousePill(view(), &b); return b; };
  auto pill = [&] { return frame::mousePill(view()); };
  auto log = [&] { ui::View* v = R.layer("Last presses"); return v ? v->describe() : std::string(); };
  auto open = [&] { return R.layer("Marquee") != nullptr; };  // a list of tools
  auto shut = [&] { R.tap(Key::Escape); R.settle(.1); };
  auto down = [&](SkPoint a, int b, uint32_t m = 0) { R.at(PointerEvent::Move, a.x(), a.y(), m); R.app->pointer({PointerEvent::Down, a.x(), a.y(), b, 1, m}); R.frame(); };
  auto up = [&](SkPoint a, int b, uint32_t m = 0) { R.app->pointer({PointerEvent::Up, a.x(), a.y(), b, 1, m}); R.frame(); };
  if (!view()) { check(false, "Finder: the E9 is on the page"); return; }
  const SkRect sq = frame::mouseSquare(view());
  const SkPoint square = in(sq);
  auto spot = [&](int b) {
    const mice::Picture pic(*mice::model("e9"));
    const SkRect r = view()->winRect();
    const float side = std::min(176.f, r.width() * 0.29f) + 26;
    const SkPoint s = pic.spot(SkRect::MakeLTRB(side, 14, r.width() - side, r.height() - 22), b);
    return SkPoint{s.x() + r.left(), s.y() + r.top()};
  };
  const SkPoint picture{view()->winRect().centerX(), view()->winRect().bottom() - 26};
  check(sq.width() > 120 && sq.height() >= 56 && square.x() > view()->winRect().centerX() && R.layer("Last presses show here.") && !open(), "Finder: a square under the rows on the right, and an empty line of presses");
  R.at(PointerEvent::Move, 5, 5);
  R.settle(1);
  R.shot("finder-rest");

  // the first press shows, the picture and the square both listen
  for (const SkPoint& at : {square, picture}) {
    const std::string where = at == square ? " (square)" : " (picture)";
    down(at, 2);
    R.settle(3);  // as long as it is held
    check(button() == 2 && pill() == "Wheel, pressed: Lasso" && !open(), "Finder: the wheel is shown while it is down, and nothing opens: " + pill() + where);
    if (at == square) R.shot("finder-pressed");
    up(at, 2);
    R.settle(1.2);
    check(button() == 2, "Finder: it stays a moment after it is let go" + where);
    R.settle(.6);
    check(button() == -1 && pill().empty(), "Finder: then it goes" + where);
    R.hit(at.x(), at.y(), 1);
    check(button() == 1 && pill() == "Right button: Menu" && !open(), "Finder: the right button" + where);
    down(at, 0);
    check(button() == 0 && pill() == "Left button: Pointer", "Finder: the left button" + where);
    up(at, 0);
    R.settle(.1);
    check(!open(), "Finder: its first press opens nothing" + where);
    down(at, 0);
    up(at, 0);
    R.settle(.1);
    check(open(), "Finder: its second press opens its tools" + where);
    shut();
    R.settle(5);
  }
  check(log() == "Last presses: Left button → Pointer | Left button → Pointer | Right button → Menu | Wheel, pressed → Lasso | Left button → Pointer", "Finder: the line has the last five, the newest first: " + log());

  // the second press of the same button
  R.hit(square.x(), square.y(), 2);
  R.settle(3.5);
  R.hit(square.x(), square.y(), 2);
  check(open(), "Finder: the wheel once more within four seconds: its tools");
  R.shot("finder-tools");
  check(R.click("Glue") && p.text(kSet).find("middle=glue") != std::string::npos && pill() == "Wheel, pressed: Glue", "Finder: and one is chosen there, the name at the button says so: " + p.text(kSet) + ", " + pill());
  R.settle(5);
  R.hit(square.x(), square.y(), 2);
  R.settle(4.2);
  R.hit(square.x(), square.y(), 2);
  check(!open() && pill() == "Wheel, pressed: Glue", "Finder: after four seconds it only shows again");
  R.settle(5);
  R.hit(square.x(), square.y(), 2);
  R.hit(square.x(), square.y(), 1);
  R.hit(square.x(), square.y(), 2);
  check(!open(), "Finder: with another button in between it begins anew");
  R.settle(5);
  R.hit(square.x(), square.y(), 2);
  R.hit(square.x(), square.y(), 2, kShift);
  check(!open() && pill() == ui::triggerKeys(kShift) + " + Wheel, pressed", "Finder: with Shift held it is another press, and has no tool: " + pill());
  R.at(PointerEvent::Move, square.x(), square.y());

  // keys that the mouse sends
  R.settle(5);
  R.down(Key::Num3);
  R.settle(2);
  check(button() == 6 && pill() == "Button 3" && !open(), "Finder: a thumb key that sends 3 is Button 3, as long as it is down: " + pill());
  for (int i = 0; i < 3; ++i) R.down(Key::Num3, 0, true);
  check(!open(), "Finder: a key that repeats is one press");
  R.up(Key::Num3);
  R.settle(2);
  check(button() == -1, "Finder: let go, it goes");
  R.tap(Key::Num3);
  check(open(), "Finder: once more, its tools");
  shut();

  // one the page never heard of
  R.settle(5);
  const std::string before = p.text(map);
  R.tap(Key::F16);
  R.settle(.1);
  check(button() == 10 && pill() == "Button 7" && !open() && p.text(map) == "10=key.F16", "Finder: an unknown one is known by one press: " + pill() + ", " + p.text(map));
  R.shot("finder-learned");
  R.tap(Key::F16);
  R.settle(.1);
  check(open() && R.layer("It is another one in the picture…"), "Finder: and has its tools at the second, with a way to say it is another one");
  shut();
  R.settle(5);
  // presses that no place is left for: named by what they send
  for (Key k : {Key::F17, Key::F18, Key::F19, Key::F15}) R.tap(k);
  R.tap(Key::F14);
  R.settle(.1);
  check(button() == -1 && pill().find("F14") != std::string::npos && !open(), "Finder: more buttons than the picture has: " + pill());
  p.set(map, frame::Json(std::string()));
  R.settle(5);

  // rows and dragging
  const std::string line = log();
  SkPoint a = row(2);
  R.at(PointerEvent::Move, a.x(), a.y());
  R.shot("finder-hover");
  R.hit(a.x(), a.y());
  check(open() && log() == line && button() == -1, "Finder: a click on a row opens its tools at once and is no press");
  shut();
  auto* tray = R.layer("Tools to drag");
  SkRect plate = frame::toolPlate(tray, T::Scissors);
  plate.offset(tray->winRect().left(), tray->winRect().top());
  a = spot(1 + 2);
  R.drag(plate.centerX(), plate.centerY(), a.x(), a.y());
  R.settle(.1);
  check(p.text(kSet).find("key.0=scissors") != std::string::npos && log() == line && button() == -1, "Finder: a tool dropped on the picture lands, and is no press: " + p.text(kSet));
  const SkPoint b = spot(4);
  R.press(a.x(), a.y());
  check(button() == 0, "Finder: pressed on a button with a tool it is the left button");
  for (int i = 1; i <= 6; ++i) R.at(PointerEvent::Move, a.x() + (b.x() - a.x()) * (float)i / 6, a.y() + (b.y() - a.y()) * (float)i / 6);
  check(button() == -1, "Finder: until it pulls the tool off");
  R.at(PointerEvent::Up, b.x(), b.y());
  R.settle(.1);
  check(p.text(kSet).find("key.1=scissors") != std::string::npos && log() == line && !open(), "Finder: that moved the tool and was no press: " + p.text(kSet));

  // keys lost while a button is down
  R.at(PointerEvent::Move, square.x(), square.y());
  R.down(Key::Num5);
  R.app->keysLost();
  R.settle(2);
  check(button() == -1, "Finder: a button whose release never comes doesn't stay lit");

  // nothing is painted while nothing changes, and a press paints its own part only
  R.settle(5);
  uint64_t drawn = R.app->ui().stats().framesDrawn;
  R.settle(1.5);
  check(R.app->ui().stats().framesDrawn == drawn, "Finder: nothing is painted while nothing changes: " + std::to_string(R.app->ui().stats().framesDrawn - drawn));
  down(square, 2);
  R.settle(.3);
  drawn = R.app->ui().stats().framesDrawn;
  R.settle(2);
  check(R.app->ui().stats().framesDrawn == drawn, "Finder: nor while a button is held: " + std::to_string(R.app->ui().stats().framesDrawn - drawn));
  up(square, 2);
  R.settle(2);
  check(R.app->ui().stats().framesDrawn - drawn < 20, "Finder: one short fade at its end: " + std::to_string(R.app->ui().stats().framesDrawn - drawn));
  // five long ones in the line
  for (int k : {1, 2, 0, 2, 100 + (int)Key::Num1}) R.hit(square.x(), square.y(), k);
  R.shot("finder-presses");
  R.settle(5);

  // on every mouse there is room for the square, beside no row; and the longest name stays in the picture
  { std::string bad;
    R.host.plugged = {{0x1234, 0x5679, "USB Optical Mouse"}};
    p.set("mouse.find.12345679", frame::Json(std::string("e9")));
    R.settle(2.5);
    for (const mice::Model& m : mice::models()) {
      p.set("mouse.find.12345679", frame::Json(std::string(m.id)));
      R.settle(.1);
      ui::View* v = view();
      const SkRect q = frame::mouseSquare(v);
      bool ok = q.width() > 120 && q.height() >= 55.5f && v->bounds().height() <= 310 && q.bottom() <= v->bounds().height();
      for (int i = 0; i < (int)m.buttons.size(); ++i) {
        const SkRect a1 = frame::mouseRow(v, i);
        ok = ok && !SkRect::Intersects(a1, q);
        for (int k = 0; k < i; ++k) ok = ok && !SkRect::Intersects(a1, frame::mouseRow(v, k));
      }
      if (!ok) bad += std::string(" ") + m.id;
    }
    check(bad.empty(), "Finder: every mouse has the square under its rows, over none of them" + bad);
    for (const char* id : {"naga", "naga-left", "generic-3", "generic-8", "mx-master-4"}) {
      p.set("mouse.find.12345679", frame::Json(std::string(id)));
      R.settle(.2);
      const SkPoint q = in(frame::mouseSquare(view()));
      R.hit(q.x(), q.y(), 1);
      R.shot(std::string("finder-") + id);
      R.settle(2);
    } }

  // the light theme, and small and big
  R.host.plugged = {{0x04f3, 0x026f, "2.4G Wireless mouse"}};
  p.set("look.theme", frame::Json(std::string("light")));
  R.settle(2.5);
  R.hit(square.x(), square.y(), 2);
  R.shot("finder-light");
  p.set("look.theme", frame::Json(std::string("dark")));
  for (double z : {0.5, 0.75, 1.5, 2.0}) {
    p.set("look.zoom", frame::Json(z));
    R.settle(5);
    const SkPoint q = in(frame::mouseSquare(view()));
    const float k = R.app->ui().zoom();
    R.settle(.1);
    R.hit(q.x() * k, q.y() * k, 2);
    check(pill() == "Wheel, pressed: Glue", "Finder: at " + std::to_string((int)(z * 100)) + " %");
    R.shot("finder-size-" + std::to_string((int)(z * 100)));
  }
  p.reset("look.zoom");
  p.reset("look.theme");
  give(R, "");
  R.settle(.3);
  for (auto* l : R.app->ui().layers()) if (R.find(l, "Mouse tools…: the page")) { R.app->ui().closeLayer(l); break; }
  R.settle();
}
// ============================================================================================ every tool on every trigger

using MT = ui::MouseTrigger;
using PTool = ui::PianoRoll::Tool;

struct Trig {
  const char* set;  // as in the setting
  uint32_t mods;
  int button;
  Key sends;        // a button of the mouse that sends this key
  Key hold;         // held with the left button
  const char* name;
};
const Trig kLeft{"", 0, 0, Key::Unknown, Key::Unknown, "left"};
const std::vector<Trig>& trigs() {
  static const std::vector<Trig> v{{"mod+left", kPrimary, 0, Key::Unknown, Key::Unknown, "Cmd/Ctrl + click"},
                                   {"shift+middle", kShift, 2, Key::Unknown, Key::Unknown, "Shift + middle"},
                                   {"middle", 0, 2, Key::Unknown, Key::Unknown, "middle"},
                                   {"b4", 0, 3, Key::Unknown, Key::Unknown, "side button"},
                                   {"key.F13", 0, 0, Key::F13, Key::Unknown, "mouse button that sends F13"},
                                   {"hold.Z", 0, 0, Key::Unknown, Key::Z, "hold Z"}};
  return v;
}

// the press it is without a tool on it: a hold key leaves the left button what it is, a button that sends a key is a side button
Trig without(const Trig& t) { return t.hold != Key::Unknown ? kLeft : t.sends != Key::Unknown ? Trig{"", 0, 2, Key::Unknown, Key::Unknown, ""} : t; }

struct Mid { T tool = T::Menu; bool lit = false, scrub = false; std::string hear; };

// one press along a path, as the platforms send it: every key that goes down comes up again
Mid gesture(Rig& R, const Trig& t, const std::vector<SkPoint>& path) {
  Mid m;
  auto send = [&](PointerEvent::Kind k, SkPoint p) {
    PointerEvent e{k, p.x(), p.y(), k == PointerEvent::Move ? 0 : t.button, 1, t.mods};
    if (k == PointerEvent::Down) e.held = 1 << t.button;
    R.app->pointer(e);
    R.frame();
  };
  send(PointerEvent::Move, path[0]);
  if (t.mods) R.app->modifiers(t.mods);
  if (t.hold != Key::Unknown) R.down(t.hold);
  if (t.sends != Key::Unknown) R.down(t.sends, t.mods);
  else send(PointerEvent::Down, path[0]);
  for (size_t i = 1; i < path.size(); ++i)
    for (int k = 1; k <= 6; ++k) {
      const SkPoint a = path[i - 1], b = path[i];
      send(PointerEvent::Move, {a.x() + (b.x() - a.x()) * (float)k / 6, a.y() + (b.y() - a.y()) * (float)k / 6});
      if (i == 1 && k == 3) m = {R.A->toolNow(), R.A->moreLit() == 0, R.A->scrubbing().on, R.S->hearClip};
    }
  if (path.size() == 1) m = {R.A->toolNow(), R.A->moreLit() == 0, R.A->scrubbing().on, R.S->hearClip};
  if (t.sends != Key::Unknown) R.up(t.sends, t.mods);
  else send(PointerEvent::Up, path.back());
  if (t.hold != Key::Unknown) R.up(t.hold);
  if (t.mods) R.app->modifiers(0);
  R.settle(.05);
  return m;
}

std::string noIds(std::string s) {  // new clips get ids of their own
  for (const char* k : {"\"id\":\"", "\"buf\":\"", "\"t0\":", "\"at\":"})
    for (size_t p = 0; (p = s.find(k, p)) != std::string::npos;) {
      p += std::string(k).size();
      const size_t e = k[1] == 'i' || k[1] == 'b' ? s.find('"', p) : s.find_first_of(",}", p);
      s.erase(p, e - p);
    }
  for (size_t p = 0; (p = s.find(",\"cd\":{", p)) != std::string::npos;) {  // what an editor in the clip worked out by itself, when it was ready
    size_t e = p + 6;
    for (int deep = 0; e < s.size(); ++e) if (s[e] == '{') ++deep; else if (s[e] == '}' && --deep == 0) break;
    s.erase(p, e + 1 - p);
  }
  return s;
}
std::string tracksSay(Rig& R) {
  auto& pick = R.A->box()->picked();
  size_t dots = 0, notes = 0;
  for (auto& d : pick.dots) dots += d.second.size();
  for (auto& d : pick.notes) notes += d.second.size();
  char b[200];
  std::snprintf(b, sizeof b, " sel %d range %.3f-%.3f dots %d notes %d", (int)R.A->sel.size(), R.A->range.on() ? R.A->range.a : 0, R.A->range.on() ? R.A->range.b : 0, (int)dots, (int)notes);
  return noIds(R.song()) + b;
}
std::string viewSays(Rig& R) {
  char b[80];
  std::snprintf(b, sizeof b, "%.3f %.2f", R.A->view().x0, (double)R.A->view().y0);
  return b;
}
std::string notesSay(Rig& R) {
  ui::PianoRoll* P = R.A->pianoRoll();
  std::string s;
  char b[80];
  for (size_t i = 0; i < P->notes.size(); ++i) {
    std::snprintf(b, sizeof b, "%.3f/%.3f/%d/%d%s ", P->notes[i].s, P->notes[i].l, (int)P->notes[i].p, (int)P->notes[i].m, i < P->sel.size() && P->sel[i] ? "*" : "");
    s += b;
  }
  return s;
}

void laneOn(Rig& R) {
  R.S->showLane(0, "p:t:t1:vol", true);
  auto& p = R.S->pauto["t:t1:vol"];
  p.clear();
  for (auto [b, v] : {std::pair{2.0, 0.5}, {4.0, 0.6}, {6.0, 0.4}, {12.0, 0.7}}) { song::Pt q; q.b = b; q.v = v; p.push_back(q); }
  R.A->edited(false);
  R.settle(.1);
}

void testMatrix(Rig& R, bool onlyInClip = false) {
  ui::ArrangeScreen* A = R.A;
  enum Place { Clip, Ground, Lane, InClip, Places };
  static const char* placeName[] = {"a clip", "empty ground", "an automation lane", "an audio clip with an editor open in it"};
  auto ready = [&](Place w) {
    A->setRange({});
    R.fresh();
    if (w == Lane) laneOn(R);
    if (w == InClip) { A->toolGesture(0, "c1", {}, {}, 0, 1); R.settle(.1); }
    A->setTool(T::Pointer);
  };
  auto path = [&](Place w, T tool) -> std::vector<SkPoint> {
    const bool click = tool == T::Scissors || tool == T::Glue || tool == T::Eraser || tool == T::Mute;
    if (w == Lane) {
      const float t = A->timeline()->winRect().top() + A->laneTop(0, 0) - A->view().y0, h = A->view().laneH;
      if (tool == T::Lasso) return {{R.x(3), t + 4}, {R.x(7), t + 4}, {R.x(7), t + h - 4}, {R.x(3), t + h - 4}, {R.x(3), t + 5}};
      return {{R.x(3), t + 6}, {R.x(7), t + h - 6}};
    }
    if (w == Ground) {
      if (tool == T::Lasso) return {{R.x(2), R.y(2, .4f)}, {R.x(2), R.y(1, .05f)}, {R.x(11), R.y(1, .05f)}, {R.x(11), R.y(2, .4f)}, {R.x(2), R.y(2, .4f)}};
      if (tool == T::Scissors) return {{R.x(18), R.y(2)}, {R.x(18), R.y(3)}};
      return {{R.x(14), R.y(2)}, {R.x(27), R.y(tool == T::Pencil ? 2 : 3)}};
    }
    if (click) return {{R.x(5), R.y(0)}};
    if (tool == T::Lasso) return {{R.x(3), R.y(0)}, {R.x(11), R.y(0)}, {R.x(11), R.y(2, .2f)}, {R.x(3), R.y(2, .2f)}, {R.x(3), R.y(0)}};
    if (tool == T::Pencil) return {{R.x(3), R.y(0)}, {R.x(20), R.y(0)}};
    return {{R.x(3), R.y(0)}, {R.x(6), R.y(tool == T::Marquee ? 1 : 0)}};
  };
  // what counts: the song, what is picked, what is heard
  auto said = [&](const Mid& m, bool joins = false) {
    if (joins) R.until([&] { return R.S->tracks[0].clips.size() == 1; }, 10);  // two recordings are joined in the background
    return tracksSay(R) + (m.scrub ? " scrubs" : "") + (m.hear.empty() ? "" : " hears " + m.hear);
  };
  auto lanes = [](T t) { return t == T::Pointer || t == T::Marquee || t == T::Lasso || t == T::Listen; };
  auto clipsOnly = [](T t) { return t == T::Eraser || t == T::Mute || t == T::Glue || t == T::Fade; };
  int cases = 0;
  for (int w = onlyInClip ? InClip : Clip; w < Places; ++w) {
    std::string bad, idle;
    for (T tool : ui::moreToolChoices()) {
      const std::string name = ui::toolInfo(tool).name;
      // the same press of the left button with that tool. In an open editor: as if it was not there, but the Pointer is that editor's own
      const Place as = w == InClip && tool != T::Pointer ? Clip : (Place)w;
      ready(as);
      if (w == InClip) A->select({"c1"}, false);  // as an editor that opens does
      give(R, "");
      const std::string before = tracksSay(R);
      A->setTool(tool);
      std::string start = viewSays(R);
      const std::string left = said(gesture(R, kLeft, path(as, tool)), as == Clip && tool == T::Glue);
      bool pans = viewSays(R) != start;  // where it stops hangs on the speed of the hand
      const bool acts = w == Lane ? lanes(tool) : w == Ground ? !clipsOnly(tool) : as == Clip;
      if (acts && left == before && !pans) idle += " " + name;
      for (const Trig& t : trigs()) {
        ++cases;
        const bool own = t.button > 1 || t.sends != Key::Unknown || t.hold != Key::Unknown, button = own && t.hold == Key::Unknown;
        const bool works = w == Lane ? own && lanes(tool) : w == Ground ? !(button && clipsOnly(tool)) : w == InClip ? own : true;
        std::string want = left;
        bool moves = pans;
        if (!works) {  // it does what this press does without added tools
          ready((Place)w);
          give(R, "");
          start = viewSays(R);
          want = said(gesture(R, without(t), path((Place)w, tool)));
          moves = viewSays(R) != start;
        }
        ready((Place)w);
        give(R, std::string(t.set) + "=" + ui::toolInfo(tool).id);
        const std::string v0 = viewSays(R);
        const Mid m = gesture(R, t, path((Place)w, tool));
        std::string why;
        const std::string got = said(m, works && w != Lane && w != Ground && tool == T::Glue);
        if (got != want) {
          size_t at = 0;
          while (at < got.size() && at < want.size() && got[at] == want[at]) ++at;
          at = at > 20 ? at - 20 : 0;
          why = "something else came of it: " + got.substr(at, 90) + " FOR " + want.substr(std::min(at, want.size()), 90);
        }
        if (works && !m.lit) why += " its button was dark";
        if (works && m.tool != tool) why += " another tool in the hand";
        if ((viewSays(R) != v0) != moves) why += " the view: " + v0 + " -> " + viewSays(R);
        if (button && !works && viewSays(R) == v0) why += " it doesn't drag the view";
        if (A->tool != T::Pointer || A->moreLit() >= 0) why += " it stays in the hand";
        if (!why.empty()) bad += "\n  " + std::string(t.name) + " = " + name + ": " + why;
      }
    }
    check(idle.empty(), std::string("Matrix: on ") + placeName[w] + " every tool of the left button does something" + idle);
    check(bad.empty(), std::string("Matrix: on ") + placeName[w] + " every trigger does with every tool what it should" + bad);
  }
  // the note editor: its window, and the notes inside the clip
  for (bool inClip : {false, true}) {
    if (onlyInClip) break;
    std::string bad;
    for (T tool : ui::moreToolChoices()) {
      const std::string name = ui::toolInfo(tool).name;
      PTool like = PTool::Select;
      const bool has = ui::sameNoteTool(tool, like);
      const bool click = tool == T::Eraser || tool == T::Mute || tool == T::Scissors;
      ui::PianoRoll* P = A->pianoRoll();
      auto open = [&] {
        P->close();
        R.fresh();
        A->select({"m1"}, false);
        A->openPianoRoll("m1");
        P->setHost(inClip);
        R.settle(.2);
        P->focus();
        P->setTool(PTool::Select);
      };
      auto way = [&]() -> std::vector<SkPoint> {
        ui::PrCanvas* C = P->canvas();
        const SkRect n = C->noteRect(P->notes[0]), l = C->noteRect(P->notes[2]), o = C->winRect();
        auto at = [&](float x, float y) { return SkPoint{o.left() + x, o.top() + y}; };
        if (click) return {at(n.centerX(), n.centerY())};
        const float beat = l.width();  // the last note is one long; the clip goes on for two more
        if (tool == T::Pencil) return {at(l.right() + beat * .3f, n.centerY()), at(l.right() + beat * 1.3f, n.centerY())};
        return {at(l.right() + beat, n.centerY()), at(n.centerX(), l.top() + 1)};
      };
      open();
      give(R, "");
      const std::string before = notesSay(R);
      P->setTool(like);
      gesture(R, kLeft, way());
      const std::string left = notesSay(R);
      if (has && tool != T::Listen && left == before) bad += "\n  " + name + " does nothing on the left button";
      for (const Trig& t : trigs()) {
        ++cases;
        std::string want = left;
        double x0 = 0;
        if (!has) {
          open();
          give(R, "");
          if (t.sends == Key::Unknown) gesture(R, without(t), way());  // a key without a tool there stays a key
          want = notesSay(R);
          x0 = P->canvas()->x0;
        }
        open();
        give(R, std::string(t.set) + "=" + ui::toolInfo(tool).id);
        const double was = P->canvas()->x0;
        gesture(R, t, way());
        std::string why;
        if (notesSay(R) != want) why = "something else came of it: " + notesSay(R) + "for " + want;
        if (has ? P->canvas()->x0 != was : std::fabs(P->canvas()->x0 - x0) > 1e-6) why += " the view moved wrong";
        if (P->tool != PTool::Select || P->addedHeld >= 0 || P->addedDown >= 0 || A->moreLit() >= 0) why += " it stays in the hand";
        if (!why.empty()) bad += "\n  " + std::string(t.name) + " = " + name + ": " + why;
      }
    }
    check(bad.empty(), std::string("Matrix: in the note editor") + (inClip ? " inside the clip" : "'s window") + " every trigger does with every tool what it should" + bad);
    A->pianoRoll()->setHost(false);
    A->pianoRoll()->close();
  }
  std::printf("  %d cases\n", cases);
  give(R, "");
}

// ============================================================================================ a key that is held

void testHold(Rig& R) {
  ui::ArrangeScreen* A = R.A;
  auto& cmds = R.app->frame().cmds;
  auto lit = [&](const char* why) { check(A->moreLit() >= 0 && A->tool == T::Pointer, std::string("Hold: ") + why); };
  auto dark = [&](const std::string& why) { check(A->moreLit() < 0 && A->toolShown() == T::Pointer && A->toolNow() == T::Pointer && A->tool == T::Pointer, "Hold: " + why); };
  std::vector<std::string> ran;
  auto wasKey = cmds.onKey;
  cmds.onKey = [&](const frame::CommandDef& c) { ran.push_back(c.id); return wasKey ? wasKey(c) : false; };
  auto start = [&](const std::string& tools) {
    R.fresh();
    give(R, tools);
    ran.clear();
    R.at(PointerEvent::Move, R.x(2), R.y(0));
  };
  auto downAt = [&](double b, int t) { PointerEvent e{PointerEvent::Down, R.x(b), R.y(t), 0, 1, 0}; e.held = 1; R.app->pointer(e); R.frame(); };
  auto upAt = [&](double b, int t) { R.app->pointer({PointerEvent::Up, R.x(b), R.y(t), 0, 1, 0}); R.frame(); };

  start("hold.Z=eraser");
  const std::string was = R.song();
  const Cursor shape = R.app->ui().cursorNow();
  R.down(Key::Z);
  lit("the key goes down: its button lights at once, the left tool stays the Pointer");
  check(A->toolShown() == T::Eraser, "Hold: and a press would erase");
  R.shot("bar-hold");
  check(R.app->ui().cursorNow() != shape, "Hold: and so does the pointer's shape, without a move of the mouse");
  R.up(Key::Z);
  dark("the key comes up: the Pointer is back at once");
  check(R.app->ui().cursorNow() == shape, "Hold: and its shape");
  R.settle(1);
  check(ran.empty() && R.song() == was, "Hold: a tap does nothing, whatever the key was for");
  for (double wait : {0.0, 0.2, 0.7, 3.0}) {  // no timing: however long it is held
    R.down(Key::Z);
    R.settle(wait);
    R.up(Key::Z);
    if (A->tool != T::Pointer || A->moreLit() >= 0) check(false, "Hold: after " + std::to_string(wait) + " s the Pointer is back");
  }
  // key, press, key up, mouse up: the press ends with the tool it began with
  R.down(Key::Z);
  R.at(PointerEvent::Move, R.x(34), R.y(0));
  downAt(34, 0);
  check(!R.clip("c2"), "Hold: a click with the key down erases");
  check(A->toolNow() == T::Eraser, "Hold: the tool is in the hand");
  R.up(Key::Z);
  check(A->toolNow() == T::Eraser, "Hold: the key goes up first, the press keeps its tool");
  upAt(34, 0);
  dark("then the mouse: the Pointer is back");
  R.tap(Key::Z, kPrimary);
  check(R.clip("c2") != nullptr, "Hold: Cmd/Ctrl+Z is still Undo");
  ran.clear();
  // a drag that goes on after the key went up
  start("hold.Z=marquee");
  R.down(Key::Z);
  downAt(2, 0);
  R.at(PointerEvent::Move, R.x(4), R.y(0));
  R.up(Key::Z);
  R.at(PointerEvent::Move, R.x(6), R.y(0));
  upAt(6, 0);
  check(A->range.on() && same(A->range.b, 6, .3) && same(R.clip("c1")->start, 0), "Hold: a drag goes on to its end after the key went up");
  dark("and the Pointer is back");
  // repeats
  start("hold.Z=eraser");
  R.down(Key::Z);
  for (int i = 0; i < 5; ++i) R.down(Key::Z, 0, true);
  lit("the key's repeats change nothing");
  R.up(Key::Z);
  dark("and one release ends it");
  check(ran.empty(), "Hold: no command ran" + (ran.empty() ? "" : ": " + ran[0]));
  // two keys
  start("hold.Z=eraser;hold.X=mute");
  R.down(Key::Z);
  R.down(Key::X);
  check(A->toolShown() == T::Mute, "Hold: of two keys the last one counts");
  R.up(Key::X);
  check(A->toolShown() == T::Eraser, "Hold: its release falls back to the one still held");
  R.down(Key::X);
  R.up(Key::Z);
  check(A->toolShown() == T::Mute, "Hold: the first one up, the second one stays");
  R.up(Key::X);
  dark("both up");
  // a release that never comes
  R.down(Key::Z);
  R.down(Key::Z);
  lit("down twice without a release is one fresh press");
  R.up(Key::Z);
  dark("and one release ends that too");
  R.down(Key::Z);
  R.app->keysLost();
  dark("another program takes the keyboard: the Pointer is back");
  R.up(Key::Z);
  R.down(Key::Z);
  lit("and the key works again");
  R.up(Key::Z);
  dark("up again");
  // ... in the middle of a drag
  start("hold.Z=marquee");
  R.down(Key::Z);
  downAt(2, 0);
  R.at(PointerEvent::Move, R.x(5), R.y(0));
  R.app->keysLost();
  dark("the keyboard is lost during a drag: the drag ends there, the Pointer is back");
  check(A->range.on() && same(A->range.b, 5, .3), "Hold: and what was drawn stays");
  R.at(PointerEvent::Move, R.x(7), R.y(0));
  check(same(A->range.b, 5, .3), "Hold: the mouse without its button draws no more");
  R.up(Key::Z);
  // a release of the mouse that never comes
  start("middle=eraser");
  R.app->pointer({PointerEvent::Down, R.x(34), R.y(0), 2, 1, 0});
  R.frame();
  check(!R.clip("c2") && A->toolNow() == T::Eraser, "Lost mouse-up: the middle button erased and is still down");
  downAt(2, 0);
  check(A->toolNow() == T::Pointer, "Lost mouse-up: the next press is the left tool's");
  upAt(2, 0);
  dark("after a lost mouse-up everything is as before");
  check(A->sel.count("c1") && R.clip("c1"), "Lost mouse-up: and it picks the clip");
  // Command goes down while the key is held: on a Mac the key's release may not come
  start("hold.Z=eraser");
  R.down(Key::Z);
  R.app->modifiers(kCmd);
  dark("Command goes down while the key is held: the hold is over");
  R.app->modifiers(0);
  dark("and stays over when it goes up");
  R.down(Key::Z, 0, true);
  dark("a repeat doesn't bring it back");
  check(ran.empty(), "Hold: nor does it run the key's command");
  R.up(Key::Z);
  R.down(Key::Z);
  lit("the next press does");
  R.up(Key::Z);
  // Shift beside it is the tool's own, and the release is known by its place
  R.app->key({true, false, Key::Z, 0, 37});
  R.app->modifiers(kShift);
  R.app->key({false, false, Key::Unknown, kShift, 37});
  R.app->modifiers(0);
  R.frame();
  dark("a release that comes as another sign ends it: its place says which key it was");
  // a menu opens during the hold
  R.down(Key::Z);
  R.app->frame().cmds.run("tool.more");
  R.settle(.1);
  check(A->moreLit() < 0, "Hold: a window opens: " + std::string("the hold is over"));
  R.up(Key::Z);
  for (auto* l : R.app->ui().layers()) if (R.find(l, "Mouse tools…: the page")) { R.app->ui().closeLayer(l); break; }
  R.settle(.2);
  dark("and closed again");
  R.down(Key::Z);
  ui::openMenu(R.app->ui(), {{"One", [] {}}, {"Two", [] {}}}, {300, 300});
  R.frame();
  dark("a menu opens: the hold is over");
  R.up(Key::Z);
  R.down(Key::Z);
  dark("and in an open menu the key takes no tool");
  R.up(Key::Z);
  R.tap(Key::Escape);
  R.settle(.1);
  // typing
  auto* field = static_cast<ui::TextField*>(R.app->ui().openLayer(std::make_unique<ui::TextField>(), {300, 300}, false, false));
  R.settle(.1);
  R.app->ui().focus(field);
  R.down(Key::Z);
  R.app->text({"z"});
  R.up(Key::Z);
  check(field->value() == "z", "Hold: in a text field the key is a letter: \"" + field->value() + "\"");
  dark("and no tool");
  R.app->ui().closeLayer(field);
  R.settle(.1);
  // in the arrangement the letter is nobody's text
  A->focus();
  R.down(Key::Z);
  R.app->text({"z"});
  R.up(Key::Z);
  ran.clear();
  // away from the tracks, over the bar: the tool is in the hand, and the press there keeps its job
  R.at(PointerEvent::Move, 400, 12);
  R.down(Key::Z);
  lit("it works wherever the pointer is");
  R.at(PointerEvent::Move, R.x(34), R.y(0));
  downAt(34, 0);
  upAt(34, 0);
  R.up(Key::Z);
  check(!R.clip("c2"), "Hold: and then on the clip it is moved to");
  // the ruler keeps its job
  start("hold.Z=eraser");
  { const float y = A->timeline()->winRect().top() - 6;
    const std::string s0 = R.song();
    R.down(Key::Z);
    R.hit(R.x(10), y);
    R.up(Key::Z);
    check(R.song() == s0, "Hold: the ruler keeps its job"); }
  // it takes the key's command away only while the tool is on it
  start("");
  const frame::CommandDef* c = cmds.keyed("arrange", Key::Z, 0);
  check(c && c->id == "view.zoomSel" && !cmds.keyText("view.zoomSel").empty(), "Hold: Z is a command's key without it");
  give(R, "hold.Z=eraser");
  check(cmds.keyText("view.zoomSel").empty(), "Hold: with a tool on Z no menu and no tooltip promises Z for that command: " + cmds.keyText("view.zoomSel"));
  give(R, "");
  R.down(Key::Z);
  check(A->zoomKey, "Hold: the tool is gone, Z is the magnifying glass again");
  R.app->keysLost();
  check(!A->zoomKey, "Hold: and that one doesn't stick either when the keyboard is lost");
  R.up(Key::Z);
  // the middle button is not taken by a zoom key that hung
  give(R, "middle=lasso");
  R.down(Key::Z);
  const std::vector<SkPoint> around{{R.x(2), R.y(2, .4f)}, {R.x(2), R.y(1, .05f)}, {R.x(11), R.y(1, .05f)}, {R.x(11), R.y(2, .4f)}, {R.x(2), R.y(2, .4f)}};
  auto picks = [&] { size_t n = 0; for (auto& k : A->box()->picked().notes) n += k.second.size(); return n; };
  const Mid m = gesture(R, trigs()[2], around);
  R.up(Key::Z);
  check(m.tool == T::Lasso && picks() == 3, "Middle: the Lasso works even while the zoom key is down");
  // a second lasso over the first one: a selection doesn't catch it
  const std::string s1 = R.song();
  const Mid m2 = gesture(R, trigs()[2], {{R.x(5), R.y(1, .2f)}, {R.x(11), R.y(1, .2f)}, {R.x(11), R.y(2, .2f)}, {R.x(5), R.y(2, .2f)}, {R.x(5), R.y(1, .2f)}});
  check(m2.tool == T::Lasso && R.song() == s1, "Middle: a second Lasso that begins in the first one's selection lassoes, it moves nothing");
  // modifiers without a move of the mouse
  give(R, "mod+left=scissors");
  R.at(PointerEvent::Move, R.x(3), R.y(0));
  R.app->modifiers(kPrimary);
  check(A->toolShown() == T::Scissors, "Modifiers: the bar follows the key without a move of the mouse, in the tracks");
  R.app->modifiers(0);
  check(A->toolShown() == T::Pointer, "Modifiers: and back");
  A->openPianoRoll("m1");
  R.settle();
  ui::PianoRoll* P = A->pianoRoll();
  P->focus();
  { const SkRect w = P->canvas()->winRect();
    R.at(PointerEvent::Move, w.centerX(), w.centerY());
    R.app->modifiers(kPrimary);
    check(A->moreLit() == 0 && P->addedHeld == (int)PTool::Slice, "Modifiers: the same in the note editor");
    R.app->modifiers(0);
    check(A->moreLit() < 0 && P->addedHeld < 0, "Modifiers: and back there");
    give(R, "hold.Z=eraser");
    R.at(PointerEvent::Move, w.centerX(), w.centerY());
    R.down(Key::Z);
    check(P->addedHeld == (int)PTool::Erase && A->moreLit() == 0, "Hold: in the note editor the tool shows at once");
    const SkRect r = P->canvas()->noteRect(P->notes[0]);
    const size_t n = P->notes.size();
    R.hit(w.left() + r.centerX(), w.top() + r.centerY());
    R.up(Key::Z);
    check(P->notes.size() == n - 1 && P->tool == PTool::Select && P->addedHeld < 0, "Hold: it erases a note there, then the Select tool is back");
    // the Lasso on a button of its own draws its box from a note too
    give(R, "middle=lasso");
    const std::string s0 = notesSay(R);
    const SkRect a = P->canvas()->noteRect(P->notes[0]), b = P->canvas()->noteRect(P->notes[1]);
    std::vector<double> at0;
    for (auto& k : P->notes) at0.push_back(k.s);
    gesture(R, trigs()[2], {{w.left() + a.centerX(), w.top() + a.centerY()}, {w.left() + b.centerX(), w.top() + b.centerY()}});
    bool still = P->notes.size() == at0.size();
    for (size_t i = 0; still && i < at0.size(); ++i) still = same(P->notes[i].s, at0[i]);
    check(still && P->selCount() == 2, "Middle: the Lasso in the note editor begins on a note and takes the notes in its box, it moves none: " + notesSay(R)); }
  P->close();
  cmds.onKey = wasKey;
  give(R, "");
}

// ============================================================================================ the Fade tool

void testFade(Rig& R) {
  ui::ArrangeScreen* A = R.A;
  for (const Trig& t : trigs()) {
    R.fresh();
    give(R, std::string(t.set) + "=fade");
    gesture(R, t, {{R.x(3), R.y(0)}, {R.x(2), R.y(0)}});
    const song::Clip* c = R.clip("c1");
    check(c && c->fi > 0, std::string("Fade: ") + t.name + " draws a fade on an audio clip");
    R.fresh();
    give(R, std::string(t.set) + "=fade");
    const std::string s0 = R.song();
    gesture(R, t, {{R.x(6), R.y(1)}, {R.x(5), R.y(1)}});
    check(R.song() == s0 && R.layer("Fades are for audio clips"), std::string("Fade: ") + t.name + " on a clip with notes says why nothing happens");
    for (int i = 0; i < 40 && R.layer("Fades are for audio clips"); ++i) R.settle(.5);
  }
  // the command's own key still lends it (tap = switch, held = lend)
  R.fresh();
  give(R, "");
  R.app->frame().cmds.ownKey("tool.fade", Key::J, 0);
  R.at(PointerEvent::Move, R.x(3), R.y(0));
  R.down(Key::J);
  check(A->tool == T::Fade, "Fade: the command's own key gives the tool");
  R.drag(R.x(3), R.y(0), R.x(2), R.y(0));
  R.up(Key::J);
  check(R.clip("c1")->fi > 0 && A->tool == T::Pointer, "Fade: used while it is held, then the Pointer is back");
  R.down(Key::J);
  R.app->keysLost();
  check(A->tool == T::Pointer, "Fade: the keyboard is lost while it is held: the Pointer is back");
  R.up(Key::J);
  R.down(Key::J);
  R.app->modifiers(kCmd);
  R.app->modifiers(0);
  R.up(Key::J);
  R.settle(.1);
  check(A->tool == T::Fade || A->tool == T::Pointer, "Fade: Command during the hold leaves no half state");
  A->setTool(T::Pointer);
  R.app->frame().cmds.resetKey("tool.fade");
}

// ============================================================================================ the lists of tools

void testLists(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  give(R, "hold.Z=eraser;shift+middle=eraser;middle=lasso;alt+left=marquee");
  auto row = [](std::vector<ui::MenuItem>& v, const std::string& n) -> ui::MenuItem* { for (auto& m : v) if (m.label == n) return &m; return nullptr; };
  std::vector<ui::MenuItem> l, r;
  A->toolItems(l, false);
  A->toolItems(r, true);
  check(row(l, "Pointer") && row(l, "Pointer")->main && row(l, "Pointer")->checked && row(l, "Pointer")->side, "Lists: the Pointer is the main tool of the left button, with its check mark and its chip");
  check(row(l, "Eraser") && !row(l, "Eraser")->main && !row(l, "Eraser")->checked && row(l, "Eraser")->side && row(l, "Eraser")->shortcut == "=tool.eraser", "Lists: the Eraser shows where it sits, and is not the main one");
  check(A->placesOf(T::Eraser).size() == 2 && A->placesOf(T::Pointer).size() == 1 && A->placesOf(T::Scissors).empty() && !row(l, "Scissors")->side, "Lists: every place of a tool, and none for one that has none");
  int mains = 0;
  for (auto& m : l) mains += m.main;
  check(mains == 1, "Lists: one main tool");
  check(row(r, "Menu") && row(r, "Menu")->main, "Lists: in the right button's menu the right button's tool is the main one");
  R.at(PointerEvent::Move, 5, 5);
  ui::View* b = nullptr;
  for (auto& c : A->barControls()) if (c.id == "top.toolLeft") b = c.view;
  if (b) { const SkRect q = b->winRect(); R.hit(q.centerX(), q.centerY()); }
  R.settle(.3);
  check(R.layer("Eraser") != nullptr, "Lists: the menu of the left tool is open");
  R.shot("menu-left");
  R.tap(Key::Escape);
  R.settle(.1);
  std::vector<ui::MenuItem> all;
  A->toolItems(all, true);
  ui::openMenu(R.app->ui(), std::move(all), {700, 60});
  R.settle(.3);
  R.shot("menu-right");
  R.tap(Key::Escape);
  R.settle(.1);
  A->setTool(T::Eraser);
  R.at(PointerEvent::Move, 5, 5);
  if (b) { const SkRect q = b->winRect(); R.hit(q.centerX(), q.centerY()); }
  R.settle(.3);
  R.shot("menu-left-eraser");
  R.tap(Key::Escape);
  A->setTool(T::Pointer);
  R.settle(.1);
  give(R, "");
}

// ============================================================================================ from the old keys to the new ones

void testMove(const std::string& dir) {
  {
    Rig R(dir);
    auto& p = R.app->frame().prefs;
    check(p.flag("arrange.holdKeys"), "Move: done once, also for a new user");
    check(R.A->moreTools().empty(), "Move: a new user gets no added tools");
    std::string why;
    check(workshop::setKey("tool.eraser", "Z", &why) && workshop::setKey("tool.fade", "Shift+J", &why) && workshop::setKey("tool.glue", "F5", &why), "Move: keys of before");
    p.set("arrange.holdKeys", frame::Json(false));
    p.set(kSet, frame::Json(std::string("middle=lasso")));
  }
  {
    Rig R(dir);
    auto& p = R.app->frame().prefs;
    check(p.text(kSet) == "middle=lasso;hold.F5=glue;hold.Z=eraser", "Move: Z of the Eraser's command is a hold key now: " + p.text(kSet));
    check(workshop::ownKey("tool.eraser").empty(), "Move: and off the command");
    check(workshop::ownKey("tool.fade") == "Shift+J", "Move: one with Shift stays a shortcut");
    R.fresh();
    R.at(PointerEvent::Move, R.x(34), R.y(0));
    R.down(Key::Z);
    R.hit(R.x(34), R.y(0));
    R.up(Key::Z);
    check(!R.clip("c2") && R.A->tool == T::Pointer, "Move: it erases while it is held");
    // a command gets the key back when the user gives it one
    std::string why, lost;
    const bool set = workshop::setKey("tool.mute", "Z", &why, &lost);
    check(set && R.A->moreTools().size() == 2 && lost.find("Eraser") != std::string::npos, "Move: a command that is given Z takes it from the tool, and says so: " + lost);
    workshop::resetKeys("");
    p.set(kSet, frame::Json(std::string()));
  }
}
}  // namespace

int main(int argc, char** argv) {
  gOut = "mouse-out";
  std::string only;  // --only matrix, --only page
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--only") only = argv[i + 1];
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
    if (only == "matrix" || only == "inclip") { testMatrix(R, only == "inclip"); std::printf("%s\n", gFails ? "FAILED" : "PASS"); return gFails ? 1 : 0; }
    if (only == "page") { testFinder(R); testPage(R); std::printf("%s\n", gFails ? "FAILED" : "PASS"); return gFails ? 1 : 0; }
    testTracks(R);
    testBar(R);
    testNotes(R);
    testHold(R);
    testFade(R);
    testLists(R);
    testFinder(R);
    testPage(R);
    testMatrix(R);
  }
  testMove(gOut + "/move");
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
