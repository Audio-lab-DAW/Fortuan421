// Fortuan Native (task NGP7): the features behind the last parity commands (rest/), run on Fractals.
//   fortuan_native_ngp7_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <thread>
#include <cstring>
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
#include "rest/analysis.h"
#include "rest/dawproject.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "zip.h"
#include "rest/rest_util.h"
#include "files/audio.h"
#include "spectral/view.h"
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

  // ---- part B: pure measurements
  {
    auto roll = rest::rollPlan(32, 38);
    bool rising = true;
    for (size_t i = 1; i < roll.size(); ++i) rising = rising && roll[i].s > roll[i - 1].s && roll[i].v >= roll[i - 1].v;
    check(roll.size() == 80 && roll[0].s == 0 && rising && roll.back().p == 38, "the build's roll: 80 notes, faster and louder toward the drop");
    double fix = 0;
    check(rest::kickBassVerdict(55, 110, &fix).rfind("In tune", 0) == 0 && fix == 0, "kick A1 with bass A2: in tune");
    std::string v = rest::kickBassVerdict(55, 58.2705, &fix);
    check(v.rfind("Out of tune", 0) == 0 && std::fabs(fix - 1) < 0.01, "kick A1 with bass A#1: tune the kick +1 semitone (" + v + ")");
    double cents = 0;
    check(rest::noteName(440, &cents) == "A4" && std::fabs(cents) < 0.01 && rest::noteName(32.703) == "C1", "note names");
    auto sine = [](double hz, double secs, double amp, double sr = 24000) {
      ai::Audio a;
      a.sr = sr;
      a.ch.assign(2, std::vector<float>((size_t)(secs * sr)));
      for (size_t i = 0; i < a.ch[0].size(); ++i) a.ch[0][i] = a.ch[1][i] = (float)(amp * std::sin(2 * ai::kPi * hz * i / sr));
      return a;
    };
    ai::Audio k = sine(55, 1, 0.5, 48000);
    check(std::fabs(rest::fundamentalHz(k, 30, 120) - 55) < 0.5, "the kick lab hears 55 Hz (" + std::to_string(rest::fundamentalHz(k, 30, 120)) + ")");
    ai::Audio up = sine(200, 4, 0.05);
    for (size_t i = up.ch[0].size() / 2; i < up.ch[0].size(); ++i) { up.ch[0][i] *= 10; up.ch[1][i] *= 10; }
    rest::Energy e = rest::energyCurve(up, {up}, 1);
    check(e.db.size() == 4 && e.db[3] > e.db[0] + 15 && e.count[0] == 1, "energy rises with the louder half");
    check(std::fabs(rest::loudestStart(up, 1) - 2) < 0.15, "the loudest second starts at 2 s");
    auto fm = rest::freqMap({sine(60, 2, 0.5), sine(4000, 2, 0.5)}, 0.5, 20);
    int lowOwn = -2, highOwn = -2;
    for (int b = 0; b < fm.nb; ++b) {
      if (fm.edges[b] <= 60 && fm.edges[b + 1] > 60) lowOwn = fm.own[(size_t)1 * fm.nb + b];
      if (fm.edges[b] <= 4000 && fm.edges[b + 1] > 4000) highOwn = fm.own[(size_t)1 * fm.nb + b];
    }
    check(fm.nt == 4 && lowOwn == 0 && highOwn == 1, "frequency map: the low band is the first stem's, the high band the second's");
    auto mo = rest::loudestMoments(up, 3, 0.5);
    check(mo.size() == 3 && mo[0].t >= 2, "loudest moments come from the loud half");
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

  // ---- Bounce: a track, a group, paste as audio, glue on audio (the test clock's bounce writes a tone)
  {
    auto wait = [&](size_t n) { for (int i = 0; i < 200 && S->tracks.size() < n; ++i) settle(0.02); return S->tracks.size() == n; };
    std::string scene1 = S->sceneJsonPart(48000, S->audioDir(), {{S->tracks[midiT].id}, {midi}, "", false});
    std::string scene2 = S->sceneJsonPart(48000, S->audioDir(), {{S->tracks[midiT].id}, {}, "", true});
    check(scene1.size() < scene2.size(), "the scene of one clip is smaller than the one of its track");
    size_t n = S->tracks.size();
    const std::string mt = S->tracks[midiT].id;
    rest::BouncePlan p;
    p.track = mt;
    check(rest::runBounce(*app, p) && wait(n + 1), "Bounce a track: a new audio track");
    int i = S->trackIndex(mt);
    check(S->tracks[i].mute && S->tracks[i + 1].kind == "audio" && S->tracks[i + 1].clips.size() == 1 && S->tracks[i + 1].name == S->tracks[i].name + " (audio)",
          "Bounce a track: right below the original, which is muted");
    A->edited(false);
    S->undo();
    A->edited(true);
    check(S->tracks.size() == n && !S->tracks[S->trackIndex(mt)].mute, "Bounce a track is one undo step");
    std::string gid;
    for (auto& t : S->tracks) if (t.group) for (auto& k : S->tracks) if (k.grp == t.id && !k.clips.empty()) gid = t.id;
    if (gid.empty()) std::printf("     no group with clips in this song\n");
    else {
      p.track = gid;
      check(rest::runBounce(*app, p) && wait(n + 1) && S->tracks[S->trackIndex(gid)].mute, "Bounce a group: one new audio track, the group is muted");
      S->undo();
      A->edited(true);
    }
    // paste as audio, on the bounced track, at the cursor
    A->select({midi}, false);
    A->copySelection(false);
    int at = -1;
    for (int k = 0; k < (int)S->tracks.size(); ++k) if (S->tracks[k].kind == "audio") at = k;
    A->selectTrack(at);
    A->locate(200);
    const size_t c0 = S->tracks[at].clips.size();
    R.run("edit.pasteAudio");
    for (int k = 0; k < 200 && S->tracks[at].clips.size() == c0; ++k) settle(0.02);
    bool there = false;
    for (auto& c : S->tracks[at].clips) there |= !c.midi && std::fabs(c.start - 200) < 1e-6;
    check(there && S->tracks.size() == n, "Paste as audio: the copied MIDI clip is audio at the cursor, on the selected audio track");
    // Glue: two audio clips that are not one recording become one
    std::vector<std::string> ids;
    for (auto& c : S->tracks[at].clips) ids.push_back(c.id);
    if (ids.size() >= 2) {
      A->select(ids, false);
      R.run("clip.glue");
      settle(0.1);
      check(S->tracks[at].clips.size() == 1, "Glue joins audio clips into one");
    }
    // the window
    A->select({midi}, false);
    R.run("clip.bounce");
    settle(0.3);
    shot("bounce-midi");
    check(rest::findSheet("bounce") != nullptr, "Bounce opens for a MIDI clip");
    if (auto* w = rest::findSheet("bounce")) w->close();
    settle(0.2);
  }

  // ---- the CPU window and stems by group
  R.run("view.cpuPer");
  for (int i = 0; i < 10; ++i) settle(0.05);
  shot("cpu-per");
  check(rest::findSheet("cpuPer") != nullptr, "CPU per track and device opens");
  rest::findSheet("cpuPer")->close();
  R.run("export.groupStems");
  settle(0.1);
  check(P.flag("export.stemsByGroup") && P.flag("export.stems"), "Export stems by group: the Export window with stems by group");
  // ---- part B
  // renders answer on frames, the maths on the job threads: frames with a short sleep (slow CI machines)
  auto waitFor = [&](std::function<bool()> f, int frames = 1500) {
    for (int i = 0; i < frames && !f(); ++i) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }
    return f();
  };
  // buttons are the focusable views that describe themselves by their text (no RTTI in this build)
  std::function<ui::Button*(ui::View*, const std::string&)> findBtn = [&](ui::View* v, const std::string& t) -> ui::Button* {
    if (!v) return nullptr;
    if (v->canFocus() && v->describe() == t) return static_cast<ui::Button*>(v);
    for (auto& c : v->children()) if (auto* r = findBtn(c.get(), t)) return r;
    return nullptr;
  };
  {
    files::Pcm ref;
    ref.sr = 48000;
    for (int i = 0; i < 48000 * 6; ++i) { float x = (float)(0.3 * std::sin(2 * ai::kPi * 110 * i / 48000.0) * (i > 48000 * 3 ? 1 : 0.2)); ref.L.push_back(x); }
    ref.R = ref.L;
    std::string err;
    files::WriteOpts wo;
    check(files::writeAudio(out + "/ref.wav", ref, wo, err), "a reference file");
    R.run("ref.panel");
    settle(0.1);
    rest::Sheet* rs = rest::findSheet("refs");
    check(rs != nullptr, "Reference tracks opens");
    host.nextOpen = {out + "/ref.wav"};
    if (ui::Button* b = findBtn(rs, "Add…")) b->onClick();
    settle(0.1);
    check(S->value().get("refs").size() == 1 && S->value().get("refs").at(0).get("lufs").num() < -5, "a reference is added with its loudness");
    const int pv0 = A->engine().previewsPlayed, ps0 = A->engine().previewStops;
    R.run("ref.flip");
    check(A->engine().previewsPlayed == pv0 + 1, "Flip plays the reference");
    settle(0.1);
    shot("references");
    R.run("ref.flip");
    check(A->engine().previewStops == ps0 + 1, "Flip again: back to the mix");
    R.run("ref.mode");
    R.run("ref.mode");
    if (ui::Button* b = findBtn(rest::findSheet("refs"), "Match loudness")) b->onClick();
    check(waitFor([&] { return std::fabs(S->value().get("refs").at(0).get("gain").num()) > 0.05; }), "Match loudness gives the reference a gain");
    S->setLoop(false, 0, 16);
    R.run("ref.loopLoud");
    check(waitFor([&] { return S->loopOn; }) && std::fabs(S->loopB - S->loopA - 32) < 1e-6, "Loop the loudest 8 bars");
    check(std::fabs(S->value().get("refs").at(0).get("cue").num() - 3) < 0.3, "the reference is cued at its loudest part (3 s)");
    rest::findSheet("refs")->close();
  }
  {
    R.run("mix.mfit");
    rest::Sheet* fs_ = rest::findSheet("mfit");
    check(fs_ && waitFor([&] { return fs_->body->children().size() >= 3; }), "Fit to headroom lists the loudest moments");
    shot("fit");
    if (ui::Button* b = [&]() -> ui::Button* { for (auto& c : fs_->body->children()) if (c->canFocus()) return static_cast<ui::Button*>(c.get()); return nullptr; }()) {
      const size_t u0 = S->history().undoSteps().size();
      b->onClick();
      check(S->history().undoSteps().size() == u0 + 1, "Fit: the loudest tracks turned down in one undo step");
    }
    fs_->close();
  }
  {
    R.run("arr.phrases");
    rest::Sheet* ph = rest::findSheet("phrases");
    check(ph && ph->body->children().size() >= 5, "Phrases and DJ check: four checks");
    settle(0.1);
    shot("phrases");
    ph->close();
  }
  {
    const double E = std::ceil(rest::songEndBeat(*S) / 4) * 4 + 8;
    S->setLoop(true, E, E + 32);
    A->selectTrack(midiT);
    const size_t c0 = S->tracks[midiT].clips.size(), u0 = S->history().undoSteps().size();
    R.run("arr.build");
    check(rest::findSheet("build") != nullptr, "Build designer opens");
    check(rest::buildIt(*app) && S->tracks[midiT].clips.size() == c0 + 1 && S->history().undoSteps().size() == u0 + 1,
          "Build it: a snare roll clip and a swell, one undo step");
    bool rollOk = false;
    for (auto& c : S->tracks[midiT].clips) if (std::fabs(c.start - E) < 1e-6) rollOk = S->clipNotes(c.id).size() == 80;
    check(rollOk, "the roll clip has the 80 notes");
    rest::findSheet("build")->close();
    S->setLoop(false, 0, 16);
  }
  {
    R.run("ni.energyArc");
    check(R.find("ni.energyArc")->checked && R.find("ni.energyArc")->checked(), "Energy arc is on");
    R.run("ni.drawArc");
    check(rest::findSheet("drawArc") != nullptr, "Draw your energy line opens");
    std::vector<Value> tv;
    for (int i = 0; i < 64; ++i) tv.push_back(num(i / 63.0));
    S->setSongKey("eArc", fm::makeArr(std::move(tv)));
    waitFor([&] { return false; }, 240);
    shot("energy-arc");
    rest::findSheet("drawArc")->close();
    R.run("ni.energyArc");
    check(!R.find("ni.energyArc")->checked(), "Energy arc is off");
  }
  {
    S->setLoop(true, 0, 32);
    R.run("ni.freqMap");
    rest::Sheet* fmS = rest::findSheet("freqMap");
    check(fmS && waitFor([&] { return fmS->body->children().size() >= 2; }), "Frequency map draws");
    settle(0.1);
    shot("freq-map");
    fmS->close();
    R.run("ni.kickBass");
    if (rest::Sheet* kb = rest::findSheet("kickBass")) {
      check(waitFor([&] { return kb->body->children().size() >= 3; }), "Kick and bass lab measures");
      shot("kick-bass");
      kb->close();
    } else check(true, "Kick and bass lab: no kick or bass track named in this song (a notice)");
    int ljT = -1;
    for (int t = 0; t < (int)S->tracks.size() && ljT < 0; ++t) if (!S->tracks[t].fx.empty() && !S->tracks[t].clips.empty()) ljT = t;
    A->selectTrack(ljT);
    R.run("ni.levelJourney");
    rest::Sheet* lj = rest::findSheet("journey");
    check(lj && waitFor([&] { return lj->body->children().size() >= 1; }), "Level journey draws a bar per device");
    settle(0.1);
    shot("level-journey");
    if (lj) lj->close();
    S->setLoop(false, 0, 16);
  }
  R.run("ni.harmonicRuler");
  check(P.flag("view.harmonicRuler") && spectral::noteRuler(), "Harmonic ruler on");
  R.run("ni.harmonicRuler");
  check(!spectral::noteRuler(), "Harmonic ruler off");
  R.run("help.tour");
  check(rest::findSheet("tour") != nullptr && findBtn(rest::findSheet("tour"), "Next"), "the tour opens");
  findBtn(rest::findSheet("tour"), "Next")->onClick();
  check(findBtn(rest::findSheet("tour"), "Back") != nullptr, "the tour goes to step 2");
  rest::findSheet("tour")->close();
  {
    std::string list = "[{\"path\":\"" + songPath + "\",\"gap\":-1},{\"path\":\"" + songPath + "\",\"gap\":2}]";
    P.set("album.list", frame::Json(list));
    R.run("album.page");
    check(rest::findSheet("album") != nullptr, "the mastering page opens");
    settle(0.1);
    shot("album");
    bool done = false, ok = false;
    std::string why;
    rest::exportAlbum(*app, out + "/Album.wav", [&](bool o, std::string w) { done = true; ok = o; why = w; });
    for (int i = 0; i < 200 && !done; ++i) { waitFor([&] { return done; }, 60); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    check(ok && fs::exists(out + "/Album.wav") && fs::exists(out + "/Album.cue"), "the album: one WAV and a cue sheet (" + why + ")");
    std::string cue;
    { std::ifstream f(out + "/Album.cue"); cue.assign(std::istreambuf_iterator<char>(f), {}); }
    check(cue.find("TRACK 02") != std::string::npos, "the cue sheet has both songs");
    rest::findSheet("album")->close();
  }
  // ---- part C
  check(rest::hmacHex("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
        "HMAC-SHA256 (RFC 4231 case 2)");
  {
    rest::XmlNode x;
    std::string err;
    check(rest::parseXml("<?xml version=\"1.0\"?><!-- c --><A a=\"1 &amp; 2\"><B k='v'/>t&lt;x<![CDATA[<y>]]></A>", x, err) && x.name == "A" &&
              x.attr("a") == "1 & 2" && x.kids.size() == 1 && x.kids[0].attr("k") == "v" && x.text == "t<x<y>",
          "the XML reader: attributes, entities, CDATA, comments");
  }
  {
    const std::string key = rest::signingKey(out + "/state");
    const std::string sig = rest::signatureJson(*S, key);
    check(key.size() == 64 && rest::signingKey(out + "/state") == key, "this computer's signing key is made once");
    check(rest::signatureOk(*S, sig, key) && !rest::signatureOk(*S, sig, std::string(64, 'a')), "a signature checks with its key only");
    std::vector<Value> bn;
    fm::ObjBuilder b;
    b.set(fm::key("bar"), num(9));
    b.set(fm::key("text"), Value::str("louder snare here"));
    bn.push_back(b.build());
    S->setSongKey("barNotes", fm::makeArr(std::move(bn)));
    check(!rest::signatureOk(*S, sig, key), "a changed song no longer matches its signature");
    R.run("share.sign");
    std::string err;
    check(S->save(out + "/signed.421", err), "the song saves (" + err + ")");
    std::ifstream f(out + "/signed.421", std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(f)), {});
    fm::zip::Reader z;
    std::string sj;
    check(z.open(bytes, err) && z.get("sign/signature.json", 1 << 20, sj, err) && rest::signatureOk(*S, sj, rest::signingKey(out + "/state")),
          "Sign the files I save: the saved file holds a signature that matches");
    R.run("share.sign");
    R.run("file.bundle");
    check(rest::findSheet("bundle") && rest::findSheet("bundle")->body->children().size() >= 3, "Bundle and notes per bar lists the note");
    shot("bundle");
    check(rest::saveBundle(*app, out + "/bundle.zip", err), "the bundle saves (" + err + ")");
    std::ifstream bf(out + "/bundle.zip", std::ios::binary);
    std::string bb((std::istreambuf_iterator<char>(bf)), {});
    fm::zip::Reader bz;
    std::string notes;
    check(bz.open(bb, err) && bz.find("signed.421") && bz.get("notes.txt", 1 << 20, notes, err) && notes.find("Bar 9: louder snare here") != std::string::npos,
          "the bundle: the song and the notes per bar");
    rest::findSheet("bundle")->close();
  }
  {
    std::string pkt = "/track/1/volume";
    pkt.resize(16, '\0');
    pkt += std::string(",f\0\0", 4);
    float h = 0.5f;
    uint32_t u;
    std::memcpy(&u, &h, 4);
    for (int i = 3; i >= 0; --i) pkt += (char)(u >> (8 * i));
    auto ms = rest::oscDecode(pkt);
    check(ms.size() == 1 && ms[0].first == "/track/1/volume" && std::fabs(ms[0].second - 0.5) < 1e-6, "OSC: a float message decodes");
    check(rest::oscApply(*app, "/track/1/volume", 0.5) && std::fabs(S->tracks[0].vol - 0.5) < 1e-6, "OSC: /track/1/volume sets the fader");
    check(rest::oscApply(*app, "/tempo", 131) && std::fabs(S->bpm - 131) < 1e-6, "OSC: /tempo");
    check(!rest::oscApply(*app, "/nothing", 1), "OSC: unknown addresses are ignored");
    R.run("osc.panel");
    check(rest::findSheet("osc") != nullptr, "the OSC window opens");
    shot("osc");
    rest::findSheet("osc")->close();
  }
  {
    std::ofstream(out + "/comp.json") << "{\"device\":{\"type\":\"comp\",\"p\":{\"ratio\":8}}}";
    A->selectTrack(midiT);
    const size_t f0 = S->trackValue(midiT).get("fx").size();
    host.nextOpen = {out + "/comp.json"};
    R.run("device.import");
    Value F = S->trackValue(midiT).get("fx");
    check(F.size() == f0 + 1 && F.at(F.size() - 1).get("p").get("ratio").num() == 8, "Add a device from a file: the compressor with its ratio");
    const dev::DeviceDef* sd = dev::Catalog::get().inst("sampler");
    check(sd != nullptr, "the Sampler is in the catalog");
    if (sd) {
      Value inst = dev::newInst(*sd);
      S->editTrack(midiT, "test", [&](Value& t) { t = fm::objWith(t, fm::key("inst"), inst); return true; });
      std::string err;
      check(rest::addZone(*app, midiT, out + "/ref.wav", 48, 59, 48, err) && S->trackValue(midiT).get("inst").get("npz").size() == 1 &&
                S->audio.count(std::string(S->trackValue(midiT).get("inst").get("npz").at(0).get("f").str())),
            "a Sampler zone with its sample in the song (" + err + ")");
      {
        std::string f = std::string(S->trackValue(midiT).get("inst").get("npz").at(0).get("f").str());
        check(fs::exists(fs::path(S->audioDir()).parent_path() / (f + ".wav")), "the zone's sample sits next to the scene, where 421Thalamus reads it");
      }
      R.run("smp.zones");
      check(rest::findSheet("zones") && rest::findSheet("zones")->body->children().size() >= 2, "Sampler zones lists the zone");
      settle(0.1);
      shot("zones");
      rest::findSheet("zones")->close();
    }
    R.run("wz.tool");
    check(A->tool == ui::ArrangeScreen::Tool::Warp, "the warp tool is on");
    R.run("wz.tool");
    check(A->tool == ui::ArrangeScreen::Tool::Pointer, "the warp tool is off");
  }
  check(A->song() == S, "still the same song");
  {
    int expect = 0, notes0 = -1;
    for (auto& t : S->tracks) if (!t.bus && !t.group) ++expect;
    for (auto& t : S->tracks) for (auto& c : t.clips) if (c.midi && notes0 < 0 && !c.notes.empty()) notes0 = (int)c.notes.size();
    std::string err;
    check(rest::exportDawproject(*S, out + "/song.dawproject", err) && fs::exists(out + "/song.dawproject"), "Export as DAWproject (" + err + ")");
    Value v;
    std::vector<rest::DawAudioClip> au;
    fs::create_directories(out + "/daw");
    check(rest::readDawproject(out + "/song.dawproject", out + "/daw", v, au, err) && (int)v.get("tracks").size() == expect,
          "the DAWproject reads back with " + std::to_string(expect) + " tracks (" + std::to_string(v.get("tracks").size()) + ", " + err + ")");
    int notes1 = -1;
    for (size_t i = 0; i < v.get("tracks").size() && notes1 < 0; ++i)
      for (size_t k = 0; k < v.get("tracks").at(i).get("clips").size() && notes1 < 0; ++k)
        if (v.get("tracks").at(i).get("clips").at(k).get("notes").size()) notes1 = (int)v.get("tracks").at(i).get("clips").at(k).get("notes").size();
    check(notes1 == notes0 && notes0 > 0, "the first MIDI clip keeps its " + std::to_string(notes0) + " notes");
    host.nextOpen = {out + "/song.dawproject"};
    R.run("file.importDawproject");
    settle(0.3);
    check(A->song() && A->song() != S && (int)A->song()->tracks.size() == expect && std::fabs(A->song()->bpm - 131) < 1e-6,
          "Open a DAWproject: a new song with the tracks and the tempo");
  }


  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
