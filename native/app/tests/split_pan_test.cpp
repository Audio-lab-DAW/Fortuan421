// Fortuan Native: split stereo pan (24 Dec 2026): a track's left and right channel each have a place between the speakers.
//   fortuan_native_split_pan_test --out DIR [--song FILE] [--engine]      (exit 0 = every check passed)
// Real pointer events: the right-click menu and the two brackets in a track header, the Mixer, its Focus panel and the strip
// beside the devices. --engine: exports through 421Thalamus (builds with FN_ENGINE) of a sound with one tone on the left and
// another on the right, so that the four gains can be read from the file.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "ai/audio.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "devices/track_strip.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/focus.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using ui::SplitPan;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool like(double a, double b, double by = .002) { return std::fabs(a - b) <= by; }
std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return b; }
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

// ---- the song alone
void songChecks(const std::string& out) {
  const char* kSong = R"({"bpm":120,"tracks":[
    {"id":"a","name":"A","kind":"audio","vol":0.8,"pan":0.4,"fx":[],"lanes":[],"clips":[]},
    {"id":"b","name":"B","kind":"audio","vol":0.8,"pan":-0.5,"fx":[],"lanes":[],"clips":[]}]})";
  song::Song s;
  s.openValue(parse(kSong), "Split");
  auto node = [&](const char* id) { const Value N = parse(s.sceneJson(48000, "")).get("nodes"); for (size_t i = 0; i < N.size(); ++i) if (N.at(i).get("id").str() == id) return N.at(i); return Value(); };
  auto pids = [&](int t) { std::string o; for (const song::Knob& k : song::knobsOf(s.value().get("tracks"), t)) o += k.pid + " "; return o; };
  check(node("a").get("panl").isNull() && pids(0).find(":panl") == std::string::npos, "not split: the scene and the list of knobs are as before");
  s.setSplit({s.splitTurned(0, true), s.splitTurned(1, true)}, "Split stereo pan");
  const auto &A = s.tracks[0], &B = s.tracks[1];
  check(A.split && like(A.panL, -.2) && like(A.panR, 1) && A.pan == 0 && like(A.panMid(), .4), "a pan of 0.4 becomes left at -0.2 and right at 1 (" + num(A.panL) + ", " + num(A.panR) + ")");
  check(B.split && like(B.panL, -1) && like(B.panR, 0) && B.pan == 0, "a pan of -0.5 becomes left at -1 and right at 0");
  check(like(node("a").get("panl").num(), -.2) && like(node("a").get("panr").num(), 1), "the scene carries both places");
  check(pids(0).find("t:a:panl t:a:panr") != std::string::npos, "both sides are knobs that lanes, modulators and controllers can move");
  s.undo();
  check(!s.tracks[0].split && !s.tracks[1].split && s.tracks[0].pan == .4, "two tracks split at once are one undo step");
  s.redo();
  s.setTrackValue(0, "panl", 1, false);
  s.setTrackValue(0, "panr", -.5, false);
  check(s.tracks[0].panL == 1 && s.tracks[0].panR == -.5 && s.tracks[0].split, "each side is set on its own, past the other too");
  std::string err;
  const std::string f = out + "/split.421";
  song::Song again;
  check(s.save(f, err) && again.open(f, err) && again.tracks[0].split && again.tracks[0].panL == 1 && again.tracks[0].panR == -.5, "saved and opened again: the same places " + err);
  s.setSplit({s.splitTurned(0, false)}, "Stereo pan");
  check(!s.tracks[0].split && like(s.tracks[0].pan, .25) && node("a").get("panl").isNull(), "off: the pan stands in the middle of the two");
  s.setSplit({s.splitTurned(0, true)}, "Split stereo pan");
  check(s.tracks[0].panL == 1 && s.tracks[0].panR == -.5, "on again: the places it had");
  s.setTrackValue(0, "pan", .5, false);
  check(like(s.tracks[0].panMid(), .625) && like(s.tracks[0].panFor(.625), .5), "the pan moves both, and is found back from where the sound sits");
  s.setTrackValue(1, "pan", 0, false);
  s.setSplit({s.splitTurned(1, false)}, "off");
  std::vector<song::Pt> ramp(2);
  ramp[1].b = 8; ramp[1].v = 1;
  s.setPoints(1, "p:t:b:pan", "", ramp, false);
  s.setSplit({s.splitTurned(1, true)}, "on");
  check(s.panRuled(1) && s.tracks[1].panL == -1 && s.tracks[1].panR == 1, "a pan with a lane goes on moving, over the whole width");
}

// ---- the app
struct Rig {
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  int W = 1440, H = 900;
  double now = 0;
  void settle(double s = .1) {
    for (double t = 0; t < s; t += 1 / 60.0) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 1000 / 60.0});
    }
  }
  void shot(const std::string& name, SkRect r) {
    settle(.4);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    auto img = surf->makeImageSnapshot(SkIRect::MakeLTRB(int(r.left() * 2), int(r.top() * 2), int(r.right() * 2), int(r.bottom() * 2)));
    SkPixmap pm;
    if (img && img->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  void ev(PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) { app->pointer({k, p.x(), p.y(), button, clicks, mods}); }
  void click(SkPoint p, int button = 0, int clicks = 1) { ev(PointerEvent::Move, p); ev(PointerEvent::Down, p, button, clicks); ev(PointerEvent::Up, p, button, clicks); settle(); }
  void drag(SkPoint a, float dx, uint32_t mods = 0, bool drop = true) {
    ev(PointerEvent::Move, a);
    ev(PointerEvent::Down, a, 0, 1, mods);
    for (int i = 1; i <= 8; ++i) ev(PointerEvent::Move, {a.x() + dx * i / 8, a.y()}, 0, 1, mods);
    if (drop) ev(PointerEvent::Up, {a.x() + dx, a.y()}, 0, 1, mods);
    settle();
  }
  static ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  bool menu(const std::string& t) {  // an entry of the open menu
    settle(.3);
    const auto open = app->ui().layers();
    for (auto it = open.rbegin(); it != open.rend(); ++it)
      if (ui::View* f = find(*it, t)) { click({f->winRect().centerX(), f->winRect().centerY()}); settle(.3); return true; }
    return false;
  }
};

void appChecks(const std::string& out, const std::string& songPath) {
  TestHost host;
  host.dir = out + "/state";
  Rig R;
  R.out = out;
  R.surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(R.W * 2, R.H * 2, SkColorSpace::MakeSRGB()));
  R.app = std::make_unique<AppCore>(host, 0, false);
  R.settle(.2);
  check(R.app->openSong(songPath), "the song opens");
  ui::ArrangeScreen* A = R.app->arrangement();
  song::Song* S = A->song();
  if (!S) return;
  int ti = -1;
  for (size_t i = 0; i < S->tracks.size() && ti < 0; ++i) if (!S->tracks[i].bus && !S->tracks[i].group && !S->tracks[i].hidden && S->tracks[i].pan == 0) ti = (int)i;
  A->selectTrack(ti);
  R.settle();
  const auto T = [&]() -> const song::Track& { return S->tracks[(size_t)ti]; };
  const auto fresh = [&](double l, double r, double pan = 0) { A->setSplit({{ti, true, l, r, pan}}, "test"); R.settle(); };
  const auto steps = [&](const std::function<void()>& f) { const Value was = S->value(); f(); S->undo(); const bool one = fm::equal(S->value().get("tracks"), was.get("tracks")); S->redo(); A->edited(true); R.settle(); return one; };

  // the same moves on one box after another: header, Mixer, Focus panel, the strip beside the devices
  const auto moves = [&](const std::string& where, const std::function<SkRect()>& box) {
    fresh(-1, 1);
    const auto at = [&](double v) { const SkRect b = box(); return SkPoint{SplitPan::spot(b, v), b.centerY()}; };
    const float unit = std::max(50.f, box().width() / 2 - 4);
    const bool one = steps([&] { R.drag(at(-1), unit); });
    check(one && like(T().panL, 0, .03) && T().panR == 1 && T().pan == 0, where + ": the left bracket is dragged alone, one undo step (" + num(T().panL) + ", " + num(T().panR) + ")");
    R.drag(at(1), -unit * 1.5f);
    check(like(T().panR, -.5, .03) && like(T().panL, 0, .03), where + ": the right one goes past it (" + num(T().panR) + ")");
    fresh(-1, .5);
    R.drag(at(-1), unit, kShift);
    check(like(T().panL, -.9, .02), where + ": Shift is fine (" + num(T().panL) + ")");
    fresh(-1, 1);
    R.drag(at(0), unit / 2);
    check(like(T().pan, .5, .03) && T().panL == -1 && T().panR == 1, where + ": the band moves both, as the pan does (" + num(T().pan) + ")");
    const SplitPan::Sides was = A->sidesNow(T());
    R.drag(at(1), -unit / 2);
    const SplitPan::Sides is = A->sidesNow(T());
    check(like(is.l, was.l, .01) && like(is.r, .5, .03) && T().pan == 0, where + ": then one side alone: the other stays where it is heard (" + num(was.l) + " and " + num(is.l) + ")");
    fresh(0, 0);
    R.drag(at(0), unit / 2, kAlt);
    check(like(A->sidesNow(T()).l, .5, .03) && like(A->sidesNow(T()).r, .5, .03), where + ": Alt takes both at once");
    fresh(-.4, .6);
    R.click(at(-.4), 0, 1);
    check(T().panL == -.4 && T().panR == .6, where + ": a click changes nothing");
    R.click(at(-.4), 0, 2);
    check(T().panL == -1 && T().panR == .6, where + ": a double-click on a bracket puts that one back");
    fresh(-.6, .6, .3);
    R.click(at(.3), 0, 2);
    check(T().panL == -1 && T().panR == 1 && T().pan == 0, where + ": a double-click between them puts both back");
  };

  // ---- the header
  ui::ArrHeaders* hd = A->headers();
  const auto hdr = [&] { return hd->panRect(ti).makeOffset(hd->winRect().left(), hd->winRect().top()); };
  R.click({hdr().centerX(), hdr().centerY()}, 1);
  R.shot("1-menu", SkRect::MakeXYWH(0, 60, 720, 420));
  check(R.menu("Split stereo pan") && T().split && T().panL == -1 && T().panR == 1, "header: right-click on the pan, Split stereo pan");
  moves("header", hdr);
  fresh(-.6, .4);
  R.shot("2-header", SkRect::MakeXYWH(0, 60, 720, 420));
  R.click({hdr().centerX(), hdr().centerY()}, 1);
  R.shot("3-menu-split", SkRect::MakeXYWH(0, 60, 720, 420));
  check(R.menu("Swap left and right") && T().panL == .4 && T().panR == -.6, "Swap left and right");
  R.shot("4-swapped", SkRect::MakeXYWH(0, 60, 720, 420));
  R.click({hdr().centerX(), hdr().centerY()}, 1);
  check(R.menu("Automation lane: left channel") && std::any_of(T().lanes.begin(), T().lanes.end(), [&](const song::Lane& l) { return l.key == "p:t:" + T().id + ":panl" && l.label == "Pan left channel"; }), "a lane for the left channel, with its name");
  {  // a lane moves one side: the header follows the playhead
    std::vector<song::Pt> P(2);
    P[1].b = 8; P[1].v = 1;
    S->setPoints(ti, "p:t:" + T().id + ":panl", "", P, false);
    A->edited(true);
    A->locate(4);
    R.settle();
    check(like(A->sidesNow(T()).l, 0, .02), "the lane moves the left channel (" + num(A->sidesNow(T()).l) + ")");
    S->undo(); S->undo();
    A->edited(true);
    A->locate(0);
  }
  R.click({hdr().centerX(), hdr().centerY()}, 1);
  const bool back = R.menu("Stereo pan");
  check(back && !T().split && like(T().pan, -.1), "back to one pan, in the middle of the two (" + num(T().pan) + ")");

  // ---- the strip beside the devices
  dev::TrackStrip* st = R.app->devicesDock()->strip();
  check(st != nullptr, "the strip beside the devices is there");
  if (st) {
    const auto pan = [&] { const SkRect w = st->winRect(); return st->rect(dev::TrackStrip::Pan).makeOffset(w.left(), w.top()); };
    R.click({pan().centerX(), pan().centerY()}, 1);
    check(R.menu("Split stereo pan") && T().split, "strip: right-click on the pan, Split stereo pan");
    moves("strip", [&] { const SkRect w = st->winRect(); return st->splitBox().makeOffset(w.left(), w.top()); });
    fresh(-.6, .4);
    R.shot("5-strip", st->winRect().makeOutset(10, 10));
  }

  // ---- the Mixer
  A->splitPan(ti, false);
  A->toggleMixer();
  ui::MixerPanel* M = A->mixer();
  M->setView(ui::MixerOpts::kConsole);
  R.settle(.5);
  const auto strip = [&] { return M->strips()[(size_t)ti]; };
  const auto mbox = [&] { const SkRect w = strip()->winRect(); return strip()->panRect().makeOffset(w.left(), w.top()); };
  R.click({mbox().centerX(), mbox().centerY()}, 1);
  R.shot("6-mixer-menu", SkRect::MakeXYWH(0, 60, 900, 640));
  check(R.menu("Split stereo pan") && T().split, "Mixer: right-click on the pan, Split stereo pan");
  moves("Mixer", mbox);
  fresh(-.6, .4);
  R.shot("7-mixer", SkRect::MakeXYWH(0, 60, 900, 640));
  R.drag({SplitPan::spot(mbox(), .4), mbox().centerY()}, -70, 0, false);
  R.shot("8-mixer-drag", strip()->winRect());
  R.ev(PointerEvent::Up, {SplitPan::spot(mbox(), .4) - 70, mbox().centerY()});
  for (int k : {2, 3}) { M->opts.panKind = k; M->optsChanged(); R.settle(); check(strip()->panRect().height() > 24 && !strip()->panScope()->hidden() == (M->opts.scope == ui::PicView::Cross || M->opts.scope == ui::PicView::Dots), "Mixer: the pan drawn as a dial: a split one is a slider all the same"); }
  M->opts.panKind = 1;
  M->optsChanged();

  // two selected channels at once
  int two = -1;
  for (size_t i = (size_t)ti + 1; i < S->tracks.size() && two < 0; ++i) if (!S->tracks[i].bus && !S->tracks[i].group) two = (int)i;
  A->setTrackSel({T().id, S->tracks[(size_t)two].id});
  A->splitPan(ti, false);
  const bool one = steps([&] { A->splitPan(ti, true); });
  check(one && T().split && S->tracks[(size_t)two].split, "two selected channels are split together, one undo step");
  A->splitPan(ti, false);
  check(!T().split && !S->tracks[(size_t)two].split, "and together back");
  A->setTrackSel({});
  A->selectTrack(ti);

  // ---- the Focus panel
  M->setView(ui::MixerOpts::kFocus);
  A->splitPan(ti, true);
  R.settle(.5);
  ui::SplitPanBox* fb = M->focusPane()->splitBox();
  check(fb && !fb->hidden() && !M->focusPane()->dial("t:" + T().id + ":pan"), "Focus: the split pan stands where the dial was");
  if (fb) {
    moves("Focus", [&] { ui::SplitPanBox* b = M->focusPane()->splitBox(); return b->box().makeOffset(b->winRect().left(), b->winRect().top()); });
    fresh(-.6, .4);
    R.shot("9-focus", M->focusPane()->winRect());
    fb = M->focusPane()->splitBox();
    R.click({fb->winRect().centerX(), fb->winRect().top() + 16}, 1);
    check(R.menu("Stereo pan") && !T().split && M->focusPane()->dial("t:" + T().id + ":pan"), "Focus: and its menu brings the dial back");
  }
}

// ---- heard
void engineChecks(const std::string& out, const char* argv0) {
  song::useThalamus(argv0);
  auto e = song::makeEngine();
  const std::string dir = out + "/thal";
  fs::create_directories(dir);
  int folders = 0;
  constexpr double kPi = 3.14159265358979, kF[2] = {440, 660};  // the tone on the left channel, the one on the right
  auto wait = [&](bool& done) { for (int i = 0; i < 1500 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
  auto fresh = [&](song::Song& s, bool mono = false) {
    s.openValue(parse(R"({"bpm":120,"master":0,"tracks":[]})"), "Split");
    std::vector<float> a(96000), b(96000);
    for (size_t i = 0; i < a.size(); ++i) { a[i] = (float)(.3 * std::sin(2 * kPi * kF[0] * i / 48000)); b[i] = (float)(.3 * std::sin(2 * kPi * kF[1] * i / 48000)); }
    std::string err;
    int t = -1;
    s.writeAudio(dir + "/audio" + std::to_string(++folders), err);
    const std::string buf = s.addAudio(a, mono ? std::vector<float>{} : b, 48000, err);
    s.addAudioTrack(-1, "Tones", buf, 0, "Tones", "Tones", &t);
    s.setTrackNum(0, "vol", 1);
    check(t == 0 && !buf.empty(), "a sound with a tone on each side " + err);
  };
  int n = 0;
  std::string answer;
  struct Gains { double g[2][2]; std::vector<float> L, R; };  // [tone][speaker]
  auto play = [&](song::Song& s, double from = .5, double to = 1.5) {
    song::Engine::BounceJob j;
    j.scene = s.sceneJson(48000, s.audioDir());
    j.autoList = s.autoListJson();
    j.out = dir + "/s" + std::to_string(++n) + ".wav";
    j.to = 4;
    bool done = false, ok = false;
    e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; answer = r; });
    wait(done);
    ai::Audio au;
    std::string er;
    Gains q{};
    if (!ok || !ai::readWav(j.out, au, er) || au.ch.size() < 2) { check(false, "the export: " + answer + er); return q; }
    q.L = au.ch[0];
    q.R = au.ch[1];
    for (int f = 0; f < 2; ++f) for (int c = 0; c < 2; ++c) {
      double x = 0, y = 0;
      const size_t a = (size_t)(from * 48000), z = std::min(au.ch[c].size(), (size_t)(to * 48000));
      for (size_t i = a; i < z; ++i) { const double w = 2 * kPi * kF[f] * i / 48000; x += au.ch[c][i] * std::sin(w); y += au.ch[c][i] * std::cos(w); }
      q.g[f][c] = 2 * std::hypot(x, y) / (double)(z - a) / .3;
    }
    return q;
  };
  auto say = [](const Gains& q) { return "left tone " + num(q.g[0][0]) + " / " + num(q.g[0][1]) + ", right tone " + num(q.g[1][0]) + " / " + num(q.g[1][1]); };
  auto is = [&](const Gains& q, double ll, double lr, double rl, double rr) { return like(q.g[0][0], ll, .01) && like(q.g[0][1], lr, .01) && like(q.g[1][0], rl, .01) && like(q.g[1][1], rr, .01); };
  auto split = [](song::Song& s, double l, double r, double pan = 0) { s.setSplit({{0, true, l, r, pan}}, "t"); };
  {
    song::Song s;
    fresh(s);
    bool done = false, ok = false;
    e->load(s.sceneJson(48000, s.audioDir()), dir, [&](bool o, std::string) { done = true; ok = o; });
    wait(done);
    check(ok, "421Thalamus loads the song");
    const Gains p = play(s);
    const double top = p.g[0][0];
    check(top > .5 && is(p, top, 0, 0, top), "no split, pan in the middle: each tone on its own side (" + say(p) + ")");
    const double h = top * std::sqrt(.5);
    split(s, -1, 1); { const Gains q = play(s); check(q.L == p.L && q.R == p.R, "split on, nothing moved: the same samples"); }
    split(s, 1, -1); { const Gains q = play(s); check(is(q, 0, top, top, 0), "left and right swapped (" + say(q) + ")"); }
    split(s, 0, 1); { const Gains q = play(s); check(is(q, h, h, 0, top), "the left channel in the middle, the right one stays (" + say(q) + ")"); }
    split(s, -1, -1); { const Gains q = play(s); check(is(q, top, 0, top, 0), "both on the left: nothing is lost (" + say(q) + ")"); }
    for (double pan : {.4, -.7}) {  // turning the split on does not change the sound
      s.setSplit({{0, false, -1, 1, pan}}, "t");
      const Gains a = play(s);
      s.setSplit({s.splitTurned(0, true)}, "t");
      const Gains b = play(s);
      double worst = 0;
      for (size_t i = 0; i < a.L.size() && i < b.L.size(); ++i) worst = std::max({worst, (double)std::fabs(a.L[i] - b.L[i]), (double)std::fabs(a.R[i] - b.R[i])});
      check(worst < 1e-3, "a pan of " + num(pan) + " split: it sounds the same (largest difference " + num(worst * 1000) + " thousandths)");
    }
    split(s, -1, 1, .5); { const Gains q = play(s); check(is(q, h, h, 0, top), "the pan moves both sides of a split one (" + say(q) + ")"); }
    split(s, -1, 1);
    std::vector<song::Pt> P(2);
    P[1].b = 4; P[1].v = 1;
    s.setPoints(0, "p:t:" + s.tracks[0].id + ":panl", "", P, false);
    { const Gains q = play(s, .05, .15), z = play(s, 1.85, 1.95);
      check(q.g[0][0] > 5 * q.g[0][1] && z.g[0][1] > 5 * z.g[0][0] && like(z.g[1][1], top, .02) && answer.find("\"autoMissing\":[]") != std::string::npos, "a lane carries the left channel over, the right one stays (" + say(q) + "; " + say(z) + ")"); }
  }
  {
    song::Song s;
    fresh(s, true);
    const Gains p = play(s);
    split(s, -1, 1); { const Gains q = play(s); check(like(q.g[0][0], p.g[0][0], .01) && like(q.g[0][1], p.g[0][1], .01), "a mono sound, split: as before (" + say(q) + ")"); }
    split(s, 1, 1); { const Gains q = play(s); check(q.g[0][0] < .01 && q.g[0][1] > p.g[0][0], "both to the right: it is on the right (" + say(q) + ")"); }
    split(s, -1, 0); const Gains a = play(s);
    s.setSplit({{0, false, -1, 1, -.5}}, "t"); const Gains b = play(s);
    check(like(a.g[0][0], b.g[0][0], .01) && like(a.g[0][1], b.g[0][1], .01), "a mono sound sits in the middle of the two");
  }
  {  // while it plays: the values glide, and the engine takes them without loading anything again
    song::Song s;
    fresh(s);
    split(s, -1, 1);
    bool done = false;
    std::string way;
    auto send = [&] { done = false; e->loadScene(s.sceneLive(48000, s.audioDir()), dir, false, [&](bool, std::string r) { done = true; way = r; }); wait(done); };
    send();
    e->play(0);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    split(s, 0, .5);
    send();
    check(way.find("\"way\":\"values\"") != std::string::npos, "a moved side while it plays is a value, not a new song");
    s.setSplit({s.splitTurned(0, false)}, "t");
    send();
    check(way.find("\"way\":\"values\"") != std::string::npos, "and so is switching it off");
    e->stop();
  }
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "split-pan-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  bool engine = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
    else if (a == "--engine") engine = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  songChecks(out);
  if (engine) engineChecks(out, argv[0]);
  else appChecks(out, songPath);
  std::printf("%d of %d checks failed\n", gFails, gChecks);
  return gFails ? 1 : 0;
}
