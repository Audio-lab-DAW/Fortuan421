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
#include "arrange/places.h"
#include "arrange/range_box.h"
#include "arrange/sections.h"
#include "arrange/silence.h"
#include "arrange/swatches.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/arrange_range.h"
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
  {  // songs of the old app say 1 where this one says true (Fractals v9's Bass)
    fm::Value O;
    std::string text = kSong;
    text.insert(text.rfind('}'), R"(,"pautoOff":{"t:t2:vol":1})");
    song::Song s;
    check(fm::json::read(text.c_str(), O, perr) && s.openValue(O, "old") && s.laneOff("t:t2:vol") && s.tracks[1].lanes[0].off && !s.laneOff("t:t1:vol"), "a lane switched off in the old app is off here");
  }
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
    // a bent and a shaped line keep their form when cut in the middle, in a few dots (stairs need two a step)
    std::vector<song::Pt> pts(2);
    pts[0].b = 0; pts[0].v = 0; pts[0].c = 0.6;
    pts[1].b = 32; pts[1].v = 1;
    for (const char* sh : {"", "sc", "st"}) {
      pts[0].s = sh;
      auto q = song::relayPoints(pts, {{0, 16, 0}, {16, song::kSongEnd, 24}});
      double worst = 0;
      for (double b = 0.13; b < 32; b += 0.37) worst = std::max(worst, std::fabs(song::ptsAt(pts, b, 0) - song::ptsAt(q, b < 16 ? b : b + 8, 0)));
      check(worst < 0.005 && q.size() <= 14, std::string("a line of shape '") + sh + "' cut in the middle keeps its form in a few dots (off by " + std::to_string(worst) + ", " + std::to_string(q.size()) + " dots)");
    }
    const size_t before = s.pauto["t:t2:vol"].size();
    s.editTime(0, 60, 64);
    check(s.pauto["t:t2:vol"].size() == before, "an edit behind the last dot adds none");
    s.undo();
    // a time range over tracks and lanes
    {
      const song::RangeSel r{8, 24, {0, 1}, {"t:t2:vol"}};
      const auto d = s.copyRange(r);
      check(d.rows.size() == 2 && d.rows[0].clips.size() == 2 && d.rows[1].clips.size() == 1 && eq(d.lanes[0].pts.back().b, 16), "a range holds the pieces inside it");
      check(s.clearRange(r) && eq(clip(s, "a")->len, 8) && !clip(s, "long") && heard(s).size() == 3, "delete leaves the rest where it was (" + std::to_string(heard(s).size()) + ")");
      check(names(s) == names(o), "the sections stay");
      s.undo();
      check(s.moveRange(r, 40, 0, false) && heard(s).count({40000, 50}) && !heard(s).count({8000, 50}) && eq(clip(s, "long")->start, 40), "moved: the clips lie at the new place, the ids stay");
      bool lin = true;
      for (double b = 40.05; b < 55.9; b += 0.5) lin = lin && eq(lane(s, b), lane(o, b - 32), 2e-3);
      check(lin && eq(lane(s, 36), lane(o, 36), 2e-3), "its automation came along, the lane beside it is untouched");
      s.undo();
      check(s.moveRange(r, 12, 0, false) && heard(s).count({12000, 50}) && heard(s).count({22000, 62}), "a move that overlaps its old place");
      s.undo();
      check(heard(s) == h0 && eq(lane(s, 40), lane(o, 40)), "one undo step each");
      check(s.moveRange(r, 48, 0, true) && heard(s).count({8000, 50}) && heard(s).count({48000, 50}), "Shift: a copy, the old one stays");
      std::set<std::string> u;
      size_t k = 0;
      for (auto& t : s.tracks) for (auto& c : t.clips) { u.insert(c.id); ++k; }
      check(u.size() == k, "the copy has ids of its own");
      s.undo();
      const song::RangeSel one{0, 8, {0}, {}};
      check(!s.rangeFits(s.copyRange(r), 1) && s.moveRange(one, 0, 1, false) && heard(s).count({1000, 60}) && s.tracks[1].clips.size() == 2, "to the next track, where every row fits");
      s.undo();
      check(s.rippleRange({0, 16, {0}, {}}, 32) && heard(s).count({17000, 60}) && heard(s).count({2000, 62}) && heard(s).count({8000, 50}) && names(s) == names(o), "Shift-drag: the row closes up behind it, the other track and the sections stay");
      s.undo();
      check(s.cutAcross({0, 1}, 12) && s.tracks[0].clips.size() == 5 && s.tracks[1].clips.size() == 2 && heard(s) == h0 && !s.cutAcross({0}, 60), "a cutting line cuts what it crosses");
      s.undo();
      check(s.muteRange({4, 12, {0}, {}}) && s.tracks[0].clips.size() == 6, "mute cuts at the edges and mutes the middle (" + std::to_string(s.tracks[0].clips.size()) + ")");
      int muted = 0;
      for (auto& c : s.tracks[0].clips) muted += c.mute;
      check(muted == 1 && s.muteRange({4, 12, {0}, {}}), "once more unmutes it");
      s.undo();
      s.undo();
      check(s.splitRange({4, 12, {0}, {}}) && s.tracks[0].clips.size() == 6 && heard(s) == h0, "split at the edges keeps every note");
      s.undo();
    }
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
    // loops kept by name: S.loops, saved with the song, taken along by everything that moves time
    {
      song::Song q;
      q.openValue(V, "small");
      auto K = [&] { std::string r; char b[64]; for (auto& k : q.loops) { std::snprintf(b, sizeof b, "%s:%g-%g ", k.name.c_str(), k.a, k.b); r += b; } return r; };
      const std::string la = q.addLoop("", 8, 24), lb = q.addLoop("Hook", 0, 4);  // Loop 1 lies across A and B
      check(!la.empty() && !lb.empty() && K() == "Hook:0-4 Loop 1:8-24 " && q.addLoop("no", 4, 4).empty(), "loops kept by name, by their start (" + K() + ")");
      check(q.setKeptLoop(la, "Turn") && !q.setKeptLoop(la, "Turn") && K() == "Hook:0-4 Turn:8-24 " && q.undo() && K() == "Hook:0-4 Loop 1:8-24 " && q.undo() && K() == "Loop 1:8-24 " && q.redo() && q.loopKept(0, 4) == 0 && q.loopKept(0, 5) == -1, "rename and add are one undo step each");
      check(q.nextLoopName() == "Loop 3", "the next free name (" + q.nextLoopName() + ")");
      std::string err;
      const std::string f = out + "/kept.421";
      check(q.save(f, err), "a song with kept loops saves " + err);
      song::Song r;
      check(r.open(f, err) && r.loops.size() == 2 && r.loops[1].name == "Loop 1" && r.loops[1].id == la && eq(r.loops[1].a, 8) && eq(r.loops[1].b, 24), "and opens again with them");
      auto then = [&](const std::string& want, const std::string& what) { const std::string got = K(); q.undo(); check(got == want && K() == "Hook:0-4 Loop 1:8-24 ", what + " (" + got + ")"); };
      q.editTime(0, 4, 8); then("Hook:0-4 Loop 1:12-28 ", "time inserted before a kept loop moves it");
      q.editTime(0, 16, 20); then("Hook:0-4 Loop 1:8-28 ", "inserted inside it, it grows");
      q.editTime(1, 0, 4); then("Loop 1:4-20 ", "deleted time takes the loop in it along");
      q.editTime(1, 20, 32); then("Hook:0-4 Loop 1:8-20 ", "and cuts the one that reaches into it");
      q.editTime(2, 0, 8); then("Hook:0-4 Hook:8-12 Loop 1:16-32 ", "duplicated time copies the whole ones");
      q.moveBlock(32, 48, 0, false); then("Hook:16-20 Loop 1:24-40 ", "a section moved in front pushes them");
      q.moveBlock(0, 16, 48, false); then("Loop 1:0-8 Hook:32-36 ", "a section takes its loops along; one cut in two stays round one piece");
      const song::TimeMarks tm = q.copyMarks(0, 16);
      check(tm.loops.size() == 1, "Copy time keeps the whole loops in it");
      q.editTime(0, 32, 48);
      check(q.pasteMarks(tm, 32) && K() == "Hook:0-4 Loop 1:8-24 Hook:32-36 " && q.loops[2].id != lb, "and Paste time puts them back (" + K() + ")");
      q.undo();
      q.undo();
      const int at = q.sectionFromLoop(la);
      check(at == 1 && names(q) == "A:0+8 Loop 1:8+16 B:24+8 C:32+16 " && q.loops.size() == 2, "a section of a kept loop: the ones under it give way (" + names(q) + ")");
      q.undo();
      q.sectionFromLoop(lb);
      check(names(q) == "Hook:0+4 A:4+12 B:16+16 C:32+16 ", "at the start of one (" + names(q) + ")");
      q.undo();
      q.setSections({{0, 0, 48}}, "x");
      q.removeSection(2);
      q.removeSection(1);
      q.sectionFromLoop(la);
      check(names(q) == "A:0+8 Loop 1:8+16 A:24+24 " && q.sections[0].id != q.sections[2].id, "in the middle of one (" + names(q) + ")");
      check(q.removeLoop(lb) && !q.removeLoop(lb) && q.loops.size() == 1, "a kept loop goes again");
    }
    // tempo changes and time signatures go along (as in the web app)
    {
      fm::Value W = V;
      auto js = [&](const char* t) { fm::Value x; fm::json::read(t, x, perr); return x; };
      W = fm::objWith(W, fm::key("tempo"), js(R"([{"b":16,"bpm":90},{"b":32,"bpm":150}])"));
      song::Song q;
      q.openValue(W, "tempo");
      auto L = [&] { std::string r; char b[48]; for (auto& p : q.tempo.pts) { std::snprintf(b, sizeof b, "%g:%g%s ", p.b, p.bpm, p.ramp ? "~" : ""); r += b; } return r; };
      auto G = [&] { std::string r; char b[48]; for (auto& p : q.sigs.list) { std::snprintf(b, sizeof b, "%g:%d/%d ", p.b, p.n, p.d); r += b; } return r; };
      check(q.moveBlock(32, 48, 16, false) && q.tempo.bpmAt(20) == 150 && q.tempo.bpmAt(40) == 90 && q.tempo.bpmAt(8) == 120, "a moved section takes its tempo along (" + L() + ")");
      check(q.undo() && L() == "0:120 16:90 32:150 ", "undo brings the tempo back (" + L() + ")");
      q.editTime(0, 16, 24);
      check(q.tempo.bpmAt(20) == 120 && q.tempo.bpmAt(26) == 90 && q.tempo.bpmAt(42) == 150, "inserted bars push the tempo changes (" + L() + ")");
      W = fm::objWith(V, fm::key("tempo"), js(R"([{"b":32,"bpm":240}])"));
      W = fm::objWith(W, fm::key("tempoRamp0"), fm::Value::boolean(true));
      q.openValue(W, "glide");
      q.moveBlock(16, 32, 0, false);
      check(eq(q.tempo.bpmAt(0), 180, 0.1) && eq(q.tempo.bpmAt(15.9), 240, 1) && eq(q.tempo.bpmAt(16), 120, 0.1) && eq(q.tempo.bpmAt(31.9), 180, 1) && eq(q.tempo.bpmAt(33), 240, 0.1), "a glide cut in two keeps both halves (" + L() + ")");
      W = fm::objWith(V, fm::key("sigs"), js(R"([{"b":16,"n":3,"d":4},{"b":28,"n":4,"d":4}])"));
      q.openValue(W, "sigs");
      check(q.moveBlock(16, 28, 0, false) && G() == "0:3/4 12:4/4 ", "time signatures too (" + G() + ")");
    }
    // linked clips (links.cpp)
    {
      song::Song q;
      q.openValue(V, "small");
      auto cv = [&](const std::string& id) { return q.clipValue(id); };
      auto dots = [&](const std::string& id, const char* k) { std::string r; fm::Value p = cv(id).get("env").get(k); char b[48]; for (size_t i = 0; i < p.size(); ++i) { std::snprintf(b, sizeof b, "%g:%g ", p.at(i).get("b").num(), p.at(i).get("v").num()); r += b; } return r; };
      const std::vector<std::string> two = q.duplicateClips({"a"});
      check(two.size() == 1 && q.linkClips({"a"}, two) && clip(q, "a")->linked && clip(q, two[0])->linked && !clip(q, "b")->linked, "a clip and its linked copy carry the link");
      const std::string d = two[0];
      q.setPoints(0, "vol", "a", {{0, 0.2}, {8, 0.9}}, false, "Envelope");
      check(dots(d, "vol") == "0:0.2 8:0.9 ", "an envelope drawn in one is in the other (" + dots(d, "vol") + ")");
      check(q.undo() && dots(d, "vol").empty() && dots("a", "vol").empty(), "one undo step takes both back");
      q.redo();
      // the copy starts 4 beats into the content: its envelope keeps in step with the notes
      q.editClip(d, "Offset", [](fm::Value& c) { c = fm::objWith(fm::objWith(c, fm::key("off"), fm::Value::num(4)), fm::key("len"), fm::Value::num(12)); return true; });
      check(dots("a", "vol") == "0:0.2 8:0.9 ", "a resize is no edit to share");
      q.setPoints(0, "vol", "a", {{0, 0.5}, {10, 1}}, false, "Envelope");
      check(dots(d, "vol") == "-4:0.5 6:1 ", "a copy with an offset gets it in content time (" + dots(d, "vol") + ")");
      q.setPoints(0, "pan", d, {{1, 0.3}}, false, "Envelope");
      check(dots("a", "pan") == "5:0.3 ", "and the other way round (" + dots("a", "pan") + ")");
      auto ns = q.clipNotes("a");
      ns[0].p = 72;
      q.setClipNotes("a", ns, true);
      ns[0].p = 74;
      q.setClipNotes("a", ns, true);
      q.endGesture();
      check(q.clipNotes(d)[0].p == 74 && eq(clip(q, d)->len, 12), "notes follow while dragging, the length stays its own");
      check(q.unlinkClips({d}) == 1 && !clip(q, "a")->linked, "made unique: no link left to show");
      q.setPoints(0, "vol", "a", {{0, 1}}, false, "Envelope");
      check(dots(d, "vol") == "-4:0.5 6:1 ", "a unique clip stays as it is");
      // audio: gain and warp
      const std::string au = R"({"bpm":120,"tracks":[{"id":"w","name":"Vox","kind":"audio","vol":0.8,"pan":0,"clips":[{"id":"p","link":"L1","start":0,"len":8,"off":0,"buf":"x","dur":4,"gain":0},{"id":"q","link":"L1","start":8,"len":8,"off":2,"buf":"x","dur":4,"gain":0,"fi":1},{"id":"r","start":16,"len":8,"off":0,"buf":"x","dur":4,"gain":0}]}]})";
      fm::Value AV;
      check(fm::json::read(au, AV, perr), "an audio song reads " + perr);
      song::Song w;
      w.openValue(AV, "audio");
      const std::vector<song::WarpPt> wp = {{0, 0}, {2, 5}};
      w.setClipGain("p", -6);
      w.setWarp("p", true, &wp, false);
      check(eq(clip(w, "q")->gain, -6) && clip(w, "q")->warpOn && clip(w, "q")->warp.size() == 2 && eq(clip(w, "q")->fi, 1) && eq(clip(w, "q")->off, 2), "gain and warp follow, fades and offset stay its own");
      check(eq(clip(w, "r")->gain, 0) && !clip(w, "r")->warpOn, "a clip of the same recording without the link does not");
    }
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
  auto P = [&](const SkRect& r, float fx) { const SkRect w = A->sectionRow->winRect(); return SkPoint{w.left() + r.left() + r.width() * fx, w.top() + r.centerY()}; };
  auto click = [&](SkPoint p, uint32_t m = 0) { move(p.x(), p.y(), m); down(p.x(), p.y(), m); up(p.x(), p.y(), m); };
  auto twice = [&](SkPoint p) { click(p); down(p.x(), p.y(), 0, 0, 2); up(p.x(), p.y()); settle(); };
  auto press = [&](Key k, uint32_t m = 0) { KeyEvent e; e.down = true; e.key = k; e.mods = m; app.key(e); settle(); };
  auto linesUp = [&] { return eq(A->headers()->winRect().top(), A->timeline()->winRect().top(), 0.6); };
  auto* R = A->sectionRow;
  // ---- the row closed: a slim strip under the ruler
  {
    A->view().ppb = 3;
    A->view().x0 = 0;
    A->viewChanged();
    settle();
    check(!A->sectionRowOn && R->strip() && eq(R->room(), 13), "closed, the sections are a strip 13 points high");
    check(eq(R->winRect().top(), A->ruler()->winRect().bottom(), 0.01) && eq(R->winRect().bottom(), A->timeline()->winRect().top(), 0.01) && linesUp(), "right under the ruler; headers and tracks line up");
    const song::Section s1 = S->sections[1];
    const SkRect tr = A->timeline()->winRect();
    A->locate(0);
    click(P(R->sectionRect(1), 0.5f));
    settle();
    check(eq(A->cursor(), s1.start) && !S->loopOn && A->selectedSection() == 1, "a click goes to the section's start and selects it, no loop");
    // the lines at both its ends, through all tracks
    SkRect a = A->timeline()->sectionLine(1), z = A->timeline()->sectionLine(2);
    check(R->lit() == 1 && eq(a.left(), s1.start * 3, 1) && eq(z.left(), (s1.start + s1.len) * 3, 1) && eq(a.width(), 1, 0.01) && a.top() == 0 && eq(a.height(), A->timeline()->area().height(), 0.6), "under the pointer: a line at each end through the tracks");
    shot("1a-strip-hover");
    move(tr.centerX(), tr.centerY());
    check(R->lit() < 0 && A->timeline()->sectionLine(1).isEmpty() && A->timeline()->sectionLine(2).isEmpty(), "beside it they are gone");
    settle();
    twice(P(R->sectionRect(1), 0.5f));
    check(A->sectionLooped(1) && eq(A->cursor(), s1.start), "a double-click loops it");
    twice(P(R->sectionRect(1), 0.5f));
    check(!A->song()->loopOn, "a double-click on the looped one ends the loop");
    // Enter
    click(P(R->sectionRect(1), 0.5f));
    press(Key::Enter);
    type("Second");
    check(A->song()->sections[1].name == "Second" && A->selectedSection() == 1, "Enter renames the selected section (" + A->song()->sections[1].name + ")");
    // the commands
    A->locate(0);
    A->selectSection(-1);
    press(Key::Period, kAlt);
    check(eq(A->cursor(), s1.start) && A->selectedSection() == 1, "the key for the next section goes there and selects it");
    press(Key::L, kAlt);
    check(A->sectionLooped(1), "and the key for its loop");
    press(Key::L, kAlt);
    check(!A->song()->loopOn, "again: the loop ends");
    app.frame().cmds.run("arr.secPrev");
    check(eq(A->cursor(), A->song()->sections[0].start), "the previous section");
    // what has been played of it
    check(R->playedRect().isEmpty(), "stopped: nothing is filled");
    A->play(s1.start + 1);
    settle(1);
    SkRect f = R->playedRect();
    check(A->playing() && eq(f.left(), s1.start * 3, 0.6) && eq(f.right(), A->beatNow() * 3, 1) && eq(f.height(), 2) && f.right() > f.left(), "while it plays the line is filled up to the playhead");
    shot("1b-strip-plays");
    settle(0.3);
    {
      int again = 0;
      app.ui().onInvalid = [&](const ui::View* v, const SkRect&) { again += v == R || v == A->ruler() || v == A->timeline(); };
      const double b = A->beatNow();
      settle(0.5);
      app.ui().onInvalid = nullptr;
      check(A->beatNow() > b && !again, "and nothing of the strip, the ruler or the tracks is painted again (" + std::to_string(again) + ")");
    }
    click(P(R->sectionRect(0), 0.5f));
    check(A->playing() && eq(A->cursor(), A->song()->sections[0].start), "a click while it plays goes there at once");
    A->stop();
    settle();
    check(R->playedRect().isEmpty(), "stopped: empty again");
    // an edge, and the music by a drag
    SkPoint p = P(R->sectionRect(0), 1);
    const double len = A->song()->sections[0].len;
    down(p.x() - 2, p.y());
    move(p.x() + 8, p.y());
    move(p.x() + 12, p.y());
    check(R->lit() == 0 && eq(A->timeline()->sectionLine(2).left(), (A->song()->sections[0].start + A->song()->sections[0].len) * 3, 1), "an edge in the hand: the line goes along");
    up(p.x() + 12, p.y());
    settle();
    check(A->song()->sections[0].len > len, "an edge drags in the strip too");
    A->undo();
    settle();
    p = P(R->sectionRect(1), 0.5f);
    const SkPoint to = P(R->sectionRect(0), 0.2f);
    down(p.x(), p.y());
    move(p.x() - 6, p.y());
    move(to.x(), to.y());
    settle();
    const SkRect d = ui::dropLine(A->timeline(), A, 0, 100);
    check(A->dropBeat == 0 && eq(d.width(), 2) && eq(d.centerX(), 0, 0.6), "a dragged block: a line 2 points wide where it lands");
    shot("1c-strip-drag");
    up(to.x(), to.y());
    settle();
    check(A->song()->sections[0].name == "Second" && A->dropBeat < 0 && ui::dropLine(A->timeline(), A, 0, 100).isEmpty(), "released, it plays first");
    A->undo();
    settle();
    // the name stays in sight when the start is out of it: the tab stands at the left edge
    A->view().x0 = A->song()->sections[1].start + 8;
    A->viewChanged();
    settle();
    shot("1d-strip-scrolled");
    A->view().x0 = 0;
    A->viewChanged();
    // markers: small triangles over the strip
    const std::string id = A->song()->addMarker("Vocal in", 20);
    A->edited(false);
    settle();
    check(eq(R->room(), 13) && linesUp() && eq(R->winRect().bottom(), A->timeline()->winRect().top(), 0.01), "a marker takes no room while the row is closed");
    p = P(R->markerRect(0), 0.5f);
    check(p.y() < A->ruler()->winRect().bottom() && p.y() > A->ruler()->winRect().bottom() - 8, "it hangs over the strip");
    A->locate(0);
    click(p);
    settle();
    check(eq(A->cursor(), 20), "a click on it goes there");
    shot("1e-strip-marker");
    A->locate(0);
    const SkRect ru = A->ruler()->winRect();
    click({ru.left() + 40 * 3, ru.bottom() - 6});
    settle();
    check(eq(A->cursor(), 40, 1), "beside it the ruler is pressed");
    down(p.x(), p.y());
    move(p.x() + 20, p.y());
    move(p.x() + 24, p.y());
    up(p.x() + 24, p.y());
    settle();
    check(A->song()->markers[0].b > 24, "it drags");
    twice(P(R->markerRect(0), 0.5f));
    type("Voice");
    check(A->song()->markers[0].name == "Voice", "a double-click renames it");
    A->song()->removeMarker(id);
    A->song()->setSections({{1, -1, 0, s1.name}}, "Rename section");
    A->edited(false);
    A->selectSection(-1);
    A->locate(0);
    settle();
    S = A->song();
  }
  down(cw.left() + cb.centerX(), cw.top() + cb.centerY());
  up(cw.left() + cb.centerX(), cw.top() + cb.centerY());
  settle();
  check(!R->hidden() && A->sectionRowOn && !R->strip() && eq(R->room(), 20), "the flag button opens the row");
  check(eq(A->headers()->winRect().top(), A->timeline()->winRect().top(), 0.6), "headers and tracks still line up");
  A->view().ppb = 3;
  A->view().x0 = 0;
  A->viewChanged();
  settle();
  shot("2-row-on");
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
  // a click goes to its start, a double-click loops it and ends that; a drag in the empty strip draws one
  a = P(R->sectionRect(1), 0.5f);
  click(a);
  settle();
  check(!A->song()->loopOn && A->selectedSection() == 1 && eq(A->cursor(), A->song()->sections[1].start), "a click goes to the section's start and selects it");
  shot("2a-selected");
  twice(a);
  check(A->sectionLooped(1), "a double-click loops it");
  twice(a);
  check(!A->song()->loopOn, "another one ends the loop");
  A->play(A->song()->sections[1].start + 4);
  settle(1);
  {
    const SkRect f = R->playedRect(), q = R->sectionRect(1);
    check(eq(f.left(), q.left(), 0.6) && eq(f.right(), A->beatNow() * 3, 1) && f.top() == q.top() && f.bottom() == q.bottom(), "the open row fills over its whole height");
    shot("2b-plays");
  }
  A->stop();
  settle();
  {
    const size_t n = A->song()->sections.size();
    const double end = A->song()->sections.back().start + A->song()->sections.back().len;
    A->view().x0 = end;
    A->viewChanged();
    settle();
    const SkRect w = A->sectionRow->winRect();
    auto X = [&](double b) { return w.left() + float((b - A->view().x0) * A->view().ppb); };
    down(X(end + 8), w.centerY() + 4);
    move(X(end + 12), w.centerY() + 4);
    move(X(end + 24), w.centerY() + 4);
    settle();
    shot("3b-draw");
    up(X(end + 24), w.centerY() + 4);
    settle();
    type("Coda");
    S = A->song();
    check(S->sections.size() == n + 1 && S->sections.back().name == "Coda" && eq(S->sections.back().start, end + 8) && eq(S->sections.back().len, 16), "a drag in the empty strip draws a section");
    while (A->song()->sections.size() > n) if (!A->song()->undo()) break;
    A->edited(false);
    A->view().x0 = 0;
    A->viewChanged();
    settle();
  }
  const float rx = A->ruler()->winRect().left() + 30, ry = A->ruler()->winRect().top() + 4;  // the loop band
  A->loopRange(0, 32);
  down(rx, ry, 0, 1);
  app.pointer({PointerEvent::Up, rx, ry, 1, 1, 0});
  check(!A->song()->loopOn && A->song()->loopB > 0, "right click on the loop: off, the bar stays");
  down(rx, ry, 0, 1);
  app.pointer({PointerEvent::Up, rx, ry, 1, 1, 0});
  check(A->song()->loopB <= A->song()->loopA, "right click again: the bar is gone");
  // rename: Enter on the selected one
  click(P(R->sectionRect(0), 0.5f));
  press(Key::Enter);
  type("Opening");
  check(A->song()->sections[0].name == "Opening", "Enter renames (" + A->song()->sections[0].name + ")");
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
  a = P(A->sectionRow->sectionRect(2), 0.5f);
  down(a.x(), a.y(), 0, 1);
  settle();
  shot("4-menu-marker");
  app.ui().closeLayersAbove(nullptr);
  bool picked = false;
  ui::openSwatches(app.ui(), {400, 300}, song::sectionColors()[2], song::sectionColors(), [&](SkColor c) { picked = c == song::sectionColors()[7]; });
  settle();
  shot("5-colours");
  down(400 + 8 + 26 + 12, 300 + 8 + 26 + 12);
  settle();
  check(picked, "a colour square is picked with a click");
  // a track's name and colour
  {
    int ti = -1;
    for (size_t t = 0; t < A->song()->tracks.size() && ti < 0; ++t) if (!A->song()->tracks[t].group) ti = (int)t;
    A->song()->showLane(ti, "p:t:" + A->song()->tracks[ti].id + ":vol", true);
    A->song()->setPoints(ti, "p:t:" + A->song()->tracks[ti].id + ":vol", "", {{4, 0.5}}, false);
    A->edited(false);
    settle();
    const SkRect hw = A->headers()->winRect(), nr = A->headers()->nameRect(ti);
    const float nx = hw.left() + nr.left() + 12, ny = hw.top() + nr.centerY();
    auto dbl = [&] { down(nx, ny); up(nx, ny); down(nx, ny, kAlt, 0, 2); up(nx, ny); settle(); };
    dbl();
    check(A->nameField() != nullptr, "double click on the name opens a field on it");
    shot("8-rename");
    type("Boom");
    check(!A->nameField() && A->song()->tracks[ti].name == "Boom", "Enter keeps the name (" + A->song()->tracks[ti].name + ")");
    check(A->song()->tracks[ti].lanes.back().label.rfind("Boom", 0) == 0 || A->song()->tracks[ti].lanes.back().label == "Volume", "its lane label follows (" + A->song()->tracks[ti].lanes.back().label + ")");
    dbl();
    TextEvent te;
    te.utf8 = "Nope";
    app.text(te);
    KeyEvent esc;
    esc.down = true;
    esc.key = Key::Escape;
    app.key(esc);
    settle();
    check(!A->nameField() && A->song()->tracks[ti].name == "Boom", "Escape leaves the old name");
    dbl();
    te.utf8 = "Thump";
    app.text(te);
    const SkRect tw = A->timeline()->winRect();
    down(tw.left() + 30, tw.bottom() - 20);
    up(tw.left() + 30, tw.bottom() - 20);
    settle();
    check(!A->nameField() && A->song()->tracks[ti].name == "Thump", "a click elsewhere keeps what was typed (" + A->song()->tracks[ti].name + ")");
    int gi = -1;
    for (size_t t = 0; t < A->song()->tracks.size() && gi < 0; ++t) if (A->song()->tracks[t].group) gi = (int)t;
    check(A->song()->setTrackColor(gi, ui::trackColors()[9], true), "a group with all its tracks gets one colour");
    bool all = true;
    for (auto& t : A->song()->tracks) if (t.grp == A->song()->tracks[gi].id) all = all && t.color == ui::trackColors()[9];
    check(all, "every track in it has it");
    A->edited(false);
    A->trackColor(ti, {260, 200});
    settle();
    shot("9-track-colour");
    app.ui().closeLayersAbove(nullptr);
    while (A->song()->tracks[ti].name == "Thump" || A->song()->tracks[ti].name == "Boom") if (!A->song()->undo()) break;
    A->edited(false);
  }
  // the time range with the pointer
  {
    A->select({}, false);
    song::Song* Q = A->song();
    int r0 = -1, r1 = -1;  // two rows with clips under each other, on screen
    for (size_t t = 0; t < Q->tracks.size() && r1 < 0; ++t) {
      if (Q->tracks[t].hidden || Q->tracks[t].bus || Q->tracks[t].group) continue;
      const float y = A->rowTop((int)t) - A->view().y0;
      if (y < 40 || y > A->timeline()->bounds().height() - 200) continue;
      if (r0 < 0) r0 = (int)t; else r1 = (int)t;
    }
    const SkRect tw = A->timeline()->winRect();
    auto at = [&](double b, int t) { return SkPoint{tw.left() + A->timeline()->xOf(b), tw.top() + A->rowTop(t) - A->view().y0 + 14}; };
    const auto snap0 = heard(*Q);
    const SkPoint p = at(72.1, r0), q = at(87.9, r1);
    down(p.x(), p.y(), kPrimary, 1);
    move(p.x() + 6, p.y(), kPrimary);
    move(q.x(), q.y(), kPrimary);
    settle();
    check(A->range.on() && A->rangeRows().size() >= 2 && eq(A->range.a, 72) && eq(A->range.b, 88), "right-drag with Ctrl draws a range (" + std::to_string(A->range.a) + " " + std::to_string(A->range.b) + ")");
    move(q.x() + 1, q.y());
    check(!A->range.on(), "the key let go: a box again");
    move(q.x(), q.y(), kPrimary);
    app.pointer({PointerEvent::Up, q.x(), q.y(), 1, 1, kPrimary});
    settle();
    check(A->range.on() && heard(*Q) == snap0, "it stays after the release and changes nothing");
    shot("10-range");
    const SkPoint g = at(80, r0), g2 = at(112, r0);
    down(g.x(), g.y());
    move(g.x() + 5, g.y());
    move(g2.x(), g2.y());
    settle();
    shot("11-range-drag");
    check(heard(*Q) == snap0, "nothing is written while it is dragged");
    up(g2.x(), g2.y());
    settle();
    check(eq(A->range.a, 104) && eq(A->range.b, 120), "the frame goes with it (" + std::to_string(A->range.a) + ")");
    const bool had = heard(*Q) != snap0;
    check(had, "the clips moved");
    Q->undo();
    A->edited(false);
    check(heard(*Q) == snap0, "one undo step");
    const SkPoint e = at(120, r0), e2 = at(128, r0);
    const float band = tw.top() + A->rangeRect().top() + 7;  // the end of its blue band
    down(e.x() - 2, band);
    move(e.x() + 5, band);
    move(e2.x(), band);
    up(e2.x(), band);
    check(eq(A->range.a, 104) && eq(A->range.b, 128) && heard(*Q) == snap0, "an end of its band only resizes the range " + std::to_string(A->range.a) + " " + std::to_string(A->range.b));
    app.frame().cmds.run("loop.sel");
    const SkPoint m = at(114, r0);
    down(m.x(), m.y(), 0, 1);
    app.pointer({PointerEvent::Up, m.x(), m.y(), 1, 1, 0});
    settle();
    shot("12-range-menu");
    app.ui().closeLayersAbove(nullptr);
    A->copySelection(false);
    A->setRange({});
    A->locate(32);
    A->paste();
    check(heard(*Q).size() > snap0.size(), "pasted at the playhead without a range");
    Q->undo();
    A->edited(false);
    A->setTool(ui::ArrangeScreen::Tool::Marquee);
    down(p.x(), p.y());
    move(p.x() + 6, p.y());
    move(q.x(), q.y());
    up(q.x(), q.y());
    check(A->range.on(), "the Range tool draws with the left button");
    KeyEvent k;
    k.down = true;
    k.key = Key::Delete;
    A->key(k);
    check(heard(*Q).size() < snap0.size(), "Delete empties the range");
    Q->undo();
    check(A->rangeSel().pids.size() >= 1, "a track's automation goes with it");
    // its lower edge, without the handles: one more track
    A->box()->setOn(false);
    const SkRect rr = A->rangeRect();
    const size_t rows = A->rangeRows().size();
    down(tw.left() + rr.centerX(), tw.top() + rr.bottom() - 2);
    move(tw.left() + rr.centerX(), tw.top() + rr.bottom() + 10);
    move(tw.left() + rr.centerX(), tw.top() + rr.bottom() + 20);
    up(tw.left() + rr.centerX(), tw.top() + rr.bottom() + 20);
    check(A->rangeRows().size() > rows && heard(*Q) == snap0, "the lower edge takes another row");
    down(g.x(), g.y());
    up(g.x(), g.y());
    check(A->range.on(), "a click inside keeps it");
    // straight down: a cutting line
    A->setTool(ui::ArrangeScreen::Tool::Pointer);
    A->setRange({});
    const size_t c0 = Q->tracks[r0].clips.size();
    down(p.x(), p.y(), kShift, 1);
    move(p.x() + 1, p.y() + 40, kShift);
    move(p.x() + 1, p.y() + 60, kShift);
    settle();
    shot("13-cutting-line");
    app.pointer({PointerEvent::Up, p.x() + 1, p.y() + 60, 1, 1, kShift});
    check(Q->tracks[r0].clips.size() == c0 + 1 && !A->range.on(), "drawn straight down it cuts, then it is gone");
    Q->undo();
    A->edited(false);
    A->setTool(ui::ArrangeScreen::Tool::Marquee);
    k.key = Key::Escape;
    A->key(k);
    check(!A->range.on() && A->tool == ui::ArrangeScreen::Tool::Pointer && heard(*Q) == snap0, "Escape takes it away");
    A->edited(false);
  }
  // a linked copy on screen, and a plain copy of it that is on its own
  {
    song::Song* Q = A->song();
    const auto h0 = heard(*Q);
    const size_t u0 = Q->history().undoSteps().size();
    int ti = -1;
    for (size_t i = 0; i < Q->tracks.size() && ti < 0; ++i) if (!Q->tracks[i].hidden && !Q->tracks[i].clips.empty() && Q->tracks[i].clips[0].midi) ti = (int)i;
    const std::string id = Q->tracks[ti].clips[0].id;
    A->view().ppb = 6;
    A->view().x0 = std::max(0.0, Q->tracks[ti].clips[0].start - 8);
    A->select({id}, false);
    app.frame().cmds.run("clip.linkedDup");
    settle();
    shot("16-linked");
    check(clip(*Q, id)->linked && A->selected().size() == 1 && clip(*Q, A->selected()[0])->linked, "Duplicate as linked copy: both carry the chain");
    int a, b;
    Q->findClip(id, a, b);
    const SkRect r = A->timeline()->clipRect(a, b), w = A->timeline()->winRect();
    const float px = w.left() + r.centerX(), py = w.top() + r.centerY();
    A->select({id}, false);
    const size_t n0 = Q->tracks[a].clips.size();
    down(px, py, kShift);
    move(px + 30, py, kShift);
    move(px + 600, py, kShift);
    up(px + 600, py, kShift);
    settle();
    int linked = 0;
    for (auto& c : Q->tracks[a].clips) linked += c.linked;
    check(Q->tracks[a].clips.size() == n0 + 1 && linked == 2, "a Shift-drag makes a plain copy: still two linked (" + std::to_string(linked) + ", " + std::to_string(Q->tracks[a].clips.size() - n0) + " more)");
    check(Q->history().undoSteps().size() == u0 + 2, "two undo steps (" + std::to_string(Q->history().undoSteps().size() - u0) + ")");
    Q->undo();
    Q->undo();
    A->edited(false);
    check(heard(*Q) == h0, "and both can be undone");
    A->view().x0 = 0;
  }
  // the Grid menu (snap.cpp)
  {
    auto& P = app.frame().prefs;
    const double ppb0 = A->view().ppb;
    song::Song* Q = A->song();
    check(A->snap == "auto", "the grid follows the zoom until something else is chosen (" + A->snap + ")");
    A->view().ppb = 100;
    check(eq(A->snapStep(), 0.25), "zoomed in: sixteenths");
    P.set("look.gridTicks", frame::Json(false));
    check(eq(A->snapStep(), 0.5), "sixteenth lines off: snap to what is drawn");
    P.set("look.gridTicks", frame::Json(true));
    A->view().ppb = 12;
    check(eq(A->snapStep(), 1), "zoomed out: beats");
    A->view().ppb = 3;
    check(eq(A->snapStep(), 4), "far out: bars");
    A->view().ppb = 170;
    check(eq(A->snapStep(), 0.125), "close up: 1/32");
    A->view().ppb = 340;
    check(eq(A->snapStep(), 1 / 16.0), "closer: 1/64");
    {  // Smart's sums, without a song
      namespace sm = ui::smart;
      check(eq(sm::pick(10.1, 10, {10.15}, 40, 40).at, 10.15) && eq(sm::pick(10.05, 10, {10.15}, 40, 40).at, 10), "Smart: the nearer of the line and the place wins");
      check(eq(sm::pick(10.3, 10, {10.6}, 40, 40).at, 10), "a place farther than 8 points does not pull");
      check(sm::pick(10.02, 10, {10.03}, 40, 40).which == -1, "a place that looks the same as the line: the line");
      check(eq(sm::keepOrLine(4.4, 4, 4.02, 0.02, 40, 500), 4.02), "10 ms late: played timing stays");
      check(eq(sm::keepOrLine(4.4, 4, 4.12, 0.12, 40, 500), 4), "60 ms late and too little to see: the line");
      check(eq(sm::keepOrLine(4.4, 4, 4.3, 0.3, 40, 500), 4.3) && eq(sm::keepOrLine(4.1, 4, 4.3, 0.3, 40, 500), 4), "an offset you can see: both places, the nearer one wins");
      std::vector<short> mm(200, 0);
      for (int i = 40; i < 100; ++i) { mm[(size_t)i * 2] = -20000; mm[(size_t)i * 2 + 1] = 20000; }
      check(sm::firstHit(mm, 0, 100, 0.005) == 40 && sm::firstHit(mm, 40, 100, 0.005) == -1, "a recording's first hit after silence; none when it starts with it");
    }
    {  // Smart on a real drag: a clip goes to the end of one on another row that lies beside the grid
      A->view().ppb = 40;
      int ra = -1, rb = -1;
      for (size_t t = 0; t < Q->tracks.size() && rb < 0; ++t) {
        const float y = A->rowTop((int)t) - A->view().y0;
        if (Q->tracks[t].hidden || Q->tracks[t].bus || Q->tracks[t].group || Q->tracks[t].clips.empty() || y < 40 || y > A->timeline()->bounds().height() - 120) continue;
        if (ra < 0) ra = (int)t; else rb = (int)t;
      }
      check(rb >= 0, "two rows with clips");
      const auto keep = Q->tracks;
      const std::string held = Q->tracks[(size_t)rb].clips[0].id;
      const song::Clip c0 = Q->tracks[(size_t)ra].clips[0], c1 = Q->tracks[(size_t)rb].clips[0];
      auto place = [&](double start) {  // straight into the song, no undo step: again after each drag
        auto &ca = Q->tracks[(size_t)ra].clips, &cb = Q->tracks[(size_t)rb].clips;
        ca = {c0};
        cb = {c1};
        ca[0].start = 400; ca[0].len = 5.3;
        cb[0].start = start; cb[0].len = 4;
        A->edited(false);
        settle();
      };
      place(412);
      A->view().x0 = 398;
      A->edited(false);
      A->select({}, false);
      settle();
      const size_t u0 = Q->history().undoSteps().size();
      const SkRect tw = A->timeline()->winRect();
      auto grab = [&](double to, uint32_t mods = 0) {  // the clip's start is pulled to `to`, not let go
        const float x = tw.left() + A->timeline()->xOf(clip(*Q, held)->start + 2), y = tw.top() + A->rowTop(rb) - A->view().y0 + 14;
        const float dx = float((to - clip(*Q, held)->start) * 40);
        down(x, y);
        move(x + (dx < 0 ? -5 : 5), y, mods);
        move(x + dx, y, mods);
        settle();
        return SkPoint{x + dx, y};
      };
      SkPoint q = grab(405.36);
      check(A->snapGuide().on && eq(A->snapGuide().at, 405.3) && A->snapGuide().word.empty(), "a line shows the clip it holds to");
      shot("17-smart-clip-end");
      up(q.x(), q.y());
      settle();
      check(eq(clip(*Q, held)->start, 405.3), "Smart: right behind the end of a clip on another row (" + std::to_string(clip(*Q, held)->start) + ")");
      check(!A->snapGuide().on, "the line is gone after the release");
      place(412);
      q = grab(407.9);
      check(!A->snapGuide().on, "on a plain line of the grid nothing is shown");
      up(q.x(), q.y());
      check(eq(clip(*Q, held)->start, 408), "and to the grid where nothing is close");
      place(412);
      A->locate(409.7);
      q = grab(409.75);
      check(A->snapGuide().word == "Playhead" && A->snapGuide().on, "the resting playhead pulls");
      shot("18-smart-playhead");
      up(q.x(), q.y());
      check(eq(clip(*Q, held)->start, 409.7), "to the playhead (" + std::to_string(clip(*Q, held)->start) + ")");
      place(412);
      P.set("arrange.snapSmartPlaces", frame::Json(false));
      q = grab(409.7);
      up(q.x(), q.y());
      check(eq(clip(*Q, held)->start, 409.5) || eq(clip(*Q, held)->start, 410), "switched off it does not pull");
      P.set("arrange.snapSmartPlaces", frame::Json(true));
      place(412);
      place(412.02);  // played a little late
      q = grab(415.1);
      const std::string why = A->snapGuide().word;
      shot("19-smart-timing");
      up(q.x(), q.y());
      check(eq(clip(*Q, held)->start, 415.02) && why.rfind("Keeps its timing", 0) == 0, "a clip played a little late stays as late (" + std::to_string(clip(*Q, held)->start) + ", " + why + ")");
      place(412);
      q = grab(405.37, kAlt);
      check(!A->snapGuide().on, "Alt: free, no line");
      KeyEvent esc;
      esc.down = true;
      esc.key = Key::Escape;
      app.key(esc);
      up(q.x(), q.y());
      while (Q->history().undoSteps().size() > u0) Q->undo();
      Q->tracks = keep;
      A->edited(false);
      A->locate(0);
      A->view().x0 = 0;
      settle();
    }
    A->view().ppb = 40;
    P.set("arrange.snap", frame::Json("1/8T"));
    check(eq(A->snapBeat(1.3, false), 4 / 3.0) && eq(A->snapBeat(1.3, true), 1.3), "1/8 triplets; Alt places freely");
    P.set("arrange.snap", frame::Json("4bar"));
    check(eq(A->snapBeat(20, false), 16) || eq(A->snapBeat(20, false), 32), "four bars");
    P.set("arrange.snap", frame::Json("smp"));
    check(eq(A->snapStep(), Q->bpm / 60 / 48000), "one sample at the song's tempo");
    P.set("arrange.snap", frame::Json("1/4"));
    check(eq(A->snapMove(1.3, 1.1, 4, false), 2), "a moved clip lands on the grid");
    P.set("arrange.snapRelative", frame::Json(true));
    check(eq(A->snapMove(1.3, 1.1, 4, false), 2.3), "relative: it keeps its offset");
    P.set("arrange.snapRelative", frame::Json(false));
    const auto t0 = heard(*Q);
    const double la = Q->loopA, lb = Q->loopB;
    Q->loopA = 1000.3;
    Q->loopB = 1010.6;
    A->sel.clear();
    P.set("arrange.snapEdges", frame::Json(true));
    check(eq(A->snapBeat(1000.4, false), 1000.3), "the loop's edge pulls");
    check(eq(A->snapMove(1000, 6.7, 4, false), 1006.6), "a clip's end sticks to an edge too");
    check(eq(A->snapBeat(1000.7, false), 1001), "farther than 8 points: the grid");
    A->snapHold(true, false);
    check(eq(A->snapBeat(1000.4, false), 1000), "the loop does not pull at itself");
    A->snapHold(false);
    Q->loopA = la;
    Q->loopB = lb;
    P.set("arrange.snapEdges", frame::Json(false));
    {  // a right-click on an empty part of the ruler: the menu opens there
      const SkRect rw = A->ruler()->winRect();
      const float mx = rw.left() + 600, my = rw.top() + 18;
      down(mx, my, 0, 1);
      app.pointer({PointerEvent::Up, mx, my, 1, 1, 0});
      settle();
      ui::View* m = A->window()->topLayer();
      const SkRect r = m ? m->winRect() : SkRect::MakeEmpty();
      check(m && std::fabs(r.left() - mx) < 12 && r.top() < my + 12, "the ruler's Grid menu opens at the pointer (" + std::to_string(r.left()) + ", " + std::to_string(r.top()) + ")");
    }
    shot("14-grid-menu");
    KeyEvent esc;
    esc.down = true;
    esc.key = Key::Escape;
    app.key(esc);
    settle();
    A->view().ppb = 6;
    for (const auto& [id, name] : ui::outsideStyles()) {
      P.set("arrange.gridAfter", frame::Json(id));
      A->view().x0 = std::max(0.0, std::max(Q->endBeat, Q->loopB) * 6 - 300);
      A->edited(false);
      settle();
      shot("15-outside-" + id);
    }
    P.set("arrange.gridAfter", frame::Json("fade"));
    P.set("arrange.snap", frame::Json("auto"));
    A->snapMenu({600, 60});
    settle();
    shot("20-smart-menu");
    app.key(esc);
    settle();
    A->view().ppb = ppb0;
    A->view().x0 = 0;
    A->edited(false);
    settle();
    check(heard(*Q) == t0, "none of it touched the song");
  }
  // insert several bars, scenes as a song
  const double e0 = A->song()->endBeat;
  A->locate(0);
  app.frame().cmds.run("arr.insertSeveral");
  settle();
  type("3");
  check(eq(A->song()->endBeat, e0 + 12), "three bars inserted at the start");
  A->undo();
  {  // Insert silence: how much in bars, beats or seconds, as long as something else, and where
    using V = ui::SilenceView;
    check(eq(V::amount("4", V::Bars), 4) && eq(V::amount(" 2,5 ", V::Bars), 2.5) && eq(V::amount("1:30", V::Seconds), 90) && eq(V::amount("0.125", V::Beats), 0.125) &&
          V::amount("1:30", V::Bars) == 0 && V::amount("", V::Bars) == 0 && V::amount("four", V::Bars) == 0 && V::amount("-2", V::Bars) == 0 && V::amount(".", V::Bars) == 0,
          "Insert silence reads 4, 2,5 and 1:30, and nothing else");
    auto find = [&](const std::string& what) {
      ui::View* hit = nullptr;
      std::function<void(ui::View*)> walk = [&](ui::View* v) { if (!hit && !v->hidden() && v->describe() == what) hit = v; for (auto& c : v->children()) walk(c.get()); };
      const auto& L = app.ui().layers();
      for (auto it = L.rbegin(); it != L.rend() && !hit; ++it) walk(*it);
      return hit;
    };
    auto press = [&](const std::string& what) {
      ui::View* v = find(what);
      if (!v) { check(false, "there is no \"" + what + "\""); return; }
      const SkRect r = v->winRect();
      move(r.centerX(), r.centerY());
      down(r.centerX(), r.centerY());
      up(r.centerX(), r.centerY());
      settle();
    };
    auto open = [&](const char* id) { app.frame().cmds.run(id); settle(); return static_cast<V*>(find("Insert silence")); };
    A->setRange({});
    A->loopRange(0, 0);
    A->locate(16);
    const auto h0 = heard(*A->song());
    const std::string n0 = names(*A->song());
    const double end = A->song()->endBeat;
    auto moved = [&](double at, double by) {  // every note from `at` on starts `by` later, the others stay
      std::set<std::pair<long, int>> w;
      for (auto& [b, p] : h0) w.insert({b >= std::lround(at * 1000) ? b + std::lround(by * 1000) : b, p});
      const auto h = heard(*A->song());
      if (h.size() != w.size()) return false;
      for (auto x = h.begin(), y = w.begin(); x != h.end(); ++x, ++y) if (std::labs(x->first - y->first) > 1 || x->second != y->second) return false;
      return true;
    };
    V* v = open("time.insert");
    check(v && v->length() == 16 && eq(v->at(), 16), "the key without a range opens the window: 4 bars at the playhead");
    shot("15-silence");
    type("2");
    check(!find("Insert silence") && moved(16, 8) && eq(A->song()->endBeat, end + 8), "2 and Enter: two bars at the playhead, every track moves");
    A->undo();
    check(heard(*A->song()) == h0 && names(*A->song()) == n0, "one undo step");
    v = open("time.silence");
    press("Seconds");
    press("8");
    const double bpm = A->song()->bpm;
    check(v && eq(v->length(), 8 * bpm / 60), "Seconds and 8: eight seconds at the song's tempo");
    press("Start of the song");
    shot("16-silence-seconds");
    press("Insert");
    check(moved(0, 8 * bpm / 60) && !find("Insert silence"), "Insert at the start of the song");
    A->undo();
    open("time.silence");
    press("Beats");
    press("8");
    KeyEvent en;
    en.down = true;
    en.key = Key::Enter;
    app.key(en);
    settle();
    check(moved(16, 8) && !find("Insert silence"), "a press on Beats and 8, then Enter: eight beats");
    A->undo();
    v = open("time.silence");
    TextEvent te;
    te.utf8 = "x";
    app.text(te);
    settle();
    press("Insert");
    check(v && find("Insert silence") && heard(*A->song()) == h0, "what is no length inserts nothing, the window stays");
    press("Cancel");
    check(!find("Insert silence") && heard(*A->song()) == h0, "Cancel");
    // a range: at once by the key, offered in the window
    const std::string row = A->song()->tracks[0].id + "|";
    A->setRange({32, 42, row, row});
    v = open("time.silence");
    press("Range");
    check(v && eq(v->length(), 10) && eq(v->at(), 32) && v->field->value() == "2.5", "as long as the range, at the range");
    press("Cancel");
    check(!open("time.insert") && moved(32, 10), "the key with a range: at once, as long as the range");
    A->undo();
    A->setRange({});
    // a section's right-click menu
    app.frame().prefs.set("arrange.sections", frame::Json(true));
    A->setSectionRow(true);
    settle();
    const song::Section s1 = A->song()->sections[1];
    const size_t count = A->song()->sections.size();
    auto menu = [&] { A->view().x0 = 0; A->viewChanged(); settle(); A->sectionMenu(1, s1.start, {400, 200}); settle(); };
    menu();
    shot("17-section-menu");
    press("Duplicate time");
    check(A->song()->sections.size() == count + 1 && A->song()->sections[2].name == s1.name && eq(A->song()->sections[2].start, s1.start + s1.len) && eq(A->song()->endBeat, end + s1.len), "Duplicate time on a section");
    A->undo();
    menu();
    press("Delete time");
    check(A->song()->sections.size() == count - 1 && eq(A->song()->endBeat, end - s1.len), "Delete time on a section");
    A->undo();
    menu();
    press("Copy time");
    check(heard(*A->song()) == h0 && eq(A->rangeClipLen(), s1.len) && !A->range.on(), "Copy time on a section changes nothing");
    menu();
    press("Paste time after it");
    {
      const auto& L = A->song()->sections;
      check(L.size() == count + 1 && L[2].name == s1.name && eq(L[2].start, s1.start + s1.len) && eq(L[2].len, s1.len) && eq(A->song()->endBeat, end + s1.len), "Paste time after it: the music and the section's name (" + names(*A->song()) + ")");
      const auto h = heard(*A->song());
      size_t had = 0, got = 0;
      for (auto& [b, p] : h0) if (b >= std::lround(s1.start * 1000) && b < std::lround((s1.start + s1.len) * 1000)) { ++had; got += h.count({b + std::lround(s1.len * 1000), p}); }
      check(had && got == had, "its notes are in the copy (" + std::to_string(got) + " of " + std::to_string(had) + ")");
    }
    A->undo();
    check(heard(*A->song()) == h0 && names(*A->song()) == n0, "one undo step takes the paste back");
    menu();
    press("Cut time");
    check(A->song()->sections.size() == count - 1 && eq(A->song()->endBeat, end - s1.len) && eq(A->cursor(), s1.start), "Cut time on a section closes the gap");
    app.frame().cmds.run("time.paste");
    settle();
    check(heard(*A->song()) == h0 && names(*A->song()) == n0, "Paste time puts it back as it was (" + names(*A->song()) + ")");
    while (names(*A->song()) != n0 || heard(*A->song()) != h0) if (!A->song()->undo()) break;
    A->edited(true);
    settle();
  }
  // ---- loops kept by name in the ruler, and the list of every named place
  {
    ui::ArrRuler* R = A->ruler();
    A->view().x0 = 0;
    A->view().ppb = 8;
    A->viewChanged();
    A->locate(100);
    settle();
    const SkRect w = R->winRect();
    auto X = [&](double b) { return w.left() + float((b - A->view().x0) * A->view().ppb); };
    const float top = w.top() + 2, mid = w.top() + 11;  // the bracket; the loop's band
    auto kept = [&] { std::string r; char b[64]; for (auto& k : A->song()->loops) { std::snprintf(b, sizeof b, "%s:%g-%g ", k.name.c_str(), k.a, k.b); r += b; } return r; };
    auto press1 = [&](float x, float y, uint32_t m = 0, int button = 0, int clicks = 1) { move(x, y, m); down(x, y, m, button, clicks); app.pointer({PointerEvent::Up, x, y, button, clicks, m}); settle(); };
    auto key = [&](Key k) { KeyEvent e; e.down = true; e.key = k; app.key(e); settle(); };
    auto word = [&](const std::string& s) { TextEvent te; te.utf8 = s; app.text(te); };
    auto find = [&](const std::string& what) {
      ui::View* hit = nullptr;
      std::function<void(ui::View*)> walk = [&](ui::View* v) { if (!hit && !v->hidden() && v->describe() == what) hit = v; for (auto& c : v->children()) walk(c.get()); };
      const auto& L = app.ui().layers();
      for (auto it = L.rbegin(); it != L.rend() && !hit; ++it) walk(*it);
      return hit;
    };
    auto choose = [&](const std::string& what) {
      ui::View* v = find(what);
      check(v != nullptr, "the menu has \"" + what + "\"");
      if (!v) return;
      const SkRect r = v->winRect();
      press1(r.centerX(), r.centerY());
    };
    A->loopRange(8, 24);
    settle();
    press1(X(16), mid, kPrimary);
    check(A->nameField() && kept().empty() && A->song()->loopOn, "Cmd / Ctrl + click on the loop: a field at its start, looping stays on");
    if (A->nameField()) check(std::fabs(A->nameField()->winRect().left() - X(8)) < 1.5f, "the field stands at the loop's start");
    shot("18-loop-name");
    key(Key::Escape);
    check(!A->nameField() && kept().empty(), "Escape keeps nothing");
    press1(X(16), mid, kPrimary);
    key(Key::Enter);
    check(!A->nameField() && kept() == "Loop 1:8-24 ", "Enter keeps the loop by its first name (" + kept() + ")");
    press1(X(16), mid, kPrimary);
    word("Hook");
    key(Key::Enter);
    check(kept() == "Hook:8-24 ", "the same loop again: renamed, not kept twice; the old name was selected (" + kept() + ")");
    // the old functions of the loop
    press1(X(16), mid);
    const bool off = !A->song()->loopOn;
    press1(X(16), top);
    check(off && A->song()->loopOn, "a click on the loop is on / off as before, on its edge line too");
    down(X(16), mid, kPrimary); move(X(17), mid, kPrimary); move(X(20), mid, kPrimary); up(X(20), mid, kPrimary);
    settle();
    check(eq(A->song()->loopA, 12) && eq(A->song()->loopB, 28) && !A->nameField(), "a drag moves it, with the key too");
    press1(X(20), mid, 0, 0, 2);
    check(A->playing(), "a double-click on the loop plays from there, as before");
    A->stop();
    A->locate(100);
    A->loopRange(60, 64);
    app.frame().cmds.run("loop.keep");
    settle();
    check(A->nameField() != nullptr, "the command opens the field too");
    word("Fill");
    key(Key::Enter);
    A->loopRange(32, 48);
    settle();
    app.pointer({PointerEvent::Move, X(30), mid + 60, 0, 1, 0});
    settle();
    shot("19-kept");
    // under the pointer: its name
    move(X(20), top);
    settle();
    check(!R->keptHot().empty() && A->song()->loops[0].id == R->keptHot(), "a bracket under the pointer shows its name");
    shot("20-kept-hover");
    move(X(20), mid);
    settle();
    check(R->keptHot().empty(), "below it the ruler is the ruler");
    press1(X(20), top);
    check(A->song()->loopOn && eq(A->song()->loopA, 8) && eq(A->song()->loopB, 24) && eq(A->cursor(), 100), "a click on the bracket: it is the loop, looping on, the playhead stays");
    A->undo();
    A->loopRange(32, 48);
    down(X(20), top); move(X(21), top); move(X(30), top); up(X(30), top);
    settle();
    check(eq(A->song()->loopA, 20) && std::fabs(A->song()->loopB - 30) <= 2, "a drag that starts on a bracket draws a loop as everywhere");
    A->loopRange(32, 48);
    // its menu
    auto menu = [&] { press1(X(20), top, 0, 1); };
    menu();
    shot("21-kept-menu");
    choose("Rename…");
    word("Verse");
    key(Key::Enter);
    check(kept() == "Verse:8-24 Fill:60-64 ", "Rename (" + kept() + ")");
    menu();
    choose("Loop it");
    check(A->song()->loopOn && eq(A->song()->loopA, 8), "Loop it");
    A->loopRange(32, 48);
    const size_t had = A->song()->sections.size();
    menu();
    choose("Make section");
    {
      const int i = A->song()->sectionAt(9);
      check(i >= 0 && A->song()->sections[i].name == "Verse" && eq(A->song()->sections[i].start, 8) && eq(A->song()->sections[i].len, 16), "Make section");
      bool apart = true;
      const auto& L = A->song()->sections;
      for (size_t k = 0; k + 1 < L.size(); ++k) apart = apart && L[k].start + L[k].len <= L[k + 1].start + 1e-6;
      check(apart, "no two sections lie over each other");
    }
    A->undo();
    check(A->song()->sections.size() == had, "one undo step");
    A->song()->editTime(0, 0, 4);
    A->edited(true);
    check(kept() == "Verse:12-28 Fill:64-68 ", "time inserted before them moves both (" + kept() + ")");
    A->undo();
    settle();
    // the list
    A->song()->addMarker("Drop", 40);
    A->edited(false);
    settle();
    const SkRect lb = A->corner()->button(3).makeOffset(A->corner()->winRect().left(), A->corner()->winRect().top());
    check(A->corner()->winRect().right() <= A->archiveButton()->winRect().left() && A->archiveButton()->winRect().right() <= w.left(), "the list button has its place over the track headers");
    press1(lb.centerX(), lb.centerY());
    auto* list = static_cast<ui::PlacesList*>(find("Places"));
    check(list && app.ui().layers().back() == list, "the button opens the list");
    if (list) {
      const auto L = list->rows();
      bool order = true;
      int mk = -1, lp = -1;
      for (size_t i = 0; i < L.size(); ++i) {
        order = order && (!i || L[i - 1].a <= L[i].a);
        if (L[i].name == "Drop") mk = (int)i;
        if (L[i].name == "Verse" && L[i].kind == ui::Place::Loop) lp = (int)i;
      }
      check(order && L.size() == A->song()->sections.size() + A->song()->markers.size() + 2, "every section, marker and kept loop, by position (" + std::to_string(L.size()) + ")");
      const song::Section& s0 = A->song()->sections[0];
      const auto first = std::find_if(L.begin(), L.end(), [](const ui::Place& p) { return p.kind == ui::Place::Section; });
      check(first != L.end() && first->name == s0.name && first->bars == "1 to " + std::to_string((int)std::lround(s0.len / 4) + 1) && first->what == std::to_string((int)std::lround(s0.len / 4)) + " bars", "a section's row says its bars (" + first->bars + ", " + first->what + ", " + first->time + ")");
      check(mk >= 0 && L[mk].bars == "11" && L[mk].what == "marker" && lp >= 0 && L[lp].bars == "3 to 7" && L[lp].what == "loop", "so do a marker and a kept loop");
      move(list->rowRect(std::max(lp, 0)).centerX(), list->rowRect(std::max(lp, 0)).centerY());
      settle();
      shot("22-places");
      const SkRect m = list->rowRect(std::max(mk, 0));
      press1(m.centerX(), m.centerY());
      check(!find("Places") && eq(A->cursor(), 40), "a click on a marker goes there, the list closes");
      A->play(100);
      settle(0.2);
      app.frame().cmds.run("arr.places");
      settle();
      list = static_cast<ui::PlacesList*>(find("Places"));
      check(list != nullptr, "the command opens it");
      if (list) {
        const SkRect r = list->rowRect(std::max(lp, 0));
        press1(r.centerX(), r.centerY());
        check(A->song()->loopOn && eq(A->song()->loopA, 8) && eq(A->song()->loopB, 24) && A->playing() && A->beatNow() < 24, "a kept loop while playing: it is the loop, the song goes on from its start (" + std::to_string(A->beatNow()) + ")");
      }
      A->stop();
      app.frame().cmds.run("arr.places");
      settle();
      key(Key::Down);
      key(Key::Enter);
      check(!find("Places") && eq(A->cursor(), L[0].a), "the arrow keys and Enter do it too");
      app.frame().cmds.run("arr.places");
      settle();
      list = static_cast<ui::PlacesList*>(find("Places"));
      if (list) {
        const SkRect r = list->rowRect(std::max(lp, 0));
        press1(r.centerX(), r.centerY(), 0, 1);
        check(find("Make section") != nullptr, "a right-click on a row has its menu");
      }
      choose("Remove");
      check(kept() == "Fill:60-64 ", "Remove (" + kept() + ")");
    }
    app.ui().closeLayersAbove(nullptr);
    settle();
  }

  fn::liveParts = true;  // from here on the Clips view, which is put away for now
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  settle();
  shot("6-clips-bar");
  S = A->song();
  S->scenesFromSections();
  std::string any;
  for (auto& t : S->tracks) if (any.empty() && !t.bus && t.kind != "audio" && !t.clips.empty()) any = t.id;
  std::string scene;  // the dock's own scenes stay out of the layout
  for (auto& c : S->ses.scenes) if (scene.empty() && !song::Session::isDock(c)) scene = c.id;
  S->newSlotClip(any, scene, 8);
  const size_t secs = S->sections.size();
  size_t laid = 0;  // every scene that holds a loop becomes a section
  for (auto& c : S->ses.scenes) {
    bool any1 = false;
    for (auto& t : S->tracks) any1 |= !song::Session::isDock(c) && S->ses.slot(t.id, c.id);
    laid += any1;
  }
  A->layOutScenes(8);
  settle();
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement && A->song()->sections.size() == secs + laid, "the scenes laid out: the arrangement shows it");
  shot("7-scenes");

  std::printf("%d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
