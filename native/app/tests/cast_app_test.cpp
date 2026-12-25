// Fortuan Native: Ballistic's casts in the whole app, with real clicks: the panel's Source, a sound from a file, from the song,
// dropped on the picture and from a clip's menu, heard through 421Thalamus; undo, save and open again.
//   fortuan_native_cast_app_test --out DIR     (exit 0 = every check passed)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>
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

  // ================================================================================ the Blend window
  auto dial = [&]() -> ui::Dial* { return static_cast<ui::Dial*>(find("dial")); };
  auto sheet = [&](const char* id) { return rest::findSheet(id); };
  auto part = [&](const char* k) { return std::string(casts().at(casts().size() - 1).get("mix").get("parts").get(k).str()); };
  auto mixOf = [&] { return casts().at(casts().size() - 1).get("mix"); };
  auto recordOf = [&](long long n) { for (size_t i = 0; i < casts().size(); ++i) if (number((int)i) == n) return casts().at(i); return Value(); };
  auto drag = [&](SkPoint a, SkPoint b, bool let = true, uint32_t mods = 0) {
    app->pointer({PointerEvent::Move, a.x(), a.y(), 0, 1, mods});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, mods});
    for (int i = 1; i <= 8; ++i) { const SkPoint p = a + (b - a) * (i / 8.f); app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, mods}); settle(1 / 60.); }
    if (let) { app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, mods}); settle(.12); }
  };
  auto twice = [&](SkPoint a) { for (int n = 1; n <= 2; ++n) { app->pointer({PointerEvent::Move, a.x(), a.y()}); app->pointer({PointerEvent::Down, a.x(), a.y(), 0, n, 0}); app->pointer({PointerEvent::Up, a.x(), a.y(), 0, n, 0}); } settle(.12); };
  auto spot = [&](const std::string& what, float u, float v) { ui::View* q = find(what); check(q != nullptr, "'" + what + "' is there"); const SkRect r = q ? q->winRect() : SkRect(); return SkPoint{r.left() + u * r.width(), r.top() + v * r.height()}; };
  if (panel()) panel()->selectTab(0);
  settle(.1);
  const long long pluckN = number(0), voiceN = number(1);
  {
    clickOn("Pluck \xE2\x96\xBE");
    check(find("Blend two\xE2\x80\xA6") && find("Edit\xE2\x80\xA6"), "the list leads to both windows");
    clickOn("Blend two\xE2\x80\xA6");
    check(sheet("cast-blend") && find("waves of A") && find("waves of the blend"), "the Blend window opens");
    const Value before = S()->value();
    check(casts().size() == 4 && dial() && !dial()->enabled(), "opening it changes nothing; there is nothing to mix yet");
    png("blend-empty.png");
    clickOn("Choose \xE2\x96\xBE");
    clickOn("Voice");
    ready();
    check(casts().size() == 5 && casts().at(4).get("name").str() == "Pluck \xC3\x97 Voice 50" && cast::playing(inst(0)) == number(4), "two sounds chosen: their blend is in the song and plays");
    check(inst(0).get("acs").num() == 4 && inst(0).get("aco").num() == 2, "the oscillator's dials stay");
    check((long long)mixOf().get("a").num() == pluckN && (long long)mixOf().get("b").num() == voiceN, "it knows its sources");
    png("blend.png");
    quiet();
    E.note("t1", true, 57, .8f);
    const float l = level("t1");
    E.note("t1", false, 57, 0);
    check(l > .003f, "and is heard (" + std::to_string(l) + ")");
    // Mix: the picture at once, the song when the hand lets go
    const long long at50 = number(4);
    if (ui::Dial* m = dial()) {
      const SkRect r = m->winRect();
      const SkPoint a{r.centerX(), r.top() + 24};
      const size_t steps = S()->history().undoSteps().size();
      double made = 0, painted = 0;
      app->pointer({PointerEvent::Move, a.x(), a.y()});
      app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
      for (int i = 1; i <= 45; ++i) {
        app->pointer({PointerEvent::Move, a.x(), a.y() - (float)i, 0, 1, 0});
        settle(1 / 60.);
        made = std::max(made, app->ui().stats().tickMs);
        painted = std::max(painted, app->ui().stats().paintMs);
      }
      check(find("Pluck \xC3\x97 Voice 80") != nullptr, "the result follows the hand");
      check(number(4) == at50 && S()->history().undoSteps().size() == steps, "the song does not, until the hand lets go");
      png("blend-80.png");
      app->pointer({PointerEvent::Up, a.x(), a.y() - 45, 0, 1, 0});
      settle(.12);
      check(S()->history().undoSteps().size() == steps + 1 && casts().size() == 5 && std::fabs(mixOf().get("m").num() - .8) < 1e-3 && cast::playing(inst(0)) == number(4) && number(4) != at50, "then it is one undo step, in the place of the one before");
      std::printf("Mix dragged: at most %.2f ms a frame for the blend and its waves, %.2f ms to paint (without a graphics card)\n", made, painted);
    }
    undo();
    check(number(4) == at50 && cast::playing(inst(0)) == at50 && dial() && std::fabs(dial()->value() - .5) < 1e-3, "undo: the blend before, in the window too");
    A->redo();
    settle(.12);
    check(dial() && std::fabs(dial()->value() - .8) < 1e-3 && std::fabs(mixOf().get("m").num() - .8) < 1e-3, "redo");
    // the parts
    block("Attack", 100);
    check(part("attack") == "none" && !casts().at(4).get("at16").isStr(), "no attack");
    block("Tone", 12);
    check(part("tone") == "a", "the tone of A alone");
    block("Tone", 44);
    block("Pitch curve", 72);
    check(part("tone") == "mix" && part("pitch") == "b" && part("level") == "mix", "the pitch curve of B alone, the tone mixed again");
    block("Overtones", 60);
    check(mixOf().get("deep").boolean(), "Deep");
    block("Over time", 60);
    check(mixOf().get("time").size() == 4 && dial() && !dial()->enabled(), "from A to B over the sound: Mix rests");
    block("Over time", 165);
    check(find("mix over time") != nullptr, "drawn: its curve opens");
    twice(spot("mix over time", .5f, .25f));
    check(mixOf().get("time").size() == 6, "a point more");
    png("blend-drawn.png");
    block("Over time", 18);
    check(mixOf().get("time").size() == 0 && !find("mix over time") && dial() && dial()->enabled(), "even again");
    const long long kept = number(4);
    clickOn("Done");
    check(!sheet("cast-blend") && cast::playing(inst(0)) == kept && casts().size() == 5, "Done keeps it");
    // opened again where it was left, and left with Cancel
    D->castAsk("t1", 0, "blend");
    settle(.12);
    check(sheet("cast-blend") && dial() && std::fabs(dial()->value() - .8) < 1e-3 && find("Pluck \xE2\x96\xBE") && find("Voice \xE2\x96\xBE"), "it opens where it was left");
    if (ui::Dial* m = dial()) { const SkRect r = m->winRect(); drag({r.centerX(), r.top() + 24}, {r.centerX(), r.top() + 69}); }
    check(std::fabs(mixOf().get("m").num() - .5) < 1e-3 && number(4) != kept, "Mix back to the middle");
    clickOn("Cancel");
    check(!sheet("cast-blend") && casts().size() == 5 && number(4) == kept && cast::playing(inst(0)) == kept, "Cancel puts back the blend before");
    // a new one that is not wanted after all; its second sound from a file
    show(1);
    const Value was = inst(1);
    host.files = {wav("Reed.wav", sound(262, 1.2, false))};
    D->castAsk("t2", 0, "blend");
    settle(.12);
    clickOn("Choose \xE2\x96\xBE");
    ui::View* from = find("From a sound\xE2\x80\xA6");
    check(from != nullptr, "a sound can come from a file");
    if (from) { const SkRect r = from->winRect(); app->pointer({PointerEvent::Move, r.centerX(), r.centerY()}); settle(.5); }
    clickOn("Load a file\xE2\x80\xA6");
    for (int i = 0; i < 400 && casts().size() < 7; ++i) settle(.02);
    ready();
    check(casts().size() == 7 && casts().at(5).get("name").str() == "Reed" && cast::playing(inst(1)) == number(6) && number(6) > number(5), "it is listened to and blended");
    clickOn("Cancel");
    check(casts().size() == 6 && casts().at(5).get("name").str() == "Reed" && cast::playing(inst(1)) == cast::playing(was) && inst(1).get("al").num() == was.get("al").num() && inst(1).get("aco").num() == was.get("aco").num(),
          "Cancel: the oscillator plays what it played, the new sound stays in the song");
  }

  // ================================================================================ the Edit window
  {
    show(0);
    panel()->selectTab(1);
    settle(.1);
    clickOn("Voice \xE2\x96\xBE");
    clickOn("Edit\xE2\x80\xA6");
    check(sheet("cast-edit") && find("cycles") && find("pitch curve") && find("level curve") && find("waves"), "the Edit window opens");
    png("edit.png");
    auto voice = [&] { return cast::read(recordOf(cast::playing(inst(0), 1))); };
    auto plays = [&] { return cast::playing(inst(0), 1); };
    const cast::Cast c0 = voice();
    check(c0.cycles.size() > 4, "it has cycles (" + std::to_string(c0.cycles.size()) + ")");
    auto mark = [&](double u) { ui::View* v = find("cycles"); const SkRect r = v ? v->winRect() : SkRect(); const float k = v ? r.width() / v->bounds().width() : 1; return SkPoint{r.left() + (14 + (float)u * (v->bounds().width() - 28)) * k, r.bottom() - 20}; };
    // a mark is moved: a new number, the blend made of it goes on knowing it
    const size_t last = c0.pos.size() - 1;
    const double to = (c0.pos[last - 1] + c0.pos[last]) / 2;
    drag(mark(c0.pos[last]), mark(to));
    cast::Cast c1 = voice();
    check(plays() != voiceN && std::fabs(c1.pos[last] - to) < .01 && casts().size() == 6, "a mark drags its cycle to another place, in the same cast");
    check((long long)recordOf(cast::playing(inst(0))).get("mix").get("b").num() == plays(), "a blend made of it still finds it");
    undo();
    check(plays() == voiceN && std::fabs(voice().pos[last] - c0.pos[last]) < 1e-5, "undo");
    // some chosen by dragging above them, then a tool
    { const SkPoint a = mark(-.01), b = mark((c0.pos[2] + c0.pos[3]) / 2); const float up = find("cycles")->winRect().top() + 6; drag({a.x(), up}, {b.x(), up}); }
    check(find("3 of " + std::to_string(c0.cycles.size()) + " cycles") != nullptr, "three cycles chosen");
    png("edit-chosen.png");
    clickOn("Odd only");
    c1 = voice();
    auto even = [](const cast::Cast& c, size_t i) { double s = 0; for (size_t h = 2; h < c.cycles[i].a.size(); h += 2) s += std::hypot(c.cycles[i].a[h], c.cycles[i].b[h]); return s; };
    check(even(c1, 0) < .02 && even(c1, 2) < .02 && even(c1, 3) > .02, "the tool changed those three only");
    undo();
    clickOn("Halve");
    check(voice().cycles.size() == c0.cycles.size() - 1 && find("All " + std::to_string(c0.cycles.size() - 1) + " cycles"), "of three every second one goes; all count again");
    undo();
    for (const char* t : {"Normalize", "Line up", "Even only", "No fundamental", "Spread evenly", "Reverse", "Shuffle"}) { const long long n = plays(); clickOn(t); check(plays() != n && voice().cycles.size() == c0.cycles.size(), std::string(t) + " works"); }
    for (int i = 0; i < 7; ++i) undo();
    check(plays() == voiceN, "seven undo steps back");
    auto smoothed = [](const cast::Curve& now, const cast::Curve& was) {
      double d = 0;
      for (size_t i = 0; i < std::min(now.size(), was.size()); ++i) d += std::fabs(now[i].v - was[i].v);
      return now.size() == was.size() && d > .01;
    };
    // the curves
    clickOn("Flat");
    check(voice().pitch.size() == 2 && voice().pitch[0].v == 0 && voice().pitch[1].v == 0, "a flat pitch curve");
    twice(spot("pitch curve", .5f, .25f));
    check(voice().pitch.size() == 3 && voice().pitch[1].v > .1, "a double-click adds a point");
    drag(spot("pitch curve", .5f, .25f), spot("pitch curve", .6f, .75f));
    check(voice().pitch.size() == 3 && voice().pitch[1].v < -.1 && std::fabs(voice().pitch[1].at - .6) < .02, "it can be dragged");
    twice(spot("pitch curve", .6f, .75f));
    check(voice().pitch.size() == 2, "and taken away");
    clickOn("Full level");
    check(voice().level.size() == 2 && voice().level[0].v == 0, "full level");
    undo();
    clickOn("Smooth", 1);
    check(smoothed(voice().level, c0.level), "smooth");
    // listened to again with other settings
    if (auto* most = static_cast<ui::Slider*>(find("Slider"))) most->setValue(0, true);
    clickOn("Listen again");
    for (int i = 0; i < 400 && (voice().cycles.size() > 8 || !find("Listen again")); ++i) settle(.02);
    check(voice().cycles.size() <= 8 && voice().pitch.size() > 2 && voice().name == "Voice", "listened to again: eight cycles at most, its own curves back, its name kept");
    png("edit-again.png");
    // the 3D picture turns
    { const SkPoint a = spot("waves", .5f, .5f); drag(a, {a.x() + 60, a.y() + 30}); }
    png("edit-turned.png");
    const long long gone = plays();
    clickOn("Delete");
    check(plays() == 0 && !recordOf(gone).isObj(), "deleted: the oscillator plays its table again");
    png("edit-none.png");
    undo();
    check(plays() == gone && find("cycles"), "undo brings it back into the window");
    if (sheet("cast-edit")) sheet("cast-edit")->close();
    settle(.1);
  }
  {  // the blend's sources come through saving
    std::string err;
    check(S()->save(out + "/blend.421", err) && app->openSong(out + "/blend.421"), "saved and opened " + err);
    show(0);
    D->castAsk("t1", 0, "blend");
    settle(.12);
    check(dial() && std::fabs(dial()->value() - .8) < 1e-3 && dial()->enabled() && find("Pluck \xE2\x96\xBE") && find("Voice \xE2\x96\xBE"), "the Blend window opens with its sources and its Mix");
    // on a small screen both windows stand in sight as a whole
    const int w = 1280, h = 720;
    auto small = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, SkColorSpace::MakeSRGB()));
    for (const char* id : {"cast-blend", "cast-edit"}) {
      if (!sheet(id)) { D->castAsk("t1", 0, "edit"); }
      for (int i = 0; i < 12; ++i) { now += 1 / 60.; app->draw(small->getCanvas(), w, h, 1, now); }
      const SkRect r = sheet(id) ? sheet(id)->winRect() : SkRect::MakeXYWH(-1, -1, 1, 1);
      check(r.left() >= 0 && r.top() >= 0 && r.right() <= w && r.bottom() <= h, std::string(id) + " fits a small screen (" + std::to_string((int)r.left()) + ", " + std::to_string((int)r.top()) + " to " + std::to_string((int)r.right()) + ", " + std::to_string((int)r.bottom()) + ")");
      SkPixmap pm;
      SkFILEWStream f((out + "/small-" + id + ".png").c_str());
      if (small->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
      if (sheet(id)) sheet(id)->close();
    }
    settle(.1);
  }
  // ---- a preset from before has no cast
  if (auto* p = panel()) {
    p->applyPreset(1);
    settle(.3);
    check(cast::playing(inst(0)) == 0 && cast::playing(inst(0), 1) == 0 && find("group Table"), "a preset without a cast plays its tables");
  }
  // ================================================================================ the sounds that come with the app
  {
    const Value& own = cast::builtIns();
    std::set<long long> nums;
    int whole = 0, recorded = 0;
    for (size_t i = 0; i < own.size(); ++i) {
      const cast::Cast c = cast::read(own.at(i));
      nums.insert(c.number);
      recorded += !c.mix.isObj();
      dev::sound::CastShape pic;
      long long a = 0, b = 0;
      if (c.mix.isObj()) cast::Mix::read(c.mix, &a, &b);
      whole += c.number < 0 && c.cycles.size() > 2 && !c.name.empty() && cast::shape(Value(), c.number, pic) && pic.name == c.name && (!c.mix.isObj() || (cast::builtIn(a).isObj() && cast::builtIn(b).isObj()));
    }
    check(own.size() == 64 && whole == 64 && nums.size() == 64 && recorded == 39, "64 sounds come with the app, 39 of them recorded, each with its own number and a picture; the blends have their sources");
    size_t shelved = 0;
    for (const cast::Shelf& s : cast::shelves()) shelved += s.name.empty() || s.sounds.size() > 25 ? 0 : s.sounds.size();
    check(cast::shelves().size() == 5 && shelved == own.size(), "the menus list them by kind, 25 or fewer in one");
    const size_t had = casts().size();
    // ---- picked under Source
    show(1);
    D->castAsk("t2", 0, "own:-11");
    ready();
    check(cast::playing(inst(1)) == -11 && casts().size() == had && inst(1).get("aco").num() == 2 && find("Voice \xE2\x96\xBE"), "one picked from the list plays, goes on while a key is held, and leaves the song's list alone");
    check(dev::sound::ownCast(-11) && dev::sound::ownCast(-11)->name == "Voice", "the picture shows it");
    png("own.png");
    quiet();
    E.note("t2", true, 57, .8f);
    float l = level("t2");
    E.note("t2", false, 57, 0);
    check(l > .003f, "it is heard (" + std::to_string(l) + ")");
    clickOn("Voice \xE2\x96\xBE");
    auto over = [&](const char* row) {  // opens its list beside it
      ui::View* v = find(row);
      if (v) { const SkRect r = v->winRect(); app->pointer({PointerEvent::Move, r.centerX(), r.centerY()}); settle(.5); }
      return v != nullptr;
    };
    check(over("From Fortuan"), "the list has them in one place");
    check(over("Blends") && find("Bowed choir") && find("Sung saw"), "by kind: the blends");
    png("own-blends.png");
    check(over("Strings") && find("Nylon string") && !find("Bowed choir"), "and the recorded ones");
    png("own-list.png");
    clickOn("Nylon string");
    ready();
    check(cast::playing(inst(1)) == -1 && inst(1).get("aco").num() == 0, "a string dies away: no loop");
    undo();
    check(cast::playing(inst(1)) == -11, "undo");
    // ---- edited: the song's own copy, for this oscillator only
    D->castAsk("t1", 0, "own:-11");
    settle(.1);
    D->castAsk("t2", 0, "edit");
    settle(.12);
    check(sheet("cast-edit") && find("cycles"), "it opens in the Edit window");
    png("own-edit.png");
    const std::string before = fm::json::toText(cast::builtIn(-11));
    clickOn("Halve");
    const long long copy = cast::playing(inst(1));
    check(copy > 0 && casts().size() == had + 1 && casts().at(had).get("name").str() == "Voice" && cast::playing(inst(0)) == -11, "a change makes a copy in the song; who else plays it goes on with the app's");
    check(fm::json::toText(cast::builtIn(-11)) == before && cast::read(recordOf(copy)).cycles.size() == cast::read(cast::builtIn(-11)).cycles.size() / 2, "the app's own is as it was");
    if (sheet("cast-edit")) sheet("cast-edit")->close();
    undo();
    check(cast::playing(inst(1)) == -11 && casts().size() == had, "undo takes the copy away");
    // ---- a ready blend opens with its two sounds; turned, it is a blend of the song
    D->castAsk("t2", 0, "own:-13");
    settle(.1);
    D->castAsk("t2", 0, "blend");
    settle(.12);
    check(sheet("cast-blend") && dial() && std::fabs(dial()->value() - .7) < 1e-3 && find("Nylon string \xE2\x96\xBE") && find("Voice \xE2\x96\xBE"), "a ready blend opens with its two sounds");
    png("own-blend.png");
    if (ui::Dial* m = dial()) { const SkRect r = m->winRect(); drag({r.centerX(), r.top() + 24}, {r.centerX(), r.top() + 54}); }
    check(cast::playing(inst(1)) > 0 && casts().size() == had + 1 && (long long)mixOf().get("a").num() == -1 && (long long)mixOf().get("b").num() == -11, "Mix turned: a new blend in the song, of the same two");
    clickOn("Cancel");
    check(cast::playing(inst(1)) == -13 && casts().size() == had, "Cancel: the ready one plays again and nothing stays in the song");
    // ---- presets bring theirs with them
    show(0);
    if (auto* p = panel()) {
      int n = 0, silent = 0;
      std::string bad;
      const auto& list = p->def().presets;
      for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].id.size() < 2 || list[i].id[1] != '_' || !std::strchr("stuvwxy", list[i].id[0])) continue;
        p->applyPreset((int)i);
        ready();
        E.note("t1", true, 48, .9f);
        float v = level("t1");
        for (int k = 0; k < 6 && v < .003f; ++k) v = std::max(v, level("t1"));  // a bow or a choir swells slowly
        E.note("t1", false, 48, 0);
        const bool holds = (cast::playing(inst(0)) < 0 || cast::playing(inst(0), 1) < 0) && casts().size() == had;
        ++n;
        if (v < .003f || !holds) { ++silent; bad += " " + list[i].id; }
        settle(.3);
      }
      check(n == 101 && !silent, "101 presets play them, each heard, none puts a sound into the song (" + std::to_string(n) + "," + bad + ")");
      std::string err;
      const long long at = cast::playing(inst(0));
      check(S()->save(out + "/own.421", err) && app->openSong(out + "/own.421") && (show(0), cast::playing(inst(0))) == at, "saved and opened again " + err);
      if (auto* q = panel()) q->applyPreset(1);
      settle(.3);
      check(cast::playing(inst(0)) == 0 && cast::playing(inst(0), 1) == 0, "an older preset after one of them plays its tables");
    }
  }
  std::printf("casts in the app: %d checks, %d failed\n", gChecks, gFails);
  std::fflush(stdout);
  return gFails ? 1 : 0;
}
