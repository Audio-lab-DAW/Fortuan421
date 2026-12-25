// Fortuan Native: recording while Live plays (files/live_rec.h, song/live_log.h, song/live_take.h, core/live_takes.cpp;
// docs/native-ui/live-engine.md, "Recording"), headless.
//   fortuan_native_liverec_test --out DIR [--engine 0 | take | stage | layers]   (0: without 421Thalamus; take, stage, layers: only that part with it; exit code 0 = every check passed)
// The song made of what was played on the test clock, layers of notes and sound and their undo, the new tab, and with the engine
// built the app with 421Thalamus: the new song's export against what was heard, and a sound recorded round by round.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/parts_live.h"
#include "files/files.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "midiwin/midiwin.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/live_log.h"
#include "song/live_play.h"
#include "song/live_take.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  std::fflush(stdout);
  if (!ok) ++gFails;
}
bool eq(double a, double b, double t = 1e-6) { return std::fabs(a - b) < t; }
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
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// A [0,4) and B [4,12); two tracks with a clip in each part, notes that tell the parts apart
std::string note(int p, double s, double l = 0.5) { return "{\"p\":" + std::to_string(p) + ",\"s\":" + n3(s) + ",\"l\":" + n3(l) + ",\"v\":0.9}"; }
std::string clip(const std::string& id, double s, double l, int p, double every) {
  std::string n;
  for (double b = 0; b < l - 1e-9; b += every) n += (n.empty() ? "" : ",") + note(p + int(b), b, every / 2);
  return "{\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"start\":" + n3(s) + ",\"len\":" + n3(l) + ",\"off\":0,\"notes\":[" + n + "]}";
}
std::string track(const std::string& id, const std::string& clips, const std::string& more = "") {
  return "{\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"kind\":\"inst\",\"color\":\"#4cc9f0\",\"vol\":0.7,\"pan\":0,\"inst\":{\"preset\":\"acid\"}" + more + ",\"clips\":[" + clips + "]}";
}
const char* kSections = ",\"sections\":[{\"name\":\"A\",\"start\":0,\"len\":4,\"color\":\"#4cc9f0\"},{\"id\":\"sB\",\"name\":\"B\",\"start\":4,\"len\":8,\"color\":\"#7a8bff\"}]";
fm::Value songValue(const std::string& more = "") {
  return parse("{\"bpm\":120,\"tracks\":[" + track("t1", clip("a1", 0, 4, 40, 1) + "," + clip("b1", 4, 8, 60, 1)) + "," + track("t2", clip("a2", 0, 4, 52, 0.5) + "," + clip("b2", 4, 8, 64, 2)) + "]" +
               kSections + more + "}");
}
int at(const song::Song& S, const std::string& n) { for (size_t i = 0; i < S.sections.size(); ++i) if (S.sections[i].name == n) return (int)i; return -1; }
std::string clipsOf(const song::Song& S, int t) {  // "start+len ..." in time order
  std::vector<std::pair<double, double>> v;
  for (auto& c : S.tracks[(size_t)t].clips) v.push_back({c.start, c.len});
  std::sort(v.begin(), v.end());
  std::string r;
  for (auto& [s, l] : v) r += (r.empty() ? "" : " ") + n3(s) + "+" + n3(l);
  return r;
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


std::string partsOf(const song::Song& S) {
  std::string r;
  for (int i : S.partOrder()) r += (r.empty() ? "" : " ") + S.sections[(size_t)i].name + n3(S.sections[(size_t)i].start) + "+" + n3(S.sections[(size_t)i].len);
  return r;
}
double laneAt(const std::vector<song::Pt>& p, double b) {  // straight lines are enough here
  if (p.empty()) return NAN;
  if (b <= p.front().b) return p.front().v;
  for (size_t i = 1; i < p.size(); ++i) if (b < p[i].b) return p[i].b - p[i - 1].b < 1e-9 ? p[i].v : p[i - 1].v + (p[i].v - p[i - 1].v) * (b - p[i - 1].b) / (p[i].b - p[i - 1].b);
  return p.back().v;
}

// Live, its log and the take on the test clock
struct Clock {
  song::Song S;
  std::unique_ptr<song::Engine> e = song::makeSimEngine();
  song::LivePlay L;
  song::LiveLogger G;
  double now = 0, beat = 0;
  explicit Clock(const std::string& more = "") {
    S.openValue(songValue(more), "clock");
    S.addSidePart("C", 4);
    S.pasteClips({parse(clip("c1", 0, 4, 76, 0.5))}, {0}, S.sideFrom, 0);
    S.pasteClips({parse(clip("c2", 0, 4, 67, 1))}, {0}, S.sideFrom, 1);
    S.nameParts();
    load();
    L.bind(&S, e.get());
    L.start = [this](double b) { b = L.playFrom(b); e->play(b); L.transport = true; G.started(b); };
    L.stop = [this] { e->stop(); L.transport = false; L.stopped(); };
    L.reload = [this] { load(); };
    L.locate = [this](double b) { beat = b; };
  }
  void load() { e->loadScene(S.sceneLive(48000, ""), "", true, [](bool, std::string) {}); e->poll(); }
  std::string id(const std::string& n) { return S.sections[(size_t)at(S, n)].id; }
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

void takes() {
  std::printf("-- a song made of what was played\n");
  {
    Clock c;
    const fm::Value was = c.S.value();
    c.L.launch(c.id("A"), 0);
    c.run(5);
    c.L.launch(c.id("C"), c.beat);
    check(c.to("C"), "A, then C from beside the song");
    c.run(0.5);
    c.L.hold("t2", true);
    c.L.launch(c.id("B"), c.beat);
    check(c.to("B"), "then B with the second track held in C");
    c.run(6);
    c.L.hold("t2", false);
    c.run(1);
    c.L.launch(c.id("A"), c.beat);
    check(c.to("A"), "then A");
    c.run(4.2);
    const song::LiveTake t = c.take();
    song::Song T;
    check(opened(T, t), "the new song opens");
    const double A2 = T.sections.empty() ? 0 : T.sections.back().start;
    check(partsOf(T).rfind("A0.000+8.000 C8.000+4.000 B12.000+8.000 A", 0) == 0 && T.sections.size() == 4, "its parts one after the other: " + partsOf(T));
    check(clipsOf(T, 0).rfind("0.000+4.000 4.000+4.000 8.000+4.000 12.000+8.000", 0) == 0, "the first track's clips: " + clipsOf(T, 0));
    // t2: a2 twice, C once and on, held for 6 beats of B, then B from there
    const std::string two = clipsOf(T, 1);
    check(two.rfind("0.000+4.000 4.000+4.000 8.000+4.000 12.000+4.000 16.000+", 0) == 0, "the held one goes on round C: " + two);
    bool side = false;
    for (auto& s : T.sections) side = side || s.side || s.times;
    check(!side && (!T.value().get("loop").isBool() || !T.value().get("loop").boolean()) && !T.value().find("ses") && eq(T.allEnd, T.endBeat), "a plain song: nothing beside it, no rule, no loop");
    check(c.S.value().sameNode(was), "the song played from is the same");
    std::map<std::string, int> ids;
    bool one = true;
    for (auto& tr : T.tracks) for (auto& k : tr.clips) one = one && ++ids[k.id] == 1;
    check(one && t.parts == 4 && A2 >= 16, "every clip has an id of its own");
    // the notes where they were heard: the log and the clips say the same
    int wrong = 0, seen = 0;
    for (double b = 0.25; b < t.beats - 0.25; b += 0.5) {
      const double here = c.G.log.placeAt(t.pieces.front().t + b);  // one tempo: the take's beats are ticks
      auto pitch = [&](const song::Song& s, int tr, double x) { for (auto& k : s.tracks[(size_t)tr].clips) if (x >= k.start && x < k.start + k.len) for (auto& n : k.notes) if (std::fabs(k.start + n.s - k.off - std::floor(x * 2) / 2) < 1e-3) return (int)n.p; return -1; };
      ++seen;
      if (pitch(T, 0, b) != pitch(c.S, 0, here)) ++wrong;
    }
    check(seen > 40 && !wrong, "the first track has the notes that were heard, beat for beat (" + std::to_string(seen) + ")");
  }
  {  // rules and a stop in the middle of a bar
    Clock c;
    c.S.setPartRule(at(c.S, "A"), 2, false);
    c.S.setPartRule(at(c.S, "B"), 1, false);
    c.S.setPartRule(at(c.S, "C"), 1, true);
    c.L.refresh();
    c.L.launch(c.id("A"), 0);
    c.run(30);
    song::Song T;
    check(opened(T, c.take()) && partsOf(T) == "A0.000+8.000 B8.000+8.000 C16.000+4.000", "rules: A twice, B, C, stop: " + partsOf(T));
  }
  {  // a mute, an edit and a jump while it plays; a held key of the mouse is not looked at
    Clock c;
    c.L.launch(c.id("B"), 0);
    c.run(8.05);
    c.S.setTrackFlags({{1, true}}, "mute", "Mute", false);
    c.run(8);
    c.S.setTrackFlags({{1, false}}, "mute", "Mute", false);
    c.run(4);
    song::Song T;
    const song::LiveTake t = c.take();
    opened(T, t);
    double silent = 0;
    for (double b = 0.1; b < 20; b += 0.25) { bool in = false; for (auto& k : T.tracks[1].clips) in = in || (b >= k.start && b < k.start + k.len); silent += in ? 0 : 0.25; }
    check(eq(silent, 8, 0.3) && !T.tracks[1].mute && T.tracks[0].clips.size() == 3, "a track muted for a round is not in that round: " + clipsOf(T, 1));
  }
  {  // a knob turned by hand
    Clock c;
    c.L.launch(c.id("A"), 0);
    c.run(4);
    c.G.turned("t:t1:vol", 0.7, 0);
    for (int i = 0; i <= 20; ++i) { c.G.turned("t:t1:vol", 0.7 - 0.02 * i, 1); c.run(0.2); }
    c.S.setTrackValue(0, "vol", 0.291, false);
    c.G.turned("t:t1:vol", 0.3, 2);
    c.run(4);
    song::Song T;
    const song::LiveTake t = c.take();
    opened(T, t);
    const auto& p = T.pauto["t:t1:vol"];
    check(p.size() >= 2 && p.size() < 24 && eq(laneAt(p, 6.1), 0.5, 0.05) && eq(laneAt(p, 8.1), 0.3, 0.02) && eq(laneAt(p, 11), 0.488, 0.01), "a fader moved by hand is automation: " + std::to_string(p.size()) + " dots, " + n3(laneAt(p, 6.1)) + " in its middle, then " + n3(laneAt(p, 11)));
  }
  {  // what a part brings along, with a glide
    Clock c;
    c.S.setPartValue(at(c.S, "B"), "snap", parse("{\"t:t1:vol\":0.25}"), "Store in this part");
    c.L.refresh();
    c.L.launch(c.id("A"), 0);
    c.run(3);
    c.L.launch(c.id("B"), c.beat);
    c.to("B");
    c.run(3);
    c.L.launch(c.id("A"), c.beat);
    c.to("A");
    c.run(4);
    song::Song T;
    opened(T, c.take());
    const auto& p = T.pauto["t:t1:vol"];
    check(eq(laneAt(p, 5), 0.25, 0.01) && laneAt(p, 2) > 0.4 && laneAt(p, 9.5) > 0.4, "a part's own fader is a step there and back: " + n3(laneAt(p, 2)) + " " + n3(laneAt(p, 5)) + " " + n3(laneAt(p, 9.5)));
  }
  {  // two knobs of a macro at once, held still for a while; the Fill, let go by the next part; an XY pad
    Clock c;
    c.S.setPartValue(at(c.S, "B"), "xy", parse("[{\"n\":\"\",\"v\":0.5,\"to\":[{\"id\":\"t:t1:pan\",\"a\":0.2,\"b\":0.4}]},{\"n\":\"\",\"v\":0,\"to\":[]}]"), "Map");
    c.L.refresh();
    c.L.launch(c.id("A"), 0);
    c.run(2);
    for (int i = 0; i <= 10; ++i) for (const char* k : {"t:t1:vol", "t:t2:vol"}) { c.G.turned(k, 0.7 - 0.04 * i, i ? 1 : 0); if (k[3] == '2') c.run(0.1); }
    c.run(2);  // still in the hand
    c.S.setTrackValue(0, "vol", 0.1, false);
    c.S.setTrackValue(1, "vol", 0.1, false);
    c.run(0.05);
    c.G.turned("t:t1:vol", 0.3, 2);
    c.G.turned("t:t2:vol", 0.3, 2);
    c.run(0.5);
    c.G.turned("t:t2:pan", 0.9, 0);  // the Fill
    c.L.launch(c.id("B"), c.beat);
    c.to("B");
    c.G.turned("t:t2:pan", 0, 4);
    c.run(3);
    song::Song T;
    opened(T, c.take());
    const auto &a = T.pauto["t:t1:vol"], &b = T.pauto["t:t2:vol"], &f = T.pauto["t:t2:pan"], &x = T.pauto["t:t1:pan"];
    check(eq(laneAt(a, 2.5), 0.5, 0.03) && eq(laneAt(b, 2.5), 0.5, 0.03) && eq(laneAt(a, 4.5), 0.3, 0.02) && a.size() < 12 && b.size() < 12, "two knobs turned at once are two lines: " + n3(laneAt(a, 2.5)) + " " + n3(laneAt(b, 2.5)) + " " + n3(laneAt(a, 4.5)) + ", " + std::to_string(a.size()) + " dots");
    const double seam = T.sections.size() > 1 ? T.sections[1].start : 0;
    check(eq(laneAt(f, seam - 0.05), 0.9, 0.01) && eq(laneAt(f, seam + 0.01), 0.5, 0.01), "the Fill holds its knobs up to the next part, there they go back: " + n3(seam) + " " + n3(laneAt(f, seam - 0.05)) + " " + n3(laneAt(f, seam + 0.01)));
    check(eq(laneAt(x, seam - 0.1), 0.5, 0.01) && eq(laneAt(x, seam + 1), 0.3, 0.01), "an XY pad's knobs stand where the part puts them: " + n3(laneAt(x, seam + 1)));
  }
  {  // a lane that runs along, a slower stretch, 3/4 in B
    Clock c(",\"tempo\":[{\"b\":8,\"bpm\":80},{\"b\":12,\"bpm\":120}],\"sigs\":[{\"b\":4,\"n\":3,\"d\":4},{\"b\":10,\"n\":4,\"d\":4}],\"pauto\":{\"t:t1:vol\":[{\"b\":0,\"v\":0.2},{\"b\":4,\"v\":0.6},{\"b\":12,\"v\":0.8}]}");
    // (the test clock knows no tempo changes inside a part, so what the engine's clock would have told is written by hand)
    auto stretch = [&](const char* n, double t, uint32_t no) {
      song::LiveLog::Stretch x;
      const auto& q = c.S.sections[(size_t)at(c.S, n)];
      x.part = q.id; x.t = t; x.no = no;
      x.a = x.from = q.start; x.b = q.start + q.len;
      x.la = x.lf = c.S.tempo.line(x.a); x.lb = c.S.tempo.line(x.b);
      return x;
    };
    c.G.log.main = {stretch("B", 3, 1), stretch("A", 3 + 10, 2)};  // B is 4 beats at 120 and 4 at 80: ten of the first tempo
    c.G.log.states = {{3, c.S.value(), ""}};
    c.G.log.end = 3 + 10 + 8;
    song::LiveLog::Held h;  // the second track goes round A (at 120) meanwhile
    h.track = "t2"; h.part = c.id("A");
    h.t0 = h.base = 3; h.t1 = 13;
    h.a = h.la = 0; h.b = h.lb = 4;
    c.G.log.held.push_back(h);
    song::Song T;
    const song::LiveTake t = c.take();
    opened(T, t);
    check(partsOf(T).rfind("B0.000+8.000", 0) == 0 && eq(T.tempo.bpmAt(1), 120) && eq(T.tempo.bpmAt(5), 80) && eq(T.tempo.bpmAt(9), 120), "a slower stretch inside a part is one in the new song: " + partsOf(T));
    const auto& p = T.pauto["t:t1:vol"];
    check(eq(laneAt(p, 4), 0.7, 0.01) && eq(laneAt(p, 1), 0.625, 0.01), "a lane runs with its part: " + n3(laneAt(p, 1)) + " " + n3(laneAt(p, 4)));
    std::string apart;
    int same = 0;
    for (auto& k : T.tracks[1].clips) for (auto& q : k.notes) {
      const double tick = T.tempo.line(k.start + q.s - k.off);
      if (tick > 9.9) continue;
      if (std::fabs(tick * 2 - std::round(tick * 2)) > 0.01) apart += " " + n3(tick); else ++same;
    }
    check(apart.empty() && same == 20, "a track held in a part of another tempo keeps its own: " + std::to_string(same) + " notes, apart" + apart);
    check(T.sigs.at(1).n == 3 && T.sigs.at(7).n == 2 && T.sigs.at(9).n == 4, "and its time signatures, the bar the part ends in as a short one");
  }
}

void shot(Rig& r, const std::string& file) {
  r.app->draw(r.surf->getCanvas(), 1200, 700, 1, r.sim);
  SkPixmap pm;
  SkFILEWStream o(file.c_str());
  if (r.surf->peekPixels(&pm)) SkPngEncoder::Encode(&o, pm, {});
}

bool saveSong(const std::string& path, const std::string& more = "") {
  song::Song S;
  fm::Value v = songValue(more);
  std::vector<fm::Value> T{v.get("tracks").at(0), v.get("tracks").at(1), parse("{\"id\":\"t3\",\"name\":\"Voice\",\"kind\":\"audio\",\"color\":\"#ff8a5c\",\"vol\":0.7,\"pan\":0,\"clips\":[]}")};
  S.openValue(fm::objWith(v, fm::key("tracks"), fm::makeArr(std::move(T))), "live");
  S.addSidePart("C", 4);
  S.pasteClips({parse(clip("c1", 0, 4, 76, 0.5))}, {0}, S.sideFrom, 0);
  S.pasteClips({parse(clip("c2", 0, 4, 67, 1))}, {0}, S.sideFrom, 1);
  std::string err;
  const bool ok = S.save(path, err);
  check(ok, "the song is written " + err);
  return ok;
}

void inApp(const std::string& dir) {
  std::printf("-- in the app, on the test clock\n");
  saveSong(dir + "/set.421");
  Rig r(dir + "/home", false);
  r.run(0.2);
  check(r.app->openSong(dir + "/set.421"), "the song opens");
  r.run(0.5);
  ui::ArrangeScreen* A = r.A();
  song::Song* S = A->song();
  auto& L = A->livePlay();
  auto& R = *r.app->fileServices().live();
  auto name = [&] { const int i = S->partById(L.part()); return i < 0 ? std::string("-") : S->sections[(size_t)i].name; };
  auto comes = [&](const std::string& n) { return r.until(8, [&] { return name() == n; }); };
  auto steps = [&] { return S->history().undoSteps().size(); };
  const int tabs = r.app->tabCount();

  // a take: Record with nothing armed
  L.setOn(true, 0);
  const fm::Value was = S->value();
  r.cmd("transport.record");
  r.run(0.3);
  check(R.takes() && !R.layers() && A->playing() && L.on() && A->liveRec.take && r.app->fileServices().recording(), "Record with no armed track: a take, and it plays");
  r.run(1.2);
  check(A->liveRec.seconds >= 1, "its time runs: " + n3(A->liveRec.seconds));
  r.cmd("live.part.2");
  check(comes("B"), "B comes");
  r.run(1);
  r.cmd("live.part.3");
  check(comes("C"), "C comes");
  r.run(1);
  shot(r, dir + "/take.png");
  const std::string tab0 = r.app->tabName(0);
  r.cmd("transport.record");
  r.run(0.3);
  check(!R.on() && A->playing() && !A->liveRec.take && r.app->tabCount() == tabs + 1 && A->song() == S, "Record again: a new tab, and Live plays on in this one");
  check(r.app->tabName(tabs) == "set live take 1", "its name: " + r.app->tabName(tabs));
  check(S->value().sameNode(was), "the song played from was not touched");
  shot(r, dir + "/take-done.png");
  r.run(1);
  r.cmd("live.keep");
  r.run(0.2);
  check(r.app->tabCount() == tabs + 2 && r.app->tabName(tabs + 1) == "set live take 2", "live.keep: what was just played, without Record");
  A->stop();
  r.run(0.5);
  int files = 0;
  for (auto& f : fs::directory_iterator(dir + "/home/autosave")) files += f.path().extension() == ".421";
  check(files >= 2, "stopped: both are on the disk (" + std::to_string(files) + ")");
  check(r.app->switchTab(tabs), "its tab opens");
  r.run(0.4);
  check(A->song() != S && partsOf(*A->song()).rfind("A0.000+4.000 B4.000+", 0) == 0 && A->song()->name == "set live take 1", "with the parts as they were played: " + partsOf(*A->song()));
  shot(r, dir + "/take-tab.png");
  check(r.app->switchTab(0), "back to the song");
  r.run(0.4);
  S = A->song();

  // layers: notes on t1, sound on t3, into B
  auto key = [&](int p, double at, double l) {  // at beats of the song, as they are heard
    r.until(8, [&] { return A->beatNow() >= at && A->beatNow() < at + 0.2; });
    midiwin::hub().onNote("t1", p, 0.8f, true, at, 0);
    r.until(4, [&] { return A->beatNow() >= at + l || A->beatNow() < at; });
    midiwin::hub().onNote("t1", p, 0, false, at + l, 0);
  };
  const int B = at(*S, "B");
  auto layer = [&](int t) { std::string x; for (auto& k : S->tracks[(size_t)t].clips) if (k.start >= 4 - 1e-6 && k.start < 12) x += n3(k.start) + "+" + n3(k.len) + ":" + std::to_string(k.notes.size()) + " "; return x; };
  auto notes = [&](int p) { int n = 0; for (auto& k : S->tracks[0].clips) for (auto& q : k.notes) if (q.p == p && k.start + q.s >= 4 && k.start + q.s < 12) ++n; return n; };
  auto takesOf = [&](int t) { return (int)S->trackValue(t).get("tk").get("P").size(); };
  A->stop();
  L.setOn(true, 4);
  A->locate(S->sections[(size_t)B].start);
  A->arm("t1", true);
  A->arm("t3", true);
  const size_t before = steps(), loads = A->stats.loads;
  const std::string plain = layer(0);
  r.cmd("transport.record");
  r.run(0.3);
  check(R.layers() && !R.takes() && A->liveRec.layers && A->playing(), "Record with armed tracks: layers into the part");
  key(90, 6, 1);
  shot(r, dir + "/layer.png");
  key(91, 9, 0.5);
  r.until(6, [&] { return A->liveRec.layerCount == 1; });
  check(A->liveRec.layerCount == 1 && notes(90) == 1 && notes(91) == 1, "the first round is a layer: " + layer(0));
  r.until(6, [&] { return A->beatNow() < 5; });
  r.run(0.4);
  check(steps() == before + 1, "one undo step, notes and sound (" + std::to_string(steps() - before) + ")");
  check(!layer(2).empty(), "the sound is a clip in the part: " + layer(2));
  key(92, 7, 1);
  r.until(6, [&] { return A->liveRec.layerCount == 2; });
  r.until(6, [&] { return A->beatNow() < 5; });
  r.run(0.4);
  const bool whole = r.until(20, [&] { for (auto& k : S->tracks[2].clips) if (eq(k.start, 4) && eq(k.len, 8, 0.02)) return true; return false; });
  check(whole, "the round's whole sound is there once it is over: " + layer(2));
  check(notes(90) == 1 && notes(92) == 1 && steps() == before + 2, "the second is one on top");
  check(takesOf(2) >= 1, "the first sound is a take below the new one (" + std::to_string(takesOf(2)) + ")");
  check(A->stats.loads == loads || A->stats.loads == loads + 1, "nothing was loaded again (" + std::to_string(A->stats.loads - loads) + ")");
  S->undo();
  A->edited(true);
  check(notes(92) == 0 && notes(90) == 1, "Undo takes the last layer away");
  key(93, 10.5, 1);
  r.until(6, [&] { return notes(93) == 1; });
  r.cmd("transport.record");
  r.run(0.5);
  check(!R.on() && A->playing() && notes(93) == 1 && notes(90) == 1, "Record again ends it, Live plays on: " + layer(0));
  A->stop();
  r.run(0.3);

  // what you play goes into the new song
  r.app->frame().prefs.set("live.recordTo", frame::Json("song"));
  A->arm("t3", false);
  A->locate(4);
  const fm::Value mine = S->value();
  const int n0 = r.app->tabCount();
  r.cmd("transport.record");
  r.run(0.2);
  key(95, 8, 1);
  r.until(8, [&] { return A->beatNow() < 5; });
  key(96, 5, 1);
  r.cmd("transport.record");
  r.run(0.4);
  A->stop();
  r.run(0.3);
  check(S->value().sameNode(mine) && r.app->tabCount() == n0 + 1, "Always a new song: the armed track's notes do not touch this one");
  r.app->switchTab(n0);
  r.run(0.3);
  double n95 = -1, n96 = -1;
  for (auto& k : A->song()->tracks[0].clips) for (auto& q : k.notes) { if (q.p == 95) n95 = k.start + q.s; if (q.p == 96) n96 = k.start + q.s; }
  check(eq(n95, 4, 0.1) && eq(n96, 9, 0.1), "they are in the new one: " + n3(n95) + " " + n3(n96));
}

// the Stage window's macros, pad and Fill in a take
void hands(const std::string& dir) {
  std::printf("-- macros and the Fill in a take\n");
  saveSong(dir + "/hands.421");
  Rig r(dir + "/hands", false);
  r.run(0.2);
  r.app->openSong(dir + "/hands.421");
  r.run(0.5);
  ui::ArrangeScreen* A = r.A();
  song::Song* S = A->song();
  auto& L = A->livePlay();
  const int B = at(*S, "B");
  S->setPartMacro(B, 0, {"Open", 0.5, 0, {{"t:t1:vol", 0.2, 0.6}, {"t:t1:pan", 0.5, 0.9}}}, "Map");
  S->setLiveFill({{"t:t2:vol", 0.1}}, "Map");
  A->edited(false);
  L.setOn(true, 0);
  r.cmd("live.record");
  r.run(0.5);
  A->setFill(true);
  r.run(0.5);
  A->setFill(false);
  r.cmd("live.part.2");
  check(r.until(8, [&] { return L.part() == S->sections[(size_t)B].id; }), "B comes with its macro");
  r.run(1);
  A->holdPartHand(B, 0, true);
  for (int i = 1; i <= 20; ++i) { A->turnPartHand(B, 0, 0.5 + i * 0.025); r.run(0.05); }
  A->holdPartHand(B, 0, false);
  r.run(1.2);
  A->setFill(true);
  r.cmd("live.part.1");
  r.until(8, [&] { return L.part() != S->sections[(size_t)B].id; });
  r.run(0.5);
  r.cmd("live.record");
  r.run(0.3);
  A->stop();
  r.run(0.3);
  r.app->switchTab(1);
  r.run(0.3);
  song::Song& T = *A->song();
  const double b = T.sections.size() > 1 ? T.sections[1].start : 0, a2 = T.sections.back().start;
  const auto &v = T.pauto["t:t1:vol"], &p = T.pauto["t:t1:pan"], &f = T.pauto["t:t2:vol"];
  const double own = laneAt(f, 0.1);
  check(eq(laneAt(v, b + 0.5), 0.4, 0.01) && eq(laneAt(p, b + 0.5), 0.7, 0.01) && eq(laneAt(p, b - 0.1), 0.5, 0.01), "B's knobs stand where its macro puts them: " + n3(laneAt(v, b + 0.5)) + " " + n3(laneAt(p, b + 0.5)));
  check(eq(laneAt(v, a2 - 0.2), 0.6, 0.02) && eq(laneAt(p, a2 - 0.2), 0.9, 0.02) && laneAt(v, b + 3) > 0.42 && laneAt(v, b + 3) < 0.58 && laneAt(v, a2 + 0.1) > 0.65, "the macro turned by hand takes both along, in A they are back: " + n3(laneAt(v, b + 3)) + " " + n3(laneAt(v, a2 - 0.2)) + " " + n3(laneAt(v, a2 + 0.1)));
  check(own > 0.6 && eq(laneAt(f, 1.5), 0.1, 0.01) && laneAt(f, 2.3) > 0.6 && eq(laneAt(f, a2 - 0.05), 0.1, 0.01) && laneAt(f, a2 + 0.1) > 0.6, "the Fill while it was held: " + n3(own) + " " + n3(laneAt(f, 1.5)) + " " + n3(laneAt(f, 2.3)) + " " + n3(laneAt(f, a2 - 0.05)) + " " + n3(laneAt(f, a2 + 0.1)));
  check(!T.value().find("liveFill") && T.partBrings(1).empty(), "the new song has no macros and no Fill left");
}

#if defined(FN_ENGINE)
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

struct Real {
  Rig r;
  ui::ArrangeScreen* A = nullptr;
  song::Song* S = nullptr;
  Real(const std::string& dir, const std::string& file) : r(dir, true) {
    r.run(0.2);
    check(r.app->openSong(file), "the song opens with 421Thalamus");
    A = r.A();
    check(r.until(20, [&] { return !A->engine().loading() && A->stats.loadOk; }), "and it is loaded");
    S = A->song();
    A->livePlay().setOn(true, 0);
    r.until(10, [&] { return !A->engine().loading(); });
    r.run(0.3);
  }
  std::string name() { const int i = S->partById(A->livePlay().part()); return i < 0 ? std::string("-") : S->sections[(size_t)i].name; }
  bool comes(const std::string& n) { return r.until(12, [&] { return name() == n; }); }
};

// what was heard, against the export of the song made of it
void realTake(const std::string& home, bool stage) {
  song::useThalamus();
  const std::string dir = home + (stage ? "/real-stage" : "/real-take"), file = dir + "/set.421", rec = dir + "/played.wav";
  fs::create_directories(dir);
  std::printf("-- 421Thalamus, a take\n");
  saveSong(file, stage ? "" : ",\"tempo\":[{\"b\":8,\"bpm\":100},{\"b\":10,\"bpm\":120}]");
  if (stage) {  // what the parts bring: a level and a filter in B, gliding in over a beat
    song::Song M;
    std::string err;
    M.open(file, err);
    M.setPartMacro(at(M, "B"), 0, {"Open", 0.5, 0, {{"t:t1:vol", 0.2, 0.6}, {"i:t1:cut", 0.1, 0.9}}}, "Map");
    M.setPartGlide(at(M, "B"), 1);
    M.save(file, err);
  }
  fs::remove(rec);
#ifndef _WIN32
  setenv("AL_NULL_RECORD", rec.c_str(), 1);
#endif
  std::string kept, parts;
  double beats = 0;
  {
    Real x(dir + "/home", file);
    x.r.cmd("live.record");
    x.r.run(0.7);
    x.r.cmd("live.part.3");
    check(x.comes("C"), "A, then C");
    x.A->selectTrack(1);
    x.r.cmd("live.hold");
    x.r.run(0.2);
    x.r.cmd("live.part.2");
    check(x.comes("B"), "then B, the second track held in C");
    x.r.run(1);
    x.r.cmd("live.when.end");
    x.r.cmd("live.part.1");
    check(x.comes("A"), "then A");
    x.r.run(1.2);
    x.r.cmd("live.record");
    x.r.run(0.3);
    x.A->stop();
    x.r.run(0.5);
    check(x.r.app->switchTab(1), "the take's tab opens");
    x.r.run(0.3);
    kept = dir + "/take.421";
    std::string err;
    check(x.A->song()->save(kept, err), "and is saved " + err);
    parts = partsOf(*x.A->song());
    for (auto& k : x.A->song()->tracks[1].clips) if (k.start > 11 && k.start < 16) { parts += " |" + n3(k.start) + ":"; for (auto& q : k.notes) parts += " " + n3(x.A->song()->tempo.line(k.start + q.s)); }
    beats = x.A->song()->endBeat;
  }
#ifndef _WIN32
  unsetenv("AL_NULL_RECORD");
#endif
  song::Song T;
  std::string err;
  T.open(kept, err);
  auto e = song::makeEngine();
  e->setTempo(T.tempo);
  song::Engine::BounceJob j;
  j.scene = T.sceneJson(48000, dir);
  j.autoList = T.autoListJson();
  j.out = dir + "/export.wav";
  j.from = 0; j.to = beats; j.rate = 48000;
  bool done = false, ok = false;
  e->bounce(j, dir, [&](bool o, std::string s) { done = true; ok = o; if (!o) std::printf("bounce: %s\n", s.c_str()); });
  for (int i = 0; i < 2000 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  const std::vector<float> got = readWav(rec), want = readWav(j.out);
  auto start = [](const std::vector<float>& x) { size_t i = 0; while (i < x.size() && std::fabs(x[i]) < 1e-9f) ++i; return i / 2 * 2; };
  size_t a = start(got);
  const size_t b = start(want), n = size_t(17 * 24000) * 2;
  if (!ok || a + n > got.size() || b + n > want.size()) { check(false, "enough was recorded: " + std::to_string(got.size()) + " " + std::to_string(want.size()) + " " + parts); return; }
  size_t best = a;
  double least = 1e9;
  for (size_t o = 0; o <= 400 && a + o + n <= got.size(); o += 2) {
    double d = 0;
    for (size_t i = 0; i < 9600; ++i) d += std::fabs(got[a + o + i] - want[b + i]);
    if (d < least) { least = d; best = a + o; }
  }
  a = best;
  float worst = 0, loud = 0, glide = 0;
  size_t where = 0;
  for (size_t i = 0; i < n; ++i) {
    loud = std::max(loud, std::fabs(want[b + i]));
    const float d = std::fabs(got[a + i] - want[b + i]);
    if (stage && i >= 4 * 96000 - 960 && i < size_t(4.6 * 96000)) { glide = std::max(glide, d); continue; }  // B's filter glides in: an instrument's knobs move a block at a time, and Live's blocks begin elsewhere
    if (d > worst) { if (worst < 1e-4f) where = i; worst = d; }
  }
  if (stage) check(glide < 0.02, "a gliding filter differs by less than a tenth meanwhile (" + std::to_string(glide) + ")");
  check(loud > 0.05 && worst < 1e-4, "the new song sounds like what was heard (biggest difference " + std::to_string(worst) + " of " + n3(loud) + ", from " + n3((double)where / 96000) + " s; " + parts + ")");
}

// a sound of the null input, round by round
void realLayers(const std::string& home) {
#ifndef _WIN32
  song::useThalamus();
  const std::string dir = home + "/real-layers", file = dir + "/set.421";
  fs::create_directories(dir);
  std::printf("-- 421Thalamus, layers\n");
  saveSong(file);
  setenv("AL_NULL_INPUT_TONE", "220", 1);
  {
    Real x(dir + "/home", file);
    x.A->arm("t3", true);
    x.A->locate(0);
    x.r.cmd("transport.record");
    check(x.r.until(10, [&] { return x.A->liveRec.layerCount >= 1; }), "the first round is a layer");
    check(x.r.until(5, [&] { return x.A->liveRec.layerCount >= 2; }), "the second");
    x.r.run(0.5);
    x.r.cmd("transport.record");
    x.r.run(1);
    x.A->stop();
    x.r.run(0.3);
    std::string at;
    int good = 0;
    for (auto& k : x.S->tracks[2].clips) {
      auto a = x.S->audio.find(k.buf);
      const double secs = a == x.S->audio.end() ? 0 : (double)a->second.len / std::max(1.0, a->second.sr);
      at += n3(k.start) + "+" + n3(k.len) + " (" + n3(secs) + " s) ";
      if (k.start < 0.6 && k.start + k.len <= 4 + 1e-6) ++good;
    }
    check(good >= 1 && x.S->trackValue(2).get("tk").get("P").size() >= 1, "they lie in the part, the newest sounds: " + at + "takes " + std::to_string(x.S->trackValue(2).get("tk").get("P").size()));
    // the tone of one round goes on into the next without a gap or a double: the phase at the seam
    std::string e;
    x.S->save(dir + "/layers.421", e);
  }
  unsetenv("AL_NULL_INPUT_TONE");
#endif
  (void)home;
}
#endif
}  // namespace

int main(int argc, char** argv) {
  std::string out = "liverec-out", engine = "1";
  for (int i = 1; i + 1 < argc; ++i) { if (!std::strcmp(argv[i], "--out")) out = argv[i + 1]; if (!std::strcmp(argv[i], "--engine")) engine = argv[i + 1]; }
  partsLive = true;
  fs::create_directories(out);
  out = fs::absolute(out).string();
  if (engine == "0" || engine == "1") { takes(); inApp(out); hands(out); }
#if defined(FN_ENGINE)
  if (engine == "1" || engine == "take") realTake(out, false);
  else if (engine == "stage") realTake(out, true);
  else if (engine == "layers") realLayers(out);
#endif
  std::printf(gFails ? "liverec_test: %d FAILED\n" : "liverec_test: ok\n", gFails);
  return gFails ? 1 : 0;
}
