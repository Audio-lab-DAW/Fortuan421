// Fortuan Native: Live's Stage window, the macros, the XY pad and the Fill of its parts (docs/native-ui/live-stage.md): the song's
// side, then the whole app on the test clock with pictures at retina size; with --engine 1 instead what 421Thalamus plays.
//   fortuan_native_live_stage_test --out DIR [--theme NAME] [--engine 1]     (exit 0 = every check passed)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/live_row.h"
#include "arrange/live_stage.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "ctl/song_model.h"
#include "devices/catalog.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/live_play.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  std::fflush(stdout);
  if (!ok) ++gFails;
}
bool eq(double a, double b, double t = 1e-3) { return std::fabs(a - b) < t; }
std::string n3(double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return b; }
fm::Value parse(const std::string& t) {
  fm::Value v;
  std::string err;
  if (!fm::json::read(t, v, err)) { std::printf("FAIL json: %s\n", err.c_str()); ++gFails; }
  return v;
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
  int drawn = 0;
  const int W = 1500, H = 1000;
  App(const std::string& o, const std::string& theme) : out(o) {
    host.dir = o + "/state";
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 0, false);
    if (!theme.empty()) app->frame().prefs.set("look.theme", frame::Json(theme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->newSong(""), "a new song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++drawn;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  ui::ArrangeScreen* arr() { return app->arrangement(); }
  void ev(PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) {
    app->pointer({k, p.x(), p.y(), button, clicks, mods});
    settle(0.05);
  }
  void click(SkPoint p, int button = 0, int times = 1) {
    ev(PointerEvent::Move, p);
    for (int k = 1; k <= times; ++k) { ev(PointerEvent::Down, p, button, k); ev(PointerEvent::Up, p, button, k); }
    settle(0.2);
  }
  void drag(SkPoint a, SkPoint b, uint32_t mods = 0, const std::string& pic = "", const std::function<void()>& held = nullptr) {
    ev(PointerEvent::Move, a, 0, 1, mods);
    ev(PointerEvent::Down, a, 0, 1, mods);
    for (int i = 1; i <= 12; ++i) ev(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 12, a.y() + (b.y() - a.y()) * i / 12}, 0, 1, mods);
    ev(PointerEvent::Move, {b.x() + 1, b.y()}, 0, 1, mods);
    if (held) held();
    if (!pic.empty()) png(pic);
    ev(PointerEvent::Up, {b.x() + 1, b.y()}, 0, 1, mods);
    settle(0.3);
  }
  void key(Key k, uint32_t mods = 0) { app->key({true, false, k, mods}); app->key({false, false, k, mods}); settle(0.2); }
  ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  ui::View* find(const std::string& label) {
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = in(L[i], label)) return r;
    return nullptr;
  }
  void undo() { app->frame().cmds.run("edit.undo"); settle(0.2); }
  void redo() { app->frame().cmds.run("edit.redo"); settle(0.2); }
  void run(const std::string& id) { app->frame().cmds.run(id); settle(0.4); }
  song::LivePlay& live() { return arr()->livePlay(); }
  ui::LiveRow* row() { return arr()->liveRow(); }
  SkPoint part(int n) { const SkRect w = row()->winRect(), r = row()->partRect(n); return {w.left() + r.centerX(), w.top() + r.centerY()}; }
  SkPoint hold(int t) { const SkRect w = arr()->holdCol()->winRect(), r = arr()->holdCol()->holdRect(t); return {w.left() + r.centerX(), w.top() + r.centerY()}; }
  SkPoint spot(int track, double beat) {
    const SkRect w = arr()->timeline()->winRect();
    const auto& V = arr()->view();
    return {w.left() + (float)((beat - V.x0) * V.ppb), w.top() + arr()->rowTop(track) - V.y0 + 12};
  }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
std::vector<float> readWav(const std::string& f) {  // stereo, 32 bit
  std::ifstream in(f, std::ios::binary);
  const std::string b((std::istreambuf_iterator<char>(in)), {});
  std::vector<float> r;
  const size_t d = b.find("data");
  if (d == std::string::npos) return r;
  r.resize((b.size() - d - 8) / 4);
  std::memcpy(r.data(), b.data() + d + 8, r.size() * 4);
  return r;
}
std::string songText(const std::string& more = "") {
  auto clip = [](const std::string& id, double s, double l) {
    std::string n;
    for (double b = 0; b < l; b += 0.5) n += (n.empty() ? "" : ",") + ("{\"p\":45,\"s\":" + n3(b) + ",\"l\":0.45,\"v\":0.9}");
    return "{\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"start\":" + n3(s) + ",\"len\":" + n3(l) + ",\"off\":0,\"notes\":[" + n + "]}";
  };
  auto track = [&](const std::string& id, const std::string& name, const std::string& clips, const std::string& more) {
    return "{\"id\":\"" + id + "\",\"name\":\"" + name + "\",\"kind\":\"inst\",\"color\":\"#4cc9f0\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"acid\"}" + more + ",\"clips\":[" + clips + "]}";
  };
  return "{\"bpm\":120,\"tracks\":[" + track("t1", "Bass", clip("a1", 0, 8) + "," + clip("b1", 8, 8), ",\"fx\":[{\"id\":\"fx1\",\"type\":\"filter\",\"on\":true,\"p\":{}}]") + "," + track("t2", "Lead", clip("a2", 0, 8) + "," + clip("b2", 8, 8), ",\"mute\":" + std::string(more.empty() ? "false" : "true")) +
         ",{\"id\":\"r1\",\"name\":\"Reverb\",\"kind\":\"return\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"clips\":[]}],\"mfx\":[{\"id\":\"m1\",\"type\":\"filter\",\"on\":true,\"p\":{}}]," +
         "\"sections\":[{\"id\":\"A\",\"name\":\"A\",\"start\":0,\"len\":8,\"color\":\"#4cc9f0\"" + more + "},{\"id\":\"B\",\"name\":\"B\",\"start\":8,\"len\":8,\"color\":\"#7a8bff\"}]}";
}

// ============================================================================================ the song's side

std::string laneOf(const std::string& list, const std::string& has) {  // the entry of the engine's list with this in it
  const fm::Value L = parse(list);
  for (size_t i = 0; i < L.size(); ++i) if (const std::string t = fm::json::toText(L.at(i)); t.find(has) != std::string::npos) return t;
  return "";
}
double lineAt(const std::string& lane, double b) {
  const fm::Value P = parse(lane.empty() ? "{}" : lane).get("pts");
  double v = NAN, pb = 0, pv = 0;
  for (size_t i = 0; i + 2 < P.size(); i += 3) {
    const double x = P.at(i).num(), y = P.at(i + 1).num();
    if (x > b) return std::isnan(v) ? y : pv + (y - pv) * (x - pb > 1e-9 ? (b - pb) / (x - pb) : 1);
    v = pv = y;
    pb = x;
  }
  return v;
}

void model() {
  song::Song S;
  S.openValue(parse(songText()), "stage");
  using song::MacroTo;
  song::PartMacro m;
  song::linkMacro(m, "t:t1:vol", 0.6);
  check(eq(m.v, 0.6) && eq(m.to[0].at(m.v), 0.6), "the first knob: the macro stands where the knob is");
  song::linkMacro(m, "t:t1:pan", 0.3);
  song::linkMacro(m, "t:t2:pan", 0.9);
  check(eq(m.to[1].at(m.v), 0.3) && eq(m.to[2].at(m.v), 0.9) && m.to[1].a >= 0 && m.to[2].b <= 1, "further knobs: none of them jumps");
  check(eq(m.to[1].back(m.to[1].at(0.25)), 0.25), "and back from the knob to the macro");
  const std::string before = S.autoListJson();
  song::PartMacro x;
  x.name = "Dark";
  x.v = 0.5;
  x.to = {{"t:t1:pan", 0, 0.5}, {"f:t1:fx1:freq", 0.2, 0.4}, {"t:t1:sd-r1", 0, 1}, {"f:@master:m1:freq", 1, 0.5}};
  check(S.setPartMacro(1, 0, x, "Macro") && S.partMacros(1)[0].name == "Dark" && S.partMacros(1).size() == 10, "a macro goes into its part");
  check(S.partMacros(0)[0].to.empty() && eq(S.partBrings(1).at("t:t1:pan"), 0.25) && S.partBrings(0).empty(), "and only there");
  check(S.autoListJson() == before, "with Live off the engine's list knows nothing of it");
  check(S.sendLinks().empty(), "nor does a send need its connection");
  S.playSides = true;
  check(S.sendLinks().size() == 1, "Live on: the send at 0 gets its connection");
  S.playSides = false;
  song::PartsAuto live;
  live.span = [](int, double& a, double& b) { a = 8; b = 16; return true; };
  song::Song::AutoArgs a;
  a.parts = &live;
  std::string l = S.autoListJson(a), pan = laneOf(l, "\"k\":\"pan\"");
  check(pan.find("\"part\":1") != std::string::npos && eq(lineAt(pan, 4), 0.5) && eq(lineAt(pan, 8), 0.25) && eq(lineAt(pan, 15.9), 0.25) && eq(lineAt(pan, 16.1), 0.5), "Live on: the part's value from its first beat to its end, the song's own around it " + pan.substr(0, 120));
  check(eq(lineAt(laneOf(l, "\"n\":\"t1\",\"k\":\"fx\""), 9), 0.3) && eq(lineAt(laneOf(l, "\"k\":\"send\""), 9), 0.5) && eq(lineAt(laneOf(l, "\"n\":\"@master\""), 9), 0.75), "an effect's knob, a send, and an effect of the Master too");
  S.setPoints(0, "p:t:t1:pan", "", {[] { song::Pt p; p.b = 0; p.v = 0; return p; }(), [] { song::Pt p; p.b = 16; p.v = 1; return p; }()}, false, "line");
  pan = laneOf(S.autoListJson(a), "\"k\":\"pan\"");
  check(eq(lineAt(pan, 4), 0.25) && eq(lineAt(pan, 12), 0.25) && eq(lineAt(pan, 7.9), 0.494, 0.01), "a knob with automation: its line outside the part, the macro inside");
  live.hand["t:t1:pan"] = 0.9;
  pan = laneOf(S.autoListJson(a), "\"k\":\"pan\"");
  check(pan.empty(), "in the hand: no line, the knob follows the hand");
  live.hand.clear();
  S.setLiveFill({{"t:t1:pan", 1}, {"t:t2:vol", 0}}, "Fill");
  live.fill = true;
  l = S.autoListJson(a);
  check(eq(lineAt(laneOf(l, "\"k\":\"pan\""), 12), 1) && eq(lineAt(laneOf(l, "\"k\":\"pan\""), 4), 0.25) && eq(lineAt(laneOf(l, "\"n\":\"t2\",\"k\":\"vol\""), 12), 0), "the Fill lies over it, only in the part that goes round");
  live.fill = false;
  l = S.autoListJson(a);
  check(eq(lineAt(laneOf(l, "\"n\":\"t2\",\"k\":\"vol\""), 12), lineAt(laneOf(l, "\"n\":\"t2\",\"k\":\"vol\""), 4)), "let go: as before");
  S.setTrackFlag(1, "mute", true);
  live.fill = true;
  check(laneOf(S.autoListJson(a), "\"n\":\"t2\",\"k\":\"vol\"").empty(), "nothing opens a muted track");
  std::string err;
  const std::string f = (fs::temp_directory_path() / "live-stage-model.421").string();
  song::Song R;
  check(S.save(f, err) && R.open(f, err) && R.partMacros(1)[0].name == "Dark" && R.partMacros(1)[0].to.size() == 4 && R.liveFill().size() == 2, "saved and opened again it is all there " + err);
  const int c = S.copyBeside(1);
  check(c >= 0 && S.partMacros(c)[0].name == "Dark", "a copy of a part has its macros");
  while (S.undo()) {}
  check(S.partMacros(1)[0].to.empty() && S.liveFill().empty(), "every step can be undone");
}

// ============================================================================================ what is played

// a dial of a modulator goes to the engine inside what it moves
void modulator() {
  song::Song S;
  S.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[],"clips":[],"mods":[
    {"id":"l1","type":"lfo","p":{"sync":4,"syn":true,"sh":0,"amt":1},"routes":[{"pid":"t:ta:pan","d":0.4}]}]}],
    "sections":[{"id":"A","name":"A","start":0,"len":8},{"id":"B","name":"B","start":8,"len":8}]})"), "mods");
  song::PartMacro m;
  m.v = 0.5;
  m.to = {{"m:ta:l1:amt", 0, 0.5}};
  S.setPartMacro(1, 0, m, "Macro");
  song::PartsAuto live;
  song::Song::AutoArgs a;
  a.parts = &live;
  const std::string off = S.autoListJson(), on = S.autoListJson(a);
  check(off.find(",8,0.25,0") == std::string::npos && on.find(",8,0.25,0") != std::string::npos, "a modulator's own dial can be on a macro, too " + on.substr(0, 160));
  live.hand["m:ta:l1:amt"] = 0.4;
  check(S.autoListJson(a).find("\"b\":0.4") != std::string::npos, "and follows the hand");
}

void sound(const std::string& out) {
  song::useThalamus();
  const std::string file = out + "/stage.421", rec = out + "/played.wav";
  {
    song::Song S;
    S.openValue(parse(songText(",\"side\":false")), "stage");  // (the second track is muted: one voice to measure)
    song::PartMacro m;
    m.v = 1;
    m.to = {{"t:t1:vol", 0.2, 0.55}};
    S.setPartMacro(1, 0, m, "Macro");
    S.setPartGlide(1, 4);
    S.setLiveFill({{"t:t1:vol", 0}}, "Fill");
    std::string err;
    check(S.save(file, err), "the song is written " + err);
  }
  fs::remove(rec);
#ifndef _WIN32
  setenv("AL_NULL_RECORD", rec.c_str(), 1);
#endif
  double t0 = -1, fillAt = -1, handAt = -1;
  {
    TestHost host;
    host.dir = out + "/real";
    fs::create_directories(host.dir);
    AppCore app(host, 0, false);
    auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1200, 700, SkColorSpace::MakeSRGB()));
    const auto z = std::chrono::steady_clock::now();
    auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - z).count(); };
    auto until = [&](double s, const std::function<bool()>& ok) {
      for (const double e = secs() + s; secs() < e;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
        const double t = secs();
        if (app.needsFrame(t)) { app.draw(surf->getCanvas(), 1200, 700, 1, t); app.frameDone({1, -1, 16}); }
        if (ok && ok()) return true;
      }
      return !ok;
    };
    until(0.2, nullptr);
    check(app.openSong(file), "it opens with 421Thalamus");
    ui::ArrangeScreen* A = app.arrangement();
    check(until(20, [&] { return !A->engine().loading() && A->stats.loadOk; }), "and is loaded");
    auto& L = A->livePlay();
    app.frame().cmds.run("live.when.end");
    app.frame().cmds.run("live.on");
    until(0.3, nullptr);
    const size_t loads = A->stats.loads;
    app.frame().cmds.run("live.part.1");
    t0 = L.now().tick;
    until(1, nullptr);
    app.frame().cmds.run("live.part.2");
    check(until(8, [&] { return L.part() == "B"; }), "part B takes over with its macro");
    until(8, [&] { return A->beatNow() > 13.2; });
    A->holdPartHand(1, 0, true);  // the macro in the hand
    for (int i = 0; i <= 10; ++i) { A->turnPartHand(1, 0, 1 - i / 10.0); until(0.02, nullptr); }
    handAt = A->beatNow();
    A->holdPartHand(1, 0, false);
    until(3, [&] { return A->beatNow() < 9 && A->beatNow() >= 8; });
    until(3, [&] { return A->beatNow() > 10; });
    A->setFill(true);
    fillAt = A->beatNow();
    app.frame().cmds.run("live.part.1");
    check(until(8, [&] { return L.part() == "A"; }) && !A->fillOn(), "part A takes over, the Fill has let go");
    until(1.4, nullptr);
    check(A->stats.loads == loads, "nothing was loaded again");
    A->stop();
    until(0.4, nullptr);
  }
#ifndef _WIN32
  unsetenv("AL_NULL_RECORD");
#endif
  const std::vector<float> got = readWav(rec);
  size_t a = 0;
  while (a < got.size() && std::fabs(got[a]) < 1e-9f) ++a;
  a = a / 2 * 2;
  auto level = [&](double beat, double len = 0.5) {  // rms from this beat on (120: half a second each)
    double s = 0;
    const size_t i0 = a + (size_t)(beat * 24000) * 2, n = (size_t)(len * 24000) * 2;
    if (i0 + n > got.size()) return -1.0;
    for (size_t i = i0; i < i0 + n; ++i) s += got[i] * got[i];
    return std::sqrt(s / (double)n);
  };
  // beats of what was played: A 0..8, B 8..16 and 16..24, A 24..
  auto gain = [](double n) { const double db = song::taperDb(n); return db <= -60 ? 0 : std::pow(10, db / 20); };
  std::string all;
  for (double b = 0; b < 27; b += 1) all += n3(level(b, 1)) + " ";
  std::printf("     levels, a beat each: %s\n", all.c_str());
  const double own = level(4, 2), base = song::gainPos(0.8);
  check(own > 0.01 && level(24, 2) > 0 && eq(level(24.5, 2) / own, 1, 0.06), "in A the song's own level, before and after");
  check(level(8, 0.5) / own > 0.8 && eq(level(12, 1) / own, gain(0.55) / 0.8, 0.05), "B glides over 4 beats to where its macro puts it");
  const double mid = gain(base + (0.55 - base) * (10.25 - 8) / 4) / 0.8;
  check(eq(level(10, 0.5) / own, mid, 0.08), "half-way it is half-way (" + n3(level(10, 0.5) / own) + ", " + n3(mid) + ")");
  check(eq(level(15.4, 0.5) / own, gain(0.2) / 0.8, 0.05), "turned by hand: heard at once, and it stays after letting go");
  check(eq(level(17, 0.5) / own, gain(0.2) / 0.8, 0.05), "the next round too");
  check(level(21.5, 2.4) < own * 0.02, "the Fill holds the track silent to the part's very end (" + n3(level(21.5, 2.4)) + ")");
  check(eq(level(24.02, 0.4) / level(0.02, 0.4), 1, 0.08), "and lets go on the first beat of the next part (" + n3(level(24.02, 0.4) / level(0.02, 0.4)) + ")");
  (void)t0; (void)fillAt; (void)handAt;
}

// ============================================================================================ on the screen

SkPoint in(const ui::View* v, const SkRect& r) { const SkRect w = v->winRect(); const float s = v->winScale(); return {w.left() + r.centerX() * s, w.top() + r.centerY() * s}; }

void screen(const std::string& out, const std::string& theme) {
  App a(out, theme);
  {
    song::Song F;
    std::string err;
    std::string t = songText();
    F.openValue(parse(t), "Stage");
    const char* names[] = {"Verse", "Chorus", "Break"};
    for (int k = 0; k < 3; ++k) F.addSection(names[k], 16 + k * 8, 8);
    F.setSections({{0, -1, 0, "Intro", 0}, {1, -1, 0, "Groove", 0}}, "names");
    F.addSidePart("Drop, version 2", 16);
    check(F.save(out + "/stage.421", err), "the song is written " + err);
  }
  check(a.app->openSong(out + "/stage.421"), "and opens");
  a.settle(0.5);
  auto* A = a.arr();
  song::Song* S = a.song();
  auto& L = a.live();
  A->selectTrack(0);
  a.settle(0.3);
  a.run("live.stage");
  ui::LiveStage* W = ui::stageOf(A);
  check(W != nullptr, "live.stage opens the window");
  if (!W) return;
  a.png("stage-off.png");
  const int still0 = a.drawn;
  a.settle(1);
  check(a.drawn - still0 <= 2, "it stands still and draws nothing (" + std::to_string(a.drawn - still0) + ")");
  check(W->parts()->count() == 6, "a button for every part");
  a.click(in(W->parts(), W->parts()->rect(1)));
  a.settle(0.4);
  check(L.on() && A->playing() && L.part() == "B", "a click on a part: Live is on and it plays");
  a.click(in(W->parts(), W->parts()->rect(3)));
  check(!L.waiting().empty() && W->head()->next() == "Chorus" && !W->head()->count().empty(), "a click while it plays: it is the next one, with its countdown " + W->head()->count());
  std::string unit;
  const std::string n = W->head()->count(&unit);
  a.ev(PointerEvent::Move, {5, 5});
  a.png("stage-waiting.png");
  check(!unit.empty(), "in " + n + " " + unit);
  a.settle(2.4);
  check(S->sections[(size_t)S->partById(L.part())].name == "Chorus" && W->head()->next().empty(), "it has taken over, nothing waits");
  a.run("live.part.2");
  a.settle(2.4);
  check(L.part() == "B", "back to Groove");
  // hold
  a.click(in(W->holds(), W->holds()->rect(1)));
  check(L.held("t2"), "a click on a track: held");
  a.png("stage-held.png");
  a.click(in(W->holds(), W->holds()->rect(1)));
  check(!L.held("t2"), "again: let go");

  // ---- mapping
  auto spotOf = [&](const std::string& pid) {
    std::function<bool(ui::View*, SkPoint&)> look = [&](ui::View* v, SkPoint& at) {
      if (v->hidden()) return false;
      std::vector<ui::View::KnobSpot> q;
      v->knobSpots(q);
      for (auto& s : q) if (s.pid == pid) { at = in(v, s.r); return true; }
      for (auto& k : v->children()) if (look(k.get(), at)) return true;
      return false;
    };
    SkPoint p{-1, -1};
    look(a.app->ui().root(), p);
    return p;
  };
  auto put = [&](ui::View* v, SkPoint at) { a.app->ui().standLayer(v, at, false); a.settle(0.2); };
  put(W, {380, 30});
  a.click(mid(W->mapButton(0)->winRect()));
  check(A->mapping() == 0 && a.find("Mapping"), "Map: the window with its knobs opens");
  const double freq0 = song::findKnob(S->value().get("tracks"), "f:t1:fx1:freq").value;
  SkPoint dev = spotOf("f:t1:fx1:freq");
  check(dev.x() > 0, "the Filter's dial can be found");
  const size_t steps = S->history().undoSteps().size();
  a.click(dev);
  const int B = S->partById("B");
  check(S->partMacros(B)[0].to.size() == 1 && S->partMacros(B)[0].to[0].id == "f:t1:fx1:freq", "a click on a dial puts it on the macro");
  check(song::findKnob(S->value().get("tracks"), "f:t1:fx1:freq").value == freq0 && S->history().undoSteps().size() == steps + 1, "and does not turn it: one undo step, the mapping");
  a.click(spotOf("t:t1:pan"));
  a.click(spotOf("t:t1:vol"));
  check(S->partMacros(B)[0].to.size() == 3, "more of them, faders too");
  a.png("stage-mapping.png");
  a.click(spotOf("t:t1:vol"));
  check(S->partMacros(B)[0].to.size() == 2, "a second click takes it off");
  A->turnKnob("f:t1:fx1:q", 0.7);
  a.settle(0.2);
  check(S->partMacros(B)[0].find("f:t1:fx1:q") != nullptr && song::findKnob(S->value().get("tracks"), "f:t1:fx1:q").base() != 0.7, "a knob moved on a controller goes on it, too");
  if (auto* sh = static_cast<ui::MapSheet*>(a.find("Mapping"))) { sh->name()->focus(); a.app->text({"Dark"}); a.app->key({true, false, Key::Enter, 0}); a.settle(0.2); }
  check(S->partMacros(B)[0].name == "Dark", "its name is typed there");
  a.key(Key::Escape);
  a.settle(0.2);
  check(A->mapping() < 0 && !a.find("Mapping") && ui::stageOf(A), "Esc: done, the Stage window stays");

  // ---- turning
  const auto macro = [&](int m) { return S->partMacros(B)[(size_t)m]; };
  double v = 0;
  const double was = macro(0).v;
  const size_t s1 = S->history().undoSteps().size();
  check(A->liveKnob("t:t1:pan", v), "the part holds the pan now");
  const double pan0 = v;
  a.drag(in(W->dial(0), SkRect::MakeXYWH(W->dial(0)->bounds().centerX(), 20, 1, 1)), in(W->dial(0), SkRect::MakeXYWH(W->dial(0)->bounds().centerX(), was > 0.5 ? 70 : -30, 1, 1)));
  A->liveKnob("t:t1:pan", v);
  check(std::fabs(macro(0).v - was) > 0.1 && std::fabs(v - pan0) > 0.02, "the dial turns the macro, its knobs go along (" + n3(was) + " to " + n3(macro(0).v) + ")");
  check(S->history().undoSteps().size() == s1 + 1, "one undo step");
  check(eq(S->tracks[0].pan, 0) && eq(A->panNow(S->tracks[0]), v * 2 - 1, 0.01), "the song's own pan stays, the header shows where it is");
  check(eq(A->knobLook("f:t1:fx1:freq").v, S->partBrings(B).at("f:t1:fx1:freq")), "and the device's dial, too");
  a.ev(PointerEvent::Move, {5, 5});
  a.settle(0.2);
  a.png("stage-turned.png");
  A->touchKnob("t:t1:pan", 0.5, 0);
  A->touchKnob("t:t1:pan", macro(0).find("t:t1:pan")->at(0.25), 1);
  A->touchKnob("t:t1:pan", macro(0).find("t:t1:pan")->at(0.25), 2);
  a.settle(0.2);
  check(eq(macro(0).v, 0.25, 0.01) && eq(S->tracks[0].pan, 0), "the pan moved by hand takes its macro along (" + n3(macro(0).v) + ")");
  a.run("live.part.1");
  a.settle(4.4);
  check(L.part() == "A" && !A->liveKnob("t:t1:pan", v) && eq(A->panNow(S->tracks[0]), 0), "another part: the song's own pan");
  check(!W->dial(0)->enabled() && W->dial(0)->describe() == "dial", "its macros are empty");

  // ---- the pad
  A->mapPartHand(W->part(), song::kPadX);
  A->mapKnob("t:t1:pan");
  A->mapPartHand(W->part(), song::kPadY);
  A->mapKnob("f:t1:fx1:freq");
  A->mapPartHand(-1, -1);
  a.settle(0.2);
  const SkRect pr = W->pad()->winRect();
  a.drag(mid(pr), {pr.right() - 12, pr.top() + 12}, 0, "stage-pad.png");
  const int AA = S->partById("A");
  check(S->partMacros(AA)[8].v > 0.9 && S->partMacros(AA)[9].v > 0.9 && eq(A->panNow(S->tracks[0]), 1, 0.15), "the pad: right and up, both knobs follow");

  // ---- the Fill
  A->mapPartHand(-1, ui::ArrangeScreen::kFillKey);
  A->mapKnob("t:t2:vol");
  A->mapPartHand(-1, -1);
  a.settle(0.2);
  check(S->liveFill().size() == 1 && eq(S->liveFill()[0].v, 0), "the Fill: a fader goes to its far end");
  a.app->key({true, false, Key::Num0, 0});
  a.settle(0.1);
  check(A->fillOn() && eq(A->volNow(S->tracks[1]), 0), "key 0 down: the Fill is on");
  a.png("stage-fill.png");
  a.app->key({false, false, Key::Num0, 0});
  a.settle(0.1);
  check(!A->fillOn() && eq(A->volNow(S->tracks[1]), 0.8), "let go: off");
  a.ev(PointerEvent::Down, mid(W->fill()->winRect()));
  check(A->fillOn(), "the button does the same");
  a.run("live.part.2");
  a.settle(4.4);
  check(L.part() == "B" && !A->fillOn(), "the next part takes over: the Fill has let go by itself");
  a.ev(PointerEvent::Up, mid(W->fill()->winRect()));

  // ---- controllers
  ctl::SongModel M(*A);
  check(M.param("lm:0").valid() && M.param("lm:0").name == "Dark", "a controller sees the macros of the part that plays");
  M.setParam("lm:0", 0.75);
  a.settle(1);
  check(eq(macro(0).v, 0.75), "and turns them");
  const auto devs = M.devices(0);
  check(!devs.empty() && devs.back().name == "Live macros" && devs.back().params.size() == 10, "the Push has them behind the track's devices");
  M.setParam("lm:fill", 1);
  check(A->fillOn(), "a pad on a controller: the Fill");
  M.setParam("lm:fill", 0);
  check(!A->fillOn(), "let go");

  // ---- glide, whose macros
  a.click(mid(W->glideButton()->winRect()));
  a.png("stage-glide.png");
  if (ui::View* q = a.find("Glide in over 1 bar")) a.click(mid(q->winRect()));
  check(eq(S->sections[(size_t)B].glide, 4), "the glide is chosen (" + n3(S->sections[(size_t)B].glide) + ")");
  W->setPart("A");
  check(W->part() == S->partById("A"), "the macros of another part, to prepare it");
  W->setPart("");

  // ---- off, sizes, undo
  W->setSize(700, 480);
  a.settle(0.3);
  a.png("stage-small.png");
  W->setSize(1300, 860);
  put(W, {60, 60});
  a.png("stage-large.png");
  a.run("live.on");
  check(!L.on() && !A->liveKnob("t:t1:pan", v) && eq(A->panNow(S->tracks[0]), 0), "Live off: everything as the song has it");
  a.key(Key::Escape);
  check(!ui::stageOf(A), "Esc closes the window");
  a.run("live.stage");
  a.run("live.stage");
  check(!ui::stageOf(A), "the command closes it, too");
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "live-stage-out", theme, engine;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
    else if (std::string(argv[i]) == "--engine") engine = argv[++i];
  }
  fs::create_directories(out);
  if (engine == "1") sound(out);
  else { model(); modulator(); screen(out, theme); }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
