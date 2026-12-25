// Fortuan Native (task NGP2): the last native gaps: preview sound, live notes from Chord Match, new audio saved in the song.
//   fortuan_native_ngp2_test --out DIR [--song FILE] [--engine]      (exit 0 = every check passed)
// Test clock (SimEngine) counts what would sound: a Sample browser preview reaches the engine at the file's rate, Chord
// Match's pads play live notes on the track, a sample added to a track, a bounced clip and audio files dropped on a track
// row become audio of the song that a save writes into the .421 and a reopen reads back. --engine (FN_ENGINE builds): the
// preview reaches 421Thalamus linked in-process.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "clipfx/model.h"
#include "clipfx/tools.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "midiwin/midiwin.h"
#include "platform/fontmgr.h"
#include "samples/install.h"
#include "samples/library.h"
#include "song/engine.h"
#include "song/song.h"
#if defined(FN_ENGINE)
#include "thalamus.h"
#endif

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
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
std::vector<float> sine(double hz, double secs, double sr) {
  std::vector<float> v((size_t)(secs * sr));
  for (size_t i = 0; i < v.size(); ++i) v[i] = (float)(0.3 * std::sin(2 * 3.14159265358979323846 * hz * (double)i / sr));
  return v;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "ngp2-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  bool engine = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
    else if (a == "--engine") engine = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();

  // two sounds on disk: a mono 44.1 kHz tone and a stereo 48 kHz tone
  const std::string toneA = out + "/tone 330.wav", toneB = out + "/tone 550 stereo.wav";
  auto a441 = sine(330, 1.0, 44100), b48 = sine(550, 0.5, 48000);
  check(smp::writeWav(toneA, a441, {}, 44100) && smp::writeWav(toneB, b48, b48, 48000), "test sounds written");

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
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  settle(0.2);
  check(app->openSong(songPath), "the song opens");
  settle(0.5);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A ? A->song() : nullptr;
  check(S && !S->tracks.empty() && !S->audioDir().empty(), "it has tracks and an audio folder");
  if (!S) return 1;
  song::Engine& E = A->engine();

  // ---- 1. the preview voice: Sample browser
  {
    smp::ArrangeSampleHost sh(host, A);
    smp::Sample x;
    x.path = toneA;
    x.name = "tone 330";
    std::string why;
    const int before = E.previewsPlayed;
    bool ok = sh.preview(x, 1.0, &why);
    check(ok && E.previewsPlayed == before + 1 && E.previewFrames >= 44100 && std::fabs(E.previewRate - 44100) < 1,
          "Sample browser preview reaches the engine at the file's own rate (" + why + ")");
    sh.preview(x, 1.5, &why);
    check(std::fabs(E.previewRate - 66150) < 1 && E.previewStops >= 2, "at a song-tempo rate of 1.5 it plays faster, and a new pick stops the last one");
    const int st = E.previewStops;
    sh.stopPreview();
    check(E.previewStops == st + 1, "closing the browser stops the preview");
    smp::Sample bad;
    bad.path = out + "/missing.wav";
    bad.name = "missing";
    why.clear();
    ok = sh.preview(bad, 1, &why);
    check(!ok && !why.empty(), "a file that cannot be read says so (" + why + ")");

    // ---- 2a. the sample goes into the song on the selected track at the playhead
    A->locate(12);
    A->selTrack = -1;
    const size_t nt = S->tracks.size();
    x.path = toneB;
    x.name = "tone 550 stereo";
    ok = sh.insert(x, &why);
    S = A->song();
    check(ok && S->tracks.size() == nt + 1 && S->tracks.back().clips.size() == 1 && std::fabs(S->tracks.back().clips[0].start - 12) < 1e-9 &&
              S->audio.count(S->tracks.back().clips[0].buf) && S->hasNewAudio(),
          "To a track: the sample is a clip at beat 12 on a new audio track, its audio new in the song (" + why + ")");
  }

  // ---- 1b. Chord Match pads sound on the track's instrument (live notes)
  {
    auto& h = midiwin::hub();
    const int on = E.notesOn, off = E.notesOff;
    check(bool(h.noteOut), "Chord Match's note out is connected to the engine");
    h.padDown(0, 0, 0.8f);
    h.padUp(0, 0);
    h.padDown(2, 6, 0.8f);
    h.padUp(2, 6);
    check(E.notesOn > on && E.notesOff - off == E.notesOn - on,
          "pads play live notes and every note is let go (" + std::to_string(E.notesOn - on) + " on, " + std::to_string(E.notesOff - off) + " off)");
  }

  // ---- 2b. Bounce in place: the bounced audio becomes the song's own (not a loose temp WAV)
  std::string bounced;
  {
    std::string clip;
    for (auto& t : S->tracks)
      for (auto& c : t.clips)
        if (!c.midi && !c.buf.empty() && clip.empty() && c.buf.rfind("bnc", 0) != 0 && c.len > 0) clip = c.id;
    check(!clip.empty(), "an audio clip to bounce");
    clipfx::SongHooks hk;
    hk.song = [A] { return A->song(); };
    hk.selection = [clip] { return std::vector<std::string>{clip}; };
    hk.edited = [A](bool reload) { A->edited(reload); };
    hk.notify = [](const std::string&, int) {};
    auto m = clipfx::makeSongModel(hk);
    clipfx::BounceOpts o;
    int n = clipfx::bounce(*m, {clip}, out + "/bounce", o);
    S = A->song();
    int ti, ci;
    if (S->findClip(clip, ti, ci)) bounced = S->tracks[ti].clips[ci].buf;
    else
      for (auto& t : S->tracks) for (auto& c : t.clips) if (c.buf.rfind("bnc", 0) == 0) bounced = c.buf;
    check(n == 1 && !bounced.empty() && bounced.rfind("bnc", 0) == 0 && S->audio.count(bounced) && S->audio[bounced].enc == "flac",
          "Bounce in place: the new buffer " + bounced + " is audio of the song (a FLAC part at the next save)");
    check(S->wavPath(bounced).rfind(S->audioDir(), 0) == 0, "and its WAV is in the song's audio folder, where the engine reads");
  }

  // ---- 2c. audio files dropped on a track row: that track, at the beat under the pointer, one after the other
  {
    int target = -1;
    for (int i = 0; i < (int)S->tracks.size() && target < 0; ++i)  // an audio track (a drop on an instrument track makes a new one)
      if (!S->tracks[i].bus && !S->tracks[i].group)
        for (auto& c : S->tracks[i].clips) if (!c.midi && !c.buf.empty()) { target = i; break; }
    auto& h = midiwin::hub();
    ui::ArrTimeline* tl = A->timeline();
    bool placed = false;
    if (tl && target >= 0 && h.dropAt) {
      auto& V = A->view();
      V.y0 = std::max(0.f, A->rowTop(target) - 10);  // the row in view
      A->viewChanged();
      settle(0.2);
      SkRect r = tl->winRect();
      const double beat = std::ceil(V.x0) + 8;
      float x = r.left() + (float)((beat - V.x0) * V.ppb) + 1;
      float y = r.top() + A->rowTop(target) - V.y0 + A->rowHeight(target) / 2;
      // scroll the row into view if needed (a tall song): the drop only counts on a visible row
      if (y > r.top() && y < r.bottom()) {
        const float z = app->ui().zoom();
        midiwin::Hub::DropSpot d = h.dropAt(SkPoint::Make(x, y));
        const size_t before = S->tracks[target].clips.size(), nt = S->tracks.size();
        app->filesDropped({toneA, toneB}, x * z, y * z);
        settle(0.2);
        check(app->ui().focused() && app->ui().focused()->describe() == "Add audio", "dropped audio files ask what to do with them");
        app->ui().key({true, false, Key::Enter, 0});  // Continue: as audio, the other file too
        settle(0.2);
        S = A->song();
        double first = -1, second = -1;
        for (auto& c : S->tracks[target].clips) {
          if (c.name == "tone 330" && std::fabs(c.start - d.beat) < 1e-6) first = c.start;
          if (c.name == "tone 550 stereo" && c.start > d.beat) second = c.start;
        }
        placed = d.ok && S->tracks.size() == nt && S->tracks[target].clips.size() == before + 2 && std::fabs(first - d.beat) < 1e-6 && second > first;
        check(placed, "two files dropped on track " + std::to_string(target + 1) + " land on it at beat " + std::to_string(d.beat) + ", one after the other (" +
                          std::to_string(first) + ", " + std::to_string(second) + ")");
      }
    }
    if (placed) {  // the same drop on the Live page beside the song: onto the page, not into the song, one undo step a file
      ui::LoopDock* K = A->dock();
      fn::WithLiveParts parts;  // the loop dock is put away for now (core/live_parts.h)
      K->showPage(true);
      A->setDock(true);
      A->view().y0 = std::max(0.f, A->rowTop(target) - 100);
      A->viewChanged();
      settle(0.2);
      const SkRect r = tl->winRect();
      const float z = app->ui().zoom(), y = r.top() + A->rowTop(target) - A->view().y0 + A->rowHeight(target) / 2;
      const size_t before = S->tracks[target].clips.size(), nt = S->tracks.size(), u0 = S->history().undoSteps().size();
      app->filesDropped({toneA, toneB}, (r.left() + K->pageX(8) + 2) * z, y * z);
      settle(0.1);
      const auto& on = S->livePageClips[S->tracks[target].id];
      check(on.size() == 2 && std::fabs(on[0].start - 8) < 1e-6 && on[1].start > 8 && S->tracks[target].clips.size() == before && S->tracks.size() == nt &&
                S->history().undoSteps().size() == u0 + 2,
            "two files dropped on the Live page beside the song land on the page at bar 3 (" + std::to_string(on.size()) + " there)");
      A->undo();
      A->undo();
      check(S->livePageClips[S->tracks[target].id].empty() && S->tracks[target].clips.size() == before, "and undo takes them off again");
      A->redo();
      A->redo();
      A->setDock(false);
      settle(0.1);
    }
    if (!placed) check(false, "a visible audio track row to drop on (track " + std::to_string(target) + (tl ? "" : ", no timeline") + ")");
  }

  // ---- 2d. save + reopen: every new buffer is a part of the .421
  {
    std::string err;
    std::vector<std::string> bufs;
    for (auto& [id, a] : S->audio) if (a.enc == "flac" && a.part.rfind("audio/", 0) == 0) bufs.push_back(id);
    const std::string file = out + "/With new audio.421";
    check(S->save(file, err), "the song saves (" + err + ")");
    song::Song again;
    bool ok = again.open(file, err);
    int found = 0;
    for (auto& id : bufs) found += again.audio.count(id) ? 1 : 0;
    check(ok && found == (int)bufs.size() && again.audio.count(bounced), "after reopening, all " + std::to_string(bufs.size()) + " new buffers are in the file, the bounce too");
    int n = again.writeAudio(out + "/reopen", err);
    std::string wp = again.wavPath(bounced);
    check(n >= found && !wp.empty() && fs::exists(fs::u8path(wp)), "and they decode to WAV files the engine can play");
    // a second folder (an analysis) never moves the song's audio folder
    std::string dir0 = again.audioDir();
    again.writeAudio(out + "/elsewhere", err);
    check(again.audioDir() == dir0 && again.wavPath(bounced).rfind(dir0, 0) == 0, "decoding into another folder keeps the song's audio folder");
  }

  // ---- the real engine: the preview reaches 421Thalamus linked in-process
#if defined(FN_ENGINE)
  if (engine) {
    song::useThalamus();
    auto e = song::makeEngine();
    e->preview(a441, {}, 44100);
    check(thal::previewPlaying(), "421Thalamus holds the preview");
    e->previewStop();
    e.reset();
    // a click on a clip parked in the clip dock is heard: the app with the real engine, in real time
    app.reset();
    app = std::make_unique<AppCore>(host, 0, false);
    const auto T0 = std::chrono::steady_clock::now();
    const double n0 = now;
    float top = 0;
    auto live = [&](double secs, const std::function<bool()>& until) {
      const double end = now + secs;
      top = 0;
      std::vector<std::pair<std::string, song::Meter>> m;
      while (now < end && !(until && until())) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        frame(n0 + std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count() - now);
        if (app->arrangement() && app->arrangement()->engine().meters(m)) for (auto& [id, v] : m) top = std::max({top, v.l, v.r});
      }
    };
    live(0.2, nullptr);
    check(app->openSong(songPath), "the song opens with 421Thalamus");
    A = app->arrangement();
    S = A->song();
    live(20, [&] { return A->engine().statusJson().find("\"ok\":true") != std::string::npos; });
    std::string notes;
    for (auto& t : S->tracks) if (!t.bus && !t.mute && notes.empty()) for (auto& c : t.clips) if (c.midi && c.notes.size() > 3 && c.len <= 32) { notes = c.id; break; }
    std::string err;
    const std::string buf = S->addAudio(a441, a441, 44100, err), tone = S->addAudioClip(-1, buf, 0, "tone");
    std::string toneTrack;
    for (auto& t : S->tracks) for (auto& c : t.clips) if (c.id == tone) toneTrack = t.id;
    const std::string parkedN = S->parkClip(notes, -8, 60, true), parkedT = S->parkClip(tone, -20, 60, false);
    A->edited(true);
    live(3, nullptr);
    live(1, nullptr);
    const float quiet = top;
    check(quiet < 0.001f, "nothing sounds before the click (" + std::to_string(quiet) + ")");
    A->dock()->listen(parkedN);
    live(2.5, nullptr);
    check(top > 0.001f && A->dock()->listening() == parkedN, "a parked note clip is heard on its instrument (" + std::to_string(top) + ")");
    A->dock()->listen(parkedN);
    live(3, nullptr);
    live(0.5, nullptr);
    check(top < 0.01f && A->dock()->listening().empty(), "a second click stops it, no note hangs (" + std::to_string(top) + ")");
    A->dock()->listen(parkedT);
    live(0.4, nullptr);
    check(thal::previewPlaying(), "a parked audio clip is heard");
    A->dock()->listen(parkedT);
    live(0.3, nullptr);
    check(!thal::previewPlaying(), "and stops on a second click");
    // split stems: shared samples from a place inside the sound; they are let go once the sound is over or stopped
    {
      auto L = std::make_shared<const std::vector<float>>(44100 * 10, 0.05f), R = std::make_shared<const std::vector<float>>(44100 * 10, 0.05f);
      A->engine().previewFrom(L, R, 44100, 9.0);
      live(0.4, nullptr);
      check(A->engine().previewing() && L.use_count() == 2, "a stem plays from its last second, not copied");
      live(3, [&] { return !A->engine().previewing(); });
      check(!A->engine().previewing() && L.use_count() == 1, "it ends after that second and the samples are free again");
      A->engine().previewFrom(L, R, 44100, 0);
      live(0.3, nullptr);
      const bool on = A->engine().previewing();
      A->engine().previewStop();
      live(0.3, nullptr);
      check(on && !A->engine().previewing() && L.use_count() == 1, "stopped halfway, they are free too");
    }
    // a docked loop with a Volume envelope of twice its length: every second repeat is silent
    {
      const std::string track = toneTrack, dock = S->parkedToDock(parkedT, track);
      const double len = S->ses.slot(track, dock) ? S->ses.slot(track, dock)->len : 0;
      check(len > 0.5, "the parked tone becomes a loop (" + std::to_string(len) + " beats)");
      auto dot = [](double b, double v) { song::Pt q; q.b = b; q.v = v; return q; };
      check(S->setSlotEnv(track, dock, "vol", {dot(0, 0.75), dot(len - 0.01, 0.75), dot(len, 0), dot(2 * len, 0)}, 2 * len, false, "Envelope"), "with an envelope twice as long");
      A->edited(true);
      live(3, nullptr);
      song::Launcher& L = A->launcher();
      L.enterOnly();  // the song's own clips stay quiet
      if (!A->playing()) A->play(0);
      check(L.launch(track, dock, A->beatNow()), "it is launched");
      live(5, [&] { return L.state(track) && L.state(track)->playing == dock && A->beatNow() > L.state(track)->since; });
      float loud = 0, soft = 0;
      const double since = L.state(track) ? L.state(track)->since : 0, end = since + 6 * len;
      live(12, [&] {
        const double ph = (A->beatNow() - since) / len, at = ph - std::floor(ph);
        if (ph > 0 && at > 0.6 && at < 0.9) { float& to = int(ph) % 2 ? soft : loud; to = std::max(to, top); }
        top = 0;
        return A->beatNow() > end;
      });
      check(loud > 0.01f && soft < loud * 0.1f, "421Thalamus plays one repeat and keeps the next one silent (" + std::to_string(loud) + ", " + std::to_string(soft) + ")");
      A->stop();
    }
#ifndef _WIN32
    // sound recorded into a slot: the test microphone's tone, through the app's own take, then heard as a loop
    {
      setenv("AL_NULL_INPUT_TONE", "440", 1);
      live(0.3, nullptr);
      A->launcher().reset();
      const std::string scene = S->addScene("Take"), scene2 = S->addScene("Take 2");
      A->edited(true);
      live(2, nullptr);
      A->arm(toneTrack, true);
      ui::SlotRec& R = A->hSlotRec();
      R.bars = 1;
      A->locate(0);
      const double sec = S->tempo.span(0, 4);
      auto body = [&](const std::string& sc, double beats) {  // full length, and the tone from its first to its last moment
        const song::SlotClip* k = S->ses.slot(toneTrack, sc);
        files::Pcm p;
        if (!k || !files::readAudio(S->wavPath(k->buf), p, err)) { std::printf("  (%s %s)\n", k ? "unreadable" : "empty slot", err.c_str()); return false; }
        const size_t n = p.L.size(), w = (size_t)(p.sr * 0.02);
        float least = 1;
        for (size_t i = w; i + 2 * w < n; i += w) { float m = 0; for (size_t j = i; j < i + w; ++j) m = std::max(m, std::fabs(p.L[j])); least = std::min(least, m); }
        std::printf("  (%zu samples at %.0f, quietest 20 ms %.3f, clip %.2f beats)\n", n, p.sr, least, k->len);
        return k->len == beats && std::fabs((double)n / p.sr - sec * beats / 4) < 0.002 && least > 0.05f;
      };
      R.press(toneTrack, scene);
      live(12, [&] { return !R.active(); });
      check(body(scene, 4), "one bar of the microphone is in the slot, whole");
      live(0.3, nullptr);
      check(A->playing() && A->launcher().state(toneTrack) && A->launcher().state(toneTrack)->playing == scene, "and it plays on");
      A->arm(toneTrack, false);
      live(1.5, nullptr);
      top = 0;
      live(2 * sec, nullptr);
      check(top > 0.01f, "it is heard (" + std::to_string(top) + ")");
      A->arm(toneTrack, true);
      R.press(toneTrack, scene2);
      live(12, [&] { return !R.active(); });
      check(body(scene2, 4), "a second one while playing, from the bar line on");
      A->stop();
      A->arm(toneTrack, false);
      unsetenv("AL_NULL_INPUT_TONE");
    }
#endif
  }
#else
  if (engine) check(false, "--engine needs a build with FN_ENGINE");
#endif

  app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
