// Fortuan Native: each part of Live with its own mix (docs/native-ui/live-part-mix.md): the snapshot, Live automation, macros with
// chance, modulators that go by the part, and the song made of what was played. The song's side and Live on the test clock, then
// the whole app with pictures at retina size; with --engine 1 instead what 421Thalamus plays against the export of the take.
//   fortuan_native_live_mix_test --out DIR [--theme NAME] [--engine 1]     (exit 0 = every check passed)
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
#include "../../engine/core/rand_range.h"
#include "devices/mods.h"
#include "song/knobs.h"
#include "song/live_log.h"
#include "song/live_play.h"
#include "song/live_take.h"
#include "song/mod_dials.h"
#include "song/part_macros.h"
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
// t1 and t2 in A [0,8) and B [8,16); a Filter on t1, a Reverb return
std::string songText(const std::string& mods = "", const std::string& more = "") {
  auto clip = [](const std::string& id, double s, double l) {
    std::string n;
    for (double b = 0; b < l; b += 0.5) n += (n.empty() ? "" : ",") + ("{\"p\":45,\"s\":" + n3(b) + ",\"l\":0.45,\"v\":0.9}");
    return "{\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"start\":" + n3(s) + ",\"len\":" + n3(l) + ",\"off\":0,\"notes\":[" + n + "]}";
  };
  auto track = [&](const std::string& id, const std::string& name, const std::string& clips, const std::string& more) {
    return "{\"id\":\"" + id + "\",\"name\":\"" + name + "\",\"kind\":\"inst\",\"color\":\"#4cc9f0\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"acid\"}" + more + ",\"clips\":[" + clips + "]}";
  };
  return "{\"bpm\":120,\"tracks\":[" + track("t1", "Bass", clip("a1", 0, 8) + "," + clip("b1", 8, 8), ",\"fx\":[{\"id\":\"fx1\",\"type\":\"filter\",\"on\":true,\"p\":{}}]" + mods) + "," + track("t2", "Lead", clip("a2", 0, 8) + "," + clip("b2", 8, 8), "") +
         ",{\"id\":\"r1\",\"name\":\"Reverb\",\"kind\":\"return\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"clips\":[]}],\"mfx\":[{\"id\":\"m1\",\"type\":\"filter\",\"on\":true,\"p\":{}}]," +
         "\"sections\":[{\"id\":\"A\",\"name\":\"A\",\"start\":0,\"len\":8,\"color\":\"#4cc9f0\"},{\"id\":\"B\",\"name\":\"B\",\"start\":8,\"len\":8,\"color\":\"#7a8bff\"}]" + more + "}";
}
const char* kPan = "t:t1:pan";
const char* kFreq = "f:t1:fx1:freq";
std::string mod(const std::string& type, const std::string& p, const std::string& pid, double d = 1) {
  return "{\"id\":\"m" + type + "\",\"type\":\"" + type + "\",\"p\":{" + p + "},\"routes\":[{\"pid\":\"" + pid + "\",\"d\":" + n3(d) + "}]}";
}
const char* kRamp = "\"sh\":2,\"rt\":3,\"sync\":0,\"syn\":true,\"uni\":true,\"ph\":0,\"amt\":1";
song::Pt pt(double b, double v) { song::Pt p; p.b = b; p.v = v; return p; }
double at(const std::vector<song::Pt>& p, double b) {  // straight lines
  if (p.empty()) return NAN;
  if (b <= p.front().b) return p.front().v;
  for (size_t i = 1; i < p.size(); ++i) if (b < p[i].b) return p[i].b - p[i - 1].b < 1e-9 ? p[i].v : p[i - 1].v + (p[i].v - p[i - 1].v) * (b - p[i - 1].b) / (p[i].b - p[i - 1].b);
  return p.back().v;
}

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1200, 700, SkColorSpace::MakeSRGB()));
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  double sim = 0;
  bool real;
  Rig(const std::string& dir, bool r) : real(r) { host.dir = dir; fs::remove_all(dir); fs::create_directories(dir); app = std::make_unique<AppCore>(host, 0, false); }
  void frame() {
    if (real) { std::this_thread::sleep_for(std::chrono::milliseconds(8)); sim = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
    else sim += 1 / 60.0;
    if (app->needsFrame(sim)) { app->draw(surf->getCanvas(), 1200, 700, 1, sim); app->frameDone({1, -1, 16}); }
  }
  bool until(double secs, const std::function<bool()>& ok) { for (const double z = sim + secs; sim < z;) { frame(); if (ok && ok()) return true; } return !ok; }
  void run(double secs) { until(secs, nullptr); }
  ui::ArrangeScreen* A() { return app->arrangement(); }
  bool cmd(const std::string& id) { return app->frame().cmds.run(id); }
};


// Live, its log and the take on the test clock
struct Clock {
  song::Song S;
  std::unique_ptr<song::Engine> e = song::makeSimEngine();
  song::LivePlay L;
  song::LiveLogger G;
  double now = 0, beat = 0;
  explicit Clock(const std::string& more = "") {
    S.openValue(parse(songText(more)), "clock");
    load();
    L.bind(&S, e.get());
    L.start = [this](double b) { b = L.playFrom(b); e->play(b); L.transport = true; G.started(b); };
    L.stop = [this] { e->stop(); L.transport = false; L.stopped(); };
    L.reload = [this] { load(); };
    L.locate = [this](double b) { beat = b; };
  }
  void load() { e->loadScene(S.sceneLive(48000, ""), "", true, [](bool, std::string) {}); e->poll(); }
  std::string id(const std::string& n) { return n; }
  std::string name() { const int i = S.partById(L.part()); return i < 0 ? std::string("-") : S.sections[(size_t)i].name; }
  void run(double beats) {
    for (const double z = now + beats * 60 / S.tempo.first(); now < z - 1e-9;) {
      now += 1 / 60.0;
      if (e->playing()) { beat = e->beat(now); L.update(); G.follow(S, L, S.dragging()); }
    }
  }
  bool to(const std::string& part) { for (int i = 0; i < 2000 && name() != part; ++i) run(0.05); return name() == part; }
  song::LiveTake take() { return song::makeTake(G.log, G.log.begin(), G.log.end); }
};
bool opened(song::Song& T, const song::LiveTake& t) { return t.root.isObj() && T.openValue(t.root, "take"); }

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

SkPoint in(const ui::View* v, const SkRect& r) { const SkRect w = v->winRect(); const float s = v->winScale(); return {w.left() + r.centerX() * s, w.top() + r.centerY() * s}; }

// ============================================================================================ the song's side

void model() {
  std::printf("-- the song\n");
  song::Song S;
  S.openValue(parse(songText()), "mix");
  const std::string before = S.autoListJson();
  // the snapshot
  S.setTrackFlag(1, "mute", true);
  std::map<std::string, double> M = S.mixNow({});
  check(M.count("t:t1:vol") && M.count("t:t2:pan") && M.count("t:r1:vol") && eq(M.at("t:t2:mute"), 1) && eq(M.at("t:t1:mute"), 0) && !M.count("t:t1:sd-r1"), "the mix as it stands: levels, pans and Mutes; a send that is closed everywhere is left out (" + std::to_string(M.size()) + ")");
  S.setTrackFlag(1, "mute", false);
  M["t:t1:vol"] = 0.3;
  check(S.setPartSnap(1, M, {}, "Store") && eq(S.partMix(1).snap.at("t:t1:vol"), 0.3) && S.partMix(1).mutes.at("t2") && S.partMix(0).snap.empty(), "it goes into one part");
  check(!S.setPartSnap(1, M, {}, "Store"), "storing the same again is no step");
  check(S.autoListJson() == before, "with Live off the engine's list knows nothing of it");
  song::PartsAuto live;
  live.span = [](int, double& a, double& b) { a = 8; b = 16; return true; };
  song::Song::AutoArgs a;
  a.parts = &live;
  std::string l = S.autoListJson(a);
  std::string v1 = laneOf(l, "\"n\":\"t1\",\"k\":\"vol\""), v2 = laneOf(l, "\"n\":\"t2\",\"k\":\"vol\"");
  check(eq(lineAt(v1, 9), 0.3) && eq(lineAt(v1, 4), song::gainPos(0.8)), "Live on: its level in the part, the song's own outside");
  check(eq(lineAt(v2, 9), 0) && eq(lineAt(v2, 4), song::gainPos(0.8)), "its Mute is silence there and nowhere else");
  check(S.heardInPart(0, 1) && !S.heardInPart(1, 1) && S.tracks[1].mute == false, "the song's own Mute stays");
  S.hearParts("B", {});
  check(S.tracks[1].mute, "while the part is heard the track shows as muted");
  S.hearParts("B", {{"t2", "A"}});
  check(!S.tracks[1].mute, "held in another part: as that one has it");
  S.hearParts("", {});
  check(!S.tracks[1].mute, "Live off: as the song has it");
  S.setTrackFlag(1, "mute", true);
  S.setPartSnap(1, {{"t:t2:mute", 0}}, {}, "Heard");
  v2 = laneOf(S.autoListJson(a), "\"n\":\"t2\",\"k\":\"vol\"");
  check(eq(lineAt(v2, 9), M.at("t:t2:vol")) && eq(lineAt(v2, 4), 0), "a part can open a track that the song mutes");
  S.setTrackFlag(1, "mute", false);
  // Live automation
  S.setPartSnap(1, {{kPan, 0.2}}, {}, "Store");
  check(S.setPoints(0, "p:live|" + std::string(kPan), "", {pt(0, 0), pt(4, 1), pt(8, 0.5), pt(12, 1)}, false, "Draw"), "a Live lane is drawn like any lane");
  const auto& La = S.pauto["live|" + std::string(kPan)];
  check(La.size() == 4 && S.partLane(0, kPan).size() == 2 && S.partLane(1, kPan).size() == 2 && eq(S.partLane(1, kPan)[0].b, 0) && !S.value().get("pauto").find("live|" + std::string(kPan)), "each part keeps its own dots, from its start");
  check(laneOf(S.autoListJson(), "\"n\":\"t1\",\"k\":\"pan\"").empty(), "with Live off nothing plays it");
  std::string pan = laneOf(S.autoListJson(a), "\"n\":\"t1\",\"k\":\"pan\"");
  check(eq(lineAt(pan, 2), 0.5) && eq(lineAt(pan, 6), 1) && eq(lineAt(pan, 10), 0.75) && eq(lineAt(pan, 14), 1), "with Live on it does, over the part's own mix " + pan.substr(0, 160));
  double v = 0;
  check(S.partValueAt(1, kPan, 10, 0, v) && eq(v, 0.75), "the dial stands where the line is");
  S.setLaneOff(0, "p:live|" + std::string(kPan), true);
  check(eq(lineAt(laneOf(S.autoListJson(a), "\"n\":\"t1\",\"k\":\"pan\""), 10), 0.2), "the lane switched off: the part's own mix");
  S.setLaneOff(0, "p:live|" + std::string(kPan), false);
  // chance
  song::PartMacro m;
  m.v = 0.5;
  m.r = 0.25;
  m.to = {{kFreq, 0, 1}, {"t:t2:pan", 1, 0}};
  S.setPartMacro(1, 0, m, "Macro");
  check(eq(S.partMacros(1)[0].r, 0.25), "a macro keeps its chance");
  std::string fr = laneOf(S.autoListJson(a), "\"k\":\"fx\"");
  check(fr.find("\"rs\":0") != std::string::npos && eq(lineAt(fr, 10), 0.25), "the engine gets the range " + fr.substr(0, 200));
  bool in = true, other = false;
  double last = -1;
  for (uint32_t r = 1; r <= 12; ++r) {
    const uint32_t pass = al::partPass(3, r);
    double f = 0, p = 0;
    S.partValueAt(1, kFreq, 9, pass, f);
    S.partValueAt(1, "t:t2:pan", 9, pass, p);
    in = in && f >= 0.25 - 1e-9 && f <= 0.75 + 1e-9 && eq(f, 1 - p, 1e-6);
    other = other || (last >= 0 && std::fabs(f - last) > 0.02);
    last = f;
    double again = 0;
    S.partValueAt(1, kFreq, 9, pass, again);
    in = in && again == f;
  }
  check(in && other, "each round another place inside it, the same one for all knobs of the macro, and again the same when asked again");
  check(S.partValueAt(1, kFreq, 9, 0, v) && eq(v, 0.5), "while nothing plays it stands at its own value");
  // saved, copied, undone
  std::string err;
  const std::string f = (fs::temp_directory_path() / "live-mix-model.421").string();
  song::Song R;
  check(S.save(f, err) && R.open(f, err) && R.partMix(1).snap.size() == S.partMix(1).snap.size() && R.partLane(1, kPan).size() == 2 && eq(R.partMacros(1)[0].r, 0.25), "saved and opened again it is all there " + err);
  const int c = S.copyBeside(1);
  check(c >= 0 && S.partLane(c, kPan).size() == 2 && S.partMix(c).snap.size() == S.partMix(1).snap.size(), "a copy of a part has its own mix and lanes");
  while (S.undo()) {}
  check(S.partMix(1).brings.empty() && S.partLane(1, kPan).empty(), "every step can be undone");
}

void mods() {
  std::printf("-- modulators that go by the part\n");
  song::Song S;
  S.openValue(parse(songText(",\"mods\":[" + mod("lfo", kRamp, kPan) + "," + mod("pass", "\"n\":3,\"mode\":0,\"amt\":1", kFreq) + "]")), "mods");
  const std::string l = S.autoListJson(), pan = laneOf(l, "\"k\":\"pan\""), fr = laneOf(l, "\"k\":\"fx\"");
  check(pan.find("\"rt\":3") != std::string::npos && pan.find("\"per\":0") != std::string::npos && pan.find("\"hz\"") == std::string::npos, "the Ramp: once a part " + pan.substr(0, 200));
  const fm::Value sp = parse(pan).get("sp");
  check(sp.size() >= 10 && eq(sp.at(0).num(), 0) && eq(sp.at(1).num(), 8) && eq(sp.at(5).num(), 8) && eq(sp.at(8).num(), 8), "the engine knows the song's parts without Live");
  check(fr.find("\"t\":\"pass\"") != std::string::npos && fr.find("\"n\":3") != std::string::npos, "the Pass count");
  const fm::Value T = S.value().get("tracks").at(0), ramp = T.get("mods").at(0), pass = T.get("mods").at(1);
  song::PartAt p{8, 8, 1};
  auto now = [&](double b) { return song::modReach(T, kPan, b, 0, 2, &p).now; };
  check(eq(now(8), 0) && eq(now(12), 0.5) && eq(now(15.99), 1, 0.01), "it rises over the part (" + n3(now(8)) + " " + n3(now(12)) + " " + n3(now(15.99)) + ")");
  std::string got;
  for (int r = 1; r <= 5; ++r) { p.round = r; got += n3(song::modReach(T, kFreq, 9, 0, 2, &p).now) + " "; }
  check(got == "0.000 0.500 1.000 1.000 1.000 ", "the count goes up a step a round, then stays: " + got);
  check(song::modByPart(ramp) && song::modByPart(pass) && song::modReach(T, kPan, 9, 0, 2, &p).live, "a dial can draw both exactly");
  fm::Value again = parse(mod("pass", "\"n\":3,\"mode\":1,\"amt\":1", kFreq));
  got.clear();
  for (int r = 0; r < 5; ++r) got += n3(song::modAt(again, r)) + " ";
  check(got == "0.000 0.500 1.000 0.000 0.500 ", "or it starts again: " + got);
  check(dev::newModulator("pass").get("p").get("n").num() == 4, "a new one counts to 4");
  // a part's own mix, a macro and a Live lane move a modulator's dial as well
  const std::string amt = song::modPid("t1", "mlfo", "amt"), depth = song::modPid("t1", "mlfo", "d@" + std::string(kPan));
  S.setPartSnap(1, {{amt, 0.25}}, {}, "Store");
  check(S.setPoints(0, "p:live|" + depth, "", {pt(8, 0.5), pt(16, 1)}, false, "Draw"), "a Live lane of a modulator's Depth");
  song::PartsAuto how;
  song::Song::AutoArgs live;
  live.parts = &how;
  auto dial = [&](const std::string& list, const char* k) {
    const fm::Value M = parse(laneOf(list, "\"k\":\"pan\"")).get("mods").at(0).get("pm");
    for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("k").str() == k) return fm::json::toText(M.at(i));
    return std::string();
  };
  const std::string with = S.autoListJson(live);
  check(dial(S.autoListJson(), "amt").empty() && dial(S.autoListJson(), "od").empty(), "with Live off its dials stay where they are");
  check(eq(lineAt(dial(with, "amt"), 4), 1) && eq(lineAt(dial(with, "amt"), 12), 0.25), "in Live the part brings the Amount " + dial(with, "amt"));
  check(eq(lineAt(dial(with, "od"), 12), 0.75), "and plays the line of the Depth " + dial(with, "od"));
  how.hand[amt] = 0.6;
  check(eq(parse(dial(S.autoListJson(live), "amt")).get("b").num(), 0.6), "a macro in the hand moves it");
}

// ============================================================================================ what was played, as a song

void take() {
  std::printf("-- the song made of what was played\n");
  Clock c(",\"mods\":[" + mod("pass", "\"n\":4,\"mode\":0,\"amt\":1", kFreq, 0.5) + "]");
  song::Song& S = c.S;
  S.setPartSnap(1, {{"t:t1:vol", 0.3}, {"t:t2:mute", 1}}, {}, "Store");
  S.setPoints(0, "p:live|" + std::string(kPan), "", {pt(8, 0), pt(16 - 1e-3, 1)}, false, "Draw");
  song::PartMacro m;
  m.v = 0.5;
  m.r = 0.5;
  m.to = {{"t:t2:pan", 0, 1}};
  S.setPartMacro(0, 0, m, "Macro");
  c.L.launch("A", 0);
  c.run(1);
  const uint32_t no = c.L.now().id;
  c.run(18);  // A three times
  c.L.launch("B", c.beat);
  check(c.to("B"), "A for some rounds, then B");
  c.run(12);
  c.L.launch("A", c.beat);
  check(c.to("A"), "then A again");
  c.run(5);
  const song::LiveTake t = c.take();
  song::Song T;
  check(opened(T, t), "the new song opens");
  const auto& V = T.pauto["t:t1:vol"];
  double b0 = 0, b1 = 0;
  for (auto& s : T.sections) if (s.name == "B") { b0 = s.start; b1 = s.start + s.len; }
  check(b1 > b0 && eq(at(V, b0 + 1), 0.3) && at(V, b0 - 1) > 0.4 && at(V, b1 + 1) > 0.4, "the part's level is a step there and back");
  bool quiet = true, heard = true;
  for (auto& k : T.tracks[1].clips) { if (k.start < b1 - 0.01 && k.start + k.len > b0 + 0.01) quiet = false; }
  for (double b = 0.5; b < b0 - 0.5; b += 1) { bool in = false; for (auto& k : T.tracks[1].clips) in = in || (b >= k.start && b < k.start + k.len); heard = heard && in; }
  check(quiet && heard && !T.tracks[1].mute, "the track that is muted in B has no clips there, and is heard before");
  const auto& P = T.pauto[kPan];
  check(eq(at(P, b0 + 2), 0.25, 0.01) && eq(at(P, b0 + 8 + 2), 0.25, 0.01) && eq(at(P, b0 + 6), 0.75, 0.01), "the Live lane is written out for every round (" + n3(at(P, b0 + 2)) + " " + n3(at(P, b0 + 10)) + ")");
  std::string got, want;
  for (int r = 1; r <= 2; ++r) {
    double v = 0;
    S.partValueAt(0, "t:t2:pan", 1, al::partPass(no, (uint32_t)r), v);
    want += n3(v) + " ";
    got += n3(at(T.pauto["t:t2:pan"], (r - 1) * 8 + 3)) + " ";
  }
  check(got == want, "what a macro picked in each round is what the new song has: " + got + "/ " + want);
  const fm::Value laps = T.value().get("sections").at(0).get("laps").get("");
  check(laps.size() == 1 && eq(laps.at(0).at(2).num(), 8) && eq(laps.at(0).at(3).num(), 1), "its parts say which rounds they were, for the modulators " + fm::json::toText(T.value().get("sections").at(0).get("laps")));
  const std::vector<double> sp = T.partSpans("t1");
  check(sp.size() >= 15 && eq(sp[3], 8), "and the engine gets them");
  bool plain = true;
  for (size_t i = 0; i < T.sections.size(); ++i) for (const char* k : {"snap", "lanes", "macros", "xy"}) plain = plain && !T.value().get("sections").at(i).find(k);
  check(plain, "nothing of Live is left in it");
}

// ============================================================================================ what is heard

std::vector<float> bounced(song::Song& T, const std::string& dir, double beats, bool& ok) {
  auto e = song::makeEngine();
  e->setTempo(T.tempo);
  song::Engine::BounceJob j;
  j.scene = T.sceneJson(48000, dir);
  j.autoList = T.autoListJson();
  j.out = dir + "/export.wav";
  j.from = 0; j.to = beats; j.rate = 48000;
  bool done = false;
  ok = false;
  e->bounce(j, dir, [&](bool o, std::string s) { done = true; ok = o; if (!o) std::printf("bounce: %s\n", s.c_str()); });
  for (int i = 0; i < 2000 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  return readWav(j.out);
}

void sound(const std::string& out) {
  song::useThalamus();
  const std::string dir = out + "/real", file = dir + "/set.421", rec = dir + "/played.wav";
  fs::create_directories(dir);
  {
    song::Song S;
    S.openValue(parse(songText(",\"mods\":[" + mod("lfo", kRamp, kPan, 0.4) + "," + mod("pass", "\"n\":3,\"mode\":0,\"amt\":1", kFreq, -0.5) + "]")), "mix");
    S.setPartSnap(1, {{"t:t1:vol", 0.55}, {"t:t2:mute", 1}}, {}, "Store");
    S.setPoints(1, "p:live|t:t2:vol", "", {pt(0, 0.2), pt(7.9, 0.75)}, false, "Draw");
    song::PartMacro m;
    m.v = 0.5;
    m.r = 0.5;
    m.to = {{"t:t1:vol", 0.4, 0.8}};
    S.setPartMacro(0, 0, m, "Macro");
    std::string err;
    check(S.save(file, err), "the song is written " + err);
  }
  fs::remove(rec);
#ifndef _WIN32
  setenv("AL_NULL_RECORD", rec.c_str(), 1);
#endif
  song::Song T;
  double beats = 0;
  std::string parts, err;
  {
    Rig r(dir + "/home", true);
    r.run(0.2);
    check(r.app->openSong(file), "it opens with 421Thalamus");
    ui::ArrangeScreen* A = r.A();
    check(r.until(20, [&] { return !A->engine().loading() && A->stats.loadOk; }), "and is loaded");
    A->livePlay().setOn(true, 0);
    r.until(10, [&] { return !A->engine().loading(); });
    r.run(0.3);
    r.cmd("live.when.end");
    r.cmd("live.record");
    r.run(4.6);  // A's second round
    auto& L = A->livePlay();
    r.cmd("live.part.2");
    check(r.until(9, [&] { return L.part() == "B"; }), "A twice, then B");
    r.run(4.3);
    r.cmd("live.part.1");
    check(r.until(9, [&] { return L.part() == "A"; }), "B twice, then A");
    r.run(1.2);
    r.cmd("live.record");
    r.run(0.3);
    A->stop();
    r.run(0.5);
    check(r.app->switchTab(1), "the take's tab opens");
    r.run(0.3);
    check(A->song()->save(dir + "/take.421", err), "and is saved " + err);
  }
#ifndef _WIN32
  unsetenv("AL_NULL_RECORD");
#endif
  T.open(dir + "/take.421", err);
  beats = T.endBeat;
  for (auto& s : T.sections) parts += s.name + n3(s.start) + "+" + n3(s.len) + " ";
  bool ok = false;
  const std::vector<float> got = readWav(rec), want = bounced(T, dir, beats, ok);
  auto start = [](const std::vector<float>& x) { size_t i = 0; while (i < x.size() && std::fabs(x[i]) < 1e-9f) ++i; return i / 2 * 2; };
  size_t a = start(got);
  const size_t b = start(want), n = size_t(33 * 24000) * 2;
  if (!ok || a + n > got.size() || b + n > want.size()) { check(false, "enough was recorded: " + std::to_string(got.size()) + " " + std::to_string(want.size()) + " " + parts); return; }
  size_t best = a;
  double least = 1e9;
  for (size_t o = 0; o <= 400; o += 2) {
    double d = 0;
    for (size_t i = 0; i < 9600; ++i) d += std::fabs(got[a + o + i] - want[b + i]);
    if (d < least) { least = d; best = a + o; }
  }
  a = best;
  std::string beatsApart;
  float worst = 0, loud = 0;
  for (int q = 0; q < 33; ++q) {
    float w = 0;
    // a step in a level is ramped over one block of the engine, and the blocks lie elsewhere in an export: 5 ms around a seam count apart
    const bool seam = q % 8 == 0;
    for (size_t i = (size_t)q * 48000; i < (size_t)(q + 1) * 48000; ++i) { loud = std::max(loud, std::fabs(want[b + i])); if (const float d = std::fabs(got[a + i] - want[b + i]); !(seam && i % 48000 < 480) || d > 0.02f) w = std::max(w, d); }
    if (w > 1e-3) beatsApart += std::to_string(q) + ":" + n3(w) + " ";
    worst = std::max(worst, w);
  }
  check(loud > 0.05 && beatsApart.empty(), "the new song sounds like what was heard: mix, Mute, Live lane, chance, Ramp and Pass count (biggest difference " + std::to_string(worst) + " of " + n3(loud) + "; beats apart: " + beatsApart + "; " + parts + ")");
}

// ============================================================================================ on the screen

void screen(const std::string& out, const std::string& theme) {
  std::printf("-- on the screen\n");
  App a(out, theme);
  {
    song::Song F;
    std::string err;
    F.openValue(parse(songText()), "Mix");
    F.setSections({{0, -1, 0, "Intro", 0}, {1, -1, 0, "Groove", 0}}, "names");
    F.addSection("Chorus", 16, 8);
    check(F.save(out + "/mix.421", err), "the song is written " + err);
  }
  check(a.app->openSong(out + "/mix.421"), "and opens");
  a.settle(0.5);
  auto* A = a.arr();
  song::Song* S = a.song();
  auto& L = a.live();
  A->selectTrack(0);
  a.run("live.stage");
  ui::LiveStage* W = ui::stageOf(A);
  if (!W) { check(false, "the Stage window opens"); return; }
  a.app->ui().standLayer(W, {380, 30}, false);
  a.settle(0.2);
  const int B = S->partById("B");
  a.run("live.part.2");
  a.settle(0.4);
  check(L.on() && L.part() == "B", "Groove plays");

  // ---- the own mix
  S->setTrackValue(0, "vol", 0.5, false);
  A->edited(false);
  a.settle(0.2);
  a.click(mid(W->mixButton()->winRect()));
  a.png("mix-menu.png");
  ui::View* q = a.find("Store the mix in this part");
  check(q != nullptr, "Own mix: its menu");
  if (q) a.click(mid(q->winRect()));
  check(!S->partMix(B).snap.empty() && eq(S->partMix(B).snap.at("t:t1:vol"), song::gainPos(S->tracks[0].vol)), "the mix is stored (" + std::to_string(S->partMix(B).snap.size()) + " knobs)");
  a.run("live.mix.choose");
  check(A->mapping() == ui::ArrangeScreen::kMixKey && a.find("Mapping"), "what it holds: a window with the list");
  A->mapKnob(kFreq);
  a.settle(0.3);
  check(S->partMix(B).snap.count(kFreq) == 1, "a click on a knob: the part holds it");
  a.png("mix-list.png");
  A->mapKnob(kFreq);
  check(S->partMix(B).snap.count(kFreq) == 0, "again: it lets go");
  a.key(Key::Escape);
  const double own = S->tracks[0].vol;
  double v = 0;
  A->touchKnob("t:t1:vol", 0.2, 0);
  A->touchKnob("t:t1:vol", 0.25, 1);
  a.settle(0.1);
  A->touchKnob("t:t1:vol", 0.25, 2);
  a.settle(0.3);
  check(eq(S->partMix(B).snap.at("t:t1:vol"), 0.25) && eq(S->tracks[0].vol, own), "a fader moved now goes into the part, the song's own stays");
  a.run("edit.undo");
  check(!eq(S->partMix(B).snap.at("t:t1:vol"), 0.25), "one step back");
  a.run("edit.redo");
  a.app->frame().cmds.run("live.part.2");
  A->toggleTrack(1, "mute");
  a.settle(0.3);
  check(S->partMix(B).mutes.count("t2") && S->partMix(B).mutes.at("t2") && S->tracks[1].mute, "Mute pressed while it plays: the part's");
  a.run("live.when.now");
  a.run("live.part.1");
  a.settle(0.4);
  check(L.part() == "A" && !S->tracks[1].mute && !A->liveKnob("t:t1:vol", v), "another part: the song's mix, the track is heard");
  a.run("live.part.2");
  a.settle(0.4);
  check(S->tracks[1].mute && A->liveKnob("t:t1:vol", v) && eq(v, 0.25), "back: the part's mix again");

  // ---- chance
  song::PartMacro m;
  m.name = "Dark";
  m.v = 0.5;
  m.to = {{kFreq, 0.2, 0.9}};
  A->editPartHand(B, 0, m, "Macro");
  a.settle(0.2);
  a.click({W->dial(0)->winRect().centerX(), W->dial(0)->winRect().top() + 20}, 1);
  a.png("mix-chance-menu.png");
  if (ui::View* k = a.find("Clear")) a.click({k->winRect().centerX(), k->winRect().centerY() - 35});  // the row of small buttons above it, the one in the middle
  check(eq(S->partMacros(B)[0].r, 0.25), "Chance: 25 % around where it stands");
  std::set<std::string> places;
  for (int i = 0; i < 5; ++i) { a.settle(4); if (A->liveKnob(kFreq, v)) places.insert(n3(v)); }
  check(places.size() >= 3, "another place each round (" + std::to_string(places.size()) + " in 5)");
  a.ev(PointerEvent::Move, {5, 5});
  a.png("mix-chance.png");

  // ---- Live automation
  W->close();
  check(A->showKnobLane("t:t1:pan", true), "a Live lane opens");
  A->showKnobLane(kFreq, true);
  S->setPoints(0, "p:live|t:t1:pan", "", {pt(8, 0.1), pt(12, 0.9), pt(15.9, 0.2), pt(16, 0.5), pt(20, 0.8)}, false, "Draw");
  A->edited(false);
  a.settle(0.4);
  a.png("mix-lanes.png");
  bool named = false;
  for (auto& l : S->tracks[0].lanes) named = named || (l.liveOnly && l.label.rfind("Live", 0) == 0);
  check(named && S->tracks[0].lanes.size() == 2, "it is marked as Live's");
  const double beat = A->beatNow();
  check(A->liveKnob("t:t1:pan", v) && eq(v, at(S->pauto["live|t:t1:pan"], beat), 0.02) && eq(A->panNow(S->tracks[0]), v * 2 - 1, 1e-6), "the knob runs along its line (" + n3(v) + " at " + n3(beat) + ")");
  A->touchKnob("t:t1:pan", 0.5, 0);
  A->touchKnob("t:t1:pan", 0.7, 1);
  a.settle(0.1);
  check(A->liveKnob("t:t1:pan", v) && eq(v, 0.7), "in the hand it follows the hand");
  A->touchKnob("t:t1:pan", 0.7, 2);
  a.settle(0.1);
  check(A->liveKnob("t:t1:pan", v) && !eq(v, 0.7, 1e-6) && S->partLane(B, kPan).size() == 3, "let go: the line goes on");

  // ---- the Modulators tab
  const fm::Value mm = parse("[" + mod("lfo", kRamp, kFreq, 0.5) + "," + mod("pass", "\"n\":5,\"mode\":0,\"amt\":1", "f:t1:fx1:q", 0.5) + "]");
  A->modsEdited(0, mm, false);
  A->modsEdited(0, mm, true);
  a.settle(0.3);
  a.png("mix-mods.png");
  a.click({1086, 708});  // the Filter's modulators
  a.settle(0.4);
  a.ev(PointerEvent::Move, {5, 5});
  a.png("mix-mods-open.png");
  song::PartAt p;
  check(A->partAtNow("t1", p) && eq(p.a, 8) && eq(p.len, 8) && p.round >= 1, "the round is known (" + std::to_string(p.round) + ")");
  check(A->knobLook(kFreq).mod.live && A->knobLook("f:t1:fx1:q").mod.live, "both show exactly on the dials");
  a.run("live.on");
  a.settle(0.3);
  check(!L.on() && !A->liveKnob("t:t1:vol", v) && !S->tracks[1].mute && eq(S->tracks[0].vol, own), "Live off: everything as the song has it");
  A->modsEdited(0, parse("[]"), false);  // (a modulator goes on by the clock while the song stands)
  A->modsEdited(0, parse("[]"), true);
  A->stop();
  a.settle(1.5);
  const int still = a.drawn;
  a.settle(1);
  check(a.drawn - still <= 2, "it stands still and draws nothing (" + std::to_string(a.drawn - still) + ")");
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "live-mix-out", theme, engine;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
    else if (std::string(argv[i]) == "--engine") engine = argv[++i];
  }
  fs::create_directories(out);
  if (engine == "1") sound(out);
  else { model(); mods(); take(); screen(out, theme); }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
