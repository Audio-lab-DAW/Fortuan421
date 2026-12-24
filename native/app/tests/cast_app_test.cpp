// Fortuan Native: Ballistic's casts in the whole app, with real clicks: the panel's Source, a sound from a file, from the song,
// dropped on the picture and from a clip's menu, heard through 421Thalamus; undo, save and open again.
//   fortuan_native_cast_app_test --out DIR     (exit 0 = every check passed)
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
#include "devices/cast.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "files/audio.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "rest/casts.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
namespace cast = dev::cast;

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
  std::vector<std::string> files;  // what the next file dialog gives
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(files); }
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
// a tone whose overtones fall away: pluck dies out, the other one swells and stays, with a vibrato
std::vector<float> sound(double hz, double sec, bool pluck, double sr = 44100) {
  std::vector<float> x((size_t)(sec * sr));
  double ph = 0;
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = i / sr;
    ph += 6.283185307179586 * hz * (pluck ? 1 + .01 * std::exp(-t * 20) : 1 + .006 * std::sin(6.2831853 * 5 * t)) / sr;
    double v = 0;
    for (int h = 1; h <= 9; ++h) v += std::sin(h * ph) / h * (pluck ? std::exp(-t * h * 1.4) : h % 2 ? 1 : .15 + .1 * t);
    const double end = std::min(1., (sec - t) / .01);
    x[i] = (float)(.4 * v * (pluck ? std::exp(-t * 1.8) : std::min(1., t / .06)) * end);
  }
  return x;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "cast-app-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out + "/state");
  song::useThalamus(argv[0]);
  auto wav = [&](const std::string& name, const std::vector<float>& x, double sr = 44100) {
    files::Pcm p;
    p.L = p.R = x;
    p.sr = sr;
    std::string err;
    files::WriteOpts o;
    check(files::writeAudio(out + "/" + name, p, o, err), "wrote " + name + " " + err);
    return out + "/" + name;
  };
  const std::string word = dev::cast::kShownName;
  const auto& cat = dev::Catalog::get();
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 2200, H = 1000;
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
                            fm::makeArr({track("t1", dev::newInst(*cat.inst("venom"))), track("t2", dev::newInst(*cat.inst("venom"))), track("t3", dev::newInst(*cat.inst("saw")))})), "Casts");
    std::string err;
    check(s.save(out + "/start.421", err), "the song is saved " + err);
  }
  check(app->openSong(out + "/start.421"), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  auto* D = app->devicesDock();
  auto* A = app->arrangement();
  auto& E = A->engine();
  auto S = [&] { return A->song(); };
  auto ready = [&] { settle(0.5); for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02); };
  auto show = [&](int t) { A->selectTrack(t); ready(); };
  auto inst = [&](int t) { return S()->value().get("tracks").at(t).get("inst"); };
  auto casts = [&] { return S()->value().get("casts"); };
  auto number = [&](int i) { return (long long)casts().at(i).get("k").num(); };
  auto panel = [&] { return D->chain()->panel("inst"); };
  auto click = [&](SkPoint a, int button = 0) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), button, 1, 0});
    app->pointer({PointerEvent::Up, a.x(), a.y(), button, 1, 0});
  };
  std::function<void(ui::View*, const std::string&, std::vector<ui::View*>&)> all = [&](ui::View* v, const std::string& what, std::vector<ui::View*>& o) {
    if (v->hidden()) return;
    if (v->describe() == what) { o.push_back(v); return; }
    for (auto& k : v->children()) all(k.get(), what, o);
  };
  auto find = [&](const std::string& what, int nth = 0) -> ui::View* {  // in the top window first, then in the dock
    auto ls = app->ui().layers();
    for (size_t i = ls.size(); i-- > 0;) { std::vector<ui::View*> o; all(ls[i], what, o); if ((int)o.size() > nth) return o[nth]; }
    std::vector<ui::View*> o;
    all(D, what, o);
    return (int)o.size() > nth ? o[nth] : nullptr;
  };
  auto clickOn = [&](const std::string& what, int nth = 0) {
    ui::View* v = find(what, nth);
    check(v != nullptr, "'" + what + "' is there");
    if (!v) return;
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    settle(0.12);
  };
  auto shut = [&] { for (ui::View* l : app->ui().layers()) app->ui().closeLayer(l); settle(.05); };
  // the blocks of a choice: their nth one, by the width its words take
  auto block = [&](const std::string& strip, float x) {
    ui::View* v = find("choice " + strip);
    check(v != nullptr, "the blocks '" + strip + "' are there");
    if (!v) return;
    const SkRect r = v->winRect();
    click({r.left() + x, r.bottom() - 10});
    settle(.12);
  };
  auto heard = [&] {  // until nothing is being listened to
    for (int i = 0; i < 400 && (rest::listening("t1", 0) || rest::listening("t1", 1) || rest::listening("t2", 0) || rest::listening("t2", 1)); ++i) settle(.02);
    settle(.1);
  };
  auto undo = [&] { A->undo(); settle(0.12); };
  auto level = [&](const char* t) {
    std::vector<std::pair<std::string, song::Meter>> m;
    float peak = 0;
    settle(.05);
    E.meters(m);  // what sounded before
    for (int i = 0; i < 40; ++i) {
      settle(1 / 60.0);
      m.clear();
      if (E.meters(m)) for (auto& [id, k] : m) if (id == t) peak = std::max({peak, k.l, k.r});
    }
    return peak;
  };
  auto quiet = [&] { settle(1.6); ready(); };
  constexpr float kTable = 20, kCast = 62;  // in the blocks Table | Cast

  // ================================================================================ the panel's Source
  const std::string pluck = wav("Pluck.wav", sound(220, 1.8, true)), voice = wav("Voice.wav", sound(196, 1.6, false));
  show(0);
  png("table.png");
  check(panel() && panel()->dial("ap") && !find("group Body") && find("group Table"), "with a table: its wave and its place, nothing of a recorded sound");
  block("A source", kCast);
  check(find("From a sound\xE2\x80\xA6") != nullptr && casts().size() == 0, "Cast with none in the song: the list opens");
  png("cast-list-empty.png");
  shut();
  check(find("group Table") != nullptr, "and the table stays until there is one");
  host.files = {pluck};
  D->castAsk("t1", 0, "file");
  check(rest::listening("t1", 0) || casts().size() == 1, "a file is listened to");
  heard();
  ready();
  check(casts().size() == 1 && casts().at(0).get("name").str() == "Pluck" && inst(0).get("acn").num() == number(0), "the sound is a cast of the song and oscillator A plays it");
  check(!inst(1).get("acn").isNum() || inst(1).get("acn").num() == 0, "the other Ballistic does not");
  check(find("group Body") && find("group Attack") && find("group Loop") && find("group Curves") && !find("group Table"), "its own groups stand in the panel");
  check(find("Pluck \xE2\x96\xBE") != nullptr, "its name stands under Source");
  png("cast.png");
  quiet();
  E.note("t1", true, 57, .8f);
  const float loud = level("t1");
  E.note("t1", false, 57, 0);
  check(loud > .003f, "it is heard (" + std::to_string(loud) + ")");
  check(!S()->wavPath(std::string(casts().at(0).get("aid").str())).empty(), "the recording is the song's audio");
  undo();
  check(casts().size() == 0 && cast::playing(inst(0)) == 0 && find("group Table"), "undo takes it away in one step");
  A->redo();
  ready();
  check(casts().size() == 1 && cast::playing(inst(0)) == number(0) && find("group Body"), "redo brings it back");

  // ---- its dials
  if (auto* p = panel()) {
    ui::Dial* speed = p->dial("acs");
    check(speed && std::fabs(p->state().get(p->def(), "acs") - 1) < 1e-6, "Speed starts at one");
    if (speed) speed->setValue(1, true);
    settle(.6);
    check(std::fabs(inst(0).get("acs").num() - 4) < 1e-6, "Speed goes into the song");
    check(E.loading() == false, "without a new scene");
    ui::Dial* place = p->dial("ap");
    check(place && place->winRect().width() > 0 && !place->hidden(), "the place's dial is the one that shows");
    ui::Slider* curve = p->slider("acp");
    if (curve) curve->setValue((float)p->def().param("acp")->toNorm(0), true);
    settle(.6);
    check(std::fabs(inst(0).get("acp").num()) < .02, "the pitch curve can be turned off");
  }
  block("A loop", 124);
  check(inst(0).get("aco").num() == 2, "a loop both ways");
  block("A body", 80);
  check(inst(0).get("acm").num() == 1, "Hold");
  block("A source", kTable);
  check(cast::playing(inst(0)) == 0 && casts().size() == 1 && find("group Table"), "back to the table, the cast stays in the song");
  block("A source", kCast);
  check(cast::playing(inst(0)) == number(0) && inst(0).get("aco").num() == 2, "and to the same cast with its loop");

  // ---- oscillator B: a file dropped on the picture; then a sound of the song
  panel()->selectTab(1);
  settle(.1);
  const SkRect pic = panel()->picture()->winRect();
  app->filesDropped({voice}, pic.centerX() * app->ui().zoom(), pic.centerY() * app->ui().zoom());
  heard();
  ready();
  check(casts().size() == 2 && casts().at(1).get("name").str() == "Voice" && cast::playing(inst(0), 1) == number(1) && cast::playing(inst(0)) == number(0), "a file dropped on the picture of B is B's cast");
  check(inst(0).get("bco").num() == 2, "a sound that goes on loops back and forth by itself");
  check(std::fabs(inst(0).get("bl").num() - .8) < 1e-9 && std::fabs(inst(0).get("al").num() - .8) < 1e-9, "B was down at 0: it is up now");
  png("cast-b.png");
  clickOn("Voice \xE2\x96\xBE");
  check(find("Pluck") && find("From a sound\xE2\x80\xA6"), "its list has the song's casts");
  png("cast-list.png");
  clickOn("Pluck");
  check(cast::playing(inst(0), 1) == number(0), "another one picked from the list");
  undo();
  check(cast::playing(inst(0), 1) == number(1), "undo");
  const auto samples = D->samples();
  check(samples.size() == 2, "both recordings are the song's");
  if (!samples.empty()) {
    show(1);
    D->castAsk("t2", 0, "audio:" + std::string(casts().at(0).get("aid").str()));
    heard();
    check(casts().size() == 3 && cast::playing(inst(1)) == number(2) && casts().at(2).get("aid").str() == casts().at(0).get("aid").str(), "a sound of the song is not copied");
    check(D->samples().size() == 2, "no new audio for it");
  }
  // ---- silence is no sound
  host.files = {wav("Silence.wav", std::vector<float>(44100, 0.f))};
  D->castAsk("t2", 0, "file");
  heard();
  check(casts().size() == 3 && !rest::listening("t2", 0), "silence makes no cast");

  // ---- the matrix knows it
  check(std::string(dev::ballisticSource(15)) == "A pitch curve" && std::string(dev::ballisticSource(20)) == "B place" && std::string(dev::ballisticTarget(21)) == "A speed" && std::string(dev::ballisticTarget(22)) == "B speed",
        "the matrix names what a recorded sound gives and takes");

  // ================================================================================ from a clip
  {
    int at = -1;
    std::string err;
    const std::string clip = S()->addAudioClip(-1, std::string(casts().at(0).get("aid").str()), 0, "Pluck clip", &at);
    A->edited(true);
    ready();
    auto run = [&](const std::string& entry, const std::string& kid) {
      for (auto& m : A->clipMenuBuild(clip, {})) {
        if (m.label != entry) continue;
        if (kid.empty() && m.run) { m.run(); return true; }
        for (auto& k : m.kids) if (k.label == kid && k.run) { k.run(); return true; }
      }
      return false;
    };
    std::string low = word;
    low[0] = (char)std::tolower((unsigned char)low[0]);
    check(run("To a Ballistic " + low, "t2, oscillator B"), "an audio clip's menu offers the song's Ballistic tracks");
    heard();
    check(casts().size() == 4 && cast::playing(inst(1), 1) == number(3) && casts().at(3).get("name").str() == "Pluck clip", "and its oscillator B plays the clip's sound");
    const size_t n = S()->tracks.size();
    check(run("To a Ballistic " + low, "On a new track"), "and a new track");
    for (int i = 0; i < 300 && S()->tracks.size() == n; ++i) settle(.02);
    settle(.1);
    check(S()->tracks.size() == n + 1 && casts().size() == 5, "a new Ballistic track with it");
    int made = -1;
    for (size_t i = 0; i < S()->tracks.size(); ++i) if (cast::playing(inst((int)i)) == number(4)) made = (int)i;
    check(made >= 0, "which plays it");
    undo();
    check(S()->tracks.size() == n && casts().size() == 4, "one undo step");
  }

  // ================================================================================ saved and opened again
  {
    std::string err;
    show(0);
    const std::string before = [&] { std::string s; for (size_t i = 0; i < casts().size(); ++i) s += std::to_string(number((int)i)) + " "; return s; }();
    check(S()->save(out + "/casts.421", err), "saved " + err);
    check(app->openSong(out + "/casts.421"), "opened again");
    show(0);
    std::string after;
    for (size_t i = 0; i < casts().size(); ++i) after += std::to_string(number((int)i)) + " ";
    check(after == before && cast::playing(inst(0)) == number(0) && cast::playing(inst(0), 1) == number(1), "the song has its casts and plays them");
    check(!S()->wavPath(std::string(casts().at(0).get("aid").str())).empty(), "with the recording, to listen to it again");
    check(std::fabs(inst(0).get("acs").num() - 4) < 1e-6 && inst(0).get("acm").num() == 1, "and their dials");
    quiet();
    E.note("t1", true, 57, .8f);
    const float l = level("t1");
    E.note("t1", false, 57, 0);
    check(l > .003f, "and is heard (" + std::to_string(l) + ")");
    png("opened.png");
  }
  // ---- a preset from before has no cast
  if (auto* p = panel()) {
    p->applyPreset(1);
    settle(.3);
    check(cast::playing(inst(0)) == 0 && cast::playing(inst(0), 1) == 0 && find("group Table"), "a preset without a cast plays its tables");
  }
  std::printf("casts in the app: %d checks, %d failed\n", gChecks, gFails);
  std::fflush(stdout);
  return gFails ? 1 : 0;
}
