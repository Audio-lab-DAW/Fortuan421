// Fortuan Native: the clip's right-click menu, headless: every entry of the old web app is there in the old order, and
// every one does its work, by real pointer events on the open menu.
//   fortuan_native_clip_menu_test --out DIR [--engine]   (exit 0 = every check passed; PNGs of the menus and windows go to
// DIR; --engine, FN_ENGINE builds: the bounces and the played notes come from 421Thalamus)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <functional>
#include <string>
#include <thread>

#include "arrange/auto_editor.h"
#include "arrange/arrange.h"
#include "arrange/clip_info.h"
#include "arrange/range_box.h"
#include "arrange/warp_bar.h"
#include "arrange/audio_bar.h"
#include "spectral/view.h"
#include "ai/ai.h"
#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "core/live_parts.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "rest/audio_notes.h"
#include "arrange/takes.h"
#include "clipfx/dock.h"
#include "clipfx/pipeline.h"
#include "clipfx/tools.h"
#include "rest/clip_menu.h"
#include "rest/clip_modes.h"
#include "rest/pitch_bar.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "spectral/view.h"
#include "song/engine.h"
#include "keyboard/key_piano.h"
#include "midiwin/midiwin.h"
#include "pianoroll/extras.h"
#include "song/song_key.h"
#include "song/voice_split.h"
#include "song/arrange_time.h"
#include "song/knobs.h"
#include "song/shape.h"
#include "ai/ai.h"
#include "pianoroll/piano_roll.h"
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
std::string gOut;
bool gEngine = false;
constexpr double kTau = 6.283185307179586;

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

// one decaying hit every `every` seconds
std::vector<float> hits(double secs, double every) {
  std::vector<float> o((size_t)(secs * 48000));
  uint32_t r = 1;
  for (double t = 0; t < secs - .05; t += every)
    for (int i = 0; i < 1900; ++i) { r = r * 1664525u + 1013904223u; o[(size_t)(t * 48000) + i] = ((r >> 8) / 16777216.f - .5f) * 1.6f * std::exp(-i / 380.f); }
  return o;
}
// notes with overtones, `each` seconds long; every entry is a chord
std::vector<float> tones(const std::vector<std::vector<int>>& ns, double each) {
  std::vector<float> o;
  for (auto& n : ns)
    for (int i = 0; i < (int)(each * 48000); ++i) {
      double v = 0;
      const double t = i / 48000.0;
      for (int p : n) { const double f = 440 * std::pow(2, (p - 69) / 12.0); v += std::sin(kTau * f * t) + .4 * std::sin(2 * kTau * f * t) + .2 * std::sin(3 * kTau * f * t); }
      o.push_back((float)(v * .22 / std::sqrt((double)n.size()) * std::min(1.0, t * 100) * std::min(1.0, (each - t) * 50)));
    }
  return o;
}

// a row of small choices or icons is called "one | two | three"
std::vector<std::string> split(const std::string& d) {
  std::vector<std::string> o;
  size_t a = 0;
  for (size_t b; (b = d.find(" | ", a)) != std::string::npos; a = b + 3) o.push_back(d.substr(a, b - a));
  o.push_back(d.substr(a));
  return o;
}

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  ui::ArrangeScreen* A;
  song::Song* S = nullptr;
  std::string dir;
  double now = 0;
  int W = 1440, H = 1000, songs = 0;
  explicit Rig(const std::string& d) : dir(d) {
    fs::create_directories(d + "/settings");
    host.dir = d + "/settings";
    app = std::make_unique<AppCore>(host, 50, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    app->showArrangement(true);
    A = app->arrangement();
  }
  // a fresh song for every group of checks: a beat (c1, c3), a tune (c2) with chords behind it (c4), notes (m1, m2)
  void fresh() {
    const std::string pluck = fm::json::toText(dev::newInst(*dev::Catalog::get().inst("pluck")));
    const std::string text = R"({"bpm":120,"tracks":[
      {"id":"t1","kind":"audio","name":"Beat","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[
        {"id":"c1","name":"Loop","buf":"b1","start":0,"len":8,"off":0,"dur":4},{"id":"c3","name":"Loop","buf":"b1","start":8,"len":4,"off":2,"dur":4}]},
      {"id":"t2","kind":"audio","name":"Tune","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"clips":[
        {"id":"c2","name":"Tune","buf":"b2","start":0,"len":8,"off":0,"dur":4},{"id":"c4","name":"Pads","buf":"b3","start":12,"len":8,"off":0,"dur":4}]},
      {"id":"t3","kind":"inst","name":"Pluck","color":"#80ed99","vol":0.8,"pan":0,"fx":[],"inst":)" + pluck + R"(,"clips":[
        {"id":"m1","name":"Notes","start":0,"len":4,"off":0,"notes":[{"s":0,"l":1.9,"p":57,"v":0.8},{"s":0,"l":1.9,"p":60,"v":0.8},{"s":0,"l":1.9,"p":64,"v":0.8},{"s":2.05,"l":1.5,"p":53,"v":0.8},{"s":2.05,"l":1.5,"p":57,"v":0.8},{"s":2.05,"l":1.5,"p":60,"v":0.8}]},
        {"id":"m2","name":"Notes","start":8,"len":4,"off":0,"notes":[{"s":0,"l":1.9,"p":57,"v":0.8},{"s":0,"l":1.9,"p":60,"v":0.8},{"s":0,"l":1.9,"p":64,"v":0.8},{"s":2.05,"l":1.5,"p":53,"v":0.8},{"s":2.05,"l":1.5,"p":57,"v":0.8},{"s":2.05,"l":1.5,"p":60,"v":0.8}]}]}]})";
    Value v;
    std::string err;
    if (!fm::json::read(text, v, err)) { check(false, "the test song reads: " + err); return; }
    closeAll();
    auto s = std::make_unique<song::Song>();
    s->openValue(v, "clip menu test " + std::to_string(++songs));
    s->writeAudio(dir + "/audio" + std::to_string(songs), err);  // the song's audio folder
    for (auto& [id, x] : std::vector<std::pair<std::string, std::vector<float>>>{{"b1", hits(4, .5)}, {"b2", tones({{60}, {64}, {67}, {72}}, 1)}, {"b3", tones({{57, 60, 64}, {53, 57, 60}}, 2)}})
      if (s->addAudioAs(id, x, x, 48000, err).empty()) check(false, "the test audio: " + err);
    A->openSong(std::move(s));
    S = A->song();
    settle();
  }
  void closeAll() { while (!app->ui().layers().empty()) { app->ui().closeLayer(app->ui().layers().back()); frame(); } }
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
    settle(.2);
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
  void at(PointerEvent::Kind k, float x, float y, int button = 0, int clicks = 1, uint32_t mods = 0) { app->pointer({k, x, y, button, clicks, mods}); }
  void clickAt(float x, float y, int button = 0, int clicks = 1) {
    at(PointerEvent::Move, x, y);
    at(PointerEvent::Down, x, y, button, clicks);
    at(PointerEvent::Up, x, y, button, clicks);
    frame();
  }
  bool click(const std::string& t) {
    ui::View* v = findTop(t);
    if (!v && !app->ui().layers().empty())  // a chip: drawn in its row, which knows its place by the letters of the labels
      for (auto& row : app->ui().layers().back()->children()) {
        const auto ks = split(row->describe());
        float x = 12;
        for (size_t i = 0; ks.size() > 1 && i < ks.size(); ++i) {
          size_t n = 0;
          for (unsigned char ch : ks[i]) n += (ch & 0xC0) != 0x80;
          if (ks[i] == t) { clickAt(row->winRect().left() + x + 8, row->winRect().centerY()); return true; }
          x += 16 + n * 6.6f + 4;
        }
      }
    if (!v) { check(false, "no \"" + t + "\" to click"); return false; }
    const SkRect r = v->winRect();
    clickAt(r.centerX(), r.centerY());
    return true;
  }
  const song::Clip* clip(const std::string& id, int* track = nullptr) {
    int t, c;
    if (!S->findClip(id, t, c)) return nullptr;
    if (track) *track = t;
    return &S->tracks[t].clips[c];
  }
  void menu(const std::string& id) {
    int t = 0;
    const song::Clip* c = clip(id, &t);
    app->ui().closeLayersAbove(nullptr);
    settle(.1);
    const SkRect r = A->timeline()->winRect();
    clickAt(r.left() + (float)((c->start + c->len * .4 - A->view().x0) * A->view().ppb), r.top() + A->rowTop(t) - A->view().y0 + 8, 1);
    settle(.1);
  }
  // "Entry" or "List > Entry", on clip `id`
  bool run(const std::string& id, const std::string& path, bool keepSelection = false) {
    if (!keepSelection) A->select({id}, false);
    menu(id);
    const size_t gt = path.find(" > ");
    if (gt != std::string::npos) {
      ui::View* v = findTop(path.substr(0, gt));
      if (!v) { check(false, "no list \"" + path.substr(0, gt) + "\""); return false; }
      const SkRect r = v->winRect();
      at(PointerEvent::Move, r.centerX(), r.centerY());
      settle(.1);
      return click(path.substr(gt + 3));
    }
    return click(path);
  }
  Value val(const std::string& id) { return S->clipValue(id); }
  bool wait() { return until([&] { return rest::pendingBounces() == 0; }); }
};

std::vector<std::string> labels(ui::View* menu) {
  std::vector<std::string> o;
  for (auto& r : menu->children()) {
    const std::string d = r->describe();
    if (d == "-") continue;
    if (d.find(" | ") == std::string::npos) { o.push_back(d); continue; }
    for (auto& k : split(d)) o.push_back("[" + k + "]");
  }
  return o;
}
void sameList(const std::vector<std::string>& got, const std::vector<std::string>& want, const std::string& what) {
  size_t i = 0;
  while (i < want.size() && i < got.size() && got[i] == want[i]) ++i;
  check(i == want.size(), what + (i == want.size() ? "" : ": entry " + std::to_string(i + 1) + " is \"" + (i < got.size() ? got[i] : "nothing") + "\", the old app had \"" + want[i] + "\""));
  for (size_t k = want.size(); k < got.size(); ++k) std::printf("     after the old entries: %s\n", got[k].c_str());
}

void testNotes() {
  auto H = [](const std::vector<float>& x, double len) { return rest::hear({x}, 48000, .5, len); };
  rest::A2mSettings p;
  auto n = rest::audioNotes(H(tones({{60}, {64}, {67}, {72}}, 1), 8), p);
  bool ok = n.size() == 4;
  const int want[] = {60, 64, 67, 72};
  for (size_t i = 0; ok && i < 4; ++i) ok = n[i].p == want[i] && std::fabs(n[i].s - 2.0 * i) < .26;
  std::string got;
  for (auto& x : n) got += std::to_string(x.p) + "@" + std::to_string(x.s).substr(0, 4) + " ";
  check(ok, "Convert to MIDI, melody: C E G C, one every two beats (" + got + ")");
  p.mode = "chords";
  n = rest::audioNotes(H(tones({{57, 60, 64}, {53, 57, 60}}, 2), 8), p);
  int a = 0, f = 0;
  for (auto& x : n) { if (x.s < 3 && (x.p == 57 || x.p == 60 || x.p == 64)) ++a; if (x.s >= 3 && (x.p == 53 || x.p == 57 || x.p == 60)) ++f; }
  check(a >= 3 && f >= 2, "chords: A minor, then F (" + std::to_string(n.size()) + " notes)");
  p.mode = "drums";
  n = rest::audioNotes(H(hits(4, .5), 8), p);
  check(n.size() == 8, "drums: 8 hits (" + std::to_string(n.size()) + ")");
  const double bpm = rest::guessBpm(hits(8, .5), 48000);
  check(std::fabs(bpm - 120) < 1.5, "the tempo of a beat with a hit every half second is 120 (" + std::to_string(bpm) + ")");
}

void testMenus(Rig& R) {
  R.fresh();
  R.A->select({"m1"}, false);
  R.menu("m1");
  if (R.app->ui().layers().empty()) { check(false, "a right-click on the clip opens its menu"); return; }
  sameList(labels(R.app->ui().layers().back()), {"Notes · MIDI clip", "[Rename]", "[Duplicate]", "[Split]", "[Mute]", "[Delete]", "Lock", "Rotate what is in it", "Open in piano roll", "Make step sequencer clip",
    "Chords from this clip → chord lane", "Make the tempo follow this clip…", "Duplicate as linked copy", "Link with its 1 copy", "Quantize notes (1/16)", "Groove", "Transpose +1 octave", "Transpose −1 octave", "Join with the next clip", "Bounce to audio",
    "Export as MIDI file…", "Pitch bend range: 2 semitones", "Copy", "Cut", "Paste at playhead", "Stash", "Automation editor…", "Lock automation to the song", "Show envelope"}, "the MIDI clip's menu has every old entry in the old order");
  R.shot("menu_midi");
  R.A->select({"c1"}, false);
  R.menu("c1");
  sameList(labels(R.app->ui().layers().back()), {"Loop · audio clip", "[Rename]", "[Duplicate]", "[Split]", "[Mute]", "[Delete]", "Lock", "Rotate what is in it", "Chords from this clip → chord lane", "Duplicate as linked copy",
    "Warp", "Warp markers and quantize", "Groove", "Make the tempo follow this clip…", "Line up with the lead…", "Split into stems…", "Convert to MIDI…", "Slice…", "Find similar samples", "Edit audio", "Consolidate", "Bounce in place", "Pitch on the clip", "Normalize", "Reverse",
    "Remove fades", "Short fades at the edges", "Crossfade with next clip", "Crossfade (linear)", "Join with the next clip", "Reset clip gain", "Copy", "Cut", "Paste at playhead", "Stash", "Automation editor…", "Lock automation to the song", "Show envelope"},
    "the audio clip's menu has every old entry in the old order");
  R.shot("menu_audio");
  auto open = [&](const char* list, const char* pic) {
    const SkRect r = R.findTop(list)->winRect();
    R.at(PointerEvent::Move, r.centerX(), r.centerY());
    R.settle(.1);
    if (pic) R.shot(pic);
    return labels(R.app->ui().layers().back());
  };
  sameList(open("Warp markers and quantize", "menu_warp"), {"Warp in the arrangement", "Reset warp markers", "Warp mode", "[Auto]", "[Beats]", "[Complex]", "[Re-Pitch]", "[Tones]", "[Texture]", "[Smooth]",
    "Find the hits (warp markers on transients)", "Quantize audio: pull the hits onto the grid", "[1/4]", "[1/8]", "[1/16]", "[1/32]", "[1/4 · 50%]", "[1/8 · 50%]", "[1/16 · 50%]"}, "the Warp list");
  sameList(open("Edit audio", "menu_edit"), {"Remove silence…", "Split at hits", "Crop", "Crop to clip", "Crop to selection"}, "the Edit audio list");
  sameList(open("Normalize", nullptr), {"Peak to −1 dBFS", "Peak to 0 dBFS", "Peak to −3 dBFS", "Peak to −6 dBFS"}, "the Normalize list");
  // no label wraps onto a second line: every row is one line high
  R.menu("m1");
  bool one = true;
  for (auto& r : R.app->ui().layers().back()->children()) if (r->describe() == "Make step sequencer clip") for (auto& k : r->children()) one &= k->bounds().height() < 22 && k->bounds().width() > 100;
  check(one, "\"Make step sequencer clip\" is on one line");
}

double peak(song::Song* S, const std::string& buf) {
  files::Pcm a;
  std::string err;
  if (!files::readAudio(S->wavPath(buf), a, err)) return -1;
  float m = 0;
  for (float v : a.L) m = std::max(m, std::fabs(v));
  return m;
}
// loudest sample of a clip's own audio between two of its beats (120 BPM)
double loudIn(song::Song* S, const song::Clip& c, double a, double b) {
  files::Pcm p;
  std::string err;
  if (!files::readAudio(S->wavPath(c.buf), p, err)) return -1;
  double top = 0;
  for (size_t i = (size_t)(a * p.sr / 2); i < std::min(p.L.size(), (size_t)(b * p.sr / 2)); ++i) top = std::max(top, (double)std::fabs(p.L[i]));
  return top;
}

// Join clips: spaced out clips become one, the empty space between them part of it
void testJoin(Rig& R) {
  song::Song*& S = R.S;
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto done = [&] { R.wait(); R.settle(); R.wait(); R.settle(); };
  auto edit = [&](const char* id, const std::function<void(Value&)>& f) { S->editClip(id, "test", [&](Value& v) { f(v); return true; }); };
  auto set = [](Value& v, const char* k, Value x) { v = fm::objWith(v, fm::key(k), std::move(x)); };
  auto json = [](const char* t) { Value v; std::string e; fm::json::read(t, v, e); return v; };
  auto hears = [&](const std::string& id) {  // beat and pitch of every note that sounds, in song beats
    std::set<std::pair<int, int>> o;
    const song::Clip* c = R.clip(id);
    for (auto& n : S->clipNotes(id)) if (!n.m && n.s >= c->off && n.s < c->off + c->len) o.insert({(int)std::lround((c->start + n.s - c->off) * 1000), n.p});
    return o;
  };

  // ---- notes: m1 (0 to 4) and m2 (8 to 12)
  R.fresh();
  R.A->select({"m1", "m2"}, false);
  R.menu("m1");
  check(R.findTop("Join 2 clips and fill the gaps"), "two spaced out MIDI clips: the menu offers to join them and fill the gaps");
  R.shot("menu_join_midi");
  auto want = hears("m1");
  for (auto& x : hears("m2")) want.insert(x);
  { const size_t n = steps();
    R.run("m1", "Join 2 clips and fill the gaps", true);
    R.settle();
    const song::Clip* c = R.clip("m1");
    check(S->tracks[2].clips.size() == 1 && c && c->start == 0 && std::fabs(c->len - 12) < 1e-6 && hears("m1") == want, "one clip of 12 beats, every note where it was");
    check(steps() == n + 1 && R.A->selected() == std::vector<std::string>{"m1"}, "one undo step, and the clip is selected");
    R.shot("joined_midi");
    S->undo(); R.A->edited(true); R.settle();
    check(S->tracks[2].clips.size() == 2, "undo brings both back"); }
  // a note longer than its clip stops where it stopped; hidden notes stay away; muted clips stay silent
  edit("m1", [&](Value& v) { set(v, "notes", json(R"([{"s":0,"l":9,"p":50,"v":0.8},{"s":6,"l":1,"p":51,"v":0.8}])")); });
  edit("m2", [&](Value& v) { set(v, "mute", Value::boolean(true)); });
  check(S->glueClips({"m1", "m2"}), "join");
  { auto ns = S->clipNotes("m1");
    check(ns.size() == 7 && ns[0].p == 50 && std::fabs(ns[0].l - 4) < 1e-6, "a note that ran past its clip's end does not ring into the gap, one behind the end stays away");
    check(hears("m1").size() == 1 && !R.clip("m1")->mute, "the notes of a muted clip are there, muted"); }
  // cut and joined again: the note over the cut is whole again
  R.fresh();
  edit("m1", [&](Value& v) { set(v, "notes", json(R"([{"s":0,"l":4,"p":50,"v":0.8}])")); });
  S->setPoints(2, "vol", "m1", {{0, .2}, {4, .9}}, false, "test");
  S->splitClips({"m1"}, 2);
  { std::vector<std::string> two;
    for (auto& c : S->tracks[2].clips) if (c.start < 4) two.push_back(c.id);
    S->glueClips(two);
    const song::Clip* c = R.clip("m1");
    check(two.size() == 2 && c && S->clipNotes("m1").size() == 1 && std::fabs(S->clipNotes("m1")[0].l - 4) < 1e-6, "cut and joined again: the note over the cut is whole");
    check(c && c->envL.count("vol") && c->envL.at("vol").size() == 1 && !c->envL.at("vol")[0].win && c->env.at("vol").size() == 2, "and so is its volume envelope"); }
  // envelopes and controllers of spaced clips stay where they play
  R.fresh();
  S->setPoints(2, "vol", "m2", {{0, .2}, {4, .9}}, false, "test");
  edit("m1", [&](Value& v) { set(v, "cc", json(R"({"pb":[{"b":1,"v":1}]})")); });
  edit("m2", [&](Value& v) { set(v, "cc", json(R"({"pb":[{"b":1,"v":1}]})")); set(v, "pbr", Value::num(12)); });
  { auto play = [&](double beat) {  // what the track plays of the envelope: the resting 0.75 where no envelope lies
      for (auto& p : S->tracks[2].envP["vol"]) if (beat >= p.as && beat <= p.ae) return song::ptsAt(p.pts, beat - S->tracks[2].clips[p.clip].start, .75);
      return .75; };
    const double a = play(2), b = play(6), c = play(10);
    S->glueClips({"m1", "m2"});
    check(std::fabs(play(2) - a) < 1e-6 && std::fabs(play(6) - b) < 1e-6 && std::fabs(play(10) - c) < 1e-6 && std::fabs(c - .55) < 1e-3, "the second clip's volume envelope plays over its part only");
    const Value pb = R.val("m1").get("cc").get("pb");
    check(R.val("m1").get("pbr").num() == 12 && pb.size() == 3 && std::fabs(pb.at(0).get("v").num() - (.5 + .5 / 6)) < 1e-5 && pb.at(1).get("b").num() == 4 && pb.at(1).get("v").num() == .5 && pb.at(2).get("b").num() == 9 && pb.at(2).get("v").num() == 1,
          "pitch bends reach the same pitch, and end where their clip ended: " + fm::json::toText(pb)); }

  // ---- audio: c2 (0 to 8) and c4 (12 to 20), two recordings
  R.fresh();
  R.A->select({"c2", "c4"}, false);
  R.menu("c2");
  check(R.findTop("Join 2 clips and fill the gaps"), "two spaced out audio clips: the same entry");
  R.shot("menu_join_audio");
  { const size_t n = steps();
    R.run("c2", "Join 2 clips and fill the gaps", true);
    done();
    check(S->tracks[1].clips.size() == 1 && std::fabs(S->tracks[1].clips[0].start) < 1e-6 && std::fabs(S->tracks[1].clips[0].len - 20) < 1e-6 && S->tracks[1].clips[0].name == "Tune", "one clip of 20 beats with the first one's name");
    check(steps() == n + 1, "one undo step");
    R.shot("joined_audio");
    if (gEngine) {
      const song::Clip& c = S->tracks[1].clips[0];
      const double a = loudIn(S, c, 0, 7.9), g = loudIn(S, c, 8.2, 11.9), b = loudIn(S, c, 12, 19.9), p = peak(S, "b2");
      check(a > .05 && b > .05 && g >= 0 && g < 1e-4, "sound, silence in the gap, sound (" + std::to_string(a) + ", " + std::to_string(g) + ", " + std::to_string(b) + ")");
      check(std::fabs(a / p - 1) < .05, "as loud as before");
    }
    S->undo(); R.A->edited(true); R.settle();
    check(S->tracks[1].clips.size() == 2 && R.clip("c2") && R.clip("c4"), "undo brings both recordings back"); }
  // cut and joined again: still the recording, nothing rendered
  R.fresh();
  S->splitClips({"c2"}, 3);
  { std::vector<std::string> two;
    for (auto& c : S->tracks[1].clips) if (c.start < 8) two.push_back(c.id);
    R.A->select(two, false);
    R.app->key({true, false, Key::J, kPrimary});
    check(two.size() == 2 && rest::pendingBounces() == 0 && R.clip("c2") && std::fabs(R.clip("c2")->len - 8) < 1e-6 && R.clip("c2")->buf == "b2", "a cut recording joined again stays that recording"); }
  // the middle piece deleted: the hole stays silent. On two kinds of tracks at once, in one undo step
  R.fresh();
  S->splitClips({"c2"}, 2);
  { std::string mid;
    for (auto& c : S->tracks[1].clips) if (std::fabs(c.start - 2) < 1e-6) mid = c.id;
    S->splitClips({mid}, 4);
    S->deleteClips({mid});
    std::vector<std::string> pick{"m1", "m2"};
    for (auto& c : S->tracks[1].clips) if (c.start < 8) pick.push_back(c.id);
    R.A->select(pick, false);
    R.menu("m1");
    const size_t n = steps();
    check(pick.size() == 4 && R.findTop("Join 4 clips and fill the gaps"), "clips on two tracks");
    R.run("m1", "Join 4 clips and fill the gaps", true);
    done();
    check(S->tracks[1].clips.size() == 2 && S->tracks[2].clips.size() == 1 && steps() == n + 1 && R.A->selected().size() == 2, "one clip on each track, in one undo step");
    if (gEngine)
      for (auto& c : S->tracks[1].clips)
        if (c.start < 1) check(std::fabs(c.len - 8) < 1e-6 && loudIn(S, c, 0, 1.9) > .05 && loudIn(S, c, 2.1, 3.9) < 1e-4 && loudIn(S, c, 4.1, 7.9) > .05, "the piece that was cut out is silence"); }
  // a clip that lies between the picked ones comes along; a muted one is silent
  R.fresh();
  S->splitClips({"c2"}, 4);
  { std::string mid;
    for (auto& c : S->tracks[1].clips) if (std::fabs(c.start - 4) < 1e-6) mid = c.id;
    S->muteClips({mid});
    R.A->edited();
    R.A->select({"c2", "c4"}, false);
    R.run("c2", "Join 3 clips and fill the gaps", true);
    done();
    check(S->tracks[1].clips.size() == 1 && !S->tracks[1].clips[0].mute, "a clip between the picked ones comes along");
    if (gEngine) check(loudIn(S, S->tracks[1].clips[0], 0, 3.9) > .05 && loudIn(S, S->tracks[1].clips[0], 4.1, 11.9) < 1e-4, "a muted one stays silent"); }
  // nothing to join
  R.fresh();
  R.A->select({"c1", "m1"}, false);
  R.menu("m1");
  check(!R.findTop("Join 2 clips into one") && !R.findTop("Join 2 clips and fill the gaps"), "one clip on each of two tracks: nothing to join");
}

void testMidi(Rig& R) {
  song::Song*& S = R.S;
  R.fresh();
  R.run("m1", "Link with its 1 copy");
  check(R.val("m1").get("link").isStr() && R.val("m1").get("link").str() == R.val("m2").get("link").str(), "Link with its copy");
  R.run("m1", "Select linked copies");
  check(R.A->selected().size() == 2, "Select linked copies");
  R.run("m1", "Make unique");
  check(!R.val("m1").get("link").isStr(), "Make unique");
  R.run("m1", "Transpose +1 octave");
  check(S->clipNotes("m1")[0].p == 69, "Transpose +1 octave");
  R.run("m1", "Transpose −1 octave");
  check(S->clipNotes("m1")[0].p == 57, "Transpose -1 octave");
  R.run("m1", "Quantize notes (1/16)");
  check(std::fabs(S->clipNotes("m1").back().s - 2) < 1e-6, "Quantize notes: 2.05 goes to 2");
  R.run("m1", "Pitch bend range: 2 semitones");
  check(R.val("m1").get("pbr").num() == 7, "Pitch bend range: 2 becomes 7");
  R.menu("m1");
  check(R.findTop("Pitch bend range: 7 semitones"), "and the menu says so");
  R.run("m1", "Chords from this clip → chord lane");
  R.until([&] { return S->value().get("chords").size() > 0; }, 5);
  check(S->value().get("chords").size() == 1, "Chords from this clip: one chord for its bar, on the chord lane (" + std::to_string(S->value().get("chords").size()) + ")");
  R.run("m1", "Make step sequencer clip");
  check(R.val("m1").get("steps").isObj() || R.val("m1").get("seq").isObj() || R.val("m1").get("step").isObj(), "Make step sequencer clip: " + fm::json::toText(R.val("m1")).substr(0, 200));
  R.fresh();
  R.run("m1", "Export as MIDI file…");
  bool mid = false;
  for (auto& f : fs::directory_iterator(R.host.dir)) mid |= f.path().extension() == ".mid";
  check(mid, "Export as MIDI file");
  R.run("m1", "Automation editor…");
  R.settle();
  check(R.A->autoEd != nullptr, "Automation editor opens");
  if (R.A->autoEd) R.A->autoEd->finish(true);
  R.settle();
  R.closeAll();
  R.fresh();
  R.run("m1", "Show envelope > Envelope: Volume");
  check(!S->tracks[2].lanes.empty(), "Show envelope: Volume");
  R.run("m1", "Open in piano roll");
  R.settle(.6);
  R.shot("open_piano_roll");
  R.fresh();
  R.run("m1", "Bounce to audio");
  R.settle();
  check(R.findTop("Bounce to audio"), "Bounce to audio opens its window");
  {
    auto sign = [&] { return R.A && R.findTop("moving sign") ? static_cast<ui::SignView*>(R.findTop("moving sign")) : nullptr; };
    if (sign() && sign()->running()) { check(sign()->sign() == ui::Sign::Press, "a record press works while it renders"); R.shot("window_bounce_renders"); }
    R.wait();
    check(!sign() || !sign()->running(), "the press is gone when the bounce is there");
  }
  R.shot("window_bounce");
  const size_t tr = S->tracks.size();
  R.click("New track below");
  R.settle();
  check(S->tracks.size() == tr + 1 && S->tracks[3].kind == "audio" && S->tracks[3].name == "Pluck bounce" && S->tracks[3].clips.size() == 1 && S->tracks[3].clips[0].name == "Notes bounce", "Bounce to audio: a new audio track right below with the clip");
  check(R.clip("m1")->mute, "and the MIDI clip is muted");
  if (S->tracks.size() == tr + 1) check(S->tracks[3].clips[0].len > 3.9, "the bounce is as long as the clip (" + std::to_string(S->tracks[3].clips[0].len) + " beats)");
  S->undo();
  check(S->tracks.size() == tr && !R.clip("m1")->mute, "one undo takes it all back");
  R.fresh();
  R.run("m1", "Bounce to audio");
  R.wait();
  R.settle();
  if (ui::View* w = R.findTop("Bounce to audio")) {  // drag the clip picture onto the Tune track, beat 30
    ui::View* pic = nullptr;
    std::function<void(ui::View*)> walk = [&](ui::View* v) { for (auto& k : v->children()) { if (!pic && std::fabs(k->bounds().height() - 110) < 1) pic = k.get(); walk(k.get()); } };
    walk(w);
    const SkRect t = R.A->timeline()->winRect(), p = pic->winRect();
    const float x = t.left() + (float)((9.5 - R.A->view().x0) * R.A->view().ppb), y = t.top() + R.A->rowTop(1) - R.A->view().y0 + 20;
    R.at(PointerEvent::Move, p.centerX(), p.centerY());
    R.at(PointerEvent::Down, p.centerX(), p.centerY());
    R.at(PointerEvent::Move, x, y);
    R.at(PointerEvent::Up, x, y);
    R.settle();
    check(S->tracks[1].clips.size() == 3, "Bounce to audio: the clip dragged onto another audio track lands there");
  }
}


void testAudio(Rig& R) {
  song::Song*& S = R.S;
  R.fresh();
  R.run("c1", "Warp");
  R.settle();
  check(R.clip("c1")->warpOn && R.A->tool == ui::ArrangeScreen::Tool::Warp && R.A->warpClip == "c1", "Warp: on, and the warp view is open in the clip");
  R.shot("warp_on");
  R.run("c1", "Warp");
  check(!R.clip("c1")->warpOn && R.A->tool != ui::ArrangeScreen::Tool::Warp, "Warp again: off");
  R.run("c1", "Warp markers and quantize > Warp in the arrangement");
  check(R.clip("c1")->warpOn && R.A->tool == ui::ArrangeScreen::Tool::Warp, "Warp in the arrangement");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  for (auto [l, k] : {std::pair{"Complex", "cx"}, {"Tones", "ton"}, {"Texture", "tex"}, {"Re-Pitch", "pitch"}, {"Beats", "beats"}}) {
    R.run("c1", std::string("Warp markers and quantize > ") + l);
    check(R.clip("c1")->warpMode == k, std::string("Warp mode ") + l);
    if (std::string(k) == "cx") {
      R.run("c1", "Warp markers and quantize > High");
      check(R.val("c1").get("warp").get("q").isStr() && R.clip("c1")->warpQ == "h", "Complex quality High");
    }
  }
  R.run("c1", "Warp markers and quantize > Auto");
  check(R.val("c1").get("warp").get("au").isNum(), "Warp mode Auto");
  R.run("c1", "Warp markers and quantize > Find the hits (warp markers on transients)");
  check(R.clip("c1")->warp.size() >= 8, "Find the hits: " + std::to_string(R.clip("c1")->warp.size()) + " markers");
  R.run("c1", "Warp markers and quantize > Reset warp markers");
  check(R.clip("c1")->warp.size() == 2, "Reset warp markers");
  // the hits lie on whole beats; moved 0.1 beat late by the clip's own start, then pulled onto the grid
  S->editClip("c1", "x", [](Value& v) { v = fm::objWith(v, fm::key("start"), Value::num(.1)); return true; });
  R.run("c1", "Warp markers and quantize > 1/4");
  {
    const song::Clip* c = R.clip("c1");
    double worst = 0;
    int n = 0;
    for (size_t i = 1; i + 1 < c->warp.size(); ++i) { const double b = c->start + c->warp[i].b - c->off; worst = std::max(worst, std::fabs(b - std::round(b))); ++n; }
    check(n >= 6 && worst < .02, "Quantize audio 1/4: the hits sit on the beats (" + std::to_string(n) + " hits, worst " + std::to_string(worst) + ")");
  }
  R.fresh();
  S->setBpm(100);
  R.A->edited();
  R.menu("c1");
  {
    const SkRect r = R.findTop("Warp markers and quantize")->winRect();
    R.at(PointerEvent::Move, r.centerX(), r.centerY());
    R.settle(.1);
    std::string beats, tempo;
    for (auto& l : labels(R.app->ui().layers().back())) { if (l.rfind("Warp to beats", 0) == 0) beats = l; if (l.rfind("Warp to tempo", 0) == 0) tempo = l; }
    check(beats == "Warp to beats (120 BPM)" && !tempo.empty(), "the recording's own tempo is in the menu: " + beats);
    if (!tempo.empty()) R.click(tempo);
    const song::Clip* c = R.clip("c1");
    check(c->warpOn && c->warp.size() == 2 && std::fabs((c->warp[1].b - c->warp[0].b) / (c->warp[1].s - c->warp[0].s) - 2) < .03, "Warp to tempo only: 2 beats a second of the recording");
  }
  R.fresh();
  R.run("c1", "Reverse");
  R.settle();
  check(R.val("c1").get("buf").str() != "b1" || R.val("c1").get("cd").get("rev").isBool(), "Reverse");
  R.fresh();
  R.run("c2", "Normalize > Peak to −6 dBFS");
  R.settle();
  {
    const song::Clip* c = R.clip("c2");
    const double p = 20 * std::log10(peak(S, c->buf)) + c->gain;
    check(std::fabs(p + 6) < .2, "Normalize to -6 dBFS: peak " + std::to_string(p) + " dB");
  }
  S->setClipGain("c2", -5);
  R.run("c2", "Reset clip gain");
  check(R.clip("c2")->gain == 0, "Reset clip gain");
  R.fresh();
  R.run("c1", "Crossfade with next clip");
  {
    const song::Clip *a = R.clip("c1"), *b = R.clip("c3");
    check(a->start + a->len > b->start - 1e-6 && (a->fo > 0 || b->fi > 0), "Crossfade with the next clip: " + fm::json::toText(R.val("c1")).substr(0, 260));
  }
  R.run("c1", "Remove fades");
  check(R.clip("c1")->fo == 0, "Remove fades");
  R.fresh();
  R.run("c3", "Edit audio > Crop to clip");
  R.settle();
  check(R.clip("c3")->off == 0 && R.clip("c3")->dur < 2.1 && R.val("c3").get("buf").str() != "b1", "Crop to clip: new audio of 2 s");
  S->setLoop(true, 2, 4);
  R.run("c1", "Edit audio > Crop to selection");
  R.settle();
  check(std::fabs(R.clip("c1")->start - 2) < 1e-6 && std::fabs(R.clip("c1")->len - 2) < 1e-6, "Crop to selection: only the loop range is left");
  R.fresh();
  R.run("c1", "Edit audio > Split at hits");
  check(S->tracks[0].clips.size() >= 8, "Split at hits: " + std::to_string(S->tracks[0].clips.size()) + " clips");
  R.fresh();
  R.run("c1", "Edit audio > Remove silence…");
  check(R.findTop("Remove silence"), "Remove silence opens");
  R.fresh();
  R.A->select({"c1", "c3"}, false);
  R.run("c1", "Consolidate", true);
  R.wait();
  R.settle();
  check(S->tracks[0].clips.size() == 1 && std::fabs(S->tracks[0].clips[0].len - 12) < .01, "Consolidate: one clip of 12 beats");
  R.fresh();
  R.run("c1", "Bounce in place");
  R.wait();
  R.settle();
  check(S->tracks.size() == 4 && S->tracks[1].kind == "audio" && S->tracks[1].clips.size() == 1 && R.clip("c1")->mute, "Bounce in place: new audio on a track right below, the original muted");
  check(R.find(R.app->ui().root(), S->tracks[1].clips[0].name + " on " + S->tracks[1].name) != nullptr, "and the dock below shows the new clip");
  if (gEngine && S->tracks.size() == 4) {
    const double p = peak(S, S->tracks[1].clips[0].buf), q = peak(S, "b1");
    check(std::fabs(p / q - 1) < .05, "and it sounds as loud as the recording (" + std::to_string(p / q) + ")");
  }
  R.fresh();
  R.run("c1", "Join with the next clip");
  R.wait();
  R.settle();
  check(S->tracks[0].clips.size() == 1, "Join with the next clip");
  // the one Bounce command, Glue and Paste as audio by their keys
  auto wait = [&] { R.wait(); R.settle(); };
  auto steps = [&] { return S->history().undoSteps().size(); };
  R.fresh();
  R.A->select({"c1", "c3"}, false);
  R.app->key({true, false, Key::J, kPrimary});
  wait();
  check(S->tracks[0].clips.size() == 1 && std::fabs(S->tracks[0].clips[0].len - 12) < .01, "⌘J glues two recordings with whatever is between them");
  R.fresh();
  R.A->select({"c1", "c2", "m1"}, false);
  { const size_t n = steps();
    R.app->key({true, false, Key::B, kPrimary});
    wait(); wait(); wait();
    check(S->tracks.size() == 6 && S->tracks[1].name == "Beat (bounced)" && S->tracks[3].name == "Tune (bounced)" && S->tracks[5].name == "Pluck (bounced)", "⌘B bounces the picked clips of three tracks, each onto a new track below its own");
    check(R.clip("c1")->mute && R.clip("c2")->mute && R.clip("m1")->mute && !R.clip("c3")->mute, "the originals are muted, the others play on");
    check(R.A->selected().size() == 3 && steps() == n + 1, "the new clips are selected, one undo step");
    if (gEngine && S->tracks.size() == 6) check(peak(S, S->tracks[5].clips[0].buf) > .01, "the MIDI clip is heard in its bounce");
    S->undo(); R.A->edited(true); R.settle();
    check(S->tracks.size() == 3 && !R.clip("c1")->mute, "undo takes it all back"); }
  R.fresh();
  R.A->select({"m1"}, false);
  R.A->copySelection(false);
  R.A->selectTrack(1);
  R.A->locate(24);
  { const size_t n = S->tracks[1].clips.size();
    R.menu("c2");  // a clip of the track it goes on
    check(R.findTop("Paste as audio"), "the clip menu has Paste as audio at its end");
    R.shot("menu_paste_audio");
    R.click("Paste as audio");
    wait();
    check(S->tracks.size() == 3 && S->tracks[1].clips.size() == n + 1 && !R.clip("m1")->mute, "Paste as audio: the copied notes land as audio on the selected audio track");
    bool at = false;
    for (auto& c : S->tracks[1].clips) at = at || (std::fabs(c.start - 24) < 1e-6 && !c.midi && c.len > 3.9);
    check(at, "at the playhead, at least as long as the notes"); }
  R.fresh();
  R.A->select({}, false);
  R.A->selectTrack(0);
  R.app->key({true, false, Key::B, kPrimary});
  wait();
  R.until([&] { return S->tracks.size() == 4; }, 20);
  check(S->tracks.size() == 4 && S->tracks[1].name == "Beat (bounced)" && S->tracks[0].mute, "⌘B with no clip picked bounces the selected track");
  R.fresh();
  { std::string g;
    S->groupTracks({0, 1}, &g);
    R.A->edited(true); R.settle();
    R.A->select({}, false);
    R.A->selectTrack(S->trackIndex(g));
    const size_t n = S->tracks.size();
    R.app->key({true, false, Key::B, kPrimary});
    wait();
    R.until([&] { return S->tracks.size() == n + 1; }, 20);
    int made = -1;
    for (int t = 0; t < (int)S->tracks.size(); ++t) if (S->tracks[t].name.find("(bounced)") != std::string::npos) made = t;
    check(made > S->trackIndex(g) && S->tracks[S->trackIndex(g)].mute && S->tracks[made].clips.size() == 1, "a group is bounced to one clip on a track below it, and muted");
    if (gEngine && made >= 0) check(peak(S, S->tracks[made].clips[0].buf) > .05, "with its tracks' sound"); }
  R.fresh();
  R.run("c4", "Chords from this clip → chord lane");
  R.until([&] { return S->value().get("chords").size() > 0; }, 10);
  {
    const Value ch = S->value().get("chords");
    check(ch.size() >= 2 && ch.at(0).get("r").num() == 9 && ch.at(ch.size() - 1).get("r").num() == 5, "Chords from audio: " + fm::json::toText(ch).substr(0, 300));
  }
  R.run("c2", "Pitch on the clip");
  R.settle();
  check(R.A->editingIn("c2"), "Pitch on the clip");
  R.A->inClip->close();
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.run("c2", "Find similar samples");
  R.settle();
  check(!R.app->ui().layers().empty(), "Find similar samples opens the Sample browser");
  R.shot("similar");
  R.closeAll();
  R.run("c1", "Split into stems…");
  R.settle();
  check(!R.app->ui().layers().empty(), "Split into stems opens");
}

// the chosen stems of a clip take its place: its times, its track's level; one undo step
void testStems(Rig& R) {
  auto split = [&](const std::string& id) {
    R.run(id, "Split into stems…");
    R.settle();
    R.app->ai()->lastSplitInfo.clear();
    if (auto* b = static_cast<ui::Button*>(R.findTop("Quick (sketch)"))) b->onClick();
    if (auto* b = static_cast<ui::Button*>(R.findTop("Split"))) b->onClick();
    return R.until([&] { return R.findTop("lane Original") != nullptr; });
  };
  auto only = [&](std::set<std::string> want) {
    for (const char* n : {"Drums", "Bass", "Vocals", "Other"}) {
      auto* t = static_cast<ui::Toggle*>(R.findTop(std::string("lane ") + n)->parent()->children()[0].get());
      if (t->on() != (want.count(n) > 0)) { t->setOn(!t->on()); t->onChange(t->on()); }
    }
    auto* b = static_cast<ui::Button*>(R.findTop(want.size() == 1 ? "Add 1 track" : "Add " + std::to_string(want.size()) + " tracks"));
    check(b != nullptr, "the add button counts " + std::to_string(want.size()));
    if (b) b->onClick();
    R.settle();
  };
  // c3 of the beat: starts at 8, 4 long, from 2 beats into its audio; c1 stays, so the track stays
  R.fresh();
  R.S->setTrackValue(0, "vol", .5, false);
  R.A->edited();
  size_t n = R.S->tracks.size(), steps = R.S->history().undoSteps().size();
  check(split("c3") && R.S->tracks.size() == n, "splitting a clip adds nothing by itself");
  R.shot("stems-listen");
  only({"Drums", "Other"});
  R.shot("stems-added");
  bool ok = R.S->tracks.size() == n + 2 && R.S->tracks[0].id == "t1" && R.S->tracks[0].clips.size() == 1 && !R.clip("c3") && R.S->tracks[1].name == "Drums" && R.S->tracks[2].name == "Other";
  for (size_t i = 1; ok && i < 3; ++i) {
    const song::Track& t = R.S->tracks[i];
    const song::Clip& c = t.clips.at(0);
    ok = t.clips.size() == 1 && c.start == 8 && c.len == 4 && c.off == 2 && std::fabs(c.dur - 4) < 1e-6 && std::fabs(t.vol - .5) < 1e-6 && R.S->audio.at(c.buf).sr == 48000 &&
         R.S->audio.at(c.buf).len == 4 * 48000;
  }
  check(ok, "the two chosen stems lie under the track where the clip was, at its level, and the clip is gone");
  check(R.S->history().undoSteps().size() == steps + 1 && R.A->undo() && R.S->tracks.size() == n && R.clip("c3"), "one undo brings the clip back");
  // a clip alone on its track: the track goes too, in the same undo step
  R.fresh();
  R.S->deleteClips({"c4"});
  R.A->edited();
  steps = R.S->history().undoSteps().size();
  check(split("c2"), "the tune is split");
  only({"Other"});
  check(R.S->tracks.size() == n && R.S->trackIndex("t2") < 0 && R.S->tracks[1].name == "Other" && R.S->tracks[1].clips.size() == 1, "nothing else on the track: the stem takes its place");
  check(R.S->history().undoSteps().size() == steps + 1 && R.A->undo() && R.S->trackIndex("t2") == 1 && R.clip("c2"), "one undo brings the track back");
  // a repeated clip goes as one
  R.S->repeatClip("c2", 24, false);
  R.A->edited();
  const size_t reps = R.S->chainOf("c2").size();
  check(split("c2"), "the repeated tune is split");
  only({"Other"});
  check(reps > 1 && R.S->tracks[1].name == "Other" && R.S->tracks[1].clips.size() == reps && R.S->chainOf(R.S->tracks[1].clips[0].id).size() == reps, "a repeated clip goes with all its repeats");
  // the clip is deleted while the window is open: the stems are not lost
  R.fresh();
  check(split("c3"), "split again");
  R.S->deleteClips({"c3"});
  R.A->edited();
  only({"Drums"});
  check(R.S->tracks.size() == n + 1 && R.S->tracks.back().name == "Drums" && R.S->tracks.back().clips[0].start == 0, "the clip is gone meanwhile: the stem is a new track from the start");
  // Escape closes: nothing is added
  R.fresh();
  check(split("c1"), "split once more");
  R.closeAll();
  R.settle();
  check(R.S->tracks.size() == n && R.clip("c1"), "closing the window adds nothing");
}

void testShared(Rig& R) {
  song::Song*& S = R.S;
  R.fresh();
  R.run("c1", "Mute");
  check(R.clip("c1")->mute, "Mute");
  R.run("c1", "Mute");
  check(!R.clip("c1")->mute, "Mute again: plays");
  R.A->locate(2);
  R.run("c2", "Split");
  check(S->tracks[1].clips.size() == 3, "Split at the playhead");
  R.run("c4", "Duplicate");
  check(S->tracks[1].clips.size() == 4, "Duplicate");
  R.run("c4", "Delete");
  check(!R.clip("c4"), "Delete");
  R.run("c1", "Duplicate as linked copy");
  check(R.val("c1").get("link").isStr(), "Duplicate as linked copy");
  R.fresh();
  R.run("c2", "Copy");
  R.A->locate(24);
  R.run("c2", "Paste at playhead");
  check(S->tracks[1].clips.size() == 3, "Copy, then Paste at playhead");
  R.run("c2", "Cut");
  check(!R.clip("c2"), "Cut");
  {
    fn::WithLiveParts parts;  // the Clips view is put away for now (core/live_parts.h): its line comes back with it
    R.run("c1", "Copy to the Clips view");
    check(R.clip("c1") && fm::json::toText(S->value()).find("\"ses\"") != std::string::npos, "Copy to the Clips view: the clip stays, a copy is in a slot");
  }
  R.run("c1", "Rename");
  R.settle();
  R.shot("rename");
}

void testWindows(Rig& R) {
  song::Song*& S = R.S;
  R.fresh();
  R.run("c2", "Convert to MIDI…");
  R.settle();
  check(R.findTop("Convert to MIDI"), "Convert to MIDI opens");
  auto sign = [&] { return static_cast<ui::SignView*>(R.findTop("moving sign")); };
  if (!R.findTop("4 notes")) {  // a short clip may be heard already
    check(sign() && sign()->sign() == ui::Sign::Roll && sign()->running(), "a piano roll runs while it listens");
    R.shot("window_midi_listens");
  }
  check(R.until([&] { return R.findTop("4 notes") != nullptr; }, 20), "and hears 4 notes");
  check(!sign() || (sign()->hidden() && !sign()->running()), "then the piano roll is gone");
  R.shot("window_midi");
  const int pv = R.A->engine().previewsPlayed;
  R.click("▶ MIDI");
  R.wait();
  R.until([&] { return R.A->engine().previewsPlayed > pv; }, 3);
  check(R.A->engine().previewsPlayed > pv, "▶ MIDI plays the notes");
  R.click("Create MIDI clip");
  R.settle();
  check(S->tracks.size() == 4 && S->tracks[2].kind == "inst" && S->tracks[2].name == "Tune (MIDI)" && S->tracks[2].clips.size() == 1, "Create MIDI clip: an instrument track right below the audio");
  if (S->tracks.size() == 4 && S->tracks[2].clips.size() == 1) check(S->clipNotes(S->tracks[2].clips[0].id).size() == 4, "with the 4 notes");
  S->undo();
  check(S->tracks.size() == 3, "one undo takes it back");
  for (bool pads : {false, true}) {
    R.fresh();
    R.run("c1", "Slice…");
    R.settle();
    check(R.findTop("8 slices"), "Slice finds the 8 hits");
    if (!pads) R.shot("window_slice");
    R.click(pads ? "To pads" : "To Sampler");
    R.settle();
    const bool made = S->tracks.size() == 4;
    check(made && S->tracks[1].name == "Loop slices" && S->tracks[1].clips.size() == 1, pads ? "To pads: a drum kit right below" : "To Sampler: a Sampler right below");
    if (!made) continue;
    const Value inst = S->trackValue(1).get("inst");
    if (pads) check(inst.get("pads").size() == 16 && inst.get("pads").at(7).get("type").str() == "smp" && inst.get("pads").at(8).get("type").str() == "off", "8 pads hold a slice");
    else check(inst.get("npz").size() == 8 && inst.get("npz").at(7).get("root").num() == 43, "8 slices on the keys from C1 up");
    check(S->clipNotes(S->tracks[1].clips[0].id).size() == 8, "and a clip that plays them in order");
    if (gEngine) {  // the slices in order sound like the recording
      files::Pcm got;
      bool done = false;
      song::Song::BouncePart part;
      part.tracks = {S->tracks[1].id};
      part.level = false;
      rest::renderPart(*R.app, part, 0, 8, 0, [&](files::Pcm a) { got = std::move(a); done = true; }, [&] { done = true; });
      R.until([&] { return done; });
      int heard = 0;
      for (int k = 0; k < 8 && got.sr > 0; ++k) { float m = 0; for (int i = 0; i < 4000; ++i) { const size_t q = (size_t)(k * .5 * got.sr) + i; if (q < got.L.size()) m = std::max(m, std::fabs(got.L[q])); } heard += m > .05f; }
      check(heard == 8, "421Thalamus plays all 8 slices (" + std::to_string(heard) + ")");
    }
  }
}
// files from outside: the "Add audio" window, below the last track, tempo, several files, notes and stems
void testAddAudio(Rig& R) {
  R.fresh();
  std::string err;
  const std::string beat = gOut + "/my beat.wav", tune = gOut + "/my tune.wav";
  files::Pcm a, b;
  a.L = hits(8, 60.0 / 140); a.sr = 48000;
  b.L = tones({{60}, {64}, {67}, {72}}, 1); b.R = b.L; b.sr = 48000;
  check(files::writeAudio(beat, a, {}, err) && files::writeAudio(tune, b, {}, err), "test files " + err);
  const double g = rest::guessBpm(a.L, a.sr);
  check(std::fabs(g - 140) <= 1, "the tempo of a beat at 140 BPM is heard (" + std::to_string(g) + ")");
  auto below = [&](std::vector<std::string> p, double at) {
    R.A->scrollBy(0, 1e5f);  // under the Master row
    R.settle();
    const SkRect r = R.A->timeline()->winRect();
    const int last = (int)R.S->tracks.size() - 1;
    const float x = r.left() + (float)((at - R.A->view().x0) * R.A->view().ppb), y = r.bottom() - 6;
    check(y > r.top() + R.A->rowTop(last) + R.A->rowHeight(last) - R.A->view().y0, "there is room under the tracks");
    R.app->filesDropped(p, x * R.app->ui().zoom(), y * R.app->ui().zoom());
    R.settle();
  };
  const size_t n0 = R.S->tracks.size();
  below({beat}, 8);
  check(R.findTop("Add audio") && R.S->tracks.size() == n0, "a dropped file asks first");
  R.shot("add-audio");
  R.click("Cancel");
  R.settle();
  check(!R.findTop("Add audio") && R.S->tracks.size() == n0, "Cancel adds nothing");
  below({beat}, 8);
  if (ui::View* w = R.findTop("Add audio")) {  // the tempo switch: off, the song has clips
    std::function<ui::Toggle*(ui::View*)> tog = [&](ui::View* v) -> ui::Toggle* {  // it stands before its text
      for (auto& k : v->children()) {
        if (k->describe().rfind("Set the project tempo to", 0) == 0) return static_cast<ui::Toggle*>(v->children()[0].get());
        if (auto* t = tog(k.get())) return t;
      }
      return nullptr;
    };
    ui::Toggle* t = tog(w);
    check(t && !t->on(), "it offers the file's tempo, off because the song has clips");
    if (t) { const SkRect r = t->winRect(); R.clickAt(r.centerX(), r.centerY()); }
  }
  const size_t steps = R.S->history().undoSteps().size();
  R.click("Continue");
  R.settle();
  const song::Track* T = &R.S->tracks.back();
  check(R.S->tracks.size() == n0 + 1 && T->kind == "audio" && T->clips.size() == 1 && std::fabs(T->clips[0].start - 8) < .6 && T->clips[0].name == "my beat",
        "below the last track: a new audio track with the clip where it was dropped");
  check(std::fabs(R.S->bpm - g) < 1e-6 && T->clips.size() == 1 && std::fabs(T->clips[0].len - 8 * g / 60) < .05, "the song takes over the tempo and the clip has its length in it");
  check(R.S->history().undoSteps().size() == steps + 1, "one undo step");
  R.S->undo();
  R.A->edited(true);
  R.settle();
  check(R.S->tracks.size() == n0 && std::fabs(R.S->bpm - 120) < 1e-6, "Undo takes the track and the tempo back");
  below({beat, tune, beat}, 4);
  R.app->ui().key({true, false, Key::Enter, 0});
  R.settle();
  T = &R.S->tracks.back();
  bool chain = R.S->tracks.size() == n0 + 1 && T->clips.size() == 3;
  for (size_t i = 1; chain && i < 3; ++i) chain = std::fabs(T->clips[i].start - T->clips[i - 1].start - T->clips[i - 1].len) < 1e-6;
  check(chain && !R.findTop("Add audio"), "three files at once: asked once, one after the other on one track");
  below({tune}, 4);
  R.click("Convert to MIDI");
  R.shot("add-audio-midi");
  R.click("Continue");
  R.settle();
  check(R.S->tracks.back().clips.size() == 1 && rest::findSheet("a2m"), "Convert to MIDI adds the clip and opens its window");
  R.closeAll();
  below({tune}, 4);
  R.click("Split into stems");
  R.click("Continue");
  R.settle();
  check(R.app->ui().layers().size() >= 1 && !R.findTop("Add audio"), "Split into stems adds the clip and opens the splitter");
  R.shot("add-audio-stems");
  R.closeAll();
  below({gOut + "/not there.wav"}, 4);
  check(!R.findTop("Add audio"), "a file that cannot be read asks nothing");
}


// a double-click on an audio clip: the editor inside the clip with its round bar
void testEditor(Rig& R) {
  song::Song*& S = R.S;
  R.fresh();
  ui::AudioBar* B = R.A->audioBar();
  auto press = [&](const char* t, int button = 0) {
    ui::View* v = Rig::find(B, t);
    if (!v) { check(false, std::string("no button \"") + t + "\" on the bar"); return; }
    R.clickAt(v->winRect().centerX(), v->winRect().centerY(), button);
    R.settle();
  };
  auto spot = [&](const std::string& id, double part) {
    int t = 0;
    const song::Clip* c = R.clip(id, &t);
    const SkRect r = R.A->timeline()->winRect();
    return SkPoint{r.left() + (float)((c->start + c->len * part - R.A->view().x0) * R.A->view().ppb), r.top() + R.A->rowTop(t) - R.A->view().y0 + R.A->rowHeight(t) * .6f};
  };
  auto twice = [&](const std::string& id) { const SkPoint p = spot(id, .4); R.clickAt(p.x(), p.y()); R.clickAt(p.x(), p.y(), 0, 2); R.settle(); };
  const ui::ArrView was = R.A->view();
  const float row = R.A->rowHeight(1);
  twice("c2");
  check(B->clipId() == "c2" && !B->hidden(), "a double-click on an audio clip opens it in place");
  const double w = R.clip("c2")->len * R.A->view().ppb / R.A->timelineWidth();
  check(w > .7 && w < .85 && R.A->rowHeight(1) > row * 1.5f, "the clip fills most of the width and its track is tall (" + std::to_string(w) + ", " + std::to_string(R.A->rowHeight(1)) + ")");
  bool on = false;
  double a = 0, b = 0;
  R.A->loopNow(on, a, b);
  check(on && a == 0 && b == 8 && !S->loopOn, "the loop is on the clip, the song's own loop stays as it was");
  std::string all;
  for (const char* t : {"Tune", "Split into stems", "Convert to MIDI", "Slice", "Find similar samples", "Edit audio", "Bounce in place", "Normalize", "Reverse", "Warp"}) {
    ui::View* v = Rig::find(B, t);
    if (!v || v->winRect().right() > B->winRect().right() || v->winRect().left() < B->winRect().left()) all += std::string(t) + " ";
  }
  check(all.empty(), "the bar has every old button, inside its edges " + all);
  R.shot("editor");
  const double fit = R.A->view().ppb;
  {  // zooming like a picture: the clip's track grows with it
    const float tall = R.A->rowHeight(1);
    R.A->zoomView(1.3, 300, 100);
    check(std::fabs(R.A->view().ppb / fit - 1.3) < .001 && std::fabs(R.A->rowHeight(1) / tall - 1.3) < .01, "picture zoom: the open clip grows both ways");
    R.settle();
    R.shot("editor_zoomed");
    R.A->zoomView(1 / 1.3, 300, 100);
    check(std::fabs(R.A->rowHeight(1) - tall) < 1.5f, "and back");
  }
  for (int i = 0; i < 60; ++i) R.A->zoomAt(.8, 300);
  check(R.A->view().ppb > fit * .2, "zooming out stops a little beyond the clip");
  press("Reverse");
  check(R.val("c2").get("buf").str() != "b2" || R.val("c2").get("cd").get("rev").isBool(), "Reverse on the bar");
  press("Normalize");
  check(std::fabs(20 * std::log10(peak(S, R.clip("c2")->buf)) + R.clip("c2")->gain + 1) < .2, "Normalize on the bar: -1 dB");
  press("Normalize", 1);
  check(R.findTop("Normalize: loudest peak to") && R.click("Peak to −3 dBFS") && std::fabs(20 * std::log10(peak(S, R.clip("c2")->buf)) + R.clip("c2")->gain + 3) < .2, "its right-click: other levels");
  press("Edit audio");
  check(R.findTop("Remove silence…"), "Edit audio shows its list");
  R.shot("editor_edit");
  R.app->ui().closeLayersAbove(nullptr);
  R.settle();
  press("Slice");
  check(R.findTop("Slice window"), "Slice on the bar");
  R.closeAll();
  press("Convert to MIDI");
  check(R.findTop("Convert to MIDI"), "Convert to MIDI on the bar");
  R.closeAll();
  KeyEvent esc;
  esc.down = true;
  esc.key = Key::Escape;
  R.app->key(esc);
  R.settle();
  check(B->clipId().empty() && R.A->view().ppb == was.ppb && R.A->view().x0 == was.x0 && R.A->rowHeight(1) == row, "Escape closes it, the view is as before");
  twice("c1");
  const SkPoint p = spot("c3", .05);
  R.clickAt(p.x(), p.y());
  R.settle();
  check(B->clipId() == "c3", "a click on another audio clip goes on with that one");
  press("Bounce in place");
  R.wait();
  R.settle();
  check(S->tracks.size() == 4 && B->clipId() == S->tracks[1].clips[0].id, "Bounce in place on the bar, and the bounce is open now");
  press("Warp");
  check(B->clipId().empty() && R.A->tool == ui::ArrangeScreen::Tool::Warp, "Warp on the bar opens the warp view");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  check(R.A->view().ppb == was.ppb, "and leaving it brings the first view back");
  twice("c1");
  R.A->openPianoRoll("m1");
  R.settle();
  check(B->clipId().empty(), "the note editor closes it");
}

// the warp view: one marker away (Delete, double-click, right-click), how far Quantize pulls, how quiet a hit counts
void testWarpTools(Rig& R) {
  R.fresh();
  ui::WarpBar* B = R.A->warpBar();
  R.A->openWarpView("c1");
  R.settle();
  std::string out;
  float last = 0;
  for (const char* t : {"Mode: Beats", "Snap: Song grid", "Quantize: Off", "Find Hit Markers", "Clear all", "A", "B", "A\xE2\x86\x92" "B", "Reset", "Amount", "Sensitivity"}) {
    ui::View* v = Rig::find(B, t);
    if (!v || v->winRect().left() < last || v->winRect().right() > B->winRect().right()) out += std::string(t) + " ";
    if (v) last = v->winRect().left();
  }
  check(out.empty(), "the warp bar has every button in its old order, the two sliders after them " + out);
  auto find = [&](double s) { R.A->song()->setWarp("c1", true, nullptr, false); B->clearAll(); R.A->wzSens = s; B->findHits(); R.settle(); return R.clip("c1")->warp.size(); };
  const size_t low = find(0), mid = find(.5), high = find(1);
  check(low <= mid && mid <= high && low < high && mid >= 8, "Sensitivity: " + std::to_string(low) + ", " + std::to_string(mid) + ", " + std::to_string(high) + " markers");
  find(.5);
  R.shot("warp_tools");
  auto x = [&](size_t i) { const song::Clip* c = R.clip("c1"); return R.A->timeline()->winRect().left() + (float)((c->start + c->warp[i].b - c->off - R.A->view().x0) * R.A->view().ppb); };
  const float y = R.A->timeline()->winRect().top() + R.A->rowTop(0) - R.A->view().y0 + R.A->rowHeight(0) * .6f;
  size_t n = R.clip("c1")->warp.size();
  double s = R.clip("c1")->warp[3].s;
  auto gone = [&](const std::string& how) {
    bool there = false;
    for (auto& q : R.clip("c1")->warp) there |= std::fabs(q.s - s) < 1e-9;
    check(!there && R.clip("c1")->warp.size() == n - 1, how);
    n = R.clip("c1")->warp.size();
    s = R.clip("c1")->warp[3].s;
  };
  KeyEvent del;
  del.down = true;
  del.key = Key::Delete;
  R.clickAt(x(3), y);
  R.settle();
  R.shot("warp_marker_taken");
  R.app->key(del);
  R.settle();
  gone("Delete removes the marker last taken, the clip stays");
  R.clickAt(x(3), y);
  R.clickAt(x(3), y, 0, 2);
  R.settle();
  gone("a double-click on a marker removes it");
  R.clickAt(x(3), y, 1);
  R.settle(.1);
  R.shot("warp_marker_menu");
  check(R.click("Delete this warp marker"), "a right-click on a marker offers to delete it");
  R.settle();
  gone("and does");
  R.clickAt((x(3) + x(4)) / 2, y);
  R.clickAt((x(3) + x(4)) / 2, y, 0, 2);
  R.settle();
  check(R.clip("c1")->warp.size() == n + 1, "a double-click beside the markers still makes a new one");
  check(R.A->undo() && R.clip("c1")->warp.size() == n, "undo is one step");
  // Amount: half way to the grid
  std::vector<song::WarpPt> w = R.clip("c1")->warp;
  w = {w.front(), {w[2].s, 1.2}, w.back()};
  auto pulled = [&](double a) { R.A->song()->setWarp("c1", true, &w, false); R.A->wzAmount = a; B->quantize(1); return R.clip("c1")->warp[1].b; };
  check(std::fabs(pulled(.5) - 1.1) < 1e-6 && std::fabs(pulled(1) - 1) < 1e-6, "Amount 50% pulls half way, 100% onto the grid");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  // a sample on a Sampler track
  const std::string buf = R.clip("c1")->buf;
  const size_t tracks = R.S->tracks.size();
  R.A->selTrack = 0;
  check(R.A->sampleToSampler && R.A->sampleToSampler("Kick", buf) && R.S->tracks.size() == tracks + 1, "To Sampler makes a track");
  const Value inst = R.S->trackValue(R.A->selTrack).get("inst");
  check(inst.get("npz").size() == 1 && inst.get("npz").at(0).get("f").str() == buf && inst.get("mode").str() == "oneshot", "with the sample on every key, played whole");
  check(R.A->undo() && R.S->tracks.size() == tracks, "and one undo takes it back");
  R.A->wzAmount = 1;
  R.A->wzSens = .5;
}

// the warp bar while it is used (task CWB): Sensitivity and Amount move the markers live, Quantize is a setting that can be
// switched off, and clips right above each other warp together
void testWarpLive(Rig& R) {
  R.fresh();
  ui::WarpBar* B = R.A->warpBar();
  auto pts = [&](const char* id) -> const std::vector<song::WarpPt>& { return R.clip(id)->warp; };
  auto hitsOn = [&](const char* id) { int n = 0; for (auto& q : pts(id)) n += q.hit; return n; };
  auto text = [&](const std::string& start) {  // the text of the button that begins so
    std::string t;
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (!v->hidden()) { if (v->describe().rfind(start, 0) == 0) t = v->describe(); for (auto& k : v->children()) go(k.get()); } };
    go(B);
    return t;
  };
  auto slider = [&](int which) {
    std::vector<ui::View*> l;
    for (auto& k : B->children()) if (k->describe() == "Slider") l.push_back(k.get());
    return l[(size_t)which];
  };
  auto drag = [&](int which, std::vector<double> to, const std::function<void(double)>& at) {
    const SkRect r = slider(which)->winRect();
    auto x = [&](double v) { return r.left() + 7 + (float)v * (r.width() - 14); };
    R.at(PointerEvent::Down, x(to[0]), r.centerY());
    at(to[0]);
    for (size_t i = 1; i < to.size(); ++i) { R.at(PointerEvent::Move, x(to[i]), r.centerY()); R.frame(); at(to[i]); }
    R.at(PointerEvent::Up, x(to.back()), r.centerY());
    R.settle();
  };
  R.A->wzSens = .5; R.A->wzAmount = 1; R.A->wzSnap = "song";
  R.A->openWarpView("c1");
  R.settle();
  auto steps = [&] { return R.S->history().undoSteps().size(); };
  size_t before = steps();
  std::vector<int> n;
  bool said = true;
  const float left = slider(1)->winRect().left();
  drag(1, {.55, 1, .8, 0, .6}, [&](double) { n.push_back(hitsOn("c1")); said &= text("Hit markers").find("· " + std::to_string(n.back())) != std::string::npos; said &= slider(1)->winRect().left() == left; });
  check(n[1] >= n[0] && n[3] < n[0] && n[4] > n[3] && n[0] > 3, "Sensitivity live, up and down: " + std::to_string(n[0]) + ", " + std::to_string(n[1]) + ", " + std::to_string(n[3]) + ", " + std::to_string(n[4]) + " hits");
  check(said, "the button counts them while it slides, the slider stays in its place: " + text("Hit markers"));
  check(steps() == before + 1, "one slide is one undo step");
  R.shot("warp_live_sens");
  // a marker moved by hand stays
  std::vector<song::WarpPt> w = pts("c1");
  const double mine = w[2].s;
  w[2].b += .1; w[2].hit = false;
  R.S->setWarp("c1", true, &w, false);
  R.A->edited();
  B->setSensitivity(0, false);
  bool there = false;
  for (auto& q : pts("c1")) there |= std::fabs(q.s - mine) < 1e-9 && !q.hit;
  check(there, "a marker moved by hand stays when Sensitivity goes down");
  B->clearAll();
  R.A->wzSens = .5;
  B->hitsPress();
  const int found = hitsOn("c1");
  B->hitsPress();
  check(found > 3 && hitsOn("c1") == 0 && !text("Find Hit Markers").empty(), "the button takes the hits away again");
  // Quantize: on, Amount live, off
  B->clearAll();
  w = {pts("c1").front(), {.5, 1.2}, {1, 2.1}, {1.5, 2.9}, pts("c1").back()};
  R.S->setWarp("c1", true, &w, false);
  R.A->edited();
  B->quantize(1);
  R.settle();
  auto b = [&](size_t i) { return pts("c1")[i].b; };
  auto is = [&](double p, double q, double r) { return std::fabs(b(1) - p) < 1e-6 && std::fabs(b(2) - q) < 1e-6 && std::fabs(b(3) - r) < 1e-6; };
  check(is(1, 2, 3) && !text("Quantize: 1/4").empty(), "Quantize 1/4 is on: the markers lie on the beats");
  before = steps();
  bool live = true;
  drag(0, {1, .5, 0, .5}, [&](double a) { live &= std::fabs(b(1) - (1.2 - .2 * R.A->wzAmount)) < 1e-6; live &= std::fabs(R.A->wzAmount - a) < .02; });
  check(live && steps() == before + 1, "Amount moves them live, one undo step");
  R.shot("warp_quantize");
  B->quantize(1 / 3.0);
  B->setAmount(1, false);
  check(is(4 / 3.0, 2, 3) && !text("Quantize: 1/8 triplets").empty(), "1/8 triplets");
  B->quantize(1);
  check(R.A->undo() && is(4 / 3.0, 2, 3), "undo");
  B->quantize(0);
  check(is(1.2, 2.1, 2.9) && !text("Quantize: Off").empty(), "Off puts them back where they were");
  w = {pts("c1").front(), {.5, 1.2}, {.6, 1.3}, {.7, 1.4}, pts("c1").back()};
  R.S->setWarp("c1", true, &w, false);
  B->quantize(1);
  check(b(1) < b(2) - .05 && b(2) < b(3) - .05, "markers never pile up on one line");
  // Shift: the piece between two markers slides with both of them
  B->quantize(0);
  w = {pts("c1").front(), {1, 2}, {2, 4}, {3, 6}, pts("c1").back()};
  R.S->setWarp("c1", true, &w, false);
  R.A->edited();
  R.A->wzSnap = "0.5";
  R.settle();
  {
    const SkRect t = R.A->timeline()->winRect();
    const float ppb = (float)R.A->view().ppb, sx = t.left() + (float)((3 - R.A->view().x0) * ppb), sy = t.top() + R.A->rowTop(0) - R.A->view().y0 + R.A->rowHeight(0) * .6f;
    R.at(PointerEvent::Move, sx, sy);
    R.settle(2);  // the Time Machine's hands have run back for the change
    const int still = R.app->needsFrame(R.now + .001);
    R.app->ui().modifiers(kShift);
    check(!still && R.app->needsFrame(R.now + .001), "Shift alone lights the piece under the pointer up");
    R.shot("warp_piece_hover");
    before = steps();
    R.at(PointerEvent::Down, sx, sy, 0, 1, kShift);
    for (int i = 1; i <= 4; ++i) { R.at(PointerEvent::Move, sx + ppb * .52f * i / 4, sy, 0, 1, kShift); R.frame(); }
    R.shot("warp_piece_slides");
    R.at(PointerEvent::Up, sx + ppb * .52f, sy, 0, 1, kShift);
    R.settle();
    check(is(2.5, 4.5, 6) && steps() == before + 1, "Shift-drag between two markers slides both, onto the grid, one undo step: " + std::to_string(b(1)) + ", " + std::to_string(b(2)));
    R.app->ui().modifiers(0);
    R.at(PointerEvent::Down, sx, sy, 0, 1, kShift);
    R.at(PointerEvent::Move, sx + ppb * 5, sy, 0, 1, kShift);
    R.at(PointerEvent::Up, sx + ppb * 5, sy);
    check(b(2) < b(3) && b(1) < b(2), "it stops at the next marker");
  }
  // a right-drag picks several markers, and they slide together
  R.A->wzSnap = "free";
  w = {pts("c1").front(), {.5, 1}, {1, 2}, {1.5, 3}, {3, 6}, pts("c1").back()};
  R.S->setWarp("c1", true, &w, false);
  R.A->edited();
  R.settle();
  {
    const SkRect t = R.A->timeline()->winRect();
    const float ppb = (float)R.A->view().ppb, sy = t.top() + R.A->rowTop(0) - R.A->view().y0 + R.A->rowHeight(0) * .6f;
    auto X = [&](double beat) { return t.left() + (float)((beat - R.A->view().x0) * ppb); };
    R.at(PointerEvent::Down, X(1.6), sy, 1);
    R.at(PointerEvent::Move, X(2.4), sy, 1);
    R.frame();
    R.at(PointerEvent::Move, X(3.4), sy, 1);
    R.shot("warp_pick_box");
    R.at(PointerEvent::Up, X(3.4), sy, 1);
    R.settle();
    check(R.A->warpPicks.size() == 2 && R.app->ui().layers().empty(), "a right-drag picks the markers under it, no menu");
    before = steps();
    R.at(PointerEvent::Down, X(3), sy);
    for (int i = 1; i <= 4; ++i) { R.at(PointerEvent::Move, X(3 + .1 * i), sy); R.frame(); }
    R.at(PointerEvent::Up, X(3.4), sy);
    R.settle();
    check(std::fabs(b(1) - 1) < 1e-9 && std::fabs(b(2) - 2.4) < .02 && std::fabs(b(3) - b(2) - 1) < 1e-9 && b(4) == 6 && steps() == before + 1, "dragging one slides both, the others stay, one undo step");
    R.shot("warp_picked_moved");
    R.at(PointerEvent::Down, X(b(2)), sy);
    R.at(PointerEvent::Move, X(7), sy);
    R.at(PointerEvent::Up, X(7), sy);
    check(b(3) < 6 && b(3) > 5.9 && std::fabs(b(3) - b(2) - 1) < 1e-9, "they stop at the next marker together");
    R.at(PointerEvent::Down, X(1), sy, 0, 1, kShift);
    R.at(PointerEvent::Up, X(1), sy, 0, 1, kShift);
    check(R.A->warpPicks.size() == 3, "Shift-click adds one");
    KeyEvent k;
    k.down = true;
    k.key = Key::Delete;
    R.app->key(k);
    R.settle();
    check(pts("c1").size() == 3 && b(1) == 6, "Delete removes the picked ones");
    check(R.A->undo() && pts("c1").size() == 6, "in one undo step");
    B->quantize(.5);
    check(B->copyAB() && pts("c1").size() == 2 && R.clip("c1")->warpOn && R.clip("c1")->warpGrid == 0, "A to B: the unwarped clip again, warp stays on");
    check(R.A->undo() && pts("c1").size() == 6 && R.clip("c1")->warpGrid == .5, "one undo brings the markers back");
  }
  // a drag away from every marker sets a new one there; the clip's ends stay
  R.S->setWarp("c1", false, nullptr, false);
  R.S->setWarp("c1", true, nullptr, false);
  R.settle(.6);
  {
    const SkRect tl = R.A->timeline()->winRect();
    auto X = [&](double beat) { return tl.left() + (float)((beat - R.A->view().x0) * R.A->view().ppb); };
    const int t = R.S->trackIndex("t1");
    const SkRect r = R.A->timeline()->clipRect(t, 0);
    const float sy = tl.top() + r.centerY();
    std::vector<song::WarpPt> two{pts("c1").front(), pts("c1").back()};
    R.S->setWarp("c1", true, &two, false);
    R.settle();
    const double e0 = pts("c1").front().b, e1 = pts("c1").back().b;
    before = steps();
    R.at(PointerEvent::Down, X(5), sy);
    R.at(PointerEvent::Up, X(5), sy);
    R.settle();
    check(pts("c1").size() == 2 && steps() == before, "a click on the bare wave changes nothing");
    R.settle(1);
    R.at(PointerEvent::Down, X(5), sy);
    for (int i = 1; i <= 4; ++i) { R.at(PointerEvent::Move, X(5 + .1 * i), sy, 0, 1, kAlt); R.frame(); }
    R.at(PointerEvent::Up, X(5.4), sy, 0, 1, kAlt);
    R.settle();
    const auto& q = pts("c1");
    check(q.size() == 3 && q.front().b == e0 && q.back().b == e1, "a drag there keeps the clip's start and end");
    check(q.size() == 3 && std::fabs(q[1].s - 2.5) < .02 && std::fabs(q[1].b - 5.4) < .02, "and moves the sound that was under the pointer");
    check(R.A->warpPicks.size() == 1 && steps() == before + 1, "the new marker is picked, one undo step");
    R.shot("warp_new_by_drag");
    R.settle(1);
    R.at(PointerEvent::Down, X(5.4), sy);
    for (int i = 1; i <= 3; ++i) R.at(PointerEvent::Move, X(5.4 + .1 * i), sy, 0, 1, kAlt);
    R.at(PointerEvent::Up, X(5.7), sy, 0, 1, kAlt);
    R.settle();
    check(pts("c1").size() == 3 && std::fabs(pts("c1")[1].b - 5.7) < .02, "a drag on a marker moves that one, no second one");
    R.A->undo();
    R.A->undo();
    check(pts("c1").size() == 2, "undo takes the new marker away");
  }
  R.A->wzSnap = "song";
  w = {pts("c1").front(), {.5, 1.2}, {.6, 1.3}, {.7, 1.4}, pts("c1").back()};
  R.S->setWarp("c1", true, &w, false);
  B->quantize(1);
  // saved with the song
  const std::vector<song::WarpPt> again = song::Song::warpPts(R.S->clipValue("c1").get("warp"));
  check(again.size() == 5 && std::fabs(again[1].base() - 1.2) < 1e-9 && R.clip("c1")->warpGrid == 1, "the song keeps where they were and the grid");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();

  // two clips right above each other
  R.fresh();
  B = R.A->warpBar();
  R.A->select({"c1", "c2"}, false);
  R.menu("c1");
  check(R.click("Warp 2 clips together"), "the clip menu offers to warp both");
  R.settle();
  check(B->clips() == std::vector<std::string>{"c1", "c2"} && R.clip("c2")->warpOn && !R.clip("c1")->wg.empty() && R.clip("c1")->wg == R.clip("c2")->wg, "both are in the warp view");
  check(R.A->rowHeight(0) > R.A->rowHeight(1) && R.A->rowHeight(1) > 80, "the open one is taller: " + std::to_string((int)R.A->rowHeight(0)) + ", " + std::to_string((int)R.A->rowHeight(1)));
  const SkRect tl = R.A->timeline()->winRect();
  check(B->winRect().top() >= tl.top() + R.A->rowTop(1) - R.A->view().y0 + R.A->rowHeight(1) && tl.contains(B->winRect()), "the bar floats under both");
  auto same = [&] {
    if (pts("c1").size() != pts("c2").size()) return false;
    for (size_t i = 0; i < pts("c1").size(); ++i) if (std::fabs(pts("c1")[i].s - pts("c2")[i].s) > 1e-6 || std::fabs(pts("c1")[i].b - pts("c2")[i].b) > 1e-6) return false;
    return true;
  };
  R.A->wzSens = .5;
  B->hitsPress();
  R.settle();
  check(hitsOn("c1") > 3 && same(), "the same hit markers on both: " + std::to_string(hitsOn("c1")) + ", " + std::to_string(hitsOn("c2")));
  // a marker dragged in the second one moves in the first
  auto px = [&](size_t i) { const song::Clip* c = R.clip("c2"); return tl.left() + (float)((c->start + c->warp[i].b - c->off - R.A->view().x0) * R.A->view().ppb); };
  const float yy = tl.top() + R.A->rowTop(1) - R.A->view().y0 + R.A->rowHeight(1) * .6f, x0 = px(3);
  const double was = pts("c1")[3].b, sec = pts("c1")[3].s;
  R.A->wzSnap = "free";
  R.at(PointerEvent::Down, x0, yy);
  bool follows = true;
  for (int i = 1; i <= 6; ++i) { R.at(PointerEvent::Move, x0 + i * 4, yy); R.frame(); follows &= same(); }
  R.shot("warp_together_drag");
  R.at(PointerEvent::Up, x0 + 24, yy);
  R.settle();
  check(follows && pts("c1")[3].b > was + .05 && std::fabs(pts("c1")[3].s - sec) < 1e-6, "dragged in one, it moves in both, live");
  check(B->clipId() == "c2" && B->clips().size() == 2 && R.A->rowHeight(1) > R.A->rowHeight(0), "the one pressed is the open one now");
  B->quantize(.5);
  check(same() && R.clip("c1")->warpGrid == .5, "Quantize goes to both");
  R.shot("warp_together");
  R.S->unlinkWarps({"c2"});
  R.A->edited();
  R.settle();
  check(B->clips().size() == 1 && R.clip("c1")->wg.empty() == false && R.clip("c2")->wg.empty(), "Unlink this clip");
  const double stay = pts("c1")[2].b;
  B->clearAll();
  check(pts("c2").size() == 2 && pts("c1").size() > 2 && pts("c1")[2].b == stay, "alone again: the other keeps its markers");
  R.A->warpToggle("c1");
  R.settle();
  check(B->clips().size() == 2 && same(), "Cmd-click on the clip above brings it in again");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  R.A->select({"c1", "c2"}, false);
  R.A->setTool(ui::ArrangeScreen::Tool::Warp);
  R.settle();
  check(B->clips().size() == 2, "the Warp tool with both picked opens both");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  R.A->wzSnap = "song"; R.A->wzAmount = 1; R.A->wzSens = .5;

  // six tracks of layers: five warp together; one starts later and further into its recording, and is repeated
  std::string song = R"({"bpm":120,"tracks":[)";
  for (int i = 0; i < 6; ++i) {
    const std::string n = std::to_string(i);
    song += std::string(i ? "," : "") + R"({"id":"v)" + n + R"(","kind":"audio","name":"Layer )" + n + R"(","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[)";
    if (i == 2) song += R"({"id":"k2","name":"L","buf":"b1","start":2,"len":4,"off":1,"dur":4,"rg":"r1"},{"id":"k2b","name":"L","buf":"b1","start":6,"len":4,"off":1,"dur":4,"rg":"r1"}]})";
    else song += R"({"id":"k)" + n + R"(","name":"L","buf":"b1","start":0,"len":8,"off":0,"dur":4}]})";
  }
  Value v;
  std::string err;
  check(fm::json::read(song + "]}", v, err), "the layers' song reads " + err);
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "layers");
  s->writeAudio(R.dir + "/audio_layers", err);
  const std::vector<float> beat = hits(4, .5);
  s->addAudioAs("b1", beat, beat, 48000, err);
  R.A->openSong(std::move(s));
  R.S = R.A->song();
  R.settle();
  R.A->select({"k0", "k1", "k2", "k3", "k4", "k5"}, false);
  R.A->openWarpView("k0");
  R.settle();
  check(B->clips().size() == 5 && R.clip("k5")->wg.empty(), "five at most: " + std::to_string(B->clips().size()));
  B->hitsPress();
  w = pts("k0");
  w[4].b += .3; w[4].hit = false;  // the hit at beat 4
  R.S->setWarp("k0", true, &w, false);
  R.A->edited();
  R.settle();
  auto beatOf = [&](const char* id, double sec) {  // the song beat of the moment that was recorded at `sec` of the first clip
    const song::Clip* c = R.clip(id);
    const double q = sec + R.S->warpShift(*R.clip("k0"), *c);
    for (auto& p : c->warp) if (std::fabs(p.s - q) < 1e-6) return c->start - c->off + p.b;
    return -1.0;
  };
  check(std::fabs(beatOf("k0", w[4].s) - w[4].b) < 1e-6 && std::fabs(beatOf("k2", w[4].s) - w[4].b) < 1e-6 && std::fabs(beatOf("k4", w[4].s) - w[4].b) < 1e-6,
        "a clip that starts later moves at the same moment of the song: " + std::to_string(beatOf("k2", w[4].s)));
  check(R.clip("k2b")->warpOn && R.clip("k2b")->warp.size() == pts("k2").size(), "its repeat has the same markers");
  check(R.A->rowHeight(0) > R.A->rowHeight(1) * 2 && B->winRect().bottom() <= R.A->timeline()->winRect().bottom(), "all five and the bar in view: " + std::to_string((int)R.A->rowHeight(0)) + ", " + std::to_string((int)R.A->rowHeight(4)));
  R.shot("warp_five");
  check(B->reset() && pts("k0").size() == 2 && pts("k3").size() == 2, "Reset on all of them");
  B->hitsPress();
  B->quantize(1 / 6.0);
  const int wide = R.W;
  R.W = 1120;
  R.settle();
  const SkRect bar = B->winRect(), area = R.A->timeline()->winRect();
  check(bar.left() >= area.left() && bar.right() <= area.right() && Rig::find(B, "Reset"), "a narrow window: every button of the bar in view (" + std::to_string((int)bar.width()) + " of " + std::to_string((int)area.width()) + ")");
  R.shot("warp_narrow");
  R.W = wide;
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  R.A->wzAmount = 1; R.A->wzSens = .5;
}

// a long clip with many hits: slices up to its end, in the picture and on the Sampler
void testLongSlices(Rig& R) {
  R.fresh();
  std::string err;
  const std::vector<float> x = hits(18, .1);
  check(!R.S->addAudioAs("b9", x, x, 48000, err).empty(), "a 9-bar recording " + err);
  R.S->editTrack(0, "Long clip", [](Value& v) {
    fm::ObjBuilder c;
    for (auto [k, s] : {std::pair{"id", "long"}, {"name", "Long"}, {"buf", "b9"}}) c.set(fm::key(k), Value::str(s));
    for (auto [k, n] : {std::pair{"start", 0.0}, {"len", 36.0}, {"off", 0.0}, {"dur", 18.0}}) c.set(fm::key(k), Value::num(n));
    v = fm::objWith(v, fm::key("clips"), fm::makeArr({c.build()}));
    return true;
  });
  R.settle();
  rest::SliceCuts k;
  auto b = std::make_shared<clipfx::Buf>();
  b->sr = 48000;
  b->ch = {x, x};
  if (!k.take(*R.app, "long", b)) { check(false, "the long clip is taken"); return; }
  k.find();
  const size_t all = k.slices().size();
  check(all > 150 && k.cuts.back() > 17.5, "every hit of a long clip is cut: " + std::to_string(all) + ", the last at " + std::to_string(k.cuts.back()) + " s");
  k.mode = "grid";
  k.grid = .25;
  k.find();
  check(k.slices().size() == 144, "so is every 1/16: " + std::to_string(k.slices().size()));
  k.mode = "hits";
  k.find();
  const std::string said = k.make(*R.app, false, true);
  R.settle();
  const song::Track& t = R.S->tracks[(size_t)R.A->selTrack];
  const Value z = R.S->trackValue((int)R.A->selTrack).get("inst").get("npz");
  check(z.size() == 128 && z.at(0).get("lo").num() == 0 && z.at(127).get("hi").num() == 127, "To Sampler: one per key, " + std::to_string(z.size()));
  check(said.find("joined") != std::string::npos, said);
  check(t.clips.size() == 1 && t.clips[0].notes.size() == 128 && t.clips[0].notes.back().s + t.clips[0].notes.back().l > 35.9, "its clip plays to the end");
}

// an audio clip opened in place: Clip, Warp, Pitch, Slices, Spectral under its bar; the view goes back at the end
void testModes(Rig& R) {
  R.fresh();
  rest::ModeBar* M = rest::clipModes();
  rest::SliceBar* K = rest::sliceBar();
  using MB = rest::ModeBar;
  const SkRect tl = R.A->timeline()->winRect();
  auto y = [&](int t) { return tl.top() + R.A->rowTop(t) - R.A->view().y0 + R.A->rowHeight(t) * .55f; };
  auto x = [&](const char* id, double beat) { return tl.left() + (float)((R.clip(id)->start + beat - R.A->view().x0) * R.A->view().ppb); };
  auto twice = [&](float a, float b) { R.clickAt(a, b); R.clickAt(a, b, 0, 2); R.settle(); };
  const ui::ArrView was = R.A->view();
  const float row = R.A->rowHeight(0);
  auto back = [&] { return R.A->view().ppb == was.ppb && R.A->view().x0 == was.x0 && R.A->view().y0 == was.y0 && R.A->rowHeight(0) == row && M->hidden(); };
  auto go = [&](const char* n) {
    ui::View* v = Rig::find(M, n);
    if (!v) { check(false, std::string("no mode ") + n); return; }
    R.clickAt(v->winRect().centerX(), v->winRect().centerY());
    R.settle();
  };
  check(M->hidden(), "no clip open: no modes");
  twice(x("c1", 3), y(0));
  check(M->mode() == MB::Clip && !M->hidden() && M->clipId() == "c1", "a double-click opens the clip with its modes under the bar");
  ui::AudioBar* B = R.A->audioBar();
  check(!SkRect::Intersects(M->winRect(), B->winRect()) && tl.contains(M->winRect()), "the modes stand clear of the bar");
  R.shot("mode_clip");
  const double ppb = R.A->view().ppb;
  go("Warp");
  check(M->mode() == MB::Warp && R.A->warpClip == "c1" && !M->hidden(), "Warp");
  R.shot("mode_warp");
  go("Pitch");
  check(!R.clip("c1")->warpOn, "Warp only looked at leaves the clip unwarped");
  check(M->mode() == MB::Pitch && R.A->inClip->clipId() == "c1" && R.A->view().ppb > was.ppb, "Pitch");
  go("Slices");
  R.until([&] { return K->cuts().cuts.size() > 4; });
  R.settle();
  check(M->mode() == MB::Slices && K->cuts().slices().size() == 8, "Slices: a cut on every hit, " + std::to_string(K->cuts().slices().size()));
  check(!SkRect::Intersects(M->winRect(), K->winRect()) && tl.contains(M->winRect()) && tl.contains(K->winRect()), "both bars in view");
  R.shot("mode_slices");
  size_t n = K->cuts().cuts.size();
  twice(x("c1", 2.5), y(0));
  check(K->cuts().cuts.size() == n + 1 && std::fabs(K->cuts().cuts[3] - 1.25) < .01, "a double-click adds a cut");
  twice(x("c1", 2.5), y(0));
  check(K->cuts().cuts.size() == n, "and on a cut takes it away");
  const float a = x("c1", K->cuts().beat(K->cuts().cuts[3]));
  R.at(PointerEvent::Move, a, y(0));
  R.at(PointerEvent::Down, a, y(0));
  for (int i = 1; i <= 5; ++i) R.at(PointerEvent::Move, a + i * 4, y(0));
  R.at(PointerEvent::Up, a + 20, y(0));
  R.settle();
  check(std::fabs(x("c1", K->cuts().beat(K->cuts().cuts[3])) - a - 20) < 1.5f && R.clip("c1")->start == 0, "a cut is dragged, the clip stays");
  const size_t tracks = R.S->tracks.size();
  R.clickAt(Rig::find(K, "To Sampler")->winRect().centerX(), K->winRect().centerY());
  R.settle();
  const int nt = (int)R.S->tracks.size() - 1;
  check(nt == (int)tracks && M->mode() == MB::Slices, "To Sampler makes a track, the clip stays open");
  R.A->undo();
  R.settle();
  go("Spectral");
  R.settle(.5);
  auto* E = spectral::currentEditor();
  check(M->mode() == MB::Spectral && E, "Spectral");
  if (E) {
    spectral::editorFlush(E);
    R.settle(.3);
    ui::View* pic = spectral::editorCanvas(E);
    const SkRect pr = pic->winRect();
    check(std::fabs(pr.left() - std::max(tl.left(), x("c1", 0))) < 2 && std::fabs(pr.right() - std::min(tl.right(), x("c1", 8))) < 2, "the picture lies on the clip");
    const SkPoint q = spectral::editorAt(E, 2, 1000);
    check(std::fabs(q.x() - x("c1", 2)) < 2, "a beat of the picture is the same beat of the clip");
    R.shot("mode_spectral");
    const SkPoint q0 = spectral::editorAt(E, 1.9, 4000), q1 = spectral::editorAt(E, 2.4, 300);
    R.at(PointerEvent::Move, q0.x(), q0.y());
    R.at(PointerEvent::Down, q0.x(), q0.y());
    R.at(PointerEvent::Move, (q0.x() + q1.x()) / 2, (q0.y() + q1.y()) / 2);
    R.at(PointerEvent::Move, q1.x(), q1.y());
    R.at(PointerEvent::Up, q1.x(), q1.y());
    R.settle();
    check(spectral::editorHasSelection(E), "a box is drawn on the clip");
    R.shot("mode_spectral_box");
    KeyEvent del;
    del.down = true;
    del.key = Key::Delete;
    R.app->key(del);
    R.settle();
    check(R.clip("c1") && R.val("c1").get("cd").get("sp").get("edits").size() == 1, "Delete takes the sound out, not the clip");
    R.A->scrollBy(1, 0);
    R.settle();
    check(std::fabs(spectral::editorAt(E, 3, 1000).x() - x("c1", 3)) < 2, "the picture follows when the view moves");
  }
  KeyEvent esc;
  esc.down = true;
  esc.key = Key::Escape;
  for (int i = 0; i < 3 && M->mode() != MB::None; ++i) { R.app->key(esc); R.settle(); }
  check(back() && !spectral::currentEditor(), "Escape leaves; the view is as it was before the double-click");
  twice(x("c1", 3), y(0));
  check(std::fabs(R.A->view().ppb - ppb) < 1e-6, "and opens the same way again");
  go("Slices");
  go("Clip");
  check(M->mode() == MB::Clip && B->clipId() == "c1", "from Slices back to Clip");
  B->close();
  R.settle();
  check(back(), "and out: the first view");
  R.A->openWarpView("c1");
  R.settle();
  check(!M->hidden() && M->mode() == MB::Warp, "the warp view opened from the menu has the modes too");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  R.settle();
  check(M->hidden(), "and they go with it");
}

// the Pitch tool on the clip: c2 is four plain tones C4 E4 G4 C5, a second each
void testPitch(Rig& R) {
  R.fresh();
  song::Song*& S = R.S;
  auto* B = static_cast<rest::PitchBar*>(R.A->inClip);
  auto press = [&](const char* t) {
    ui::View* v = Rig::find(B, t);
    if (!v || v->hidden()) { check(false, std::string("no button \"") + t + "\" on the Pitch bar"); return; }
    R.clickAt(v->winRect().centerX(), v->winRect().centerY());
    R.settle();
  };
  auto at = [&](int n, double part = .5) { const SkRect r = R.A->timeline()->winRect(); const SkPoint p = B->spot(n, part); return SkPoint{r.left() + p.x(), r.top() + p.y()}; };
  auto drag = [&](SkPoint a, float dx, float dy, uint32_t mods = 0) {
    PointerEvent e;
    e.kind = PointerEvent::Down; e.x = a.x(); e.y = a.y(); e.clicks = 1; e.mods = mods;
    R.app->pointer(e);
    for (int i = 1; i <= 8; ++i) { e.kind = PointerEvent::Move; e.x = a.x() + dx * i / 8; e.y = a.y() + dy * i / 8; R.app->pointer(e); R.frame(); }
    e.kind = PointerEvent::Up;
    R.app->pointer(e);
    R.settle();
  };
  auto N = [&] { return rest::peNotes(R.val("c2")); };
  const float row = R.A->rowHeight(1);
  R.menu("c2");
  check(R.click("Pitch on the clip") && B->clipId() == "c2", "Pitch on the clip opens it on the clip");
  R.until([&] { return !B->busy(); });
  std::string got;
  for (auto& n : N()) got += std::to_string(n.p).substr(0, 5) + "@" + std::to_string(n.s).substr(0, 4) + "-" + std::to_string(n.e).substr(0, 4) + " ";
  check(N().size() >= 4, "it finds the four notes (" + got + ")");  // the hard start of the last one may stand alone
  R.settle();
  if (N().size() < 4) return;
  const int last = (int)N().size() - 1;
  const size_t count = N().size();
  check(R.A->rowHeight(1) > row * 1.5f && R.A->tool == ui::ArrangeScreen::Tool::Pointer, "the clip's track grows, the pointer stays the tool");
  std::string all;
  for (const char* t : {"Pitch", "Snap: C chromatic", "Flatten drift", "Vibrato 100%", "Pen", "Formant", "Note gain", "Split", "Join", "A/B", "Done ✓"}) {
    ui::View* v = Rig::find(B, t);
    if (!v || v->hidden() || v->winRect().right() > B->winRect().right() || v->winRect().left() < B->winRect().left()) all += std::string(t) + " ";
  }
  check(all.empty(), "the bar has every old button, inside its edges " + all);
  R.shot("pitch");
  {
    const float tall = R.A->rowHeight(1);
    R.A->zoomView(1.25, 200, 100);
    check(std::fabs(R.A->rowHeight(1) / tall - 1.25) < .01, "picture zoom: the clip with its pitch notes grows both ways");
    R.settle();
    R.shot("pitch_zoomed");
    R.A->zoomView(1 / 1.25, 200, 100);
  }
  R.A->zoomAt(3, 0);  // the keys cover the first note at the first zoom
  R.settle();
  const size_t steps = S->history().undoSteps().size();
  const float semi = std::fabs(B->spot(1).y() - B->spot(0).y()) / 4;
  drag(at(1), 0, -semi * 3);
  check(N()[1].d == 3 && N()[0].d == 0 && S->history().undoSteps().size() == steps + 1, "a note dragged up: three semitones, one undo step (" + std::to_string(N()[1].d) + ")");
  R.shot("pitch_moved");
  drag(at(2), 90, 0);
  check(N()[2].at(N()[2].e) < N()[3].s, "a note does not move over its neighbour");
  drag(at(last, .999), -60, 0, kAlt);
  check(N()[(size_t)last].k < 1 && N()[(size_t)last].t == 0, "its end dragged: shorter (" + std::to_string(N()[(size_t)last].k) + ")");
  drag(at(last), 25, 0, kAlt);
  check(N()[(size_t)last].t > .01, "now it has room: moved later (" + std::to_string(N()[(size_t)last].t) + " s)");
  press("Formant");
  drag(at(0), 0, -40);
  press("Note gain");
  drag(at(0), 0, 30);
  check(std::fabs(N()[0].fm - 3.2) < .11 && std::fabs(N()[0].g + 6) < .21 && N()[0].d == 0, "Formant and Note gain change what a drag does");
  press("Pen");
  drag(at(0, .3), 40, -semi);
  check(!N()[0].pl.empty(), "the pen draws a pitch line");
  drag(at(0, .3), 40, -semi, kAlt);
  check(N()[0].pl.empty(), "Alt rubs it out");
  press("Pitch");
  press("Flatten drift");
  check(N()[0].dr == 1 && N()[1].dr == 0, "Flatten drift on the picked note");
  press("Vibrato 100%");
  check(R.click("50%") && N()[0].vb == .5, "Vibrato 50%");
  R.clickAt(at(1, .6).x(), at(1, .6).y());
  R.clickAt(at(1, .6).x(), at(1, .6).y(), 0, 2);
  R.settle();
  check(N().size() == count + 1 && N()[1].d == 3 && N()[2].d == 3, "a double-click splits a note");
  { PointerEvent e; const SkPoint p = at(1); e.kind = PointerEvent::Down; e.x = p.x(); e.y = p.y(); e.mods = kShift; R.app->pointer(e); e.kind = PointerEvent::Up; R.app->pointer(e); R.settle(); }
  check(B->picked().size() == 2, "Shift-click picks one more");
  press("Join");
  check(N().size() == count && N()[1].d == 3, "Join puts them together again");
  R.clickAt(at(1).x(), at(1).y());
  R.settle();
  press("Snap: C chromatic");
  if (ui::View* v = R.findTop("Scale: chromatic")) { const SkRect r = v->winRect(); R.at(PointerEvent::Move, r.centerX(), r.centerY()); R.settle(.1); }
  check(R.click("major") && R.val("c2").get("cd").get("pe").get("sc").str() == "major", "a scale of its own");
  press("Snap: C major");
  R.shot("pitch_snap");
  R.app->ui().closeLayersAbove(nullptr);
  R.settle();
  press("A/B");
  check(!rest::peActive(R.val("c2")), "A/B: the original");
  press("A/B: original");
  check(rest::peActive(R.val("c2")), "and back");
  R.shot("pitch_edited");
  { const auto j = clipfx::parseClip(R.val("c2"), 120);
    clipfx::Buf rec;
    clipfx::readWav(S->wavPath(R.clip("c2")->buf), rec);
    const auto out = rest::peFind(clipfx::renderClip(j, rec).ch[0], rec.sr);
    std::string got;
    bool g4 = false;
    for (auto& n : out) { got += std::to_string(n.p).substr(0, 5) + "@" + std::to_string(n.s).substr(0, 4) + "-" + std::to_string(n.e).substr(0, 4) + " "; g4 = g4 || (std::fabs(n.p - 67) < .3 && n.s > .9 && n.s < 1.15); }
    check(g4 && !out.empty() && std::fabs(out.back().p - 72) < .3 && out.back().s > 3.01 && out.back().e < 3.99, "it sounds like that: E4 sings G4, the last note is later and shorter (" + got + ")"); }
  KeyEvent esc;
  esc.down = true;
  esc.key = Key::Escape;
  R.app->key(esc);
  check(B->clipId() == "c2" && B->picked().empty(), "Escape first lets the notes go");
  R.app->key(esc);
  R.settle();
  check(B->clipId().empty() && B->hidden() && R.A->rowHeight(1) == row, "then closes it");
  R.app->frame().cmds.run("cpt.tool");
  R.settle();
  check(B->clipId() == "c2", "the Pitch tool opens the picked clip");
  press("Done ✓");
  check(B->clipId().empty() && R.A->tool == ui::ArrangeScreen::Tool::Pitch, "Done closes it, the tool stays for the next clip");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
}
#include "clip_dock_checks.h"
#include "key_voice_checks.h"
}  // namespace

#include "tests/names_notes_checks.h"  // rename several, notes, screens, do that again

// the Generate window in the note editor, with the app's own wiring (with --engine: the clip is heard and played for real)
void testGenerate(Rig& R) {
  R.fresh();
  song::Song* S = R.S;
  const std::string id = S->addMidiClip(2, 12, 8);
  R.A->edited(true);
  R.A->openPianoRoll(id);
  R.settle();
  ui::View* g = R.app->ai()->openGenerate();
  R.settle();
  std::function<ui::View*(ui::View*, const std::string&)> button = [&](ui::View* v, const std::string& w) -> ui::View* {  // the title says Generate too
    if (v->hidden()) return nullptr;
    if (v->canFocus() && v->describe() == w) return v;
    for (auto& k : v->children()) if (ui::View* f = button(k.get(), w)) return f;
    return nullptr;
  };
  auto press = [&](const char* w) { auto* b = static_cast<ui::Button*>(button(g, w)); check(b != nullptr, std::string("Generate has ") + w); if (b) b->onClick(); R.settle(.3); };
  const size_t steps = S->history().undoSteps().size();
  const SkRect gr = g->winRect(), nr = R.app->ai()->bridge.notesRect();
  check(!nr.isEmpty() && gr.width() > 990 && gr.bottom() <= R.app->ui().size().height() && gr.top() > nr.centerY(), "the wide window stands under the notes (" + std::to_string((int)gr.top()) + " .. " + std::to_string((int)gr.bottom()) + ", notes to " + std::to_string((int)nr.bottom()) + ")");
  R.shot("generate-drums");
  auto kind = [&](const char* w) {
    press("Make: Drums");
    check(R.click(std::string(w)), std::string("the Make menu has ") + w);
    R.settle(.3);
  };
  kind("Follow");
  check(R.find(g, "Tune: Pads") != nullptr, "Match picks the clip that plays at the same time");
  if (gEngine) {
    R.until([&] { return !R.app->ai()->generated.empty(); }, 20);
    check(R.find(g, "Bars 4–5: A minor") || R.find(g, "Bars 4–5: F major") || R.find(g, "Bars 4–5: C major"), "Match says the key of the recording");
    check(!R.app->ai()->generated.empty(), "and makes notes for it");
    check(R.find(g, std::to_string(R.app->ai()->generated.size()) + " notes   Am  F") != nullptr, "for its chords, Am and F");
  } else press("Make: Follow");
  R.shot("generate-match");
  R.until([&] { return R.A->playing(); }, 3);  // nobody pressed Play
  check(R.A->playing() && !S->clipNotes(id).empty() && S->loopA == 12, "what was made is in the clip and plays in a loop at once");
  check(R.A->pianoRoll()->notes.size() == S->clipNotes(id).size(), "the note editor shows the notes");
  R.until([] { return false; }, 1);
  check(R.find(g, "■ Stop") != nullptr, "and goes on playing");
  press("■ Stop");
  R.until([&] { return !R.A->playing(); }, 3);
  check(!R.A->playing() && !S->clipNotes(id).empty(), "Stop ends the sound, the notes stay");
  press("Apply");
  check(!R.app->ai()->win.hasLayer(R.app->ai()->generateView) && !S->clipNotes(id).empty() && S->history().undoSteps().size() == steps + 1, "Apply keeps them and closes the window, one undo step");
  R.closeAll();
}

// Shift and drag on a clip's edge: longer or shorter with everything in it (song/stretch.cpp)
void testStretch(Rig& R) {
  R.fresh();
  R.A->view().ppb = 40;
  R.A->view().x0 = 0;
  R.A->viewChanged();
  R.settle();
  auto edge = [&](const std::string& id, bool left, bool upper = false) {
    int t = 0;
    const song::Clip* c = R.clip(id, &t);
    const SkRect w = R.A->timeline()->winRect();
    const float y = w.top() + R.A->rowTop(t) - R.A->view().y0 + (upper ? 7 : R.A->rowHeight(t) - 8);
    return SkPoint{w.left() + (float)(((left ? c->start : c->start + c->len) - R.A->view().x0) * R.A->view().ppb) + (left ? 2 : -2), y};
  };
  auto drag = [&](SkPoint p, double beats, uint32_t mods, bool drop = true) {
    const float d = (float)(beats * R.A->view().ppb);
    R.at(PointerEvent::Move, p.x(), p.y(), 0, 0, mods);
    R.at(PointerEvent::Down, p.x(), p.y(), 0, 1, mods);
    for (float k : {.3f, 1.3f, .8f, 1.f}) { R.at(PointerEvent::Move, p.x() + d * k, p.y(), 0, 0, mods); R.frame(); }
    if (drop) R.at(PointerEvent::Up, p.x() + d, p.y(), 0, 1, mods);
    R.settle(.2);
  };
  auto same = [](double a, double b) { return std::fabs(a - b) < 1e-5; };
  auto undo = [&] { R.A->undo(); R.settle(.1); };
  const std::string was = fm::json::toText(R.S->value());

  // notes
  R.A->select({}, false);
  drag(edge("m1", false), 4, kShift);
  auto ns = R.S->clipNotes("m1");
  check(same(R.clip("m1")->len, 8) && R.clip("m1")->start == 0 && ns.size() == 6 && same(ns[0].l, 3.8) && same(ns[3].s, 4.1) && same(ns[3].l, 3), "Shift and drag on a MIDI clip's end: twice as long, and its notes with it");
  check(R.S->history().undoSteps().back().label == "Stretch clips", "the step is called Stretch clips");
  check(R.A->sel == std::set<std::string>{"m1"}, "the stretched clip is the selected one");
  undo();
  check(fm::json::toText(R.S->value()) == was, "one undo step puts it back");
  drag(edge("m2", true, true), 2, kShift);
  ns = R.S->clipNotes("m2");
  check(same(R.clip("m2")->start, 10) && same(R.clip("m2")->len, 2) && same(ns[3].s, 1.025), "its start (the upper half too): half as long, the end stays");
  undo();
  drag(edge("m1", false), 2, 0);
  check(same(R.clip("m1")->len, 6) && same(R.S->clipNotes("m1")[3].s, 2.05), "without Shift an edge only changes the length");
  undo();

  drag(edge("m1", false), 2.13, kShift);
  const double snapped = R.clip("m1")->len;
  undo();
  drag(edge("m1", false), 2.13, kShift | kPrimary);
  check(same(snapped, 6) && std::fabs(R.clip("m1")->len - 6.13) < .03, "it snaps to the grid, with Cmd / Ctrl held too it does not (" + std::to_string(snapped) + ", " + std::to_string(R.clip("m1")->len) + ")");
  undo();
  check(fm::json::toText(R.S->value()) == was, "and one undo step puts that back too");

  // audio
  R.A->select({}, false);
  drag(edge("c2", false), 4, kShift, false);
  R.shot("stretch_hand");
  R.at(PointerEvent::Up, edge("c2", false).x(), edge("c2", false).y(), 0, 1, kShift);
  const song::Clip* c = R.clip("c2");
  check(same(c->len, 12) && c->warpOn && c->warp.size() == 2 && same(c->warp[1].b, 12) && same(c->warp[1].s, 4), "an audio clip: half as long again, its warp says so");
  check(c->warpMode == "cx", "a tune gets Complex by itself (" + c->warpMode + ")");
  {  // what is played: longer, at the same pitch
    clipfx::Buf rec;
    rec.sr = 48000;
    rec.ch = {tones({{60}, {64}, {67}, {72}}, 1)};
    const clipfx::Buf out = clipfx::renderClip(clipfx::parseClip(R.val("c2"), 120), rec);
    auto n = rest::audioNotes(rest::hear(out.ch, out.sr, .5, 12), rest::A2mSettings());
    std::string got;
    for (auto& q : n) got += std::to_string(q.p) + "@" + std::to_string(q.s).substr(0, 4) + " ";
    bool ok = n.size() == 4 && std::fabs(out.seconds() - 6) < .01;
    for (size_t q = 0; ok && q < 4; ++q) ok = n[q].p == std::vector<int>{60, 64, 67, 72}[q] && std::fabs(n[q].s - 3.0 * q) < .35;
    check(ok, "it plays the same four notes, one every three beats instead of two (" + got + ")");
  }
  drag(edge("c2", false), 0.5, 0);
  check(same(R.clip("c2")->len, 12), "it cannot be pulled past the end of its stretched recording");
  drag(edge("c2", false), -2, 0);
  drag(edge("c2", false), 2, 0);
  check(same(R.clip("c2")->len, 12), "and shortened, it can be pulled out to that end again");
  drag(edge("c2", false), -4, kShift);
  c = R.clip("c2");
  check(same(c->len, 8) && same(c->warp[1].b, 8), "back to its own length");
  while (fm::json::toText(R.S->value()) != was && R.S->canUndo()) R.S->undo();
  R.A->edited(true);

  // several at once: a block. The loop's halves c1 and c3, and the tune
  R.A->select({"c1", "c2", "c3"}, false);
  drag(edge("c3", false), 12, kShift);
  check(same(R.clip("c1")->len, 16) && same(R.clip("c3")->start, 16) && same(R.clip("c3")->len, 8) && same(R.clip("c3")->off, 4) && same(R.clip("c2")->len, 16), "several selected clips stretch as one block and stay together");
  check(R.clip("c1")->warpMode == "beats", "a beat gets Beats by itself (" + R.clip("c1")->warpMode + ")");
  check(R.A->sel.size() == 3, "they stay selected");
  R.shot("stretch_block");
  undo();
  check(fm::json::toText(R.S->value()) == was, "one undo step for all of them");

  // a repeated clip, and a linked copy that stays as it is
  R.S->linkClips({"m1"}, {"m2"});
  song::Song::Repeats r;
  R.S->openRepeats("m1", r);
  R.S->layRepeats(r, 0, 8, false);
  R.A->edited(true);
  const std::string last = R.S->chainOf("m1").back();
  R.A->select({}, false);
  drag(edge(last, false), -4, kShift);
  const auto ch = R.S->chainOf("m1");
  check(ch.size() == 2 && same(R.clip(ch[0])->len, 2) && same(R.clip(ch[1])->start, 2) && same(R.clip(ch[1])->len, 2) && same(R.S->clipNotes(ch[1])[3].s, 1.025), "a repeated clip stretches with all its repeats");
  check(same(R.S->clipNotes("m2")[3].s, 2.05) && same(R.clip("m2")->len, 4), "a linked copy that is not stretched stays as it was");
  {
    auto n = R.S->clipNotes(ch[0]);
    n[0].p = 40;
    R.S->setClipNotes(ch[0], n, false);
    check(R.S->clipNotes(ch[1])[0].p == 40 && R.S->clipNotes("m2")[0].p != 40, "the repeats still share their notes, the copy no longer does");
  }
}

// Shift+Alt-drag: what is in a clip moves, the clip stays; with a time range only the part in it
void testSlip(Rig& R) {
  R.fresh();
  R.A->view().ppb = 40;
  R.A->view().x0 = 0;
  R.A->viewChanged();
  R.settle();
  constexpr uint32_t kSlip = kShift | kAlt;
  auto at = [&](int t, double beat) {
    const SkRect w = R.A->timeline()->winRect();
    return SkPoint{w.left() + (float)((beat - R.A->view().x0) * R.A->view().ppb), w.top() + R.A->rowTop(t) - R.A->view().y0 + R.A->rowHeight(t) * .6f};
  };
  auto drag = [&](SkPoint p, double beats, uint32_t mods) {
    const uint32_t press = mods & kAlt ? mods & ~kPrimary : mods;  // a slip gets Cmd / Ctrl on the way: with it at the press it rotates
    const float d = (float)(beats * R.A->view().ppb);
    R.at(PointerEvent::Move, p.x(), p.y(), 0, 0, press);
    R.at(PointerEvent::Down, p.x(), p.y(), 0, 1, press);
    for (float k : {.3f, 1.3f, .8f, 1.f}) { R.at(PointerEvent::Move, p.x() + d * k, p.y(), 0, 0, mods); R.frame(); }
    R.at(PointerEvent::Up, p.x() + d, p.y(), 0, 1, mods);
    R.settle(.2);
  };
  auto same = [](double a, double b) { return std::fabs(a - b) < 1e-5; };
  auto undo = [&] { R.A->undo(); R.settle(.1); };
  auto song = [&] { return fm::json::toText(R.S->value()); };
  const std::string was = song();

  // notes: both ways, the clip where it was
  drag(at(2, 2.5), 1, kSlip);
  const song::Clip* c = R.clip("m1");
  check(c->start == 0 && same(c->len, 4) && same(c->off, -1) && R.S->clipNotes("m1").size() == 6, "Shift+Alt-drag on a MIDI clip: its notes play a beat later, the clip stays (" + std::to_string(c->off) + ")");
  check(R.S->history().undoSteps().back().label == "Slip clips", "the step is called Slip clips");
  check(R.A->sel == std::set<std::string>{"m1"}, "the slipped clip is the selected one");
  R.shot("slip_midi");
  drag(at(2, 2.5), -2, kSlip);
  check(same(R.clip("m1")->off, 1) && !R.A->pianoRoll()->isOpen(), "and back past where it was; a second quick drag opens nothing");
  undo();
  undo();
  check(song() == was, "one undo step each");
  drag(at(2, 2.5), 1.13, kSlip);
  const double snapped = R.clip("m1")->off;
  undo();
  drag(at(2, 2.5), 1.13, kSlip | kPrimary);
  check(same(snapped, -1) && std::fabs(R.clip("m1")->off + 1.13) < .03, "in grid steps, with Cmd / Ctrl freely");
  undo();
  drag(at(2, 3.95), -1, kSlip);
  check(same(R.clip("m1")->off, 1) && same(R.clip("m1")->len, 4), "on the clip's edge it slips too");
  undo();
  R.A->select({"m1", "m2"}, false);
  drag(at(2, 2.5), -1, kSlip);
  check(same(R.clip("m1")->off, 1) && same(R.clip("m2")->off, 1) && R.A->sel.size() == 2, "all selected clips slip together");
  undo();
  check(song() == was, "in one undo step");

  // audio: within its recording
  R.A->select({}, false);
  drag(at(0, 9.5), 1, kSlip);
  check(same(R.clip("c3")->off, 1) && R.clip("c3")->start == 8 && same(R.clip("c3")->len, 4), "an audio clip slips");
  drag(at(0, 9.5), 6, kSlip);
  check(same(R.clip("c3")->off, 0), "not past the start of its recording");
  drag(at(0, 9.5), -9, kSlip);
  check(same(R.clip("c3")->off, 4), "nor past its end");
  while (song() != was && R.S->canUndo()) undo();
  drag(at(1, 2.5), 1, kSlip);
  check(song() == was, "a clip that plays its whole recording has no room");

  // a time range: only that part, on every track in it
  auto range = [&](double a, double b, int t0, int t1) {
    ui::ArrangeScreen::Range r;
    r.a = a; r.b = b;
    r.top = R.S->tracks[(size_t)t0].id + "|";
    r.bottom = R.S->tracks[(size_t)t1].id + "|";
    R.A->setRange(r);
    R.settle(.1);
  };
  auto piece = [&](int t, double start) -> const song::Clip* {
    for (const song::Clip& k : R.S->tracks[(size_t)t].clips) if (same(k.start, start)) return &k;
    return nullptr;
  };
  range(2, 4, 1, 2);
  drag(at(1, 3), 1, kSlip);
  const song::Clip *a0 = piece(1, 0), *a1 = piece(1, 2), *a2 = piece(1, 4), *n1 = piece(2, 2);
  check(a0 && a1 && a2 && n1 && same(a0->off, 0) && same(a1->off, 1) && same(a1->len, 2) && same(a2->off, 4) && same(n1->off, 1), "with a time range only the part in it slips, audio and MIDI, and the rest stays");
  R.shot("slip_range");
  undo();
  check(song() == was, "the cuts and the slip are one undo step");
  range(2, 4, 1, 1);
  drag(at(1, 3), .1, kSlip);
  check(song() == was, "a range that does not slip is not cut either");
  R.A->setRange({});

  // repeats go together; Shift+Cmd / Ctrl makes linked copies now
  song::Song::Repeats r;
  R.S->openRepeats("m1", r);
  R.S->layRepeats(r, 0, 8, false);
  R.A->edited(true);
  R.A->select({}, false);
  drag(at(2, 2.5), 1, kSlip);
  const auto ch = R.S->chainOf("m1");
  check(ch.size() == 2 && same(R.clip(ch[0])->off, -1) && same(R.clip(ch[1])->off, -1), "a repeated clip slips in all its repeats");
  while (song() != was && R.S->canUndo()) undo();
  R.A->edited(true);
  R.A->select({}, false);
  drag(at(2, 9.5), 8, kShift | kPrimary);
  const std::string link = R.val("m2").get("link").isStr() ? std::string(R.val("m2").get("link").str()) : "";
  check(!link.empty() && R.S->tracks[2].clips.size() == 3, "Shift+Cmd / Ctrl-drag makes a linked copy");
}

#include "timing_checks.h"
// automation goes with the clips, tied and locked clips, rotating (24 Dec 2026, numbers 1, 9, 24 and 16 of the advanced gestures)
void testMoves(Rig& R) {
  auto start = [&] {
    R.fresh();
    R.A->view().ppb = 40;
    R.A->view().x0 = 0;
    R.A->viewChanged();
    R.A->select({}, false);
    R.settle();
  };
  auto at = [&](int t, double beat) {
    const SkRect w = R.A->timeline()->winRect();
    return SkPoint{w.left() + (float)((beat - R.A->view().x0) * R.A->view().ppb), w.top() + R.A->rowTop(t) - R.A->view().y0 + R.A->rowHeight(t) * .6f};
  };
  std::function<void()> held;  // looks at the song while the button is down
  auto drag = [&](SkPoint p, SkPoint q, uint32_t mods) {
    R.at(PointerEvent::Move, p.x(), p.y(), 0, 0, mods);
    R.at(PointerEvent::Down, p.x(), p.y(), 0, 1, mods);
    for (float k : {.3f, 1.4f, .8f, 1.f}) { R.at(PointerEvent::Move, p.x() + (q.x() - p.x()) * k, k == 1.f ? q.y() : p.y(), 0, 0, mods); R.frame(); }
    if (held) held();
    R.at(PointerEvent::Up, q.x(), q.y(), 0, 1, mods);
    R.settle(.2);
  };
  auto same = [](double a, double b) { return std::fabs(a - b) < 1e-3; };
  auto song = [&] { return fm::json::toText(R.S->value()); };
  auto undo = [&] { R.A->undo(); R.settle(.1); };
  auto steps = [&] { return R.S->history().undoSteps().size(); };
  auto points = [&](const std::string& pid, const std::vector<std::pair<double, double>>& ps) {
    std::vector<song::Pt> v;
    for (auto [b, x] : ps) { song::Pt q; q.b = b; q.v = x; v.push_back(q); }
    fm::Tx t = R.S->store().begin("lane");
    Value PA = R.S->value().get("pauto").isObj() ? R.S->value().get("pauto") : fm::emptyObj();
    t.set({fm::Seg::key(fm::key("pauto"))}, fm::objWith(PA, fm::key(pid), song::pointsValue(v)));
    t.commit();
  };
  auto lane = [&](const std::string& pid, double b) { const auto it = R.S->pauto.find(pid); return it == R.S->pauto.end() || it->second.empty() ? -1. : song::ptsAt(it->second, b, 0); };
  auto dots = [&](const std::string& pid) { const auto it = R.S->pauto.find(pid); return it == R.S->pauto.end() ? size_t(0) : it->second.size(); };

  // ---- 1: automation under the clip
  start();
  const std::string vol = "t:t1:vol";
  points(vol, {{0, .5}, {7, .5}, {9, .2}, {11, .9}, {13, .5}, {30, .5}});  // a dip and a peak under c3 (8 to 12)
  R.S->showLane(0, "p:" + vol, true);
  R.A->edited(true);
  R.settle();
  const std::string was = song();
  const double inside = lane(vol, 10), front = lane(vol, 8.5);
  drag(at(0, 9.5), at(0, 17.5), 0);
  check(R.clip("c3")->start == 16 && same(lane(vol, 18), inside) && same(lane(vol, 16.5), front) && same(lane(vol, 17), .2) && same(lane(vol, 19), .9), "a moved clip takes the automation under it along");
  check(same(lane(vol, 4), .5) && same(lane(vol, 25), .5) && lane(vol, 9) > .3 && lane(vol, 11) < .75, "where it was the line runs straight, elsewhere nothing changed (" + std::to_string(lane(vol, 9)) + ", " + std::to_string(lane(vol, 11)) + ")");
  R.shot("moves_automation");
  undo();
  check(song() == was, "in one undo step");
  held = [&] { check(R.clip("c3")->start == 8 && dots(vol) == 6 && same(lane(vol, 9), .2), "dragged away and back in one go: the lane is as it was"); };
  {
    const SkPoint p = at(0, 9.5);
    R.at(PointerEvent::Move, p.x(), p.y());
    R.at(PointerEvent::Down, p.x(), p.y(), 0, 1);
    for (float d : {100.f, 400.f, 700.f, 20.f, 0.f}) { R.at(PointerEvent::Move, p.x() + d, p.y()); R.frame(); }
    held();
    held = nullptr;
    R.at(PointerEvent::Up, p.x(), p.y(), 0, 1);
    R.settle(.2);
  }
  while (song() != was && R.S->canUndo()) undo();
  drag(at(0, 9.5), at(0, 17.5), kShift);
  check(R.S->tracks[0].clips.size() == 3 && same(lane(vol, 9), .2) && same(lane(vol, 11), .9) && same(lane(vol, 17), .2) && same(lane(vol, 19), .9), "a Shift-drag copies it with the clip");
  undo();
  drag(at(0, 9.5), at(1, 25.5), 0);
  check(R.clip("c3")->start == 24 && dots("t:t2:vol") > 1 && same(lane("t:t2:vol", 25), .2) && same(lane("t:t2:vol", 27), .9) && std::fabs(lane("t:t2:vol", 10) - song::findKnob(R.S->value().get("tracks"), "t:t2:vol").base()) < .01,
        "onto another track: its volume there, and the track's own level around it");
  check(std::any_of(R.S->tracks[1].lanes.begin(), R.S->tracks[1].lanes.end(), [](auto& l) { return l.key == "p:t:t2:vol"; }), "the lane is shown there, as it was at home");
  undo();
  check(song() == was, "one undo step brings all of it back");
  R.A->select({"c3"}, false);
  R.A->duplicateSelection();
  check(same(lane(vol, 13), .2) && same(lane(vol, 15), .9), "Duplicate takes it along");
  undo();
  R.A->setTool(ui::ArrangeScreen::Tool::Pencil);
  drag(at(0, 9.5), at(0, 19), 0);  // the hand goes further on the way and comes back
  check(R.S->tracks[0].clips.size() == 4 && same(lane(vol, 9), .2) && same(lane(vol, 13), .2) && same(lane(vol, 15), .9) && same(lane(vol, 17), .2) && same(lane(vol, 19), .9) && same(lane(vol, 25), .5), "copies painted with the Pencil bring it along, and nothing stays where the hand turned back");
  R.shot("moves_painted_automation");
  undo();
  check(song() == was, "painted copies: one undo step");
  held = [&] { check(R.S->tracks[0].clips.size() == 2 && dots(vol) == 6 && same(lane(vol, 15), lane(vol, 14) + (lane(vol, 16) - lane(vol, 14)) / 2), "painted and back on the clip: the lane is as it was"); };
  drag(at(0, 9.5), at(0, 10), 0);
  {
    const SkPoint p = at(0, 9.5);
    R.at(PointerEvent::Move, p.x(), p.y());
    R.at(PointerEvent::Down, p.x(), p.y(), 0, 1);
    for (float d : {300.f, 600.f, 0.f}) { R.at(PointerEvent::Move, p.x() + d, p.y()); R.frame(); }
    held();
    R.at(PointerEvent::Up, p.x(), p.y(), 0, 1);
    R.settle(.2);
  }
  held = nullptr;
  while (song() != was && R.S->canUndo()) undo();
  R.S->setAutoStays(true);
  drag(at(0, 9.5), at(0, 15), 0);
  check(R.S->tracks[0].clips.size() == 3 && dots(vol) == 6, "locked to the song it stays in place, painted copies too");
  R.A->setTool(ui::ArrangeScreen::Tool::Pointer);
  while (song() != was && R.S->canUndo()) undo();
  R.A->select({"c3"}, false);
  R.A->copySelection(true);
  check(!R.clip("c3") && lane(vol, 9) > .3, "Cut takes it out");
  R.A->locate(20);
  R.A->paste();
  R.settle();
  check(R.S->tracks[0].clips.size() == 2 && same(lane(vol, 21), .2) && same(lane(vol, 23), .9), "Paste puts it back");
  while (song() != was && R.S->canUndo()) undo();
  R.A->dragMode = 3;  // Shuffle: the clips that are pushed along take theirs too
  drag(at(0, 3), at(0, 11), 0);
  {
    const double s = R.clip("c3")->start;
    check(same(lane(vol, s + 1), .2) && same(lane(vol, s + 3), .9), "Shuffle: a clip that is pushed along keeps its automation (" + std::to_string(s) + ")");
  }
  R.A->dragMode = 0;
  while (song() != was && R.S->canUndo()) undo();
  R.app->frame().cmds.run("auto.stay");
  R.settle();
  drag(at(0, 9.5), at(0, 17.5), 0);
  check(R.S->autoStays() && R.clip("c3")->start == 16 && same(lane(vol, 9), .2) && same(lane(vol, 17), .5) && dots(vol) == 6, "locked to the song it stays in place");
  undo();
  undo();
  check(song() == was && !R.S->autoStays(), "the switch is a step of its own");
  // a device's lane cannot go to another track
  {
    const std::string pid = [&] { for (auto& k : song::knobsOf(R.S->value().get("tracks"), 2)) if (k.kind == song::Knob::Inst) return k.pid; return std::string(); }();
    points(pid, {{0, .5}, {9, .1}, {11, .8}, {20, .5}});
    R.A->edited(true);
    const std::string t = R.S->clipsToNewTrack({"m2"}, 3, false);
    check(!t.empty() && R.S->lanesLeft() == 1 && same(lane(pid, 9), .1), "a device's automation stays with its device, and Fortuan can say so");
    undo();
  }

  // ---- 9: tied clips
  start();
  const std::string plain = song();
  R.A->select({"c3", "m2"}, false);
  R.app->frame().cmds.run("clip.tie");
  R.settle();
  check(R.clip("c3")->tied && R.clip("m2")->tied && !R.clip("c1")->tied, "Tie: the two clips belong together");
  R.clickAt(at(0, 2).x(), at(0, 2).y());
  R.settle(.6);
  R.clickAt(at(0, 9.5).x(), at(0, 9.5).y());
  R.settle(.6);
  check(R.A->sel == std::set<std::string>{"c3", "m2"}, "a click on one selects both");
  R.shot("moves_tied");
  drag(at(0, 9.5), at(0, 13.5), 0);
  check(R.clip("c3")->start == 12 && R.clip("m2")->start == 12, "and they move together");
  undo();
  drag(at(0, 9.5), at(0, 17.5), kShift);
  {
    std::string a, b;
    for (const song::Clip& k : R.S->tracks[0].clips) if (k.id != "c1" && k.id != "c3") a = k.tie;
    for (const song::Clip& k : R.S->tracks[2].clips) if (k.id != "m1" && k.id != "m2") b = k.tie;
    check(!a.empty() && a == b && a != R.clip("c3")->tie && R.clip("c3")->tie == R.clip("m2")->tie, "a copy is a group of its own");
  }
  undo();
  R.A->select({"m2"}, false);
  R.A->deleteSelection();
  check(!R.clip("c3") && !R.clip("m2"), "Delete takes both");
  undo();
  check(R.S->tieClips({"c1", "c3"}) && R.S->tiedTo("c1").size() == 3, "a third clip joins the group");
  undo();
  R.A->select({"c3"}, false);
  R.A->tieSelection();
  check(!R.clip("c3")->tied && song() == plain, "Tie again: untied, nothing left of it");

  // ---- 24: locked clips
  start();
  R.A->select({"c3"}, false);
  R.app->frame().cmds.run("clip.lock");
  R.settle();
  check(R.clip("c3")->held && !R.clip("c1")->held, "Lock");
  R.shot("moves_locked");
  const std::string locked = song();
  drag(at(0, 9.5), at(0, 17.5), 0);
  drag({at(0, 12).x() - 2, at(0, 12).y() + 14}, {at(0, 10).x(), at(0, 12).y() + 14}, 0);
  drag(at(0, 9.5), at(0, 10.5), kShift | kAlt);
  check(song() == locked, "a drag on it, its edge or what is in it changes nothing");
  R.A->select({"c3"}, false);
  R.A->deleteSelection();
  R.S->splitClips({"c3"}, 10);
  R.S->setClipGain("c3", 6);
  R.S->setFades("c3", 1, 1, false);
  R.S->cropClips({"c3"}, 9, 10);
  R.S->doubleClip("c3");
  R.A->copySelection(true);
  check(song() == locked, "nor do Delete, Cut, Split, Crop, gain, fades and Double");
  {
    song::RangeSel r;
    r.a = 7; r.b = 10; r.tracks = {0};
    R.S->clearRange(r);
    check(same(R.clip("c3")->start, 8) && same(R.clip("c3")->len, 4) && same(R.clip("c1")->len, 7), "a deleted time range goes around it");
    undo();
    check(!R.S->rippleRange(r, 20), "a range that would push it is not moved");
    r.b = 13; r.tracks = {0, 2};
    R.S->splitRange(r);
    song::RangeStretch s;
    check(R.S->openRangeStretch(r, s) && R.S->stretchRange(s, 1.5, false, false) && same(R.clip("c3")->start, 8) && same(R.clip("c3")->len, 4) && R.S->tracks[0].clips.size() == 3 && same(R.clip("m2")->len, 6), "a stretched range leaves it as it is and stretches the rest");
    while (song() != locked && R.S->canUndo()) undo();
    check(R.S->moveRanges({r}, 16, 0, false) && same(R.clip("c3")->start, 8) && R.clip("m2")->start == 24, "a moved range leaves it where it is");
    undo();
    song::Song::Chop ch;
    check(!R.S->openChop({"c3"}, ch) && song() == locked, "it can't be chopped");
    song::Song::Copies cp;
    check(R.S->openCopies("c3", cp) && R.S->layCopies(cp, 1, false) && cp.ids.size() == 1 && !R.clip(cp.ids[0])->held, "a painted copy of it is open");
    undo();
  }
  R.A->dragMode = 1;
  drag(at(0, 3), at(0, 9), 0);
  check(same(R.clip("c3")->len, 4) && same(R.clip("c3")->start, 8), "No overlap doesn't cut it");
  R.A->dragMode = 0;
  while (song() != locked && R.S->canUndo()) undo();
  R.A->select({}, false);
  drag(at(0, 9.5), at(0, 17.5), kShift);
  {
    const song::Clip* n = nullptr;
    for (const song::Clip& k : R.S->tracks[0].clips) if (k.id != "c1" && k.id != "c3") n = &k;
    check(n && n->start == 16 && !n->held && R.clip("c3")->start == 8 && R.clip("c3")->held && n && R.A->sel == std::set<std::string>{n->id}, "Shift-drag takes an open copy out of it");
  }
  undo();
  R.S->tieClips({"c3", "m2"});
  check(R.clip("m2")->held, "a clip tied to a locked one is held too");
  undo();
  {  // saved and opened again
    std::string err;
    R.S->tieClips({"c1", "m2"});
    R.S->setAutoStays(true);
    const std::string file = gOut + "/moves.421";
    check(R.S->save(file, err), "saved " + err);
    song::Song o;
    int a, b;
    check(o.open(file, err) && o.held("c3") && o.findClip("m2", a, b) && o.tracks[(size_t)a].clips[(size_t)b].tied && o.autoStays(), "a saved song opens with its ties, locks and the switch " + err);
  }
  R.A->select({"c3"}, false);
  R.A->lockSelection();
  check(!R.clip("c3")->held, "Lock again: open");

  // ---- 16: rotate
  start();
  constexpr uint32_t kTurn = kShift | kAlt | kPrimary;
  const std::string before = song();
  size_t n0 = steps();
  drag(at(2, 2.5), at(2, 3.5), kTurn);
  {
    const auto ns = R.S->clipNotes("m1");
    int one = 0, three = 0;
    for (auto& n : ns) { one += same(n.s, 1); three += same(n.s, 3.05); }
    check(ns.size() == 6 && one == 3 && three == 3 && same(R.clip("m1")->off, 0) && same(R.clip("m1")->len, 4) && steps() == n0 + 1, "Shift+Alt+Cmd-drag rotates the notes, the clip stays");
  }
  undo();
  drag(at(2, 1.5), at(2, 3.5), kTurn);
  {
    int zero = 0, two = 0;
    for (auto& n : R.S->clipNotes("m1")) { zero += same(n.s, .05); two += same(n.s, 2); }
    check(zero == 3 && two == 3, "what leaves at the end comes back at the start");
  }
  undo();
  check(song() == before, "one undo step");
  auto wave = [&](const std::string& id) {  // what the clip plays, unwarped: 24000 samples a beat
    files::Pcm p;
    std::string err;
    const song::Clip* k = R.clip(id);
    std::vector<float> o;
    if (!files::readAudio(R.S->wavPath(k->buf), p, err)) return o;
    const size_t a = (size_t)std::lround(k->off * 24000), n = (size_t)std::lround(k->len * 24000);
    for (size_t i = a; i < a + n && i < p.L.size(); ++i) o.push_back(p.L[i]);
    return o;
  };
  auto apart = [](const std::vector<float>& a, size_t i, const std::vector<float>& b, size_t j, size_t n) {
    double d = 0;
    if (i + n > a.size() || j + n > b.size()) return 9.;
    for (size_t q = 0; q < n; ++q) d = std::max(d, (double)std::fabs(a[i + q] - b[j + q]));
    return d;
  };
  const std::vector<float> w0 = wave("c2");
  held = [&] { R.shot("moves_rotate_audio"); };
  n0 = steps();
  drag(at(1, 4.5), at(1, 6.5), kTurn);
  held = nullptr;
  std::vector<float> w1 = wave("c2");
  check(w1.size() == w0.size() && apart(w1, 0, w0, 144000, 47000) < 1e-3 && apart(w1, 48300, w0, 300, 143000) < 1e-3 && R.clip("c2")->start == 0 && R.clip("c2")->len == 8 && steps() == n0 + 1,
        "a recording rotates by two beats: its end plays first, the rest after it (" + std::to_string(apart(w1, 0, w0, 144000, 47000)) + ")");
  R.shot("moves_rotated_audio");
  undo();
  check(song() == before, "one undo step for audio too");
  // warped: the markers go along
  {
    std::vector<song::WarpPt> w = {{0, 0}, {1, 3}, {4, 8}};
    R.S->setWarp("c2", true, &w, false);
    R.A->edited(true);
    R.A->select({"c2"}, false);
    song::Song::Turn t;
    R.S->openTurn({"c2"}, t);
    R.A->turnClips(t, 2, steps());
    const auto& m = R.clip("c2")->warp;
    // beat 6 was second 2.8: seconds 2.8 to 4 come first (beats 0 to 2), then 0 to 2.8
    check(m.size() == 4 && same(m[0].b, 0) && same(m[1].b, 2) && same(m[1].s, 1.2) && same(m[2].b, 5) && same(m[2].s, 2.2) && same(m[3].b, 8) && same(m[3].s, 4), "a warped recording keeps its timing: the markers go round with it");
    while (song() != before && R.S->canUndo()) undo();
  }
  // repeats turn alike, and the commands
  {
    song::Song::Repeats r;
    R.S->openRepeats("c3", r);
    R.S->layRepeats(r, 8, 16, false);
    R.A->edited(true);
    R.A->select({"c3"}, false);
    R.app->frame().cmds.run("clip.rotateLater");
    R.settle();
    const auto ch = R.S->chainOf("c3");
    check(ch.size() == 2 && R.clip(ch[0])->buf == R.clip(ch[1])->buf && R.clip(ch[0])->buf != "b1" && same(R.clip(ch[1])->off, R.clip(ch[0])->off) && R.S->history().undoSteps().back().label == "Rotate clips", "Rotate later by a step: every repeat of the clip, one new recording");
    while (song() != before && R.S->canUndo()) undo();
  }
  // the menu has them
  R.A->select({"c3", "c1"}, false);
  R.A->clipMenu("c3", {500, 300});
  R.settle();
  check(R.findTop("Tie the clips together") && R.findTop("Lock") && R.findTop("Rotate what is in it") && R.findTop("Lock automation to the song"), "the clip's menu has all of them");
  R.shot("moves_menu");
  R.closeAll();

  // ---- 2: one drag for all selected clips
  start();
  auto rect = [&](const std::string& id) { int t = 0, i = 0; R.S->findClip(id, t, i); return R.A->timeline()->clipWinRect(t, i); };
  auto len = [&](const char* id) { return R.clip(id)->len; };
  const std::string fresh = song();
  auto back = [&](const std::string& what) { undo(); check(song() == fresh, what + ": one undo step"); };
  auto edge = [&](const char* id, bool right) { const SkRect r = rect(id); return SkPoint{right ? r.right() - 2 : r.left() + 2, r.bottom() - 8}; };
  const float beat = 40;
  R.A->select({"c3", "m2"}, false);
  SkPoint q = edge("c3", true);
  R.at(PointerEvent::Move, q.x(), q.y());
  check(R.A->timeline()->hintAt({q.x() - R.A->timeline()->winRect().left(), q.y() - R.A->timeline()->winRect().top()}).find("all selected clips") != std::string::npos, "the hint says the edge counts for all selected clips");
  drag(q, {q.x() + 1 * beat, q.y()}, 0);
  check(same(len("c3"), 5) && same(len("m2"), 5), "the right edge of both clips moves by a beat");
  back("both edges");
  R.A->select({"c3", "m2"}, false);
  drag(q, {q.x() + 4 * beat, q.y()}, 0);
  check(same(len("c3"), 6) && same(len("m2"), 8), "each stops at its own limit: the recording ends after 6 beats, the notes go on (" + std::to_string(len("c3")) + ", " + std::to_string(len("m2")) + ")");
  back("the limits");
  R.A->select({"c3", "m2"}, false);
  q = edge("m2", false);
  drag(q, {q.x() - 4 * beat, q.y()}, 0);
  check(same(R.clip("c3")->start, 6) && same(len("c3"), 6) && same(R.clip("c3")->off, 0) && same(R.clip("m2")->start, 4) && same(len("m2"), 8), "the left edge too: the audio stops where its recording begins, its end stays");
  back("the left edges");
  R.A->select({"c3"}, false);
  q = edge("c3", true);
  R.A->select({"m2"}, false);
  drag(q, {q.x() + 1 * beat, q.y()}, 0);
  check(same(len("c3"), 5) && same(len("m2"), 4), "a clip outside the selection changes alone");
  undo();
  R.A->select({"c3", "c4", "m2"}, false);
  q = {rect("c4").left() + 20, rect("c4").top() + 22};
  drag(q, {q.x() + 2 * beat, q.y()}, 0);
  check(std::fabs(R.clip("c4")->fi - 2) < .05 && same(R.clip("c3")->fi, R.clip("c4")->fi) && R.val("m2").get("fi").num() == 0, "a fade in on both audio clips, none on the notes (" + std::to_string(R.clip("c4")->fi) + ")");
  R.shot("moves_group_fade");
  q = {rect("c4").left() + float(R.clip("c4")->fi * beat / 2), 0};
  {
    const SkRect r = rect("c4");
    q.fY = r.bottom() - .5f * (r.height() - 16);
    drag(q, {q.x(), q.y() - 22}, 0);
    check(R.clip("c4")->fic > .3 && same(R.clip("c3")->fic, R.clip("c4")->fic), "and the same bend (" + std::to_string(R.clip("c4")->fic) + ", " + std::to_string(R.clip("c3")->fic) + ")");
  }
  undo();
  back("the fades");
  R.S->setClipGain("c3", 4);
  R.A->edited(true);
  R.A->select({"c3", "c4"}, false);
  {
    const SkRect r = rect("c4");
    const float y = ui::ArrTimeline::gainY(r, 0);
    drag({r.centerX(), y}, {r.centerX(), ui::ArrTimeline::gainY(r, 5)}, 0);
    const double g = R.clip("c4")->gain;
    check(g > 3.5 && same(R.clip("c3")->gain, 6), "gain: both louder, one stops at its top (" + std::to_string(g) + ", " + std::to_string(R.clip("c3")->gain) + ")");
    undo();
    drag({r.centerX(), y}, {r.centerX(), ui::ArrTimeline::gainY(r, -6)}, 0);
    check(R.clip("c4")->gain < -5 && std::fabs(R.clip("c3")->gain - R.clip("c4")->gain - 4) < .02, "the difference between them stays");
    undo();
  }
  back("the gain");
  {  // a repeated clip in the selection counts as one
    song::Song::Repeats r;
    R.S->openRepeats("m2", r);
    R.S->layRepeats(r, 8, 16, false);
    R.A->edited(true);
    R.A->select({"c3", "m2"}, false);
    q = edge("c3", true);
    drag(q, {q.x() + 2 * beat, q.y()}, 0);
    const auto ch = R.S->chainOf("m2");
    check(same(len("c3"), 6) && ch.size() == 2 && same(R.clip(ch[0])->len, 5) && same(R.clip(ch[1])->start + R.clip(ch[1])->len, 18), "a repeated clip counts as one: its end moves by the same two beats");
    undo();
    undo();
    check(song() == fresh, "undone");
  }

  // ---- 8: a crossfade pulled over the border
  R.S->setClipEdges("c1", 0, 6, false);
  R.S->moveClips({{"c3", 6, 0}}, false, false);
  R.A->edited(true);
  R.A->select({}, false);
  R.settle();
  const std::string touch = song();
  auto over = [&] { return R.clip("c1")->start + len("c1") - R.clip("c3")->start; };
  q = {rect("c1").right(), rect("c1").top() + 20};
  R.at(PointerEvent::Move, q.x(), q.y());
  R.shot("moves_border");
  drag(q, {q.x() + beat, q.y()}, 0);
  check(same(len("c1"), 7) && same(R.clip("c3")->start, 5) && same(R.clip("c3")->off, 1) && same(len("c3"), 5) && same(R.clip("c1")->fo, 2) && same(R.clip("c3")->fi, 2) && same(R.clip("c1")->foc, .5) && same(R.clip("c3")->fic, .5),
        "pulled a beat to the side: both clips play a beat past the border and blend over two (" + std::to_string(len("c1")) + ", " + std::to_string(R.clip("c3")->start) + ")");
  R.at(PointerEvent::Move, rect("c3").left() + 20, rect("c3").bottom() - 8);
  R.shot("moves_crossfade");
  const std::string blended = song();
  auto on = [&](double b) { return SkPoint{R.A->timeline()->winRect().left() + (float)b * beat, rect("c1").bottom() - 8}; };
  drag(on(5.6), on(4.6), 0);
  check(same(over(), 2) && same(R.clip("c3")->start, 4) && same(R.clip("c3")->off, 0) && same(len("c3"), 6), "its middle moves the blend, as long as before");
  undo();
  drag(on(5.6), on(2.6), 0);
  check(same(over(), 2) && same(R.clip("c3")->start, 4), "it stops where the second recording begins");
  undo();
  drag(on(7), on(6.5), 0);
  check(same(over(), 1) && same(R.clip("c1")->fo, 1) && same(R.clip("c3")->start, 5.5), "an end makes it shorter on both sides");
  undo();
  check(song() == blended, "one undo step each");
  {
    const SkRect r = rect("c3");
    const SkPoint m{on(6).x(), r.bottom() - float(clipfx::fadeShape(.5, .5, false)) * (r.height() - 16)};
    drag(m, {m.x(), m.y() + 22}, 0);
    check(R.clip("c1")->foc < .2 && same(R.clip("c1")->foc, R.clip("c3")->fic) && same(over(), 2), "its dot bends both fades (" + std::to_string(R.clip("c1")->foc) + ")");
    undo();
  }
  drag(on(5), on(6.5), 0);
  check(same(over(), 0) && R.clip("c1")->fo == 0 && R.clip("c3")->fi == 0 && song() == touch, "pulled together: the border as it was, no trace of the crossfade");
  undo();
  undo();
  check(song() == touch, "undone");
  // a double-click takes it away
  q = {rect("c1").right(), rect("c1").top() + 20};
  drag(q, {q.x() + beat, q.y()}, 0);
  R.settle(.6);
  q = on(5);
  for (int n : {1, 2}) { R.at(PointerEvent::Move, q.x(), q.y()); R.at(PointerEvent::Down, q.x(), q.y(), 0, n); R.at(PointerEvent::Up, q.x(), q.y(), 0, n); }
  R.settle(.2);
  check(same(over(), 0) && same(len("c1"), 6), "a double-click on its end: no crossfade");
  while (song() != fresh && R.S->canUndo()) undo();
  // no sound past the border: c1 plays its whole recording, c3 starts at its beginning
  R.S->setClipEdges("c3", 6, 6, false);
  R.S->moveClips({{"c3", 8, 0}}, false, false);
  R.A->edited(true);
  R.settle();
  const std::string full = song();
  q = {rect("c1").right(), rect("c1").top() + 20};
  drag(q, {q.x() + beat, q.y()}, 0);
  check(song() == full, "without sound past the border nothing changes");
  R.shot("moves_no_sound");
}

// several time ranges at once, a range stretched by its edge, the takes stepped through inside a range
void testRanges(Rig& R) {
  R.fresh();
  R.S->setPoints(2, "p:t:t3:vol", "", {{0, .2}, {8, .6}, {16, .6}}, false, "Automation");
  R.A->edited(true);
  R.A->view().ppb = 40;
  R.A->view().x0 = 0;
  R.A->viewChanged();
  R.settle();
  using Tool = ui::ArrangeScreen::Tool;
  auto at = [&](int t, double beat) {
    const SkRect w = R.A->timeline()->winRect();
    return SkPoint{w.left() + (float)((beat - R.A->view().x0) * R.A->view().ppb), w.top() + R.A->rowTop(t) - R.A->view().y0 + R.A->rowHeight(t) * .6f};
  };
  auto drag = [&](SkPoint p, SkPoint q, uint32_t mods = 0, int button = 0, bool drop = true) {
    R.at(PointerEvent::Move, p.x(), p.y(), 0, 0, mods);
    R.at(PointerEvent::Down, p.x(), p.y(), button, 1, mods);
    for (float k : {.3f, .8f, 1.f}) { R.at(PointerEvent::Move, p.x() + (q.x() - p.x()) * k, p.y() + (q.y() - p.y()) * k, button, 0, mods); R.frame(); }
    if (drop) R.at(PointerEvent::Up, q.x(), q.y(), button, 1, mods);
    R.settle(.1);
  };
  auto same = [](double a, double b) { return std::fabs(a - b) < 1e-5; };
  auto undo = [&] { R.A->undo(); R.settle(.1); };
  auto song = [&] { return fm::json::toText(R.S->value()); };
  auto piece = [&](int t, double start) -> const song::Clip* {
    for (const song::Clip& k : R.S->tracks[(size_t)t].clips) if (same(k.start, start)) return &k;
    return nullptr;
  };
  auto has = [&](int t, double start, double len, double off) {
    for (const song::Clip& k : R.S->tracks[(size_t)t].clips) if (same(k.start, start) && same(k.len, len) && same(k.off, off)) return true;
    return false;
  };
  auto key = [&](Key q, uint32_t mods = 0) { KeyEvent k; k.down = true; k.key = q; k.mods = mods; R.app->key(k); R.settle(.1); };
  auto count = [&](int t) { return R.S->tracks[(size_t)t].clips.size(); };
  const std::string was = song();

  // ---- drawn one beside the other
  R.A->setTool(Tool::Marquee);
  drag(at(1, 2), at(1, 4));
  check(R.A->range.on() && R.A->more.empty() && same(R.A->range.a, 2) && same(R.A->range.b, 4), "a range on the second track");
  drag(at(2, 9), at(2, 10), kShift);
  check(R.A->more.size() == 1 && same(R.A->range.a, 9) && R.A->rangeRows().front().track == 2 && same(R.A->more[0].a, 2), "Shift draws a second one, on its own track");
  drag(at(0, 5), at(0, 6), kShift);
  check(R.A->ranges().size() == 3, "and a third");
  R.shot("ranges_three");
  const SkPoint empty = at(1, 22);
  R.at(PointerEvent::Down, empty.x(), empty.y(), 0, 1, kShift);
  R.at(PointerEvent::Up, empty.x(), empty.y(), 0, 1, kShift);
  check(R.A->ranges().size() == 3, "a Shift-click beside them keeps them");
  key(Key::Delete);
  const song::Clip *l = piece(1, 0), *r = piece(1, 4);
  check(l && r && same(l->len, 2) && same(r->len, 4) && piece(2, 8) && same(piece(2, 8)->len, 1) && piece(2, 10) && piece(0, 0) && same(piece(0, 0)->len, 5) && piece(0, 6), "Delete empties all three");
  undo();
  check(song() == was, "in one undo step");
  R.app->frame().cmds.run("range.mute");
  check(piece(1, 2) && piece(1, 2)->mute && piece(2, 9) && piece(2, 9)->mute && piece(0, 5) && piece(0, 5)->mute && !piece(0, 0)->mute, "Mute mutes the parts in all of them");
  undo();
  R.app->frame().cmds.run("range.split");
  check(count(0) == 4 && count(1) == 4 && count(2) == 4, "Split cuts at all their edges");
  undo();
  check(song() == was, "one step each");
  // moved together: grabbed by the first one drawn
  drag(at(1, 3), at(1, 5));
  check(R.A->ranges().size() == 3 && same(R.A->range.a, 4) && R.A->rangeRows().front().track == 1, "a press in another range takes hold of that one");
  check(!piece(1, 2) && has(1, 4, 2, 2) && has(2, 11, 1, 1) && has(0, 7, 1, 5), "dragging one moves what is in all of them");
  undo();
  check(song() == was, "in one undo step");
  // copied and pasted as they lie
  R.A->setRange({});
  drag(at(1, 2), at(1, 4));
  drag(at(2, 9), at(2, 10), kShift);
  R.A->copySelection(false);
  check(same(R.A->rangeClipLen(), 8), "copied: from the first one's start to the last one's end");
  R.A->setRange({});
  R.A->locate(24);
  R.A->selectTrack(1);
  R.A->paste();
  check(piece(1, 24) && same(piece(1, 24)->off, 2) && same(piece(1, 24)->len, 2) && piece(2, 31) && same(piece(2, 31)->len, 1), "pasted at the cursor, each on its track and as far apart");
  undo();
  check(song() == was, "in one undo step");
  // on one track, one over the other: that part counts once
  drag(at(1, 1), at(1, 3));
  drag(at(1, 5), at(1, 2), kShift);
  R.A->rangeDuplicate();
  check(has(1, 5, 4, 1), "two that overlap count as one: the copy lies behind both");
  undo();
  drag(at(1, 13), at(1, 14));
  check(R.A->ranges().size() == 1, "drawn without Shift, the others go");
  R.app->frame().cmds.run("range.addNext");
  check(R.A->ranges().size() == 2 && same(R.A->range.a, 14) && same(R.A->range.b, 15), "the command adds one behind it");
  key(Key::Escape);
  check(R.A->ranges().empty(), "Escape takes them all away");
  // with the right button and Shift
  drag(at(1, 2), at(1, 4), kCtrl, 1);
  drag(at(2, 1), at(2, 3), kShift, 1);
  check(R.A->ranges().size() == 2 && same(R.A->range.a, 1), "the right button with Shift adds one too");
  drag(at(2, 9), at(2, 10), kCtrl, 1);
  check(R.A->ranges().size() == 1 && same(R.A->range.a, 9), "with another key it starts over");
  R.A->setRange({});
  check(song() == was, "ranges change nothing in the song");

  // ---- stretched by an edge
  auto range = [&](double a, double b, int t0, int t1) {
    ui::ArrangeScreen::Range q;
    q.a = a; q.b = b;
    q.top = R.S->tracks[(size_t)t0].id + "|";
    q.bottom = R.S->tracks[(size_t)t1].id + "|" + (R.S->tracks[(size_t)t1].lanes.empty() ? "" : R.S->tracks[(size_t)t1].lanes.back().key);
    R.A->setRange(q);
    R.A->box()->setOn(false);
    R.settle(.1);
  };
  auto hands = [&](double a, double b, int t0, int t1) { range(a, b, t0, t1); R.A->box()->setOn(true); R.settle(.1); };  // with its handles
  auto side = [&](double b) { const SkRect r = R.A->rangeRect(), w = R.A->timeline()->winRect(); return SkPoint{at(1, b).x(), w.top() + (r.top() + 20 + r.bottom()) / 2}; };  // the dot in the middle of a side
  hands(2, 4, 1, 2);
  drag(side(4), side(6), 0, 0, false);
  R.shot("range_stretch");
  R.at(PointerEvent::Up, side(6).x(), side(6).y(), 0, 1, 0);
  R.settle(.2);
  const song::Clip *s0 = piece(1, 2), *n0 = piece(2, 2);
  check(same(R.A->range.a, 2) && same(R.A->range.b, 6), "its right side pulled: the range is twice as long");
  check(s0 && same(s0->len, 4) && s0->warpOn && piece(1, 6) && same(piece(1, 6)->off, 6) && same(piece(1, 6)->len, 2) && piece(1, 0) && same(piece(1, 0)->len, 2), "the sound in it is stretched over what comes behind, which is cut there");
  check(n0 && same(n0->len, 4) && R.S->clipNotes(n0->id).size() >= 3 && same(piece(2, 0)->len, 2), "the notes in it too");
  double late = 0;
  for (const auto& n : R.S->clipNotes(n0->id)) late = std::max(late, n.s - n0->off);
  check(std::fabs(late - .1) < 1e-3, "a note 0.05 beats in starts 0.1 beats in (" + std::to_string(late) + ")");
  auto vol = [&](double b) { return song::ptsAt(*R.S->lanePoints(2, "p:t:t3:vol", ""), b, 0); };
  check(std::fabs(vol(2) - .3) < 2e-3 && std::fabs(vol(4) - .35) < 2e-3 && std::fabs(vol(5.99) - .4) < 2e-3 && std::fabs(vol(8) - .6) < 2e-3, "the automation in it goes along, the rest stays");
  check(R.S->history().undoSteps().back().label == "Stretch range", "the step is called Stretch range");
  undo();
  check(song() == was, "the cuts and the stretch are one undo step");
  hands(2, 4, 1, 2);
  drag(side(2), side(3));
  check(same(R.A->range.a, 3) && same(R.A->range.b, 4) && piece(1, 3) && same(piece(1, 3)->len, 1) && !piece(1, 2) && piece(1, 4) && same(piece(1, 4)->off, 4), "the left edge to the right: half as long, its end stays, the room stays empty");
  undo();
  hands(2, 4, 1, 2);
  drag(side(4), side(4.05));
  check(song() == was && same(R.A->range.b, 4), "back where it was: no cuts either");
  hands(2, 4, 1, 1);
  drag(side(4), side(5.6), kShift);
  check(std::fabs(R.A->range.b - 4.16) < .03, "with Shift finer and off the grid");
  undo();
  range(2, 4, 1, 1);
  drag(at(1, 4), at(1, 6));
  check(song() == was && same(R.A->range.b, 6), "without its handles the edge only resizes the range");
  hands(21, 23, 0, 0);
  drag(side(23), side(24));
  check(song() == was, "an empty range has nothing to stretch");
  range(0, 4, 2, 2);
  R.app->frame().cmds.run("range.stretchTwice");
  check(piece(2, 0) && same(piece(2, 0)->len, 8) && same(R.A->range.b, 8) && same(R.S->clipNotes("m1")[3].s, 4.1), "the command makes it twice as long");
  undo();
  check(song() == was, "in one undo step");
  // the first range of several is stretched, the others stay
  range(0, 4, 2, 2);
  R.A->rangeNext();
  R.A->setRange({});

  // ---- takes
  auto take = [&](int pitch) {
    Value n;
    std::string err;
    fm::json::read(R"({"start":32,"len":4,"off":0,"notes":[{"s":0,"l":1,"p":)" + std::to_string(pitch) + R"(,"v":0.8},{"s":2,"l":1,"p":)" + std::to_string(pitch) + R"(,"v":0.8}]})", n, err);
    takes::add(*R.S, 2, {{32, 36, {n}}}, "Record");
  };
  for (int p : {50, 60, 70}) take(p);
  R.A->edited(true);
  R.A->view().x0 = 28;
  R.A->viewChanged();
  R.settle();
  auto heard = [&](double beat) {  // the pitch the track plays there
    for (const song::Clip& c : R.S->tracks[2].clips)
      if (beat >= c.start && beat < c.start + c.len)
        for (const auto& n : R.S->clipNotes(c.id)) if (const double q = c.start + n.s - c.off; beat >= q && beat < q + n.l) return (int)n.p;
    return 0;
  };
  const std::string three = song();
  check(heard(32.5) == 70 && heard(34.5) == 70 && R.S->tracks[2].lanes[0].take >= 0, "three takes, the last one plays");
  range(32, 34, 2, 2);
  key(Key::Down, kPrimary);
  check(heard(32.5) == 60 && heard(34.5) == 70, "Cmd / Ctrl+Down in a range: the lane below plays there, only there");
  R.shot("takes_step");
  key(Key::Down, kPrimary);
  check(heard(32.5) == 50 && heard(34.5) == 70, "once more: the next one");
  key(Key::Down, kPrimary);
  check(heard(32.5) == 70, "after the last lane the first one again");
  key(Key::Up, kPrimary);
  check(heard(32.5) == 50, "Cmd / Ctrl+Up goes back up");
  for (int i = 0; i < 4; ++i) undo();
  check(song() == three, "one undo step each");
  R.A->setRange({});
  R.A->selectTrack(2);
  R.A->locate(33);
  key(Key::Down, kPrimary);
  check(heard(32.5) == 60 && heard(34.5) == 60, "without a range all of the takes at the cursor");
  undo();
  R.A->selectTrack(0);
  key(Key::Down, kPrimary);
  check(song() == three, "a track without takes stays as it is");
}

// versions of a whole track: the numbers in its header, the menu, undo, saving, time edits, copies of the track
void testVersions(Rig& R) {
  R.fresh();
  R.S->setPoints(2, "p:t:t3:vol", "", {{0, .2}, {8, .6}}, false, "Automation");
  R.S->showLane(2, "p:t:t3:vol", true);
  R.A->edited(true);
  R.settle();
  auto T = [&](int t) -> const song::Track& { return R.S->tracks[(size_t)t]; };
  auto undo = [&] { R.A->undo(); R.settle(.1); };
  auto song = [&] { return fm::json::toText(R.S->value()); };
  auto cmd = [&](const char* id) { R.app->frame().cmds.run(id); R.settle(.1); };
  auto chip = [&](int t, int i, int button = 0) {
    const auto v = R.A->headers()->versionRects(t);
    if (i >= (int)v.chip.size()) { check(false, "no version sign " + std::to_string(i)); return; }
    const SkRect w = R.A->headers()->winRect(), r = v.chip[(size_t)i];
    R.clickAt(w.left() + r.centerX(), w.top() + r.centerY(), button);
    R.settle(.1);
  };
  auto dots = [&](int t) { const auto* p = R.S->lanePoints(t, "p:t:" + T(t).id + ":vol", ""); return p ? p->size() : 0; };
  const std::string was = song();
  check(R.A->headers()->versionRects(2).chip.empty() && T(2).versions.empty(), "a track with one version shows no numbers");
  cmd("track.versionNext");
  check(song() == was, "and there is nothing to switch to");

  R.A->selectTrack(2);
  cmd("track.versionNew");
  check(T(2).versions.size() == 2 && T(2).version == 1 && T(2).clips.empty() && T(2).lanes.empty() && dots(2) == 0, "a new empty version: no clips, no automation, and it plays");
  check(R.A->headers()->versionRects(2).chip.size() == 2 && !R.A->headers()->versionRects(2).one, "the header has the numbers 1 and 2");
  check(!T(2).fx.empty() || R.S->trackValue(2).get("inst").isObj(), "the instrument stays");
  R.shot("versions_new");
  chip(2, 0);
  check(T(2).version == 0 && T(2).clips.size() == 2 && T(2).clips[0].id == "m1" && T(2).lanes.size() == 1 && dots(2) == 2, "a click on 1 brings the clips, the lane and its line back");
  check(R.S->history().undoSteps().back().label == "Switch track version", "the step is called Switch track version");
  undo();
  check(T(2).version == 1 && T(2).clips.empty(), "undo switches back");
  chip(2, 0);
  cmd("track.versionCopy");
  check(T(2).versions.size() == 3 && T(2).version == 2 && T(2).clips.size() == 2 && T(2).clips[0].id != "m1" && dots(2) == 2, "a copy has the same clips and automation, with ids of their own");
  R.S->setClipNotes(T(2).clips[0].id, {}, false);
  R.S->deleteClips({T(2).clips[1].id});
  R.S->setPoints(2, "p:t:t3:vol", "", {{0, .9}}, false, "Automation");
  chip(2, 0);
  check(T(2).clips.size() == 2 && R.S->clipNotes("m1").size() == 6 && dots(2) == 2, "what is changed in the copy does not touch the first one");
  chip(2, 2);
  check(T(2).clips.size() == 1 && R.S->clipNotes(T(2).clips[0].id).empty() && dots(2) == 1, "and is there again when the copy plays");
  R.shot("versions_three");

  // saved and opened
  R.S->renameVersion(2, 1, "Chorus idea");
  const std::string file = R.dir + "/versions.421", saved = song();
  std::string err;
  check(R.S->saveCopy(file, err, false), "it saves " + err);
  song::Song back;
  check(back.open(file, err) && fm::equal(back.value().get("tracks"), R.S->value().get("tracks")) && back.tracks[2].versions.size() == 3 && back.tracks[2].version == 2 && back.tracks[2].versions[1] == "Chorus idea", "the opened file has all versions and their names " + err);
  check(back.useVersion(2, 0) && back.tracks[2].clips.size() == 2 && back.pauto["t:t3:vol"].size() == 2, "and they switch there");

  // edits of the time line move what waits too
  R.S->editTime(0, 0, 4);
  R.A->edited(true);
  R.settle(.1);
  chip(2, 0);
  check(T(2).clips[0].start == 4 && T(2).clips[1].start == 12 && std::fabs(R.S->pauto["t:t3:vol"].back().b - 12) < 1e-6, "four beats inserted at the start: the versions that wait moved along (" + std::to_string(T(2).clips[0].start) + ")");
  undo();
  undo();
  check(song() == saved, "one undo step each");

  // a copy of the track, and one that is deleted
  const std::vector<std::string> ids = R.S->duplicateTracks({2});
  R.A->edited(true);
  R.settle(.1);
  const int d = ids.empty() ? -1 : R.S->trackIndex(ids[0]);
  check(d >= 0 && T(d).versions.size() == 3 && R.S->useVersion(d, 0) && T(d).clips.size() == 2 && T(d).clips[0].id != "m1" && dots(d) == 2 && T(2).version == 2 && dots(2) == 1, "a copied track has the versions too, on its own");
  undo();
  undo();
  check(song() == saved, "undone");

  // the menu, names, deleting
  chip(2, 1, 1);
  check(R.findTop("New empty version") && R.findTop("New version as a copy") && R.findTop("2  Chorus idea"), "a right-click on a number has the list");
  R.shot("versions_menu");
  R.closeAll();
  cmd("track.versionDelete");
  check(T(2).versions.size() == 2 && T(2).version == 1 && T(2).clips.empty(), "Delete: the one before it plays");
  cmd("track.versionPrev");
  check(T(2).version == 0 && T(2).clips.size() == 2, "Previous version");
  cmd("track.versionPrev");
  check(T(2).version == 1, "round and round");
  cmd("track.versionDelete");
  check(T(2).versions.empty() && T(2).clips.size() == 2 && !R.S->trackValue(2).find("tv") && R.A->headers()->versionRects(2).chip.empty(), "with one left it is an ordinary track again");
  undo();
  undo();
  undo();
  undo();
  check(song() == saved, "undo brings all of them back");

  // sound: a take and a recording that only a waiting version uses
  R.A->selectTrack(0);
  cmd("track.versionNew");
  check(T(0).clips.empty(), "an audio track too");
  const std::string f2 = R.dir + "/versions2.421";
  check(R.S->saveCopy(f2, err, false), "it saves with the sound waiting");
  song::Song b2;
  check(b2.open(f2, err) && (b2.writeAudio(R.dir + "/b2audio", err), true) && b2.useVersion(0, 0) && !b2.wavPath(b2.tracks[0].clips[0].buf).empty() && fs::exists(b2.wavPath(b2.tracks[0].clips[0].buf)) && b2.peaks.count(b2.tracks[0].clips[0].buf), "opened again, the waiting version still has its sound and its wave " + err);

  // where there is little room
  for (int i = 0; i < 6; ++i) R.S->addVersion(2, false);
  R.A->edited(true);
  R.settle(.1);
  check(R.A->headers()->versionRects(2).one, "many versions: one sign that says which of how many");
  R.shot("versions_many");
  chip(2, 0);
  check(R.findTop("New empty version") != nullptr, "a click on it opens the list");
  R.closeAll();
  const float tall = R.A->view().rowH;
  R.A->view().rowH = 36;
  R.A->viewChanged();
  R.settle(.2);
  {
    const auto v = R.A->headers()->versionRects(2);
    check(v.one && v.chip.size() == 1 && v.chip[0].right() <= R.A->headers()->buttonRect(2, 0).left(), "in a thin row one sign, clear of Mute");
  }
  R.shot("versions_thin");
  chip(2, 0);
  check(R.findTop("New empty version") != nullptr, "it opens the list too");
  R.closeAll();
  R.A->view().rowH = tall;
  R.A->viewChanged();
  R.settle(.2);
  R.A->setTrackSel({"t1", "t3"});
  const size_t steps = R.S->history().undoSteps().size();
  R.A->useVersion(0, 0);
  check(T(0).version == 0 && T(2).version == 0 && R.S->history().undoSteps().size() == steps + 1, "with several tracks selected all of them switch, in one undo step");
  R.A->setTrackSel({});
  check(R.S->noVersions(-1) != nullptr && !R.S->addVersion(-1, false), "no track, no version");
}

// the facts at the right end of a clip's name strip (arrange/clip_info.h)
void testClipInfo(Rig& R) {
  check(ui::clipBarsText(1) == "1 bar" && ui::clipBarsText(4) == "4 bars" && ui::clipBarsText(4.625) == "4.6 bars", "a clip's length: 1 bar, 4 bars, 4.6 bars");
  check(ui::clipGainText(-3) == "\xE2\x88\x92" "3 dB" && ui::clipGainText(2.25) == "+2.3 dB" && ui::clipGainText(0).empty() && ui::clipGainText(-0.02).empty(), "its gain only when it is changed, with a real minus sign");
  check(ui::clipTimesText(12) == "\xC3\x97" "12" && ui::clipTimesText(9.5) == "\xC3\x97" "9.5", "many repeats are a number");
  ui::ClipInfo f;
  f.pass(1, 0.25); f.pass(0, 1); f.pass(2, 0.01); f.times = 1.25;
  check(f.passes == 2 && f.played[0] == 1 && f.played[1] == 0.25f && !f.asNumber(), "a block for each pass, a sliver is none");
  f.times = 8.6;
  check(f.asNumber(), "more than 8.5 passes are a number");
  R.fresh();
  R.A->select({"c1"}, false);
  R.A->view().x0 = 0;
  R.A->view().ppb = 26;
  R.A->edited(false);
  const SkRect tw = R.A->timeline()->winRect();
  auto away = [&] { R.at(PointerEvent::Move, tw.right() - 40, tw.bottom() - 6); };
  auto strip = [&](const std::string& id, bool all) {  // the right part of its name strip, clear of the lit corner
    int t, i;
    R.S->findClip(id, t, i);
    const SkRect r = R.A->timeline()->clipRect(t, i).makeOffset(tw.left(), tw.top());
    if (all) R.app->ui().invalidateAll();
    R.now += 1 / 60.0;
    R.app->draw(R.surf->getCanvas(), R.W, R.H, 1, R.now);
    SkPixmap pm;
    R.surf->peekPixels(&pm);
    std::vector<SkColor> o;
    for (int y = int(r.top()) + 3; y < int(r.top()) + 14; ++y) for (int x = int(r.right() - 130); x < int(r.right() - 17); ++x) o.push_back(pm.getColor(x, y));
    return o;
  };
  for (const std::string id : {"c1", "c2"}) {
    R.A->select({}, false);
    away();
    R.settle();
    const auto rest = strip(id, true);
    int t, i;
    R.S->findClip(id, t, i);
    const SkRect r = R.A->timeline()->clipRect(t, i).makeOffset(tw.left(), tw.top());
    int marks = 0;
    for (const SkColor q : rest) marks += q != rest.front();
    check(marks > 20, id + ": its mark is always there");
    R.at(PointerEvent::Move, r.left() + 50, r.centerY());
    const auto over = strip(id, false);
    check(over != rest && over == strip(id, true), id + ": the length shows in the first frame with the pointer on it");
    away();
    check(strip(id, false) == rest, id + ": and is gone in the first frame after it left");
    R.A->select({id}, false);
    R.settle();
    const auto lit = strip(id, true);
    int dark = 0;
    for (const SkColor q : lit) dark += q != lit.front();
    check(dark > marks + 20, id + ": a selected clip shows it too");
  }
  R.A->select({}, false);
  R.shot("clip-info");
}

int main(int argc, char** argv) {
  gOut = "clip-menu-out";
  std::string only;  // dock: just the clip devices in the dock
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) gOut = argv[++i];
    else if (a == "--engine") gEngine = true;
    else if (a == "--only" && i + 1 < argc) only = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(gOut);
  fs::create_directories(gOut);
  gOut = fs::absolute(gOut).string();
#ifdef FN_ENGINE
  if (gEngine) song::useThalamus(argv[0]);
#else
  if (gEngine) check(false, "--engine needs a build with FN_ENGINE");
#endif
  if (only.empty()) testNotes();
  {
    Rig R(gOut + "/app");
    if (only.empty()) {
      testMenus(R);
      testMidi(R);
      testJoin(R);
      testAudio(R);
      testShared(R);
      testStems(R);
      testWindows(R);
      testAddAudio(R);
      testEditor(R);
      testPitch(R);
      testWarpTools(R);
      testWarpLive(R);
      testModes(R);
    }
    if (only.empty() || only == "stretch") testStretch(R);
    if (only.empty() || only == "slip") testSlip(R);
    if (only.empty() || only == "moves") testMoves(R);
    if (only.empty() || only == "ranges") testRanges(R);
    if (only.empty() || only == "versions") testVersions(R);
    if (only.empty() || only == "slices") testLongSlices(R);
    if (only.empty() || only == "timing") { testFollow(R); testLineUp(R); testTimingAlone(R); }
    if (only.empty() || only == "key") testKey(R);
    if (only.empty() || only == "voices") testVoices(R);
    if (only.empty() || only == "names") testNames(R);
    if (only.empty() || only == "info") testClipInfo(R);
    if (only == "join") testJoin(R);
    else if (only == "warp") { testWarpTools(R); testWarpLive(R); }
    else if (only != "generate" && only != "slices" && only != "stretch" && only != "slip" && only != "moves" && only != "ranges" && only != "versions" && only != "names" && only != "timing" && only != "key" && only != "voices" && only != "info") testDock(R);
    if (only.empty() || only == "generate") testGenerate(R);
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
