// Fortuan Native: the Grid in the whole app, with real clicks, heard through 421Thalamus.
//   fortuan_native_grid_test --out DIR     (exit 0 = every check passed)
// Knobs, words, cables, moving, adding, copying and deleting modules, undo; the big editor window, its map in the device,
// an edit while the dock shows another track; every preset drawn.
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
#include "devices/grid_view.h"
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
  std::string out = "grid-out";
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
                            fm::makeArr({track("t1", dev::newInst(*cat.inst("grid"))), track("t2", dev::newInst(*cat.inst("saw")))})), "Grid");
    std::string err;
    check(s.save(out + "/grid.421", err), "the song is saved " + err);
  }
  check(app->openSong(out + "/grid.421"), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  app->arrangement()->selectTrack(0);
  auto* D = app->devicesDock();
  auto* S = app->arrangement()->song();
  auto& E = app->arrangement()->engine();
  auto ready = [&] { settle(0.7); for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02); };
  ready();
  auto g = [&] { return S->value().get("tracks").at(0).get("inst").get("g"); };
  auto mods = [&] { return g().get("mods"); };
  auto cables = [&] { return (int)g().get("cables").size(); };
  auto small = [&]() -> dev::GridView* { auto* p = D->chain()->panel("inst"); return p ? p->grid() : nullptr; };
  check(small() != nullptr, "the patch shows in the device");
  if (!small()) return 1;

  dev::GridView* V = small();
  auto L = [&](const char* type, int nth = 0) {  // where a module's parts are
    for (auto& m : V->patch().mods) if (m.type == type && nth-- == 0) return dev::grid::layout(m, *dev::grid::kind(m.type));
    std::printf("no module %s\n", type);
    return dev::grid::Layout();
  };
  auto win = [&](SkPoint world) { const SkPoint q = V->toView(world); const SkRect r = V->winRect(); return SkPoint{r.left() + q.x(), r.top() + q.y()}; };
  auto ctl = [&](const char* type, const char* k, const char* word = "") {
    for (auto& c : L(type).ctls) if (c.k->p.k == k && c.word == word) return win({c.x, c.y});
    check(false, std::string("no knob ") + k);
    return SkPoint{0, 0};
  };
  auto num = [&](const char* type, const char* k) { for (size_t i = 0; i < mods().size(); ++i) if (mods().at(i).get("type").str() == type) return mods().at(i).get("p").get(k).num(); return -1.0; };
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
  png("grid-device.png");

  // every module can be seen at first
  const SkRect all = V->patch().bounds(), vb = V->winRect();
  check(vb.contains(win({all.left(), all.top()}).x(), win({all.left(), all.top()}).y()) && vb.contains(win({all.right(), all.bottom()}).x(), win({all.right(), all.bottom()}).y()), "the whole patch fits");
  check(V->patch().mods.size() == 6 && cables() == 5, "the start patch: 6 modules, 5 cables");

  // the cables lie behind the modules: inside a module nothing changes when they are all pulled (24 Dec 2026, they ran over
  // names and dials). The sockets at its edges are left out
  {
    auto grab = [&] {
      settle(0.3);
      SkPixmap pm;
      surf->peekPixels(&pm);
      std::vector<SkColor> px;
      for (auto& m : V->patch().mods) {
        const SkRect b = dev::grid::layout(m, *dev::grid::kind(m.type)).box.makeInset(11, 3);
        const SkPoint p = win({b.left(), b.top()}), q = win({b.right(), b.bottom()});
        for (int y = (int)p.y(); y < (int)q.y(); ++y) for (int x = (int)p.x(); x < (int)q.x(); ++x) px.push_back(pm.getColor(x, y));
      }
      return px;
    };
    const Value inst = S->value().get("tracks").at(0).get("inst"), patch = inst.get("g");
    // a cable from the first module's output to the last one's input goes right through what stands between
    auto with = [&](const char* cables) {
      D->write(0, "inst", fm::objWith(inst, fm::key("g"), fm::objWith(patch, fm::key("cables"), parse(cables))), true);
      D->setTracks(S->value().get("tracks"));
      ready();
      V = small();
    };
    std::string across = "[";
    const auto& ms = V->patch().mods;
    for (size_t i = 1; i < ms.size(); ++i)
      if (!dev::grid::kind(ms[i].type)->ins.empty() && !dev::grid::kind(ms[0].type)->outs.empty())
        across += std::string(across.size() > 1 ? "," : "") + "{\"a\":\"" + ms[0].id + "\",\"ao\":0,\"b\":\"" + ms[i].id + "\",\"bi\":0}";
    with((across + "]").c_str());
    check(cables() >= 3, "cables from the first module to all the others (" + std::to_string(cables()) + ")");
    png("grid-cables-behind.png");
    const auto all1 = grab();
    const auto plug = win(L(V->patch().mods[0].type.c_str()).outs[0]);
    app->pointer({PointerEvent::Move, plug.x(), plug.y()});
    const auto lifted = grab();
    png("grid-cables-front.png");
    size_t up = 0;
    for (size_t i = 0; i < std::min(all1.size(), lifted.size()); ++i) up += all1[i] != lifted[i];
    check(up > 200, "with the pointer on a socket its cables come to the front (" + std::to_string(up) + " pixels)");
    app->pointer({PointerEvent::Move, 700, 400});
    check(grab() == all1, "and go back behind the modules");
    with("[]");
    const auto none = grab();
    size_t off = 0;
    for (size_t i = 0; i < std::min(all1.size(), none.size()); ++i) off += all1[i] != none[i];
    check(all1.size() == none.size() && all1.size() > 5000 && off == 0, "no cable runs over a module (" + std::to_string(off) + " of " + std::to_string(all1.size()) + " pixels)");
    D->write(0, "inst", inst, true);
    D->setTracks(S->value().get("tracks"));
    ready();
    V = small();
    check(V && cables() == 5, "the start patch is back");
  }

  // a click on empty space plays it
  const SkPoint empty = win({all.right() + 12, all.bottom() - 10});
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  click(empty);
  check(level() > 0.002f, "a click on empty space is heard");

  // a knob: live, without a new scene; one undo step
  const double cut = num("filt", "cut");
  const uint64_t sent = D->paramsSent;
  const SkPoint k = ctl("filt", "cut");
  drag(k, {k.x(), k.y() - 40});
  check(D->paramsSent > sent, "a turned knob goes to the engine live");
  settle(0.7);
  check(num("filt", "cut") > cut * 2, "Cutoff went up (" + std::to_string(num("filt", "cut")) + ")");
  app->arrangement()->undo();
  ready();
  check(std::fabs(num("filt", "cut") - cut) < 1e-6, "one undo brings it back");
  click(ctl("filt", "res"), 0, 1);
  click(ctl("filt", "res"), 0, 2);
  settle(0.7);
  check(num("filt", "res") == 4, "a double-click sets the default");
  // turned right down, the filter is heard closing
  auto tone = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(700)); level(); click(empty); return level(); };
  const float before = tone();
  { const SkPoint q = ctl("out", "lvl"); drag(q, {q.x(), q.y() + 160}); }
  const float after = tone();
  check(after < before * .1f, "Level at 0 is silent at once (" + std::to_string(before) + " -> " + std::to_string(after) + ")");
  settle(0.7);
  app->arrangement()->undo();
  ready();

  // a word
  click(ctl("osc", "wave", "square"));
  ready();
  check(mods().at(0).get("p").get("wave").str() == "square", "a click chooses the wave");

  // cables: off, on, onto another input
  drag(win(L("out").ins[0]), empty);
  ready();
  check(cables() == 4, "a cable pulled off its input is gone");
  std::this_thread::sleep_for(std::chrono::milliseconds(700));
  level();
  click(empty);
  check(level() < 0.001f, "unplugged, it is silent");
  drag(win(L("vca").outs[0]), win(L("out").ins[0]));
  ready();
  check(cables() == 5, "a cable from an output to an input");
  check(tone() > 0.002f, "plugged in, it sounds again");
  drag(win(L("lfo").outs[0]), win(L("filt").ins[1]));
  ready();
  check(cables() == 5, "an input takes one cable: the new one replaces the old one");

  // move a module; nothing you hear changes
  const auto place = [&](size_t i) { return SkPoint{(float)mods().at(i).get("x").num(), (float)mods().at(i).get("y").num()}; };
  const SkPoint p0 = place(5);
  const SkRect ob = L("out").box;
  drag(win({ob.centerX() + 30, ob.top() + 8}), win({ob.centerX() + 60, ob.top() + 38}));
  settle(0.7);
  check(std::fabs(place(5).x() - p0.x() - 1) < 0.6 && std::fabs(place(5).y() - p0.y() - 1) < 0.6 && place(5) != p0, "a module moves");
  app->arrangement()->undo();
  ready();

  // add, copy, delete
  clickOn("Add");
  png("grid-add.png");
  clickOn("add Reverb");
  ready();
  check(mods().size() == 7 && mods().at(6).get("type").str() == "verb" && mods().at(6).get("p").get("size").num() == 1.8, "+ Add adds a module with its settings");
  button(V, "Fit");
  click(win({L("verb").box.centerX(), L("verb").box.top() + 8}), 1);
  settle(0.1);
  png("grid-module-menu.png");
  clickOn("Duplicate");
  ready();
  check(mods().size() == 8 && mods().at(7).get("id").str() != mods().at(6).get("id").str(), "Duplicate");
  click(win({L("filt").box.centerX(), L("filt").box.top() + 8}), 1);
  settle(0.1);
  clickOn("Delete module");
  ready();
  check(mods().size() == 7 && cables() == 2, "Delete takes its cables with it (" + std::to_string(cables()) + ")");
  app->arrangement()->undo();
  ready();
  check(mods().size() == 8 && cables() == 5, "undo brings them back");
  click(empty, 1);  // the right button on empty space
  settle(0.1);
  check(find("add LFO") != nullptr, "a right-click opens the list of modules");
  app->ui().closeLayersAbove(nullptr);

  // look around
  const auto look = V->look();
  button(V, "Zoom in");
  check(V->look().z > look.z, "zoom in");
  drag(empty, {empty.x() - 60, empty.y()});
  check(V->look().x > look.x, "a drag on empty space moves the view");
  const float x1 = V->look().x;
  app->scroll({empty.x(), empty.y(), 0, -30, true});
  app->scroll({empty.x(), empty.y(), -30, 0, true});
  check(V->look().x > x1, "scrolling moves it");
  button(V, "?");
  png("grid-help.png");
  check(find("grid help") != nullptr, "the help card");
  app->ui().closeLayersAbove(nullptr);
  button(V, "Fit");
  const auto mine = V->look();

  // the big editor
  button(V, "Editor");
  settle(0.3);
  auto* B = D->gridWindow();
  check(B != nullptr, "Editor opens the big window");
  if (B) {
    png("grid-editor.png");
    check(B->link().on, "two lines lead from the window to the device");
    V = B->view();
    const double lv = num("out", "lvl");
    const SkPoint q = ctl("out", "lvl");
    drag(q, {q.x(), q.y() - 60});
    settle(0.7);
    check(num("out", "lvl") > lv, "a knob in the window");
    check(small()->patch().mods[5].num(*dev::grid::kind("out")->knob("lvl")) == num("out", "lvl"), "the device shows it too");
    const float z = V->look().z;
    const SkRect r = V->winRect();
    app->scroll({r.centerX(), r.centerY(), 0, 20, true, Phase::None, false, kPrimary});
    check(V->look().z > z, "the zoom key and the wheel zoom");
    const float zp = V->look().z;
    app->pinch({r.centerX(), r.centerY(), 0.8f});
    check(V->look().z < zp, "fingers together zoom out, as on a touch screen");
    app->pinch({r.centerX(), r.centerY(), 1.25f});
    check(std::fabs(V->look().z - zp) < 0.01f, "fingers apart zoom in");
    settle(0.1);
    png("grid-editor-zoomed.png");
    clickOn("+ Module");
    clickOn("add Drive");
    ready();
    check(mods().size() == 9, "+ Module in the window");
    // moved: nothing of it stays behind
    const SkRect wr = B->winRect();
    drag({wr.left() + 200, wr.bottom() - 3}, {wr.left() + 260, wr.bottom() + 17});
    settle(0.1);
    std::vector<uint32_t> a(W * H), b(W * H);
    const auto info = SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB());
    surf->readPixels(info, a.data(), W * 4, 0, 0);
    app->ui().invalidateAll();
    settle(0.1);
    surf->readPixels(info, b.data(), W * 4, 0, 0);
    size_t off = 0;
    // (the glass panels are kept as finished pictures: blending one again may round a colour one step differently)
    auto apart = [](uint32_t p, uint32_t q) { for (int k = 0; k < 32; k += 8) if (std::abs((int)(p >> k & 255) - (int)(q >> k & 255)) > 2) return true; return false; };
    for (size_t i = 0; i < a.size(); ++i) off += apart(a[i], b[i]);
    check(B->winRect() != wr && off < 200, "the moved window leaves nothing behind (" + std::to_string(off) + " points)");
    // another track in the dock: the window goes on with its own
    app->arrangement()->selectTrack(1);
    ready();
    check(D->gridWindow() == B && !small(), "the window stays while another track shows");
    const double l2 = num("out", "lvl");
    const SkPoint q2 = ctl("out", "lvl");
    drag(q2, {q2.x(), q2.y() + 40});
    ready();
    check(num("out", "lvl") < l2 && S->value().get("tracks").at(1).get("inst").get("preset").str() == "saw" && !S->value().get("tracks").at(1).get("inst").find("g"), "an edit goes to its own track");
    click(ctl("osc", "wave", "sine"));
    ready();
    check(mods().at(0).get("p").get("wave").str() == "sine" && D->track() == 1, "also a word");
    app->arrangement()->selectTrack(0);
    ready();
    V = small();
    check(V != nullptr, "the patch shows again");
    button(V, "Editor");
    settle(0.3);
    check(!D->gridWindow(), "Editor again closes the window");
    check(std::fabs(V->look().z - mine.z) < 1e-4, "the device shows what it showed before");
    // its instrument is taken away
    button(V, "Editor");
    settle(0.2);
    check(D->gridWindow() != nullptr, "open again");
  }

  // every preset: drawn, all modules and cables known
  auto* P = D->chain()->panel("inst");
  int bad = 0;
  for (int i = 0; i < (int)P->def().presets.size(); ++i) {
    P->applyPreset(i);
    settle(0.03);
    V = small();
    const auto& p = V->patch();
    for (auto& m : p.mods) if (!dev::grid::kind(m.type)) ++bad;
    for (auto& cb : p.cables) {
      const int a = p.find(cb.a), b = p.find(cb.b);
      if (a < 0 || b < 0 || cb.ao >= (int)dev::grid::kind(p.mods[a].type)->outs.size() || cb.bi >= (int)dev::grid::kind(p.mods[b].type)->ins.size()) ++bad;
    }
    for (size_t a = 0; a < p.mods.size(); ++a)
      for (size_t b = 0; b < a; ++b)
        if (SkRect::Intersects(dev::grid::layout(p.mods[a], *dev::grid::kind(p.mods[a].type)).box, dev::grid::layout(p.mods[b], *dev::grid::kind(p.mods[b].type)).box)) ++bad;
  }
  check(P->def().presets.size() > 60 && bad == 0, "every preset's patch is whole (" + std::to_string(bad) + " wrong)");
  ready();
  png("grid-preset.png");
  if (D->gridWindow()) {
    app->arrangement()->selectTrack(0);
    D->write(0, "inst", dev::newInst(*cat.inst("saw")), true);
    D->setTracks(S->value().get("tracks"));
    ready();
    check(!D->gridWindow(), "the window closes when its Grid is gone");
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
