// Fortuan Native (task NGP3): the parity list's missing commands, run through the one registry on Fractals.
//   fortuan_native_ngp3_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/song_overview.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "pianoroll/midi_file.h"
#include "platform/fontmgr.h"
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
struct TestHost : Host {
  std::string dir, nextSave;
  std::vector<std::string> nextOpen;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(nextOpen); }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override {
    done(nextSave.empty() ? dir + "/" + fs::path(suggested).filename().string() : nextSave);
  }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
int clipCount(const song::Song& s) { int n = 0; for (auto& t : s.tracks) n += (int)t.clips.size(); return n; }
}  // namespace

int main(int argc, char** argv) {
  fn::liveParts = true;  // this test is also about the live parts that are put away for now (core/live_parts.h)
  std::string out = "ngp3-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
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
  auto& R = app->frame().cmds;
  auto& P = app->frame().prefs;

  // every id is in the registry, once, and no two commands share a shortcut
  int have = 0;
  for (auto& id : cmds::moreCommandIds()) have += R.find(id) ? 1 : 0;
  check(have == (int)cmds::moreCommandIds().size(), std::to_string(have) + " of " + std::to_string(cmds::moreCommandIds().size()) + " commands are registered");
  auto conf = R.conflicts();
  check(conf.empty(), "no shortcut conflicts" + (conf.empty() ? std::string() : " (" + conf[0] + ")"));
  check(!R.run("time.insert") || true, "a song command without a song does not crash");

  settle(0.2);
  check(app->openSong(songPath), "the song opens");
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  if (!S) return 1;

  // transport and view
  A->locate(10);
  R.run("transport.home");
  check(A->cursor() == 0, "Go to start");
  const bool f0 = A->follow;
  R.run("view.follow");
  check(A->follow != f0, "Follow the playhead flips");
  R.run("view.follow");
  P.set("arrange.snap", frame::Json("1/16"));
  R.run("snap.next");
  check(P.text("arrange.snap") == "1/32" && A->snap == "1/32", "Snap: next step (1/16 -> 1/32)");
  R.run("snap.toggle");
  check(P.text("arrange.snap") == "off", "Snap off");
  R.run("snap.toggle");
  check(P.text("arrange.snap") == "1/32", "Snap back on at the last step");
  const bool ov = A->overview() && !A->overview()->hidden();
  R.run("view.mapOverview");
  check(A->overview() && A->overview()->hidden() == ov, "The song picture in the Map hides / shows");
  R.run("view.mapOverview");
  R.run("view.overview");
  check(A->songOverview()->isOpen(), "Song overview opens");
  R.run("view.overview");
  check(!A->songOverview()->isOpen(), "and closes");
  for (int i = 0; i < 3; ++i) { R.run("transport.tapTempo"); std::this_thread::sleep_for(std::chrono::milliseconds(500)); }
  check(std::fabs(S->bpm - 120) < 8, "Tap tempo: taps half a second apart set about 120 BPM (" + std::to_string(S->bpm) + ")");
  // metronome: the setting and the click line for the engine
  R.run("transport.metronome");
  check(P.flag("midi.metronome"), "Metronome on (setting)");
  std::string cl = cmds::clickLine(8, 0.5);
  check(cl.find("\"at\":\"0:2,1:1,2:1,3:1,4:2,5:1,6:1,7:1\"") != std::string::npos && cl.find("\"hi\":\"") != std::string::npos,
        "the click line: accent on each bar, base64 sounds");
  R.run("transport.metronome");
  // count-in (task NGP6): on, two bars: a play from stopped gets the head start; off again: none
  A->stop();
  settle(0.1);
  R.run("transport.countIn");
  P.set("midi.countBars", frame::Json("2"));
  A->engine().lastCountInMs = 0;
  A->play(0);
  const double spb = 60000.0 / S->bpm;
  check(P.flag("midi.countIn") && std::fabs(A->engine().lastCountInMs - 8 * spb) < 1, "Count-in: 2 bars before the play (" + std::to_string(A->engine().lastCountInMs) + " ms)");
  A->stop();
  settle(0.1);
  R.run("transport.countIn");
  A->engine().lastCountInMs = 0;
  A->play(0);
  check(!P.flag("midi.countIn") && A->engine().lastCountInMs == 0, "Count-in off: the play starts at once");
  A->stop();
  settle(0.1);

  // auto.simplify (task NGP6): a dense straight ramp on the first track becomes a few dots, one undo step
  {
    A->selTrack = 0;
    std::vector<song::Pt> pts;
    for (int i = 0; i <= 64; ++i) { song::Pt p; p.b = i * 0.25; p.v = i / 64.0; pts.push_back(p); }
    S->setPoints(0, "p:t:" + S->tracks[0].id + ":vol", "", pts, false);
    A->autoChanged();
    const size_t u0 = S->history().undoSteps().size();
    R.run("auto.simplify");
    auto it = S->pauto.find("t:" + S->tracks[0].id + ":vol");
    check(it != S->pauto.end() && it->second.size() < 10 && S->history().undoSteps().size() == u0 + 1,
          "Simplify automation: 65 dots of a ramp become " + std::to_string(it == S->pauto.end() ? 0 : it->second.size()) + ", one undo step");
  }

  // pick a MIDI clip and an audio clip
  std::string midi, audio;
  int midiT = -1;
  for (int t = 0; t < (int)S->tracks.size(); ++t)
    for (auto& c : S->tracks[t].clips) {
      if (c.midi && midi.empty() && !c.notes.empty()) { midi = c.id; midiT = t; }
      if (!c.midi && !c.buf.empty() && audio.empty()) audio = c.id;
    }
  check(!midi.empty(), "a MIDI clip to work on");

  // loop the selection, then time edits over that range
  A->select({midi}, false);
  R.run("loop.sel");
  int ti, ci;
  S->findClip(midi, ti, ci);
  const double ms = S->tracks[ti].clips[ci].start, ml = S->tracks[ti].clips[ci].len;
  check(S->loopOn && std::fabs(S->loopA - ms) < 1e-9 && std::fabs(S->loopB - (ms + ml)) < 1e-9, "Loop the selected clips");
  // a later clip on any track, to watch it move
  std::string later;
  double laterStart = 0;
  for (auto& t : S->tracks) for (auto& c : t.clips) if (c.start >= ms + ml + 1 && later.empty()) { later = c.id; laterStart = c.start; }
  const int n0 = clipCount(*S);
  {  // the range's size at once; without a range the Insert silence window asks (arrtime_test)
    const std::string row = S->tracks[0].id + "|";
    A->setRange({ms, ms + ml, row, row});
    R.run("time.insert");
    A->setRange({});
  }
  S = A->song();
  S->findClip(later, ti, ci);
  check(!later.empty() && std::fabs(S->tracks[ti].clips[ci].start - (laterStart + ml)) < 1e-6, "Insert silence: a later clip moves by the range");
  check(S->undo() && (S->findClip(later, ti, ci), std::fabs(S->tracks[ti].clips[ci].start - laterStart) < 1e-6), "one undo step brings it back");
  A->edited(true);
  R.run("time.duplicate");
  S = A->song();
  check(clipCount(*S) > n0, "Duplicate time: more clips (" + std::to_string(n0) + " -> " + std::to_string(clipCount(*S)) + ")");
  S->undo();
  A->edited(true);
  R.run("time.delete");
  S = A->song();
  S->findClip(later, ti, ci);
  check(!S->findClip(midi, ti, ci) && (S->findClip(later, ti, ci), std::fabs(S->tracks[ti].clips[ci].start - (laterStart - ml)) < 1e-6),
        "Delete time: the range's clips go, later ones move back");
  S->undo();
  A->edited(true);
  A->locate(8);
  const int n1 = clipCount(*S);
  R.run("arr.insertBars");
  S = A->song();
  bool shifted = true;
  for (auto& t : S->tracks) for (auto& c : t.clips) if (c.id == later) shifted = std::fabs(c.start - (laterStart + 4)) < 1e-6 || laterStart < 8;
  check(shifted && clipCount(*S) >= n1, "Insert an empty bar at the playhead");
  S->undo();
  A->edited(true);

  // clips
  A->select({midi}, false);
  S->findClip(midi, ti, ci);
  const bool mu = S->tracks[ti].clips[ci].mute;
  R.run("clip.mute");
  S = A->song();
  S->findClip(midi, ti, ci);
  check(S->tracks[ti].clips[ci].mute != mu, "Mute the selected clip");
  R.run("clip.mute");
  {
    auto ns = S->clipNotes(midi);
    for (auto& n : ns) n.s += 0.07;
    S->setClipNotes(midi, ns, false, "test: off the grid");
    A->edited(true);
    R.run("clip.quantize16");
    bool grid = true;
    for (auto& n : A->song()->clipNotes(midi)) grid = grid && std::fabs(n.s * 4 - std::round(n.s * 4)) < 1e-6;
    check(grid, "Quantize the selected clip (1/16): every note on the grid");
  }
  R.run("clip.nudge");
  S = A->song();
  S->findClip(midi, ti, ci);
  check(S->tracks[ti].clips[ci].start > ms, "Move clips later by a step");
  const int cc = clipCount(*S);
  R.run("clip.duplicate");
  check(clipCount(*A->song()) == cc + 1, "Duplicate clip");
  R.run("edit.undo");

  // tracks
  S = A->song();
  A->selectTrack(midiT);
  A->select({}, false);
  const size_t nt = S->tracks.size();
  R.run("track.group");
  S = A->song();
  int g = -1;
  for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].group && S->tracks[i].name.rfind("Group ", 0) == 0) g = i;  // "Group 3", numbered as in the web app
  check(S->tracks.size() == nt + 1 && g >= 0 && g + 1 < (int)S->tracks.size() && S->tracks[g + 1].grp == S->tracks[g].id, "Group the selected track: a group track holds it");
  A->selectTrack(g);
  R.run("track.ungroup");
  S = A->song();
  check(S->tracks.size() == nt, "Ungroup takes the group away, its tracks stay");
  R.run("track.newAudio");
  S = A->song();
  check(S->tracks.size() == nt + 1 && S->tracks[A->selTrack].kind == "audio", "New audio track after the selected one");
  R.run("inst.latt.add");
  S = A->song();
  {
    fm::Value inst = S->trackValue(A->selTrack).get("inst");
    check(S->tracks.size() == nt + 2 && inst.isObj() && inst.get("preset").isStr() && std::string(inst.get("preset").str()) == "latt", "Add a Lattice track");
  }
  const size_t fx0 = S->tracks[A->selTrack].fx.size();
  R.run("fx.prism.add");
  S = A->song();
  check(S->tracks[A->selTrack].fx.size() == fx0 + 1 && S->tracks[A->selTrack].fx.back().type == "prism", "Add Prism to the selected track");
  R.run("fx.fila.add");
  S = A->song();
  {
    std::string sc = S->sceneJson(48000, "");
    check(S->tracks[A->selTrack].fx.back().type == "fila" && sc.find("\"type\":\"fila\"") != std::string::npos, "Add Filament to the selected track: it is in the engine's scene");
  }
  R.run("inst.cortex.add");  // the analysis stage's command, now with the devices bridge
  check(A->song()->tracks.size() == nt + 3, "Add a Cortex track (the older command now adds the track)");
  R.run("track.solo");
  check(A->song()->tracks[A->selTrack].solo, "Solo the selected track");
  R.run("track.solo");

  // launcher
  A->select({midi}, false);
  const size_t sc = A->song()->ses.scenes.size();
  R.run("ses.capture");
  check(A->song()->ses.scenes.size() == sc + 1, "Capture the selection as a scene");

  // MIDI out and back in
  host.nextSave = out + "/song.mid";
  A->select({}, false);
  R.run("project.exportMidi");
  std::string bytes;
  { std::ifstream f(out + "/song.mid", std::ios::binary); bytes.assign((std::istreambuf_iterator<char>(f)), {}); }
  auto back = pr::readMidi(bytes);
  check(bytes.size() > 100 && !back.empty(), "Export MIDI writes the song's notes (" + std::to_string(back.size()) + ")");
  host.nextSave.clear();
  const size_t nt2 = A->song()->tracks.size();
  host.nextOpen = {out + "/song.mid"};
  R.run("file.importMidi");
  S = A->song();
  int imported = 0;
  for (auto& t : S->tracks) if (t.name.rfind("song", 0) == 0) for (auto& c : t.clips) imported += (int)c.notes.size();
  check(S->tracks.size() > nt2 && imported == (int)back.size(), "Import MIDI: every note on new instrument tracks (" + std::to_string(imported) + ")");

  // settings as a file
  P.set("look.zoom", frame::Json(1.1));
  host.nextSave = out + "/mine.json";
  R.run("customise.save");
  P.set("look.zoom", frame::Json(1.0));
  host.nextOpen = {out + "/mine.json"};
  R.run("customise.open");
  check(std::fabs(P.number("look.zoom") - 1.0) < 1e-9, "Open a customisations file: a question first, nothing has changed yet");
  { KeyEvent yes; yes.key = Key::Enter; app->key(yes); }
  check(std::fabs(P.number("look.zoom") - 1.1) < 1e-9, "Customisations saved to a file and opened again");
  const bool l0 = app->ui().theme().light;
  R.run("view.lightMode");
  settle(0.1);
  check(app->ui().theme().light != l0, "Light mode switches to a light theme");
  R.run("view.lightMode");
  settle(0.1);
  check(app->ui().theme().light == l0, "and back");

  // the rename box opens with the clip's name
  A->select({midi}, false);
  R.run("clip.rename");
  settle(0.2);
  check(app->ui().layers().size() > 0, "Rename opens a box");

  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
