// Fortuan Native (task NUI stage 6): headless checks of the arrangement with the test clock (no sound).
//   fortuan_native_arrange_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs + summary.json in DIR)
// Opens Fractals (tools/test-songs/Fractals_remake.audiolab), draws it, plays, follows, zooms, scrolls, mutes, and
// measures the UI milliseconds per frame and the share of the window each playing frame redraws.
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
}  // namespace

int main(int argc, char** argv) {
  std::string out = "arrange-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  using clk = std::chrono::steady_clock;
  std::vector<double> playMs, playShare;
  bool recording = false;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, 1, now);
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({ms, -1, dt * 1000});
    if (recording) { playMs.push_back(ms); playShare.push_back(app.ui().stats().dirtyShare); }
    return true;
  };
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto fullMs = [&](int n) {
    double best = 1e9;
    for (int i = 0; i < n; ++i) {
      auto t0 = clk::now();
      app.draw(surf->getCanvas(), W, H, 1, now, true);
      best = std::min(best, std::chrono::duration<double, std::milli>(clk::now() - t0).count());
    }
    return best;
  };

  settle(0.3);
  check(app.arrangement()->hidden(), "the gallery shows until a song is opened");
  check(app.openSong(songPath), "Fractals opens (" + songPath + ")");
  ui::ArrangeScreen* A = app.arrangement();
  check(!A->hidden(), "opening a song shows the arrangement");
  settle(0.6);
  song::Song* S = A->song();
  check(S && S->tracks.size() >= 30, "30+ tracks (" + std::to_string(S ? S->tracks.size() : 0) + ")");
  check(S && S->sections.size() == 17, "17 sections");
  check(S && std::fabs(S->bpm - 145) < 1e-9, "tempo 145");
  check(A->stats.loads == 1 && A->stats.loadOk, "the scene went to the engine once (" + A->stats.lastLoad + ")");
  check(A->tempoField()->value() == 145, "the tempo field shows 145");
  std::string scene = S->sceneJson(48000, "");
  check(scene.find("\"nodes\":[") != std::string::npos && scene.find("\"plant\"") != std::string::npos, "the scene has nodes and the instruments");
  shot("arrange-fractals");
  check(A->timeline()->clipsDrawn > 20, "clips are drawn (" + std::to_string(A->timeline()->clipsDrawn) + ")");
  const int pics = A->timeline()->picturesBuilt;
  check(pics > 20, "each clip's notes are recorded once (" + std::to_string(pics) + " pictures)");
  double msFull = fullMs(5);

  // idle: nothing changes, nothing is drawn
  settle(0.5);
  int drawn = 0;
  for (int i = 0; i < 30; ++i) drawn += frame();
  check(drawn == 0, "idle: no frames drawn (" + std::to_string(drawn) + ")");

  // play: the playhead moves every frame, only thin strips are redrawn (zoomed so it moves over a point a frame)
  A->view().ppb = 30;
  A->viewChanged();
  settle(0.2);
  app.key({true, false, Key::Space, 0});
  check(A->playing(), "Space plays");
  recording = true;
  uint64_t moves0 = A->stats.playheadMoves;
  for (int i = 0; i < 120; ++i) frame();
  recording = false;
  double beat = A->beatNow();
  check(std::fabs(beat - 2 * 145 / 60.0) < 0.2, "after 2 s at 145 BPM the playhead is near beat 4.83 (" + std::to_string(beat) + ")");
  check(A->stats.playheadMoves - moves0 >= 100, "the playhead moved on almost every frame (" + std::to_string(A->stats.playheadMoves - moves0) + ")");
  std::sort(playShare.begin(), playShare.end());
  double shareMed = playShare.empty() ? 1 : playShare[playShare.size() / 2];
  check(shareMed < 0.06, "a playing frame redraws a small share of the window (median " + std::to_string(shareMed) + ")");
  std::vector<double> pm = playMs;
  std::sort(pm.begin(), pm.end());
  double msPlayMed = pm.empty() ? 0 : pm[pm.size() / 2], msPlay95 = pm.empty() ? 0 : pm[pm.size() * 95 / 100];
  shot("arrange-playing");

  // follow: near the right edge the view pages on
  A->view().ppb = 40;
  A->viewChanged();
  double right = A->view().x0 + A->timelineWidth() / A->view().ppb;
  A->locate(right - 0.5);
  uint64_t f0 = A->stats.follows;
  for (int i = 0; i < 40; ++i) frame();
  check(A->stats.follows > f0, "the view follows the playhead to the next page");
  app.key({true, false, Key::Space, 0});
  frame();
  check(!A->playing(), "Space stops");

  // zoom with Ctrl + wheel over the timeline: the pictures are reused
  SkRect tr = A->timeline()->winRect();
  double ppb0 = A->view().ppb;
  ScrollEvent z;
  z.x = tr.centerX(); z.y = tr.centerY(); z.dy = -60; z.mods = kCtrl;
  app.scroll(z);
  frame();
  check(A->view().ppb > ppb0 * 1.5, "Ctrl + wheel zooms in");
  int picsBefore = A->timeline()->picturesBuilt;
  auto t0 = clk::now();
  for (int i = 0; i < 30; ++i) {
    ScrollEvent s;
    s.x = tr.centerX(); s.y = tr.centerY(); s.dy = (i % 2 ? 3.f : -3.f); s.mods = kCtrl; s.precise = true;
    app.scroll(s);
    frame();
  }
  double msZoom = std::chrono::duration<double, std::milli>(clk::now() - t0).count() / 30;
  check(A->timeline()->picturesBuilt == picsBefore, "zooming builds no new pictures for clips already seen");
  // pinch (trackpad) goes the same way
  double ppb1 = A->view().ppb;
  app.pinch({tr.centerX(), tr.centerY(), 0.8f});
  frame();
  check(A->view().ppb < ppb1, "pinch zooms out");
  // scroll down / sideways
  ScrollEvent sc;
  sc.x = tr.centerX(); sc.y = tr.centerY(); sc.dy = -200; sc.dx = -300; sc.precise = true;
  app.scroll(sc);
  frame();
  check(A->view().y0 > 0, "the wheel scrolls the tracks");
  check(A->view().x0 > 0, "sideways scroll moves in time");
  shot("arrange-zoomed");

  // zoom to the whole song, then mute the bass from its header
  A->view().ppb = 2; A->view().x0 = 0; A->view().y0 = 0;
  A->viewChanged();
  settle(0.2);
  int loads0 = (int)A->stats.loads;
  SkRect mb = A->headers()->buttonRect(2, 0);
  SkRect hw = A->headers()->winRect();
  float mx = hw.left() + mb.centerX(), my = hw.top() + mb.centerY();
  app.pointer({PointerEvent::Move, mx, my});
  app.pointer({PointerEvent::Down, mx, my, 0, 1, 0});
  app.pointer({PointerEvent::Up, mx, my, 0, 1, 0});
  settle(0.3);
  check(S->tracks[2].mute, "clicking M mutes the Bass");
  check((int)A->stats.loads == loads0 + 1, "the engine gets the new scene");
  check(S->sceneJson(48000, "").find("\"id\":\"93nsuock\",\"kind\":\"midi\",\"vol\":0") != std::string::npos, "the muted track goes to the engine at volume 0");
  // the ruler locates
  SkRect rr = A->ruler()->winRect();
  app.pointer({PointerEvent::Move, rr.left() + 200, rr.centerY()});
  app.pointer({PointerEvent::Down, rr.left() + 200, rr.centerY(), 0, 1, 0});
  app.pointer({PointerEvent::Up, rr.left() + 200, rr.centerY(), 0, 1, 0});
  frame();
  check(std::fabs(A->cursor() - 100) < 1.5, "a click on the ruler sets the play position (" + std::to_string(A->cursor()) + ")");
  // loop
  app.key({true, false, Key::L, 0});
  check(S->loopOn && S->loopB > S->loopA, "L turns the loop on");
  // tempo
  A->tempoField()->setValue(150, true);
  check(std::fabs(S->bpm - 150) < 1e-9, "the tempo field sets the tempo");
  settle(0.3);
  shot("arrange-whole-song");
  A->view().y0 = 1e6;  // the last tracks (Fractals' vocals: waveforms)
  A->viewChanged();
  shot("arrange-bottom");
  double msWhole = fullMs(5);

  // the gallery is still there
  app.command(Command::ShowGallery);
  settle(0.2);
  check(A->hidden() && !app.gallery().tabs->hidden(), "View > Widget Gallery shows the gallery again");
  app.command(Command::ShowArrangement);
  settle(0.2);
  check(!A->hidden(), "View > Arrangement comes back");

  char js[1024];
  std::snprintf(js, sizeof js,
                "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"fullRedrawMs\":%.2f,\"wholeSongRedrawMs\":%.2f,\"playFrameMsMedian\":%.3f,"
                "\"playFrameMs95\":%.3f,\"playDirtyShareMedian\":%.4f,\"zoomFrameMs\":%.2f,\"clipPictures\":%d,\"backend\":\"CPU raster\"}\n",
                gFails, W, H, msFull, msWhole, msPlayMed, msPlay95, shareMed, msZoom, pics);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
