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

#include "mixer/mixer.h"
#include "../engine/mix/np_reference.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "core/live_parts.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "rest/references.h"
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
#include "song/shape.h"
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
  fn::liveParts = true;  // this test is also about the live parts that are put away for now (core/live_parts.h)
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
    // Sample Delay (the old page's ltNgMs / ltNgPlan): a group's goes to what plays into it, off = nothing, -200..200 in all
    song = parse(R"({"bpm":120,"tracks":[
      {"id":"g","kind":"group","fx":[{"id":"1","type":"sdly","on":true,"p":{"ms":10}}]},
      {"id":"a","kind":"audio","parent":"g","out":"g","fx":[{"id":"2","type":"sdly","p":{"ms":-4}},{"id":"3","type":"sdly","on":false,"p":{"ms":50}}]},
      {"id":"b","kind":"audio","ltNg":-20,"fx":[{"id":"4","type":"sdly","on":true,"p":{"ms":-195}}]},
      {"id":"r","kind":"return","fx":[{"id":"5","type":"sdly","on":true,"p":{"ms":-7}}]}]})");
    int lead = 0;
    auto us = fm::scene::Builder(song, {}).nudgeUs(&lead);
    check(lead == 200000 && us["b"] == 0 && us["a"] == 206000 && us["r"] == 0 && !us.count("g"),
          "Sample Delay: group, off, limit, return (" + std::to_string(us["a"]) + " / " + std::to_string(us["b"]) + " / lead " + std::to_string(lead) + ")");
    Value tr = parse(R"({"id":"a","kind":"audio","ltNg":5,"fx":[{"id":"c","type":"comp","on":true,"p":{}}]})");
    check(rest::setTiming(tr, 6) && tr.get("ltNg").isNull() && tr.get("fx").size() == 2 && tr.get("fx").at(0).get("type").str() == "sdly" &&
              fm::scene::timingMs(tr) == 6 && !rest::setTiming(tr, 6) && rest::setTiming(tr, -999) && fm::scene::timingMs(tr) == -200,
          "an old song's own nudge moves into the Sample Delay, which stops at 200 ms");
    Value bare = fm::scene::withoutTiming(parse(sc));
    check(fm::json::toText(bare).find("nudge") == std::string::npos && bare.get("nodes").size() == parse(sc).get("nodes").size(),
          "a clip rendered on its own has no timing");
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
    check(rest::hzNoteName(440, &cents) == "A3" && std::fabs(cents) < 0.01 && rest::hzNoteName(32.703) == "C0", "note names");
    auto sine = [](double hz, double secs, double amp, double sr = 24000) {
      ai::Audio a;
      a.sr = sr;
      a.ch.assign(2, std::vector<float>((size_t)(secs * sr)));
      for (size_t i = 0; i < a.ch[0].size(); ++i) a.ch[0][i] = a.ch[1][i] = (float)(amp * std::sin(2 * ai::kPi * hz * i / sr));
      return a;
    };
    ai::Audio up = sine(200, 4, 0.05);
    for (size_t i = up.ch[0].size() / 2; i < up.ch[0].size(); ++i) { up.ch[0][i] *= 10; up.ch[1][i] *= 10; }
    check(std::fabs(rest::loudestStart(up, 1) - 2) < 0.15, "the loudest second starts at 2 s");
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
  check(!P.flag("audio.lowMonitor") && !A->engine().lowMonitor, "Reduced latency off, the engine knows");
  R.run("mx.dualPath");
  check(P.flag("audio.lowMonitor") && A->engine().lowMonitor, "and on again, as it comes");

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
  auto delay = [&] { Value F = S->trackValue(at).get("fx"); return F.size() ? F.at(0) : Value(); };
  const size_t nfx = S->trackValue(at).get("fx").size();
  check(delay().get("type").str() == "sdly" && delay().get("p").get("ms").num() == 3 && S->trackValue(at).get("ltNg").isNull(),
        "Timing nudge: one Sample Delay at the start of the chain, 3 ms later (" + std::to_string(nfx) + " effects)");
  check(S->sceneJson(48000, "").find("\"nudgeUs\":3000") != std::string::npos, "the engine's scene delays that track 3 ms");
  R.run("lt.nudgeReset");
  check(delay().get("p").get("ms").num() == 0 && S->trackValue(at).get("fx").size() == nfx && S->sceneJson(48000, "").find("nudgeUs") == std::string::npos,
        "Timing nudge reset: the Sample Delay is back at 0 and the scene has no timing");

  // ---- device A/B on a new Proxima Centauri track
  R.run("inst.acen.add");
  settle(0.1);
  int ac = A->selTrack;
  check(S->trackValue(ac).get("inst").get("preset").isStr() && std::string(S->trackValue(ac).get("inst").get("preset").str()) == "acen", "a Proxima Centauri track");
  R.run("inst.acen.ab");
  check(S->trackValue(ac).get("inst").get("b").obj()->size() == 0 && S->trackValue(ac).get("inst").get("morph").num() == 0, "A/B before Set B: nothing");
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
  for (int i = 0; i < 2000 && S->tracks[fxT].fx.back().on; ++i) { for (int k = 0; k < 3; ++k) frame(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }  // its level is measured first
  Value F = S->trackValue(fxT).get("fx");
  Value last = F.at(F.size() - 1);
  check(last.get("on").isBool() && !last.get("on").boolean(), "Fair compare switches the last effect off");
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
    if (ui::Button* b = findBtn(rs, "Add reference…")) b->onClick();
    waitFor([&] { return S->value().get("refs").size() == 1; });
    check(S->value().get("refs").size() == 1 && S->value().get("refs").at(0).get("lufs").num() < -5, "a reference is added with its loudness");
    // as in the old app: adding one turns it on (it sounds with the song), Shift+X goes back to the mix
    song::Engine& E = A->engine();
    auto rkey = [&](const char* k) { return S->value().get("refs").at(0).get(k); };
    auto btn = [&](const char* t) { return findBtn(rest::findSheet("refs"), t); };
    auto fields = [&](auto&& self, ui::View* v, std::vector<ui::NumberField*>& nf, std::vector<ui::TextField*>& tf) -> void {
      if (v->tip.rfind("Fine trim", 0) == 0) nf.push_back(static_cast<ui::NumberField*>(v));
      if (v->tip.rfind("Time in the reference", 0) == 0) tf.push_back(static_cast<ui::TextField*>(v));
      for (auto& k : v->children()) self(self, k.get(), nf, tf);
    };
    check(E.refOn, "a new reference is on at once");
    check(waitFor([&] { return S->value().get("refT").get("mix").isNum(); }), "the mix is measured by itself for the match");
    const double lufs = rkey("lufs").num(), mixL = S->value().get("refT").get("mix").num();
    auto gainIs = [&](double db) { return std::fabs(20 * std::log10(E.refGain) - std::clamp(db, -30.0, 24.0)) < 0.05; };
    check(gainIs(mixL - lufs), "the reference is turned to the mix's loudness");
    for (const char* t : {"Mix", "1", "Stereo", "Mono", "Side", "Sub only", "Small speaker", "Same place", "Match loudness", "Loudest 8 bars", "the reference", "the target of my references", "\xE2\x9C\x95"})
      check(btn(t) != nullptr, std::string("the window has ") + t);
    R.run("ref.flip");
    check(!E.refOn, "Flip: back to the mix");
    {
      KeyEvent k;
      k.key = Key::X;
      k.mods = kShift;
      k.down = true;
      const bool mx = A->mixer()->hidden();
      app->ui().focus(A);
      app->key(k);
      check(E.refOn && A->mixer()->hidden() == mx, "Shift+X flips and leaves the Mixer alone");
      app->key(k);
      check(!E.refOn, "Shift+X flips back");
    }
    {  // Flipped while the song plays, before the mix was measured (hands-on test of 1.845: the reference came 17 dB too loud,
       // matched to an assumed -14 LUFS): it is matched to the mix as the Master's meter hears it.
      const fm::Value keepT = S->value().get("refT");
      S->setSongKey("refT", fm::objWith(fm::ObjBuilder().build(), fm::key("t"), fm::Value::str("mix")));
      song::setSimMeters(true);  // the stand-in engine's Master then reads -14.5 LUFS short-term
      R.run("transport.play");
      A->toggleTrack(0, "mute");  // the mix changed while it plays: the last measurement no longer counts, a new one waits for Stop
      S->setSongKey("refT", fm::objWith(fm::ObjBuilder().build(), fm::key("t"), fm::Value::str("mix")));
      waitFor([&] { return false; }, 300);  // 5 s: what the meter shows right after a reference sounded is not taken
      const float live = A->masterNow().lufsS;
      R.run("ref.flip");
      check(A->playing() && live > -70 && std::fabs(live + 14) > 0.2 && E.refOn && gainIs(std::round(live * 10) / 10 - lufs),
            "flipped while the song plays and the mix is not measured: matched to the mix as it sounds (" + std::to_string(live) + " LUFS, gain " +
                std::to_string(20 * std::log10(std::max(1e-6f, E.refGain))) + " dB)");
      R.run("ref.flip");
      R.run("transport.stop");
      song::setSimMeters(false);
      A->toggleTrack(0, "mute");
      waitFor([&] { return false; }, 20);
      S->setSongKey("refT", keepT);
      check(!E.refOn && !A->playing(), "back to the mix, stopped");
    }
    const int p0 = E.refPlays;
    A->locate(8);
    R.run("ref.flip");
    check(E.refOn && E.refPlays == p0 + 1 && std::fabs(E.refAt - 8 * 60 / S->bpm) < 0.05, "Flip again: the reference, at the same place as the song");
    {
      std::vector<ui::NumberField*> nf;
      std::vector<ui::TextField*> tf;
      fields(fields, rest::findSheet("refs"), nf, tf);
      check(nf.size() == 1 && tf.empty(), "one trim field, no cue field yet");
      if (nf.size() == 1) nf[0]->onChange(2);
      check(rkey("trim").num() == 2 && gainIs(mixL - lufs + 2), "Trim goes on top of the match, at once");
      nf[0]->onChange(0);
    }
    if (ui::Button* b = btn("Same place")) b->onClick();
    check(rkey("at").str() == "cue" && btn("Cue") && btn("Cue = now"), "Start at: its own cue");
    {
      std::vector<ui::NumberField*> nf;
      std::vector<ui::TextField*> tf;
      fields(fields, rest::findSheet("refs"), nf, tf);
      check(tf.size() == 1, "the cue's time field");
      if (tf.size() == 1) tf[0]->onEnter("0:02");
      check(rkey("cue").num() == 2 && std::fabs(E.refAt - 2) < 1e-6, "typing 0:02 starts it there");
    }
    waitFor([&] { return false; }, 30);
    if (ui::Button* b = btn("Cue = now")) b->onClick();
    check(rkey("cue").num() > 2 && rkey("cue").num() < 4, "Cue = now takes the place it is at");
    A->play(0);
    const int p1 = E.refPlays;
    waitFor([&] { return false; }, 20);
    check(E.refPlays == p1 + 1, "it starts with the song");
    A->locate(40);
    waitFor([&] { return false; }, 20);
    check(E.refPlays == p1 + 2, "and again after a jump");
    const int st0 = E.refStops;
    A->stop();
    waitFor([&] { return false; }, 60);
    check(E.refStops == st0 + 1, "and stops with it");
    check(rest::parseTime("1:32") == 92 && rest::parseTime("92.5") == 92.5 && rest::parseTime("x") < 0 && rest::parseTime("1:75") < 0, "times as people type them");
    check(rest::refGainDb(-14, -9, 1) == -4 && rest::refGainDb(-14, -70, 0) == 24, "the gain, within -30 and +24 dB");
    // the two spectra: one scale. A 1 kHz tone of -6 dB in both, once from the file and once as the engine reports it
    {
      files::Pcm t;
      t.sr = 48000;
      for (int i = 0; i < 48000; ++i) t.L.push_back((float)(0.5 * std::sin(2 * ai::kPi * 1000 * i / 48000.0)));
      std::vector<float> mag;
      check(rest::magsAt(t, 0.5, mag) && !rest::magsAt(t, 0.05, mag), "a window of the reference, none before its first");
      rest::magsAt(t, 0.5, mag);
      song::LiveSpectrum sp;
      const double h = std::log(1000.0) / (song::LiveSpectrum::P - 1) / 2, bw = 48000.0 / 8192;
      for (int i = 0; i < song::LiveSpectrum::P; ++i) {
        const double f = 20 * std::exp(2 * h * i);
        const int lo = std::max(1, (int)std::lround(f * std::exp(-h) / bw)), hi = std::max(lo, (int)std::lround(f * std::exp(h) / bw));
        double s = 0;
        for (int k = lo; k <= hi; ++k) s += (double)mag[(size_t)k] * mag[(size_t)k];
        sp.db.push_back((float)(10 * std::log10(s / (hi - lo + 1) + 1e-14)));
      }
      const rest::Thirds a = rest::thirdsOf(mag, t.sr), b = rest::thirdsOf(sp);
      const int k1 = 15;  // 1 kHz
      check(std::fabs(rest::thirdHz(k1) - 1000) < 1 && a[(size_t)k1] > 100 * a[(size_t)k1 - 3], "the tone lies in its band");
      check(std::fabs(10 * std::log10(a[(size_t)k1] / b[(size_t)k1])) < 1.5, "file and engine agree");
      rest::Thirds m{}, q{};
      for (int k = 0; k < rest::kThirds; ++k) { m[(size_t)k] = 1; q[(size_t)k] = k < 7 ? 1 : k < 13 ? 0.5 : 0.25; }
      const auto L = rest::bandLights(m, q);
      check(L.size() == 4 && L[0].state == 1 && L[1].state == 2 && L[2].state == 3 && L[1].text == "+3.0 dB, mix louder", "the four lights");
    }
    {  // the engine's side: the mix fades out, the reference in, no click, back to untouched
      al::ref::Reference X;
      auto tone = std::make_shared<const std::vector<float>>(48000, 0.5f);
      std::vector<float> l(480, 0.25f), r(480, -0.25f);
      X.process(l.data(), r.data(), 480, 48000);
      check(l[479] == 0.25f && r[479] == -0.25f, "no reference: the mix is untouched");
      auto* so = new al::pv::Sound();
      so->sL = tone; so->rate = 48000; so->at = 0.5;
      X.gain = 0.5f; X.on = true;
      X.pv.play(so);
      float last = 0.25f, step = 0;
      auto block = [&] { l.assign(480, 0.25f); r.assign(480, -0.25f); X.process(l.data(), r.data(), 480, 48000); for (float v : r) { step = std::max(step, std::fabs(v - last)); last = v; } };
      last = -0.25f;
      for (int i = 0; i < 20; ++i) block();
      check(std::fabs(l[479] - 0.25f) < 1e-3 && std::fabs(r[479] - 0.25f) < 1e-3, "the reference alone, at its gain");
      X.on = false;
      for (int i = 0; i < 20; ++i) block();
      check(std::fabs(l[479] - 0.25f) < 1e-4 && std::fabs(r[479] + 0.25f) < 1e-4 && step < 0.01, "the mix again, without a click");
      X.on = true;
      for (int i = 0; i < 40; ++i) block();
      check(std::fabs(r[479]) < 1e-4, "past the reference's end: silence, not the mix");
    }
    R.run("ref.mode");
    R.run("ref.mode");
    if (ui::Button* b = btn("Match loudness")) b->onClick();
    if (ui::Button* b = btn("the target of my references")) b->onClick();
    A->play(0);
    waitFor([&] { return false; }, 60);
    shot("references");
    A->stop();
    R.run("ref.loopLoud");
    check(waitFor([&] { return S->loopOn && rkey("cue").num() > 2; }), "Loop the loudest 8 bars");
    check(std::fabs(rkey("cue").num() - 3) < 0.3, "the reference is cued at its loudest part (3 s)");
    for (int i = 0; i < 9; ++i) host.nextOpen.push_back(out + "/ref.wav");
    if (ui::Button* b = btn("Add reference\xE2\x80\xA6")) b->onClick();
    check(waitFor([&] { return S->value().get("refs").size() == 8; }), "eight at most");
    R.run("ref.flip");
    check(!E.refOn, "the mix again");
    if (ui::Button* b = btn("\xE2\x9C\x95")) b->onClick();
    check(S->value().get("refs").size() == 7, "a reference is removed");
    rest::findSheet("refs")->close();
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
    check(!A->arcRow->hidden() && !A->arcHead->hidden() && A->arcRow->children().size() == 1, "it has its own row under the ruler");
    waitFor([&] { return false; }, 200);
    ui::View* lane = A->arcRow->children()[0].get();
    lane->pointer({PointerEvent::Move, 0, 0}, {(float)((20.5 - A->view().x0) * A->view().ppb), 20});
    waitFor([&] { return false; }, 5);
    shot("energy-arc-point");
    lane->pointer({PointerEvent::Down, 0, 0, 0}, {(float)((20.5 - A->view().x0) * A->view().ppb), 20});
    check(A->cursor() == 20, "a click in the row moves the playhead there");
    lane->pointer({PointerEvent::Down, 0, 0, 1}, {200, 20});
    waitFor([&] { return false; }, 5);
    shot("energy-arc-menu");
    app->ui().closeLayersAbove(nullptr);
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
    ui::SignView* record = rest::findSheet("album")->sign;
    check(!record->hidden() && record->running() && record->sign() == ui::Sign::Record, "a record turns while the album is made");
    settle(0.1);
    shot("album-making");
    for (int i = 0; i < 200 && !done; ++i) { waitFor([&] { return done; }, 60); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    check(ok && fs::exists(out + "/Album.wav") && fs::exists(out + "/Album.cue"), "the album: one WAV and a cue sheet (" + why + ")");
    check(record->hidden() && !record->running(), "and is gone when it is done");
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
    expect = (int)S->tracks.size();  // groups and returns too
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
    {  // groups, returns, sends, automation, markers, tempo changes, warps, fades; and what was left out
      song::Song X;
      X.openValue(parse(R"({"bpm":120,"sigN":3,"sigD":4,"master":-3,"tempo":[{"b":32,"bpm":140,"ramp":false}],"tracks":[
        {"id":"g","kind":"group","name":"Drums & bass","color":"#ff0000","vol":0.5,"clips":[],"fx":[{"id":"e","type":"eq","p":{}}]},
        {"id":"k","kind":"audio","name":"Kick","grp":"g","vol":0.7,"pan":-0.5,"sends":{"r":0.4},"sendPre":{"r":true},"clips":[],"fx":[]},
        {"id":"b","kind":"inst","name":"Bass","grp":"g","mute":true,"vol":0.8,"clips":[{"id":"c1","name":"Riff","start":4,"len":8,"off":2,"notes":[{"p":40,"s":3,"l":1,"v":0.9}],"env":{"vol":[{"b":0,"v":1}]}}],"fx":[]},
        {"id":"p","kind":"inst","name":"Pad","out":"r","solo":true,"clips":[],"fx":[]},
        {"id":"r","kind":"return","name":"Echo","vol":1,"clips":[],"fx":[]}],
        "sections":[{"id":"s1","name":"Intro","start":0,"len":16,"color":"#00ff00"},{"id":"s2","name":"Drop <1>","start":16,"len":16,"color":"#0000ff"}],
        "pauto":{"t:k:vol":[{"b":0,"v":0.2},{"b":16,"v":0.9},{"b":20,"v":0.4,"s":"h"},{"b":24,"v":0.6}],"t:k:pan":[{"b":0,"v":0,"c":0.6},{"b":8,"v":1}],
                 "t:b:sd-r":[{"b":0,"v":0},{"b":4,"v":0.5}],"t:g:fx:e:gain":[{"b":0,"v":0.5}],"t:p:vol":[{"b":0,"v":0.5}]},"pautoOff":{"t:p:vol":true}})"), "rich");
      fs::create_directories(out + "/daw-x");
      X.writeAudio(out + "/daw-x", err);
      std::vector<float> L(96000);
      for (size_t i = 0; i < L.size(); ++i) L[i] = std::sin(i * 0.03f) * 0.4f;
      const std::string buf = X.addAudio(L, {}, 48000, err), clip = X.addAudioClip(1, buf, 8, "Loop");
      X.editClip(clip, "test", [](Value& c) { c = fm::objWith(fm::objWith(c, fm::key("fi"), num(0.25)), fm::key("len"), num(6)); return true; });
      std::vector<song::WarpPt> wp = {{0, 0}, {1, 3}, {2, 6}};
      X.setWarp(clip, true, &wp, false);
      std::vector<std::string> gone, gone2;
      check(rest::exportDawproject(X, out + "/rich.dawproject", err, &gone), "a song with groups and automation goes out " + err);
      auto says = [](const std::vector<std::string>& v, const char* t) { for (auto& l : v) if (l.find(t) != std::string::npos) return true; return false; };
      check(says(gone, "Effects: ") && says(gone, "switched off") && says(gone, "Envelopes inside 1 clip") && says(gone, "Automation of 1 instrument or effect knob"),
            "it says what was left out");
      for (auto& l : gone) std::printf("     left out: %s\n", l.c_str());
      Value w;
      std::vector<rest::DawAudioClip> wa;
      check(rest::readDawproject(out + "/rich.dawproject", out + "/daw", w, wa, err, &gone2), "and comes back " + err);
      song::Song Y;
      Y.openValue(w, "back");
      check(Y.tracks.size() == 5 && Y.tracks[0].group && Y.tracks[1].grp == Y.tracks[0].id && Y.tracks[2].grp == Y.tracks[0].id && Y.tracks[4].kind == "return",
            "the group holds its two tracks, the return is a return");
      if (Y.tracks.size() == 5) {
        const std::string r = Y.tracks[4].id, k = Y.tracks[1].id;
        check(Y.tracks[1].sends.size() == 1 && Y.tracks[1].sends[0].first == r && std::fabs(Y.tracks[1].sends[0].second - 0.4) < 1e-6 && Y.tracks[1].sendPre.size() == 1,
              "the send, its level and before the fader");
        check(Y.tracks[3].out == r && Y.tracks[1].out.empty() && Y.tracks[3].solo && Y.tracks[2].mute && std::fabs(Y.tracks[1].pan + 0.5) < 1e-6 && std::fabs(Y.masterDb + 3) < 0.01,
              "outputs, solo, mute, pan and the master level");
        auto same = [&](const char* a, const std::string& b) {
          double worst = 0;
          if (!Y.pauto.count(b)) return 9.0;
          for (double t = 0; t < 26; t += 0.1) worst = std::max(worst, std::fabs(song::ptsAt(X.pauto.at(a), t, 0) - song::ptsAt(Y.pauto.at(b), t, 0)));
          return worst;
        };
        const double v = same("t:k:vol", "t:" + k + ":vol"), p = same("t:k:pan", "t:" + k + ":pan"), d = same("t:b:sd-r", "t:" + Y.tracks[2].id + ":sd-" + r);
        check(v < 0.025 && p < 0.025 && d < 0.025, "volume, pan and send automation keep their lines (off by " + std::to_string(v) + ", " + std::to_string(p) + ", " + std::to_string(d) + ")");
        check(Y.tracks[1].lanes.size() == 2, "their lanes are open under the track");
        check(Y.tracks[2].clips.size() == 1 && Y.tracks[2].clips[0].off == 2 && Y.tracks[2].clips[0].notes.size() == 1 && Y.tracks[2].clips[0].notes[0].p == 40 &&
                  std::fabs(Y.tracks[2].clips[0].notes[0].s - 1) < 1e-6, "the MIDI clip with its offset");
      }
      check(Y.sections.size() == 2 && Y.sections[1].name == "Drop <1>" && Y.sections[0].len == 16, "sections come back from the markers");
      check(w.get("tempo").size() == 1 && w.get("tempo").at(0).get("bpm").num() == 140 && w.get("sigN").num() == 3, "tempo change and time signature");
      check(wa.size() == 1 && wa[0].track == 1 && wa[0].warp.size() == 3 && std::fabs(wa[0].warp[1].second - 3) < 1e-6 && std::fabs(wa[0].fi - 0.25) < 1e-6 && wa[0].len == 6,
            "the audio clip with its warp markers and fade");
    }
    {  // as Bitwig writes it: clips inside clips, loops, folders with a master role, decibels
      const std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?><Project version="1.0"><Application name="Bitwig Studio" version="5.0"/>
        <Transport><Tempo max="666" min="20" unit="bpm" value="150" id="id0"/><TimeSignature denominator="4" numerator="4" id="id1"/></Transport>
        <Structure><Track contentType="tracks" loaded="true" id="t0" name="Bus"><Channel role="master" destination="m" id="c0"><Volume unit="decibel" value="-6" id="v0"/></Channel>
          <Track contentType="notes" loaded="true" id="t1" name="Lead"><Channel role="regular" destination="c0" id="c1"><Devices><ClapPlugin deviceName="Surge XT" deviceRole="instrument"/></Devices><Volume unit="linear" max="2" min="0" value="1" id="v1"/></Channel></Track>
          <Track contentType="audio" loaded="true" id="t2" name="Beat"><Channel role="regular" destination="m" id="c2"/></Track></Track>
          <Track contentType="audio notes" id="t9" name="Master"><Channel role="master" id="m"/></Track></Structure>
        <Arrangement id="a"><Lanes timeUnit="beats" id="l">
          <Lanes track="t1" id="l1"><Clips id="x1"><Clip time="8" duration="10" playStart="1" loopStart="0" loopEnd="4" name="Arp"><Notes id="n"><Note time="0" duration="0.5" key="60" vel="0.5"/><Note time="2" duration="0.5" key="64" vel="0.5"/></Notes></Clip></Clips>
            <Points id="p"><Target parameter="v1"/><RealPoint time="0" value="1" interpolation="linear"/><RealPoint time="8" value="0.5" interpolation="linear"/></Points>
            <Points id="p2"><Target parameter="cutoff"/><RealPoint time="0" value="1"/></Points></Lanes>
          <Lanes track="t2" id="l2"><Clips id="x2"><Clip time="4" duration="8" playStart="0" name="Break"><Clips id="x3"><Clip time="0" duration="8" contentTimeUnit="beats" playStart="2">
            <Warps contentTimeUnit="seconds" timeUnit="beats" id="w"><Audio channels="1" duration="4" sampleRate="48000"><File path="audio/b.wav"/></Audio><Warp time="0" contentTime="0"/><Warp time="12" contentTime="4"/></Warps></Clip></Clips></Clip></Clips></Lanes>
        </Lanes></Arrangement></Project>)";
      fm::zip::Writer z;
      z.add("project.xml", xml, true);
      z.add("audio/b.wav", "RIFF", false);
      z.finish();
      { std::ofstream o(out + "/bitwig.dawproject", std::ios::binary); o.write(z.bytes().data(), (std::streamsize)z.bytes().size()); }
      Value w;
      std::vector<rest::DawAudioClip> wa;
      std::vector<std::string> gone;
      check(rest::readDawproject(out + "/bitwig.dawproject", out + "/daw", w, wa, err, &gone), "a project as Bitwig writes it opens " + err);
      song::Song Y;
      Y.openValue(w, "bitwig");
      check(Y.tracks.size() == 3 && Y.tracks[0].group && Y.tracks[1].grp == Y.tracks[0].id && Y.tracks[2].out == "master" && std::fabs(Y.tracks[0].vol - 0.501) < 0.001,
            "its folder is a group, with levels in decibels");
      const auto& C = Y.tracks[1].clips;
      check(C.size() == 3 && C[0].start == 8 && C[0].len == 3 && C[0].off == 1 && C[1].start == 11 && C[1].len == 4 && C[1].off == 0 && C[2].start == 15 && C[2].len == 3,
            "a looped clip becomes one clip per round (" + std::to_string(C.size()) + ")");
      check(wa.size() == 1 && wa[0].start == 4 && wa[0].len == 8 && wa[0].off == 2 && wa[0].warp.size() == 2, "a clip inside a clip comes once, at the right place");
      check(gone.size() == 2 && gone[0].find("Surge XT") != std::string::npos, "plug-ins and other automation are named as left out");
    }
    host.nextOpen = {out + "/song.dawproject"};
    R.run("file.importDawproject");
    settle(0.3);
    check(A->song() && A->song() != S && (int)A->song()->tracks.size() == expect && std::fabs(A->song()->bpm - 131) < 1e-6,
          "Open a DAWproject: a new song with the tracks and the tempo");
    shot("dawproject-left-out");
  }


  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
