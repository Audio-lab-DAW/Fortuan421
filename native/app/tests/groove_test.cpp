// Fortuan Native: grooves, headless (song/groove.h, rest/groove_window.h): reading one from notes and from audio, putting it
// on notes and audio, taking it off, undo, saving, the right-click menu, the Groove window and the marks on the clips.
//   fortuan_native_groove_test --out DIR [--engine]   (exit 0 = every check passed; PNGs go to DIR; --engine: 421Thalamus
// plays the grooved clips and the hits are measured in the sound)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "../../engine/jobs/aj_listen.h"
#include "arrange/arrange.h"
#include "arrange/warp_bar.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "rest/clip_menu.h"
#include "rest/groove_window.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using song::Groove;
using song::Song;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool is(double a, double b, double e = 1e-4) { return std::fabs(a - b) <= e; }
std::string gOut;
bool gEngine = false;

struct TestHost : Host {
  std::string clip, dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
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

// a decaying hit at each of these seconds, with its level
std::vector<float> hits(double secs, const std::vector<std::pair<double, double>>& at) {
  std::vector<float> o((size_t)(secs * 48000));
  uint32_t r = 1;
  for (auto [t, v] : at)
    for (size_t i = 0, k = (size_t)std::llround(t * 48000); i < 1900 && k + i < o.size(); ++i) { r = r * 1664525u + 1013904223u; o[k + i] += (float)(((r >> 8) / 16777216.f - .5f) * 1.6f * v * std::exp(-(float)i / 380.f)); }
  return o;
}
// eight bars at 120 BPM have 0.125 s a 1/16. late = how much later the 2nd and 4th 1/16 of each beat are, in 1/16
std::vector<std::pair<double, double>> beat(int bars, double late) {
  std::vector<std::pair<double, double>> o;
  for (int i = 0; i < bars * 16; ++i) o.push_back({0.002 + (i + (i % 2 ? late : 0)) * 0.125, i % 4 == 0 ? 1 : i % 2 ? 0.35 : 0.6});
  return o;
}
std::string note(double s, double l, int p, double v) {
  char t[96];
  std::snprintf(t, sizeof t, "{\"s\":%.6f,\"l\":%.4f,\"p\":%d,\"v\":%.3f}", s, l, p, v);
  return t;
}
std::string list(const std::vector<std::string>& v) { std::string o; for (auto& s : v) o += (o.empty() ? "" : ",") + s; return "[" + o + "]"; }

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  ui::ArrangeScreen* A;
  Song* S = nullptr;
  std::string dir;
  double now = 0;
  int W = 1600, H = 1240, songs = 0;
  explicit Rig(const std::string& d) : dir(d) {
    fs::create_directories(d + "/settings");
    host.dir = d + "/settings";
    app = std::make_unique<AppCore>(host, 50, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    app->showArrangement(true);
    A = app->arrangement();
  }
  // hats: notes with a late 2nd and 4th 1/16; bass: straight 1/16; keys: strummed chords and a triplet; drums: audio with the
  // same swing; loop: straight audio; odd: audio at another speed
  void fresh() {
    std::vector<std::string> hats, bass, keys;
    for (int i = 0; i < 32; ++i) {
      hats.push_back(note(i * .25 + (i % 2 ? .05 : 0), .1, 42, i % 4 == 0 ? 1 : i % 2 ? .4 : .7));
      if (i % 16 != 7) bass.push_back(note(i * .25, .2, 33 + (i * 5) % 12, .8));
    }
    for (int k = 0; k < 4; ++k) for (int j = 0; j < 3; ++j) keys.push_back(note(k * 1.75 + j * .02, 1, 60 + j * 4, .7));
    keys.push_back(note(7 + 2 / 3.0, .3, 72, .7));
    const std::string inst = fm::json::toText(dev::newInst(*dev::Catalog::get().inst("pluck")));
    const std::string head = R"(,"kind":"inst","vol":0.8,"pan":0,"fx":[],"inst":)" + inst;
    const std::string text = R"({"bpm":120,"tracks":[
      {"id":"t1","kind":"audio","name":"Drums","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"drums","name":"Drum loop","buf":"b1","start":0,"len":8,"off":0,"dur":4}]},
      {"id":"t2","kind":"audio","name":"Shaker","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"loop","name":"Shaker","buf":"b2","start":0,"len":8,"off":0,"dur":4},{"id":"odd","name":"Other speed","buf":"b3","start":8,"len":8,"off":0,"dur":4}]},
      {"id":"t3","name":"Hats","color":"#ffd166")" + head + R"(,"clips":[{"id":"hats","name":"Hats","start":0,"len":8,"off":0,"notes":)" + list(hats) + R"(}]},
      {"id":"t4","name":"Bass","color":"#80ed99")" + head + R"(,"clips":[{"id":"bass","name":"Bass line","start":0,"len":8,"off":0,"notes":)" + list(bass) + R"(},{"id":"bass2","name":"Bass two","start":8,"len":8,"off":0,"notes":)" + list(bass) + R"(}]},
      {"id":"t5","name":"Keys","color":"#b583ff")" + head + R"(,"clips":[{"id":"keys","name":"Keys","start":0,"len":8,"off":0,"notes":)" + list(keys) + R"(}]}]})";
    Value v;
    std::string err;
    if (!fm::json::read(text, v, err)) { check(false, "the test song reads: " + err); return; }
    app->ui().closeLayersAbove(nullptr);
    auto s = std::make_unique<Song>();
    s->openValue(v, "groove test " + std::to_string(++songs));
    s->writeAudio(dir + "/audio" + std::to_string(songs), err);
    std::vector<std::pair<double, double>> odd;
    for (int i = 0; i < 40; ++i) odd.push_back({i * .0937, 1});
    for (auto& [id, x] : std::vector<std::pair<std::string, std::vector<float>>>{{"b1", hits(4, beat(2, .24))}, {"b2", hits(4, beat(2, 0))}, {"b3", hits(4, odd)}})
      if (s->addAudioAs(id, x, x, 48000, err).empty()) check(false, "the test audio: " + err);
    A->openSong(std::move(s));
    S = A->song();
    settle();
  }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  }
  void settle(double s = .3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  bool until(const std::function<bool()>& f, double secs = 20) {
    for (int i = 0; i < secs * 200; ++i) { if (f()) return true; frame(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    return f();
  }
  void shot(const std::string& name) {
    settle(.4);
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((gOut + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  static ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  ui::View* findTop(const std::string& t) {
    auto ls = app->ui().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (ui::View* f = find(*it, t)) return f;
    return nullptr;
  }
  void clickAt(float x, float y, int button = 0) {
    for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) app->pointer({k, x, y, button, 1, 0});
    frame();
  }
  bool click(const std::string& t, int button = 0) {
    ui::View* v = findTop(t);
    if (!v) { check(false, "no \"" + t + "\" to click"); return false; }
    const SkRect r = v->winRect();
    clickAt(r.centerX(), r.centerY(), button);
    settle(.1);
    return true;
  }
  const song::Clip* clip(const std::string& id, int* track = nullptr) {
    int t, c;
    if (!S->findClip(id, t, c)) return nullptr;
    if (track) *track = t;
    return &S->tracks[(size_t)t].clips[(size_t)c];
  }
  // "Entry", "List > Entry", "List > List > Entry" of the clip's right-click menu
  bool menu(const std::string& id, std::string path) {
    int t = 0;
    const song::Clip* c = clip(id, &t);
    settle(.1);
    const SkRect r = A->timeline()->winRect();
    clickAt(r.left() + (float)((c->start + c->len * .15 - A->view().x0) * A->view().ppb), r.top() + A->rowTop(t) - A->view().y0 + 8, 1);
    settle(.1);
    for (size_t gt; (gt = path.find(" > ")) != std::string::npos; path = path.substr(gt + 3)) {
      ui::View* v = findTop(path.substr(0, gt));
      if (!v) { check(false, "no list \"" + path.substr(0, gt) + "\""); return false; }
      const SkRect b = v->winRect();
      app->pointer({PointerEvent::Move, b.centerX(), b.centerY(), 0, 1, 0});
      settle(.2);
    }
    return path.empty() || click(path);
  }
  std::vector<Song::ENote> notes(const std::string& id) { return S->clipNotes(id); }
  std::string stored(const std::string& id) { return fm::json::toText(S->clipValue(id)); }
};

Groove ready(const std::string& name) {
  for (const Groove& g : rest::readyGrooves()) if (g.name == name) return g;
  check(false, "a ready-made groove called " + name);
  return {};
}

void reading(Rig& R) {
  std::printf("\n-- reading a groove\n");
  R.fresh();
  Groove g;
  check(rest::readGroove(*R.app, "hats", g).empty() && g.steps() == 16 && g.bar == 16, "two equal bars of hats are one bar of groove");
  bool ok = true;
  for (int i = 0; i < g.steps(); ++i) ok &= g.hit[(size_t)i] && is(g.t[(size_t)i], i % 2 ? .2 : 0, 1e-3);
  check(ok, "every second 1/16 is 25 ms late, the others are on the grid");
  check(g.v[0] > g.v[2] && g.v[2] > g.v[1], "loud, soft, middle, soft: the accents");
  check(rest::readGroove(*R.app, "drums", g).empty() && g.steps() == 16, "the drum loop's groove is read from its sound");
  double e = 0;
  for (int i = 0; i < g.steps(); ++i) e = std::max(e, std::fabs(g.t[(size_t)i] - (i % 2 ? .24 : 0) - (i % 2 ? .016 : 0)));
  std::printf("     furthest off by %.1f ms\n", e * 125);
  check(e * 125 < 6, "within 6 ms of what was played");
  check(g.v[0] > g.v[2] && g.v[2] > g.v[1], "with its accents");
  const std::string why = rest::readGroove(*R.app, "odd", g);
  check(why.find("do not follow") != std::string::npos, "audio at another speed says so: " + why);
  // swung eighths
  song::SigMap sigs;
  std::vector<song::GrooveHit> h;
  for (int i = 0; i < 16; ++i) h.push_back({i * .5 + (i % 2 ? 1 / 6.0 : 0), 1});
  check(song::grooveFrom(h, sigs, 0, 8, "s", g).empty() && is(g.t[2], 2 / 3.0, 1e-3) && is(g.t[1], 1 / 3.0, 1e-3) && is(g.t[3], 1 / 3.0, 1e-3), "swung eighths: the 3rd 1/16 is late, the empty ones beside it lie between");
  // two bars that differ, a pushed first beat
  h.clear();
  for (int i = 0; i < 64; ++i) h.push_back({i * .25 + (i % 32 == 20 ? .08 : 0) - (i % 32 == 16 ? .03 : 0), 1});
  check(song::grooveFrom(h, sigs, 0, 16, "s", g).empty() && g.steps() == 32 && is(g.t[20], .32, 1e-3) && is(g.t[4], 0, 1e-3) && is(g.t[16], -.12, 1e-3), "a groove of two bars stays two bars");
  h.clear();
  for (int i = 0; i < 24; ++i) h.push_back({i * .25 + (i % 12 == 5 ? .05 : 0), 1});
  sigs.set(3, 4, {});
  check(song::grooveFrom(h, sigs, 0, 6, "s", g).empty() && g.bar == 12 && g.steps() == 12 && is(g.t[5], .2, 1e-3), "a bar of 3/4 has 12");
  const Groove back = Groove::from(g.value());
  check(back.bar == 12 && back.steps() == 12 && is(back.t[5], .2) && back.name == "s", "and is the same after saving");
  h.resize(2);
  check(!song::grooveFrom(h, sigs, 0, 6, "s", g).empty(), "two hits are no groove");
}

void onNotes(Rig& R) {
  std::printf("\n-- on notes\n");
  R.fresh();
  const Groove g = ready("MPC 16 · 62%");  // the 2nd and 4th 1/16 are 0.24 late and softer
  const std::string before = R.stored("bass");
  Song::GrooveWork w;
  const int had = R.S->setGroove({"bass"}, &g, {}, false, "Groove", &w);
  check(had == 1 && w.moved == 14 && w.left == 0, "the bass has it, 14 of 30 notes moved (" + std::to_string(w.moved) + ")");
  auto N = R.notes("bass");
  bool ok = true, own = true;
  for (const auto& n : N) {
    const double was = Song::ownStart(n);
    const int i = (int)std::lround(was * 4);
    ok &= is(n.s, i * .25 + (i % 2 ? .06 : 0)) && is(n.v, i % 2 ? .8 * .88 : .8, 1e-3);
    own &= is(was, i * .25) && is(Song::ownVel(n), .8);
  }
  check(ok, "each on its place in the groove, with its accent");
  check(own, "and each knows its own place and velocity");
  check(R.clip("bass")->groove && R.clip("bass")->groove->name == g.name, "the clip says which groove it has");
  R.S->setGroove({"bass"}, &g, {.5, 0}, false);
  N = R.notes("bass");
  check(is(N[1].s, .28) && is(N[1].v, .8), "Timing 50 %: half the way, from its own place; Accents 0 %: its own velocity");
  const Groove other = ready("Swing 8 · 66%");
  R.S->setGroove({"bass"}, &other, {}, false);
  N = R.notes("bass");
  check(is(N[1].s, .25) && is(N[2].s, .66) , "another groove starts from the notes' own places, nothing adds up");
  // moved by hand while it has the groove
  for (auto& n : N) if (is(n.s, .66)) { n.s += 1; n.p += 12; break; }
  R.S->setClipNotes("bass", N, false, "Move");
  R.S->setGroove({"bass"}, nullptr, {}, false);
  N = R.notes("bass");
  check(std::any_of(N.begin(), N.end(), [](auto& n) { return n.p >= 45 && is(n.s, 1.5); }), "a note dragged by a beat keeps its way back to the grid");
  R.S->undo(); R.S->undo();
  R.S->setGroove({"bass"}, nullptr, {}, false);
  check(R.stored("bass") == before, "taken off, the clip is byte for byte what it was");
  // cut in two: both halves keep it, and taken off every note is where it was
  {
    R.fresh();
    int bt = 0;
    R.clip("bass", &bt);
    auto places = [&] {
      std::vector<std::pair<double, int>> v;
      for (auto& c : R.S->tracks[(size_t)bt].clips) for (auto& n : R.S->clipNotes(c.id)) if (n.s > c.off - 1e-6 && n.s < c.off + c.len - 1e-6) v.emplace_back(c.start - c.off + n.s, (int)n.p);  // each half keeps the notes behind its edge
      std::sort(v.begin(), v.end());
      return v;
    };
    const auto was = places();
    R.S->setGroove({"bass"}, &g, {}, false);
    R.S->splitClips({"bass"}, 4);
    std::vector<std::string> ids;
    int with = 0;
    for (auto& c : R.S->tracks[(size_t)bt].clips) { ids.push_back(c.id); with += c.groove != nullptr; }
    check(with == 2, "split: both halves have the groove");
    R.S->setGroove(ids, nullptr, {}, false);
    const auto now = places();
    bool same = now.size() == was.size();
    for (size_t i = 0; same && i < was.size(); ++i) same = is(now[i].first, was[i].first) && now[i].second == was[i].second;
    check(same, "and taken off, all notes are back (" + std::to_string(now.size()) + " of " + std::to_string(was.size()) + ")");
  }
  // the first undo step brings all of it back too
  R.fresh();
  R.S->setGroove({"bass", "hats", "keys"}, &g, {}, false);
  const auto K = R.notes("keys");
  check(is(K[1].s - K[0].s, .02) && is(K[2].s - K[1].s, .02), "a strummed chord stays strummed");
  check(is(K.back().s, 7 + 2 / 3.0), "a triplet is left alone");
  const auto Hh = R.notes("hats");
  check(is(Hh[1].s, .31) && is(Song::ownStart(Hh[1]), .3), "notes that had a feel of their own land on the groove and keep it for later");
  check(R.S->undo() && !R.clip("bass")->groove && !R.clip("hats")->groove && !R.clip("keys")->groove, "three clips are one undo step");
  check(R.stored("bass") == before, "undo: as before");
  // off and on
  R.S->setGroove({"bass"}, &g, {1, 1, true}, false);
  N = R.notes("bass");
  check(is(N[1].s, .25) && R.clip("bass")->groove && R.clip("bass")->grooveSet.off, "off: the clip keeps it, the notes are at their own places");
  // a clip that is cut, joined, copied
  R.S->setGroove({"bass"}, &g, {}, false);
  // new notes drawn in the editor
  std::vector<Song::ENote> more = R.notes("bass");
  Song::ENote n; n.s = 1.75; n.l = .2; n.p = 60; n.v = .5;
  more.push_back(n);
  more.push_back(more[1]);
  more.back().s += 4; more.back().p = 70;
  R.S->grooveNew("bass", more);
  check(is(more[more.size() - 2].s, 1.81) && is(more.back().s, 4.31), "a note drawn on the grid follows the groove, a copied one is not moved twice");
}

void onAudio(Rig& R) {
  std::printf("\n-- on audio\n");
  R.fresh();
  const Groove g = ready("MPC 16 · 62%");
  const std::string before = R.stored("loop");
  check(rest::putGroove(*R.app, {"loop"}, g) == 1, "the straight loop gets the groove");
  const song::Clip* c = R.clip("loop");
  int late = 0, on = 0;
  double off = 0;
  for (size_t i = 1; i + 1 < c->warp.size(); ++i) {
    const double from = c->warp[i].base(), to = c->warp[i].b;
    const long k = std::lround(from * 4);
    off = std::max(off, std::fabs(to - k * .25 - (k % 2 ? .06 : 0)));
    (k % 2 ? late : on) += 1;
  }
  check(late == 16 && on >= 14 && off < 1e-6, "all its hits lie on the groove (" + std::to_string(late + on) + ")");
  check(c->warpOn && c->groove && R.S->history().undoSteps().size() == 1, "one undo step, hit markers and warp included");
  R.A->select({"loop"}, false);
  check(rest::grooveOnOff(*R.app, {"loop"}) && R.clip("loop")->grooveSet.off && is(R.clip("loop")->warp[2].b, R.clip("loop")->warp[2].base()), "off: its hits are back, the groove stays on it");
  rest::grooveOnOff(*R.app, {"loop"});
  check(!R.clip("loop")->grooveSet.off && R.clip("loop")->warp[2].b != R.clip("loop")->warp[2].base(), "and on again");
  check(rest::takeGrooveOff(*R.app, {"loop"}) && R.stored("loop") == before, "taken off: no warp and no markers either, as it was");
  check(rest::putGroove(*R.app, {"odd"}, g) == 0 && !R.clip("odd")->warpOn, "audio at another speed is refused, untouched");
  // the warp bar shows it, and its Amount moves it
  rest::putGroove(*R.app, {"loop"}, g);
  R.A->select({"loop"}, false);
  rest::openWarp(*R.app, "loop");
  R.settle();
  ui::WarpBar* B = R.A->warpBar();
  B->setAmount(.5, false);
  c = R.clip("loop");
  check(c->groove && is(c->grooveSet.timing, .5) && is(c->warpAmount, .5) && is(c->warp[1].b - c->warp[1].base(), (std::lround(c->warp[1].base() * 4) * .25 + (std::lround(c->warp[1].base() * 4) % 2 ? .06 : 0) - c->warp[1].base()) * .5, 1e-6), "Amount in the warp bar is the groove's Timing");
  B->setAmount(1, false);
  B->quantize(.25);
  check(!R.clip("loop")->groove && is(R.clip("loop")->warpGrid, .25), "a straight grid there takes its place");
  // lined up with a lead: its hits get other places, so the groove setting goes
  R.fresh();
  rest::putGroove(*R.app, {"loop"}, g);
  R.S->lineUpClips({{"loop", R.S->clipValue("loop"), {{.5, .55}, {2.5, 2.52}}}}, 1);
  c = R.clip("loop");
  check(c->warpOn && !c->groove && c->warpGrid == 0, "lined up with a lead: the groove setting goes, the warp stays");
  // from the arrangement screen alone, without the app (the Tips stage)
  R.fresh();
  {
    rest::GrooveHost h{R.A};
    bool shown = false;
    h.show = [&](const Groove& x) { shown = !x.empty(); };
    check(rest::extractGroove(h, "loop") && shown, "without the app: extracted and shown");
    R.A->select({"bass"}, false);
    auto w = rest::grooveWindow({R.A});
    w->refresh();
    const auto own = R.S->ownGrooves();
    check(!own.empty() && rest::putGroove(rest::GrooveHost{R.A}, {"bass"}, own.back()) == 1 && R.clip("bass")->groove, "and put on another clip");
    w->refresh();
  }
}

void windowAndMenu(Rig& R) {
  std::printf("\n-- right-click and the window\n");
  R.fresh();
  R.settle();
  R.A->select({"drums"}, false);
  check(R.menu("drums", "Groove > "), "Groove is in the clip's right-click menu");
  R.shot("1-menu");
  R.app->ui().closeLayersAbove(nullptr);
  R.settle(.1);
  check(R.menu("drums", "Groove > Extract groove"), "Extract groove");
  check(R.S->ownGrooves().size() == 1 && R.S->ownGrooves()[0].name == "Drum loop", "it is kept in the song under the clip's name");
  check(rest::findSheet("groove") != nullptr, "and the Groove window opens with it");
  R.shot("2-extracted");
  R.A->select({"bass"}, false);
  R.settle(.1);
  check(R.click("Drum loop"), "with the bass selected, a click on the groove");
  check(R.clip("bass")->groove && is(R.notes("bass")[1].s, .25 + (.24 + .016) * .25, .012) && is(R.notes("bass")[0].s, 0), "puts it on the bass");
  R.shot("3-on-bass");
  const auto now = R.notes("bass");
  check(R.click("Before") && is(R.notes("bass")[1].s, .25), "Before: as it was");
  R.shot("4-before");
  check(R.click("After") && is(R.notes("bass")[1].s, now[1].s), "After: with the groove");
  R.A->select({"loop"}, false);
  R.settle(.1);
  check(R.click("Triplet shuffle") && R.clip("loop")->groove, "a ready-made groove on audio");
  R.shot("5-on-audio");
  R.A->select({"bass", "loop", "hats"}, false);
  R.settle(.1);
  R.shot("6-three-clips");
  check(R.click("Take it off") && !R.clip("bass")->groove && !R.clip("loop")->groove, "Take it off, for all selected clips");
  R.S->undo();
  R.A->edited(true);
  R.settle(.1);
  check(R.clip("bass")->groove && R.clip("loop")->groove, "one undo brings both back");
  // Timing by the slider, live
  R.A->select({"bass"}, false);
  R.settle(.1);
  {
    std::vector<ui::Slider*> sl;
    std::function<void(ui::View*)> each = [&](ui::View* v) { if (v->describe() == "Slider") sl.push_back(static_cast<ui::Slider*>(v)); for (auto& k : v->children()) each(k.get()); };
    each(rest::findSheet("groove"));
    check(sl.size() == 2, "two sliders");
    const size_t steps = R.S->history().undoSteps().size();
    const SkRect b = sl[0]->winRect(), t = sl[0]->bar();
    const float y = b.centerY(), x1 = b.left() + t.right() - 2, xm = b.left() + t.centerX();
    R.app->pointer({PointerEvent::Move, x1, y, 0, 1, 0});
    R.app->pointer({PointerEvent::Down, x1, y, 0, 1, 0});
    for (int i = 1; i <= 8; ++i) { R.app->pointer({PointerEvent::Move, x1 + (xm - x1) * i / 8, y, 0, 1, 0}); R.frame(); }
    R.app->pointer({PointerEvent::Up, xm, y, 0, 1, 0});
    R.settle(.1);
    const double tm = R.clip("bass")->grooveSet.timing;
    check(tm > .4 && tm < .6 && is(R.notes("bass")[1].s, .25 + (now[1].s - .25) * tm, 1e-4), "Timing by the slider: the notes go with it (" + std::to_string(tm) + ")");
    check(R.S->history().undoSteps().size() == steps + 1, "one drag is one undo step");
  }
  // several clips from the menu
  R.A->select({"hats", "keys"}, false);
  R.settle(.1);
  check(R.menu("keys", "Groove > Ready-made > Laid back snare") && R.clip("hats")->groove && R.clip("keys")->groove, "from the menu on both selected clips");
  R.shot("7-arrangement");
  check(R.menu("keys", "Groove > Take the groove off") && !R.clip("keys")->groove, "and off again from the menu");
  // the song keeps it
  const std::string file = R.dir + "/g.421";
  std::string err;
  const std::string was = R.stored("bass");
  check(R.S->save(file, err), "saved " + err);
  auto s = std::make_unique<Song>();
  check(s->open(file, err) && fm::json::toText(s->clipValue("bass")) == was && s->ownGrooves().size() == 1, "saved and opened: the same groove, and its way back");
  R.app->frame().cmds.run("view.lightMode");
  R.settle(1);
  R.shot("9-light");
  R.app->frame().cmds.run("view.lightMode");
  // idle: nothing is drawn
  R.settle(1);
  int drawn = 0;
  for (int i = 0; i < 60; ++i) { R.now += 1 / 60.0; if (R.app->needsFrame(R.now)) { ++drawn; R.app->draw(R.surf->getCanvas(), R.W, R.H, 1, R.now); R.app->frameDone({2, -1, 16}); } }
  check(drawn <= 2, "with the window open and nothing moving nothing is drawn (" + std::to_string(drawn) + " frames in a second)");
  R.A->select({"hats"}, false);
  R.app->frame().cmds.run("groove.remove");
  for (const char* id : {"groove.extract", "groove.window", "groove.onOff", "groove.remove"}) check(R.app->frame().cmds.find(id) != nullptr, std::string("command ") + id);
}

void inTheEditor(Rig& R) {
  std::printf("\n-- in the note editor\n");
  R.fresh();
  const Groove g = ready("MPC 16 · 62%");
  rest::putGroove(*R.app, {"bass"}, g);
  R.A->openPianoRoll("bass");
  R.settle();
  ui::PianoRoll* P = R.A->pianoRoll();
  check(P != nullptr, "the note editor is open");
  if (!P) return;
  const size_t n = P->notes.size();
  Song::ENote x; x.s = 1.75; x.l = .2; x.p = 60; x.v = .5;
  P->notes.push_back(x);
  P->commit("Draw");
  R.settle(.1);
  const auto N = R.notes("bass");
  check(N.size() == n + 1 && P->notes.size() == n + 1 && std::any_of(N.begin(), N.end(), [](auto& q) { return q.p == 60 && is(q.s, 1.81); }), "a note drawn there follows the clip's groove");
  bool same = true;
  for (size_t i = 0; i < N.size(); ++i) same &= is(N[i].s, P->notes[i].s, 1e-5) && N[i].p == P->notes[i].p;
  check(same, "the editor shows what the song has");
  R.shot("8-editor");
}

void sound(Rig& R) {
  std::printf("\n-- the sound (421Thalamus)\n");
  R.fresh();
  const Groove g = ready("MPC 16 · 62%");
  auto played = [&](const std::string& track, const char* what) {
    std::vector<float> out;
    double sr = 0;
    bool done = false;
    song::Song::BouncePart part;
    part.tracks = {track};
    rest::renderPart(*R.app, part, 0, 8, 0, [&](files::Pcm a) { out = a.L; sr = a.sr; done = true; }, [&] { done = true; });
    check(R.until([&] { return done; }, 60) && !out.empty(), std::string(what) + " rendered");
    return out.empty() ? std::vector<double>() : al::aj::onsets(out.data(), out.data(), out.size(), sr);
  };
  auto swing = [&](const std::vector<double>& H) {  // how much later the 2nd and 4th 1/16 are than the others, ms
    std::printf("     %zu hits:", H.size());
    for (size_t i = 0; i < H.size() && i < 9; ++i) std::printf(" %.3f", H[i]);
    std::printf("\n");
    double a = 0, b = 0; int na = 0, nb = 0;
    for (double s : H) { const double at = s / .125; const long k = (long)std::floor(at + .25); if (k % 2) { b += at - (double)k; ++nb; } else { a += at - (double)k; ++na; } }
    return na && nb ? (b / nb - a / na) * 125 : -999;
  };
  const double a0 = swing(played("t2", "the straight loop"));
  rest::putGroove(*R.app, {"loop"}, g);
  {  // the render of the warped clip that the app makes in the background
    std::string key;
    const std::string raw = R.dir + "/w.raw", wav = R.dir + "/w.wav", job = R.S->warpJob(*R.clip("loop"), R.S->audioDir(), raw, key);
    const double secs = std::strtod(key.c_str() + key.rfind(',') + 1, nullptr);
    check(!job.empty() && R.A->engine().runJob(job).find("\"ok\":true") != std::string::npos && Song::warpRawToWav(raw, wav, secs, 48000), "the grooved loop is rendered");
    R.S->warpWav["loop"] = wav;
  }
  const double a1 = swing(played("t2", "with the groove"));
  std::printf("     straight %.1f ms, with the groove %.1f ms\n", a0, a1);
  check(std::fabs(a0) < 4 && std::fabs(a1 - 30) < 6, "the loop's off-beats sound 30 ms later");
  const double m0 = swing(played("t4", "the straight bass"));
  rest::putGroove(*R.app, {"bass", "bass2"}, g);
  const double m1 = swing(played("t4", "the bass with the groove"));
  std::printf("     straight %.1f ms, with the groove %.1f ms\n", m0, m1);
  check(std::fabs(m0) < 4 && std::fabs(m1 - 30) < 6, "the bass notes too");
  rest::takeGrooveOff(*R.app, {"bass", "bass2"});
  const double m2 = swing(played("t4", "the bass without it again"));
  check(std::fabs(m2 - m0) < 1, "and are straight again without it");
}
}  // namespace

int main(int argc, char** argv) {
  gOut = "groove-out";
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) gOut = argv[++i];
    else if (std::string(argv[i]) == "--engine") gEngine = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(gOut);
  gOut = fs::absolute(gOut).string();
  const std::string dir = gOut + "/work";
#ifdef FN_ENGINE
  if (gEngine) song::useThalamus(argv[0]);
#else
  if (gEngine) check(false, "--engine needs a build with FN_ENGINE");
#endif
  {
    Rig R(dir);
    reading(R);
    onNotes(R);
    onAudio(R);
    windowAndMenu(R);
    inTheEditor(R);
    if (gEngine) sound(R);
  }
  std::error_code ec;
  fs::remove_all(dir, ec);
  std::printf("\n%d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
