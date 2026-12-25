// Fortuan Native: similar sounds in the whole app, with 421Thalamus listening on the side.
//   fortuan_native_similar_test --out DIR                 (exit 0 = every check passed)
//   fortuan_native_similar_test --out DIR --prints FILE   listens to every preset and drum sound of the app and writes
//                                                         what it heard (native/app/similar/prints.json, built into the app)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "devices/drum_pads.h"
#include "samples/install.h"
#include "samples/library.h"
#include "similar/install.h"
#include "similar/listener.h"
#include "similar/prints.h"
#include "similar/sounds.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
// a sample of the library by its file's name: the library keeps paths in the computer's own spelling (\ on Windows),
// so a path put together by hand here does not find it there
bool sampleNamed(const smp::Library& lib, const std::string& stem, smp::Sample* out) {
  for (auto& s : lib.all()) if (fs::path(s.path).stem().string() == stem) { *out = s; return true; }
  return false;
}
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

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const int W, H = 940;
  App(const std::string& o, const std::string& file, int width = 1500) : out(o), W(width) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++frames;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  long frames = 0;
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  // real time passes too: the engine and the listening threads answer
  bool waitFor(const std::function<bool()>& done, double most = 60) {
    const auto t0 = std::chrono::steady_clock::now();
    while (!done()) {
      if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > most) return false;
      settle(0.02);
      app->engineReady();  // the engine's answers and the listening threads' results
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
  }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  dev::DevicesDock* dock() { return app->devicesDock(); }
  void click(SkPoint p, int button = 0, int times = 1, uint32_t mods = 0) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= times; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, k, mods});
      app->pointer({PointerEvent::Up, p.x(), p.y(), button, k, mods});
    }
    settle(0.25);
  }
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
  ui::View* inApp(const std::string& label, bool button = false) {  // a button of the app itself, not of a menu
    std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
      if (v->hidden()) return nullptr;
      if (v->describe() == label && (!button || v->winRect().width() < 60)) return v;
      for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
      return nullptr;
    };
    return go(app->ui().root());
  }
  bool pick(const std::string& label, int button = 0, uint32_t mods = 0) {
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" open\n", label.c_str()); return false; }
    SkRect r = v->winRect();
    click({r.centerX(), r.centerY()}, button, 1, mods);
    return true;
  }
  Value track(int i) { return song()->value().get("tracks").at((size_t)i); }
  sim::SimilarFeature* sim() { return app->similar(); }
  void show(int t) {  // the track whose devices show
    app->arrangement()->selectTrack(t);
    dock()->setTrack(t);
    settle(0.3);
  }
  // until a swap that had to listen first is through
  bool swapped(int had, double most = 15) { const bool ok = waitFor([&] { return sim()->swap.swaps > had && !sim()->listener.flying(); }, most); settle(0.4); return ok; }
  Value pad(int t, int i) { return track(t).get("inst").get("pads").at((size_t)i); }
  // a pad's box in the Drum kit's picture (window points): part 0 the pad, 2 its swap box, 3 the left arrow in it
  SkPoint padAt(int i, int part) {
    const SkRect w = dock()->instPanel()->picture()->winRect();
    const float gap = 5, cw = (w.width() - gap * 5) / 4, ch = (w.height() - gap * 5) / 4;
    const SkRect c = SkRect::MakeXYWH(w.left() + gap + (i % 4) * (cw + gap), w.top() + gap + (3 - i / 4) * (ch + gap), cw, ch);
    return part >= 2 ? SkPoint{c.right() - (part == 3 ? 46 : 30), c.bottom() - 11.5f} : SkPoint{c.left() + 20, c.top() + 10};
  }
  std::string said;  // the newest small notice of the similar sounds
  std::string note() const { return said; }
};

const char* kSong = R"({"bpm":120,"master":0.8,"mfx":[],"tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tb","name":"Kit","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"drums"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tc","name":"Kick","kind":"inst","color":"#ffd27a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"td","name":"Sampler","kind":"inst","color":"#7affc1","vol":0.8,"pan":0,"inst":{"preset":"sampler"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"te","name":"Audio","kind":"audio","color":"#c17aff","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]}]})";

std::string songFile(const std::string& out) {
  song::Song s;
  Value v;
  std::string err;
  check(fm::json::read(kSong, v, err), "the test song reads " + err);
  s.openValue(v, "");
  const std::string p = out + "/similar.421";
  check(s.save(p, err), "and saves " + err);
  return p;
}

double since(std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
std::string txt(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

// ---------------------------------------------------------------- without the app
void pure() {
  // the ranking: the closest first, the same order every time, silent ones left out
  auto print = [](double a, double b) { sim::Print p; p.fp.assign(34, 0.0); p.fp[0] = a; p.fp[20] = b; p.d = 0.3; return p; };
  const sim::Print to = print(1, 1), same = print(1.02, 1), close = print(1.4, 1.1), other = print(-3, 4), silent;
  const std::vector<const sim::Print*> pool = {&other, &close, &silent, &same, nullptr};
  const auto r = sim::rank(to, pool);
  check(r.size() == 3 && r[0].first == 3 && r[1].first == 1 && r[2].first == 0, "rank: the closest sound comes first, silent ones are left out");
  check(r.size() == 3 && r[0].second > r[1].second && r[1].second > r[2].second && r[0].second <= 1 && r[2].second > 0, "the scores fall from one end to the other");
  check(sim::rank(silent, pool).empty(), "nothing is like silence");
  // a key depends on the settings only
  Value a, b;
  std::string err;
  fm::json::read(R"({"type":"snare","tune":2,"dec":1,"tone":0.8,"lvl":0.5,"name":"A"})", a, err);
  fm::json::read(R"({"name":"B","tone":0.8000000001,"dec":1,"tune":2,"type":"snare","mute":true,"lock":true})", b, err);
  check(!sim::padKey(a).empty() && sim::padKey(a) == sim::padKey(b), "two pads with the same sound have one key, whatever their name, level or order");
  fm::json::read(R"({"type":"snare","tune":3,"dec":1,"tone":0.8})", b, err);
  check(sim::padKey(a) != sim::padKey(b), "another tuning is another key");
  fm::json::read(R"({"type":"off"})", b, err);
  check(sim::padKey(b).empty(), "an empty pad has none");
  // a pad with another sound keeps what is the pad's own
  fm::json::read(R"({"type":"snare","name":"Snare","tune":2,"dec":1,"tone":0.8,"lvl":0.5,"pan":-0.3,"mute":true,"chk":"2","lock":true})", a, err);
  fm::json::read(R"({"type":"kick","tune":0,"dec":1,"tone":0.5,"kp":"rubber"})", b, err);
  const Value w = sim::padWith(a, b, "Rubber");
  check(txt(w.get("type")) == "kick" && txt(w.get("kp")) == "rubber" && txt(w.get("name")) == "Rubber" && w.get("lvl").num() == 0.5 && w.get("pan").num() == -0.3 &&
            w.get("mute").boolean() && txt(w.get("chk")) == "2" && w.get("lock").boolean(),
        "a swapped pad keeps its level, pan, mute, choke group and lock");
  // the book: what this computer heard is there after a new start; what came with the app is not written again
  const std::string f = (fs::temp_directory_path() / "fortuan-similar-test.json").string();
  fs::remove(f);
  {
    sim::Book k(f);
    k.put("p:1", close);
    k.fail("p:2");
    check(k.has("p:1") && k.known("p:2") && !k.has("p:2") && k.dirty() && k.save() && !k.dirty(), "the book keeps a print and remembers a silent sound until the app closes");
  }
  sim::Book k(f);
  check(k.load() && k.has("p:1") && !k.known("p:2") && std::fabs(k.find("p:1")->fp[0] - 1.4) < 1e-3, "after a new start the print is there again");
  check(k.readBuiltIn(R"({"v":1,"p":{"p:9":[0.5,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34]}})") == 1 && k.has("p:9") && k.own() == 1,
        "the prints that come with the app are read");
  fs::remove(f);
  // what a swap chooses from
  check(sim::padChoices().size() > 150, std::to_string(sim::padChoices().size()) + " drum sounds to choose from (kit pads, kicks, Kick designer presets)");
  std::set<std::string> keys;
  for (auto& c : sim::padChoices()) keys.insert(c.key);
  check(keys.size() == sim::padChoices().size(), "each of them once");
  size_t presets = 0, insts = 0;
  for (auto& d : dev::Catalog::get().instruments()) { const size_t n = sim::presetChoices(d, nullptr).size(); presets += n; insts += n > 1; }
  check(presets > 1500 && insts > 30, std::to_string(presets) + " presets of " + std::to_string(insts) + " instruments can be swapped");
}

// ---------------------------------------------------------------- samples for the library
void wav(const std::string& path, const std::vector<float>& L) { smp::writeWav(path, L, L, 48000); }
std::string sampleFolder(const std::string& out) {
  const std::string dir = out + "/samples";
  fs::remove_all(dir);
  fs::create_directories(dir);
  uint32_t seed = 7;
  auto noise = [&] { seed = seed * 1664525u + 1013904223u; return (float)((seed >> 8) & 0xffff) / 32768.f - 1.f; };
  auto kick = [&](std::vector<float>& L, size_t at, double f0, double dec) {
    double ph = 0;
    for (size_t i = 0; i < (size_t)(dec * 4 * 48000) && at + i < L.size(); ++i) {
      const double t = i / 48000.0, f = 45 + (f0 - 45) * std::exp(-t * 30);
      ph += 2 * M_PI * f / 48000;
      L[at + i] += (float)(0.9 * std::sin(ph) * std::exp(-t / dec));
    }
  };
  auto hat = [&](std::vector<float>& L, size_t at, double dec) {
    float last = 0;
    for (size_t i = 0; i < (size_t)(dec * 5 * 48000) && at + i < L.size(); ++i) {
      const float n = noise();
      L[at + i] += 0.5f * (n - last) * (float)std::exp(-(i / 48000.0) / dec);
      last = n;
    }
  };
  for (int k = 0; k < 6; ++k) { std::vector<float> L(24000, 0.f); kick(L, 0, 140 + 18 * k, 0.07 + 0.012 * k); wav(dir + "/kick-" + std::to_string(k + 1) + ".wav", L); }
  for (int k = 0; k < 6; ++k) { std::vector<float> L(12000, 0.f); hat(L, 0, 0.015 + 0.006 * k); wav(dir + "/hat-" + std::to_string(k + 1) + ".wav", L); }
  for (int k = 0; k < 4; ++k) {
    std::vector<float> L(40000, 0.f);
    const double f = 220 * std::pow(2.0, k / 12.0);
    for (size_t i = 0; i < L.size(); ++i) {
      const double t = i / 48000.0;
      double v = 0;
      for (int h = 1; h <= 6; ++h) v += std::sin(2 * M_PI * f * h * t) / h;
      L[i] = (float)(0.3 * v * std::exp(-t * 3));
    }
    wav(dir + "/tone-" + std::to_string(k + 1) + ".wav", L);
  }
  for (int k = 0; k < 4; ++k) {  // two bars at 120
    std::vector<float> L(4 * 48000, 0.f);
    for (int b = 0; b < 8; ++b) {
      kick(L, (size_t)(b * 24000), 150 + 10 * k, 0.09);
      hat(L, (size_t)(b * 24000 + 12000), 0.02 + 0.01 * k);
    }
    wav(dir + "/loop-120bpm-" + std::to_string(k + 1) + ".wav", L);
  }
  return dir;
}

// ---------------------------------------------------------------- the whole app
void whole(const std::string& out) {
  const std::string file = songFile(out);
  {
    App a(out, file);
    for (int i = 0; i < 40; ++i) { a.settle(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    sim::SimilarFeature* F = a.sim();
    check(F != nullptr, "the app has the similar sounds");
    if (!F) return;
    auto& cmds = a.app->frame().cmds;
    F->swap.say = [&a, say = F->swap.say](const std::string& t, int kind) { a.said = t; say(t, kind); };
    const size_t builtIn = F->book.size();
    std::printf("     %zu prints came with the app\n", builtIn);
    check(builtIn > 1500, "the app knows what its own presets and drum sounds sound like before anything is pressed");
    {
      // presets and kits that changed since prints.json was made are listened to when they are first needed: it works,
      // but the first press waits. Many of them = the file should be made again (--prints)
      size_t all = 0, known = 0;
      for (auto& c : sim::padChoices()) { ++all; known += F->book.known(c.key); }
      for (auto& d : dev::Catalog::get().instruments()) for (auto& c : sim::presetChoices(d, nullptr)) { ++all; known += F->book.known(c.key); }
      std::printf("     %zu of the app's %zu sounds are in similar/prints.json%s\n", known, all, known * 100 < all * 97 ? " (the prints are old: make them again with --prints)" : "");
      check(known * 2 > all, "most of them are the ones the app has now");
    }

    // ---- the Drum kit: one pad
    a.show(1);
    dev::DevicePanel* P = a.dock()->instPanel();
    check(P && P->def().type == "drums" && P->picture(), "the Drum kit shows");
    const Value kit0 = a.track(1).get("inst");
    check(!kit0.get("pads").isArr(), "the song's kit is the default one (no pads written yet)");
    a.app->pointer({PointerEvent::Move, a.padAt(2, 0).x(), a.padAt(2, 0).y()});
    a.settle(0.3);
    a.png("01-kit-pad-under-the-pointer.png");
    int had = F->swap.swaps;
    size_t undo0 = a.song()->history().undoSteps().size();
    a.click(a.padAt(2, 2));  // the swap box of pad 3 (Snare)
    check(a.swapped(had), "a click on a pad's swap box swaps it");
    const Value p2 = a.pad(1, 2);
    std::printf("     Snare -> %s (%s)   %s\n", txt(p2.get("name")).c_str(), txt(p2.get("type")).c_str(), a.note().c_str());
    check(sim::padKey(p2) != sim::padKey(sim::soundOfPad(Value()).pad) && txt(p2.get("name")) != "Snare" && txt(p2.get("type")) != "off", "the pad has another sound: " + txt(p2.get("name")));
    check(txt(p2.get("type")) == "snare" || txt(p2.get("type")) == "clap" || txt(p2.get("type")) == "rim", "and it is of the snare's kind (" + txt(p2.get("type")) + ")");
    check(txt(a.pad(1, 0).get("type")) == "kick" && txt(a.pad(1, 0).get("name")) == "Kick" && txt(a.pad(1, 6).get("name")) == "Closed hat", "the other pads are as they were");
    check(a.song()->history().undoSteps().size() == undo0 + 1, "one undo step (" + std::to_string(a.song()->history().undoSteps().size() - undo0) + ")");
    check(dev::pads::selected(a.dock()->instPanel()->state()) == 2, "the swapped pad is the one the dials show (" + std::to_string(dev::pads::selected(a.dock()->instPanel()->state())) +
                                                                          ", the song: " + fm::json::toText(a.track(1).get("inst").get("psel")) + ")");
    check(a.note().find("like Snare") != std::string::npos, "a small line says what came and how alike it is: " + a.note());
    a.png("02-kit-pad-swapped.png");
    // the next one, then back
    had = F->swap.swaps;
    a.click(a.padAt(2, 2));
    a.swapped(had);
    const Value p2b = a.pad(1, 2);
    check(sim::padKey(p2b) != sim::padKey(p2) && txt(p2b.get("type")) != "off", "again: the next similar sound, " + txt(p2b.get("name")));
    had = F->swap.swaps;
    a.click(a.padAt(2, 3));
    a.swapped(had);
    check(sim::padKey(a.pad(1, 2)) == sim::padKey(p2), "the left arrow: one step back, " + txt(a.pad(1, 2).get("name")));
    had = F->swap.swaps;
    a.click(a.padAt(2, 2), 0, 1, kShift);
    a.swapped(had);
    check(txt(a.pad(1, 2).get("type")) == "snare" && txt(a.pad(1, 2).get("name")) == "Snare" && a.pad(1, 2).get("tune").num() == 0, "and once more: the first sound itself");
    had = F->swap.swaps;
    a.click(a.padAt(2, 2), 0, 1, kShift);
    a.settle(0.5);
    check(F->swap.swaps == had && a.note().find("first sound") != std::string::npos, "further back there is nothing: " + a.note());

    // ---- its menu: the list, lock
    a.click(a.padAt(2, 0), 1);
    check(a.find("Next similar sound") && a.find("Lock this pad") && a.find("Swap all pads for similar sounds"), "a right click on a pad opens the swap menu");
    a.png("03-pad-menu.png");
    int rows = 0;
    std::string third;
    SkRect thirdAt = SkRect::MakeEmpty();
    {
      std::function<void(ui::View*)> go = [&](ui::View* v) {
        if (v->hidden()) return;
        if (v->describe().find("% alike") != std::string::npos) {
          ++rows;
          for (ui::View* q = v->parent(); q && rows == 3 && third.empty(); q = q->parent()) { third = q->describe(); thirdAt = q->winRect(); }
          return;
        }
        for (auto& k : v->children()) go(k.get());
      };
      go(a.app->ui().topLayer());
    }
    check(rows >= 8, "it lists the most similar sounds with how alike they are (" + std::to_string(rows) + " rows)");
    had = F->swap.swaps;
    if (!third.empty()) a.click({thirdAt.centerX(), thirdAt.centerY()});  // (two rows may have one name: by its place)
    a.swapped(had);
    check(sim::padKey(a.pad(1, 2)) != sim::padKey(p2) && sim::padKey(a.pad(1, 2)) != sim::padKey(p2b) && third.find(txt(a.pad(1, 2).get("name"))) != std::string::npos,
          "the third row of the list puts that sound on the pad: " + txt(a.pad(1, 2).get("name")) + " <- " + third);
    a.click(a.padAt(2, 0), 1);
    check(a.find("Back to the first sound: Snare") != nullptr, "the menu names the first sound");
    a.pick("Back to the first sound: Snare");
    a.settle(0.4);
    check(txt(a.pad(1, 2).get("name")) == "Snare", "and brings it back");
    a.click(a.padAt(5, 0), 1);
    a.pick("Lock this pad");
    a.settle(0.3);
    check(a.pad(1, 5).get("lock").isBool() && a.pad(1, 5).get("lock").boolean() && F->swap.locked(5), "Lock this pad locks pad 6 (Low tom)");

    // ---- the whole kit
    ui::View* pill = a.inApp("Similar sounds: swap every pad for a sound like the one it has (the arrows go back and on, right-click for more; locked pads stay)");
    check(pill != nullptr, "the Drum kit has the similar button beside its presets");
    const Value before = a.track(1).get("inst").get("pads");
    undo0 = a.song()->history().undoSteps().size();
    had = F->swap.swaps;
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()});
    check(a.swapped(had), "the button swaps the kit");
    const Value after = a.track(1).get("inst").get("pads");
    int changed = 0, kinds = 0;
    for (int i = 0; i < 16; ++i) {
      const bool diff = sim::padKey(before.at((size_t)i)) != sim::padKey(after.at((size_t)i)) || txt(after.at((size_t)i).get("type")) == "smp";
      changed += diff;
      std::printf("     pad %2d  %-12s -> %-22s %s\n", i + 1, txt(before.at((size_t)i).get("name")).c_str(), txt(after.at((size_t)i).get("name")).c_str(), txt(after.at((size_t)i).get("type")).c_str());
    }
    const std::string k0 = txt(after.at(0).get("type"));
    kinds += k0 == "kick" || k0 == "kd";
    check(changed == 15 && sim::padKey(before.at(5)) == sim::padKey(after.at(5)) && txt(after.at(5).get("name")) == "Low tom", "15 pads have new sounds, the locked one kept its own");
    check(kinds == 1, "the kick pad got another kick (" + k0 + ")");
    check(a.song()->history().undoSteps().size() == undo0 + 1, "one undo step for the whole kit");
    check(a.note().find("15 pads swapped") != std::string::npos && a.note().find("1 locked") != std::string::npos, "the line: " + a.note());
    a.png("04-kit-swapped.png");
    cmds.run("edit.undo");
    a.settle(0.4);
    bool back = true;
    for (int i = 0; i < 16; ++i) back &= sim::padKey(a.pad(1, i)) == sim::padKey(before.at((size_t)i));
    check(back, "Undo brings the old kit back");
    cmds.run("edit.redo");
    a.settle(0.4);
    had = F->swap.swaps;
    cmds.run("similar.prev");
    a.swapped(had);
    back = true;
    for (int i = 0; i < 16; ++i) back &= sim::padKey(a.pad(1, i)) == sim::padKey(before.at((size_t)i));
    check(back, "Previous on the kit: every pad is at its first sound again");
    // the kit's own menu
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()}, 1);
    check(a.find("All pads back to their first sounds") && a.find("Keep this kit as the first sounds"), "a right click on the button: the kit's menu");
    a.png("05-kit-menu.png");
    { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
    a.settle(0.3);

    // ---- an instrument's presets
    a.show(2);
    P = a.dock()->instPanel();
    check(P && P->def().type == "kick", "the Kick designer shows");
    pill = a.inApp("Similar sound: swap to the preset that sounds most like this one (the arrows go back and on, right-click for the list)");
    check(pill != nullptr, "it has the similar button beside its presets");
    const std::string pre0 = P ? P->state().preset : "";
    const Value inst0 = a.track(2).get("inst");
    had = F->swap.swaps;
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()});
    check(a.swapped(had), "a click swaps the preset");
    P = a.dock()->instPanel();
    const std::string pre1 = P ? P->state().preset : "";
    std::printf("     preset %s -> %s   %s\n", pre0.c_str(), pre1.c_str(), a.note().c_str());
    check(!pre1.empty() && pre1 != pre0 && txt(a.track(2).get("inst").get("preset")) == "kick", "another preset of the Kick designer: " + pre1);
    a.png("06-preset-swapped.png");
    // the arrows beside the sign (Ilja, 25 Dec 2026): on, and back
    auto arrow = [&](int dir) {
      // the button itself: the hint line shows the same words while the pointer rests on it
      pill = a.inApp("Similar sound: swap to the preset that sounds most like this one (the arrows go back and on, right-click for the list)", true);
      const int n = F->swap.swaps;
      if (pill) a.click({pill->winRect().centerX() + dir * 13 * pill->winScale(), pill->winRect().centerY()});
      a.swapped(n);
      return a.dock()->instPanel()->state().preset;
    };
    const std::string onward = arrow(1), back1 = arrow(-1);
    check(onward != pre1 && onward != pre0 && back1 == pre1, "the right arrow goes on, the left one back: " + pre1 + " > " + onward + " > " + back1);
    had = F->swap.swaps;
    cmds.run("similar.next");
    a.swapped(had);
    P = a.dock()->instPanel();
    const std::string pre2 = P ? P->state().preset : "";
    check(!pre2.empty() && pre2 != pre1 && pre2 != pre0, "the command goes on to the next: " + pre2);
    had = F->swap.swaps;
    cmds.run("similar.first");
    a.settle(0.5);
    P = a.dock()->instPanel();
    check(P && P->state().preset == pre0 && sim::instKey(a.track(2).get("inst")) == sim::instKey(inst0), "Back to the First Sound: the first preset again");
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()}, 1);
    check(a.find("Most similar") != nullptr, "its menu lists the most similar presets");
    a.png("07-preset-menu.png");
    { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
    a.settle(0.3);
    // the dials moved: what they stand at is listened to once, and it is what Back returns to
    P = a.dock()->instPanel();
    if (P) {
      std::string key;
      P->eachDial([&](const std::string& k, const ui::View*) { if (key.empty() && k != "gain") key = k; });
      const double v0 = P->state().v.count(key) ? P->state().v.at(key) : 0;
      P->setValue(key, v0 + (v0 > 0.5 ? -0.31 : 0.31));
      a.settle(0.4);
      const Value own = a.track(2).get("inst");
      check(sim::instKey(own) != sim::instKey(inst0), "a dial moved (" + key + "): the sound is its own now");
      had = F->swap.swaps;
      const int heard = F->listener.heard;
      cmds.run("similar.next");
      check(a.swapped(had), "the swap waits until Fortuan has listened to it");
      check(F->listener.heard == heard + 1, "it listened to exactly that one sound");
      P = a.dock()->instPanel();
      check(P && !P->state().preset.empty(), "and went to the preset most like it: " + (P ? P->state().preset : ""));
      cmds.run("similar.first");
      a.settle(0.5);
      check(sim::instKey(a.track(2).get("inst")) == sim::instKey(own), "Back to the First Sound: the own settings again");
    }

    // ---- samples of the library: a pad, the Sampler, audio clips
    smp::SamplesFeature* sf = a.app->samples();
    const std::string dir = sampleFolder(out);
    check(sf && sf->lib.addFolder(dir) == 20, "20 samples in a folder of the library");
    sf->lib.listenNow();
    check(sf->lib.todo() == 0, "the library has listened to them");
    a.show(1);
    sim::Target t;
    t.kind = sim::Target::Pad;
    t.pad = 6;  // Closed hat
    bool pending = false;
    std::string hatKey, hatName;
    for (auto& r : F->swap.list(t, 400, &pending)) if (r.from == "Samples" && starts(r.name, "hat-") && hatKey.empty()) { hatKey = r.key; hatName = r.name; }
    check(!hatKey.empty(), "the hat pad's list holds hats of the sample library");
    had = F->swap.swaps;
    F->swap.choose(t, hatKey);
    a.swapped(had);
    const Value hp = a.pad(1, 6);
    check(txt(hp.get("type")) == "smp" && !txt(hp.get("buf")).empty() && hp.get("e").num() > 0.05 && txt(hp.get("name")) == hatName && a.song()->audio.count(txt(hp.get("buf"))),
          "a sample on the pad: " + hatName + ", brought into the song");
    const size_t bufs = a.song()->audio.size();
    had = F->swap.swaps;
    F->swap.first({t});
    a.settle(0.4);
    F->swap.choose(t, hatKey);
    a.swapped(had);
    check(a.song()->audio.size() == bufs && txt(a.pad(1, 6).get("buf")) == txt(hp.get("buf")), "the same sample a second time is not brought in twice");
    F->swap.first({t});
    a.settle(0.4);
    check(txt(a.pad(1, 6).get("name")) == "Closed hat" && txt(a.pad(1, 6).get("type")) == "chat", "and the pad's first sound comes back");
    // the Sampler
    a.show(3);
    P = a.dock()->instPanel();
    check(P && P->def().type == "sampler", "the Sampler shows");
    pill = a.inApp("Similar sound: swap the sample for one of your samples that sounds like it (the arrows go back and on, right-click for the list)");
    check(pill != nullptr, "it has the similar button, for its sample");
    const std::string buf0 = txt(a.track(3).get("inst").get("buf"));
    had = F->swap.swaps;
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()});
    check(a.swapped(had), "a click swaps the Sampler's sample (after listening to the Sampler once)");
    const std::string buf1 = txt(a.track(3).get("inst").get("buf"));
    std::printf("     sampler buf '%s' -> '%s'   %s\n", buf0.c_str(), buf1.c_str(), a.note().c_str());
    check(!buf1.empty() && buf1 != buf0 && buf1[0] != '@' && a.song()->audio.count(buf1), "it plays a sample of the library now");
    had = F->swap.swaps;
    if (pill) a.click({pill->winRect().centerX(), pill->winRect().centerY()}, 0, 1, kShift);
    a.settle(0.5);
    check(txt(a.track(3).get("inst").get("buf")) == buf0, "Shift-click: its first sample again");
    // an audio clip
    a.app->arrangement()->selectTrack(4);
    smp::Sample one;
    check(sampleNamed(sf->lib, "kick-2", &one), "kick-2 is in the library");
    std::string why;
    check(sf->sampleHost.insert(one, &why), "it goes onto the audio track: " + why);
    a.settle(0.4);
    const std::string clip = a.song()->tracks[4].clips.empty() ? "" : a.song()->tracks[4].clips[0].id;
    const std::string cbuf0 = clip.empty() ? "" : a.song()->tracks[4].clips[0].buf;
    check(!clip.empty(), "the clip is on the audio track");
    if (!clip.empty()) {
    a.show(4);
    a.app->arrangement()->select({clip}, false);
    a.settle(0.3);
    undo0 = a.song()->history().undoSteps().size();
    had = F->swap.swaps;
    cmds.run("similar.next");
    check(a.swapped(had), "Swap for the Next Similar Sound works on the selected audio clip");
    const song::Clip c1 = a.song()->tracks[4].clips[0];
    std::printf("     clip kick-2 -> %s   %s\n", c1.name.c_str(), a.note().c_str());
    check(c1.buf != cbuf0 && starts(c1.name, "kick-") && c1.name != "kick-2" && c1.id == clip, "the clip plays another kick of the library: " + c1.name);
    check(a.song()->history().undoSteps().size() == undo0 + 1, "one undo step");
    had = F->swap.swaps;
    cmds.run("similar.prev");
    a.swapped(had);
    check(a.song()->tracks[4].clips[0].buf == cbuf0 && starts(a.song()->tracks[4].clips[0].name, "kick-2"), "Previous: the clip's first sound again (" + a.song()->tracks[4].clips[0].name + ", " + a.note() + ")");
    }
    // a loop stays a loop
    check(sampleNamed(sf->lib, "loop-120bpm-1", &one), "a loop is in the library");
    a.app->arrangement()->selectTrack(0);  // an instrument track: the loop gets an audio track of its own
    sf->sampleHost.insert(one, &why);
    a.settle(0.4);
    std::string loop;
    for (size_t ti = 0; ti < a.song()->tracks.size(); ++ti)
      for (auto& c : a.song()->tracks[ti].clips) if (starts(c.name, "loop-")) { loop = c.id; a.show((int)ti); }
    a.app->arrangement()->select({loop}, false);
    had = F->swap.swaps;
    cmds.run("similar.next");
    a.swapped(had);
    std::string ln;
    for (auto& tr : a.song()->tracks) for (auto& c : tr.clips) if (c.id == loop) ln = c.name;
    check(starts(ln, "loop-") && ln != "loop-120bpm-1", "a loop is swapped for another loop: " + ln);
    // a Sampler made from a sound of the song (To Sampler): its one zone is swapped
    check(a.app->arrangement()->sampleToSampler && a.app->arrangement()->sampleToSampler("kick-2", cbuf0), "To Sampler makes a Sampler of kick-2");
    a.settle(0.4);
    const int zt = (int)a.song()->tracks.size() - 1;
    a.app->arrangement()->select({}, false);  // no clip selected: the lower panel shows the devices again
    a.show(zt);
    had = F->swap.swaps;
    cmds.run("similar.next");
    a.swapped(had);
    const Value zone = a.track(zt).get("inst").get("npz").at(0);
    std::printf("     zone kick-2 -> %s   %s\n", txt(zone.get("name")).c_str(), a.note().c_str());
    check(a.track(zt).get("inst").get("npz").size() == 1 && txt(zone.get("f")) != cbuf0 && starts(txt(zone.get("name")), "kick-") && txt(zone.get("name")) != "kick-2",
          "its zone plays another kick: " + txt(zone.get("name")));
    check(a.song()->audioDir().empty() || fs::exists(fs::path(a.song()->audioDir()).parent_path() / (txt(zone.get("f")) + ".wav")), "and the zone's file is where the engine reads it");
    cmds.run("similar.first");
    a.settle(0.5);
    check(txt(a.track(zt).get("inst").get("npz").at(0).get("f")) == cbuf0, "Back to the First Sound: kick-2 again");
    // the hint line says what a press on a pad's boxes does
    a.show(1);
    a.app->pointer({PointerEvent::Move, 700, 300});
    a.settle(0.8);
    {
      ui::View* pic = a.dock()->instPanel()->picture();
      const SkRect w = pic->winRect();
      const SkPoint sw = a.padAt(2, 2), pd = a.padAt(2, 0);
      const float k = pic->bounds().width() / w.width();  // (the device panel may be drawn smaller than it is)
      const std::string h1 = pic->hintAt({(sw.x() - w.left()) * k, (sw.y() - w.top()) * k}), h2 = pic->hintAt({(pd.x() - w.left()) * k, (pd.y() - w.top()) * k});
      std::printf("     picture %g x %g at %g,%g  bounds %g x %g  k %g  swap box %g,%g\n", w.width(), w.height(), w.left(), w.top(), pic->bounds().width(), pic->bounds().height(), k, sw.x(), sw.y());
      check(h1.find("similar sound") != std::string::npos && h2.find("play this pad") != std::string::npos, "the hint line names the swap box and the pad: " + h1 + " | " + h2);
    }
    // ---- nothing runs by itself
    a.settle(6);
    const long f0 = a.frames;
    const int r0 = F->listener.renders;
    a.settle(2);
    check(a.frames - f0 <= 2 && F->listener.renders == r0, "afterwards nothing is drawn or rendered by itself (" + std::to_string(a.frames - f0) + " frames in two seconds)");
    // ---- kept with the song
    a.show(1);
    had = F->swap.swaps;
    t.pad = 0;
    F->swap.step({t}, 1);
    a.swapped(had);
    check(F->swap.firstName(t) == "Kick" && txt(a.pad(1, 0).get("name")) != "Kick", "the kick pad is swapped before the song is saved: " + txt(a.pad(1, 0).get("name")));
    std::string err;
    check(a.song()->save(file, err), "the song saves " + err);
  }
  App b(out, file);
  for (int i = 0; i < 20; ++i) { b.settle(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  b.show(1);
  sim::Target t;
  t.kind = sim::Target::Pad;
  t.pad = 0;
  check(b.sim() && b.sim()->swap.firstName(t) == "Kick" && b.sim()->swap.locked(5), "after a new start the pad still knows its first sound, and the lock is there");
  const int had = b.sim()->swap.swaps;
  b.sim()->swap.first({t});
  b.settle(0.5);
  check(b.sim()->swap.swaps == had + 1 && txt(b.pad(1, 0).get("name")) == "Kick" && txt(b.pad(1, 0).get("type")) == "kick", "and goes back to it");
  check(fs::exists(out + "/state/similar.json"), "what this computer listened to is kept in similar.json");
  b.png("08-after-restart.png");
}

// ---------------------------------------------------------------- what comes with the app
void prints(const std::string& out, const std::string& to) {
  App a(out, songFile(out));
  for (int i = 0; i < 50; ++i) { a.settle(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  sim::Book book("");
  sim::Listener L(*a.app, book);
  L.later = [&](double) {};
  std::vector<sim::Sound> pads;
  for (auto& c : sim::padChoices()) { sim::Sound s; s.key = c.key; s.pad = c.sound; pads.push_back(s); }
  auto t0 = std::chrono::steady_clock::now();
  L.want(pads, false);
  a.waitFor([&] { L.pump(); return L.waiting() == 0; }, 900);
  std::printf("%zu drum sounds: %.1f s, %d renders, %d heard\n", pads.size(), since(t0), L.renders, L.heard);
  for (auto& c : sim::padChoices()) if (!book.has(c.key)) std::printf("     silent: %s (%s)\n", c.name.c_str(), c.from.c_str());
  size_t all = 0;
  for (auto& d : dev::Catalog::get().instruments()) {
    const auto cs = sim::presetChoices(d, nullptr);
    if (cs.empty()) continue;
    std::vector<sim::Sound> ss;
    for (auto& c : cs) ss.push_back(sim::soundOfInst(c.inst));
    const int h0 = L.heard;
    t0 = std::chrono::steady_clock::now();
    L.want(ss, false);
    a.waitFor([&] { L.pump(); return L.waiting() == 0; }, 900);
    std::printf("%-12s %3zu presets: %6.2f s, %d heard\n", d.type.c_str(), ss.size(), since(t0), L.heard - h0);
    for (auto& c : cs) if (!book.has(c.key)) std::printf("     silent: %s\n", c.name.c_str());
    all += ss.size();
  }
  std::ofstream f(to, std::ios::binary);
  f << book.text(true);
  check(f.good() && book.size() > 1500, std::to_string(book.size()) + " prints of " + std::to_string(all + pads.size()) + " sounds written to " + to);
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "similar-out", to;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--prints" && i + 1 < argc) to = argv[++i];
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
#ifdef FN_ENGINE
  song::useThalamus(argv[0]);
  if (!to.empty()) prints(out, to);
  else { pure(); whole(out); }
#else
  pure();
  std::printf("     (no engine in this build: the whole-app part is left out)\n");
#endif
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
