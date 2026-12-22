// Fortuan Native: device extras in the whole app (own presets, track effects on / off, effect and device area menus).
//   fortuan_native_extras_test --out DIR      (exit 0 = every check passed)
// Real pointer events on the app with a song open; what is kept is read back from the song and from a second start.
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
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
