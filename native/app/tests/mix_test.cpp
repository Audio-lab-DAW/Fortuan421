// Fortuan Native (task W1-E): the measurement store and the Mix check window.
//   fortuan_native_mix_test --out DIR [--song FILE] [--engine]      (exit 0 = every check passed)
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
#include "rest/mixcalc.h"
#include "rest/mixcheck.h"
#include "rest/mixfind.h"
#include "mixer/mixer.h"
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
  std::vector<std::string> nextOpen;
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(std::exchange(nextOpen, {})); }
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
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
  auto fft = std::make_shared<const al::mm::Plan>(kRate);
  const int n = (int)(secs * kRate);
  std::vector<float> L((size_t)n), R(L), mL(L), mR(L);
  auto done = [&](const std::string& id, std::vector<float>& a, std::vector<float>& b, double g, const Made* m) {
    al::mm::Meter t(id, kRate, fft, secs);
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
  bool engine = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
    else if (a == "--engine") engine = true;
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
    const Finding *h = find(f, "hot"), *mo = find(f, "mono"), *hp = nullptr, *q = find(f, "quiet"), *cl = find(f, "clipped");
    for (auto& x : f) if (x.kind == "highpass" && x.tracks[0] == "r") hp = &x;
    check(h && h->detail.find("Tube Drive") != std::string::npos && h->fix == Finding::TrimDown && std::fabs(h->amount - 10.1) < 0.2, "too hot before the fader, and the device that does it\n" + text(f));
    check(!mo, "uncorrelated noise loses 3 dB in mono: not worth a line");
    check(hp && hp->hz == 200 && hp->fix == Finding::LowCut, "rumble under a voice");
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

  // ---- the sums of the old windows
  {
    Sound flip = [](double t, float& l, float& r) { l = r = (float)(-0.28 * std::sin(2 * M_PI * 300 * t)); };
    auto m = snap({{"a", sine(300, 0.3)}, {"b", flip}, {"c", sine(1500, 0.2)}}, 6);
    const auto c = rest::cancels(m.r, {0, 1, 2});
    check(c.size() == 1 && c[0].a == 0 && c[0].b == 1 && c[0].lo < 300 && c[0].hi > 300 && c[0].mono < -20 && c[0].stereo < -20, "a flipped copy cancels its original, and nothing else does");
    Sound side = [](double t, float& l, float& r) { l = (float)(0.3 * std::sin(2 * M_PI * 500 * t)); r = -l; };
    auto s = snap({{"a", side}}, 4);
    const auto mr = rest::monoRow(s.r.tracks[0]);
    check(mr.total > 40 && mr.worst > 40 && mr.lo < 500 && mr.hi > 500, "left against right: gone in mono, around 500 Hz");
    auto w = snap({{"a", sine(100, 0.9)}, {"b", sine(100, 0.45)}, {"c", sine(100, -0.15)}}, 1);
    const auto p = rest::whyPeak(w.r, {0, 1, 2});
    check(p.ok && std::fabs(p.peak - 1.2) < 0.01 && std::fabs(p.parts[0].share - 0.75) < 0.01 && p.parts[2].share < -0.1 && std::fabs(p.rest) < 0.01, "one peak: 75 %, 37 % and a track that pulls the other way");
    Sound kick = [](double t, float& l, float& r) { const double x = std::fmod(t, 0.5); const double f = 50, ph = f * x + 60 * 0.02 * (1 - std::exp(-x / 0.02)); l = r = (float)(x < 0.3 ? 0.8 * std::exp(-x * 6) * std::sin(2 * M_PI * ph) : 0); };
    auto k = snap({{"a", kick}}, 2);
    const auto kc = rest::kickFromSound(k.r.tracks[0]);
    check(kc.ok && std::fabs(kc.endHz - 50) < 1.5 && kc.hits.size() == 4, "a sampled kick settles on 50 Hz (" + std::to_string(kc.endHz) + "), four hits (" + std::to_string(kc.hits.size()) + ")");
    check(rest::kickAgainst(50, 53).state == rest::Pair::Clash && std::fabs(rest::kickAgainst(50, 53).beatHz - 3) < 1e-6 && rest::kickAgainst(50, 100).state == rest::Pair::Tuned, "a bass note a semitone away beats, an octave does not");
    al::mm::Track j;
    j.slots = {{"", "in", 0.01f, 1e-5}, {"c1", "comp", 1.5f, 0.2}};
    j.pow = {1.f}; j.powOut = {0.25f}; j.out = {0.7f};
    const auto st = rest::journey(j, "clips", {{"c1", "Compressor", true}, {"e", "Pro EQ", false}}, "Master");
    const auto gn = rest::gainNotes("Lead", st);
    check(st.size() == 5 && st[1].rise && st[2].kind == rest::Step::Off && std::fabs(st[3].delta + 6.02) < 0.01 && gn.size() == 2 && gn[0].kind == rest::GainNote::Hot && gn[1].kind == rest::GainNote::Quiet, "a path: quiet into the compressor, hot out of it, 6 dB down at the fader");
  }

  // ---- the window over a song
  {  // a song with tempo changes: seconds of the measurement and beats of the song, both ways
    rest::MixSnap m;
    m.from = 4;
    m.bpm = 120;
    check(m.beatAt(1) == 6 && m.secAt(6) == 1, "one tempo");
    song::TempoPt p;
    p.b = 8;
    p.bpm = 60;
    m.tempo.set(120, false, {p});
    check(std::fabs(m.beatAt(3) - 9) < 1e-9 && std::fabs(m.secAt(9) - 3) < 1e-9, "across a tempo change");
  }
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
  // ---- the old windows, each under its own name
  auto win = [&](const char* cmd, const char* id, const char* pic) -> rest::Sheet* {
    R.run(cmd);
    waitFor([&] { return rest::MixStore::of(*app, rest::MixStore::Bars).fresh() && !rest::MixStore::of(*app, rest::MixStore::Whole).wanted(); });
    run(0.3);
    rest::Sheet* w = rest::findSheet(id);
    check(w != nullptr, std::string(cmd) + " opens its own window");
    if (w) shot(pic);
    return w;
  };
  std::function<bool(ui::View*, const std::string&)> says = [&](ui::View* v, const std::string& t) {
    if (v->describe().find(t) != std::string::npos) return true;
    for (auto& c : v->children()) if (says(c.get(), t)) return true;
    return false;
  };
  const std::string kName = "Kick", bName = "Sub Bass";
  auto rename = [&](const std::string& id, const std::string& n) { S->editTrack(S->trackIndex(id), "Rename", [n](fm::Value& v) { v = fm::objWith(v, fm::key("name"), fm::Value::str(n)); return true; }); };
  // the hot track is hot again, where it plays
  S->setMixValue(ht, "trim", fm::Value::num(0));
  S->setTrackNum(ht, "vol", 0.5);
  A->edited(true);
  A->locate(S->tracks[ht].clips[0].start);
  if (rest::Sheet* w = win("ni.gainStaging", "niGain", "old-gain")) {
    check(says(w, "Master: peaks at") && says(w, "hot into") && btn(w, "Measure again"), "gain staging: the hot track, the master, Measure again");
    if (ui::Button* b = btn(w, "Journey")) { b->onClick(); run(0.3); check(rest::findSheet("niJour") && A->selTrack == ht, "Journey selects the track and opens its journey"); rest::findSheet("niJour")->close(); run(0.1); } else check(false, "a Journey button per problem");
    w->close();
  }
  A->selectTrack(ht);
  if (rest::Sheet* w = win("ni.levelJourney", "niJour", "old-journey")) {
    ui::Button* f = btn(w, "Follow the selection");
    check(f && f->on() && says(w, S->tracks[ht].name), "the journey shows the selected track and follows it");
    const int other = S->trackIndex(own[3]);
    A->selectTrack(other);
    run(0.2);
    check(says(w, S->tracks[other].name), "another track is selected: its journey");
    w->close();
  }
  if (rest::Sheet* w = win("ni.monoLoss", "niMono", "old-mono")) {
    ui::Button* m = btn(w, "Hear in mono");
    check(m && btn(w, "Whole song") && btn(w, "Measure again"), "mono loss: its three buttons");
    if (m) { m->onClick(); run(0.2); check(app->frame().prefs.flag("audio.monoCheck"), "Hear in mono is the Mono switch"); app->frame().prefs.set("audio.monoCheck", frame::Json(false)); }
    if (ui::Button* b = btn(w, "Whole song")) { b->onClick(); waitFor([&] { return rest::MixStore::of(*app, rest::MixStore::Whole).fresh(); }); run(0.2); check(btn(w, "Whole song")->on(), "Whole song measures the whole song"); }
    w->close();
  }
  if (rest::Sheet* w = win("ni.hpHints", "niHp", "old-hp")) { check(says(w, "Suggestions: click to cut"), "high-pass hints"); w->close(); }
  {
    const size_t n = fxN(own[4 % own.size()]), u = S->history().undoSteps().size();
    rest::lowCut(*app, own[4 % own.size()], 90);
    const size_t n2 = fxN(own[4 % own.size()]);
    rest::lowCut(*app, own[4 % own.size()], 120);
    check(n2 >= n && fxN(own[4 % own.size()]) == n2 && S->history().undoSteps().size() == u + 2, "a second cut moves the first one, no second EQ");
    R.run("edit.undo");
    R.run("edit.undo");
  }
  if (rest::Sheet* w = win("ni.freqMap", "niMap", "old-map")) {
    check(btn(w, "Layer: All tracks ▾") && btn(w, "Colours: Auto ▾"), "frequency map: Layer and Colours");
    w->close();
  }
  rename(own[0], kName);
  rename(own[1], bName);
  for (auto& t : S->tracks) if (t.id != own[0] && t.id != own[1]) for (auto* w : {"ick", "ass", "ub", "808"}) if (t.name.find(w) != std::string::npos) { rename(t.id, "Other"); break; }
  A->edited(true);
  if (rest::Sheet* w = win("ni.kickBass", "niKB", "old-kick")) {
    check(btn(w, "At the playhead") && btn(w, "‹") && btn(w, "›") && btn(w, "Play this bar"), "kick and bass lab: the bar buttons and Play this bar");
    check(says(w, "Kick note") && says(w, "Clash") && says(w, "Gap") && says(w, "Key"), "its four read-outs");
    w->close();
  }
  app->samples()->clipLog.feedMaster(1.2f, 33);
  app->samples()->clipLog.feed(own[2], 1.1f, 40);
  {  // Where it clipped: a click on a place shows it in the arrangement and in the Mixer
    const size_t had = app->ui().layers().size();
    R.run("mix.whereClipped");
    R.run("mix.whereClipped");
    run(0.3);
    check(app->ui().layers().size() == had + 1, "Where it clipped is one window, also when asked for twice");
    ui::View* w = app->ui().layers().back();
    std::function<ui::View*(ui::View*, const std::string&)> desc = [&](ui::View* v, const std::string& d) -> ui::View* {
      if (v->describe().rfind(d, 0) == 0) return v;
      for (auto& k : v->children()) if (ui::View* f = desc(k.get(), d)) return f;
      return nullptr;
    };
    auto press = [&](ui::View* v) {
      const SkRect r = v->winRect();
      app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1});
      app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1});
      run(0.4);
    };
    if (A->mixer()->hidden() == false) A->toggleMixer();
    ui::View* row = desc(w, "clip " + S->tracks[S->trackIndex(own[2])].name);
    check(row != nullptr, "the track that clipped is in its list by name");
    if (row) press(row);
    check(A->selTrack == S->trackIndex(own[2]) && !A->mixer()->hidden() && A->beatNow() == 40, "a click goes to its bar, selects the track and opens the Mixer");
    const SkRect strip = A->mixer()->stripRect(A->selTrack);
    check(!strip.isEmpty() && !SkRect::Intersects(strip, w->winRect()), "the window steps aside from that channel");
    shot("where-clipped");
    row = desc(w, "clip Master");
    if (row) press(row);
    check(row && A->beatNow() == 32 && !SkRect::Intersects(A->mixer()->stripRect(-1), w->winRect()), "the Master too");
    app->ui().closeLayer(w);
    A->toggleMixer();
    app->samples()->clipLog.choose("", 0);
    run(0.2);
  }
  if (rest::Sheet* w = win("ni.clipExplain", "niClip", "old-clip")) {
    waitFor([&] { return says(w, "Share") || says(w, "Inter-sample"); }, 5);
    shot("old-clip");
    check(says(w, "Inter-sample") && btn(w, "Play the moment") && btn(w, "Clear"), "why is this clipping: what adds up at the peak, and its buttons");
    w->close();
  }
  R.run("mix.mfit");
  run(0.2);
  check(rest::findSheet("mix.headroom") != nullptr, "Fit to headroom has its own window");
  if (auto* w = rest::findSheet("mix.headroom")) w->close();
  R.run("ni.clashes");
  run(0.2);
  check(rest::findSheet("mix.clash") != nullptr, "Clashes too");
  if (auto* w = rest::findSheet("mix.clash")) w->close();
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
  // ---- fair compare: Alt + click on an effect's on/off
  {
    int ft = -1, fi = -1;
    for (int t = 0; t < (int)S->tracks.size() && ft < 0; ++t)
      if (!S->tracks[t].bus && !S->tracks[t].group && !S->tracks[t].clips.empty() && !S->tracks[t].mute)
        for (int i = 0; i < (int)S->tracks[t].fx.size(); ++i) if (S->tracks[t].fx[i].on) { ft = t; fi = i; break; }
    check(ft >= 0, "a track with an effect");
    const std::string tid = S->tracks[ft].id, fid = S->tracks[ft].fx[fi].id;
    std::string asked;
    song::setSimMeasure([&](const std::string& scene, double, al::mm::Result& r) {
      asked = scene;
      r.rate = 12000; r.seconds = 16;
      al::mm::Track m;
      m.id = tid;
      m.slots = {{"", "in", 0.2f, 0.01}};
      for (auto& x : S->tracks[S->trackIndex(tid)].fx) if (x.on) m.slots.push_back({x.id, x.type, 0.4f, x.id == fid ? 0.04 : 0.01});  // +6.02 dB
      m.pow = {0.04f}; m.powOut = {0.02f}; m.out = {0.3f};
      r.tracks = {m};
    });
    auto isOn = [&] { return S->tracks[S->trackIndex(tid)].fx[fi].on; };
    auto power = [&]() -> ui::View* {
      std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
        if (v->describe().rfind("On / off. Alt + click", 0) == 0 && fi-- == 0) return v;
        for (auto& c : v->children()) if (ui::View* q = go(c.get())) return q;
        return nullptr;
      };
      const int keep = fi;
      ui::View* v = go(app->ui().root());
      fi = keep;
      return v;
    };
    auto click = [&](uint32_t mods) {
      ui::View* v = power();
      if (!v) { check(false, "the device's on/off button"); return; }
      PointerEvent e;
      e.mods = mods;
      e.kind = PointerEvent::Down; v->pointer(e, {5, 5});
      e.kind = PointerEvent::Up; v->pointer(e, {5, 5});
    };
    A->selectTrack(ft);
    run(0.5);
    const std::string plain = S->sceneJson(48000, "");
    A->togglePlay();
    run(0.3);
    check(A->playing(), "the song plays");
    click(kAlt);
    check(waitFor([&] { return !isOn(); }), "Alt + click while it plays: measured, then off");
    const double g = S->fairGain(tid);
    check(std::fabs(g - 2) < 0.01, "the track is lifted by the 6 dB the effect was adding (" + std::to_string(g) + ")");
    check(A->playing(), "and the song plays on");
    check(asked.empty(), "it was heard in the playing song, not rendered");
    const std::string file = S->sceneJson(48000, ""), live = S->sceneJsonLive(48000, "");
    check(file != live && file != plain && S->trackValue(S->trackIndex(tid)).get("vol").num() == S->tracks[S->trackIndex(tid)].vol, "only what plays is lifted: an export and the file are not");
    check(std::fabs(S->vcaGain(S->tracks[S->trackIndex(tid)]) - g) < 1e-9, "moving the fader keeps the match");
    run(0.3);
    shot("fair-compare");
    click(0);
    run(0.2);
    check(isOn() && S->fairGain(tid) == 1 && S->sceneJsonLive(48000, "") == S->sceneJson(48000, ""), "a plain click switches it on again and the match is gone");
    A->togglePlay();
    run(0.2);
    click(0);
    run(0.2);
    check(!isOn() && S->fairGain(tid) == 1, "a plain click only switches off");
    click(kAlt);
    run(0.2);
    check(isOn(), "Alt + click on an effect that is off switches it on");
    click(kAlt);
    check(waitFor([&] { return !isOn(); }) && S->fairGain(tid) > 1.9, "off with the match again");
    check(asked.find(tid) != std::string::npos, "the song stands still: that track was measured apart");
    A->undo();
    run(0.2);
    check(isOn() && S->fairGain(tid) == 1, "undo brings it back without a match");
    click(kAlt);
    waitFor([&] { return !isOn(); });
    R.run("fx.fairOff");
    check(isOn() && S->fairGain(tid) == 1, "End fair compare: on again");
  }
  song::setSimMeasure(nullptr);
  app.reset();
#if defined(FN_ENGINE)
  if (engine) {  // the same window over 421Thalamus: the real sound of the song
    song::useThalamus(argv[0]);
    app = std::make_unique<AppCore>(host);
    run(0.2);
    check(app->openSong(songPath), "the song opens with 421Thalamus");
    run(1);
    app->arrangement()->locate(256);
    app->frame().cmds.run("ni.gainStaging");
    rest::MixStore& ms = rest::MixStore::of(*app, rest::MixStore::Bars);
    const auto t0 = std::chrono::steady_clock::now();
    const auto took = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    while (!ms.fresh() && took() < 120) { run(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    std::printf("measured in %.1f s; %s\n", took(), ms.status().c_str());
    check(ms.fresh(), "8 bars around the playhead are measured in the background");
    if (auto m = ms.latest()) {
      song::Song* E = app->arrangement()->song();
      int heard = 0, want = 0, waves = 0;
      for (auto& t : E->tracks) {
        bool in = false;
        for (auto& c : t.clips) in = in || (!c.mute && (!c.midi || !c.notes.empty()) && c.start < m->to && c.start + c.len > m->from);
        if (!in || t.mute || t.bus || t.group) continue;
        ++want;
        const int i = m->find(t.id);
        if (i >= 0 && al::mm::lufs(m->r.tracks[i].powOut) > -70) ++heard; else std::printf("silent: %s\n", t.name.c_str());
        waves += i >= 0 && !m->r.tracks[i].wave.empty();
      }
      check(want > 0 && heard > want * 2 / 3 && waves == want, std::to_string(heard) + " of " + std::to_string(want) + " tracks with clips there have a level, MIDI tracks too");
    }
    run(0.3);
    shot("engine-gain");
    if (auto* w = rest::findSheet("niGain")) w->close();
    for (auto& [cmd, id] : std::vector<std::pair<const char*, const char*>>{{"ni.levelJourney", "niJour"}, {"ni.monoLoss", "niMono"}, {"ni.kickBass", "niKB"}}) {
      app->frame().cmds.run(cmd);
      for (int i = 0; i < 200; ++i) { run(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
      shot(std::string("engine-") + id);
      if (auto* w = rest::findSheet(id)) w->close();
    }
    {  // fair compare while the real song plays: it plays on, and both ways of measuring agree
      ui::ArrangeScreen* E = app->arrangement();
      song::Song* Q = E->song();
      int ft = -1, fi = -1;
      for (int t = 0; t < (int)Q->tracks.size() && ft < 0; ++t) {
        const song::Track& T = Q->tracks[t];
        bool in = false;
        for (auto& c : T.clips) in = in || (!c.mute && c.start < 280 && c.start + c.len > 256);
        if (in && !T.bus && !T.group && !T.mute) for (int i = 0; i < (int)T.fx.size(); ++i) if (T.fx[i].on) { ft = t; fi = i; break; }
      }
      check(ft >= 0, "an effect that sounds there");
      auto wait = [&](const std::function<bool()>& f) { for (int i = 0; i < 1000 && !f(); ++i) { run(0.02); std::this_thread::sleep_for(std::chrono::milliseconds(18)); } return f(); };
      const std::string id = Q->tracks[ft].id, fx = Q->tracks[ft].fx[fi].id;
      auto on = [&] { return Q->tracks[ft].fx[fi].on; };
      E->locate(256);
      E->onFair(ft, fx);
      check(wait([&] { return !on(); }), "standing still: measured and off");
      const double still = Q->fairGain(id);
      E->onFair(ft, fx);
      check(on(), "on again");
      E->locate(256);
      E->togglePlay();
      wait([&] { return E->playing() && E->beatNow() > 257; });
      E->onFair(ft, fx);
      check(wait([&] { return !on(); }) && E->playing(), "while it plays: heard, off, and the song plays on");
      std::printf("%s on %s: %.2f dB standing still, %.2f dB playing\n", Q->tracks[ft].fx[fi].type.c_str(), Q->tracks[ft].name.c_str(), 20 * std::log10(still), 20 * std::log10(Q->fairGain(id)));
      check(std::fabs(20 * std::log10(still / Q->fairGain(id))) < 3, "both ways agree within 3 dB (other bars)");
      E->togglePlay();
      wait([&] { return !E->playing(); });

      // a reference track over the real engine: starts with the song at its place, starts again after a jump, stops with it
      files::Pcm tone;
      tone.sr = 44100;
      for (int i = 0; i < 44100 * 200; ++i) tone.L.push_back((float)(0.3 * std::sin(i * 0.05) + 0.2 * std::sin(i * 0.4)));
      std::string err;
      files::WriteOpts wo;
      check(files::writeAudio(out + "/tone.wav", tone, wo, err), "a reference file");
      host.nextOpen = {out + "/tone.wav"};
      app->frame().cmds.run("ref.panel");
      std::function<ui::Button*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& t) -> ui::Button* {
        if (v->describe() == t && v->tip.rfind("Choose one", 0) == 0) return static_cast<ui::Button*>(v);
        for (auto& k : v->children()) if (ui::Button* b = find(k.get(), t)) return b;
        return nullptr;
      };
      if (ui::Button* b = find(rest::findSheet("refs"), "Add reference\xE2\x80\xA6")) b->onClick();
      song::Engine& G = E->engine();
      check(wait([&] { return G.refOn; }), "the reference is on");
      wait([&] { return Q->value().get("refT").get("mix").isNum(); });
      const int n0 = G.refPlays;
      E->locate(64);
      E->togglePlay();
      check(wait([&] { return G.refPlays > n0; }) && std::fabs(G.refAt - 64 * 60 / Q->bpm) < 0.3, "it starts with the song, at the same place");
      wait([&] { return E->beatNow() > 68; });
      const int n1 = G.refPlays;
      E->locate(128);
      check(wait([&] { return G.refPlays > n1; }), "again after a jump");
      wait([&] { return E->beatNow() > 134; });
      check(std::fabs(G.refAt - 128 * 60 / Q->bpm) < 0.3 && G.refPlays - n1 <= 2 && n1 - n0 <= 2, "at the new place, and it plays on without starting over");
      shot("engine-references");
      const int s0 = G.refStops;
      E->togglePlay();
      check(wait([&] { return G.refStops > s0; }), "and stops with the song");
      app->frame().cmds.run("ref.flip");
      check(!G.refOn, "the mix again");
      rest::findSheet("refs")->close();
      app->frame().cmds.run("ni.energyArc");
      rest::MixStore& arc = rest::MixStore::of(*app, rest::MixStore::Arc);
      check(wait([&] { return arc.latest() && arc.latest()->from >= 32; }), "the energy arc measures piece by piece");
      const double got = arc.latest() ? arc.latest()->from : 0;
      E->locate(0);
      E->togglePlay();
      wait([&] { return E->playing() && E->beatNow() > 2; });
      check(E->playing() && !arc.fresh(), "Play goes first");
      E->togglePlay();
      wait([&] { return !E->playing(); });
      check(wait([&] { return arc.latest() && arc.latest()->from > got; }), "and it goes on where it was");
      run(0.3);
      shot("engine-energy-arc");
      app->frame().cmds.run("ni.energyArc");
    }
    app.reset();
  }
#else
  if (engine) check(false, "--engine needs a build with FN_ENGINE");
#endif
  std::printf("\n%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
