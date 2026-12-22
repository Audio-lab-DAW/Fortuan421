// Fortuan Native: device extras in the whole app (own presets, track effects on / off, effect and device area menus).
//   fortuan_native_extras_test --out DIR      (exit 0 = every check passed)
// Real pointer events on the app with a song open; what is kept is read back from the song and from a second start.
#include <cmath>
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
  size_t icon = 0;  // the bytes of the picture the app last gave the Dock
  std::string iconStart;
  void setAppIcon(const void* png, size_t bytes) override { icon = bytes; iconStart.assign((const char*)png, png ? 4 : 0); }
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
  static constexpr int W = 1500, H = 900;
  App(const std::string& o, const std::string& file) : out(o) {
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

    // ---- Look > Icon follows theme
    {
      auto& P = a.app->frame().prefs;
      const size_t orbit = a.host.icon;
      check(orbit > 1000 && a.host.iconStart == "\x89PNG", "the app's icon is the theme's at the start");
      std::string missing;
      for (auto& id : ui::Theme::ids()) { P.set("look.theme", frame::Json(id)); if (a.host.icon < 1000 || (id != "orbit" && a.host.icon == orbit)) missing += id + " "; }
      check(missing.empty(), "every theme brings its own icon " + missing);
      P.set("look.iconFollows", frame::Json(false));
      check(a.host.icon == 0, "switched off: the app's own icon again");
      P.reset("look.iconFollows");
      P.reset("look.theme");
      check(a.host.icon == orbit, "and back");
    }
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
    a.part(dev::TrackStrip::FxOn);
    Value t = a.song()->value().get("tracks").at(0);
    check(fm::scene::truthy(t.get("fxByp")) && a.fx(0).at(0).get("on").boolean() && !a.fx(0).at(1).get("on").boolean(), "FX off: the track skips its effects, every device keeps its own switch");
    a.part(dev::TrackStrip::FxOn);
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
      press(railButton("inst", "Change:"));
      ui::View* other = nullptr;
      for (auto* c : D->browser()->visibleCards()) if (!other && c->def().type != "saw") other = c;
      press(other);
      const std::string got(a.song()->value().get("tracks").at(0).get("inst").get("preset").str());
      check(D->browser()->instMode() && got != "saw", "Change on an instrument swaps the instrument (" + got + ")");
      a.app->key({true, false, Key::Escape, 0});
      a.settle();
      check(a.song()->value().get("tracks").at(0).get("inst").get("preset").str() == "saw", "Escape brings the instrument back");

      // ---- the Gain fader
      dev::GainFader* g = D->chain()->panel("f1")->gain();
      SkRect r = g->winRect();
      a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
      a.app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
      a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY() + 40});
      a.app->pointer({PointerEvent::Up, r.centerX(), r.centerY() + 40, 0, 1, 0});
      a.settle(0.8);
      const double og = a.param(0, 0, "og").num();
      check(og < -3 && og > -24 && std::abs(og - g->db()) < 0.06, "the Gain fader turns the device down in the song (" + std::to_string(og) + " dB)");
      a.png("device-gain.png");
      a.app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 2, 0});
      a.app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 2, 0});
      a.settle(0.8);
      check(a.param(0, 0, "og").num() == 0, "a double-click is 0 dB");
      check(press(railButton("f1", "Modulators")) && D->modulatorsOpen(), "the modulators button in the rail opens them");
      press(railButton("f1", "Modulators"));
      check(!D->modulatorsOpen(), "and closes them");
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
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
