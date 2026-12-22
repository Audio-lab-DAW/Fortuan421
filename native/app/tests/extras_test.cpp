// Fortuan Native: device extras in the whole app (own presets, track effects on / off, effect and device area menus).
//   fortuan_native_extras_test --out DIR      (exit 0 = every check passed)
// Real pointer events on the app with a song open; what is kept is read back from the song and from a second start.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "scene.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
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
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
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
}  // namespace

int main(int argc, char** argv) {
  std::string out = "extras-out", err;
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[++i];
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
  {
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
    a.deviceMenu(std::string(a.fx(1).at(1).get("id").str()));
    a.pick("Delete");
    check(a.fx(1).size() == 1 && a.fx(1).at(0).get("id").str() == "g1", "Delete takes only that effect");
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle();
    check(a.fx(1).size() == 2, "Undo brings it back");

    // ---- track effects on / off: each device keeps its own switch
    a.app->arrangement()->selectTrack(0);
    a.settle();
    a.part(dev::TrackStrip::FxOn);
    Value t = a.song()->value().get("tracks").at(0);
    check(fm::scene::truthy(t.get("fxByp")) && a.fx(0).at(0).get("on").boolean() && !a.fx(0).at(1).get("on").boolean(), "FX off: the track skips its effects, every device keeps its own switch");
    a.part(dev::TrackStrip::FxOn);
    t = a.song()->value().get("tracks").at(0);
    check(!fm::scene::truthy(t.get("fxByp")) && a.fx(0).at(0).get("on").boolean() && !a.fx(0).at(1).get("on").boolean(), "FX on again: the device that was off stays off");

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
  {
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
  {
    App a(out, file);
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

    check(pinButton(D->chain()->panel("f1")), "every device has a pin button");
    dev::FloatWindow* W = D->floatWindow("ta", "f1");
    a.png("pinned.png");
    check(W && !D->chain()->panel("f1") && D->floats() == 1, "the pin takes the device out of the panel into its own window");
    if (!W) return 1;
    const float dockTop = D->winRect().top();
    check(W->winRect().bottom() <= dockTop + 1, "the window opens over the arrangement, not over the devices");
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
    check(A->engine().lastParams.find("\"ta\"") != std::string::npos, "and is heard at once on that track");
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
    pinButton(D->chain()->panel("f1"));
    a.app->showDevices(false);
    a.settle();
    c = dialAt(D->floatWindow("ta", "f1")->panel(), "freq");
    drag(c, {c.x(), c.y() - 24});
    check(a.param(0, 0, "freq").num() > 850, "with the devices hidden a pinned device still turns");
  }
  // ---- macros: added, linked by moving a knob, turned, followed back, designed, saved
  {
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
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
