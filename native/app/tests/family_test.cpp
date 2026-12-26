// Fortuan Native (task W2-A): merged devices in the whole app: the mode switch, what goes along with it, old songs.
//   fortuan_native_family_test --out DIR      (exit 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "devices/family.h"
#include "devices/song_link.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/knobs.h"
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
bool nearly(double a, double b, double e = 1e-3) { return std::fabs(a - b) <= e * std::max(1.0, std::fabs(b)); }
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
    app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);  // the panel beside the song: browser_test
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++frames;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  long frames = 0;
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
};

const char* kSong = R"({"bpm":120,"master":0,"mfx":[{"id":"mm","type":"spec","on":true,"p":{"slope":4}}],
 "pauto":{"f:ta:f2:predelay":[{"b":0,"v":0.5},{"b":8,"v":1}],"f:ta:f2:mix":[{"b":0,"v":0.25}],"f:ta:f1:shape":[{"b":0,"v":0.5}],"f:ta:f1:depth":[{"b":0,"v":0.4}],"i:ta:cutoff":[{"b":0,"v":0.3}]},
 "pautoL":{"f:ta:f2:predelay":"Lead · Space reverb · Pre-delay"},
 "tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},
  "lanes":["p:f:ta:f2:predelay","p:f:ta:f2:mix","p:f:ta:f1:shape","p:f:ta:f1:depth","p:i:ta:cutoff"],
  "clips":[{"id":"c1","start":0,"len":8,"off":0,"name":"A","notes":[],"env":{"p:f:ta:f2:predelay":[{"b":0,"v":1}]}}],
  "mods":[{"id":"m1","type":"lfo","p":{},"routes":[{"pid":"f:ta:f1:depth","d":0.25},{"pid":"f:ta:f1:punch","d":0.1}]}],
  "macro":{"on":true,"items":[{"id":"k1","kind":"knob","name":"Mac","v":0,"routes":[{"pid":"f:ta:f2:predelay","a":0,"b":1,"inv":false,"ax":"x"}]}]},
  "fx":[{"id":"f1","type":"side","on":true,"p":{"depth":65,"og":-3}},{"id":"f2","type":"reverb","on":false,"p":{"decay":4,"predelay":100,"mix":40}},
        {"id":"f3","type":"drive","on":true,"p":{"drive":55}},{"id":"f4","type":"chorus","on":true,"p":{}}]},
 {"id":"tb","name":"Kick","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],
  "fx":[{"id":"g1","type":"delay","on":true,"p":{"time":0.5,"feedback":60}}]}
]})";

// every family by itself: each type exists, every way from mode to mode keeps the knobs both have, and back is as it was
void pure() {
  const dev::Catalog& cat = dev::Catalog::get();
  int ways = 0;
  bool types = true, kept = true, slot = true, back = true, once = true;
  std::set<std::string> seen;
  for (auto& f : dev::families()) {
    std::set<std::string> mine;
    for (auto& m : f.modes) {
      types = types && cat.find(m.type, f.inst);
      if (mine.insert(m.type).second) once = once && seen.insert(m.type).second;
    }
    for (int a = 0; a < (int)f.modes.size(); ++a)
      for (int b = 0; b < (int)f.modes.size(); ++b) {
        if (a == b || f.modes[(size_t)a].type == f.modes[(size_t)b].type) continue;
        ++ways;
        const dev::DeviceDef &A = *cat.find(f.modes[(size_t)a].type, f.inst), &B = *cat.find(f.modes[(size_t)b].type, f.inst);
        const auto moves = dev::knobMoves(A.type, B.type, f.inst);
        if (f.inst) {
          const Value v = dev::inMode(dev::newInst(A), f, b, Value());
          kept = kept && fm::equal(v, dev::newInst(B));
          continue;
        }
        dev::DeviceState s = dev::stateOf(dev::newFx(A, "x1"), false);
        s.on = false;
        s.v["og"] = -4;
        if (!f.modes[(size_t)a].key.empty()) s.s[f.modes[(size_t)a].key] = f.modes[(size_t)a].value;
        for (auto& p : A.params) s.v[p.k] = p.fromNorm(.37);
        const Value was = dev::fxValue(dev::newFx(A, "x1"), s), v = dev::inMode(was, f, b, Value());
        const dev::DeviceState n = dev::stateOf(v, false);
        slot = slot && n.type == B.type && n.id == "x1" && !n.on && nearly(n.v.at("og"), -4) && dev::modeOf(f, n) == b;
        for (auto& m : moves) {
          const double want = std::clamp(s.v[m.from] * m.mul, m.b->lo, m.b->hi);  // seconds on one knob, milliseconds on the other
          if (!nearly(n.get(B, m.to), want)) { kept = false; std::printf("     %s.%s -> %s.%s: %g, not %g\n", A.type.c_str(), m.from.c_str(), B.type.c_str(), m.to.c_str(), n.get(B, m.to), want); }
        }
        const Value again = dev::inMode(v, f, a, was);
        if (!dev::stateOf(again, false).same(s)) { back = false; std::printf("     %s -> %s -> back differs\n", A.type.c_str(), B.type.c_str()); }
      }
  }
  {  // the Echo's note value and ping-pong are the same choice in Clean and Tape: a switch keeps them
    const dev::DeviceFamily* ef = nullptr;
    for (auto& f : dev::families()) for (auto& m : f.modes) if (m.type == "tdelay") ef = &f;
    int tape = -1;
    if (ef) for (int i = 0; i < (int)ef->modes.size(); ++i) if (ef->modes[(size_t)i].type == "tdelay") tape = i;
    const dev::DeviceDef* D = cat.find("delay", false);
    dev::DeviceState s = D ? dev::stateOf(dev::newFx(*D, "e1"), false) : dev::DeviceState();
    s.s["sync"] = "1/8 dotted";
    s.s["ping"] = "1";
    const Value v = ef && D ? dev::inMode(dev::fxValue(dev::newFx(*D, "e1"), s), *ef, tape, Value()) : Value();
    check(v.get("type").str() == "tdelay" && v.get("p").get("sync").str() == "1/8 dotted" && v.get("p").get("ping").boolean(), "Echo to Tape keeps the note value and ping-pong");
  }
  check(types && once, "every mode is a device of the catalog, in one family only");
  check(slot, "the slot's id, on / off and level stay in all " + std::to_string(ways) + " switches");
  check(kept, "knobs both modes have keep their value; an instrument starts as the new sound does");
  check(back, "back again it is exactly as it was left");
}

Value T(App& a, int t) { return a.song()->value().get("tracks").at((size_t)t); }
ui::View* named(ui::View* v, const std::string& part) {
  if (v->hidden()) return nullptr;
  if (v->describe().find(part) != std::string::npos) return v;
  for (auto& k : v->children()) if (ui::View* r = named(k.get(), part)) return r;
  return nullptr;
}
bool press(App& a, const std::string& id, const std::string& family, const std::string& mode) {
  dev::DevicePanel* p = a.dock()->chain()->panel(id);
  if (!p) { std::printf("     no panel %s\n", id.c_str()); return false; }
  a.dock()->showDevice(id);
  a.settle(.6);
  ui::View* b = named(p, family + ": ");
  if (!b) { std::printf("     no %s switch on %s\n", family.c_str(), id.c_str()); return false; }
  const SkRect r = b->winRect();
  a.click({r.centerX(), r.centerY()});
  return a.pick(mode);
}
bool has(const Value& arr, const std::string& s) { for (size_t i = 0; i < arr.size(); ++i) if (arr.at(i).get("pid").str() == s || arr.at(i).str() == s) return true; return false; }

// the switch lies over no other control, on every page of every merged device
void corner(const std::string& out) {
  std::string fx, err;
  const std::string file = out + "/corner.421";
  int n = 0;
  std::string tracks;
  for (auto& f : dev::families())
    for (auto& m : f.modes) {
      if (m.value == "plate") continue;
      if (f.inst) tracks += std::string(tracks.empty() ? "" : ",") + "{\"id\":\"t" + std::to_string(n++) + "\",\"name\":\"T\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"" + m.type + "\"},\"sends\":{},\"lanes\":[],\"clips\":[],\"fx\":[]}";
      else fx += std::string(fx.empty() ? "" : ",") + "{\"id\":\"x_" + m.type + "\",\"type\":\"" + m.type + "\",\"on\":true,\"p\":{}}";
    }
  {
    song::Song seed;
    Value v;
    fm::json::read("{\"bpm\":120,\"master\":0,\"tracks\":[" + tracks + ",{\"id\":\"fx\",\"name\":\"F\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"saw\"},\"sends\":{},\"lanes\":[],\"clips\":[],\"fx\":[" + fx + "]}]}", v, err);
    check(seed.openValue(v, "Corner") && seed.save(file, err), "a song with every merged device " + err);
  }
  App a(out, file, 1500);
  if (!a.song()) return;
  int bad = 0, seen = 0;
  for (int t = 0; t <= n; ++t) {
    a.app->arrangement()->selectTrack(t);
    a.settle(.3);
    const auto ds = dev::devicesOfTrack(T(a, t));
    for (auto& s : ds) {
      dev::DevicePanel* p = a.dock()->chain()->panel(s.id);
      const dev::DeviceFamily* f = dev::familyOfType(s.type, s.inst);
      ui::View* b = p && f ? named(p, f->name + ": ") : nullptr;
      if (!b) { ++bad; std::printf("     no switch on %s\n", s.type.c_str()); continue; }
      for (int tab = 0; tab < (int)p->def().tabs.size(); ++tab) {
        p->selectTab(tab);
        a.settle(.1);
        const SkRect r = b->winRect(), card = b->parent()->winRect();
        bool clash = !card.contains(r);
        std::function<void(ui::View*)> go = [&](ui::View* v) {
          if (v->hidden() || v == b) return;
          if (v->children().empty() && !v->describe().empty() && SkRect::Intersects(v->winRect(), r) && v->winRect().width() > 1 && v->winRect().height() > 1) { clash = true; std::printf("     %s: over %s\n", s.type.c_str(), v->describe().c_str()); }
          for (auto& k : v->children()) go(k.get());
        };
        go(b->parent());
        ++seen;
        if (clash) ++bad;
      }
      if (s.inst || s.type == "duck" || s.type == "sat" || s.type == "hall" || s.type == "ftms" || s.type == "measure") { p->selectTab(0); a.dock()->showDevice(s.id); a.settle(.5); a.png("corner-" + s.type + ".png"); }
    }
  }
  check(!bad && seen > 28, "the switch stands in a free corner on all " + std::to_string(seen) + " pages");
}

void inApp(const std::string& out) {
  const std::string file = out + "/merge.421";
  std::string err;
  {
    song::Song seed;
    Value v;
    fm::json::read(kSong, v, err);
    check(seed.openValue(v, "Merge") && seed.save(file, err), "the test song saves " + err);
  }
  App a(out, file, 1900);
  if (!a.song()) return;
  a.app->arrangement()->selectTrack(0);
  a.settle(.5);
  a.png("family-1-old-song.png");
  const Value first = a.song()->value();
  check(T(a, 0).get("fx").at(0).get("type").str() == "side" && T(a, 0).get("inst").get("preset").str() == "saw", "an old song keeps its devices as they were");
  check(a.dock()->chain()->panel("f1")->def().name == "Sidechain", "the device keeps its old name");
  check(!named(a.dock()->chain()->panel("f4"), "\xE2\x96\xBE") || !dev::familyOfType("chorus", false), "a device of its own has no switch");

  const size_t steps = a.song()->history().undoSteps().size();
  check(press(a, "f1", "Duck", "Another track"), "the switch on the Sidechain opens and picks the Ducker");
  Value f = T(a, 0).get("fx").at(0), R = a.song()->value();
  check(f.get("type").str() == "duck" && f.get("id").str() == "f1" && nearly(f.get("p").get("amt").num(), 65) && nearly(f.get("p").get("og").num(), -3), "it is the Ducker now, same place, depth and level kept");
  check(a.song()->history().undoSteps().size() == steps + 1, "one undo step");
  check(nearly(R.get("pauto").get("f:ta:f1:amt").at(0).get("v").num(), .4) && !R.get("pauto").find("f:ta:f1:depth"), "the depth's lane moves the duck amount now");
  check(R.get("pauto").find("f:ta:f1:shape") && has(T(a, 0).get("lanes"), "p:f:ta:f1:shape") && has(T(a, 0).get("lanes"), "p:f:ta:f1:amt"), "a lane without a counterpart waits, the other one follows");
  check(R.get("pautoL").get("f:ta:f1:shape").str() == "Lead \xC2\xB7 Sidechain \xC2\xB7 Shape", "the waiting lane keeps its name");
  const Value M = T(a, 0).get("mods").at(0).get("routes");
  check(has(M, "f:ta:f1:amt") && has(M, "f:ta:f1:punch") && nearly(M.at(0).get("d").num(), .25), "the modulator goes along");
  check(a.dock()->chain()->panel("f1") && a.dock()->chain()->panel("f1")->def().type == "duck", "its panel is the Ducker's");
  a.png("family-2-ducker.png");
  check(press(a, "f1", "Duck", "Song pump"), "back to the Song pump");
  R = a.song()->value();
  check(fm::equal(R.get("pauto"), first.get("pauto")) && fm::equal(T(a, 0).get("mods").at(0).get("routes"), first.get("tracks").at(0).get("mods").at(0).get("routes")) && nearly(T(a, 0).get("fx").at(0).get("p").get("depth").num(), 65),
        "everything is where it was");

  check(press(a, "f2", "Reverb", "Plate"), "the reverb becomes a plate");
  f = T(a, 0).get("fx").at(1);
  R = a.song()->value();
  check(f.get("type").str() == "hall" && f.get("p").get("mode").str() == "plate" && !f.get("on").boolean() && nearly(f.get("p").get("pdl").num(), 100) && nearly(f.get("p").get("decay").num(), 4), "a plate with the same decay and pre-delay, still switched off");
  check(nearly(R.get("pauto").get("f:ta:f2:pdl").at(1).get("v").num(), .4) && nearly(R.get("pauto").get("f:ta:f2:pdl").at(0).get("v").num(), .2), "its lane's dots mean the same milliseconds on the longer knob");
  check(R.get("pautoL").get("f:ta:f2:pdl").str() == "Lead \xC2\xB7 Hall \xC2\xB7 Pre-delay", "the lane is called after the new knob");
  check(nearly(T(a, 0).get("clips").at(0).get("env").get("p:f:ta:f2:pdl").at(0).get("v").num(), .4), "a clip envelope goes along");
  const Value mac = T(a, 0).get("macro").get("items").at(0).get("routes").at(0);
  check(mac.get("pid").str() == "f:ta:f2:pdl" && nearly(mac.get("b").num(), .4), "the macro's link goes along, with the same range");
  check(press(a, "f2", "Reverb", "Hall") && T(a, 0).get("fx").at(1).get("p").get("mode").str() == "hall", "plate to hall");

  check(press(a, "f3", "Saturate", "Three bands"), "Drive in three bands");
  f = T(a, 0).get("fx").at(2).get("p");
  check(nearly(f.get("d1").num(), 55) && nearly(f.get("d2").num(), 55) && nearly(f.get("d3").num(), 55), "all three bands start at the drive it had");
  check(f.get("m1").str() == "rational" && f.get("m2").str() == "rational" && f.get("m3").str() == "rational", "and with its curve");
  {
    using namespace fn::dev;
    // back and forth: the middle band's curve is the Drive's, and three different ones come back when it was not touched
    const DeviceFamily& F = *familyOfType("sat", false);
    auto at = [&](const char* type) { for (size_t i = 0; i < F.modes.size(); ++i) if (F.modes[i].type == type) return (int)i; return -1; };
    DeviceState s = DeviceState::fresh(*Catalog::get().fx("sat"), "x");
    s.s["m1"] = "fuzz"; s.s["m2"] = "tape"; s.s["m3"] = "sine";
    const Value three = newFx(*Catalog::get().fx("sat"), "x"), bands = fxValue(three, s), one = inMode(bands, F, at("drive"), Value());
    const Value again = inMode(one, F, at("sat"), bands).get("p");
    DeviceState t = stateOf(one, false);
    t.s["mode"] = "diode";
    const Value other = inMode(fxValue(one, t), F, at("sat"), bands).get("p");
    check(one.get("p").get("mode").str() == "tape" && again.get("m1").str() == "fuzz" && again.get("m2").str() == "tape" && again.get("m3").str() == "sine" && other.get("m1").str() == "diode" &&
              other.get("m2").str() == "diode" && other.get("m3").str() == "diode", "Saturate, Drive and back: its curves stay, or follow the Drive's when that changed");
  }

  check(press(a, "inst", "Analog", "Soft pad"), "the Saw lead becomes a Soft pad");
  check(T(a, 0).get("inst").get("preset").str() == "pad" && a.song()->value().get("pauto").find("i:ta:cutoff") && T(a, 0).get("fx").size() == 4, "same track, effects and cutoff lane");
  a.png("family-3-all.png");
  {
    song::Song again;
    check(a.song()->save(out + "/merged.421", err) && again.open(out + "/merged.421", err), "saved and opened again " + err);
    check(fm::equal(again.value().get("tracks").at(0).get("fx"), T(a, 0).get("fx")) && fm::equal(again.value().get("pauto"), a.song()->value().get("pauto")), "with the switched devices and their lanes");
  }
  while (a.song()->history().undoSteps().size() > steps) { a.app->arrangement()->undoRedo(false); a.settle(.05); }
  check(fm::equal(a.song()->value().get("tracks"), first.get("tracks")) && fm::equal(a.song()->value().get("pauto"), first.get("pauto")), "undo gives the old song back");
  a.settle(.4);

  // from the menus, a track the dock does not show, and the Master
  auto items = a.dock()->modeItemsOn(1, "g1");
  check(items.size() == 4 && items[0].checked, "the Mixer's slot menu has the modes of another track's effect");
  if (items.size() == 4) items[1].run();
  a.settle();
  check(T(a, 1).get("fx").at(0).get("type").str() == "tdelay" && nearly(T(a, 1).get("fx").at(0).get("p").get("time").num(), .5) && a.dock()->track() == 0, "the Tape echo keeps the time");
  // the echo machines count the time in milliseconds and call the feedback Repeats
  items = a.dock()->modeItemsOn(1, "g1");
  if (items.size() == 4) items[2].run();
  a.settle();
  {
    const Value e = T(a, 1).get("fx").at(0);
    check(e.get("type").str() == "etape" && e.get("id").str() == "g1" && nearly(e.get("p").get("time").num(), 500) && nearly(e.get("p").get("rep").num(), 60),
          "the echo machines keep the half second (500 ms) and the feedback as Repeats");
  }
  items = a.dock()->modeItemsOn(1, "g1");
  if (items.size() == 4) items[3].run();
  a.settle();
  check(T(a, 1).get("fx").at(0).get("type").str() == "bdelay" && nearly(T(a, 1).get("fx").at(0).get("p").get("time").num(), 500) && nearly(T(a, 1).get("fx").at(0).get("p").get("fb").num(), 60),
        "the bouncing echo keeps both too");
  items = a.dock()->modeItemsOn(1, "g1");
  if (items.size() == 4) items[0].run();
  a.settle();
  check(T(a, 1).get("fx").at(0).get("type").str() == "delay" && nearly(T(a, 1).get("fx").at(0).get("p").get("time").num(), .5) && nearly(T(a, 1).get("fx").at(0).get("p").get("feedback").num(), 60),
        "back to the clean echo: half a second again");
  items = a.dock()->modeItemsOn(1, "g1");
  if (items.size() == 4) items[1].run();  // the Tape echo, as the checks after this expect
  a.settle();
  items = a.dock()->modeItemsOn(-1, "mm");
  if (items.size() == 3) items[0].run();
  a.settle();
  const Value mm = a.song()->value().get("mfx").at(0);
  check(mm.get("type").str() == "measure" && nearly(mm.get("p").get("slope").num(), 4), "a meter on the Master switches too");

  // the browser: every old name is there, the family's name finds its members
  a.dock()->openBrowser(true);
  a.settle();
  auto names = [&](const std::string& q) {
    a.dock()->browser()->setQuery(q);
    std::set<std::string> n;
    for (auto* c : a.dock()->browser()->visibleCards()) n.insert(c->def().name);
    return n;
  };
  auto n = names("analog");
  bool nine = true;
  for (const char* x : {"Saw lead", "Square lead", "Sub bass", "Square bass", "Reese bass", "Soft pad", "Strings", "Pluck", "Soft keys"}) nine = nine && n.count(x) && names(x).count(x);
  check(nine, "\"analog\" finds its nine sounds, each is still found by its name");
  a.dock()->openBrowser(false);
  n = names("duck");
  check(n.count("Sidechain") && n.count("Ducker") && n.count("Volume Shaper"), "\"duck\" finds the three ways to duck");
  names("");
}
// an effect dragged by its name: along the chain, onto another track's header, the Master row and a Mixer strip
void drags(const std::string& out) {
  App a(out, out + "/merge.421", 2600);
  if (!a.song()) return;
  a.app->arrangement()->selectTrack(0);
  a.settle(.5);
  auto ids = [&](int t) {
    const Value F = t < 0 ? a.song()->value().get("mfx") : T(a, t).get("fx");
    std::string s;
    for (size_t i = 0; i < F.size(); ++i) s += std::string(i ? " " : "") + std::string(F.at(i).get("type").str());
    return s;
  };
  auto drag = [&](const std::string& id, SkPoint to, uint32_t mods, const char* pic) {
    a.dock()->showDevice(id);
    a.settle(.6);
    dev::DevicePanel* p = a.dock()->chain()->panel(id);
    if (!p) return;
    const SkRect r = p->winRect();
    const SkPoint from{r.left() + 14, r.top() + 120};
    a.app->pointer({PointerEvent::Move, from.x(), from.y()});
    a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
    for (int i = 1; i <= 8; ++i) {
      a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 8, from.y() + (to.y() - from.y()) * i / 8, 0, 1, mods});
      a.frame();
    }
    if (pic) {
      a.png(pic);
      ui::View* m = named(a.app->ui().topLayer(), "device drag");
      check(m && m->frame().width() > a.W - 9 && m->describe().find(mods ? "Copy " : "Move ") != std::string::npos, "it shows where the device lands: " + (m ? m->describe() : std::string("-")));
    }
    a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, mods});
    a.settle(.4);
  };
  auto before = [&](const std::string& id) { const SkRect r = a.dock()->chain()->panel(id)->winRect(); return SkPoint{r.left() + 20, r.top() + 60}; };
  check(ids(0) == "side reverb drive chorus", "the chain to start with: " + ids(0));
  const size_t steps = a.song()->history().undoSteps().size();
  a.dock()->showDevice("f3");
  a.settle(.6);
  drag("f3", before("f3"), 0, nullptr);
  check(ids(0) == "side reverb drive chorus" && a.song()->history().undoSteps().size() == steps, "let go where it was: nothing changes");
  {  // seen with the target in view: f2 onto the left half of f1
    a.dock()->showDevice("f2");
    a.settle(.6);
    drag("f2", before("f1"), 0, "drag-1-chain.png");
  }
  check(ids(0) == "reverb side drive chorus", "dragged before the first effect: " + ids(0));
  check(a.song()->history().undoSteps().size() == steps + 1, "one undo step");
  check(a.song()->value().get("pauto").find("f:ta:f2:mix"), "its lanes stay with it");
  const SkRect h = a.app->arrangement()->headers()->winRect();
  SkRect row;
  auto header = [&](int t) {
    for (float y = h.top() + 4; y < h.bottom(); y += 6) if (a.app->arrangement()->trackUnder({h.left() + 60, y}, row) == t) return SkPoint{h.left() + 60, y + 8};
    return SkPoint{-1, -1};
  };
  drag("f4", header(1), kAlt, "drag-2-track.png");
  check(ids(0) == "reverb side drive chorus" && ids(1) == "delay chorus", "with Alt a copy goes to the other track's header: " + ids(1));
  drag("f3", header(1), 0, nullptr);
  check(ids(0) == "reverb side chorus" && ids(1) == "delay chorus drive", "without it the device moves there: " + ids(1));
  a.app->arrangement()->scrollBy(0, 1e5f);  // the Master row in view
  a.settle(.2);
  drag("f1", header(-1), kAlt, nullptr);
  check(ids(-1) == "spec side", "onto the Master row: " + ids(-1));
  a.app->arrangement()->undoRedo(false);
  a.settle(.4);
  check(ids(-1) == "spec", "undone in one step");
  check(!named(a.app->ui().topLayer() ? a.app->ui().topLayer() : a.dock(), "device drag"), "nothing of the drag stays on the screen");
}
// favourites and the devices added last, kept for the next start
void marks(const std::string& out) {
  auto names = [](App& a) { std::string s; for (auto* c : a.dock()->browser()->visibleCards()) s += (s.empty() ? "" : ", ") + c->def().name; return s; };
  auto starred = [](App& a) { std::string s; for (auto& g : a.dock()->browser()->list()->sections()) for (auto& i : g.items) s += (s.empty() ? "" : ", ") + i.name; return s; };
  auto button = [](App& a, const std::string& n) { ui::View* v = named(a.dock()->browser(), n); if (v) { const SkRect r = v->winRect(); a.click({r.centerX(), r.centerY()}); } return v != nullptr; };
  auto card = [](App& a, const std::string& n) -> dev::DeviceCard* { for (auto* c : a.dock()->browser()->visibleCards()) if (c->def().name == n) return c; return nullptr; };
  {
    App a(out, out + "/merge.421");
    if (!a.song()) return;
    a.dock()->setBrowserFloat("1 1400 760");  // every card in view at once
    a.dock()->openBrowser(false);
    a.settle(.6);
    const size_t all = a.dock()->browser()->visibleCards().size();
    const size_t had = T(a, 0).get("fx").size();
    for (const char* n : {"Ducker", "Hall"}) {
      dev::DeviceCard* c = card(a, n);
      if (!c) { check(false, std::string(n) + " is in the browser"); return; }
      const SkRect r = c->winRect(), s = c->star();
      const float k = r.width() / c->bounds().width();  // a window with little room draws the dock smaller
      a.click({r.left() + s.centerX() * k, r.top() + s.centerY() * k});
    }
    check(T(a, 0).get("fx").size() == had, "the star adds nothing");
    a.png("marks-1-all.png");
    const bool only = button(a, "Favourites");
    check(only && starred(a).find("Ducker") != std::string::npos && a.dock()->browser()->list()->count() == 2, "Favourites shows the two with a star: " + starred(a));
    a.png("marks-2-favourites.png");
    check(button(a, "Effects") && a.dock()->browser()->visibleCards().size() == all, "Effects shows everything again");
    for (const char* n : {"Drive", "Hall", "Drive"}) {
      if (!a.dock()->browserOpen()) { a.dock()->openBrowser(false); a.settle(.6); }  // a double-click closed it
      const SkRect r = card(a, n)->winRect();
      const SkPoint p{r.left() + 60, r.centerY()};
      for (int k = 1; k <= 2; ++k) { a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, k, 0}); a.app->pointer({PointerEvent::Up, p.x(), p.y(), 0, k, 0}); }
      a.settle(.4);
    }
    a.dock()->openBrowser(false);
    a.settle(.6);
    const bool recent = button(a, "Recent");
    check(T(a, 0).get("fx").size() == had + 3 && recent && names(a) == "Drive, Hall", "Recent shows what was added, the newest first: " + names(a));
  }
  App b(out, out + "/merge.421");
  b.dock()->openBrowser(false);
  b.settle(.4);
  b.dock()->browser()->showTab(dev::BrowserDrawer::Favourites);
  const std::string f = starred(b);
  b.dock()->browser()->setMode(false);
  b.dock()->browser()->setOnly(dev::BrowserDrawer::Recents);
  check(f.find("Ducker") != std::string::npos && f.find("Hall") != std::string::npos && names(b) == "Drive, Hall", "both are there after a new start");
  std::set<std::string> l;
  const dev::DeviceDef* v = dev::Catalog::get().inst("venom");
  for (auto& p : v->params) l.insert(p.label);
  check(l.size() == v->params.size(), "every knob of Ballistic has a name of its own");
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "family-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  pure();
  inApp(out);
  corner(out);
  drags(out);
  marks(out);
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
