// Fortuan Native (task W1-C): song time, sections, markers and scenes as a song, headless.
//   fortuan_native_arrtime_test --out DIR   (exit code 0 = every check passed; PNGs in DIR)
// A small song written here checks every beat after a block move, copy, insert and delete (clips, notes, automation,
// chords, markers); then Fractals with the real pointer on the sections row.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "arrange/sections.h"
#include "arrange/swatches.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/arrange_time.h"
#include "song/shape.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool eq(double a, double b, double t = 1e-6) { return std::fabs(a - b) < t; }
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

// sections A [0,16) B [16,32) C [32,48); a clip per section, a chain of repeats over C, a long clip over A and B
const char* kSong = R"({"bpm":120,"tracks":[
 {"id":"t1","name":"Bass","kind":"inst","color":"#4cc9f0","vol":0.8,"pan":0,"clips":[
  {"id":"a","name":"A","start":0,"len":16,"off":0,"notes":[{"p":60,"s":1,"l":1,"v":1}]},
  {"id":"b","name":"B","start":16,"len":16,"off":0,"notes":[{"p":62,"s":2,"l":1,"v":1}]},
  {"id":"c1","name":"C","start":32,"len":8,"off":0,"rg":"R","rgL":8,"notes":[{"p":64,"s":0,"l":1,"v":1}]},
  {"id":"c2","name":"C","start":40,"len":8,"off":0,"rg":"R","rgL":8,"notes":[{"p":64,"s":0,"l":1,"v":1}]}]},
 {"id":"t2","name":"Pad","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"lanes":["p:t:t2:vol"],"clips":[
  {"id":"long","name":"Long","start":8,"len":16,"off":0,"notes":[{"p":50,"s":0,"l":4,"v":1},{"p":52,"s":10,"l":2,"v":1}]}]}],
 "sections":[{"id":"sA","name":"A","start":0,"len":16,"color":"#4cc9f0"},{"id":"sB","name":"B","start":16,"len":16,"color":"#7a8bff"},
  {"id":"sC","name":"C","start":32,"len":16,"color":"#f472b6"}],
 "chords":[{"b":0,"l":16,"r":0,"q":"maj"},{"b":16,"l":32,"r":5,"q":"min"}],
 "barNotes":[{"bar":5,"text":"B starts"}],
 "pauto":{"t:t2:vol":[{"b":0,"v":0.2},{"b":16,"v":0.2},{"b":32,"v":0.8},{"b":48,"v":0.4}]},
 "ses":{"v":1,"q":1,"sc":[{"id":"s1","n":"Intro"},{"id":"s0","n":"Empty"},{"id":"s2","n":"Drop"},{"id":"d","n":"Dock 1"}],
  "sl":{"t1":{"s1":{"id":"x1","name":"L","start":0,"len":4,"off":0,"notes":[]},"d":{"id":"x4","start":0,"len":4,"off":0,"notes":[]}},
        "t2":{"s2":{"id":"x2","name":"L2","start":0,"len":12,"off":0,"notes":[]}}}}})";

struct Heard { double b; int p; bool operator<(const Heard& o) const { return b != o.b ? b < o.b : p < o.p; } };
std::set<std::pair<long, int>> heard(const song::Song& s) {  // every note start on the time line, in 1/1000 beats
  std::set<std::pair<long, int>> r;
  for (auto& t : s.tracks) for (auto& c : t.clips) for (auto& n : c.notes) if (n.s >= 0) r.insert({std::lround((c.start + n.s) * 1000), n.p});
  return r;
}
const song::Clip* clip(const song::Song& s, const std::string& id) { int t, c; return s.findClip(id, t, c) ? &s.tracks[t].clips[c] : nullptr; }
std::string names(const song::Song& s) { std::string r; for (auto& x : s.sections) r += x.name + ":" + std::to_string((int)std::lround(x.start)) + "+" + std::to_string((int)std::lround(x.len)) + " "; return r; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "arrtime-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  out = fs::absolute(out).string();

  fm::Value V;
  std::string perr;
  check(fm::json::read(kSong, V, perr), "the test song reads " + perr);
  auto lane = [](const song::Song& s, double b) { return song::ptsAt(s.pauto.at("t:t2:vol"), b, -1); };
  // ---- the song's side
  {
    song::Song s;
    s.openValue(V, "small");
    const auto h0 = heard(s);
    check(s.sections.size() == 3 && s.tracks.size() == 2, "the small song opens");
    // C goes before B: the old beats [32,48) sound at 16, [16,32) at 32
    check(s.moveBlock(32, 48, 16, false), "C moves before B");
    check(names(s) == "A:0+16 C:16+16 B:32+16 ", "the sections follow (" + names(s) + ")");
    auto h = heard(s);
    check(h.count({1000, 60}) && h.count({34000, 62}) && h.count({16000, 64}) && h.count({24000, 64}) && h.size() == h0.size(), "every note moved with its bars");
    check(clip(s, "c1") && !clip(s, "c1")->rg.empty() && clip(s, "c1")->rg == clip(s, "c2")->rg, "the chain of repeats stays one clip");
    check(clip(s, "long") && eq(clip(s, "long")->len, 8) && s.tracks[1].clips.size() == 2 && h.count({34000, 52}), "a clip over the edge is cut there and both halves sound at their bars");
    bool same = true;
    song::Song o;
    o.openValue(V, "small");
    for (double b = 0.25; b < 48; b += 0.5) same = same && eq(lane(s, b < 16 ? b : b < 32 ? b - 16 + 16 : b), lane(o, b < 16 ? b : b < 32 ? b + 16 : b - 16), 2e-4);
    check(same, "the volume lane plays the same line in every moved bar");
    check(s.value().get("barNotes").at(0).get("bar").num() == 9, "a note pinned to a bar moves with it");
    check(s.chords().size() == 3 || s.chords().size() == 2, "the chord lane is cut with the song (" + std::to_string(s.chords().size()) + ")");
    check(s.undo() && heard(s) == h0 && names(s) == names(o) && eq(lane(s, 40), lane(o, 40)), "one undo step brings all of it back");
    // moved to the right: A behind C
    check(s.moveBlock(0, 16, 48, false) && names(s) == "B:0+16 C:16+16 A:32+16 " && heard(s).count({33000, 60}), "A moves behind C (" + names(s) + ")");
    s.undo();
    check(!s.moveBlock(16, 32, 20, false) && !s.moveBlock(16, 32, 32, false), "a drop inside itself or at its own edge changes nothing");
    // a copy
    check(s.moveBlock(0, 16, 32, true) && names(s) == "A:0+16 B:16+16 A:32+16 C:48+16 ", "Alt: a copy of A before C (" + names(s) + ")");
    std::set<std::string> ids;
    size_t n = 0;
    for (auto& t : s.tracks) for (auto& c : t.clips) { ids.insert(c.id); ++n; }
    check(ids.size() == n && clip(s, "a") && eq(clip(s, "a")->start, 0) && heard(s).count({33000, 60}) && heard(s).count({1000, 60}), "the copy has clips of its own");
    check(eq(lane(s, 40), 0.2) && eq(lane(s, 63.99), lane(o, 47.99), 1e-3), "the copy brings its automation, the rest shifts");
    s.undo();
    // time edits carry the automation now
    check(s.editTime(0, 16, 24) && eq(lane(s, 20), 0.2) && eq(lane(s, 40), 0.8) && names(s) == "A:0+16 B:24+16 C:40+16 ", "insert time: automation and sections move (" + names(s) + ")");
    s.undo();
    s.editTime(0, 20, 28);
    check(names(s) == "A:0+16 B:16+24 C:40+16 ", "bars inserted inside a section make it longer (" + names(s) + ")");
    s.undo();
    check(s.editTime(1, 16, 32) && names(s) == "A:0+16 C:16+16 " && eq(lane(s, 8), 0.2) && eq(lane(s, 16.01), 0.8, 2e-3) && eq(lane(s, 15.9), 0.2, 2e-3), "delete time closes the gap in the lanes too");
    s.undo();
    // a bent and a shaped line keep their form when cut in the middle
    std::vector<song::Pt> pts(2);
    pts[0].b = 0; pts[0].v = 0; pts[0].c = 0.6;
    pts[1].b = 32; pts[1].v = 1;
    for (const char* sh : {"", "sc", "st"}) {
      pts[0].s = sh;
      auto q = song::relayPoints(pts, {{0, 16, 0}, {16, song::kSongEnd, 24}});
      double worst = 0;
      for (double b = 0.13; b < 32; b += 0.37) worst = std::max(worst, std::fabs(song::ptsAt(pts, b, 0) - song::ptsAt(q, b < 16 ? b : b + 8, 0)));
      check(worst < 0.02, std::string("a line of shape '") + sh + "' cut in the middle keeps its form (off by " + std::to_string(worst) + ")");
    }
    const size_t before = s.pauto["t:t2:vol"].size();
    s.editTime(0, 60, 64);
    check(s.pauto["t:t2:vol"].size() == before, "an edit behind the last dot adds none");
    s.undo();
    // sections and markers
    const int i = s.addSection("Outro", 48, 8);
    check(i == 3 && s.sections[3].name == "Outro" && s.setSections({{3, 52, 4, "End", 0xff34d399}}, "x") && s.sections[3].name == "End" && eq(s.sections[3].start, 52) && s.sections[3].color == 0xff34d399, "a section: add, rename, move, resize, recolour");
    check(s.removeSection(3) && s.sections.size() == 3 && s.tracks[0].clips.size() == 4, "removing a label keeps the music");
    const std::string m = s.addMarker("Drop", 32);
    check(!m.empty() && s.markers.size() == 1 && s.moveBlock(32, 48, 0, false) && eq(s.markers[0].b, 0), "a marker moves with its section");
    std::string err;
    const std::string f = out + "/small.421";
    check(s.save(f, err), "the song saves " + err);
    song::Song r;
    check(r.open(f, err) && r.markers.size() == 1 && r.markers[0].name == "Drop" && names(r) == names(s) && heard(r) == heard(s), "and opens again with its sections and markers");
    // scenes as a song
    double from = 0;
    song::Song k;
    k.openValue(V, "small");
    check(k.layOutScenes(8, &from) == 2 && eq(from, 48), "two scenes with loops laid out behind the song");
    check(names(k) == "A:0+16 B:16+16 C:32+16 Intro:48+32 Drop:80+32 ", "a section for each (" + names(k) + ")");
    double end = 0;
    int reps = 0;
    for (auto& c : k.tracks[1].clips) if (c.start >= 80 - 1e-9) { end = std::max(end, c.start + c.len); ++reps; }
    check(reps == 3 && eq(end, 112) && !k.tracks[1].clips.back().rg.empty(), "a 3 bar loop fills 8 bars, the last repeat cut at the end");
    check(k.undo() && k.sections.size() == 3 && k.tracks[1].clips.size() == 1, "one undo step takes the layout back");
  }

  // ---- on screen, with the real pointer
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) { now += 1 / 60.0; if (app.needsFrame(now)) { app.draw(surf->getCanvas(), W, H, 1, now); app.frameDone({1, -1, 16}); } } };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  settle();
  check(app.openSong(songPath), "Fractals opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  song::Song* S = A->song();
  shot("1-row-off");
  const SkRect cb = A->corner()->button(2), cw = A->corner()->winRect();
  auto down = [&](float x, float y, uint32_t m = 0, int button = 0, int clicks = 1) { app.pointer({PointerEvent::Down, x, y, button, clicks, m}); };
  auto move = [&](float x, float y, uint32_t m = 0) { app.pointer({PointerEvent::Move, x, y, 0, 1, m}); };
  auto up = [&](float x, float y, uint32_t m = 0) { app.pointer({PointerEvent::Up, x, y, 0, 1, m}); };
  auto type = [&](const std::string& s) { KeyEvent a; a.down = true; a.key = Key::A; a.mods = kCtrl; app.key(a); TextEvent te; te.utf8 = s; app.text(te); KeyEvent k; k.down = true; k.key = Key::Enter; app.key(k); settle(); };
  check(A->sectionRow->hidden(), "the sections row is off at first");
  down(cw.left() + cb.centerX(), cw.top() + cb.centerY());
  up(cw.left() + cb.centerX(), cw.top() + cb.centerY());
  settle();
  check(!A->sectionRow->hidden() && A->sectionRowOn, "the flag button shows it");
  check(eq(A->headers()->winRect().top(), A->timeline()->winRect().top(), 0.6), "headers and tracks still line up");
  A->view().ppb = 3;
  A->view().x0 = 0;
  A->viewChanged();
  settle();
  shot("2-row-on");
  auto P = [&](const SkRect& r, float fx) { const SkRect w = A->sectionRow->winRect(); return SkPoint{w.left() + r.left() + r.width() * fx, w.top() + r.centerY()}; };
  const std::string n0 = S->sections[0].name, n1 = S->sections[1].name;
  const double l0 = S->sections[0].len, l1 = S->sections[1].len;
  const auto h0 = heard(*S);
  SkPoint a = P(A->sectionRow->sectionRect(1), 0.5f), b = P(A->sectionRow->sectionRect(0), 0.2f);
  const int loads = A->stats.loads;
  down(a.x(), a.y());
  move(a.x() - 6, a.y());
  move(b.x(), b.y());
  settle();
  shot("3-drag");
  check(A->dropBeat == 0 && S->sections[0].name == n0 && (int)A->stats.loads == loads, "a drag shows where the block would go; the song waits");
  up(b.x(), b.y());
  settle();
  S = A->song();
  check(S->sections[0].name == n1 && S->sections[1].name == n0 && eq(S->sections[1].start, l1) && eq(S->sections[1].len, l0), "released: the second section plays first");
  check((int)A->stats.loads == loads + 1, "the engine loads once");
  check(heard(*S).size() == h0.size(), "no note is lost (" + std::to_string(h0.size()) + ")");
  A->undo();
  settle();
  S = A->song();
  check(heard(*S) == h0 && S->sections[0].name == n0, "undo");
  // an edge: the neighbour follows
  a = P(A->sectionRow->sectionRect(0), 1);
  down(a.x() - 2, a.y());
  move(a.x() + 8, a.y());
  move(a.x() + 12, a.y());
  up(a.x() + 12, a.y());
  settle();
  S = A->song();
  check(S->sections[0].len > l0 && eq(S->sections[1].start, S->sections[0].start + S->sections[0].len), "the edge between two sections moves both");
  A->undo();
  settle();
  // rename by double click
  a = P(A->sectionRow->sectionRect(0), 0.5f);
  down(a.x(), a.y());
  up(a.x(), a.y());
  down(a.x(), a.y(), 0, 0, 2);
  up(a.x(), a.y());
  settle();
  type("Opening");
  check(A->song()->sections[0].name == "Opening", "double click renames (" + A->song()->sections[0].name + ")");
  // menus and markers
  A->locate(20);
  app.frame().cmds.run("arr.marker");
  settle();
  S = A->song();
  check(S->markers.size() == 1 && eq(S->markers[0].b, 20) && !A->sectionRow->hidden(), "a marker at the playhead");
  check(eq(A->headers()->winRect().top(), A->timeline()->winRect().top(), 0.6), "the row grew, headers and tracks line up");
  a = P(A->sectionRow->markerRect(0), 0.1f);
  down(a.x(), a.y());
  move(a.x() + 20, a.y());
  move(a.x() + 24, a.y());
  up(a.x() + 24, a.y());
  settle();
  check(A->song()->markers[0].b > 24, "a marker drags");
  A->setDock(true);
  a = P(A->sectionRow->sectionRect(2), 0.5f);
  down(a.x(), a.y(), 0, 1);
  settle();
  shot("4-menu-marker-dock");
  app.ui().closeLayersAbove(nullptr);
  A->setDock(false);
  bool picked = false;
  ui::openSwatches(app.ui(), {400, 300}, song::sectionColors()[2], song::sectionColors(), [&](SkColor c) { picked = c == song::sectionColors()[7]; });
  settle();
  shot("5-colours");
  down(400 + 8 + 26 + 12, 300 + 8 + 26 + 12);
  settle();
  check(picked, "a colour square is picked with a click");
  // insert several bars, scenes as a song
  const double e0 = A->song()->endBeat;
  A->locate(0);
  app.frame().cmds.run("arr.insertSeveral");
  settle();
  type("3");
  check(eq(A->song()->endBeat, e0 + 12), "three bars inserted at the start");
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  settle();
  shot("6-clips-bar");
  S = A->song();
  S->scenesFromSections();
  std::string any;
  for (auto& t : S->tracks) if (any.empty() && !t.bus && t.kind != "audio" && !t.clips.empty()) any = t.id;
  S->newSlotClip(any, S->ses.scenes[0].id, 8);
  const size_t secs = S->sections.size();
  A->layOutScenes(8);
  settle();
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement && A->song()->sections.size() == secs + 1, "a scene laid out: the arrangement shows it");
  shot("7-scenes");

  std::printf("%d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
