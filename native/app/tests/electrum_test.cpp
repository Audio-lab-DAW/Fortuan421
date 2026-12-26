// Fortuan Native: Electrum, the container that melts two instruments, in the whole app with real clicks, heard through 421Thalamus.
//   fortuan_native_electrum_test --out DIR     (exit 0 = every check passed)
// Choosing the instruments and their presets, the main dials, the window of a place (an edit there while another track shows),
// swapping, undo, a song saved and opened again.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/family.h"
#include "devices/melt_places.h"
#include "devices/song_link.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++gFails; }
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }
Value track(const char* id, const Value& inst) {
  return fm::objWith(parse(std::string("{\"id\":\"") + id + "\",\"name\":\"" + id + "\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[]}"),
                     fm::key("inst"), inst);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "electrum-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out + "/state");
  song::useThalamus(argv[0]);
  const auto& cat = dev::Catalog::get();
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1600, H = 1000;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto settle = [&](double s) {
    for (double t = 0; t < s; t += 1 / 60.0) {
      now += 1 / 60.0;
      if (app->arrangement()) app->arrangement()->engine().poll();
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
  };
  auto png = [&](const std::string& n) { settle(0.1); SkPixmap pm; SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
  settle(0.2);
  {
    song::Song s;
    s.openValue(fm::objWith(parse("{\"bpm\":120,\"master\":0}"), fm::key("tracks"),
                            fm::makeArr({track("t1", dev::newInst(*cat.inst("etrum"))), track("t2", dev::newInst(*cat.inst("saw")))})), "Electrum");
    std::string err;
    check(s.save(out + "/electrum.421", err), "the song is saved " + err);
  }
  check(app->openSong(out + "/electrum.421"), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  app->arrangement()->selectTrack(0);
  auto* D = app->devicesDock();
  auto* S = app->arrangement()->song();
  auto& E = app->arrangement()->engine();
  auto ready = [&] { settle(0.7); for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02); };
  ready();
  auto inst = [&] { return S->value().get("tracks").at(0).get("inst"); };
  auto panel = [&] { return D->chain()->panel("inst"); };
  check(panel() && panel()->def().type == "etrum", "Electrum shows in the devices");
  if (!panel()) return 1;
  auto press = [&](SkPoint a, int button = 0, int clicks = 1, uint32_t m = 0) { app->pointer({PointerEvent::Move, a.x(), a.y()}); app->pointer({PointerEvent::Down, a.x(), a.y(), button, clicks, m}); };
  auto drag = [&](SkPoint a, SkPoint b, uint32_t m = 0) {
    press(a, 0, 1, m);
    for (int i = 1; i <= 6; ++i) { app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / 6, a.y() + (b.y() - a.y()) * i / 6, 0, 1, m}); settle(0.02); }
    app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, m});
  };
  auto click = [&](SkPoint a, int button = 0, int clicks = 1) { press(a, button, clicks); app->pointer({PointerEvent::Up, a.x(), a.y(), button, clicks, 0}); };
  auto level = [&] {  // the loudest the track gets in the next half second
    std::vector<std::pair<std::string, song::Meter>> m;
    float peak = 0;
    for (int i = 0; i < 50; ++i) {
      E.poll();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      m.clear();
      if (E.meters(m)) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
    }
    return peak;
  };
  std::function<ui::View*(ui::View*, const std::string&)> under = [&](ui::View* v, const std::string& what) -> ui::View* {
    if (v->hidden()) return nullptr;
    if (v->describe() == what) return v;
    for (auto& k : v->children()) if (auto* f = under(k.get(), what)) return f;
    return nullptr;
  };
  auto find = [&](const std::string& what) -> ui::View* {
    auto ls = app->ui().layers();
    for (size_t i = ls.size(); i-- > 0;) if (auto* f = under(ls[i], what)) return f;
    return under(D, what);
  };
  auto clickOn = [&](const std::string& what) {
    ui::View* v = find(what);
    check(v != nullptr, "'" + what + "' is there");
    if (!v) return;
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    settle(0.1);
  };
  auto button = [&](ui::View* in, const std::string& what) {
    ui::View* v = under(in, what);
    check(v != nullptr, "the button '" + what + "' is there");
    if (v) { const SkRect r = v->winRect(); click({r.centerX(), r.centerY()}); settle(0.1); }
  };
  using namespace fn::dev;
  auto now2 = [&] { return stateOf(inst(), true); };
  auto held = [&](int i) { return inst().get(i ? "b" : "a"); };
  png("electrum.png");
  check(held(0).get("preset").str() == "vfm" && held(1).get("preset").str() == "starl", "a new one holds two instruments");
  check(under(panel(), "Vector FM \xE2\x96\xBE") != nullptr, "the button of A bears its instrument's name");

  // the main dials: named after what they turn, and the instrument inside follows
  const std::string name = melts::dialName(now2(), "a1");
  auto* dl = panel()->dial("a1");
  check(!name.empty() && name != "A first" && dl != nullptr, "A's first dial has the name of what it turns: " + name);
  const auto was = melts::state(now2(), 0);
  panel()->setValue("a1", 90);
  ready();
  check(std::fabs(inst().get("a1").num() - 90) < 1e-9 && !(melts::state(now2(), 0).v == was.v), "turning it turns the instrument in A");
  check(melts::dialValue(now2(), "a1") != "90%", "and it says its own number: " + melts::dialValue(now2(), "a1"));

  // another instrument, from the menu
  clickOn("Vector FM \xE2\x96\xBE");
  png("electrum-menu.png");
  app->ui().closeLayersAbove(nullptr);
  auto pick = [&](std::vector<ui::MenuItem> items, const std::string& what) {
    for (auto& g : items) { if (g.label == what && g.run) { g.run(); return true; } for (auto& k : g.kids) if (k.label == what) { k.run(); return true; } }
    return false;
  };
  auto put = [&](int i) { return [&, i](DeviceState in) { panel()->editPlace(i, in, "preset"); }; };
  int menus = 0;
  for (auto& g : melts::instruments(now2(), 0, put(0))) for (auto& k : g.kids) { ++menus; check(k.label != "Electrum" && k.label != "Sing Synth" && k.label.find("VST3") == std::string::npos, k.label + " may stand in a place"); }
  check(menus > 40, "the menu holds the app's instruments (" + std::to_string(menus) + ")");
  check(pick(melts::instruments(now2(), 0, put(0)), "Saw lead"), "Saw lead is in the menu");
  ready();
  check(held(0).get("preset").str() == "saw" && inst().get("am").at(0).get("k").str() == "cutoff", "it stands in A, and A's first dial turns its cutoff");
  check(pick(melts::presets(now2(), 0, put(0)), "Bright saw lead"), "its presets are in the menu");
  ready();
  check(held(0).get("ipk").str() == "bright" && melts::presetName(now2(), 0) == "Bright saw lead", "and one is taken");
  app->arrangement()->undo();
  ready();
  check(melts::presetName(now2(), 0) != "Bright saw lead", "undo takes it back");

  // its window
  panel()->host()->openPlace(0);
  settle(0.4);
  auto* W1 = D->placeWindow(0);
  check(W1 && W1->panel() && W1->panel()->def().type == "saw", "the instrument in A opens in a window");
  if (!W1) return 1;
  png("electrum-window.png");
  E.play(0);
  const uint64_t sent = D->paramsSent, scenes = (long)E.loading();
  W1->panel()->setValue("cutoff", 777);
  settle(0.2);
  check(D->paramsSent > sent && scenes == (long)E.loading(), "a dial there goes to the engine at once");
  ready();
  check(std::fabs(held(0).get("cutoff").num() - 777) < 1e-6 && std::fabs(melts::state(now2(), 0).get(*cat.inst("saw"), "cutoff") - 777) < 1e-3, "and into the song");
  check(melts::dialValue(now2(), "a1").find("777") != std::string::npos, "the dial on Electrum stands there too: " + melts::dialValue(now2(), "a1"));
  panel()->setValue("a1", 100);
  ready();
  check(std::fabs(W1->panel()->state().get(*cat.inst("saw"), "cutoff") - 18000) < 100, "turning that one moves the dial in the window");
  app->arrangement()->selectTrack(1);
  ready();
  check(D->placeWindow(0) == W1, "the window stays while another track shows");
  W1->panel()->setValue("cutoff", 1234);
  ready();
  check(std::fabs(held(0).get("cutoff").num() - 1234) < 1e-6 && S->value().get("tracks").at(1).get("inst").get("preset").str() == "saw" && D->track() == 1, "an edit goes to its own track");
  app->arrangement()->selectTrack(0);
  ready();
  E.stop();

  // the ways, swapping, the picture
  for (const char* w : {"split", "start", "open", "fade"}) {
    DeviceState s = now2();
    s.s["way"] = w;
    panel()->setState(s);
    settle(0.05);
  }
  clickOn("Swap A and B");
  ready();
  check(held(1).get("preset").str() == "saw" && std::fabs(held(1).get("cutoff").num() - 1234) < 1e-3 && held(0).get("preset").str() == "starl", "Swap: they change places with their settings");
  check(W1 == D->placeWindow(0) && W1->panel()->def().type == "starl", "the window shows what stands in A now");
  {
    const SkRect r = panel()->picture()->winRect();
    click({r.left() + 40, r.top() + 10});
    settle(0.2);
    check(app->ui().layers().size() > 1 && find("Synths"), "a click on A's name in the picture opens the menu");
    app->ui().closeLayersAbove(nullptr);
  }
  if (auto* w = D->placeWindow(0)) w->close();
  settle(0.1);
  check(!D->placeWindow(0), "the window closes");

  // every preset plays and comes back the same from a saved song
  int quiet = 0, n = 0;
  E.play(0);
  for (auto& p : panel()->def().presets) {
    panel()->applyPreset(n++);
    ready();
    const DeviceState s = now2();
    if (s.preset != p.id || !melts::def(s, 0) || held(0).get("preset").str() != p.full.get("a").get("preset").str()) { ++quiet; std::printf("  %s\n", p.id.c_str()); }
    if (n == 2 || n == 13) png("electrum-preset-" + p.id + ".png");
  }
  E.stop();
  check(n >= 24 && quiet == 0, "all " + std::to_string(n) + " presets arrive");
  const std::string before = fm::json::toText(inst());
  std::string err;
  check(S->save(out + "/again.421", err), "saved " + err);
  check(app->openSong(out + "/again.421"), "opened again");
  ready();
  S = app->arrangement()->song();
  D = app->devicesDock();
  check(fm::json::toText(inst()) == before, "the song holds both instruments as they were");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
