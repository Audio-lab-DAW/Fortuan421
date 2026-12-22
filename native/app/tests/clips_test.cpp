// Fortuan Native (task NUI stage 11): headless checks of the Clips view, the loop dock, the Live view and Latency with the
// test clock and a recording engine (what the launcher sends to 421Thalamus is checked as text). Real pointer events.
//   fortuan_native_clips_test --out DIR [--song FILE]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"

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

// the test clock, plus a log of every launch the screen sends
struct Rec { std::string track, node; double at = 0; };
std::vector<Rec> gLog;
std::vector<std::pair<bool, std::pair<double, double>>> gLoops;
class RecEngine : public song::Engine {
 public:
  RecEngine() : fIn(song::makeSimEngine()) {}
  std::string name() const override { return fIn->name(); }
  bool hasSound() const override { return false; }
  void load(const std::string& s, const std::string& d, std::function<void(bool, std::string)> done) override { fIn->load(s, d, std::move(done)); }
  bool loading() const override { return fIn->loading(); }
  void play(double b) override { fIn->play(b); }
  void stop() override { fIn->stop(); }
  void setLoop(bool on, double a, double b) override { gLoops.push_back({on, {a, b}}); fIn->setLoop(on, a, b); }
  bool playing() const override { return fIn->playing(); }
  double beat(double now) override { return fIn->beat(now); }
  double bpm() const override { return fIn->bpm(); }
  bool meters(std::vector<std::pair<std::string, song::Meter>>& o) override { return fIn->meters(o); }
  void poll() override { fIn->poll(); }
  bool launch(const std::string& t, const std::string& n, double at) override { gLog.push_back({t, n, at}); return true; }
 private:
  std::unique_ptr<song::Engine> fIn;
};
std::unique_ptr<song::Engine> makeRec() { return std::make_unique<RecEngine>(); }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "clips-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  song::setEngineFactory(&makeRec);
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  using clk = std::chrono::steady_clock;
  std::vector<double> shares;
  bool rec = false;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, 1, now);
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({ms, -1, dt * 1000});
    if (rec) shares.push_back(app.ui().stats().dirtyShare);
    return true;
  };
  auto settle = [&](double s = 0.4) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto fullMs = [&] {
    double best = 1e9;
    for (int i = 0; i < 5; ++i) {
      auto t0 = clk::now();
      app.draw(surf->getCanvas(), W, H, 1, now, true);
      best = std::min(best, std::chrono::duration<double, std::milli>(clk::now() - t0).count());
    }
    return best;
  };
  auto click = [&](SkPoint w, int button = 0) {
    app.pointer({PointerEvent::Move, w.x(), w.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, w.x(), w.y(), button, 1, 0});
    app.pointer({PointerEvent::Up, w.x(), w.y(), button, 1, 0});
    frame();
  };

  check(app.openSong(songPath), "Fractals opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  song::Song* S = A->song();
  song::Launcher& L = A->launcher();
  check(S && S->ses.scenes.empty() && !S->ses.anyDock(), "the song starts with no scenes");
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement && A->clipsView()->hidden() && A->live()->hidden() && A->dock()->hidden(), "the arrangement is the first view");

  // two MIDI clips on two different tracks
  std::string cid[2], tid[2];
  int n = 0;
  for (const song::Track& t : S->tracks) {
    if (t.bus || n >= 2) continue;
    for (const song::Clip& c : t.clips) if (c.midi && c.notes.size() >= 4) { cid[n] = c.id; tid[n] = t.id; ++n; break; }
  }
  check(n == 2, "found two MIDI clips to launch");
  std::string sceneId = S->addScene("Verse");
  check(!sceneId.empty() && S->ses.scenes.size() == 1 && S->ses.scenes[0].name == "Verse", "a scene is added");
  check(S->slotFromClip(cid[0], sceneId, false) && S->ses.slot(tid[0], sceneId) && S->ses.slot(tid[0], sceneId)->notes.size() >= 4, "a song clip is copied into a slot with its notes");
  const double lenSlot = S->ses.slot(tid[0], sceneId)->len;
  A->toSlot(cid[1]);  // lands in the first free scene of its track = Verse
  check(S->ses.slot(tid[1], sceneId) != nullptr, "toSlot puts the second clip in the same scene");
  S->undo();
  check(!S->ses.slot(tid[1], sceneId) && S->ses.slot(tid[0], sceneId), "undo takes only the last slot back");
  S->redo();
  check(S->ses.slot(tid[1], sceneId) != nullptr, "redo brings it back");
  check(S->setQuant(1), "quantise 1 bar");

  // ---- Clips view
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  settle(0.3);
  check(A->mode() == ui::ArrangeScreen::Mode::Clips && !A->clipsView()->hidden() && A->live()->hidden(), "the Clips view opens");
  ui::ClipsCanvas* G = A->clipsView()->canvas();
  auto cols = G->cols();
  auto rows = G->rows();
  check(rows.size() == 1 && cols.size() > 20, "the grid has one scene row and a column per track (" + std::to_string(cols.size()) + ")");
  auto colOf = [&](const std::string& id) { for (size_t k = 0; k < cols.size(); ++k) if (S->tracks[cols[k]].id == id) return (int)k; return -1; };
  const int c0 = colOf(tid[0]), c1 = colOf(tid[1]);
  check(c0 >= 0 && c1 >= 0, "both tracks are columns");
  auto winOf = [&](ui::View* v, SkRect r) { SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  G->ox = std::max(0.f, G->cellRect(std::max(c0, c1), 0).right() - G->bounds().width() + 20);  // scroll both cells into view
  G->invalidate();
  settle(0.2);
  shot("clips-view");
  const double msClips = fullMs();

  // a click on a clip launches it; stopped, it starts at once and the transport follows
  gLog.clear();
  int sent0 = L.sent;
  click(winOf(G, G->cellRect(c0, 0)));
  check(!gLog.empty() && gLog.back().track == tid[0] && L.sent > sent0, "a click sends its launch to the engine (after the clip-only silence of the other tracks)");
  check(!gLog.empty() && gLog.back().node.rfind("{\"clips\":[{\"s\":", 0) == 0 && gLog.back().node.find("\"notes\":[{") != std::string::npos && lenSlot > 0, "the node is the slot's notes looped from the launch beat");
  check(L.state(tid[0]) && L.state(tid[0])->playing == sceneId, "stopped: the launch plays at once");
  check(A->playing(), "launching from a stopped transport starts it");
  settle(0.7);
  // running: the next click waits for the bar line
  gLog.clear();
  click(winOf(G, G->cellRect(c1, 0)));
  const song::LaunchState* st1 = L.state(tid[1]);
  check(st1 && st1->queued == sceneId && std::fmod(st1->at, 4.0) == 0 && st1->at >= A->beatNow(), "while playing, the launch is queued for the next bar (at beat " + std::to_string(st1 ? st1->at : -1) + ")");
  check(gLog.size() == 1 && std::fabs(gLog[0].at - st1->at) < 1e-9, "the engine got the same beat");
  shot("clips-queued");
  rec = true;
  for (int i = 0; i < 400 && L.state(tid[1]) && L.state(tid[1])->playing.empty(); ++i) frame();
  rec = false;
  check(L.state(tid[1]) && L.state(tid[1])->playing == sceneId && L.state(tid[1])->queued.empty(), "at the bar line the clip is playing");
  std::sort(shares.begin(), shares.end());
  const double share = shares.empty() ? 1 : shares[shares.size() / 2];
  check(share < 0.10, "playing frames in the Clips view redraw a small share (median " + std::to_string(share) + ")");
  shot("clips-playing");
  // stop one track at the next bar
  gLog.clear();
  click(winOf(G, G->stopRect(c0)));
  check(gLog.size() == 1 && gLog[0].node.find("\"notes\":[]") != std::string::npos, "the stop button sends an empty clip list");
  for (int i = 0; i < 400 && !L.state(tid[0])->playing.empty(); ++i) frame();
  check(L.state(tid[0])->playing.empty(), "the track is silent after the stop point");
  // back to the song
  gLog.clear();
  check(L.back(tid[1], A->beatNow()) && gLog.size() == 1 && gLog[0].node == S->trackClipsJson(tid[1]) && gLog[0].node.find("\"clips\":[") != std::string::npos, "back to the song sends the track's own clips");
  for (int i = 0; i < 400 && L.state(tid[1]); ++i) frame();
  check(!L.state(tid[1]), "after the hand-back the track is not launched any more");
  check(L.launchScene(sceneId, A->beatNow()) == 2, "a scene launches every track that has a slot in it");
  L.stopAll(A->beatNow());
  // scenes from the sections
  const size_t sc0 = S->ses.scenes.size();
  check(S->scenesFromSections() == 17 && S->ses.scenes.size() == sc0 + 17, "scenes from the 17 sections");
  S->undo();
  check(S->ses.scenes.size() == sc0, "that is one undo step");
  A->setMode(ui::ArrangeScreen::Mode::Clips);

  // dragging a slot to another scene row moves it; Alt copies
  {
    std::string s2 = S->addScene("Chorus");
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    settle(0.2);
    G->ox = 0;
    G->invalidate();
    settle(0.1);
    G->ox = std::max(0.f, G->cellRect(std::max(c0, c1), 0).right() - G->bounds().width() + 20);
    settle(0.1);
    const int r0 = 0;
    SkPoint a = winOf(G, G->cellRect(c0, r0)), b = winOf(G, G->cellRect(c0, 1));
    const size_t sent1 = L.sent;
    app.pointer({PointerEvent::Move, a.x(), a.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    app.pointer({PointerEvent::Move, a.x(), a.y() + 20, 0, 1, 0});
    app.pointer({PointerEvent::Move, b.x(), b.y(), 0, 1, 0});
    app.pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0});
    frame();
    check(L.sent == sent1 && !S->ses.slot(tid[0], sceneId) && S->ses.slot(tid[0], s2), "dragging a slot to another row moves it without launching");
    S->undo();
    check(S->ses.slot(tid[0], sceneId) && !S->ses.slot(tid[0], s2), "the move is one undo step");
    check(S->setSlotName(tid[0], sceneId, "Riff") && S->ses.slot(tid[0], sceneId)->name == "Riff", "a slot can be renamed");
    check(S->renameScene(s2, "Hook") && S->ses.scenes.back().name == "Hook", "a scene can be renamed");
    ui::askText(*A->window(), "Rename scene", "Hook", [&](const std::string& v) { S->renameScene(s2, v); });
    check(A->window()->topLayer() != nullptr, "the rename box opens as a modal layer");
    A->window()->closeLayersAbove(nullptr);
    A->window()->closeLayer(A->window()->topLayer());
    settle(0.1);
  }
  // clip-only play: Play in the Clips view silences the tracks that are not launched
  {
    A->stop();
    L.reset();
    gLog.clear();
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    A->play(0);
    size_t midi = 0;
    for (const song::Track& t : S->tracks) if (!t.bus && t.kind != "audio") ++midi;
    check(gLog.size() == midi && gLog[0].node.find("\"notes\":[]") != std::string::npos, "Play in the Clips view sends silence to every MIDI track (" + std::to_string(gLog.size()) + ")");
    A->stop();
    L.reset();
  }

  // ---- loop dock
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);
  check(!A->dockShown(), "the dock is hidden while there are no dock loops");
  A->toDock(cid[0]);
  settle(0.3);
  check(A->dockShown() && !A->dock()->hidden() && S->ses.anyDock() && A->dock()->dockScenes().size() == 1, "Park in the loop dock opens the dock with one loop");
  check(G->rows().size() == S->ses.scenes.size() - 1, "dock scenes stay out of the Clips grid");
  int ti0 = S->trackIndex(tid[0]);
  A->view().y0 = 0;
  A->viewChanged();
  settle(0.2);
  SkRect dr = A->dock()->cellRect(ti0, 0), hr = A->headers()->winRect();
  check(std::fabs((A->dock()->winRect().top() + dr.top()) - (hr.top() + A->rowTop(ti0))) < 6, "the dock row lines up with the track row");
  shot("loop-dock");
  gLog.clear();
  L.stopAll(A->beatNow());
  L.reset();
  click(winOf(A->dock(), dr));
  check(L.state(tid[0]) && (L.state(tid[0])->playing != "" || L.state(tid[0])->queued != "") && gLog.size() == 1, "a click on a dock loop launches it");
  for (int i = 0; i < 400 && L.state(tid[0])->playing.empty(); ++i) frame();
  shot("loop-dock-playing");
  click(winOf(A->dock(), dr));
  check(gLog.size() == 2 && gLog[1].node == S->trackClipsJson(tid[0]), "a second click hands the track back to the song");
  L.reset();

  // ---- Live view (its button in the view switch is hidden until the pads do something; the view itself is still checked)
  A->stop();
  A->setMode(ui::ArrangeScreen::Mode::Live);
  settle(0.3);
  ui::LivePads* P = A->live()->pads();
  check(!A->live()->hidden() && !P->hitSelf({5, 5}), "Live opens; its pads never catch the mouse");
  check(!gLoops.empty() && gLoops.back().first && gLoops.back().second.first == 0 && gLoops.back().second.second == 16, "the engine loops the first page (4 bars)");
  check(P->column(1.0) == 0 && P->column(9.0) == 4 && P->column(20.0) == -1, "pad columns follow the page");
  bool anyContent = false;
  for (size_t t = 0; t < S->tracks.size(); ++t) for (int j = 0; j < 8; ++j) anyContent |= P->hasContent((int)t, j);
  check(anyContent, "the pads show where the tracks have clips");
  shot("live-view");
  A->live()->setBars(2, 0, false);
  check(P->bars == 2 && gLoops.back().second.second == 8, "2 bars: the loop is 8 beats");
  A->play(0);
  settle(0.2);
  A->live()->setBars(4, A->beatNow(), true);
  check(P->pending == 4 && P->bars == 2, "while playing a new length waits");
  for (int i = 0; i < 500 && P->pending; ++i) frame();
  check(P->pending == 0 && P->bars == 4 && gLoops.back().second.second == 16, "at the pass end the length changes");
  shot("live-playing");
  A->stop();
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);
  check(!gLoops.back().first == !S->loopOn && gLoops.back().second.first == S->loopA, "leaving Live gives the song's own loop back");

  // ---- Latency
  A->timeline()->dropPictures();
  A->setLatency(0);
  A->view().ppb = 12;
  A->view().y0 = std::max(0.f, A->rowTop(ti0) - 40);
  A->viewChanged();
  const int pb0 = A->timeline()->picturesBuilt;
  shot("latency-off");
  const int built = A->timeline()->picturesBuilt - pb0;
  A->setLatency(2);
  A->timeline()->dropPictures();
  const int pb1 = A->timeline()->picturesBuilt;
  shot("latency-on");
  check(built >= 2 && A->timeline()->picturesBuilt == pb1, "Latency draws no waveform or note pictures (" + std::to_string(built) + " built without it)");
  A->setLatency(1);
  L.reset();
  check(!A->latencyActive(), "Latency auto is off in the arrangement with nothing launched");
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  check(A->latencyActive(), "Latency auto is on in the Clips view");
  A->setLatency(0);
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);

  // ---- saving keeps the launcher
  std::string err, to = out + "/ses.421";
  check(S->save(to, err), "the song saves " + err);
  song::Song back;
  check(back.open(to, err) && back.ses.scenes.size() == S->ses.scenes.size() && back.ses.slot(tid[1], sceneId) && back.ses.anyDock() && back.ses.q == 1, "scenes, slots and the dock are in the saved file");

  char js[512];
  std::snprintf(js, sizeof js, "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"clipsViewFullRedrawMs\":%.2f,\"clipsPlayDirtyShareMedian\":%.4f,\"backend\":\"CPU raster\"}\n", gFails, W, H, msClips, share);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
