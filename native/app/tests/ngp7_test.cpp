// Fortuan Native (task NGP7): the features behind the last parity commands (rest/), run on Fractals.
//   fortuan_native_ngp7_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "scene.h"
#include "song/launcher.h"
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
struct TestHost : Host {
  std::string dir;
  std::vector<std::string> nextOpen;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(nextOpen); }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(suggested).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }
Value num(double d) { return Value::num(d); }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "ngp7-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

  // ---- pure helpers
  {
    Value k = parse("{\"preset\":\"acen\",\"morph\":0,\"cut\":40,\"res\":0.3,\"mode\":\"Psy\",\"buf\":\"x\"}");
    Value b = rest::snapB(k);
    check(b.get("cut").num() == 40 && b.get("mode").isStr() && b.get("morph").isNull() && b.get("preset").isNull() && b.get("buf").isNull(),
          "state B keeps the knobs, not morph / preset / buffers");
    Value k2 = k;
    check(!rest::flipAB(k2), "A/B without a stored B does nothing");
    k2 = fm::objWith(k, fm::key("b"), b);
    check(rest::flipAB(k2) && k2.get("morph").num() == 100 && rest::flipAB(k2) && k2.get("morph").num() == 0, "A/B jumps morph 0 -> 100 -> 0");
    Value song = parse("{\"bpm\":120,\"tracks\":[{\"id\":\"a\",\"kind\":\"audio\",\"ltNg\":-2},{\"id\":\"b\",\"kind\":\"audio\",\"ltNg\":3},"
                       "{\"id\":\"c\",\"kind\":\"audio\"},{\"id\":\"r\",\"kind\":\"return\",\"ltNg\":1}]}");
    auto plan = rest::nudgePlan(song, 48000);
    auto at = [&](const std::string& id) { for (auto& [i, f] : plan) if (i == id) return f; return -1; };
    check(at("a") == 0 && at("b") == 240 && at("c") == 96 && at("r") == 48, "timing nudge: the early track sets the wait, later ones add to it (" +
          std::to_string(at("a")) + "/" + std::to_string(at("b")) + "/" + std::to_string(at("c")) + "/" + std::to_string(at("r")) + " frames)");
    fm::scene::Builder sb(song, {});
    std::string sc = fm::json::toText(sb.build());
    check(sc.find("\"nudgeUs\":5000") != std::string::npos && sc.find("\"nudgeLeadUs\":2000") != std::string::npos, "the scene carries nudgeUs and nudgeLeadUs");
    Value notes = parse("[{\"s\":0,\"l\":1,\"p\":60,\"v\":0.8,\"ch\":0},{\"s\":1,\"l\":1,\"p\":62,\"v\":0.8,\"rt\":4},{\"s\":2,\"l\":1,\"p\":64,\"v\":0.8,\"cd\":\"!first\"},"
                        "{\"s\":3,\"l\":1,\"p\":65,\"v\":0.8,\"ch\":1}]");
    Value x = fm::scene::chanceNotes("c1", notes, 7, 0);
    check(x.size() == 5 && std::fabs(x.at(1).get("s").num() - 1.25) < 1e-9 && std::fabs(x.at(0).get("l").num() - 0.2) < 1e-9,
          "chance 0 drops, a 4x ratchet makes 4 hits, !first skips pass 0 (" + std::to_string(x.size()) + " notes)");
    Value y = fm::scene::chanceNotes("c1", notes, 7, 1);
    check(y.size() == 6, "on the second pass the !first note plays");
    Value half = parse("[{\"s\":0,\"l\":1,\"p\":60,\"ch\":0.5},{\"s\":1,\"l\":1,\"p\":61,\"ch\":0.5},{\"s\":2,\"l\":1,\"p\":62,\"ch\":0.5},{\"s\":3,\"l\":1,\"p\":63,\"ch\":0.5},"
                       "{\"s\":4,\"l\":1,\"p\":64,\"ch\":0.5},{\"s\":5,\"l\":1,\"p\":65,\"ch\":0.5},{\"s\":6,\"l\":1,\"p\":66,\"ch\":0.5},{\"s\":7,\"l\":1,\"p\":67,\"ch\":0.5}]");
    size_t n1 = fm::scene::chanceNotes("c1", half, 7, 0).size(), n2 = fm::scene::chanceNotes("c1", half, 7, 0).size();
    check(n1 == n2 && n1 > 0 && n1 < 8, "chance 50 %: the same roll each time, some notes play (" + std::to_string(n1) + " of 8)");
    auto sw = rest::rangeShape("swell", 0, 8, 0.5, 0.5);
    check(sw.size() == 3 && sw[1].b == 4 && sw[1].v > 0.8, "range shapes: a swell peaks in the middle");
  }

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    if (!surf->peekPixels(&pm)) return;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto& R = app->frame().cmds;
  auto& P = app->frame().prefs;

  int have = 0;
  for (auto& id : rest::ids()) have += R.find(id) ? 1 : 0;
  check(have == (int)rest::ids().size(), std::to_string(have) + " of " + std::to_string(rest::ids().size()) + " commands are registered");
  auto conf = R.conflicts();
  check(conf.empty(), "no shortcut conflicts" + (conf.empty() ? std::string() : " (" + conf[0] + ")"));
  R.run("sq.cleanAll");  // no song: a notice, no crash
  settle(0.2);
  check(app->openSong(songPath), "the song opens");
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  if (!S) return 1;

  // ---- toggles
  const bool x0 = P.flag("performance.lightest");
  R.run("xlt.toggle");
  check(P.flag("performance.lightest") != x0, "Extra light flips its setting");
  R.run("xlt.toggle");
  R.run("midi.mpe");
  check(P.flag("midi.mpe") && R.find("midi.mpe")->checked(), "MPE input on (setting, checked in menus)");
  R.run("midi.mpe");
  A->selectTrack(0);
  const float h0 = A->rowHeight(0);
  R.run("view.autozoom");
  check(A->autoZoom && A->rowHeight(0) > h0 * 2, "Auto track zoom: the selected track opens tall");
  R.run("view.autozoom");
  check(!A->autoZoom && A->rowHeight(0) == h0, "and back");
  R.run("mx.dualPath");
  check(P.flag("audio.dualPath"), "Dual Path Latency on");
  R.run("mx.dualPath");

  // ---- Quality for the whole song: one undo step
  const size_t u0 = S->history().undoSteps().size();
  R.run("sq.cleanAll");
  int clean = 0, devs = 0;
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    Value F = S->trackValue(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) { ++devs; clean += F.at(i).get("q").isStr() && std::string(F.at(i).get("q").str()) == "clean"; }
  }
  check(devs > 0 && clean == devs && std::string(S->value().get("sq").str()) == "clean" && S->history().undoSteps().size() == u0 + 1,
        "High quality everywhere: " + std::to_string(clean) + " of " + std::to_string(devs) + " effects, one undo step");
  A->undo();
  check(!S->trackValue(0).get("fx").at(0).get("q").isStr() || S->value().get("sq").isNull(), "one undo puts it back");

  // ---- timing nudge
  int at = -1;
  for (int t = 0; t < (int)S->tracks.size(); ++t) if (S->tracks[t].kind != "group" && S->tracks[t].kind != "return") { at = t; break; }
  A->selectTrack(at);
  for (int i = 0; i < 3; ++i) R.run("lt.nudgeLate");
  check(S->trackValue(at).get("ltNg").num() == 3, "Timing nudge: 3 ms later");
  check(S->sceneJson(48000, "").find("\"nudgeUs\":3000") != std::string::npos, "the engine's scene delays that track 3 ms");
  R.run("lt.nudgeReset");
  check(S->trackValue(at).get("ltNg").isNull(), "Timing nudge reset");

  // ---- device A/B on a new Proxima Centauri track
  R.run("inst.acen.add");
  settle(0.1);
  int ac = A->selTrack;
  check(S->trackValue(ac).get("inst").get("preset").isStr() && std::string(S->trackValue(ac).get("inst").get("preset").str()) == "acen", "a Proxima Centauri track");
  R.run("inst.acen.ab");
  check(S->trackValue(ac).get("inst").get("b").isNull(), "A/B before Set B: nothing");
  R.run("inst.acen.setB");
  check(S->trackValue(ac).get("inst").get("b").isObj() && S->trackValue(ac).get("inst").get("b").obj()->size() > 3, "Set B stores the knobs");
  R.run("inst.acen.ab");
  check(S->trackValue(ac).get("inst").get("morph").num() == 100, "A/B jumps to B (morph 100)");
  R.run("inst.acen.abduct");
  check(S->trackValue(ac).get("inst").get("abd").num() == 1, "the Abduction pull is on");
  // render middle C (the test clock writes a tone)
  const size_t nt = S->tracks.size();
  R.run("inst.acen.render");
  for (int i = 0; i < 10; ++i) settle(0.05);
  check(S->tracks.size() == nt + 1 && S->tracks.back().kind == "audio" && !S->tracks.back().clips.empty() && !S->tracks.back().clips[0].buf.empty(),
        "Render the test note: a new audio track with the render");
  // Black Hole needs the effect
  R.run("fx.blackHole.add");
  settle(0.1);
  R.run("fx.blackHole.setB");
  R.run("fx.blackHole.ab");
  bool bh = false;
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    Value F = S->trackValue(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) if (std::string(F.at(i).get("type").str()) == "bhole") bh = F.at(i).get("p").get("b").isObj() && F.at(i).get("p").get("morph").num() == 100;
  }
  check(bh, "Black Hole: Set B and A/B on the effect's knobs");

  // ---- linked clips
  std::string midi;
  int midiT = -1;
  for (int t = 0; t < (int)S->tracks.size() && midi.empty(); ++t)
    for (auto& c : S->tracks[t].clips) if (c.midi && !c.notes.empty()) { midi = c.id; midiT = t; break; }
  check(!midi.empty(), "a MIDI clip to work on");
  A->select({midi}, false);
  R.run("clip.linkedDup");
  auto sel = A->selected();
  check(sel.size() == 1 && sel[0] != midi && rest::linkedClips(*S, midi).size() == 2, "Duplicate as linked copy: two clips share a link");
  const std::string copy = sel.empty() ? "" : sel[0];
  auto ns = S->clipNotes(midi);
  for (auto& n : ns) n.p += 1;
  S->setClipNotes(midi, ns, false);
  auto cn = S->clipNotes(copy);
  check(!cn.empty() && cn[0].p == ns[0].p, "an edit of the notes reaches the linked copy");
  R.run("clip.unique");
  check(rest::linkedClips(*S, copy).size() == 1, "Make unique breaks the link");
  ns[0].p += 1;
  S->setClipNotes(midi, ns, false);
  check(S->clipNotes(copy)[0].p != ns[0].p, "after that its notes stay its own");

  // ---- note chance and slide in the piano roll
  check(A->openPianoRoll(midi), "the piano roll opens the clip");
  settle(0.2);
  ui::PianoRoll* pr = A->pianoRoll();
  pr->selectAll(true);
  int n = rest::setNoteChance(*app, 0.5, 1, "", 1);
  check(n > 0 && S->clipNotes(midi)[0].raw.get("ch").num() == 0.5, "Chance 50 % on the selected notes (" + std::to_string(n) + ")");
  rest::setNoteChance(*app, 1, 3, "", 2);
  check(S->clipNotes(midi)[0].raw.get("rt").num() == 3 && S->clipNotes(midi)[0].raw.get("ch").num() == 0.5, "Ratchet x3 keeps the chance");
  rest::setNoteExpr(*app, "up", 2, "in", 0.7);
  Value nex = S->clipNotes(midi)[0].raw.get("nex");
  check(nex.get("ps").size() == 2 && nex.get("pp").size() == 2 && nex.get("ps").at(1).at(1).num() == 2, "Slide up and Swell in: the note's nex paths");
  R.run("note.chance");
  settle(0.2);
  shot("note-chance");
  check(rest::findSheet("noteChance") != nullptr, "the chance window opens");
  rest::findSheet("noteChance")->close();
  R.run("note.expr");
  settle(0.2);
  shot("note-expr");
  rest::findSheet("noteExpr")->close();
  rest::setNoteChance(*app, 1, 1, "", 7);
  rest::setNoteExpr(*app, "", 2, "", 0.7);
  check(S->clipNotes(midi)[0].raw.get("ch").isNull() && S->clipNotes(midi)[0].raw.get("nex").isNull(), "Always / no slide clears them");
  pr->setHidden(true);

  // ---- automation over the loop
  S->setLoop(true, 8, 16);
  A->selectTrack(midiT);
  check(rest::autoRange(*app, "fadeIn"), "Fade in over the loop");
  std::string key;
  for (auto& l : S->tracks[midiT].lanes) if (l.param) { key = l.key; break; }
  const std::vector<song::Pt>* pts = S->lanePoints(midiT, key, "");
  check(pts && pts->size() >= 2 && (*pts)[0].b == 8 && (*pts)[0].v == 0, "the lane starts at 0 at the loop's start (" + key + ")");
  check(rest::autoPiece(*app, "copy") && (A->locate(32), rest::autoPiece(*app, "paste")), "Copy the piece, paste at the playhead");
  pts = S->lanePoints(midiT, key, "");
  bool pasted = false;
  for (auto& p : *pts) pasted = pasted || (std::fabs(p.b - 32) < 1e-6 && p.v == 0);
  check(pasted, "the pasted piece starts at bar 9");
  const size_t before = pts->size();
  check(rest::autoPiece(*app, "repeat") && S->lanePoints(midiT, key, "")->size() > before, "Repeat the piece after the range");
  S->setLoop(false, 8, 16);

  // ---- fair compare
  int fxT = -1;
  for (int t = 0; t < (int)S->tracks.size(); ++t) if (S->trackValue(t).get("fx").size()) { fxT = t; break; }
  A->selectTrack(fxT);
  R.run("fx.fair");
  Value F = S->trackValue(fxT).get("fx");
  Value last = F.at(F.size() - 1);
  check(last.get("xf").isBool() && last.get("on").isBool() && !last.get("on").boolean(), "Fair compare switches the last effect off");
  R.run("fx.fairOff");
  F = S->trackValue(fxT).get("fx");
  check(F.at(F.size() - 1).get("on").boolean() && F.at(F.size() - 1).get("xf").isNull(), "End fair compare: back on");

  // ---- record the launcher to the arrangement
  std::string scene = S->addScene("Rec");
  const std::string tid = S->tracks[midiT].id;
  S->newSlotClip(tid, scene, 4);
  {
    auto sns = S->clipNotes(midi);
    (void)sns;
  }
  A->edited(false);
  const size_t clips0 = S->tracks[midiT].clips.size();
  R.run("ses.record");
  A->launcher().onChange(tid, scene, 64);
  A->launcher().onChange(tid, "", 72);
  R.run("ses.record");  // off while stopped: nothing written yet (the play never started)
  R.run("ses.record");
  A->launcher().onChange(tid, scene, 64);
  A->play(64);
  settle(0.1);
  A->stop();
  settle(0.2);
  check(S->tracks[midiT].clips.size() == clips0 + 1, "Record to arrangement: what the launcher played became a clip at the stop");
  R.run("ses.record");

  // ---- MIDI clip bounced onto audio
  A->select({midi}, false);
  A->selectTrack(midiT);  // an instrument track: the audio goes on a new track
  const size_t nt2 = S->tracks.size();
  R.run("clip.dropToAudio");
  for (int i = 0; i < 10; ++i) settle(0.05);
  check(S->tracks.size() == nt2 + 1 && S->tracks.back().kind == "audio", "a MIDI clip bounced to a new audio track");

  // ---- the CPU window and stems by group
  R.run("view.cpuPer");
  for (int i = 0; i < 10; ++i) settle(0.05);
  shot("cpu-per");
  check(rest::findSheet("cpuPer") != nullptr, "CPU per track and device opens");
  rest::findSheet("cpuPer")->close();
  R.run("export.groupStems");
  settle(0.1);
  check(P.flag("export.stemsByGroup") && P.flag("export.stems"), "Export stems by group: the Export window with stems by group");
  check(A->song() == S, "still the same song");

  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
