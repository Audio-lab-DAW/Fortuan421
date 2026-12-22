// Fortuan Native (task W1-E): the measurement store and the Mix check window.
//   fortuan_native_mix_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <cmath>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <random>
#include <string>
#include <thread>

#include "../dsp/al_mixmeasure.h"
#include "ai/ai.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "rest/analysis.h"
#include "rest/mixcheck.h"
#include "rest/mixfind.h"
#include "rest/mixstore.h"
#include "rest/rest_util.h"
#include "samples/install.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using rest::Finding;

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
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + s); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// ---- made-up tracks: a sound (left, right at time t) before the fader, and the fader's gain
constexpr double kRate = 24000;
using Sound = std::function<void(double t, float& l, float& r)>;
struct Made { std::string id; Sound s; double gain = 1, deviceGain = 1; std::string deviceId; };
al::mm::Result measure(const std::vector<Made>& ts, double secs) {
  al::mm::Result r;
  r.rate = kRate;
  r.seconds = secs;
  auto fft = std::make_shared<const al::mm::Fft>(kRate);
  const int n = (int)(secs * kRate);
  std::vector<float> L((size_t)n), R(L), mL(L), mR(L);
  auto done = [&](const std::string& id, std::vector<float>& a, std::vector<float>& b, double g, const Made* m) {
    al::mm::Meter t(id, kRate, fft);
    t.t.slots.push_back({"", "in"});
    if (m && !m->deviceId.empty()) {
      t.t.slots.push_back({m->deviceId, "drive"});
      std::vector<float> x(a), y(b);
      for (auto& v : x) v = (float)(v / m->deviceGain);
      for (auto& v : y) v = (float)(v / m->deviceGain);
      t.slot(0, x.data(), y.data(), n);
      t.slot(1, a.data(), b.data(), n);
    } else t.slot(0, a.data(), b.data(), n);
    for (int i = 0; i < n; i += 128) t.pre(&a[i], &b[i], std::min(128, n - i));
    for (int i = 0; i < n; ++i) { a[i] = (float)(a[i] * g); b[i] = (float)(b[i] * g); mL[i] += a[i]; mR[i] += b[i]; }
    t.post(a.data(), b.data(), n);
    r.tracks.push_back(std::move(t.finish()));
  };
  for (auto& m : ts) {
    for (int i = 0; i < n; ++i) { L[i] = R[i] = 0; m.s(i / kRate, L[i], R[i]); }
    done(m.id, L, R, m.gain, &m);
  }
  std::vector<float> a = mL, b = mR;
  done("@master", a, b, 1, nullptr);
  return r;
}
Sound sine(double hz, double amp, double from = 0, double to = 1e9) {
  return [=](double t, float& l, float& r) { if (t >= from && t < to) l = r = (float)(amp * std::sin(2 * M_PI * hz * t)); };
}
Sound beat(double hz, double amp, double every, double len, double shift) {  // a short tone on every beat
  return [=](double t, float& l, float& r) { const double x = std::fmod(t + every - shift, every); if (x < len) l = r = (float)(amp * std::sin(2 * M_PI * hz * x) * std::min(1.0, x / 0.005) * std::min(1.0, (len - x) / 0.01)); };
}
Sound noise(double amp, bool wide) {
  auto g = std::make_shared<std::mt19937>(3);
  return [=](double, float& l, float& r) { std::normal_distribution<float> d(0, 1); l = (float)amp * d(*g); r = wide ? (float)amp * d(*g) : l; };
}
Sound both(Sound a, Sound b) { return [=](double t, float& l, float& r) { float x = 0, y = 0; a(t, l, r); b(t, x, y); l += x; r += y; }; }

rest::MixSnap snap(const std::vector<Made>& ts, double secs) {
  rest::MixSnap m;
  m.r = measure(ts, secs);
  m.bpm = 120;
  m.to = secs * 2;
  m.what = "the loop";
  std::vector<std::string> own;
  for (auto& t : ts) own.push_back(t.id);
  rest::prepare(m, own);
  return m;
}
rest::TrackInfo info(const std::string& id, const std::string& name) { rest::TrackInfo t; t.id = id; t.name = name; t.vol = 0.8; return t; }
const Finding* find(const std::vector<Finding>& f, const std::string& kind) { for (auto& x : f) if (x.kind == kind) return &x; return nullptr; }
std::string text(const std::vector<Finding>& f) { std::string s; for (auto& x : f) s += "[" + x.kind + "] " + x.title + " | " + x.fixText + "\n"; return s; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "mix-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();

  // ---- the readings
  {
    auto r = measure({{"a", sine(997, 0.5)}}, 4);
    const auto& t = r.tracks[0];
    check(std::fabs(al::mm::lufs(t.pow) + 6.02) < 0.15, "a 997 Hz sine at -6 dBFS on both sides reads -6 LUFS (" + std::to_string(al::mm::lufs(t.pow)) + ")");
    double e = 0;
    for (int b = 0; b < al::mm::kBandsN; ++b) e += std::pow(10, t.mid[8 * al::mm::kBandsN + b] / 10);
    check(std::fabs(e - 0.125) < 0.004, "the bands add up to its power (" + std::to_string(e) + ")");
    check(std::fabs(t.peak[10] - 0.5) < 0.002 && t.specs() == 16 && t.low.size() == 4000, "peak, spectra and low wave have the right size");
    check(al::mm::write(out + "/x.mixm", r), "written");
    al::mm::Result q;
    check(al::mm::read(out + "/x.mixm", q) && q.tracks.size() == 2 && q.tracks[0].mid == t.mid && q.tracks[0].low == t.low && q.tracks[1].id == "@master", "read back the same");
    fs::resize_file(out + "/x.mixm", fs::file_size(out + "/x.mixm") / 2);
    check(!al::mm::read(out + "/x.mixm", q) && q.tracks.empty(), "half a file is refused");
  }
  // ---- the findings
  {
    auto m = snap({{"k", beat(55, 0.6, 0.5, 0.15, 0)}, {"b", beat(58.27, 0.5, 0.5, 0.15, 0.25)}, {"p", sine(440, 0.1)}}, 8);
    auto f = rest::findAll(m, {info("k", "Kick"), info("b", "Bass"), info("p", "Pad")}, {});
    check(!find(f, "clash"), "a bass between the kicks does not clash with it");
    check(find(f, "tune") && f[0].kind == "tune" && f.size() == 1, "kick A1 against bass A#1: out of tune, and nothing else is wrong\n" + text(f));
    const double hz = rest::lowPitch(m.r.tracks[0], 30, 120);
    check(std::fabs(hz - 55) < 1.5, "the kick's pitch from its low wave (" + std::to_string(hz) + " Hz)");
    auto m2 = snap({{"k", beat(55, 0.6, 0.5, 0.15, 0)}, {"b", beat(110, 0.5, 0.5, 0.2, 0)}, {"s", beat(52, 0.45, 0.5, 0.2, 0)}}, 8);
    auto g = rest::findAll(m2, {info("k", "Kick"), info("b", "Bass"), info("s", "Low tom")}, {});
    const Finding* c = find(g, "clash");
    check(c && c->tracks.size() == 2 && c->tracks[0] == "s" && c->fix == Finding::Dip && c->hz > 40 && c->hz < 70, "a tom on the kick clashes, the quieter one makes room\n" + text(g));
    check(!find(g, "tune"), "kick A1 with bass A2 is in tune");
  }
  {
    Made hot{"h", sine(400, 1.6), 0.3};
    hot.deviceGain = 4;
    hot.deviceId = "fx9";
    Made rumble{"r", both(sine(900, 0.2), sine(32, 0.012)), 0.8};
    auto m = snap({hot, {"w", noise(0.08, true), 0.8}, rumble, {"q", sine(700, 0.0005), 0.8}, {"x", sine(300, 0.4), 0}}, 6);
    auto ti = std::vector<rest::TrackInfo>{info("h", "Lead"), info("w", "Wide pad"), info("r", "Voice"), info("q", "Bells"), info("x", "Muted")};
    ti[0].vol = 0.3;
    ti[0].devices = {{"fx9", "Tube Drive"}};
    auto f = rest::findAll(m, ti, {{"@master", 7, 12.5, 1.2f}});
    const Finding *h = find(f, "hot"), *mo = find(f, "mono"), *hp = find(f, "highpass"), *q = find(f, "quiet"), *cl = find(f, "clipped");
    check(h && h->detail.find("Tube Drive") != std::string::npos && h->fix == Finding::TrimDown && std::fabs(h->amount - 10.1) < 0.2, "too hot before the fader, and the device that does it\n" + text(f));
    check(!mo, "uncorrelated noise loses 3 dB in mono: not worth a line");
    check(hp && hp->tracks[0] == "r" && hp->hz == 200 && hp->fix == Finding::LowCut, "rumble under a voice");
    check(q && q->tracks[0] == "q" && q->fix == Finding::None, "a track nobody hears");
    check(cl && f[0].kind == "clipped" && cl->beat == 12.5, "what clipped while playing leads the list");
    for (auto& x : f) for (auto& t : x.tracks) check(t != "x", "a muted track is not judged");
    ti[0].volLane = true;
    auto f2 = rest::findAll(m, ti, {});
    check(find(f2, "hot") && find(f2, "hot")->fix == Finding::None, "no Fix that an automated fader would undo");
  }
  {
    Sound anti = [](double t, float& l, float& r) { l = (float)(0.3 * std::sin(2 * M_PI * 500 * t)); r = (float)(-0.6 * l); };
    auto m = snap({{"w", anti}, {"l", sine(300, 0.6, 0, 3)}, {"d", sine(80, 0.7, 3, 6)}}, 6);
    auto f = rest::findAll(m, {info("w", "Chorus"), info("l", "Lead"), info("d", "Drone")}, {});
    const Finding* mo = find(f, "mono");
    check(mo && mo->fix == Finding::None && mo->detail.find("phase") != std::string::npos, "left against right: the phase, not the width\n" + text(f));
    Sound wide = [](double t, float& l, float& r) { const float a = (float)(0.2 * std::sin(2 * M_PI * 500 * t)), b = (float)(0.25 * std::sin(2 * M_PI * 733 * t)); l = a + b; r = a - b; };
    auto m2 = snap({{"w", wide}}, 6);
    auto f2 = rest::findAll(m2, {info("w", "Chorus")}, {});
    mo = find(f2, "mono");
    check(mo && mo->fix == Finding::Width && std::fabs(mo->amount - 60) < 0.1, "a wide track: the width that leaves 2 dB\n" + text(f2));
    auto m3 = snap({{"l", sine(300, 0.6)}, {"d", both(sine(1100, 0.3), sine(800, 0.5, 2, 2.5))}}, 6);
    auto f3 = rest::findAll(m3, {info("l", "Lead"), info("d", "Drone")}, {});
    const Finding* hd = find(f3, "headroom");
    check(hd && hd->fix == Finding::Fit && hd->tracks == std::vector<std::string>{"d"} && hd->beat >= 4 && hd->beat < 5.2 && f3[0].kind == "headroom", "over 0 dBFS at 2 s: the track that makes it\n" + text(f3));
    int lead = m3.find("l"), low = 0;
    for (int b = 0; b < al::mm::kBandsN; ++b) if (al::mm::bandHz(b) <= 300 && al::mm::bandHz(b + 1) > 300) low = b;
    check(m3.mapNt == 24 && m3.mapOwn[(size_t)10 * al::mm::kBandsN + low] == lead, "frequency map: 300 Hz belongs to the lead");
  }

  // ---- the window over a song
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host);
  sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(2560, 1500));
  double now = 1;
  int drawn = 0;
  auto frame = [&](double dt = 1.0 / 60) { now += dt; if (app->needsFrame(now)) { app->draw(surf->getCanvas(), 2560, 1500, 2, now); ++drawn; } std::this_thread::sleep_for(std::chrono::microseconds(300)); };
  auto run = [&](double secs) { for (int i = 0; i < (int)(secs * 60); ++i) frame(); };
  auto waitFor = [&](const std::function<bool()>& f, double secs = 30) { for (int i = 0; i < (int)(secs * 60) && !f(); ++i) { frame(); if (i > 300) std::this_thread::sleep_for(std::chrono::milliseconds(2)); } return f(); };
  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), 2560, 1500, 2, now, true);
    SkPixmap pm;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  frame();
  check(app->openSong(songPath), "the test song opens");
  run(1);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  auto& R = app->frame().cmds;
  // the made-up sound of the song: its first four sounding tracks get faults, the others a tone each
  std::vector<std::string> own = rest::playingTracks(*S);
  int passes = 0;
  std::string lastScene;
  song::setSimMeasure([&](const std::string& scene, double secs, al::mm::Result& r) {
    ++passes;
    lastScene = scene;
    std::vector<Made> ts;
    for (size_t i = 0; i < own.size(); ++i) {
      const song::Track& t = S->tracks[S->trackIndex(own[i])];
      const fm::Value v = S->trackValue(S->trackIndex(own[i]));
      const double trim = v.get("trim").isNum() ? std::pow(10, v.get("trim").num() / 20) : 1;
      Made m{own[i], sine(200 * std::pow(1.35, (double)i), 0.03), t.vol};
      if (i == 0) m.s = beat(55, 0.5, 0.5, 0.2, 0);
      if (i == 1) m.s = beat(52, 0.45, 0.5, 0.2, 0);
      if (i == 2) m.s = sine(600, 1.4 * trim);
      if (i == 3) m.s = both(sine(900, 0.2), sine(32, 0.012));
      ts.push_back(m);
    }
    r = measure(ts, std::min(secs, 12.0));
  });
  auto* bold = [&]() -> rest::Sheet* { return rest::findSheet("mixCheck"); }();
  check(!bold && passes == 0, "nothing is measured before somebody asks");
  check(own.size() >= 4, "the song has four sounding tracks");
  std::function<ui::Button*(ui::View*, const std::string&)> btn = [&](ui::View* v, const std::string& t) -> ui::Button* {
    if (v->hidden()) return nullptr;
    if (v->canFocus() && v->describe() == t) return static_cast<ui::Button*>(v);
    for (auto& c : v->children()) if (ui::Button* b = btn(c.get(), t)) return b;
    return nullptr;
  };
  rest::MixStore& st = rest::MixStore::of(*app);
  R.run("ni.mixCheck");
  rest::Sheet* sh = rest::findSheet("mixCheck");
  check(sh && !st.latest(), "the Mix check opens and starts to listen");
  frame();
  shot("mix-listening");
  check(waitFor([&] { return st.fresh(); }) && passes == 1, "one pass measures every track");
  run(0.2);
  auto f = rest::mixFindings(*app);
  std::printf("%s", text(f).c_str());
  check(find(f, "clash") && find(f, "hot") && find(f, "highpass"), "the song's faults are listed");
  shot("mix-fix");
  // Show me
  const Finding hot = *find(f, "hot");
  if (ui::Button* b = btn(sh, "Show me")) b->onClick(); else check(false, "Show me is there");
  rest::showFinding(*app, hot);
  check(S->tracks[A->selTrack].id == hot.tracks[0], "Show me selects the track");
  // Fix: one undo step, the level in the mix stays, and the store measures again by itself
  const size_t u0 = S->history().undoSteps().size();
  const int ht = S->trackIndex(hot.tracks[0]);
  const double vol0 = S->tracks[ht].vol;
  check(rest::applyFix(*app, hot) && S->history().undoSteps().size() == u0 + 1, "Fix is one undo step");
  const double trim = S->trackValue(ht).get("trim").num();
  check(std::fabs(20 * std::log10(S->tracks[ht].vol / vol0) + trim) < 0.02 && trim < -1, "Gain down, fader up by the same (" + std::to_string(trim) + " dB)");
  check(waitFor([&] { return st.fresh(); }) && passes == 2, "measured again after the Fix");
  // the fixes that add an EQ
  auto fxN = [&](const std::string& id) { return S->tracks[S->trackIndex(id)].fx.size(); };
  const Finding cut = *find(f, "highpass"), dip = *find(f, "clash");
  const size_t n0 = fxN(cut.tracks[0]), n1 = fxN(dip.tracks[0]), u1 = S->history().undoSteps().size();
  check(rest::applyFix(*app, cut) && fxN(cut.tracks[0]) == n0 + 1 && S->tracks[S->trackIndex(cut.tracks[0])].fx.back().type == "eq", "a low cut on a new Pro EQ");
  check(rest::applyFix(*app, dip) && fxN(dip.tracks[0]) == n1 + 1 && S->history().undoSteps().size() == u1 + 2, "a dip on the quieter track");
  check(waitFor([&] { return st.fresh(); }) && lastScene.find("\"highpass\"") != std::string::npos, "the engine is asked about the song with the low cut in it");
  // undo back to a song that was measured: no new pass
  const int p0 = passes;
  R.run("edit.undo");
  R.run("edit.undo");
  check(waitFor([&] { return st.fresh(); }) && passes == p0, "after Undo the earlier measurements are used again");
  // never while playing
  A->togglePlay();
  run(0.3);
  S->setTrackNum(ht, "vol", 0.5);
  A->edited(true);
  run(4);
  check(A->playing() && passes == p0 && !st.fresh(), "an edit while the song plays measures nothing");
  check(st.status() == "Measures when you stop", "and the window says so (" + st.status() + ")");
  A->togglePlay();
  check(waitFor([&] { return st.fresh(); }) && passes == p0 + 1, "it measures after Stop");
  // the other pages
  R.run("ni.levelJourney");
  A->selectTrack(ht);
  R.run("ni.levelJourney");
  run(0.1);
  check(rest::findSheet("mixCheck") == sh, "every old command is a page of the one window");
  shot("mix-levels");
  R.run("ni.freqMap");
  run(0.1);
  shot("mix-map");
  if (int k = S->trackIndex(own[0]), b = S->trackIndex(own[1]); k >= 0 && b >= 0) {
    S->editTrack(k, "Rename", [](fm::Value& v) { v = fm::objWith(v, fm::key("name"), fm::Value::str("Kick")); return true; });
    S->editTrack(b, "Rename", [](fm::Value& v) { v = fm::objWith(v, fm::key("name"), fm::Value::str("Sub Bass")); return true; });
    for (auto& t : S->tracks) if (t.id != own[0] && t.id != own[1]) for (auto* w : {"ick", "ass", "ub", "808"}) if (t.name.find(w) != std::string::npos) S->editTrack(S->trackIndex(t.id), "Rename", [](fm::Value& v) { v = fm::objWith(v, fm::key("name"), fm::Value::str("Synth")); return true; });
  }
  R.run("ni.kickBass");
  run(0.1);
  shot("mix-kick");
  app->samples()->clipLog.feedMaster(1.2f, 33);
  app->samples()->clipLog.feed(own[0], 1.1f, 40);
  R.run("mix.whereClipped");
  run(0.6);
  check(rest::findSheet("mixCheck") == sh, "Where it clipped is a page too");
  shot("mix-clips");
  R.run("mix.mfit");
  run(0.1);
  if (ui::Button* b = btn(sh, "All " + std::to_string(rest::mixFindings(*app).size()))) { b->onClick(); run(0.1); }
  check(find(rest::mixFindings(*app), "clipped") != nullptr, "what clipped is in the list");
  shot("mix-all");
  // the assistant reads the same measurements
  waitFor([&] { return st.fresh(); });
  const int p1 = passes;
  const std::string ans = rest::mixAnswer(*app, "");
  std::printf("%s", ans.c_str());
  check(ans.find("LUFS") != std::string::npos && ans.find("Fix:") != std::string::npos && passes == p1, "the assistant answers from the store");
  sh->close();
  run(2);
  drawn = 0;
  run(2);
  const int rest0 = drawn;
  R.run("ni.mixCheck");
  sh = rest::findSheet("mixCheck");
  // idle: an open window draws nothing by itself; a closed one leaves no clock
  run(3);
  drawn = 0;
  run(2);
  check(drawn <= rest0 + 6, "the open window rests (" + std::to_string(drawn) + " frames in 2 s, " + std::to_string(rest0) + " without it)");
  sh->close();
  run(2);
  drawn = 0;
  S->setTrackNum(ht, "vol", 0.7);
  A->edited(true);
  run(8);
  check(passes == p1 && !st.wanted(), "nothing is measured with the window closed");
  song::setSimMeasure(nullptr);
  app.reset();
  std::printf("\n%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
