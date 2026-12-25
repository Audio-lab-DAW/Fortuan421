// Fortuan Native: Live with parts (song/parts.cpp, song/live_play.h; docs/native-ui/live-engine.md), headless.
//   fortuan_native_parts_test --out DIR [--engine 0 | tempo]   (0: without 421Thalamus, tempo: only the part with a tempo change; exit code 0 = every check passed)
// The song's side (parts beside the song, rules, old scenes and Live pages, undo, saving, exports), Live on the test clock, the
// commands in the app, and with the engine built the app with 421Thalamus: what is played there against the same song written out.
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
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/live_play.h"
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
const song::Section* named(const song::Song& S, const std::string& n) { for (auto& s : S.sections) if (s.name == n) return &s; return nullptr; }
int at(const song::Song& S, const std::string& n) { for (size_t i = 0; i < S.sections.size(); ++i) if (S.sections[i].name == n) return (int)i; return -1; }
std::string clipsOf(const song::Song& S, int t) {  // "start+len ..." in time order
  std::vector<std::pair<double, double>> v;
  for (auto& c : S.tracks[(size_t)t].clips) v.push_back({c.start, c.len});
  std::sort(v.begin(), v.end());
  std::string r;
  for (auto& [s, l] : v) r += (r.empty() ? "" : " ") + n3(s) + "+" + n3(l);
  return r;
}

void model(const std::string& dir) {
  song::Song S;
  S.openValue(songValue(), "model");
  const std::string scene0 = S.sceneJson(48000, dir), live0 = S.sceneJsonLive(48000, dir);
  check(eq(S.endBeat, 16) && eq(S.allEnd, 16) && S.sideFrom >= song::Song::kNoSide, "a song without parts beside it");
  int c = S.addSidePart("C", 8);
  check(c >= 0 && S.sections[(size_t)c].side && eq(S.sections[(size_t)c].start, 20) && eq(S.sideFrom, 20), "a new part stands 2 bars behind the song's end (" + n3(S.sideFrom) + ")");
  const int d = S.addSidePart("D", 4);
  check(d >= 0 && eq(S.sections[(size_t)d].start, 32), "the next one a bar behind it");
  S.pasteClips({parse(clip("c1", 0, 8, 72, 1))}, {0}, 20, 0);
  check(eq(S.endBeat, 16) && eq(S.allEnd, 36), "the song's end stays, " + n3(S.endBeat) + "; everything ends at " + n3(S.allEnd));
  check(S.sceneJson(48000, dir) == scene0 && S.sceneJsonLive(48000, dir) == live0, "an export and normal Play know nothing of a clip in it");
  S.playSides = true;
  check(S.sceneJsonLive(48000, dir) != live0 && S.sceneJson(48000, dir) == scene0, "while Live is on the engine has it, an export never");
  S.playSides = false;
  check(S.trackClipsJson("t1").find("\"p\":72") == std::string::npos, "nor a track sent alone");

  // the song grows into them
  const size_t steps = S.history().undoSteps().size();
  S.pasteClips({parse(clip("long", 0, 12, 48, 1))}, {0}, 12, 1);
  check(eq(S.endBeat, 24) && eq(S.sideFrom, 32) && eq(named(S, "D")->start, 44), "a longer song moves them on by whole bars (" + n3(S.sideFrom) + ")");
  check(clipsOf(S, 0).find("32.000+8.000") != std::string::npos && S.history().undoSteps().size() == steps + 1, "with their clips, in one undo step: " + clipsOf(S, 0));
  S.undo();
  check(eq(S.sideFrom, 20) && clipsOf(S, 0).find("20.000+8.000") != std::string::npos, "and undo brings them back");
  // a drag over them: nothing moves until it ends
  const std::string bid = S.tracks[1].clips[1].id;
  S.setClipEdges(bid, 4, 14, true);
  S.setClipEdges(bid, 4, 20, true);
  const bool still = eq(S.sideFrom, 20);
  S.endGesture();
  check(still && eq(S.sideFrom, 32), "while a clip's end is dragged into them they stand, then they move");
  S.undo();
  check(eq(S.sideFrom, 20) && eq(S.tracks[1].clips[1].len, 8), "one undo step takes both back");

  // rules, glide, what later tasks keep
  c = at(S, "C");
  check(S.setPartRule(c, 4, true) && S.sections[(size_t)c].times == 4 && S.sections[(size_t)c].thenStop, "a rule: four times, then stop");
  S.setPartGlide(c, 2);
  S.setPartValue(c, "snap", parse("{\"t:t1:vol\":0.3}"), "Store in this part");
  check(eq(S.sections[(size_t)c].glide, 2) && eq(S.partValue(c, "snap").get("t:t1:vol").num(), 0.3), "a glide and a snapshot are kept with it");
  const std::string f = dir + "/model.421";
  std::string err;
  song::Song R;
  check(S.save(f, err) && R.open(f, err), "saved and opened again " + err);
  const song::Section* rc = named(R, "C");
  check(rc && rc->side && rc->times == 4 && rc->thenStop && eq(rc->glide, 2) && rc->id == S.sections[(size_t)c].id && clipsOf(R, 0) == clipsOf(S, 0), "with everything");
  check(S.setPartRule(c, 0, false) && S.sections[(size_t)c].times == 0, "round and round again");

  // a copy beside the song, into the song, away
  const int k = S.copyBeside(at(S, "B"), "B2");
  check(k >= 0 && S.sections[(size_t)k].side && eq(S.sections[(size_t)k].start, 40) && eq(S.sections[(size_t)k].len, 8) && S.sections[(size_t)k].id != "sB" && eq(S.endBeat, 16),
        "a copy of B stands beside the song, behind the others");
  check(clipsOf(S, 0).find("40.000+8.000") != std::string::npos && clipsOf(S, 1).find("40.000+8.000") != std::string::npos, "with the clips of both tracks: " + clipsOf(S, 0));
  const size_t before = S.history().undoSteps().size();
  check(S.sideIntoSong(at(S, "C"), 4) && !named(S, "C")->side && eq(named(S, "C")->start, 4) && eq(named(S, "B")->start, 12), "a part goes into the song, what follows moves back");
  check(eq(S.endBeat, 20) && S.sideFrom > S.endBeat && clipsOf(S, 0).rfind("0.000+4.000 4.000+8.000 12.000+8.000", 0) == 0 && S.history().undoSteps().size() == before + 1, "its clips too, one undo step: " + clipsOf(S, 0));
  S.undo();
  const std::string one = clipsOf(S, 0);
  check(S.removePart(at(S, "B2")) && at(S, "B2") < 0 && clipsOf(S, 0).find("40.000") == std::string::npos && clipsOf(S, 0).size() < one.size(), "removed: the part and its clips");
  check(S.partOrder().size() == S.sections.size() && S.sections[(size_t)S.partOrder().back()].name == "D", "the row: the song's parts, then those beside it");
  const int e = S.addSection("Late", 60, 4);
  check(e >= 0 && S.sections[(size_t)e].side, "a section marked behind them is one of them");

  // a track recorded as a whole (frozen, bounced): the song and every part beside it have a piece of their own
  song::Song F;
  F.openValue(songValue(), "frozen");
  F.writeAudio(dir + "/frozen", err);  // the song's folder for its sounds
  F.addSidePart("C", 8);
  F.addSidePart("D", 4);
  F.pasteClips({parse(clip("c1", 0, 8, 72, 1))}, {0}, F.sideFrom, 0);
  const std::vector<float> tone(48000 * 18, 0.1f);  // 36 beats
  const std::string buf = F.addAudio(tone, tone, 48000, err);
  const std::string plain = clipsOf(F, 0);
  check(!buf.empty() && F.freezeTrack(0, song::Song::Render::Post, buf, 0) && eq(F.sideFrom, 20) && clipsOf(F, 0) == "0.000+20.000 20.000+12.000 32.000+4.000",
        "a frozen track is cut at the parts beside the song, they stay where they are: " + clipsOf(F, 0) + " " + err);
  F.pasteClips({parse(clip("long", 0, 12, 48, 1))}, {0}, 12, 1);
  check(eq(F.sideFrom, 32) && F.unfreezeTrack(0) && clipsOf(F, 0) == "0.000+4.000 4.000+8.000 32.000+8.000", "and its own clips come back where the part is by then: " + clipsOf(F, 0));

  // a lane does not run from the song into a part beside it
  song::Song L;
  L.openValue(songValue(",\"pauto\":{\"t:t1:vol\":[{\"b\":0,\"v\":0.2},{\"b\":8,\"v\":0.4}]}"), "lane");
  const std::string own = L.autoListJson();
  L.addSidePart("C", 8);
  L.addSidePart("D", 4);
  auto p = L.pauto["t:t1:vol"];
  song::Pt q;
  q.b = 24; q.v = 0.9;
  p.push_back(q);
  L.setPoints(0, "p:t:t1:vol", "", p, false);
  const fm::Value lane = parse(L.autoListJson()).at(0).get("pts");
  std::string got;
  for (size_t i = 0; i < lane.size(); i += 3) got += n3(lane.at(i).num()) + ":" + n3(lane.at(i + 1).num()) + " ";
  check(got.rfind("0.000:0.200 8.000:0.400 20.000:0.400 20.000:0.900 24.000:0.900 32.000:0.900 32.000:", 0) == 0, "its value steps at the parts' starts: " + got);
}

void old(const std::string& dir) {
  // two scenes (3 bars against 4 on t1 and t2; one with a rule), a docked loop, two Live pages (one empty), a parked clip
  auto slot = [](const std::string& id, double l, int p, const std::string& more = "") { std::string c = clip(id, 0, l, p, 1); return c.insert(c.size() - 1, more); };
  const std::string more = ",\"ses\":{\"q\":4,\"sc\":[{\"id\":\"s1\",\"n\":\"Verse loops\"},{\"id\":\"s2\",\"n\":\"Drop\"},{\"id\":\"s3\",\"n\":\"Dock 1\",\"dock\":true},{\"id\":\"s4\",\"n\":\"Empty\"}],\"sl\":{\"t1\":{\"s1\":" +
      slot("x1", 12, 40, ",\"pm\":\"tog\"") + ",\"s2\":" + slot("x2", 8, 41, ",\"fa\":{\"a\":\"next\",\"n\":2}") + "},\"t2\":{\"s1\":" + slot("x3", 16, 50) + ",\"s3\":" + slot("x4", 2, 51) + "}}}" +
      ",\"live\":{\"on\":0,\"cur\":0,\"pg\":[{\"id\":\"A\",\"n\":\"Set one\",\"bars\":8,\"t\":{\"t1\":[" + clip("y1", 4, 8, 42, 1) + "],\"t2\":[" + clip("y2", 28, 8, 43, 1) + "]}},{\"id\":\"B\",\"bars\":4,\"t\":{}}]}" +
      ",\"shelf\":[{\"id\":\"p1\",\"tr\":\"t1\",\"b\":-4,\"yo\":10,\"c\":" + clip("z1", 0, 4, 44, 1) + "}]";
  song::Song S;
  S.openValue(songValue(more), "old");
  const std::string scene0 = S.sceneJson(48000, dir), ses0 = fm::json::toText(S.value().get("ses")), shelf0 = fm::json::toText(S.value().get("shelf"));
  const size_t shelf = S.shelf.size(), secs = S.sections.size();
  const int n = S.partsFromOld();
  check(n == 4 && S.sections.size() == secs + 4, "every scene, page and docked loop with something in it is a part now (" + std::to_string(n) + ")");
  const song::Section *v = named(S, "Verse loops"), *d = named(S, "Drop"), *g = named(S, "Set one"), *k = named(S, "x4");
  check(v && d && g && k && v->side && d->side && g->side && k->side, "with its name, a docked loop with the clip's");
  if (!v || !d || !g || !k) return;
  auto in = [&](const song::Section* s, int t) { std::string r; for (auto& c : S.tracks[(size_t)t].clips) if (c.start >= s->start - 1e-6 && c.start < s->start + s->len) r += (r.empty() ? "" : " ") + n3(c.start - s->start) + "+" + n3(c.len); return r; };
  check(eq(v->len, 48) && in(v, 0) == "0.000+12.000 12.000+12.000 24.000+12.000 36.000+12.000" && in(v, 1) == "0.000+16.000 16.000+16.000 32.000+16.000", "loops of 3 and 4 bars make a part of 12: " + in(v, 0));
  check(eq(d->len, 8) && in(d, 0) == "0.000+8.000" && in(d, 1).empty() && d->times == 2 && !d->thenStop, "a loop that went on after two rounds is a rule");
  check(eq(g->len, 32) && in(g, 0) == "4.000+8.000" && in(g, 1) == "28.000+4.000", "a Live page keeps its places and ends where it ended: " + in(g, 1));
  check(eq(k->len, 4) && in(k, 1) == "0.000+2.000 2.000+2.000", "a docked loop of two beats fills a bar");
  check(v->start < d->start && d->start < g->start && g->start < k->start, "scenes, pages, loops");
  bool notes = true;
  std::map<std::string, int> ids;
  for (auto& t : S.tracks) for (auto& c : t.clips) { ++ids[c.id]; notes = notes && !c.notes.empty(); }
  for (auto& [id, m] : ids) notes = notes && m == 1;
  check(notes, "every clip has its notes and an id of its own");
  check(S.shelf.size() == shelf && shelf0 == fm::json::toText(S.value().get("shelf")) && ses0 == fm::json::toText(S.value().get("ses")), "parked clips and the scenes themselves are still in the song");
  check(S.sceneJson(48000, dir) == scene0 && !S.canUndo() && !S.dirty(), "the song plays as before; no undo step, nothing to save");
  check(S.partsFromOld() == 0, "only once");
  std::string err;
  song::Song R;
  check(S.save(dir + "/old.421", err) && R.open(dir + "/old.421", err) && R.partsFromOld() == 0 && R.sections.size() == secs + 4, "also after it was saved " + err);
}

// Live on the test clock, a frame every 1/60 s
void clocked() {
  song::Song S;
  S.openValue(songValue(), "clock");
  S.addSidePart("C", 4);
  auto e = song::makeSimEngine();
  e->loadScene(S.sceneLive(48000, ""), "", true, [](bool, std::string) {});
  e->poll();
  song::LivePlay L;
  L.bind(&S, e.get());
  double now = 0, beat = 0;
  int reloads = 0, stops = 0;
  std::vector<std::string> rounds;
  L.start = [&](double b) { b = L.playFrom(b); e->play(b); L.transport = true; };
  L.stop = [&] { ++stops; e->stop(); L.transport = false; L.stopped(); };
  L.reload = [&] { ++reloads; };
  L.locate = [&](double b) { beat = b; };
  L.onRound = [&](const std::string& p, int r, double) { const int i = S.partById(p); rounds.push_back((i < 0 ? std::string("-") : S.sections[(size_t)i].name) + std::to_string(r)); };
  auto run = [&](double beats) { for (const double z = now + beats * 0.5; now < z - 1e-9;) { now += 1 / 60.0; if (e->playing()) { beat = e->beat(now); L.update(); } } };
  auto name = [&](const std::string& id) { const int i = S.partById(id); return i < 0 ? std::string("-") : S.sections[(size_t)i].name; };
  auto id = [&](const std::string& n) { return S.sections[(size_t)at(S, n)].id; };
  S.nameParts();

  check(L.launch(id("A"), 0) && L.on() && e->playing() && name(L.part()) == "A" && reloads == 1, "a part starts while the song stands: Live goes on");
  run(6);
  check(beat < 4 && name(L.part()) == "A" && L.now().pass == 2, "A goes round (" + n3(beat) + ")");
  L.launch(id("B"), beat);
  check(name(L.waiting()) == "B" && name(L.part()) == "A" && L.left() > 0 && L.left() < 2.1, "B waits for the next bar, " + n3(L.left()) + " beats");
  run(3);
  check(name(L.part()) == "B" && L.waiting().empty() && beat >= 4 && beat < 6, "and takes over (" + n3(beat) + ")");
  L.launch(id("C"), beat);
  L.launch(id("C"), beat);
  check(L.waiting().empty() && L.left() < 0, "clicked again: nothing waits");
  run(8);
  check(name(L.part()) == "B", "B goes round");
  for (int i = 0; i < 120; ++i) L.launch(id("C"), beat);  // changing your mind often, within a frame
  const double bWas = beat;
  run(1);
  check(name(L.part()) == "B" && L.waiting().empty() && beat != bWas, "a part called and called off sixty times: it goes on, and the place is known");
  // in the middle of B: on the bar, not at its end
  while (!(beat > 4.5 && beat < 6)) run(0.1);
  L.launch(id("C"), beat);
  run(3.6);
  check(name(L.part()) == "C" && beat >= S.sideFrom, "C, beside the song, takes over at B's second bar");
  L.setWhen("end");
  check(L.when() == "end" && S.liveWhen() == "end", "a part takes over at the end of the one before");
  while (!(beat - S.sideFrom < 1)) run(0.1);
  L.launch(id("B"), beat);
  run(2);
  const bool waits = name(L.part()) == "C";
  run(2.1);
  check(waits && name(L.part()) == "B", "not before");
  L.setWhen("now");
  L.launch(id("A"), beat);
  run(0.1);
  check(name(L.part()) == "A" && beat < 0.5, "at once");
  L.setWhen("beat");
  run(0.3);
  L.launch(id("B"), beat);
  run(1.1);
  check(name(L.part()) == "B", "on the next beat");
  L.setWhen("bar");

  // held
  while (!(beat > 4.1 && beat < 4.6)) run(0.1);
  check(L.hold("t2", true) && L.held("t2") && L.heldPart("t2") == id("B"), "a track is held in B");
  L.launch(id("A"), beat);
  run(9);
  double h = -1;
  const bool is = L.heldBeat("t2", h);
  check(is && name(L.part()) == "A" && h >= 4 && h < 12 && !L.held("t1"), "the others play A, it goes on round B (" + n3(h) + ")");
  const double was = h;
  run(2);
  L.heldBeat("t2", h);
  check(eq(std::fmod(h - was + 8, 8), 2, 0.05), "without a jump");
  L.hold("t2", false);
  check(!L.anyHeld() && !L.heldBeat("t2", h), "let go");

  // rules: A twice, then B once, then C and stop
  L.stop();
  stops = 0;
  S.setPartRule(at(S, "A"), 2, false);
  S.setPartRule(at(S, "B"), 1, false);
  S.setPartRule(at(S, "C"), 1, true);
  L.refresh();
  rounds.clear();
  L.launch(id("A"), 0);
  check(name(L.following()) == "B" && L.waiting().empty(), "the rule's part comes next, nobody chose it");
  run(25);
  std::string r;
  for (auto& x : rounds) r += x + " ";
  check(stops == 1 && !e->playing() && r.rfind("A2 B1 C1", r[1] == '1' ? 3 : 0) != std::string::npos, "A twice, B, C, stop: " + r);
  check(L.on() && name(L.part()) == "C", "Live stays on, C is the part that stopped");

  // edits while it plays
  S.setPartRule(at(S, "A"), 0, false);
  S.setPartRule(at(S, "B"), 0, false);
  L.launch(id("A"), 0);
  run(1);
  S.setSections({{at(S, "B"), 4, 4, "", 0}}, "Resize");
  L.refresh();
  L.launch(id("B"), beat);
  run(8);
  check(name(L.part()) == "B" && beat >= 4 && beat < 8, "a part made shorter goes round what it is now");
  S.removeSection(at(S, "B"));
  L.refresh();
  run(5);
  check(L.on() && L.part().empty() && beat >= 4 && beat < 8, "its section deleted: the same bars go round");
  // leaving
  const double b0 = beat;
  L.setOn(false, beat);
  run(1);
  check(!L.on() && std::fabs(e->beat(now) - b0 - 1) < 0.1, "Live off: the song plays on from there");
  L.launch(id("C"), beat);
  run(6);
  const bool side = name(L.part()) == "C";
  L.setOn(false, beat);
  run(1);
  check(side && e->beat(now) < 1.3, "from a part beside the song it goes to the song's start (" + n3(e->beat(now)) + ")");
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

bool saveSong(const std::string& path, const std::string& more = "") {
  song::Song S;
  S.openValue(songValue(more), "live");
  S.addSidePart("C", 4);
  S.pasteClips({parse(clip("c1", 0, 4, 76, 0.5))}, {0}, S.sideFrom, 0);
  S.pasteClips({parse(clip("c2", 0, 4, 67, 1))}, {0}, S.sideFrom, 1);
  std::string err;
  const bool ok = S.save(path, err);
  check(ok, "the song is written " + err);
  return ok;
}

void commands(const std::string& dir) {
  saveSong(dir + "/live.421");
  {
    partsLive = false;
    Rig r(dir + "/off", false);
    check(!r.app->frame().cmds.find("live.on") && !r.app->frame().cmds.find("live.part.1"), "while the switch is off there is no command of it");
    r.app->openSong(dir + "/live.421");
    check(!r.A()->livePlay().on(), "and no Live");
  }
  partsLive = true;
  Rig r(dir + "/on", false);
  r.run(0.2);
  check(r.app->openSong(dir + "/live.421"), "the song opens");
  r.run(0.5);
  ui::ArrangeScreen* A = r.A();
  song::Song* S = A->song();
  song::LivePlay& L = A->livePlay();
  auto name = [&] { const int i = S->partById(L.part()); return i < 0 ? std::string("-") : S->sections[(size_t)i].name; };
  const size_t loads = A->stats.loads;
  r.cmd("live.part.2");
  r.run(0.6);
  check(L.on() && A->playing() && name() == "B" && A->beatNow() >= 4, "live.part.2 starts B (" + n3(A->beatNow()) + ")");
  check(A->stats.loads <= loads + 1, "the parts beside the song reach the engine with one load");
  r.cmd("live.part.3");
  check(!L.waiting().empty(), "live.part.3: C waits");
  r.run(2.2);
  check(name() == "C" && A->beatNow() >= S->sideFrom, "and plays");
  A->selectTrack(1);
  r.cmd("live.hold");
  check(L.held("t2"), "live.hold: the selected track");
  r.cmd("live.next");
  r.run(2.2);
  check(name() == "A" && L.held("t2"), "live.next goes round to A, the track stays held");
  r.cmd("live.release");
  r.cmd("live.when.beat");
  check(!L.anyHeld() && L.when() == "beat" && r.app->frame().cmds.find("live.when.beat")->checked(), "live.release, live.when.beat");
  r.cmd("live.times.2");
  check(S->sections[(size_t)S->partById(L.part())].times == 2 && L.following() == "sB", "live.times.2: a rule for the part that plays");
  r.cmd("live.new.4");
  check(S->sections.back().name == "New 1" && S->sections.back().side && eq(S->sections.back().len, 16), "live.new.4: four empty bars beside the song");
  A->stop();
  r.run(0.2);
  check(L.on() && !A->playing(), "Stop: Live stays on");
  A->play(5);
  r.run(0.3);
  check(name() == "B" && A->beatNow() >= 5 && A->beatNow() < 6.5, "Play from the middle of B (" + n3(A->beatNow()) + ")");
  A->locate(S->sideFrom + 1);
  r.run(0.3);
  check(name() == "C", "a click in another part while it plays goes there");
  r.cmd("live.on");
  r.run(0.5);
  check(!L.on() && A->playing() && A->beatNow() < 2, "live.on again: off, the song from its start (" + n3(A->beatNow()) + ")");
  A->play(14);
  r.run(4);
  check(A->beatNow() > S->sideFrom, "normal Play runs on over the parts beside the song (they are silent)");
  A->stop();
  r.run(0.2);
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
// the song written out: the parts one after another, at one tempo (what lies in a slower stretch is written longer)
std::vector<float> written(song::Engine& e, const std::string& dir, const std::string& file, const std::vector<std::pair<double, double>>& a, const std::vector<std::pair<double, double>>& b) {
  song::Song S;
  std::string err;
  S.open(file, err);
  auto stretched = [&](const fm::Value& c, double to) {
    const double at = c.get("start").num(), l0 = S.tempo.line(at);
    auto line = [&](double b) { return fm::Value::num(S.tempo.line(at + b) - l0); };
    std::vector<fm::Value> notes;
    for (size_t i = 0; i < c.get("notes").size(); ++i) {
      const fm::Value n = c.get("notes").at(i);
      const double b = n.get("s").num();
      notes.push_back(fm::objWith(fm::objWith(n, fm::key("s"), line(b)), fm::key("l"), fm::Value::num(S.tempo.line(at + b + n.get("l").num()) - S.tempo.line(at + b))));
    }
    return fm::objWith(fm::objWith(fm::objWith(c, fm::key("start"), fm::Value::num(to)), fm::key("len"), line(c.get("len").num())), fm::key("notes"), fm::makeArr(std::move(notes)));
  };
  auto lay = [&](int t, const std::vector<std::pair<double, double>>& segs) {
    std::string o;
    double to = 0;
    int n = 0;
    for (auto& [s, z] : segs) {
      for (auto& c : S.songClips(S.tracks[(size_t)t].id))
        if (const double cs = c.get("start").num(); cs >= s - 1e-6 && cs < z - 1e-6)
          o += (o.empty() ? "" : ",") + fm::json::toText(fm::objWith(stretched(c, to + S.tempo.line(cs) - S.tempo.line(s)), fm::key("id"), fm::Value::str("w" + std::to_string(t) + "_" + std::to_string(n++))));
      to += S.tempo.line(z) - S.tempo.line(s);
    }
    return o;
  };
  song::Song W;
  W.openValue(parse("{\"bpm\":120,\"tracks\":[" + track("t1", lay(0, a)) + "," + track("t2", lay(1, b)) + "]}"), "written");
  song::Engine::BounceJob j;
  j.scene = W.sceneJson(48000, dir);
  j.autoList = "[]";
  j.out = dir + "/written.wav";
  j.from = 0; j.to = 60; j.rate = 48000;
  bool done = false, ok = false;
  e.bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; if (!o) std::printf("bounce: %s\n", r.c_str()); });
  for (int i = 0; i < 2000 && !done; ++i) { e.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  check(ok, "the same song written out is rendered");
  return readWav(j.out);
}
// beats: how much is compared, at 120
void sound(const std::string& home, const std::string& what, const std::string& more, double beats) {
  song::useThalamus();
  const std::string dir = home + "/" + what, file = dir + "/song.421";
  fs::create_directories(dir);
  std::printf("-- 421Thalamus, %s\n", what.c_str());
  saveSong(file, more);
  const std::string rec = dir + "/played.wav";
  fs::remove(rec);
#ifndef _WIN32
  setenv("AL_NULL_RECORD", rec.c_str(), 1);
#endif
  std::vector<std::string> order;
  {
    Rig r(dir + "/real", true);
    r.run(0.2);
    check(r.app->openSong(file), "the song opens with 421Thalamus");
    ui::ArrangeScreen* A = r.A();
    check(r.until(20, [&] { return !A->engine().loading() && A->stats.loadOk; }), "and it is loaded");
    song::Song* S = A->song();
    song::LivePlay& L = A->livePlay();
    auto name = [&] { const int i = S->partById(L.part()); return i < 0 ? std::string("-") : S->sections[(size_t)i].name; };
    L.onRound = [&](const std::string&, int, double) { order.push_back(name()); };
    auto comes = [&](const std::string& n) { return r.until(12, [&] { return name() == n; }); };
    r.cmd("live.when.end");
    r.cmd("live.on");  // the parts beside the song are loaded while it stands
    r.until(10, [&] { return !A->engine().loading(); });
    r.run(0.3);
    const size_t loads = A->stats.loads;
    order.push_back("A");
    r.cmd("live.part.1");
    r.run(0.7);
    r.cmd("live.part.3");
    check(comes("C"), "A, then C from beside the song");
    A->selectTrack(1);
    r.cmd("live.hold");
    r.run(0.2);
    r.cmd("live.part.2");
    check(comes("B"), "then B, the second track held in C");
    r.run(0.3);
    r.cmd("live.part.1");
    check(comes("A"), "then A");
    r.run(1.2);
    check(A->stats.loads == loads, "nothing was loaded again");
    A->stop();
    r.run(0.4);
  }
#ifndef _WIN32
  unsetenv("AL_NULL_RECORD");
#endif
  std::string o;
  for (auto& x : order) o += x + " ";
  auto e = song::makeEngine();
  const double c0 = 20;  // where C stands
  const std::vector<float> got = readWav(rec), want = written(*e, dir, file, {{0, 4}, {c0, c0 + 4}, {4, 12}, {0, 4}}, {{0, 4}, {c0, c0 + 4}, {c0, c0 + 4}, {c0, c0 + 4}, {c0, c0 + 4}});
  auto first = [](const std::vector<float>& x) { size_t i = 0; while (i < x.size() && std::fabs(x[i]) < 1e-9f) ++i; return i / 2 * 2; };
  size_t a = first(got);
  const size_t b = first(want), n = size_t(beats * 24000) * 2;
  if (a + n > got.size() || b + n > want.size()) { check(false, "enough was recorded: " + std::to_string(got.size()) + " " + std::to_string(want.size()) + ", played " + o); return; }
  {  // the bounce begins on the beat, what was played a few samples before it: the same place in both
    size_t best = a;
    double least = 1e9;
    for (size_t o = 0; o <= 400 && a + o + n <= got.size(); o += 2) {
      double d = 0;
      for (size_t i = 0; i < 9600; ++i) d += std::fabs(got[a + o + i] - want[b + i]);
      if (d < least) { least = d; best = a + o; }
    }
    a = best;
  }
  float worst = 0, loud = 0;
  size_t where = 0;
  for (size_t i = 0; i < n; ++i) { loud = std::max(loud, std::fabs(want[b + i])); if (const float d = std::fabs(got[a + i] - want[b + i]); d > worst) { if (worst < 1e-4f) where = i; worst = d; } }
  check(loud > 0.05 && worst < 1e-4, "what the app played is the song written out (biggest difference " + std::to_string(worst) + " of " + n3(loud) + ", from beat " + n3((double)where / 48000) + "; " + o + ")");
}
#endif
}  // namespace

int main(int argc, char** argv) {
  std::string out = "parts-out", engine = "1";
  for (int i = 1; i + 1 < argc; ++i) { if (!std::strcmp(argv[i], "--out")) out = argv[i + 1]; if (!std::strcmp(argv[i], "--engine")) engine = argv[i + 1]; }
  partsLive = true;
  fs::create_directories(out);
  out = fs::absolute(out).string();
  if (engine != "tempo") { model(out); old(out); clocked(); commands(out); }
#if defined(FN_ENGINE)
  // (one of the two for each run: the engine starts once in a process)
  if (engine == "tempo") sound(out, "a slower stretch inside a part", ",\"tempo\":[{\"b\":8,\"bpm\":80},{\"b\":12,\"bpm\":120}]", 19.5);
  else if (engine != "0") sound(out, "one tempo", "", 18);  // A C B and half of A
#endif
  std::printf(gFails ? "parts_test: %d FAILED\n" : "parts_test: ok\n", gFails);
  return gFails ? 1 : 0;
}
