// Fortuan Native (task NUI stage 8): headless checks of the Mixer with the test clock (made-up meters, no sound).
//   fortuan_native_mixer_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs + summary.json in DIR)
// Opens Fractals, opens the Mixer, plays (meters + stereo pictures through the one meter pass), drags a fader, pan, send,
// strip width and the bottom border, mutes, adds and switches effects, Level meters view, Compact; measures the UI ms
// per playing frame with the Mixer open and checks that partial frames equal a full redraw.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "core/app_core.h"
#include "mixer/cables.h"
#include "core/ui/win_tab.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "mixer/strip_draw.h"
#include "mixer_compare_checks.h"
#include "mixer_focus_checks.h"
#include "mixer_sign_checks.h"
#include "mixer_narrow_checks.h"
#include "mixer_open_checks.h"
#include "mixer_stage_checks.h"
#include "mixer_impact_checks.h"
#include "stage_engine_checks.h"
#include "impact_engine_checks.h"
#include "include/core/SkBitmap.h"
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
  int marks = -1;  // --marks 0: measure the playing frame without the Clash marks (they measure three bands per channel)
  int view = -1;   // --view 1: measure the playing frame in the Focus view (part 6), --view 0: in the Console view
  int signs = -1;  // --signs 0: measure the playing frame without the live effect signs (part 4), --signs 1: with them
  std::string only;          // --only stage: the checks of the Stage view alone, --only narrow: the pills in a narrow Mixer, --only signs: the live effect signs and opened channels, --only impact, --only impactEngine: the performance impact, --only engine: that view over 421Thalamus
  std::string theme, tiles;  // --theme flat: the pictures in another theme; --tiles line: measure with that look of the effect tiles
  ui::WinTab::alwaysOut = true;  // the pills stay out here: their hiding is checked by wintab_test
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
    else if (a == "--marks") marks = std::atoi(argv[i + 1]);
    else if (a == "--signs") signs = std::atoi(argv[i + 1]);
    else if (a == "--view") view = std::atoi(argv[i + 1]);
    else if (a == "--theme") theme = argv[i + 1];
    else if (a == "--tiles") tiles = argv[i + 1];
    else if (a == "--only") only = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  TestHost host;
  host.dir = out + "/state";
#if defined(FN_ENGINE)
  if (only == "impactEngine") {
    impactEngineChecks(host, argv[0], songPath, out, check);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "PASS", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "engine") {
    stageEngineChecks(host, argv[0], songPath, check);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "PASS", gFails);
    return gFails ? 1 : 0;
  }
#endif
  song::setSimMeters(true);
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  if (!theme.empty()) app.frame().prefs.set("look.theme", frame::Json(theme));
  app.frame().prefs.set("mixer.picture", frame::Json(std::string("2")));  // a new Mixer shows none; these checks look at them
  if (!tiles.empty()) app.frame().prefs.set("mixer.tileLook", frame::Json(tiles));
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


  auto click = [&](float x, float y, int clicks = 1, int button = 0) {
    app.pointer({PointerEvent::Move, x, y});
    app.pointer({PointerEvent::Down, x, y, button, clicks, 0});
    app.pointer({PointerEvent::Up, x, y, button, clicks, 0});
    frame();
  };
  auto drag = [&](float x0, float y0, float x1, float y1, int steps = 10, std::vector<double>* ms = nullptr) {
    app.pointer({PointerEvent::Move, x0, y0});
    app.pointer({PointerEvent::Down, x0, y0, 0, 1, 0});
    for (int i = 1; i <= steps; ++i) {
      app.pointer({PointerEvent::Move, x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, 0, 1, 0});
      auto t0 = clk::now();
      frame();
      if (ms) ms->push_back(std::chrono::duration<double, std::milli>(clk::now() - t0).count());
    }
    app.pointer({PointerEvent::Up, x1, y1, 0, 1, 0});
    frame();
  };
  auto at = [](ui::View* v, const SkRect& r) { SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  auto med = [](std::vector<double> v) { if (v.empty()) return 0.0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
  auto p95 = [](std::vector<double> v) { if (v.empty()) return 0.0; std::sort(v.begin(), v.end()); return v[v.size() * 95 / 100]; };

  settle(0.3);
  check(app.openSong(songPath), "Fractals opens (" + songPath + ")");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  song::Song* S = A->song();
  check(S && S->tracks.size() >= 30, "30+ tracks");
  ui::MixerPanel* M = A->mixer();
  check(M && M->hidden(), "the Mixer starts closed");
  app.key({true, false, Key::M, kPrimary | kAlt});
  settle(0.3);
  check(!M->hidden(), "Cmd/Ctrl+Alt+M opens the Mixer");
  check(M->strips().size() == S->tracks.size() && M->master(), "one strip per track (" + std::to_string(M->strips().size()) + ") and the Master");
  check(A->engine().scopesOn, "the engine sends stereo pictures while the Mixer is open");
  if (marks >= 0) { M->opts.clashMarks = marks != 0; M->optsChanged(); }
  if (signs >= 0) { M->opts.signs = signs != 0; M->optsChanged(); }
  // what the parts of the new Mixer are checked with (mixer_*_checks.h)
  MixRig rig{app, A, M, S, out};
  rig.frame = [&] { return frame(); };
  rig.settle = [&](double s) { settle(s); };
  rig.step = [&](double dt) { now += dt; app.draw(surf->getCanvas(), W, H, 1, now); };
  rig.shot = shot;
  rig.px = [&](int x, int y) { SkPixmap pm; surf->peekPixels(&pm); return x >= 0 && y >= 0 && x < W && y < H ? pm.getColor(x, y) : SK_ColorBLACK; };
  rig.click = [&](float x, float y, int clicks, int button) { click(x, y, clicks, button); };
  rig.drag = [&](float x0, float y0, float x1, float y1, int steps) { drag(x0, y0, x1, y1, steps); };
  rig.check = check;
  rig.redrawDiff = [&] {
    SkBitmap partial, full;
    partial.allocPixels(surf->imageInfo());
    surf->readPixels(partial.pixmap(), 0, 0);
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    full.allocPixels(surf->imageInfo());
    surf->readPixels(full.pixmap(), 0, 0);
    // one step of 255 is no difference: Skia rounds a smooth thin outline (the transport bar's) one step apart when only a piece of it
    // is drawn, and how long that piece is depends on which buttons the bar has
    auto same = [](uint32_t p, uint32_t q) {
      for (int k = 0; k < 32; k += 8) if (std::abs(int(p >> k & 255) - int(q >> k & 255)) > 1) return false;
      return true;
    };
    int diff = 0;
    SkIRect box = SkIRect::MakeEmpty();
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        if (!same(*partial.getAddr32(x, y), *full.getAddr32(x, y))) { ++diff; box.join(SkIRect::MakeXYWH(x, y, 1, 1)); }
    if (diff) std::printf("     differing pixels in %d,%d - %d,%d\n", box.left(), box.top(), box.right(), box.bottom());
    return diff;
  };
  if (only == "impact") {
    mixerImpactChecks(rig);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "signs") {
    mixerSignChecks(rig);
    mixerOpenChecks(rig);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "focus") {
    mixerFocusChecks(rig);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "stage") {
    mixerStageChecks(rig);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "narrow") {
    mixerNarrowChecks(rig, true);
    std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
    return gFails ? 1 : 0;
  }
  if (view >= 0) {  // only for the timing: the checks after it expect the Console view
    M->setView(view);
    settle(0.3);
    app.key({true, false, Key::Space, 0});
    auto timed = [&](const std::string& what) {
      settle(1.0);
      playMs.clear();
      recording = true;
      for (int i = 0; i < 180; ++i) frame();
      recording = false;
      double sum = 0;
      for (double v : playMs) sum += v;
      std::printf("%s: %.2f ms a second of playing\n", what.c_str(), sum / 3);
    };
    timed(std::string(ui::MixerOpts::viewName(view)) + " view");
    shot(std::string("mixer-timed-") + ui::MixerOpts::viewId(view));
    if (M->stageView()) {
      M->stagePane()->space(true);
      M->stagePane()->takePlace(ui::stage::kAround);
      timed("  with Space on");
      M->stagePane()->setCam(ui::RoomCam::Inside);
      timed("  looked at from inside");
    }
    return 0;
  }
  shot("mixer-open");
  {  // task MFL: the Mixer floats: its tab moves it, its right edge sizes it, clicks beside it reach the arrangement
    SkRect w0 = M->winRect(), tab = M->tabRect().makeOffset(w0.left(), w0.top());
    check(!tab.isEmpty() && tab.right() <= w0.right() + 0.5f && tab.top() <= w0.top() + 0.5f, "the Mixer has its pills above its upper edge");
    drag(tab.left() + 6, tab.centerY(), tab.left() + 6 + 40, tab.centerY() + 60, 8);
    SkRect w1 = M->winRect();
    check(std::fabs(w1.left() - w0.left() - 40) < 1.5f && std::fabs(w1.top() - w0.top() - 60) < 1.5f,
          "dragging the tab moves the Mixer (" + std::to_string(w1.left() - w0.left()) + ", " + std::to_string(w1.top() - w0.top()) + ")");
    check(std::fabs(w1.width() - w0.width()) < 40.5f && std::fabs(w1.height() - w0.height()) < 0.5f, "moving keeps its size");
    SkRect rg = M->rightGrip().makeOffset(w1.left(), w1.top());
    drag(rg.centerX(), rg.centerY(), rg.centerX() - 300, rg.centerY(), 8);
    check(std::fabs(M->winRect().width() - (w1.width() - 300)) < 1.5f, "the right edge makes it narrower (" + std::to_string(M->winRect().width()) + ")");
    {  // the place is kept for the next start (Settings file key window.mixer)
      auto pl = app.frame().prefs.get("window.mixer");
      check(std::fabs(pl.getNum("w", -1) - M->winRect().width()) < 1.5f && std::fabs(pl.getNum("x", -1) - M->place().x()) < 1.5f,
            "the Mixer's place and size are saved (" + pl.dump() + ")");
    }
    // the tab stands on the window, so it covers no group name; beside it the arrangement gets the mouse
    check(M->stripsArea()->winRect().top() >= M->winRect().top() + M->tabRect().bottom() - 0.5f, "the tab covers nothing of the channels");
    check(!M->hitSelf({M->bounds().centerX(), 5}) && M->hitSelf({20, 60}), "between its pills the clicks go to the arrangement");
    check(M->winRect().width() < W - 100, "the arrangement shows beside the floating Mixer");
    SkRect t1 = M->tabRect().makeOffset(M->winRect().left(), M->winRect().top());
    drag(t1.left() + 6, t1.centerY(), -2000, -2000, 6);
    check(M->winRect().top() >= 0 && M->winRect().right() >= 150, "it cannot be dragged off the screen (" + std::to_string(M->winRect().left()) + ")");
    shot("mixer-floating");
    // back where it was, full width (the rest of the test measures the open Mixer)
    SkRect t2 = M->tabRect().makeOffset(M->winRect().left(), M->winRect().top());
    // by the right end of its buttons pill: the name pill at the left end may be off the screen now
    drag(t2.right() - 3, t2.top() + 9, t2.right() - 3 + (w0.left() - M->winRect().left()), t2.top() + 9 + (w0.top() - M->winRect().top()), 6);
    M->setPanelWidth(w0.width());
    settle(0.2);
    check(std::fabs(M->winRect().left() - w0.left()) < 1.5f && std::fabs(M->winRect().width() - w0.width()) < 1.5f, "dragged back");
    check(M->moves > 0, "moves counted");
  }
  double msFull = fullMs(5);

  // idle: nothing drawn
  settle(0.3);
  int drawn = 0;
  for (int i = 0; i < 30; ++i) drawn += frame();
  check(drawn == 0, "idle with the Mixer open: no frames drawn (" + std::to_string(drawn) + ")");

  // play: meters and scopes move, only their boxes (and the playhead strips) are redrawn
  ui::MixerStrip* s0 = M->strips()[0];
  app.key({true, false, Key::Space, 0});
  uint64_t quads0 = app.ui().materials().meters.totalQuads;
  recording = true;
  std::vector<double> histPos;  // task NPF: where the strip's scrolling wave is, every frame
  for (int i = 0; i < 180; ++i) { frame(); histPos.push_back(s0->historyView()->position()); }
  recording = false;
  {
    ui::HistoryView* hv = s0->historyView();
    check(!hv->hidden() && hv->kind() == ui::HistoryView::Wave, "the strips show the scrolling wave in the pan screen");
    check(hv->pushed() >= 60, "every meter line becomes a column (" + std::to_string(hv->pushed()) + " in 3 s)");
    check(hv->columnsDrawn > 0 && hv->columnsDrawn <= (int)hv->pushed() + 2, "each column is drawn into the ring once (" + std::to_string(hv->columnsDrawn) + ")");
    using HV = ui::HistoryView;  // the old app's heat map: blue is quiet, yellow and red are loud (it was all green once)
    check(HV::heatColor(0.22f) == 0xff2f6bff && HV::heatColor(0.65f) == 0xffffd23f && HV::heatColor(1) == 0xffff5f46, "the heat colours are the old app's");
    check(hv->scheme() == ui::PicScheme::Track, "the scrolling wave is in the channel's colour");
    int moved = 0, jumps = 0;
    for (size_t i = 61; i < histPos.size(); ++i) {  // after the first second
      double d = histPos[i] - histPos[i - 1];
      if (d > 0.05) ++moved;
      if (d > 2.5 || d < -0.01) ++jumps;
    }
    check(moved >= (int)(histPos.size() - 61) * 9 / 10, "the wave scrolls on every frame, not in steps (" + std::to_string(moved) + " of " + std::to_string(histPos.size() - 61) + ")");
    check(jumps == 0, "no jumps or steps back in the scroll (" + std::to_string(jumps) + ")");
  }
  check(A->playing(), "playing");
  check(s0->meterView()->shownLevel() > 0.1f, "strip meters move (" + std::to_string(s0->meterView()->shownLevel()) + ")");
  check(M->master()->meterView()->shownLevel() > 0.1f, "the Master meter moves");
  double shareMed = 1;
  { std::vector<double> sh = playShare; shareMed = med(sh); }
  check(shareMed < 0.2, "a playing frame redraws a small share of the window (median " + std::to_string(shareMed) + ")");
  double msPlayMed = med(playMs), msPlay95 = p95(playMs);
  { double sum = 0; for (double v : playMs) sum += v; std::printf("channels with faders and pictures: %.2f ms a second of playing\n", sum / 3); }
  uint64_t meterQuads = app.ui().materials().meters.totalQuads - quads0;
  check(meterQuads > 1000, "meters and stereo pictures go through the one meter pass (" + std::to_string(meterQuads) + " quads in 3 s)");
  // partial frames equal a full redraw
  {
    SkBitmap partial;
    partial.allocPixels(surf->imageInfo());
    surf->readPixels(partial.pixmap(), 0, 0);
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkBitmap full;
    full.allocPixels(surf->imageInfo());
    surf->readPixels(full.pixmap(), 0, 0);
    int diff = 0;
    SkIRect box = SkIRect::MakeEmpty();
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        if (*partial.getAddr32(x, y) != *full.getAddr32(x, y)) { ++diff; box.join(SkIRect::MakeXYWH(x, y, 1, 1)); }
    if (diff) std::printf("     differing pixels in %d,%d - %d,%d\n", box.left(), box.top(), box.right(), box.bottom());
    check(diff < W * H / 1000, "partial frames while playing equal a full redraw (" + std::to_string(diff) + " pixels differ)");
  }
  shot("mixer-playing");
  app.key({true, false, Key::Space, 0});
  settle(1.0);
  check(s0->meterView()->shownLevel() < 0.05f, "after a stop the meters fall (" + std::to_string(s0->meterView()->shownLevel()) + ")");

  // fader: drag the cap up; the engine gets live values; release writes the song
  double vol0 = S->tracks[0].vol;
  uint64_t par0 = A->engine().paramsSent;
  int loads0 = (int)A->stats.loads;
  float capY = s0->faderRect().bottom() - ui::faderPos(vol0) * s0->faderRect().height();
  SkRect sw = s0->winRect();
  float fx = sw.left() + s0->faderRect().centerX(), fy = sw.top() + capY;
  std::vector<double> dragMs;
  drag(fx, fy, fx, fy - 40, 10, &dragMs);
  check(S->tracks[0].vol > vol0 + 0.05, "dragging the fader up raises the volume (" + std::to_string(vol0) + " -> " + std::to_string(S->tracks[0].vol) + ")");
  check(A->engine().paramsSent >= par0 + 5, "the fader moves the engine live (" + std::to_string(A->engine().paramsSent - par0) + " params)");
  check((int)A->stats.loads == loads0, "a fader move needs no new scene");
  double msDrag = med(dragMs);
  {  // the number beside the cap is all that shows while a fader is dragged
    const size_t layers = app.ui().layers().size();
    app.pointer({PointerEvent::Move, fx, fy - 40});
    app.pointer({PointerEvent::Down, fx, fy - 40, 0, 1, 0});
    app.pointer({PointerEvent::Move, fx, fy + 10, 0, 1, 0});
    settle(0.1);
    check(app.ui().layers().size() == layers, "nothing pops up over a fader while it is dragged");
    shot("fader-drag");
    app.pointer({PointerEvent::Up, fx, fy + 10, 0, 1, 0});
    settle(0.1);
  }
  click(fx, sw.top() + s0->faderRect().centerY(), 2);
  check(std::fabs(S->tracks[0].vol - 1.0) < 1e-6, "double-click on the fader = 0 dB");
  if (!s0->volumeRect().isEmpty()) {  // its number: a click types it
    const SkPoint n = at(s0, s0->volumeRect());
    click(n.x(), n.y());
    TextEvent t;
    t.utf8 = "-6";
    app.text(t);
    app.key({true, false, Key::Enter, 0});
    settle(0.1);
    check(std::fabs(S->tracks[0].vol - 0.501) < 0.002, "a click on the volume's number: -6 typed (" + std::to_string(S->tracks[0].vol) + ")");
    click(fx, sw.top() + s0->faderRect().centerY(), 2);
  }
  // pan
  SkPoint pp = at(s0, s0->panRect());
  drag(pp.x(), pp.y(), pp.x() - 20, pp.y());
  check(S->tracks[0].pan < -0.2, "dragging the pan screen left pans left (" + std::to_string(S->tracks[0].pan) + ")");
  click(pp.x(), pp.y(), 2);
  check(S->tracks[0].pan == 0, "double-click centres the pan");
  // mute
  SkPoint mp = at(s0, s0->muteRect());
  click(mp.x(), mp.y());
  settle(0.2);
  check(S->tracks[0].mute, "M on the strip mutes the track");
  check((int)A->stats.loads == loads0 && A->stats.levelsSent == 1, "mute sends the track's level, not a new scene");
  click(mp.x(), mp.y());
  check(!S->tracks[0].mute, "M again unmutes");

  // strip width: drag the grip, double-click resets (a channel outside every group)
  int loose = 0;
  while (loose + 1 < (int)S->tracks.size() && (S->tracks[loose].depth > 0 || S->tracks[loose].kind == "group")) ++loose;
  s0 = M->strips()[loose];
  M->showStrips(loose, loose);
  settle(0.1);
  float w0 = s0->stripW();
  SkRect g = s0->gripRect();
  SkPoint gp = at(s0, g);
  std::vector<double> widthMs;
  drag(gp.x(), gp.y(), gp.x() + 40, gp.y(), 10, &widthMs);
  check(std::fabs(S->tracks[loose].mxw - (w0 + 40)) < 1.5f, "dragging the strip edge makes it wider and saves t.mxw (" + std::to_string(S->tracks[loose].mxw) + ")");
  check(std::fabs(s0->stripW() - (w0 + 40)) < 1.5f, "the strip is that wide");
  double msWidth = med(widthMs);
  M->showStrips(loose, loose);
  settle(0.1);
  gp = at(s0, s0->gripRect());
  click(gp.x(), gp.y(), 2);
  check(S->tracks[loose].mxw == 0 && std::fabs(s0->stripW() - w0) < 0.5f, "double-click on the edge = the Mixer's width again");
  {  // groups: one box around the group and its channels, no edge to drag inside, the box's edge resizes them together
    const auto& runs = M->groupRuns();
    int k = -1;
    for (size_t i = 0; i < runs.size(); ++i) if (runs[i].last > runs[i].first && runs[i].seen == runs[i].last) { k = (int)i; break; }
    check(k >= 0, "Fractals has a group with channels");
    if (k >= 0) {
      const auto R = runs[k];
      bool none = true;
      for (int i = R.first; i <= R.last; ++i) none &= M->strips()[i]->gripRect().isEmpty();
      check(none, "no channel inside a group has an edge of its own");
      check(M->strips()[R.group]->stripW() < M->strips()[R.last]->stripW(), "the group's own channel is thinner");
      M->showStrips(R.last, R.last);
      settle(0.1);
      auto edge = [&] { const SkRect b = M->groupBox(k), a = M->stripsArea()->winRect(); return SkPoint{a.left() + M->stripsArea()->scrollOff.x() + b.right(), a.top() + b.centerY()}; };
      auto widths = [&] { std::vector<float> w; for (int i = R.first; i <= R.last; ++i) w.push_back(M->strips()[i]->stripW()); return w; };
      const std::vector<float> was = widths();
      const float bw = M->groupBox(k).width();
      SkPoint ep = edge();
      app.pointer({PointerEvent::Move, ep.x(), ep.y()});
      settle(0.1);
      shot("mixer-group-edge");
      const size_t undo0 = S->history().undoSteps().size();
      drag(ep.x(), ep.y(), ep.x() + 60, ep.y());
      const std::vector<float> now = widths();
      bool all = true;
      for (size_t i = 0; i < was.size(); ++i) all &= now[i] > was[i] && std::fabs(now[i] / was[i] - now[0] / was[0]) < 0.03f;
      check(all, "the group's edge makes all its channels wider by the same share");
      check(std::fabs(M->groupBox(k).width() - bw - 60) < now.size() + 0.f, "the box's edge follows the mouse (" + std::to_string(M->groupBox(k).width() - bw) + ")");
      check(S->history().undoSteps().size() == undo0 + 1, "one undo step");
      app.key({true, false, Key::Z, kPrimary});
      frame();
      check(widths() == was, "undo puts them all back");
      ep = edge();
      drag(ep.x(), ep.y(), ep.x() - 40, ep.y());
      check(widths()[1] < was[1], "and narrower");
      ep = edge();
      click(ep.x(), ep.y(), 2);
      check(widths() == was, "double-click on the group's edge = the normal widths");
      settle(0.2);
    }
  }
  {  // the speaker button: the output's volume floats above the Mixer
    const SkRect b = M->showButton()->winRect();
    float got = -1;
    auto out0 = M->output;
    auto set0 = M->setOutput;
    float vol = 0.4f;
    M->output = [&] { return ui::MixerPanel::OutputInfo{"Bose SoundLink Mini II", vol, false}; };
    M->setOutput = [&](float v) { got = vol = v; };
    click(b.centerX(), b.centerY());
    settle(0.2);
    for (const auto& row : app.ui().topLayer()->children())
      if (row->describe() == "Output volume\xE2\x80\xA6") { const SkRect q = row->winRect(); click(q.centerX(), q.centerY()); break; }
    settle(0.2);
    ui::View* sl = M->volumeSlider();
    check(sl != nullptr, "Output volume in the Show menu opens it");
    if (sl) {
      const SkRect r = sl->winRect();
      // above the Mixer when its 64 points, 6 of air and 4 from the window's top fit there (MixerPanel::openVolume), else on it
      check(r.bottom() < M->winRect().top() || M->winRect().top() < 74, "it floats above the Mixer (its foot at " + std::to_string((int)r.bottom()) + ", the Mixer's top at " + std::to_string((int)M->winRect().top()) + ")");
      drag(r.left() + 7 + (r.width() - 14) * 0.4f, r.centerY(), r.left() + 7 + (r.width() - 14) * 0.7f, r.centerY());
      check(std::fabs(got - 0.7f) < 0.01f && M->volumeSlider(), "its slider sets the volume and it stays open (" + std::to_string(got) + ")");
      shot("mixer-volume");
      click(b.centerX(), b.centerY());
      check(!M->volumeSlider(), "a second press closes it");
      settle(0.2);
    }
    M->output = out0;
    M->setOutput = set0;
  }
  s0 = M->strips()[0];  // undo made the strips again
  M->showStrips(0, 0);
  settle(0.1);

  // effects: add one from the grid, switch it off with its dot, remove it from its menu
  size_t nfx = S->tracks[0].fx.size();
  int addIdx = (int)std::min<size_t>(nfx, 7);
  SkPoint ap = at(s0, s0->fxRect(addIdx));
  click(ap.x(), ap.y());
  settle(0.2);
  check(M->lastLayer && app.ui().hasLayer(M->lastLayer), "+ Add opens the add-effect grid");
  shot("mixer-add-effect");
  // click the first tile (Compressor)
  ui::View* tile = nullptr;
  std::function<void(ui::View*)> find = [&](ui::View* v) { for (auto& k : v->children()) { if (!tile && k->tip == "Compressor") tile = k.get(); find(k.get()); } };
  if (M->lastLayer) find(M->lastLayer);
  check(tile != nullptr, "the grid has a Compressor tile");
  if (tile && M->lastLayer) {  // Ilja, 24 Dec 2026: an effect looks there as it does on a channel, at the same size
    const SkRect tr = tile->frame(), lr = M->lastLayer->frame();
    check(std::fabs(tr.height() - s0->fxRect(0).height()) < 0.01f && std::fabs(tr.width() - 80) < 0.01f,
          "an effect in the grid is as large as a channel's tile at the standard width (" + std::to_string((int)tr.width()) + " x " + std::to_string((int)tr.height()) + ")");
    check(lr.height() < 480 && lr.width() < 640, "the grid is small (" + std::to_string((int)lr.width()) + " x " + std::to_string((int)lr.height()) + ", it was 560 x 880)");
    const SkRect wr = M->lastLayer->winRect();
    const SkSize ws = app.ui().size();
    check(wr.left() >= 0 && wr.top() >= 0 && wr.right() <= ws.width() + 0.5f && wr.bottom() <= ws.height() + 0.5f, "and whole in the window");
  }
  bool silent = false, delay = false;
  for (auto& [cat, types] : ui::fxCategories()) for (auto& t : types) delay |= t == "sdly";
  for (auto& [cat, types] : ui::fxCategories()) for (auto& t : types) silent |= t == "rmat" || t == "cortex";
  check(!silent && delay && ui::fxInfo("sdly"), "the grid leaves out effects that do nothing and offers Sample Delay");
  int loads1 = (int)A->stats.loads;
  if (tile) { SkRect tr = tile->winRect(); click(tr.centerX(), tr.centerY()); }
  settle(0.3);
  check(S->tracks[0].fx.size() == nfx + 1 && S->tracks[0].fx.back().type == "comp", "the Compressor is added to the track");
  check((int)A->stats.loads > loads1, "adding an effect sends a new scene");
  check(S->sceneJson(48000, "").find("\"type\":\"comp\"") != std::string::npos, "the scene carries the new effect");
  int slot = (int)nfx;
  if (slot < 7) {
    SkRect fr = s0->fxRect(slot);
    SkRect w = s0->winRect();
    click(w.left() + fr.left() + 5, w.top() + fr.centerY());
    check(!S->tracks[0].fx[slot].on, "the slot's dot switches the effect off");
  }
  {  // more effects than the channel has room for: "+3 more" lists the rest, a click goes to that device
    const size_t n0 = S->tracks[0].fx.size();
    for (int i = 0; i < 24; ++i) S->addFx(0, "comp", {});
    M->commit(true);
    settle(0.2);
    s0 = M->strips()[0];
    int more = 0;
    while (more < 24 && s0->hit({s0->fxRect(more).centerX(), s0->fxRect(more).centerY()}).part == ui::MixerStrip::FxSlot) ++more;
    int asked = 0;
    std::string went;
    const auto go0 = M->goDevice;
    M->goDevice = [&](int, const std::string& id) { ++asked; went = id; };
    const SkPoint q = at(s0, s0->fxRect(more));
    click(q.x(), q.y());
    settle(0.2);
    check(M->lastLayer && app.ui().hasLayer(M->lastLayer) && more < 24, "+ more opens a list (" + std::to_string(more) + " have room)");
    app.key({true, false, Key::Down, 0});
    app.key({true, false, Key::Enter, 0});
    settle(0.2);
    check(asked == 1 && went == S->tracks[0].fx[(size_t)more].id, "its first line goes to the first effect that had no room");
    M->goDevice = go0;
    while (S->tracks[0].fx.size() > n0) S->removeFx(0, (int)S->tracks[0].fx.size() - 1);
    M->commit(true);
    settle(0.2);
    s0 = M->strips()[0];
  }
  S->removeFx(0, slot);
  M->commit(true);
  check(S->tracks[0].fx.size() == nfx, "remove takes it out again");
  // output
  S->setOut(0, "master");
  M->commit(true);
  check(S->tracks[0].out == "master", "the output can be set to the Master");
  S->setOut(0, "");
  M->commit(true);
  // sends (a return track gets one when the song has none)
  int ret = -1;
  for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "return") ret = (int)i;
  check(ret < 0 || !S->tracks[ret].name.empty(), "returns are read");
  if (ret >= 0 && ret != 0) {
    S->setSend(0, S->tracks[ret].id, 0.5);
    S->setSendPre(0, S->tracks[ret].id, true);
    M->commit(true);
    check(S->sceneJson(48000, "").find("\"pre\":true") != std::string::npos, "a pre-fader send goes to the engine as pre");
    const bool sends0 = M->opts.sends;
    M->opts.sends = true;
    M->optsChanged();
    settle(0.2);
    const int row = 0;
    ui::MixerStrip* q = nullptr;
    for (ui::MixerStrip* z : M->strips()) if (z->track() == row) q = z;
    check(q && q->hit({q->sendRect(0).centerX(), q->sendRect(0).centerY()}).part == ui::MixerStrip::Send, "the strip shows its send");
    if (q) {  // the amount stands in the name's place while it is dragged
      const SkRect w = q->winRect(), r = q->sendRect(0);
      const float y = w.top() + r.centerY(), x0 = w.left() + r.centerX();
      app.pointer({PointerEvent::Move, x0, y});
      app.pointer({PointerEvent::Down, x0, y, 0, 1, 0});
      app.pointer({PointerEvent::Move, x0 + 6, y, 0, 1, 0});
      settle(0.1);
      shot("send-drag");
      app.pointer({PointerEvent::Up, x0 + 6, y, 0, 1, 0});
      double lv = -1;
      for (auto& [id, v] : S->tracks[row].sends) if (id == S->tracks[ret].id) lv = v;
      check(lv > 0 && std::fabs(lv - 0.5) > 0.02, "dragging a send bar sets the amount (" + std::to_string(lv) + ")");
    }
    M->opts.sends = sends0;
    M->optsChanged();
  }
  settle(0.3);

  // the bottom border resizes smoothly; short = the Master becomes a fader with its levels inside
  SkRect mw = M->winRect();
  float by = mw.bottom() - 4;
  std::vector<double> resizeMs;
  int res0 = M->resizes;
  drag(mw.centerX() + 100, by, mw.centerX() + 100, mw.top() + 150, 20, &resizeMs);
  check(M->resizes - res0 >= 20, "the height follows every move of the bottom border (" + std::to_string(M->resizes - res0) + ")");
  check(M->panelHeight() < 170, "the Mixer is short now (" + std::to_string(M->panelHeight()) + ")");
  check(M->master()->shortMaster(), "a short Mixer shows the Master as one fader with the levels inside");
  check(!M->master()->meterView()->hidden() && M->master()->faderRect().contains(M->master()->meterView()->frame().centerX(), M->master()->meterView()->frame().centerY()),
        "the Master's levels sit inside its fader");
  double msResize = med(resizeMs);
  app.key({true, false, Key::Space, 0});
  for (int i = 0; i < 30; ++i) frame();
  shot("mixer-short");
  {  // task NPF: the Master's fader cap sits on top of the levels inside its fader (the meter pass used to draw over it)
    ui::MixerStrip* ms = M->master();
    SkRect cap = ms->capRect();
    SkRect w = ms->winRect();
    SkBitmap bm;
    bm.allocPixels(surf->imageInfo());
    surf->readPixels(bm.pixmap(), 0, 0);
    int green = 0, n = 0;
    if (cap.height() < 4) cap = SkRect::MakeLTRB(cap.left(), cap.centerY() - 2, cap.right(), cap.centerY() + 1.5f);  // the Column's cap is a thin line: its middle row
    for (float yy = cap.top() + 1.5f; yy < cap.bottom() - 1; yy += 1)
      for (float xx = cap.left() + 2; xx < cap.right() - 2; xx += 1) {
        SkColor c = bm.getColor((int)(w.left() + xx), (int)(w.top() + yy));
        ++n;
        if ((int)SkColorGetG(c) > (int)SkColorGetR(c) + 50 && (int)SkColorGetG(c) > (int)SkColorGetB(c) + 30) ++green;
      }
    check(ms->meterView()->shownLevel() > 0.1f && n > 0 && green == 0, "the levels stay behind the Master's fader cap (" + std::to_string(green) + " green pixels of " + std::to_string(n) + ")");
  }
  app.key({true, false, Key::Space, 0});
  settle(0.5);
  mw = M->winRect();
  drag(mw.centerX() + 100, mw.bottom() - 4, mw.centerX() + 100, mw.top() + 520, 10);
  // task WLP: the transport bar and the Map sit under the devices dock now, so the arrangement (the Mixer's room) is shorter
  check(M->panelHeight() > 300 && !M->master()->shortMaster(), "dragged tall again, the Master is a full strip (" + std::to_string(M->panelHeight()) + ")");

  // the other scrolling picture, the spectrogram, fills and scrolls too
  for (int k : {ui::MixerOpts::kSgram}) {
    M->opts.pic = k;
    M->optsChanged();
    ui::HistoryView* hv = s0->historyView();
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 60; ++i) frame();
    check(!hv->hidden() && hv->kind() == ui::HistoryView::Spectrum && hv->pushed() >= 20,
          std::string("the ") + ui::HistoryView::kindName(hv->kind()) + " fills (" + std::to_string(hv->pushed()) + " columns)");
    shot("mixer-spectrogram");
    app.key({true, false, Key::Space, 0});
    settle(1.0);
  }
  {  // gain reduction: a bar on the strips whose effects can turn the track down, fed on the meters' clock
    const float lim[3] = {1, 1, 0.5f}, ott[3] = {3, -4, -9}, cmp[2] = {-7, 1};
    check(std::fabs(song::reductionDb("limit", lim, 3) - 6.02f) < 0.01f && song::reductionDb("ott", ott, 3) == 9 &&
          song::reductionDb("comp", cmp, 2) == 7 && song::reductionDb("comp", nullptr, 0) == 0 && song::reductionDb("eq", cmp, 2) == 0, "reports become dB");
    int withC = -1, without = -1, wrong = 0;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      bool red = false;
      for (auto& f : S->tracks[i].fx) red |= f.on && song::reducesGain(f.type);
      (red ? withC : without) = (int)i;
      if (M->strips()[i]->reductionView()->hidden() == red) ++wrong;
    }
    check(withC >= 0 && without >= 0 && !wrong, "only strips with a compressor, limiter, gate or ducker have the bar");
    if (withC >= 0) {
      ui::MeterView* rv = M->strips()[withC]->reductionView();
      check(rv->frame().left() >= M->strips()[withC]->faderRect().right() + 2 && rv->frame().right() <= M->strips()[withC]->stripW(), "the bar stands beside the level, inside the channel");
      app.key({true, false, Key::Space, 0});
      for (int i = 0; i < 40; ++i) frame();
      check(rv->shownLevel() > 0.02f, "it moves while the song plays (" + std::to_string(rv->shownLevel()) + ")");
      shot("mixer-reduction");
      app.key({true, false, Key::Space, 0});
      settle(1.5);
      check(rv->shownLevel() == 0, "and is empty after a stop");
    }
  }
  {  // how often the levels move (Ilja, 23 Dec 2026): with every frame the screen shows, unless Settings says less
    ui::MeterView* mv = M->strips()[1]->meterView();
    const float fall0 = ui::MeterView::fall;
    const double hz0 = ui::MixerRate::hz;
    ui::MeterView::fall = 0.7f;  // a slow fall: something to move in every frame
    ui::MixerRate::hz = 0;
    // a level that falls from the top, seen on a 120 Hz screen for a quarter of a second: the frames in which it moved
    auto moves = [&](double hz) {
      ui::MixerRate::hz = hz;
      mv->setLevel(1, 1);
      for (int i = 0; i < 12; ++i) frame(1 / 120.0);
      mv->setLevel(0, 0);
      int n = 0;
      for (int i = 0; i < 30; ++i) {
        const float was = mv->shownLevel();
        frame(1 / 120.0);
        n += mv->shownLevel() != was;
      }
      settle(2.0);
      return n;
    };
    const int every = moves(0), at120 = moves(120), at60 = moves(60), at30 = moves(30);
    check(hz0 == 0, "the Mixer's levels start as fast as the screen");
    check(every >= 29, "as fast as the screen: a falling level moves in every frame (" + std::to_string(every) + " of 30)");
    check(at120 >= 28, "120 a second on a 120 Hz screen: the same (" + std::to_string(at120) + ")");
    check(at60 >= 13 && at60 <= 16, "60 a second: every second frame (" + std::to_string(at60) + ")");
    check(at30 >= 6 && at30 <= 9, "30 a second: every fourth frame (" + std::to_string(at30) + ")");
    // the speed of the fall is the same at every rate: after a quarter of a second, 0.7 of the height a second
    auto fell = [&](double hz) {
      ui::MixerRate::hz = hz;
      mv->setLevel(1, 1);
      for (int i = 0; i < 12; ++i) frame(1 / 120.0);
      mv->setLevel(0, 0);
      for (int i = 0; i < 30; ++i) frame(1 / 120.0);
      const float v = 1 - mv->shownLevel();
      settle(2.0);
      return v;
    };
    const float f0 = fell(0), f30 = fell(30);
    // (the first step counts the time since the level last moved, at most a thirtieth of a second: up to one step of the gate more)
    check(std::fabs(f0 - 0.175f) < 0.03f && std::fabs(f30 - 0.175f) < 0.06f, "the fall is as fast at every rate (" + std::to_string(f0) + ", " + std::to_string(f30) + ")");
    ui::MixerRate::hz = hz0;
    ui::MeterView::fall = fall0;
  }
  {  // the spectrogram's detail (Ilja, 23 Dec 2026: "it just looks pixelated"): 64 pitches instead of 8, drawn smooth
    auto sine = [](double hz, double hz2 = 0) {
      std::vector<int8_t> sc;
      for (int i = 0; i < 256; ++i) {
        const double v = std::sin(i * 2 * 3.14159265 * hz / 48000) * (hz2 > 0 ? 0.6 : 1) + (hz2 > 0 ? std::sin(i * 2 * 3.14159265 * hz2 / 48000) * 0.4 : 0);
        sc.push_back((int8_t)std::lround(v * 127)); sc.push_back((int8_t)std::lround(v * 127));
      }
      return sc;
    };
    auto top = [&](double hz) {
      float rows[ui::kPicFine];
      ui::picFine(sine(hz), 0.9f, rows);
      int b = 0;
      for (int i = 1; i < ui::kPicFine; ++i) if (rows[i] > rows[b]) b = i;
      return b;
    };
    std::string where;
    bool rising = true;
    int last = -1;
    for (double hz : {500., 1000., 1500., 2000., 3000., 4000., 6000., 8000., 12000., 16000.}) {
      const int r = top(hz);
      rising = rising && r > last;
      last = r;
      where += std::to_string(r) + " ";
    }
    check(ui::kPicFine == 64 && rising && last < ui::kPicFine, "the spectrogram has 64 pitches: ten notes from 500 Hz to 16 kHz each stand on a row of their own (rows " + where + ")");
    float quiet[ui::kPicFine], loud[ui::kPicFine];
    ui::picFine(sine(2000), 0.05f, quiet);
    ui::picFine(sine(2000), 0.9f, loud);
    const int r2 = top(2000);
    check(loud[r2] > quiet[r2] + 0.2f && loud[r2] > 0.8f && loud[(r2 + 20) % ui::kPicFine] < 0.35f, "a loud note is bright on its row and dark away from it (" + std::to_string(loud[r2]) + " loud, " + std::to_string(quiet[r2]) + " quiet, " + std::to_string(loud[(r2 + 20) % ui::kPicFine]) + " 20 rows away)");
    M->opts.pic = ui::MixerOpts::kSgram;
    M->optsChanged();
    for (int i = 0; i < 110; ++i) {  // a rising sweep over a held note, with a click now and then
      std::vector<std::pair<std::string, song::Meter>> ms;
      for (size_t t = 0; t < S->tracks.size(); ++t) {
        song::Meter q;
        q.l = q.r = 0.7f;
        q.rms = 0.5f;
        q.scope = sine(200 * std::pow(60.0, ((i + (int)t * 9) % 110) / 110.0), 3000);
        if ((i + (int)t) % 24 == 0) for (size_t f = 0; f < q.scope.size(); ++f) q.scope[f] = (int8_t)((f * 2654435761u >> 13) % 255 - 127);
        ms.push_back({S->tracks[t].id, q});
      }
      M->metersIn(ms);
      now += 1 / 30.0; app.draw(surf->getCanvas(), W, H, 1, now);
    }
    shot("mixer-spectrogram-sweep");
    settle(2);
    M->opts.pic = ui::MixerOpts::kWave;
    M->optsChanged();
  }
  {  // the EQ curve: a still picture, worked out once per change of the track's effects
    M->opts.pic = ui::MixerPanel::picOf("eq");
    M->optsChanged();
    settle(0.3);
    int ei = -1, slot = -1;
    for (size_t i = 0; i < S->tracks.size() && ei < 0; ++i)
      for (size_t k = 0; k < S->tracks[i].fx.size(); ++k) if (S->tracks[i].fx[k].type == "eq") { ei = (int)i; slot = (int)k; break; }
    ui::MixerStrip* es = nullptr;
    for (ui::MixerStrip* q : M->strips()) if (q->track() == ei) es = q;
    check(es && !es->picRect().isEmpty() && es->historyView()->hidden() && es->picView()->hidden(), "EQ curve picture on the strips");
    if (es) {
      shot("mixer-eq");
      const int n0 = es->eqDrawn;
      app.key({true, false, Key::Space, 0});
      for (int i = 0; i < 60; ++i) frame();
      app.key({true, false, Key::Space, 0});
      settle(0.5);
      check(n0 >= 1 && es->eqDrawn == n0, "playing does not work the curve out again (" + std::to_string(es->eqDrawn) + ")");
      fm::Tx t = S->store().begin("EQ off");
      t.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)ei), fm::Seg::key(fm::key("fx")), fm::Seg::idx((uint32_t)slot), fm::Seg::key(fm::key("on"))}, fm::Value::boolean(false));
      t.commit();
      M->valuesChanged();
      settle(0.2);
      check(es->eqDrawn == n0 + 1, "a change of its effects does, once");
      S->undo();
      M->valuesChanged();
      settle(0.2);
      S->setPicture(-1, "eq");  // the Master's own picture
      M->songChanged();
      settle(0.2);
      ui::MixerStrip* mm = M->master();
      check(mm && mm->eqDrawn >= 1 && !mm->picRect().isEmpty(), "the Master can show its EQ too");
      S->undo();
      M->songChanged();
      settle(0.2);
      for (ui::MixerStrip* q : M->strips()) if (q->track() == ei) es = q;
      const SkRect w = es->winRect(), pr = es->picRect();
      click(w.left() + pr.centerX(), w.top() + pr.centerY());
      check(app.arrangement()->selTrack == ei, "a click on the curve selects its track");
    }
  }
  s0 = M->strips()[0];  // a new effect builds the strips again
  M->opts.pic = ui::MixerOpts::kStereo;
  M->optsChanged();
  check(!s0->picView()->hidden() && s0->picView()->kind() == ui::PicView::Stereo && s0->historyView()->hidden(), "Stereoscope: the large stereo picture");
  check(s0->panPlain() && s0->panScope()->hidden() && s0->panPic()->hidden() && s0->panRect().height() < 16, "under the large stereoscope the pan is a plain line");
  shot("mixer-stereoscope");
  M->opts.pic = ui::MixerOpts::kWave;
  M->optsChanged();
  check(!s0->panPlain() && s0->panRect().height() > 20, "with another picture the pan is a screen again");
  // the pan screens' stereo pictures: the engine sends a look with about every third meter line; no blank frame between
  // them and a short afterglow. Cross is the standard; Dots and Cross are drawn with the levels
  {
    settle(1);
    song::ScopeHold hold;
    auto line = [&](bool pic, float l, float r, int turn) {
      song::Meter q;
      q.l = l; q.r = r;
      if (pic) for (int i = 0; i < 256; ++i) { const double a = i * 0.1 + turn; q.scope.push_back((int8_t)std::lround(std::sin(a) * 120 * l)); q.scope.push_back((int8_t)std::lround(std::sin(a + 0.4) * 120 * r)); }
      hold.fill("x", q.l, q.r, q.scope);
      s0->meter(q);
    };
    ui::MeterView* pan = s0->panScope();
    auto newest = [&](ui::MeterView* v) {
      std::vector<SkRect> r; std::vector<SkColor> a, b;
      v->quads(app.ui().theme(), r, a, b);
      return r.size();
    };
    check(M->opts.scope == ui::PicView::Cross && !pan->hidden() && !pan->folded && s0->panPic()->hidden(), "Cross is the standard stereo picture, in every pan screen");
    check(pan->clouds() == 0, "stopped: the pan screen is empty");
    for (int kind : {ui::PicView::Cross, ui::PicView::Dots}) {
      M->opts.scope = kind;
      M->optsChanged();
      size_t leastPan = 1e6;
      for (int i = 0; i < 60; ++i) {
        line(i % 3 == 0, 0.8f, 0.5f, i);
        now += 1 / 30.0; app.draw(surf->getCanvas(), W, H, 1, now);
        leastPan = std::min(leastPan, newest(pan));
      }
      const std::string nm = ui::PicView::scopeName(kind);
      check(!pan->hidden() && pan->folded == (kind == ui::PicView::Dots) && leastPan >= 30, nm + " in the pan: no blank frame between two looks (" + std::to_string(leastPan) + " dots at least)");
      check(pan->clouds() == 7, nm + ": the last looks stay as an afterglow");
      check(newest(pan) <= 64 * 4, nm + ": the afterglow stays cheap (" + std::to_string(newest(pan)) + " dots)");
      if (kind == ui::PicView::Cross) {  // every dot stays inside the diamond
        std::vector<SkRect> r; std::vector<SkColor> a, b;
        pan->quads(app.ui().theme(), r, a, b);
        const SkRect pb = pan->bounds();
        int outside = 0;
        for (const SkRect& q : r) outside += std::fabs(q.centerX() - pb.centerX()) / (pb.width() / 2 - 2) + std::fabs(q.centerY() - pb.centerY()) / (pb.height() / 2 - 2) > 1.05f;
        check(!r.empty() && outside == 0, "Cross: every dot is inside the diamond (" + std::to_string(outside) + " of " + std::to_string(r.size()) + " outside)");
      }
      shot(std::string("mixer-pan-") + ui::PicView::scopeId(kind));
      line(false, 0, 0, 0);
      settle(1);
      check(pan->clouds() == 0, nm + ": after the sound the afterglow fades out");
    }
    settle(2.2);  // the peak lines come down by themselves
    int n = 0;
    for (int i = 0; i < 30; ++i) n += frame();
    check(n == 0, "and the Mixer rests (" + std::to_string(n) + " frames)");
    // the six other kinds are a small picture of their own in the pan screen
    app.key({true, false, Key::Space, 0});
    for (int kind = 0; kind < ui::PicView::kScopes; ++kind) {
      if (kind == ui::PicView::Dots || kind == ui::PicView::Cross) continue;
      M->opts.scope = kind;
      M->optsChanged();
      ui::PicView* pp = s0->panPic();
      const int f0 = pp->frames;
      for (int i = 0; i < 60; ++i) frame();
      check(pan->hidden() && !pp->hidden() && pp->kind() == ui::PicView::Stereo && pp->look().scope == kind && pp->look().inPan && pp->frames > f0,
            std::string(ui::PicView::scopeName(kind)) + " in the pan screens moves (" + std::to_string(pp->frames - f0) + " frames in a second)");
      shot(std::string("mixer-pan-") + ui::PicView::scopeId(kind));
    }
    app.key({true, false, Key::Space, 0});
    settle(3);
    check(!s0->panPic()->moving(), "the pan's stereo picture rests after the sound stops");
    M->opts.scope = ui::PicView::Cross;
    M->opts.panKind = 2;
    M->optsChanged();
    check(pan->hidden() && s0->panPic()->hidden(), "a pan dial has no stereo picture");
    M->opts.panKind = 1;
    M->optsChanged();
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 90; ++i) frame();
    shot("mixer-stereo-playing");
    auto cost = [&] { std::vector<double> v; for (int i = 0; i < 180; ++i) { now += 1 / 60.0; auto t0 = clk::now(); app.draw(surf->getCanvas(), W, H, 1, now); v.push_back(std::chrono::duration<double, std::milli>(clk::now() - t0).count()); } double s = 0; for (double x : v) s += x; return s / (double)v.size(); };
    const double with = cost();
    ui::MeterView::maxGhosts = 0;
    for (auto* q : M->strips()) q->panScope()->setHidden(true);
    const double without = cost();
    ui::MeterView::maxGhosts = 6;
    M->optsChanged();
    std::printf("stereo pictures: %.2f ms a frame with afterglow and pan screens, %.2f ms without\n", with, without);
    // what each picture costs while the song plays (the drawing of the whole window, a frame)
    for (int pc : ui::MixerOpts::kPicOrder) {
      M->opts.pic = pc;
      M->optsChanged();
      for (int i = 0; i < 60; ++i) frame();
      std::printf("picture %-12s %.2f ms a frame\n", ui::MixerPanel::picName(pc), cost());
    }
    for (int kind = 0; kind < ui::PicView::kScopes; ++kind) {
      M->opts.pic = ui::MixerOpts::kWave;
      M->opts.scope = kind;
      M->optsChanged();
      for (int i = 0; i < 60; ++i) frame();
      std::printf("pan screens %-10s %.2f ms a frame\n", ui::PicView::scopeName(kind), cost());
    }
    M->opts.scope = ui::PicView::Cross;
    M->optsChanged();
    app.key({true, false, Key::Space, 0});
    settle(1);
  }
  s0 = M->strips()[0];
  M->opts.pic = ui::MixerOpts::kWave;
  M->optsChanged();

  // the pictures that tell you something, a channel's own picture, and the menus
  {
    using MO = ui::MixerOpts;
    using PV = ui::PicView;
    app.key({true, false, Key::Space, 0});
    ui::PicView* pv = s0->picView();
    struct Want { int pic; PV::Kind kind; const char* name; };
    M->opts.clashMarks = false;  // the Clash marks measure too: they have their own checks further down
    for (const Want& w : {Want{MO::kTone, PV::Tone, "tone"}, Want{MO::kClash, PV::Clash, "clash"}, Want{MO::kPunch, PV::Punch, "punch"}, Want{MO::kRide, PV::Ride, "ride"}, Want{MO::kSpec, PV::Spectrum, "spectrum"}}) {
      M->opts.pic = w.pic;
      M->optsChanged();
      pv = s0->picView();
      const int f0 = pv->frames;
      for (int i = 0; i < 150; ++i) frame();
      check(!pv->hidden() && pv->kind() == w.kind && s0->historyView()->hidden() && pv->frames > f0 + 5, std::string(ui::MixerPanel::picName(w.pic)) + " picture moves (" + std::to_string(pv->frames - f0) + " frames)");
      if (w.pic == MO::kClash) check(M->clashLive, "while a Clash picture shows, the channels measure their three bands");
      else check(!M->clashLive, "without a Clash picture and without the Clash marks nothing is measured for it");
      shot(std::string("mixer-pic-") + w.name);
    }
    M->opts.clashMarks = true;
    M->optsChanged();
    for (int i = 0; i < 10; ++i) frame();
    check(M->clashLive, "with the Clash marks on, the channels measure their three bands under any picture");
    app.key({true, false, Key::Space, 0});
    settle(6);
    const int f0 = pv->frames;
    settle(1);
    check(!pv->moving() && pv->frames == f0, "a picture rests after the sound stops: no more frames");
    {  // the measurements, each on a sound whose answer is known (a view in no window: its clock is the one given here)
      auto tone = [](double hz, float amp = 0.9f) {  // 256 frames of a sine at 48 kHz, as the engine sends them: scaled to their own peak
        std::vector<int8_t> sc;
        for (int i = 0; i < 256; ++i) { const int v = (int)std::lround(std::sin(i * 2 * 3.14159265 * hz / 48000) * 127); sc.push_back((int8_t)v); sc.push_back((int8_t)v); }
        (void)amp;
        return sc;
      };
      auto view = [&](PV::Kind k, int scope = PV::Cross) {
        auto q = std::make_unique<ui::PicView>();
        PV::Look l = pv->look();
        l.scope = scope;
        q->set(k, l);
        return q;
      };
      auto run = [&](ui::PicView* q, float l, float r, float rms, const std::vector<int8_t>& sc, int from, int n) {
        for (int i = from; i < from + n; ++i) { q->push(l, r, rms, sc); q->tick(-1 + i * .034); }  // (in no window: its clock is the one given here)
      };
      auto q = view(PV::Tone);
      run(q.get(), .9f, .9f, .6f, tone(187.5), 1, 40);  // one cycle in the 256 frames: the lowest the look can tell
      check(q->tone(0) > .7f && q->tone(0) > q->tone(1) + .3f && q->tone(0) > q->tone(2) + .5f, "Tone: a low note stands in the low band (" + std::to_string(q->tone(0)) + ", " + std::to_string(q->tone(1)) + ", " + std::to_string(q->tone(2)) + ")");
      q = view(PV::Tone);
      run(q.get(), .9f, .9f, .6f, tone(1500), 1, 40);
      check(q->tone(1) > .7f && q->tone(1) > q->tone(0) + .3f && q->tone(1) > q->tone(2) + .3f, "Tone: a note at 1.5 kHz stands in the middle band (" + std::to_string(q->tone(0)) + ", " + std::to_string(q->tone(1)) + ", " + std::to_string(q->tone(2)) + ")");
      q = view(PV::Tone);
      run(q.get(), .9f, .9f, .6f, tone(9000), 1, 40);
      check(q->tone(2) > .7f && q->tone(2) > q->tone(1) + .3f, "Tone: a note at 9 kHz stands in the high band (" + std::to_string(q->tone(0)) + ", " + std::to_string(q->tone(1)) + ", " + std::to_string(q->tone(2)) + ")");
      q = view(PV::Punch);
      run(q.get(), .25f, .25f, .25f, {}, 1, 90);          // a steady sound: no punch
      const float steady = q->punchDb();
      run(q.get(), 1, 1, .25f, {}, 91, 1);                // one hit, 12 dB over the body
      run(q.get(), .25f, .25f, .25f, {}, 92, 5);
      check(std::fabs(steady) < 0.5f && std::fabs(q->punchDb() - 12) < 1.5f, "Punch: a hit 12 dB over a steady sound reads 12 dB (" + std::to_string(steady) + " before, " + std::to_string(q->punchDb()) + " after)");
      run(q.get(), .25f, .25f, .25f, {}, 97, 120);
      check(q->punchDb() < 1.5f, "Punch: the held hit lets go again (" + std::to_string(q->punchDb()) + ")");
      q = view(PV::Ride);
      run(q.get(), .3f, .3f, .2f, {}, 1, 120);            // four seconds at one level
      const int calm = q->rideOut(), pts = q->ridePoints();
      run(q.get(), .9f, .9f, .8f, {}, 121, 30);           // then 12 dB louder for a second
      check(pts >= 15 && calm == 0 && q->rideOut() >= 3, "Ride: a steady level stays in the band, a jump of 12 dB leaves it (" + std::to_string(pts) + " points, " + std::to_string(calm) + " out, then " + std::to_string(q->rideOut()) + ")");
      // the stereoscope: the same sound left and right, then opposite, then only left
      auto feed = [&](int l, int r, int scope = PV::Cross) {
        std::vector<int8_t> sc;
        for (int i = 0; i < 256; ++i) { const int v = (i / 8) % 2 ? 1 : -1; sc.push_back((int8_t)(v * l)); sc.push_back((int8_t)(v * r)); }
        auto w = view(PV::Stereo, scope);
        run(w.get(), std::abs(l) / 127.f, std::abs(r) / 127.f, -1, sc, 1, 40);
        return w;
      };
      q = feed(100, 100);
      check(q->correlation() > .95f && q->width01() < .05f && std::fabs(q->balance()) < .05f, "mono: phase +1, width 0, balance centre");
      q = feed(100, -100);
      check(q->correlation() < -.9f && q->width01() > .9f, "opposite sides: phase -1");
      q = feed(100, 0);
      check(q->balance() < -.9f, "only left: balance left");
      // where the sound is, for the kinds that show a shape: the middle place for mono, the left one for left only, the
      // outer ones for a sound that is out of phase
      const int mid = (PV::kPlaces - 1) / 2, side = mid / 2;
      auto top = [&](ui::PicView* w) { int b = 0; for (int i = 1; i < PV::kPlaces; ++i) if (w->place(i) > w->place(b)) b = i; return b; };
      q = feed(100, 100, PV::Curve);
      check(std::abs(top(q.get()) - mid) <= 1, "Curve: mono stands in the middle (place " + std::to_string(top(q.get())) + " of " + std::to_string(PV::kPlaces) + ")");
      q = feed(100, 0, PV::Outline);
      check(std::abs(top(q.get()) - (mid - side)) <= 1, "Outline: left only stands on the left line (place " + std::to_string(top(q.get())) + ")");
      q = feed(100, -100, PV::Rays);
      check(top(q.get()) <= 1 || top(q.get()) >= PV::kPlaces - 2, "Rays: out of phase stands at the far side (place " + std::to_string(top(q.get())) + ")");
      for (int k = 0; k < PV::kScopes; ++k) check(PV::scopeOf(PV::scopeId(k)) == k && std::string(PV::scopeName(k)).size() > 2, std::string("stereo picture ") + PV::scopeId(k) + " has its name");
      check(PV::scopeOf("") == PV::Cross && PV::scopeOf("nonsense") == PV::Cross, "an unknown stereo picture is Cross");
    }
    {  // Clash finds the channel that sits in the same place. Two channels get the same low sound, a third a high one
      M->opts.pic = MO::kClash;
      M->optsChanged();
      song::Song* Sc = M->song();
      std::vector<int> leaves;
      for (size_t i = 0; i < Sc->tracks.size(); ++i) if (Sc->tracks[i].kind != "group" && Sc->tracks[i].kind != "return" && M->audible((int)i)) leaves.push_back((int)i);
      check(leaves.size() >= 3 && M->clashLive, "three channels to compare");
      if (leaves.size() >= 3) {
        auto sine = [](double hz) { std::vector<int8_t> sc; for (int i = 0; i < 256; ++i) { const int v = (int)std::lround(std::sin(i * 2 * 3.14159265 * hz / 48000) * 127); sc.push_back((int8_t)v); sc.push_back((int8_t)v); } return sc; };
        const int a = leaves[0], b = leaves[1], c = leaves[2];
        for (int i = 0; i < 90; ++i) {
          std::vector<std::pair<std::string, song::Meter>> ms;
          for (int t : {a, b, c}) { song::Meter q; q.l = q.r = .7f; q.rms = .5f; q.scope = sine(t == c ? 9000 : 187.5); ms.push_back({Sc->tracks[(size_t)t].id, q}); }
          M->metersIn(ms);
          now += 1 / 30.0; app.draw(surf->getCanvas(), W, H, 1, now);
        }
        ui::MixerStrip *sa = M->strips()[(size_t)a], *sb = M->strips()[(size_t)b], *sc2 = M->strips()[(size_t)c];
        check(M->rivalOf(a) == b && M->rivalOf(b) == a, "Clash: the two channels with the same low sound fight each other (" + std::to_string(M->rivalOf(a)) + ", " + std::to_string(M->rivalOf(b)) + ")");
        check(sa->picView()->rival().at == 0 && sa->picView()->rival().name == std::to_string(b + 1), "the picture names the other channel by its number, in the low band (\"" + sa->picView()->rival().name + "\", band " + std::to_string(sa->picView()->rival().at) + ")");
        check(M->rivalOf(c) < 0 && sc2->picView()->rival().at < 0, "the channel with the high sound fights nobody");
        check(sa->tone(0) > .5f && sc2->tone(2) > .5f && sb->tone(2) < .2f, "each channel's three bands are measured");
        check(sa->picView()->tone(0) > .5f && sa->picView()->tone(1) < .3f && sc2->picView()->tone(2) > .5f, "and each picture shows its own (" + std::to_string(sa->picView()->tone(0)) + ", " + std::to_string(sa->picView()->tone(1)) + ", " + std::to_string(sa->picView()->tone(2)) + ")");
        shot("mixer-clash-found");
        std::vector<std::pair<std::string, song::Meter>> quiet;
        for (int t : {a, b, c}) quiet.push_back({Sc->tracks[(size_t)t].id, song::Meter{}});
        for (int i = 0; i < 150; ++i) { M->metersIn(quiet); now += 1 / 30.0; app.draw(surf->getCanvas(), W, H, 1, now); }
        check(M->rivalOf(a) < 0 && M->rivalOf(b) < 0, "after the sound nobody fights");
      }
      settle(2);
    }
    M->opts.pic = MO::kWave;
    M->optsChanged();
    s0 = M->strips()[0];
    auto item = [](std::vector<ui::MenuItem> v, const std::string& l) -> ui::MenuItem {
      for (auto& m : v) if (m.label == l) return m;
      return {};
    };
    {  // the plain list: the nine pictures in the menu's order, each with its small picture
      const std::vector<ui::MenuItem> all = M->picItems(-1, true);
      std::string names;
      int icons = 0;
      for (size_t i = 0; i < all.size() && all[i].label != "-"; ++i) { names += all[i].label + ","; icons += all[i].icon ? 1 : 0; }
      check(names == "Tone,Clash,Punch,Ride,Wave,Spectrum,Spectrogram,EQ curve,Stereoscope," && icons == 9, "the nine pictures: " + names);
      check(ui::MixerPanel::picOf("field") == MO::kStereo && ui::MixerPanel::picOf("meter") < 0 && ui::MixerPanel::picOf("fun") < 0 && MO::picLive(2) == MO::kStereo && MO::picLive(4) == MO::kWave && MO::picLive(6) == MO::kWave,
            "pictures that are gone: the stereo field is the stereoscope, level meters and fun follow the Mixer");
    }
    const int tr = s0->track();
    item(M->picItems(tr, false), "Spectrum").run();
    settle(0.2);
    song::Song* S1 = M->song();
    ui::MixerStrip *own = nullptr, *other = nullptr;
    for (ui::MixerStrip* q : M->strips()) (q->track() == tr ? own : other) = q;
    check(S1->tracks[tr].mxv == "spec" && own->picture() == MO::kSpec && other->picture() == MO::kWave, "one channel has its own picture, the others keep the Mixer's");
    check(S1->value().get("tracks").at((size_t)tr).get("mxv").str() == "spec", "it is saved in the song");
    {  // a right-click on a picture: the menu in two halves, for that channel
      const SkRect w = own->winRect(), pr = own->picRect();
      app.pointer({PointerEvent::Move, w.left() + pr.centerX(), w.top() + pr.centerY()});
      app.pointer({PointerEvent::Down, w.left() + pr.centerX(), w.top() + pr.centerY(), 1, 1, 0});
      app.pointer({PointerEvent::Up, w.left() + pr.centerX(), w.top() + pr.centerY(), 1, 1, 0});
      settle(0.3);
      shot("mixer-pic-menu-channel");
      ui::View* menu = M->lastLayer;
      check(menu != nullptr && app.ui().hasLayer(menu) && menu->describe() == "Picture menu", "a right-click on the picture opens its menu");
      // its rows: the two halves side by side, and a click on one gives the channel that picture
      std::vector<ui::View*> rows;
      std::function<void(ui::View*)> find = [&](ui::View* v) { for (auto& k : v->children()) { if (k->canFocus() && !k->tip.empty() && k->describe() != k->tip && k->bounds().height() > 30) rows.push_back(k.get()); find(k.get()); } };
      if (menu) find(menu);
      auto rowOf = [&](const std::string& n) -> ui::View* { for (ui::View* r : rows) if (r->describe() == n) return r; return nullptr; };
      ui::View *tone = rowOf("Tone"), *ride = rowOf("Ride"), *wave = rowOf("Wave"), *scope = rowOf("Stereoscope");
      check(rows.size() == 10 && tone && ride && wave && scope, "nine pictures and \"Like the Mixer\" (" + std::to_string(rows.size()) + " rows)");
      if (tone && ride && wave && scope) {
        const SkRect t = tone->winRect(), r2 = ride->winRect(), wv = wave->winRect(), sc = scope->winRect();
        check(std::fabs(t.left() - r2.left()) < 1 && std::fabs(wv.left() - sc.left()) < 1 && wv.left() > t.right() - 1 && std::fabs(t.top() - wv.top()) < 1 && r2.top() > t.top() && std::fabs(t.width() - wv.width()) < 2,
              "two halves: Tone to Ride on the left, Wave to Stereoscope on the right, the same width");
        click(r2.centerX(), r2.centerY());
        settle(0.3);
        check(!app.ui().hasLayer(menu) && S1->tracks[tr].mxv == "ride" && own->picture() == MO::kRide, "a click on Ride gives the channel the Ride picture and closes the menu");
      } else {
        app.key({true, false, Key::Escape, 0});
        settle(0.3);
      }
      for (ui::MixerStrip* q : M->strips()) if (q->track() == tr) own = q;
    }
    {  // the Picture button on the pill: the same menu for every channel, with Off
      ui::View* menu = M->openPictures(-2, {300, 200});
      settle(0.3);
      shot("mixer-pic-menu");
      std::vector<ui::View*> rows;
      std::function<void(ui::View*)> find = [&](ui::View* v) { for (auto& k : v->children()) { if (k->canFocus() && !k->tip.empty() && k->describe() != k->tip && k->bounds().height() > 30) rows.push_back(k.get()); find(k.get()); } };
      if (menu) find(menu);
      ui::View *off = nullptr, *punch = nullptr;
      for (ui::View* r : rows) { if (r->describe() == "None") off = r; if (r->describe() == "Punch") punch = r; }
      check(menu && rows.size() == 10 && off && punch, "for every channel: nine pictures and Off");
      const SkRect a = app.ui().size().isEmpty() ? SkRect::MakeEmpty() : SkRect::MakeWH(app.ui().size().width(), app.ui().size().height());
      if (menu) check(a.contains(menu->winRect()), "the menu stands whole in the window");
      if (punch) { const SkRect r = punch->winRect(); click(r.centerX(), r.centerY()); settle(0.3); }
      check(M->opts.pic == MO::kPunch && M->opts.picture, "Punch for every channel");
      menu = M->openPictures(-2, {W - 10.f, H - 10.f});  // asked for at the window's corner: it moves in
      settle(0.2);
      if (menu) check(a.contains(menu->winRect()) && menu->winRect().width() > 400, "opened near the window's corner the menu still stands whole in it");
      if (menu) { app.ui().closeLayer(menu); settle(0.1); }
      menu = M->openPictures(-2, {300, 200});
      settle(0.2);
      rows.clear();
      off = nullptr;
      if (menu) find(menu);
      for (ui::View* r : rows) if (r->describe() == "None") off = r;
      if (off) { const SkRect r = off->winRect(); click(r.centerX(), r.centerY()); settle(0.3); }
      check(!M->opts.picture && other->picRect().isEmpty() && !own->picRect().isEmpty(), "Off: no picture, except on the channel with its own");
      M->opts.picture = true;
      M->opts.pic = MO::kWave;
      M->optsChanged();
      // the stereo picture's drop-down: eight kinds, each with its small picture, a tick on the one in use
      const std::vector<ui::MenuItem> kinds = M->scopeItems();
      int icons = 0, ticks = 0;
      for (const ui::MenuItem& m : kinds) { icons += m.icon ? 1 : 0; ticks += m.checked; }
      check(kinds.size() == 8 && icons == 8 && ticks == 1 && item(kinds, "Cross").checked, "the stereo picture's drop-down: eight kinds, Cross ticked");
      item(M->scopeItems(), "By pitch").run();
      check(M->opts.scope == PV::Pitch && app.frame().prefs.text("mixer.stereoPicture") == "pitch", "choosing one is kept in the settings (" + app.frame().prefs.text("mixer.stereoPicture") + ")");
      app.frame().prefs.set("mixer.stereoPicture", frame::Json(std::string("rays")));
      settle(0.2);
      check(M->opts.scope == PV::Rays, "and the Settings page's choice reaches the Mixer");
      app.frame().prefs.set("mixer.stereoPicture", frame::Json(std::string("cross")));
      settle(0.2);
      check(M->opts.scope == PV::Cross && item(M->picLookItems(-1, true), "Stereo picture").kids.size() == 8, "the same drop-down stands under the colours and the look");
      app.frame().prefs.set("mixer.picture", frame::Json(std::string("5")));  // a setting of an earlier version: Level meters
      settle(0.2);
      check(M->opts.picture && MO::picLive(M->opts.pic) == MO::kWave, "a picture that is gone in the settings: the Wave stands in its place");
      app.frame().prefs.set("mixer.picture", frame::Json(std::string("2")));
      settle(0.2);
    }
    item(M->picItems(-1, false), "Tone").run();
    settle(0.2);
    check(M->master()->picture() == MO::kTone && !M->master()->picView()->hidden() && S1->masterMxv == "tone", "the Master can have a picture too");
    shot("mixer-pic-own");
    check(S1->ownPictures() == 2, "two channels have their own");
    for (auto& m : M->picItems(-1, true)) if (m.label == "Reset 2 channels") m.run();
    settle(0.2);
    check(S1->ownPictures() == 0 && M->master()->picture() == -1, "Reset: every channel follows the Mixer again");
    S1->undo();
    M->songChanged();
    check(S1->ownPictures() == 2, "one Undo brings them back");
    S1->clearPictures();
    M->songChanged();
    item(item(M->picItems(-1, true), "Colours").kids, "Fire").run();
    check(s0 && M->opts.picCol[1] == ui::PicScheme::Fire, "the wave's colours");
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 60; ++i) frame();
    shot("mixer-pic-fire");
    app.key({true, false, Key::Space, 0});
    settle(1);
    M->opts.picCol[1] = ui::PicScheme::Default;
    M->optsChanged();
    s0 = M->strips()[0];
    // the wave's hit lines, clipping marks and centre line; the stereoscope's extras
    pv = s0->picView();
    auto look = [&](const char* l) { item(item(M->picItems(-1, true), "Look").kids, l).run(); };
    for (const char* l : {"Hit lines", "Clipping marker", "Centre line"}) look(l);
    check(M->opts.waveHits && M->opts.waveClip && M->opts.waveCentre, "the wave's marks switch on");
    {
      auto pushMeter = [&](float v) { song::Meter mm; mm.l = v; mm.r = v / 2; s0->meter(mm); };
      const int h0 = s0->historyView()->hitsSeen();
      for (int i = 0; i < 6; ++i) pushMeter(.01f);
      pushMeter(1);
      for (int i = 0; i < 6; ++i) pushMeter(.2f);
      check(s0->historyView()->hitsSeen() == h0 + 1, "one loud onset is one hit line");
    }
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 60; ++i) frame();
    shot("mixer-wave-marks");
    // the large stereoscope in each of the eight kinds, at three channel widths: it uses its whole box
    M->opts.pic = MO::kStereo;
    const float stripW0 = M->opts.stripW;
    for (int kind = 0; kind < PV::kScopes; ++kind)
      for (float sw : {64.f, 84.f, 120.f}) {
        M->opts.scope = kind;
        M->opts.stripW = sw;
        M->optsChanged();
        pv = s0->picView();
        const int fr0 = pv->frames;
        for (int i = 0; i < 60; ++i) frame();
        const SkRect b = pv->bounds();
        const auto g = pv->stereoBox(b.width(), b.height());
        const bool dome = kind == PV::Dots || kind == PV::Outline || kind == PV::Rays;
        const float high = dome ? g.ry : 2 * g.ry;
        check(pv->kind() == PV::Stereo && pv->look().scope == kind && pv->frames > fr0 && 2 * g.rx >= b.width() - 4.1f && high >= b.height() - 5.1f && g.cy - g.ry >= 0 && g.cy + (dome ? 0 : g.ry) <= b.height(),
              std::string(PV::scopeName(kind)) + " moves and fills the box of a channel " + std::to_string((int)sw) + " wide (" + std::to_string((int)(2 * g.rx)) + " x " +
                  std::to_string((int)high) + " of " + std::to_string((int)b.width()) + " x " + std::to_string((int)b.height()) + ")");
        if (sw == 84.f) shot(std::string("mixer-stereoscope-") + PV::scopeId(kind));
      }
    M->opts.stripW = stripW0;
    M->opts.scope = PV::Cross;
    M->optsChanged();
    pv = s0->picView();
    for (const char* l : {"More lines", "Fading trails", "Phase, balance and width"}) look(l);
    check(M->opts.stGrid && M->opts.stTrail && M->opts.stPhase, "the stereoscope's extras switch on");
    for (int i = 0; i < 60; ++i) frame();
    pv = s0->picView();
    check(!pv->hidden() && pv->kind() == PV::Stereo && pv->dots() > 64, "the stereoscope with trails (" + std::to_string(pv->dots()) + " dots)");
    shot("mixer-stereo-extras");
    item(item(M->picItems(-1, true), "Colours").kids, "Temperature heat map").run();
    for (int i = 0; i < 60; ++i) frame();
    shot("mixer-stereo-heat");
    app.key({true, false, Key::Space, 0});
    settle(3);
    pv = s0->picView();
    check(!pv->moving() && pv->dots() == 0, "the stereo picture rests after the sound stops");
    M->opts.waveHits = M->opts.waveClip = M->opts.waveCentre = M->opts.stGrid = M->opts.stTrail = M->opts.stPhase = false;
    M->opts.picCol[0] = ui::PicScheme::Default;
    M->opts.pic = MO::kWave;
    M->optsChanged();
  }

  // Level meters view and Compact
  {
    auto show = [&](const char* what) {  // the title's Show menu
      const SkRect b = M->showButton()->winRect();
      click(b.centerX(), b.centerY());
      settle(0.1);
      bool there = false;
      for (const auto& row : app.ui().topLayer()->children()) if (row->describe() == what) { const SkRect q = row->winRect(); click(q.centerX(), q.centerY()); there = true; break; }
      settle(0.1);
      return there;
    };
    check(show("Level meters") && M->opts.meters, "Level meters in the Show menu shows them");
    app.key({true, false, Key::Space, 0});
    check(A->playing() && M->opts.meters, "Space right after that click plays the song");
    for (int i = 0; i < 30; ++i) frame();
    shot("mixer-level-meters");
    app.key({true, false, Key::Space, 0});
    check(!A->playing() && M->opts.meters, "Space again stops the song");
    check(show("Level meters") && !M->opts.meters, "the same entry again: back to the faders");
  }
  settle(0.5);
  M->opts.meters = true;
  M->optsChanged();
  app.key({true, false, Key::Space, 0});
  for (int i = 0; i < 40; ++i) frame();
  shot("mixer-level-meters");
  {  // every channel in view, sharing the window; the numbers; the window may be wider than its channels
    auto left = [&](ui::View* v) { return v->winRect().left(); };
    auto inView = [&] {
      const SkRect area = M->stripsArea()->winRect();
      float lo = 1e9f, hi = 0, bars = -1;
      bool in = true, same = true;
      for (ui::MixerStrip* q : M->strips()) {
        if (q->hidden()) continue;
        in = in && left(q) >= area.left() - 0.5f && q->winRect().right() <= area.right() + 0.5f;
        lo = std::min(lo, q->stripW());
        hi = std::max(hi, q->stripW());
        const SkRect m = q->meterView()->winRect();
        if (bars >= 0 && std::fabs(m.top() - bars) > 0.5f) same = false;
        bars = m.top();
      }
      same = same && std::fabs(M->master()->meterView()->winRect().top() - bars) < 0.5f;
      return std::make_tuple(in, lo, hi, same);
    };
    auto [in, lo, hi, same] = inView();
    check((in || lo == 36) && hi - lo < 1.5f, "Level meters: every channel is in view and as wide as the others (" + std::to_string(lo) + ")");
    check(same, "Level meters: all bars start at the same height, the Master's too");
    ui::MixerStrip* q = M->strips()[0];
    check(q->meterView()->frame().height() > q->frame().height() * 0.5f, "Level meters: the bars take more than half of the channel's height");
    check(q->average() > 0.05f && q->average() < M->peakOf(S->tracks[0].id), "Level meters: the average is measured and below the peak");
    const int d0 = q->readsDrawn;
    playMs.clear();
    playShare.clear();
    recording = true;
    for (int i = 0; i < 60; ++i) frame();
    recording = false;
    double sum = 0;
    for (double v : playMs) sum += v;
    std::printf("level meters: %.2f ms a second of playing\n", sum);
    check(q->readsDrawn - d0 <= 5, "Level meters: the numbers change at most four times a second");
    const float before = M->peakOf(S->tracks[0].id);
    const SkRect wr = q->winRect(), pk = q->peakRect(), vr = q->volumeRect();
    check(!pk.isEmpty() && !vr.isEmpty() && !q->averageRect().isEmpty(), "Level meters: peak, average and volume are shown");
    app.key({true, false, Key::Space, 0});
    settle(1);
    click(wr.left() + pk.centerX(), wr.top() + pk.centerY());
    check(before > 0 && M->peakOf(S->tracks[0].id) == 0, "Level meters: a click on the peak starts it again");
    const double vol = S->tracks[0].vol;
    const float vx = wr.left() + vr.centerX(), vy = wr.top() + vr.centerY();
    app.pointer({PointerEvent::Down, vx, vy, 0, 1, 0});
    check(S->tracks[0].vol == vol, "Level meters: a press on the volume changes nothing");
    app.pointer({PointerEvent::Move, vx, vy + 25, 0, 1, 0});
    app.pointer({PointerEvent::Up, vx, vy + 25, 0, 1, 0});
    check(S->tracks[0].vol < vol, "Level meters: dragging the volume number down turns the channel down");
    S->undo();
    settle(0.3);
    const float w0 = M->panelWidth();
    std::vector<int> folded;
    for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].kind == "group" && S->tracks[i].depth == 0 && S->setFold(i, true)) folded.push_back(i);
    A->edited(false);
    M->setPanelWidth(700);
    settle(0.2);
    auto [inA, loA, hiA, sameA] = inView();
    M->setPanelWidth(1100);
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 40; ++i) frame();
    auto [inB, loB, hiB, sameB] = inView();
    check(inA && inB && sameA && sameB && hiA - loA < 1.5f && hiB - loB < 1.5f && loB > loA + 10, "Level meters: a wider window makes the channels wider (" + std::to_string(loA) + ", " + std::to_string(loB) + ")");
    shot("mixer-level-meters-wide");
    app.key({true, false, Key::Space, 0});
    for (int i : folded) S->setFold(i, false);
    A->edited(false);
    M->setPanelWidth(420);
    settle(0.2);
    { auto [in3, lo3, hi3, s3] = inView(); check(lo3 >= 36 && s3 && hi3 - lo3 < 1.5f, "Level meters: a narrow window keeps every channel readable"); }
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 30; ++i) frame();
    shot("mixer-level-meters-narrow");
    app.key({true, false, Key::Space, 0});
    M->setPanelWidth(w0);
    settle(0.2);
    s0 = M->strips()[0];  // folding made the strips again
  }
  M->opts.meters = false;
  M->opts.compact = true;
  M->optsChanged();
  settle(0.2);
  check(std::fabs(s0->stripW() - 56) < 0.5f, "Compact makes every strip narrow");
  shot("mixer-compact");
  M->opts.compact = false;
  M->optsChanged();
  {  // the ⚙ menu: pictures that switch and choose, and it stays open meanwhile
    std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& t) -> ui::View* {
      for (auto& k : v->children()) {
        if (k->hidden()) continue;
        if (k->describe() == t) return k.get();
        if (ui::View* r = in(k.get(), t)) return r;
      }
      return nullptr;
    };
    const ui::MixerOpts was = M->opts;
    M->openSettings({300, 100});
    settle(0.2);
    ui::View* menu = M->lastLayer;
    auto tap = [&](const char* t, int button = 0) {
      ui::View* v = app.ui().hasLayer(menu) ? in(menu, t) : nullptr;
      if (!v) { check(false, std::string("Mixer menu: ") + t + " is there"); return; }
      const SkRect r = v->winRect();
      click(r.centerX(), r.centerY(), 1, button);
      settle(0.1);
    };
    const SkRect all = menu->winRect();
    check(all.left() >= 0 && all.top() >= 0 && all.right() <= app.ui().size().width() + 0.5f && all.bottom() <= app.ui().size().height() + 0.5f, "Mixer menu: all of it is in the window");
    app.pointer({PointerEvent::Move, 2, 2});
    settle(0.1);
    shot("mixer-menu");
    // The menu builds itself again when it has to step aside from the Mixer (MixerMenu::stepAside), which deletes its
    // views: the channel's picture is looked up again before every click, never kept over one.
    auto parts = [&]() -> ui::ChannelMap* { return app.ui().hasLayer(menu) ? static_cast<ui::ChannelMap*>(in(menu, "Parts of a channel")) : nullptr; };
    check(parts() && parts()->parts().size() == 16, "Mixer menu: the channel with its parts");
    int turned = 0;
    for (int i = 0; i < 16; ++i) {
      auto n = [&] {
        const ui::MixerOpts& o = M->opts;
        const bool v[16] = {o.number, o.notes, o.picture, o.clashMarks, o.fx, o.signs, o.sends, o.out, o.pan, o.peak, o.scale, o.reduction, o.value, o.buttons, o.impact, o.cables};
        int r = 0;
        for (int k = 0; k < 16; ++k) r |= v[k] << k;
        return r;
      };
      auto press = [&] {
        ui::ChannelMap* map = parts();
        if (!map || i >= (int)map->parts().size()) return;
        const SkRect r = map->partRect(i), w = map->winRect();
        const float k = w.width() / map->bounds().width();
        click(w.left() + r.centerX() * k, w.top() + r.centerY() * k);
      };
      const int before = n();
      press();
      const int after = n();
      press();
      turned += (before ^ after) == 1 << i && n() == before;
    }
    check(turned == 16, "Mixer menu: each part of the channel is switched by a click on it, and back (" + std::to_string(turned) + ")");
    tap("Level speed drop-down");
    shot("mixer-menu-speed");
    tap("Slow");
    check(M->opts.fall == 2 && ui::MeterView::fall == 0.7f, "Mixer menu: the level speed is set at once");
    check(app.frame().prefs.text("mixer.meterBallistics") == "slow", "Mixer menu: the level speed is the one in Settings");
    tap("At once");
    tap("Hold peaks");
    check(!ui::MeterView::holdPeaks, "Mixer menu: hold peaks off");
    tap("Hold peaks");
    tap("Big meters");
    check(M->opts.meters, "Mixer menu: the Level meters view");
    tap("Big meters");
    tap("Strip width drop-down");
    check(in(menu, "Reset widths"), "Mixer menu: has Reset widths");
    tap("Wide");
    check(M->opts.stripW == 120, "Mixer menu: strip width");
    tap("Narrow");
    check(M->opts.stripW == 64, "Mixer menu: narrow strips");
    tap("Picture over the effects drop-down");
    tap("Spectrum");
    check(M->opts.picture && M->opts.pic == 5, "Mixer menu: a picture for the channels");
    tap("None");
    check(!M->opts.picture, "Mixer menu: no picture");
    tap("On the Master");
    tap("Tone");
    check(S->masterMxv == "tone" && !M->opts.picture, "Mixer menu: a picture on the Master only");
    tap("None");
    check(S->masterMxv.empty(), "Mixer menu: none on the Master");
    tap("On the channels");
    tap("Fader and level drop-down");
    tap("Number cap");
    check(M->opts.fader == ui::kNumberCap, "Mixer menu: a fader design");
    shot("mixer-menu-changed");
    tap("Tools drop-down");
    shot("mixer-menu-tools");
    tap("Mix B");
    check(M->mixAB() == 1 && in(menu, "Copy B to A") && !in(menu, "Copy A to B"), "Mixer menu: mix B");
    tap("Mix A");
    const bool guard = M->guardOn();
    tap("Headroom guard");
    check(M->guardOn() != guard, "Mixer menu: headroom guard");
    tap("Headroom guard");
    for (const char* t : {"Fit to headroom", "Mono loss map", "Routing map", "VCA faders", "All settings…"}) check(in(menu, t), std::string("Mixer menu: has ") + t);
    tap("Listen drop-down");
    for (const char* t : {"Mono", "Dim", "Swap L/R"}) check(in(menu, t), std::string("Mixer menu: has ") + t);
    {  // where the names stand, and the looks of the effect tiles: in the Mixer at once, and kept in the settings
      auto& P = app.frame().prefs;
      ui::MixerStrip* s = M->strips()[1];
      const SkRect up = s->nameRect(), fader = s->faderRect();
      tap("At the bottom");
      s = M->strips()[1];
      const SkRect low = s->nameRect();
      check(M->opts.nameLow && P.text("mixer.names") == "bottom" && up.top() < 1 && low.bottom() > s->frame().height() - 8 && low.top() > s->faderRect().bottom() && std::fabs(low.width() - up.width()) < 0.5f,
            "Mixer menu: the names stand at the foot of the channels");
      check(std::fabs(s->faderRect().height() - fader.height()) < 4, "and the faders keep their height");
      check(parts() && parts()->partRect(0).top() > parts()->partRect(14).top() && parts()->partRect(0).top() < parts()->partRect(15).top(), "and the menu's own channel has its name there too");
      settle(0.2);
      shot("mixer-names-bottom");
      for (auto [t, id] : {std::pair{"Well", "well"}, {"Edge", "edge"}, {"Picture", "picture"}, {"Line", "line"}}) {
        tap(t);
        check(P.text("mixer.tileLook") == id && ui::strip::tileLook == M->opts.tileLook, std::string("Mixer menu: effect tiles, ") + t);
        settle(0.2);
        shot((std::string("mixer-tiles-") + id).c_str());
      }
      tap("Tiles");
      tap("On top");
      check(!M->opts.nameLow && M->opts.tileLook == 0 && P.text("mixer.names") == "top" && P.text("mixer.tileLook") == "tiles" && M->strips()[1]->nameRect() == up, "Mixer menu: and back");
      P.set("mixer.names", frame::Json(std::string("bottom")));
      P.set("mixer.tileLook", frame::Json(std::string("line")));
      check(M->opts.nameLow && M->opts.tileLook == 4, "Settings > Mixer: Names and Effect tiles reach the Mixer");
      P.reset("mixer.names");
      P.reset("mixer.tileLook");
      check(!M->opts.nameLow && M->opts.tileLook == 0, "and their defaults");
    }
    M->opts.pic = 0;
    M->opts.picture = true;
    M->optsChanged();
    tap("Picture over the effects drop-down");
    tap("Colours and look  ▾");
    check(app.ui().topLayer() != menu && app.ui().hasLayer(menu), "Mixer menu: colours and look open beside it");
    shot("mixer-menu-colours");
    if (ui::View* reset = in(app.ui().topLayer(), "Look")) { const SkRect q = reset->winRect(); click(q.centerX(), q.centerY()); settle(0.1); }
    if (ui::View* grid = in(app.ui().topLayer(), "More lines")) { const SkRect q = grid->winRect(); click(q.centerX(), q.centerY()); settle(0.1); }
    check(M->opts.stGrid && app.ui().topLayer() == menu, "Mixer menu: a look chosen there, and the menu is still open");
    tap("Stereo picture in the pan drop-down");
    tap("By pitch");
    check(M->opts.scope == ui::PicView::Pitch && app.frame().prefs.text("mixer.stereoPicture") == "pitch", "Mixer menu: a stereo picture");
    tap("Tools drop-down");
    tap("Snapshots");
    check(!app.ui().hasLayer(menu) && app.ui().topLayer(), "Mixer menu: a tool opens and the menu goes");
    app.ui().closeLayersAbove(nullptr);
    while (ui::View* t = app.ui().topLayer()) app.ui().closeLayer(t);
    M->opts = was;
    M->optsChanged();
    settle(0.2);
  }
  {  // the ⚙ menu stands beside the Mixer: it covers none of it wherever there is room, in the shape that fits
    const ui::MixerOpts was = M->opts;
    const SkPoint p0 = M->place();
    const float w0 = M->savedWidth(), h0 = M->panelHeight();
    const float aw = A->frame().width();
    auto covered = [&] {
      SkRect a = M->lastLayer->winRect();
      return a.intersect(M->winRect()) ? a.width() * a.height() : 0.f;
    };
    auto whole = [&] { const SkRect a = M->lastLayer->winRect(); return a.left() >= 0 && a.top() >= 0 && a.right() <= W + 0.5f && a.bottom() <= H + 0.5f; };
    auto stand = [&](const char* what, float x, float y, float w, float h, bool room) {
      M->setPlace(x, y, w, h);
      settle(0.2);
      const SkRect g = M->winRect(), f = M->floatRect();
      check(std::fabs(g.left() - f.left()) < 1 && std::fabs(g.top() - f.top()) < 1 && std::fabs(g.right() - f.right()) < 1 && std::fabs(g.bottom() - f.bottom()) < 1, std::string("Mixer menu, ") + what + ": it knows where the Mixer is");
      M->openSettings({g.right() - 40, g.top() + 20});
      settle(0.2);
      const SkRect a = M->lastLayer->winRect();
      check(whole() && (covered() < 1) == room, std::string("Mixer menu, ") + what + ": " + (room ? "beside the Mixer" : "in the window") + " (" + std::to_string((int)a.width()) + " x " + std::to_string((int)a.height()) + ", covers " + std::to_string((int)covered()) + ")");
      shot((std::string("mixer-menu-") + what).c_str());
    };
    auto shut = [&] { app.ui().closeLayer(M->lastLayer); settle(0.1); };
    stand("right", 10, 100, 500, 420, true);
    check(M->lastLayer->winRect().left() > M->winRect().right(), "Mixer menu: right of a Mixer on the left");
    {  // a drop-down opens inside the menu, one at a time, and closes with a second click
      std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& t) -> ui::View* {
        for (auto& k : v->children()) { if (k->hidden()) continue; if (k->describe() == t) return k.get(); if (ui::View* q = in(k.get(), t)) return q; }
        return nullptr;
      };
      ui::View* menu = M->lastLayer;
      auto tap = [&](const char* t) {
        ui::View* v = in(menu, t);
        check(v != nullptr, std::string("Mixer menu: ") + t);
        if (v) { const SkRect q = v->winRect(); click(q.centerX(), q.centerY()); }
        settle(0.2);
      };
      const SkRect r0 = menu->winRect();
      check(!in(menu, "Number cap") && !in(menu, "Slow"), "Mixer menu: the choices stand behind their arrows");
      tap("Fader and level drop-down");
      check(in(menu, "Number cap") && in(menu, "Two arrows") && menu->winRect().height() > r0.height() + 100 && menu->winRect().left() == r0.left() && whole() && covered() < 1, "Mixer menu: the fader designs open as pictures with names, and it grows where it stands");
      shot("mixer-menu-faders");
      tap("Stereo picture in the pan drop-down");
      check(!in(menu, "Number cap") && in(menu, "By pitch"), "Mixer menu: the stereo pictures open, the fader designs close");
      shot("mixer-menu-scopes");
      tap("Picture over the effects drop-down");
      shot("mixer-menu-pictures");
      tap("Tools drop-down");
      shot("mixer-menu-tools-open");
      const auto names0 = M->presets.names;
      std::vector<std::string> mine;
      M->presets.names = [&] { return mine; };
      tap("Channel presets drop-down");
      shot("mixer-menu-presets-empty");
      mine = {"Vocal chain", "Drum bus glue", "Wide pad", "Bass, clean low end"};
      M->settingsFollow();
      settle(0.2);
      check(in(menu, "Drum bus glue") && in(menu, "Wide pad"), "Mixer menu: a new channel preset stands in the list");
      shot("mixer-menu-presets");
      std::string put;
      const auto apply0 = M->presets.apply;
      M->presets.apply = [&](const std::string& n) { put = n; };
      tap("Wide pad");
      check(put == "Wide pad", "Mixer menu: a click puts it on the selected channel");
      M->presets.names = names0;
      M->presets.apply = apply0;
      tap("Channel presets drop-down");
      if (menu->winRect() != r0) { const SkRect q = menu->winRect(); std::printf("  menu %.1f %.1f %.1f %.1f, was %.1f %.1f %.1f %.1f\n", q.left(), q.top(), q.right(), q.bottom(), r0.left(), r0.top(), r0.right(), r0.bottom()); }
      check(menu->winRect() == r0, "Mixer menu: a second click closes it, and the menu stands as before");
    }
    shut();
    {  // beside the Mixer it stays open while one works there; its X, Escape and the gear close it
      stand("work", 10, 100, 500, 420, true);
      ui::View* menu = M->lastLayer;
      ui::MixerStrip* s1 = M->strips()[1];
      const double v0 = S->tracks[1].vol;
      const SkRect w1 = s1->winRect(), fr = s1->faderRect();
      const float cx = w1.left() + fr.centerX(), cy = w1.top() + fr.bottom() - ui::faderPos(v0) * fr.height();
      drag(cx, cy, cx, cy + 30);
      check(S->tracks[1].vol < v0 - 0.05 && app.ui().hasLayer(menu), "Mixer menu: a fader moves at the first press, and the menu stays open");
      shot("mixer-menu-fader");
      S->undo();
      settle(0.2);
      M->opts.meters = true;  // as the pill's button does
      M->optsChanged();
      settle(0.2);
      check(app.ui().hasLayer(menu) && M->settingsOpen(), "Mixer menu: open while the Mixer changes its view");
      M->opts.meters = false;
      M->optsChanged();
      settle(0.2);
      const SkRect a0 = menu->winRect(), t = M->tabRect(), mw = M->winRect();
      drag(mw.left() + t.left() + 30, mw.top() + 9, mw.left() + t.left() + 330, mw.top() + 9);
      settle(0.2);
      check(M->winRect().left() > mw.left() + 200 && app.ui().hasLayer(menu) && menu->winRect() != a0 && covered() < 1 && whole(), "Mixer menu: the Mixer is moved under it, and it steps aside");
      auto named = [&](ui::View* in, const std::string& n) { std::function<ui::View*(ui::View*)> f = [&](ui::View* v) -> ui::View* { for (auto& k : v->children()) { if (k->hidden()) continue; if (k->describe() == n) return k.get(); if (ui::View* r = f(k.get())) return r; } return nullptr; }; return f(in); };
      auto hit = [&](ui::View* v) { if (v) { const SkRect r = v->winRect(); click(r.centerX(), r.centerY()); settle(0.1); } return v != nullptr; };
      check(hit(named(menu, "Close")) && !M->settingsOpen() && !M->hidden(), "Mixer menu: its X closes it and not the Mixer");
      ui::View* gear = M->children().back()->asWinTab() ? M->children().back()->asWinTab()->gear : nullptr;
      check(hit(gear) && M->settingsOpen(), "Mixer menu: the gear opens it");
      check(hit(gear) && !M->settingsOpen(), "Mixer menu: the gear closes it");
      hit(gear);
      app.key({true, false, Key::Escape, 0});
      settle(0.1);
      check(!M->settingsOpen() && !M->hidden(), "Mixer menu: Escape closes it");
      hit(gear);
      M->open(false);
      settle(0.1);
      check(!M->settingsOpen(), "Mixer menu: it goes with the Mixer");
      M->open(true);
      settle(0.2);
    }
    stand("left", aw - 520, 100, 500, 420, true);
    check(M->lastLayer->winRect().right() < M->winRect().left(), "Mixer menu: left of a Mixer on the right");
    shut();
    stand("narrow", 10, 60, 850, 420, true);
    check(M->lastLayer->winRect().width() < 570, "Mixer menu: the narrow shape beside a wide Mixer");
    shut();
    stand("low", 10, 20, aw - 20, 380, true);
    check(M->lastLayer->winRect().top() > M->winRect().bottom(), "Mixer menu: under a Mixer as wide as the window");
    shut();
    // a Mixer that fills the arrangement: the menu goes under it, over the devices (the Mixer itself may stand over the devices
    // too since 24 Dec 2026, so the place is given as it used to be fitted: down to the devices' upper edge)
    stand("tall-mixer", 10, 0, aw - 20, 476, true);
    check(M->lastLayer->winRect().width() > 1000 && M->lastLayer->winRect().height() < 380, "Mixer menu: the long low shape where there is little room under the Mixer");
    shut();
    {  // the Mixer grows under it: folded groups, then wide channels
      std::vector<int> folded;
      for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].kind == "group" && S->tracks[i].depth == 0 && S->setFold(i, true)) folded.push_back(i);
      A->edited(false);
      stand("grows", 10, 74, 0, 402, true);  // (where 10, 100, 420 high used to be fitted above the devices)
      std::function<ui::View*(ui::View*, const std::string&)> in = [&](ui::View* v, const std::string& t) -> ui::View* {
        for (auto& k : v->children()) { if (k->hidden()) continue; if (k->describe() == t) return k.get(); if (ui::View* r = in(k.get(), t)) return r; }
        return nullptr;
      };
      auto tap = [&](const char* t) { if (ui::View* v = in(M->lastLayer, t)) { const SkRect r = v->winRect(); click(r.centerX(), r.centerY()); } settle(0.2); };
      const float slim = M->winRect().width();
      tap("Strip width drop-down");
      check(whole() && covered() < 1, "Mixer menu: it stays beside the Mixer when a drop-down opens");
      const SkRect a0 = M->lastLayer->winRect();
      tap("Wide");
      const SkRect a1 = M->lastLayer->winRect();
      check(M->winRect().width() > slim && a1 != a0 && whole() && covered() < 1, "Mixer menu: it steps aside when the Mixer gets wider (" + std::to_string((int)slim) + " to " + std::to_string((int)M->winRect().width()) + ", covers " + std::to_string((int)covered()) + ")");
      shot("mixer-menu-grown");
      tap("Narrow");
      check(M->lastLayer->winRect() == a1 && covered() < 1, "Mixer menu: and stays under the pointer when the Mixer gets smaller");
      shut();
      for (int i : folded) S->setFold(i, false);
      A->edited(false);
    }
    {  // a small window without room on any side
      M->setPlace(10, 20, 0, 700);
      auto small = [&] { for (int i = 0; i < 10; ++i) { now += 1 / 60.0; app.draw(surf->getCanvas(), 1000, 640, 1, now, true); } };
      small();
      M->openSettings({900, 60});
      small();
      const SkRect a = M->lastLayer->winRect(), m = M->winRect();
      check(a.left() >= 0 && a.top() >= 0 && a.right() <= 1000.5f && a.bottom() <= 640.5f && covered() < 0.6f * m.width() * m.height(),
            "Mixer menu: in a small window it covers as little of the Mixer as it can (" + std::to_string((int)(100 * covered() / (m.width() * m.height()))) + " %)");
      SkPixmap pm;
      surf->peekPixels(&pm);
      SkFILEWStream f((out + "/mixer-menu-small-window.png").c_str());
      SkPngEncoder::Encode(&f, pm, {});
      shut();
    }
    M->opts = was;
    M->optsChanged();
    M->setPlace(p0.x(), p0.y(), w0, h0);
    settle(0.2);
  }
  // sideways scroll of the strips
  SkRect ar = M->stripsArea()->winRect();
  ScrollEvent sc;
  sc.x = ar.centerX(); sc.y = ar.centerY(); sc.dx = -400; sc.precise = true;
  app.scroll(sc);
  frame();
  check(M->stripsArea()->scrollOff.x() < 0, "the strips scroll sideways");

  // ---------------------------------------------------------------- part 2: undo, cables, VCA, snapshots, routing, guard
  std::function<ui::View*(ui::View*, const std::string&)> findBtn = [&](ui::View* v, const std::string& t) -> ui::View* {
    if (!v) return nullptr;
    for (auto& k : v->children()) {
      if (k->describe() == t && !k->hidden()) return k.get();
      if (ui::View* r = findBtn(k.get(), t)) return r;
    }
    return nullptr;
  };
  auto press = [&](ui::View* v) { if (!v) return; SkRect r = v->winRect(); click(r.centerX(), r.centerY()); };
  auto nodeVol = [&](const std::string& id) {
    std::string sc = S->sceneJson(48000, "");
    size_t i = sc.find("{\"id\":\"" + id + "\",\"kind\":");
    if (i == std::string::npos) return -1.0;
    size_t v = sc.find("\"vol\":", i);
    return std::atof(sc.c_str() + v + 6);
  };
  auto closeTop = [&] { if (app.ui().topLayer()) app.ui().closeLayer(app.ui().topLayer()); settle(0.1); };
  M->stripsArea()->scrollOff = {0, 0};
  M->stripsArea()->invalidate();
  settle(0.2);
  // undo / redo through the song model's store
  {
    double v0 = S->tracks[1].vol;
    ui::MixerStrip* s1 = M->strips()[1];
    SkRect w1 = s1->winRect();
    float cx = w1.left() + s1->faderRect().centerX(), cy = w1.top() + s1->faderRect().bottom() - ui::faderPos(v0) * s1->faderRect().height();
    drag(cx, cy, cx, cy + 30);
    double v1 = S->tracks[1].vol;
    check(v1 < v0 - 0.05, "a fader move for the undo check");
    app.key({true, false, Key::Z, kPrimary});
    frame();
    check(std::fabs(S->tracks[1].vol - v0) < 1e-9, "Cmd/Ctrl+Z undoes the fader move (" + std::to_string(S->tracks[1].vol) + ")");
    app.key({true, false, Key::Z, kPrimary | kShift});
    frame();
    check(std::fabs(S->tracks[1].vol - v1) < 1e-9, "Shift+Cmd/Ctrl+Z redoes it");
    check(!S->history().undoSteps().empty() && S->history().undoSteps().back().label.rfind("Volume", 0) == 0,
          "the undo step is named (" + (S->history().undoSteps().empty() ? std::string() : S->history().undoSteps().back().label) + ")");
    app.key({true, false, Key::Z, kPrimary});
    frame();
  }
  // a cable from a strip's output onto a group strip routes it there
  {
    int from = -1, grp = -1;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      if (S->tracks[i].kind == "group" && grp < 0) grp = (int)i;
    }
    for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].bus && S->tracks[i].grp.empty() == false && S->tracks[i].grp != (grp >= 0 ? S->tracks[grp].id : "")) { from = (int)i; break; }
    if (from < 0) for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].bus) { from = (int)i; break; }
    check(grp >= 0 && from >= 0, "Fractals has a group and a track for the cable");
    if (grp >= 0 && from >= 0) {
      M->stripsArea()->scrollOff.fX = 0;
      settle(0.1);
      ui::MixerStrip* a = M->strips()[from];
      ui::MixerStrip* b = M->strips()[grp];
      SkPoint o = at(a, a->outRect());
      SkRect br = b->winRect();
      int cab0 = M->cablesMade;
      drag(o.x(), o.y(), br.centerX(), br.centerY(), 12);
      check(M->cablesMade == cab0 + 1 && S->tracks[from].out == S->tracks[grp].id, "a cable dragged from " + S->tracks[from].name + "'s output onto " + S->tracks[grp].name + " routes it there");
      app.key({true, false, Key::Z, kPrimary});
      frame();
      check(S->tracks[from].out.empty(), "undo takes the cable back");
      // a click (no drag) on the output still opens its menu
      click(o.x(), o.y());
      check(app.ui().topLayer() != nullptr, "a click on the output opens the output menu");
      closeTop();
    }
  }
  // the lane with the cables, as in the web app
  {
    const float hBefore = M->panelHeight();
    M->setPanelHeight(300);  // room to grow
    settle(0.1);
    const float h0 = M->panelHeight(), strip0 = M->strips()[0]->frame().height();
    auto toggleCables = [&] { for (const auto& m : M->showItems()) if (m.label == "Cables") { m.run(); break; } };  // under Show
    toggleCables();
    settle(0.3);
    ui::CableLane* L = M->cableLane();
    const size_t outs = L->cables().size();
    check(M->opts.cables && !L->hidden() && M->panelHeight() > h0 && std::fabs(M->strips()[0]->frame().height() - strip0) < 1.5f, "the Cables button opens the lane and the channels keep their size");
    check(outs > 0 && L->drawn() > 0, "every output to a group is a cable (" + std::to_string(outs) + ", drawn " + std::to_string(L->drawn()) + ")");
    int ret = -1, a = -1, b = -1;
    for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].kind == "return") ret = i;
    const bool made = ret < 0;
    if (made) { ret = S->addReturn("reverb", {}, -1); M->songChanged(); settle(0.3); L = M->cableLane(); }
    for (int i = 0; i < (int)S->tracks.size(); ++i)
      if (!S->tracks[i].bus && !M->strips()[i]->hidden() && L->dot(i).x() < M->stripsArea()->frame().right()) { if (a < 0) a = i; else if (b < 0) b = i; }
    check(a >= 0 && b >= 0 && ret >= 0, "two channels and a return for the cables");
    const std::string rid = S->tracks[ret].id;
    auto win = [&](SkPoint p) { SkRect w = L->winRect(); return SkPoint{w.left() + p.x(), w.top() + p.y()}; };
    auto pick = [&](const std::string& name) {  // a click on a menu row
      ui::View* m = app.ui().topLayer();
      ui::View* r = m ? findBtn(m, name) : nullptr;
      return r;
    };
    // drag from the dot under a channel onto another one: the menu says what the cable can mean
    SkPoint from = win(L->dot(a));
    SkRect to = M->strips()[b]->winRect();
    drag(from.x(), from.y(), to.centerX(), to.centerY(), 10);
    settle(0.2);
    check(app.ui().topLayer() != nullptr, "a cable dropped on a channel opens the Connect menu");
    shot("mixer-cables-menu");
    closeTop();
    (void)pick;
    auto run = [&](int x, int y, const std::string& part) {
      for (const ui::MenuItem& m : L->connectItems(x, y)) if (m.label.find(part) != std::string::npos && m.run && !m.disabled) { m.run(); settle(0.2); L = M->cableLane(); return true; }
      return false;
    };
    auto has = [&](ui::Cable::Kind k, int x, int y) { for (const ui::Cable& c : L->cables()) if (c.kind == k && c.from == x && c.to == y) return true; return false; };
    check(run(a, ret, "Send to ") && has(ui::Cable::Send, a, ret), "Send to a return: half level and a cable");
    double lv = 0;
    for (auto& [k, v] : S->tracks[a].sends) if (k == rid) lv = v;
    check(std::fabs(lv - 0.5) < 1e-9, "the new send stands at 50 %");
    check(run(a, b, "New sidechain follower") && has(ui::Cable::Side, a, b), "a new sidechain follower ducks the channel");
    check(S->autoListJson().find("\"src\":\"" + S->tracks[a].id + "\"") != std::string::npos, "the engine gets the follower and its source");
    const size_t fx0 = S->tracks[b].fx.size();
    const size_t steps0 = S->history().undoSteps().size();
    check(run(a, b, "Add a Sidechain effect") && S->tracks[b].fx.size() == fx0 + 1, "a Sidechain effect with its source marked");
    check(S->history().undoSteps().size() == steps0 + 1, "that is one undo step");
    check(!run(a, a, ""), "a channel can't be connected to itself");
    if (const ui::FxInfo* cp = ui::fxInfo("comp")) {
      S->addFx(b, "comp", cp->defaults);
      M->commit(true);
      check(run(a, b, "listens to"), "a compressor can listen to the other channel");
      bool ok = false;
      for (const ui::Cable& c : L->cables()) ok |= c.kind == ui::Cable::Side && c.fx == (int)S->tracks[b].fx.size() - 1;
      check(ok, "and shows as a cable");
      bool grey = false;
      for (const ui::MenuItem& m : L->connectItems(b, a)) grey |= m.disabled && m.label.find("listens to") != std::string::npos;
      (void)grey;
    }
    shot("mixer-cables");
    M->opts.cableCurved = true;
    M->optsChanged();
    settle(0.2);
    shot("mixer-cables-curved");
    M->opts.cableCurved = false;
    M->optsChanged();
    settle(0.2);
    // a click on a cable: its window; the last row removes it
    int hitI = -1;
    for (size_t i = 0; i < L->drawn(); ++i) if (L->drawnCable(i).kind == ui::Cable::Out || L->drawnCable(i).kind == ui::Cable::Side) {
      SkPoint p = L->onCable(i);
      if (p.x() > 0 && p.x() < M->stripsArea()->frame().right()) { hitI = (int)i; break; }
    }
    check(hitI >= 0, "a cable to click");
    if (hitI >= 0) {
      SkPoint p = win(L->onCable(hitI));
      ui::View* top = app.ui().topLayer();
      click(p.x(), p.y());
      settle(0.2);
      check(app.ui().topLayer() != top, "a click on a cable opens its window");
      shot("mixer-cable-window");
      closeTop();
    }
    for (int guard = 0; guard < 40; ++guard) {  // every cable into b, and the send, can be removed
      bool any = false;
      for (const ui::Cable& c : L->cables()) if ((c.kind == ui::Cable::Side && c.to == b) || (c.kind == ui::Cable::Send && c.from == a)) { L->remove(c); any = true; break; }
      settle(0.05);
      L = M->cableLane();
      if (!any) break;
    }
    check(!has(ui::Cable::Side, a, b) && !has(ui::Cable::Send, a, ret), "removing the cables takes the send and the sidechains out");
    // the legend hides a kind, Selected only keeps the selected channel's
    M->opts.cableHide = 2;
    M->optsChanged();
    settle(0.2);
    bool out = false;
    for (size_t i = 0; i < L->drawn(); ++i) out |= L->drawnCable(i).kind == ui::Cable::Out;
    check(!out, "the legend hides the outputs");
    M->opts.cableHide = 0;
    M->optsChanged();
    settle(0.1);
    toggleCables();
    settle(0.3);
    check(!M->opts.cables && L->hidden() && std::fabs(M->panelHeight() - h0) < 1.5f, "the button closes the lane and the Mixer is as tall as before (" + std::to_string(M->panelHeight()) + ", " + std::to_string(h0) + ")");
    M->setPanelHeight(hBefore);
    toggleCables();  // no room under the window: the channels give way, and get it back
    settle(0.2);
    toggleCables();
    settle(0.2);
    check(std::fabs(M->panelHeight() - hBefore) < 1.5f, "with no room to grow the Mixer keeps its height");
    while (S->history().undoSteps().size() > 0 && made && S->tracks.size() > 0 && S->trackIndex(rid) >= 0) { app.key({true, false, Key::Z, kPrimary}); frame(); }
    settle(0.2);
  }
  // the mouse wheel over a fader, the pan box; the highest peak and the clip light
  {
    M->stripsArea()->scrollOff = {0, 0};
    settle(0.1);
    ui::MixerStrip* s1 = M->strips()[1];
    auto wheelAt = [&](const SkRect& r, float dx, float dy) {
      SkPoint q = at(s1, r);
      ScrollEvent e{};
      e.x = q.x(); e.y = q.y(); e.dx = dx; e.dy = dy;
      app.ui().scroll(e);
      frame();
    };
    const double v0 = S->tracks[1].vol, p0 = S->tracks[1].pan;
    const size_t n0 = S->history().undoSteps().size();
    for (int i = 0; i < 5; ++i) wheelAt(s1->faderRect(), 0, -10);
    check(S->tracks[1].vol < v0 - 0.02, "the wheel over a fader turns it down (" + std::to_string(v0) + " -> " + std::to_string(S->tracks[1].vol) + ")");
    check(S->history().undoSteps().size() == n0 + 1, "one turn of the wheel is one undo step");
    for (int i = 0; i < 8; ++i) wheelAt(s1->panRect(), 0, 2);
    check(S->tracks[1].pan > p0 + 0.02, "small wheel steps over the pan box add up (" + std::to_string(S->tracks[1].pan) + ")");
    const float off0 = M->stripsArea()->scrollOff.x();
    wheelAt(s1->faderRect(), -60, 0);
    check(M->stripsArea()->scrollOff.x() < off0, "sideways over a fader still scrolls the channels");
    M->stripsArea()->scrollOff = {0, 0};
    app.key({true, false, Key::Z, kPrimary}); frame();
    app.key({true, false, Key::Z, kPrimary}); frame();
    check(std::fabs(S->tracks[1].vol - v0) < 1e-9 && std::fabs(S->tracks[1].pan - p0) < 1e-9, "two undos take both back");
    M->opts.peak = true;
    M->optsChanged();
    settle(0.1);
    song::Meter loud, soft;
    loud.l = loud.r = 1.26f;
    soft.l = soft.r = 0.25f;
    const std::string id = S->tracks[1].id, id0 = S->tracks[0].id;
    M->resetPeak("");
    M->metersIn({{id, loud}, {id0, soft}, {"@master", loud}});
    M->metersIn({{id, soft}, {id0, soft}, {"@master", soft}});
    settle(0.1);
    check(M->peakOf(id) > 1.2f && M->peakOf("@master") > 1.2f && M->peakOf(id0) < 0.3f, "the highest peak of each channel stays");
    shot("mixer-peaks");
    s1 = M->strips()[1];
    SkPoint q = at(s1, s1->peakRect());
    click(q.x(), q.y());
    check(M->peakOf(id) == 0 && M->peakOf(id0) > 0, "a click on the number resets that channel");
    q = at(M->master(), M->master()->clipRect());
    if (!M->master()->clipRect().isEmpty()) { click(q.x(), q.y()); check(M->peakOf("@master") == 0, "a click puts the clip light out"); }
    M->opts.peak = false;
    M->optsChanged();
    settle(0.1);
  }
  // the rest of the old Mixer settings: numbers, group band, pan designs, fader height, the Master's read-outs, the pin
  {
    const ui::MixerOpts keep = M->opts;
    const float h0 = M->panelHeight();
    M->opts.value = M->opts.groupBand = M->opts.truePeak = M->opts.target = M->opts.stereo = true;
    M->opts.panKind = 2;
    M->optsChanged();
    settle(0.1);
    ui::MixerStrip* s1 = M->strips()[1];
    check(s1->panRect().height() == 24, "the half dial is taller than the pan box");
    song::Meter q;
    q.l = 0.2f; q.r = 0.6f; q.tp = 1.1f; q.lufsS = -12; q.corr = 0.4f;
    M->metersIn({{S->tracks[1].id, q}, {"@master", q}});
    settle(0.1);
    check(!M->master()->truePeakRect().isEmpty() && !M->master()->targetRect().isEmpty(), "the Master shows its read-outs at the usual height");
    if (!M->master()->truePeakRect().isEmpty()) {
      check(M->master()->truePeak() > 1.05f, "the highest true peak stays");
      SkPoint t = at(M->master(), M->master()->truePeakRect());
      click(t.x(), t.y());
      check(M->master()->truePeak() == 0, "a click resets it");
      M->metersIn({{"@master", q}});
    }
    if (!M->master()->targetRect().isEmpty()) {
      SkPoint t = at(M->master(), M->master()->targetRect());
      click(t.x(), t.y());
      settle(0.1);
      check(app.ui().topLayer() != nullptr, "a click on the target opens the list of targets");
      closeTop();
    }
    shot("mixer-more");
    const double p0 = S->tracks[1].pan;
    SkPoint d = at(s1, s1->panRect());
    drag(d.x(), d.y(), d.x() + 12, d.y());
    check(S->tracks[1].pan > p0 + 0.05, "the half dial turns sideways");
    M->opts.panKind = 3;
    M->optsChanged();
    settle(0.1);
    s1 = M->strips()[1];
    d = at(s1, s1->panRect());
    const double p1 = S->tracks[1].pan;
    drag(d.x(), d.y(), d.x(), d.y() + 30);
    check(S->tracks[1].pan < p1 - 0.1, "the full dial turns up and down");
    shot("mixer-full-dial");
    app.key({true, false, Key::Z, kPrimary}); frame();
    app.key({true, false, Key::Z, kPrimary}); frame();
    check(std::fabs(S->tracks[1].pan - p0) < 1e-9, "undo takes both back");
    M->opts = keep;
    M->opts.faderH = 90;
    M->optsChanged();
    settle(0.1);
    check(M->strips()[1]->faderRect().height() < 92, "a fader height by hand (" + std::to_string(M->strips()[1]->faderRect().height()) + ")");
    M->opts = keep;
    M->optsChanged();
    settle(0.1);
    // a clip flashes the channel red for a moment
    q.l = q.r = 1.2f;
    M->metersIn({{S->tracks[1].id, q}});
    check(M->strips()[1]->flashing(), "a channel that clips flashes red");
    q.l = q.r = 0.3f;
    for (int i = 0; i < 12; ++i) { settle(0.1); M->metersIn({{S->tracks[1].id, q}}); }
    check(!M->strips()[1]->flashing(), "and stops after a moment");
    // the Master scrolls along when it is not kept in view
    M->opts.pinMaster = false;
    M->optsChanged();
    settle(0.2);
    check(M->master() && M->master()->parent() == M->stripsArea(), "not kept in view, the Master stands after the last channel");
    M->scrollStrips(-99999);
    settle(0.1);
    check(M->master()->winRect().right() <= M->winRect().right() + 1, "and scrolls into view");
    shot("mixer-unpinned");
    M->scrollStrips(99999);
    M->opts = keep;
    M->optsChanged();
    settle(0.2);
    check(M->master()->parent() != M->stripsArea(), "kept in view again");
    M->setPanelWidth(420);
    settle(0.2);
    check(M->master()->parent() == M->stripsArea(), "a narrow Mixer lets the Master go");
    M->setPanelWidth(1400);
    settle(0.2);
    check(M->master()->parent() != M->stripsArea() && std::fabs(M->panelHeight() - h0) < 1, "a wide one keeps it again");
  }
  // VCA faders
  {
    ui::View* win = M->openVca();
    settle(0.2);
    check(win && app.ui().hasLayer(win), "the VCA window opens");
    press(findBtn(win, "New VCA"));
    settle(0.2);
    check(S->vcas.size() == 1, "New VCA makes one");
    std::string vid = S->vcas.empty() ? "" : S->vcas[0].id;
    S->setTrackVca(0, vid);
    double base = nodeVol(S->tracks[0].id);
    fm::ObjBuilder b;
    b.set(fm::key("id"), fm::Value::str(vid)); b.set(fm::key("n"), fm::Value::str("Drums VCA"));
    b.set(fm::key("db"), fm::Value::num(-6)); b.set(fm::key("mute"), fm::Value::boolean(false));
    std::vector<fm::Value> L{b.build()};
    S->setVcas(fm::makeArr(std::move(L)));
    double after = nodeVol(S->tracks[0].id);
    check(base > 0 && std::fabs(after / base - std::pow(10, -6 / 20.0)) < 0.01, "a VCA at -6 dB halves its member's level in the scene (" + std::to_string(base) + " -> " + std::to_string(after) + ")");
    closeTop();
    win = M->openVca();
    settle(0.2);
    shot("mixer-vca");
    closeTop();
  }
  // mix snapshots: save, change, recall
  {
    ui::View* win = M->openSnapshots();
    settle(0.2);
    double v0 = S->tracks[2].vol;
    press(findBtn(win, "Save"));
    settle(0.2);
    check(S->value().get("snaps").size() == 1, "Save keeps a snapshot in S.snaps");
    S->setTrackNum(2, "vol", 0.1);
    M->commit(false);
    press(findBtn(app.ui().topLayer(), "Recall"));
    settle(0.2);
    check(std::fabs(S->tracks[2].vol - v0) < 1e-9, "Recall brings the level back (" + std::to_string(S->tracks[2].vol) + ")");
    shot("mixer-snapshots");
    closeTop();
  }
  // routing map: drag a track's box onto the Master
  {
    // two devices that listen: one to a track on the left, one to a track that is gone
    fm::Value fx, was = S->value().get("tracks").at(1).get("fx");
    std::string jerr;
    fm::json::read("[{\"id\":\"scA\",\"type\":\"comp\",\"on\":true,\"p\":{\"sc\":{\"src\":\"" + S->tracks[0].id + "\",\"tap\":\"fx\"}}},{\"id\":\"scB\",\"type\":\"gate\",\"on\":true,\"p\":{\"sc\":{\"src\":\"gone\",\"tap\":\"fx\"}}}]", fx, jerr);
    auto putFx = [&](fm::Value v) {
      std::vector<fm::Value> ts;
      fm::Value T = S->value().get("tracks");
      for (size_t i = 0; i < T.size(); ++i) ts.push_back(i == 1 ? fm::objWith(T.at(i), fm::key("fx"), v) : T.at(i));
      S->setSongKey("tracks", fm::makeArr(std::move(ts)));
    };
    putFx(fx);
    ui::View* win = M->openRouting();
    settle(0.3);
    check(win != nullptr, "the routing map opens");
    shot("mixer-routing");
    ui::View* map = nullptr;
    std::function<void(ui::View*)> fm2 = [&](ui::View* v) { for (auto& k : v->children()) { if (k->frame().width() == 720 && k->frame().height() == 470) map = k.get(); fm2(k.get()); } };
    if (win) fm2(win);
    check(map != nullptr, "the map view is there");
    if (map) {
      auto count = [&] { return std::atoi(map->describe().c_str() + 13); };  // "Routing map, N sidechains"
      const int with = count();
      putFx(fm::makeArr(std::vector<fm::Value>{}));
      map->invalidate();
      settle(0.1);
      check(with == count() + 1, "the map shows which track a device listens to, not a missing one (" + map->describe() + " without it)");
    }
    putFx(was);
    int t = -1;
    for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].bus && !S->tracks[i].grp.empty()) { t = (int)i; break; }
    if (map && t >= 0) {
      SkRect mr = map->winRect();
      // left column: non-bus tracks in order; the Master box at x 600..710, middle height
      int k = 0;
      for (int i = 0; i < t; ++i) if (!S->tracks[i].bus) ++k;
      int nLeft = 0;
      for (auto& tr : S->tracks) if (!tr.bus) ++nLeft;
      float h = std::min(22.f, (470 - 10) / (float)std::max(1, nLeft));
      SkPoint a{mr.left() + 60, mr.top() + 5 + k * h + (h - 3) / 2}, z{mr.left() + 650, mr.top() + 235};
      drag(a.x(), a.y(), z.x(), z.y(), 8);
      check(S->tracks[t].out == "master", "dragging " + S->tracks[t].name + " onto the Master in the map routes it to the Master");
      app.key({true, false, Key::Z, kPrimary});
      frame();
    }
    closeTop();
  }
  // headroom guard: turns the master down while the mix is over its threshold; saved on stop, in the scene's master gain
  {
    M->setGuard(true);
    check(M->guardOn(), "the guard switches on");
    S->setSongKey("hg", fm::objWith(S->value().get("hg"), fm::key("thr"), fm::Value::num(-12)));
    app.key({true, false, Key::Space, 0});
    for (int i = 0; i < 60; ++i) frame();
    check(M->guardDb() < -0.5f, "playing over -12 dB turns the master down (" + std::to_string(M->guardDb()) + " dB)");
    check(M->master()->lufsM() > -40, "the Master shows the loudness (" + std::to_string(M->master()->lufsM()) + " LUFS)");
    shot("mixer-guard-loudness");
    app.key({true, false, Key::Space, 0});
    settle(0.5);
    fm::Value g = S->value().get("hg").get("g");
    check(g.isNum() && g.num() < -0.5, "after the stop the turn-down is in the song (S.hg.g)");
    {  // while the guard is on the Master shows how far it turned down; a click on that puts the Master back
      const SkRect w = M->master()->winRect(), r = M->master()->toolRect(ui::MixerStrip::GuardReset);
      check(!r.isEmpty(), "the Master shows the guard's turn-down while the guard is on");
      click(w.left() + r.centerX(), w.top() + r.centerY());
      settle(0.1);
    }
    check(std::fabs(M->guardDb()) < 1e-6, "a click on it puts the Master back to 0 dB");
    M->setGuard(false);
    settle(0.1);
    check(M->master()->toolRect(ui::MixerStrip::GuardReset).isEmpty(), "and it goes with the guard");
  }
  // Touch (stage 7b): while playing, a held fader writes its automation lane through ArrangeScreen::touchParam
  {
    if (!A->playing()) { app.key({true, false, Key::Space, 0}); settle(0.2); }
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
    M->stripsArea()->scrollOff = {0, 0};
    M->stripsArea()->invalidate();
    settle(0.1);
    ui::MixerStrip* s3 = M->strips()[3];
    const std::string id = "t:" + S->tracks[3].id + ":vol";
    const size_t n0 = M->strips().size();
    SkRect w3 = s3->winRect();
    float cx = w3.left() + s3->faderRect().centerX(), cy = w3.top() + s3->faderRect().bottom() - ui::faderPos(S->tracks[3].vol) * s3->faderRect().height();
    app.pointer({PointerEvent::Move, cx, cy});
    app.pointer({PointerEvent::Down, cx, cy, 0, 1, 0});
    for (int i = 1; i <= 12; ++i) { app.pointer({PointerEvent::Move, cx, cy + i * 3.f, 0, 1, 0}); frame(); frame(); }
    app.pointer({PointerEvent::Up, cx, cy + 36, 0, 1, 0});
    settle(0.2);
    auto it = S->pauto.find(id);
    check(A->playing(), "Touch: still playing");
    check(it != S->pauto.end() && it->second.size() >= 2, "Touch: the Mixer fader writes the volume lane (" + std::to_string(it == S->pauto.end() ? 0 : it->second.size()) + " points)");
    check(M->strips().size() == n0, "Touch: the strips stay while writing");
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
  }
  // the web Mixer's ways of working: click, double-click, drag and right-click on the channels
  {
    if (A->playing()) { app.key({true, false, Key::Space, 0}); settle(0.2); }
    M->stripsArea()->scrollOff = {0, 0};
    settle(0.1);
    auto st = [&](int i) { return M->strips()[(size_t)i]; };
    auto closeMenus = [&] { while (app.ui().topLayer()) { app.key({true, false, Key::Escape, 0}); frame(); } settle(0.05); };
    auto pickItem = [&](const std::string& label) {  // clicks a row of the open menu
      ui::View* top = app.ui().topLayer();
      ui::View* hit = nullptr;
      std::function<void(ui::View*)> walk = [&](ui::View* v) {
        if (v->describe().find(label) != std::string::npos && !v->winRect().isEmpty() && v->children().empty()) hit = v;
        for (auto& k : v->children()) walk(k.get());
      };
      if (top) walk(top);
      if (!hit) return false;
      const SkRect r = hit->winRect();
      click(r.centerX(), r.centerY());
      settle(0.1);
      return true;
    };
    SkPoint p = at(st(2), st(2)->nameRect());
    click(p.x(), p.y());
    check(A->selTrack == 2, "a click on a channel's name selects its track");
    shot("mixer-selected");
    {  // Ilja, 23 Dec 2026: a click moves the selection, only Shift selects several, a click on the only selected channel
       // deselects it, and the Mixer's selection is the arrangement's
      auto name = [&](int i, uint32_t mods = 0) {
        const SkPoint z = at(st(i), st(i)->nameRect());
        app.pointer({PointerEvent::Move, z.x(), z.y()});
        app.pointer({PointerEvent::Down, z.x(), z.y(), 0, 1, mods});
        app.pointer({PointerEvent::Up, z.x(), z.y(), 0, 1, mods});
        settle(0.05);
      };
      check(M->isSelected(2) && !M->isSelected(1) && A->trackShown(2), "the selected channel is the arrangement's selected track");
      name(2);
      check(!M->isSelected(2) && A->noTrackSelected() && !A->trackShown(2) && A->selTrack == 2, "a click on the only selected channel deselects it, in the arrangement too");
      name(2);
      check(M->isSelected(2) && A->trackShown(2), "the next click selects it again");
      name(1);
      check(M->isSelected(1) && !M->isSelected(2) && A->selTrack == 1 && A->trackSel.empty(), "a click on another channel moves the selection there");
      name(2, kPrimary);
      check(M->isSelected(2) && !M->isSelected(1) && A->trackSel.empty(), "Ctrl or Cmd does not add a channel: only Shift does");
      name(1);
      name(2, kShift);
      check(M->isSelected(1) && M->isSelected(2) && A->trackSel.size() == 2 && A->selTrack == 1 && M->linked() == 2 && !M->linkedMark()->hidden(), "Shift and a click adds a channel, and the pill says 2 linked");
      shot("mixer-linked");
      // linked faders: the other one moves by the same dB, and one undo brings both back
      const double v1 = S->tracks[1].vol, v2 = S->tracks[2].vol;
      {
        const SkRect w1 = st(1)->winRect(), fr = st(1)->faderRect();
        const float cx = w1.left() + fr.centerX(), cy = w1.top() + fr.bottom() - ui::faderPos(v1) * fr.height();
        app.pointer({PointerEvent::Move, cx, cy});
        app.pointer({PointerEvent::Down, cx, cy, 0, 1, 0});
        for (int i = 1; i <= 6; ++i) { app.pointer({PointerEvent::Move, cx, cy + 5.f * i, 0, 1, 0}); frame(); }
        check(S->tracks[2].vol == v2 && st(2)->capRect().centerY() > st(2)->faderRect().bottom() - ui::faderPos(v2) * st(2)->faderRect().height() + 3, "while a linked fader is dragged the other one's cap moves too");
        app.pointer({PointerEvent::Up, cx, cy + 30, 0, 1, 0});
        settle(0.1);
      }
      const double k1 = S->tracks[1].vol / v1, k2 = S->tracks[2].vol / v2;
      check(S->tracks[1].vol < v1 - 0.02 && std::fabs(k1 - k2) < 1e-6, "linked faders move by the same dB (" + std::to_string(k1) + " and " + std::to_string(k2) + ")");
      S->undo();
      M->songChanged();
      settle(0.1);
      check(std::fabs(S->tracks[1].vol - v1) < 1e-9 && std::fabs(S->tracks[2].vol - v2) < 1e-9, "one undo brings both faders back");
      {  // pans and sends of linked channels, and Mute / Solo held and moved on over other channels (arrange/many_tracks.cpp)
        auto ptr = [&](PointerEvent::Kind k, SkPoint z, uint32_t mods = 0, int clicks = 1) { app.pointer({k, z.x(), z.y(), 0, clicks, mods}); };
        auto steps = [&] { return S->history().undoSteps().size(); };
        auto undo = [&] { S->undo(); M->songChanged(); settle(0.1); };
        S->setTrackNum(1, "pan", 0.2);
        S->setTrackNum(2, "pan", -0.4);
        M->songChanged();
        settle(0.1);
        size_t n = steps();
        const SkPoint z = at(st(1), st(1)->panRect());
        ptr(PointerEvent::Move, z);
        ptr(PointerEvent::Down, z);
        ptr(PointerEvent::Move, {z.x() + 8, z.y()});
        check(S->tracks[2].pan == -0.4, "a pan in the hand writes nothing yet");
        ptr(PointerEvent::Up, {z.x() + 8, z.y()});
        settle(0.1);
        const double d1 = S->tracks[1].pan - 0.2, d2 = S->tracks[2].pan + 0.4;
        check(d1 > 0.05 && std::fabs(d1 - d2) < 1e-3 && steps() == n + 1, "linked pans move by the same way, one undo step (" + std::to_string(d1) + " and " + std::to_string(d2) + ")");
        undo();
        check(std::fabs(S->tracks[1].pan - 0.2) < 1e-9 && std::fabs(S->tracks[2].pan + 0.4) < 1e-9, "one undo brings both pans back");
        ptr(PointerEvent::Down, z, 0, 2);
        ptr(PointerEvent::Up, z, 0, 2);
        settle(0.1);
        check(S->tracks[1].pan == 0 && S->tracks[2].pan == 0, "a double-click: both in the centre");
        undo();
        // Mute, held and moved on to the next channels, and back
        const bool m1 = S->tracks[1].mute, m2 = S->tracks[2].mute, m3 = S->tracks[3].mute;
        S->setTrackFlag(1, "mute", false); S->setTrackFlag(2, "mute", false); S->setTrackFlag(3, "mute", false);
        n = steps();
        const SkPoint u1 = at(st(1), st(1)->muteRect()), u3 = at(st(3), st(3)->muteRect()), u2 = at(st(2), st(2)->muteRect());
        ptr(PointerEvent::Move, u1);
        ptr(PointerEvent::Down, u1);
        check(S->tracks[1].mute && !S->tracks[2].mute, "Mute in the Mixer works at the press");
        ptr(PointerEvent::Move, u3);
        check(S->tracks[1].mute && S->tracks[2].mute && S->tracks[3].mute && !S->tracks[4].mute, "moved on: the channels it passes are muted too");
        shot("mixer-swipe-mute");
        ptr(PointerEvent::Move, u2);
        ptr(PointerEvent::Up, u2);
        settle(0.1);
        check(S->tracks[2].mute && !S->tracks[3].mute && steps() == n + 1, "moved back over one: it is as it was; one undo step");
        undo();
        const SkPoint s2 = at(st(2), st(2)->soloRect());
        ptr(PointerEvent::Move, s2);
        ptr(PointerEvent::Down, at(st(4), st(4)->soloRect()));
        ptr(PointerEvent::Up, at(st(4), st(4)->soloRect()));
        const bool four = S->tracks[4].solo;
        A->setTrackSel({});
        ptr(PointerEvent::Down, s2, kAlt);
        ptr(PointerEvent::Up, s2, kAlt);
        check(four && S->tracks[2].solo && !S->tracks[4].solo, "Alt and a click on Solo: only this channel");
        ptr(PointerEvent::Down, s2, kAlt);
        ptr(PointerEvent::Up, s2, kAlt);
        check(!S->tracks[2].solo && S->tracks[4].solo, "again: the solo from before");
        A->clearSolos();
        S->setTrackFlag(1, "mute", m1); S->setTrackFlag(2, "mute", m2); S->setTrackFlag(3, "mute", m3);
        A->setTrackSel({S->tracks[1].id, S->tracks[2].id});
        M->songChanged();
        settle(0.1);
      }
      name(2, kShift);
      check(M->isSelected(1) && !M->isSelected(2) && M->linked() == 0 && M->linkedMark()->hidden(), "Shift and a click on a selected one takes it away again");
      A->setTrackSel({S->tracks[1].id, S->tracks[4].id});  // as Cmd and a click on a track header does
      settle(0.05);
      check(M->isSelected(4) && M->isSelected(1) && M->linked() == 2, "tracks selected in the arrangement are the selected channels");
      name(2);
      check(M->isSelected(2) && !M->isSelected(1) && !M->isSelected(4) && A->trackSel.empty(), "a plain click leaves one channel selected");
      // the column: the average is drawn solid and never above the level; the range line follows
      ui::MeterView* mv = st(1)->meterView();
      mv->setAverage(0.7f, 0.2f);
      mv->setLevel(0.5f, 0.6f);
      settle(0.05);
      check(std::fabs(mv->average(0) - 0.5f) < 0.01f && std::fabs(mv->average(1) - 0.2f) < 0.01f, "the column's average stays under the level");
      check(mv->rangeHigh() >= mv->rangeLow() && mv->rangeHigh() > 0.4f, "the column keeps the range of the last moments");
      mv->setAverage(0, 0);
      mv->setLevel(0, 0);
      settle(0.05);
    }
    p = at(st(1), st(1)->fxRect(0));
    click(p.x(), p.y());
    check(A->selTrack == 1 && !app.ui().topLayer(), "a click on an effect selects its track and opens no menu");
    settle(0.1);
    check(M->openTrack() == 1 && M->openSec() == ui::MixerPanel::kSecFx, "and it opens that channel's effects");
    M->openSection(-1, ui::MixerPanel::kSecNone);
    settle(0.7);
    check(M->openTrack() < 0, "closed again");
    app.showDevices(false);
    settle(0.2);
    p = at(st(2), st(2)->fxRect(1));
    click(p.x(), p.y(), 1);
    click(p.x(), p.y(), 2);
    settle(0.4);
    check(A->selTrack == 2 && app.devicesDock() && !app.devicesDock()->hidden(), "a double-click on an effect opens its track's devices");
    check(M->openTrack() < 0, "and leaves no channel opened");
    {  // the Mixer stands over the devices and the transport bar (Ilja, 24 Dec 2026: "the mixer goes over everything")
      auto inMixer = [&](SkPoint q) {
        for (const ui::View* v = app.ui().viewAt(q); v; v = v->parent()) if (v == M) return true;
        return false;
      };
      // made 150 points taller than the room above the devices: it is not fitted back above them
      const SkRect f0 = M->frame();
      const float h0 = f0.height(), body0 = M->panelHeight();
      M->setPlace(f0.left(), f0.top(), 0, body0 + std::max(0.f, app.devicesDock()->winRect().top() - M->winRect().bottom()) + 150);
      settle(0.3);
      SkRect o = M->winRect();
      if (!o.intersect(app.devicesDock()->winRect())) o.setEmpty();
      check(o.height() >= 100, "with the devices open the Mixer keeps its height and stands over them (" + std::to_string((int)o.height()) + " points)");
      check(inMixer({o.centerX(), o.centerY()}) && inMixer({o.left() + 30, o.bottom() - 30}), "where they do, the pointer is on the Mixer");
      // and it is the Mixer that is seen there: its slate ground left of the first channel, not the devices' glass
      const float gx = st(0)->winRect().left() - 3, gy = o.bottom() - 30;
      shot("mixer-over-devices");
      SkPixmap pm;
      surf->peekPixels(&pm);
      const SkColor seen = pm.getColor((int)gx, (int)gy), want = ui::pageC(0xff15171b);
      const int apart = std::abs((int)SkColorGetR(seen) - (int)SkColorGetR(want)) + std::abs((int)SkColorGetG(seen) - (int)SkColorGetG(want)) + std::abs((int)SkColorGetB(seen) - (int)SkColorGetB(want));
      check(o.contains(gx, gy) && apart < 12, "and the Mixer's ground is what shows there (" + std::to_string(apart) + " apart)");
      // a part of it drawn again there (a level moved) gives the same picture as the whole window drawn again
      st(0)->invalidate();
      frame();
      surf->peekPixels(&pm);
      const SkColor part = pm.getColor((int)gx, (int)gy);
      check(part == seen, "a part drawn again there is the same");
      M->height(h0 + 420);  // and down over the transport bar
      settle(0.1);
      SkRect ob = M->winRect();
      const SkRect bar = app.bottomBar() ? app.bottomBar()->winRect() : SkRect::MakeEmpty();
      check(!bar.isEmpty() && ob.intersect(bar) && ob.height() > 8 && inMixer({ob.centerX(), ob.centerY()}), "the Mixer stands over the transport bar too");
      shot("mixer-over-bar");
      M->setPlace(f0.left(), f0.top(), 0, body0);
      settle(0.3);
      check(std::fabs(M->frame().height() - h0) < 1 && std::fabs(M->frame().top() - f0.top()) < 1, "and it is back at its size and place");
    }
    {  // the Mixer among the floating windows: the one touched last is in front (Ilja, 24 Dec 2026: "the mixer goes over
       // everything", but "a VST window, when you grab it, you can put it over the mixer"), and Settings always is
      ui::Window& w = app.ui();
      while (!w.layers().empty()) w.closeLayer(w.layers().back());
      auto openBox = [&](const char* id, SkPoint p) {
        auto b = std::make_unique<ui::Box>(ui::Box::Panel, 10, true);
        b->width(260).height(170).padding(20);
        b->winId = id;
        b->add<ui::Label>("A plug-in's window", 2, ui::Label::Ink);
        return w.openLayer(std::move(b), p, false, false);
      };
      auto on = [&](SkPoint q, const ui::View* what) {
        for (const ui::View* v = w.viewAt(q); v; v = v->parent()) if (v == what) return true;
        return false;
      };
      auto pixels = [&] {
        SkPixmap pm;
        surf->peekPixels(&pm);
        std::vector<uint32_t> px;
        for (int y = 0; y < H; ++y) px.insert(px.end(), pm.addr32(0, y), pm.addr32(0, y) + W);
        return px;
      };
      auto same = [&] {  // what the changed areas drew is what a whole redraw draws (but for single pixels on an area's edge)
        frame();
        const auto part = pixels();
        app.draw(surf->getCanvas(), W, H, 1, now, true);
        const auto whole = pixels();
        int apart = 0;
        for (size_t i = 0; i < part.size(); ++i) apart += part[i] != whole[i];
        return apart < W * H / 1000;
      };
      const SkRect m = M->winRect();
      ui::View* box = openBox("order test", {m.left() + 300, m.bottom() - 90});
      settle(0.3);
      const SkPoint both{m.left() + 320, m.bottom() - 30}, below{m.left() + 320, m.bottom() + 40};
      const SkPoint mixerOnly{st(0)->winRect().left() - 3, m.centerY()};
      check(on(both, box) && on(below, box) && on(mixerOnly, M), "a window opened now stands in front of the Mixer");
      shot("order-window-front");
      click(mixerOnly.x(), mixerOnly.y());
      check(on(both, M) && on(below, box) && w.behindOver(box), "a press on the Mixer brings it in front of the window, which stays open");
      check(same(), "and it is drawn that way");
      shot("order-mixer-front");
      app.key({true, false, Key::Escape, 0});
      check(w.hasLayer(box), "Escape does not close the window behind it");
      if (M->hidden()) { A->toggleMixer(); settle(0.2); }
      settle(0.2);
      {  // something moves in the window where the Mixer hides it: nothing is painted
        const uint64_t d0 = w.stats().framesDrawn;
        const SkRect r = box->winRect();
        box->outset = 0;
        box->invalidate(SkRect::MakeXYWH(both.x() - r.left(), both.y() - r.top() - 10, 20, 10));
        frame();
        check(w.stats().framesDrawn == d0, "a change in the hidden part of the window paints nothing");
      }
      app.pointer({PointerEvent::Move, both.x(), both.y()});  // its edge under the Mixer is no place to take it by
      std::vector<std::pair<bool, bool>> was;  // the drag lands on the Mixer, where it may meet a Mute or Solo button
      for (auto& t : S->tracks) was.push_back({t.mute, t.solo});
      drag(m.left() + 298, both.y(), m.left() + 258, both.y() - 20, 4);
      check(std::fabs(box->winRect().left() - m.left() - 300) < 1, "its edge cannot be taken through the Mixer");
      for (size_t i = 0; i < S->tracks.size() && i < was.size(); ++i) {  // the checks after this one expect the mix as it was
        if (S->tracks[i].mute != was[i].first) A->toggleTrack((int)i, "mute");
        if (S->tracks[i].solo != was[i].second) A->toggleTrack((int)i, "solo");
      }
      drag(below.x(), below.y(), below.x() + 30, below.y() - 10, 4);
      settle(0.1);
      check(on({both.x() + 30, both.y()}, box) && !w.behindOver(box) && std::fabs(box->winRect().left() - m.left() - 330) < 1.5f, "grabbed where it is seen, it comes in front of the Mixer and moves");
      check(same(), "drawn that way too");
      // two windows: they keep their own order behind it, and only the grabbed one comes back
      ui::View* two = openBox("order test 2", {m.left() + 400, m.bottom() - 70});
      settle(0.2);
      click(mixerOnly.x(), mixerOnly.y());
      check(w.behindOver(box) && w.behindOver(two) && w.layers().back() == two, "two windows go behind it in their order");
      click(m.left() + 345, m.bottom() + 40);
      check(!w.behindOver(box) && w.behindOver(two) && w.layers().back() == box, "the grabbed one alone comes back in front");
      check(same(), "with the Mixer between two windows a part drawn again is the same");
      shot("order-between");
      check(w.bringBack(two) && !w.behindOver(two) && !w.bringBack(two), "a window asked for again comes in front");
      // closed and opened again, the Mixer is in front; while it is closed the windows are as they were
      A->toggleMixer();
      settle(0.3);
      check(M->hidden() && on({m.left() + 420, m.bottom() - 30}, two) && !w.behindOver(two), "without the Mixer the windows are there");
      A->toggleMixer();
      settle(0.3);
      check(!M->hidden() && on({m.left() + 420, m.bottom() - 30}, M) && w.behindOver(two) && w.behindOver(box), "opened again, the Mixer is in front");
      w.closeLayer(two);
      w.closeLayer(box);
      settle(0.1);
      // Settings, moved aside so that it floats, stays in front of the Mixer
      app.frame().cmds.run("app.settings");
      settle(0.3);
      ui::View* se = w.topLayer();
      const SkRect s1 = se->winRect();
      drag(s1.left() + 5, s1.top() + 5, s1.left() + 65, s1.top() + 45, 4);
      settle(0.1);
      const SkRect s2 = se->winRect();
      check(w.hasLayer(se) && !w.dialogOpen(), "Settings floats once it is moved");
      SkPoint free = mixerOnly;
      if (s2.contains(free.x(), free.y())) free = {m.right() - 8, m.centerY()};
      click(free.x(), free.y());
      const SkPoint in{std::clamp(m.centerX(), s2.left() + 20, s2.right() - 20), std::clamp(m.centerY(), s2.top() + 20, s2.bottom() - 20)};
      check(!s2.contains(free.x(), free.y()) && m.contains(in.x(), in.y()) && on(in, se) && !w.behindOver(se), "a press on the Mixer leaves Settings in front of it");
      shot("order-settings");
      w.closeLayer(se);
      w.places.erase("settings");
      settle(0.2);
    }
    p = at(st(2), st(2)->fxRect(1));

    // drag an effect to another channel, then copy one with Alt
    const size_t a0 = S->tracks[2].fx.size(), b0 = S->tracks[1].fx.size();
    const std::string moved = S->tracks[2].fx[1].id;
    SkPoint q = at(st(1), st(1)->fxRect(0));
    q.fY -= 7;
    app.pointer({PointerEvent::Move, p.x(), p.y()});
    app.pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    for (int i = 1; i <= 8; ++i) { app.pointer({PointerEvent::Move, p.x() + (q.x() - p.x()) * i / 8, p.y() + (q.y() - p.y()) * i / 8, 0, 1, 0}); frame(); }
    check(M->fxDragging(), "dragging an effect shows where it lands");
    shot("mixer-effect-drag");
    app.pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
    settle(0.2);
    check(S->tracks[2].fx.size() == a0 - 1 && S->tracks[1].fx.size() == b0 + 1 && S->tracks[1].fx[0].id == moved, "it moves to the other channel, in front of the first effect");
    S->undo();
    M->songChanged();
    settle(0.1);
    check(S->tracks[2].fx.size() == a0 && S->tracks[1].fx.size() == b0, "one undo brings it back");
    app.pointer({PointerEvent::Move, p.x(), p.y()});
    app.pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, kAlt});
    for (int i = 1; i <= 8; ++i) app.pointer({PointerEvent::Move, p.x() + (q.x() - p.x()) * i / 8, p.y() + (q.y() - p.y()) * i / 8, 0, 1, kAlt});
    app.pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, kAlt});
    settle(0.2);
    check(S->tracks[2].fx.size() == a0 && S->tracks[1].fx.size() == b0 + 1 && S->tracks[1].fx[0].id != moved && S->tracks[1].fx[0].type == S->tracks[2].fx[1].type, "Alt and drag copies it, with an id of its own");
    S->undo();
    M->songChanged();
    settle(0.1);

    // the menus
    p = at(st(2), st(2)->fxRect(1));
    click(p.x(), p.y(), 1, 1);
    check(pickItem("Copy device"), "the effect's menu has Copy device");
    closeMenus();
    p = at(st(1), st(1)->fxRect(0));
    click(p.x(), p.y(), 1, 1);
    check(pickItem("Paste after this") && S->tracks[1].fx.size() == b0 + 1 && S->tracks[1].fx[1].type == S->tracks[2].fx[1].type, "Paste after this puts it behind the effect");
    closeMenus();
    click(p.x(), p.y(), 1, 1);
    check(pickItem("Duplicate") && S->tracks[1].fx.size() == b0 + 2 && S->tracks[1].fx[1].type == S->tracks[1].fx[0].type, "Duplicate");
    closeMenus();
    S->undo(); S->undo();
    M->songChanged();
    settle(0.1);
    check(S->tracks[1].fx.size() == b0, "undo takes both away");
    p = at(st(2), st(2)->nameRect());
    click(p.x(), p.y(), 1, 1);
    check(app.ui().topLayer() && A->selTrack == 2, "a right-click on a channel opens the track's menu");
    shot("mixer-track-menu");
    closeMenus();

    // the output: tracks too, no loops, a new group, a new return with a send
    p = at(st(2), st(2)->outRect());
    click(p.x(), p.y());
    shot("mixer-output-menu");
    const size_t n0 = S->tracks.size();
    check(pickItem("New reverb return"), "the output menu makes a new reverb return");
    settle(0.2);
    check(S->tracks.size() == n0 + 1 && S->tracks.back().kind == "return" && S->tracks.back().fx.size() == 1 && S->tracks[2].sends.size() >= 1, "it is there, with its effect, and the track sends to it");
    app.showDevices(false);
    settle(0.2);
    M->setPanelHeight(600);
    settle(0.1);
    check(M->strips().size() == S->tracks.size() && st(2)->sendRect(0).height() > 0 && st(2)->sendRect(0).width() > 10, "the Mixer shows it, with the send on the channel");
    shot("mixer-new-return");
    {  // a send of one of several selected channels: the others go along by the same way, and one without that send gets it
      const std::string rid = S->tracks.back().id;
      auto lv = [&](int i) { return ui::strip::sendLevel(S->tracks[i], rid); };
      A->setTrackSel({S->tracks[1].id, S->tracks[2].id, S->tracks[3].id});
      S->setSend(2, rid, 0.3);
      S->setSend(1, rid, 0.1);
      M->commit(true);
      settle(0.1);
      const size_t n = S->history().undoSteps().size();
      const std::vector<int> rets = ui::strip::returnsFor(S, 2);
      const SkRect w = st(2)->winRect(), bar = st(2)->sendRect(int(std::find(rets.begin(), rets.end(), (int)S->tracks.size() - 1) - rets.begin()));
      const float x = w.left() + bar.left() + bar.width() * 0.45f, y = w.top() + bar.centerY();
      app.pointer({PointerEvent::Move, x, y});
      app.pointer({PointerEvent::Down, x, y, 0, 1, 0});
      app.pointer({PointerEvent::Move, x + 4, y, 0, 1, 0});
      check(lv(1) == 0.1 && lv(3) == 0, "a send in the hand writes nothing yet");
      shot("mixer-linked-sends");
      app.pointer({PointerEvent::Up, x + 4, y, 0, 1, 0});
      settle(0.1);
      const double d = lv(2) - 0.3;
      check(d > 0.05 && std::fabs(lv(1) - 0.1 - d) < 1e-3 && std::fabs(lv(3) - d) < 1e-3 && S->history().undoSteps().size() == n + 1,
            "linked sends move by the same way, one undo step (" + std::to_string(lv(1)) + ", " + std::to_string(lv(2)) + ", " + std::to_string(lv(3)) + ")");
      S->undo();
      M->songChanged();
      settle(0.1);
      check(lv(2) == 0.3 && lv(1) == 0.1 && lv(3) == 0, "one undo brings all three back");
      S->undo();
      S->undo();
      A->setTrackSel({});
      M->songChanged();
      settle(0.1);
    }
    {  // Throw: hold it on the return, the selected track sends into it
      const int rt = (int)S->tracks.size() - 1;
      const std::string rid = S->tracks[(size_t)rt].id, pid = "t:" + S->tracks[1].id + ":sd-" + rid;
      auto level = [&] { for (auto& [k, v] : S->tracks[1].sends) if (k == rid) return v; return 0.0; };
      auto lane = [&] { auto it = S->pauto.find(pid); return it == S->pauto.end() ? std::vector<song::Pt>() : it->second; };
      M->scrollStrips(-1e5f);
      settle(0.3);
      check(!st(rt)->throwRect().isEmpty() && st(1)->throwRect().isEmpty(), "a return has a Throw button, a track has none");
      auto hold = [&](bool down) { SkPoint q = at(st(rt), st(rt)->throwRect()); app.pointer({down ? PointerEvent::Down : PointerEvent::Up, q.x(), q.y(), 0, 1, 0}); frame(); };
      A->selectTrack(1);
      M->scrollStrips(-1e5f);
      settle(0.3);
      const double was = level();
      hold(true);
      check(std::fabs(level() - 0.8) < 1e-6 && A->throwing() == rid, "held: the selected track sends into it at 80 %");
      shot("mixer-throw");
      hold(false);
      check(level() == was && lane().empty() && A->throwing().empty(), "let go: as before, and nothing written while stopped");
      A->play(4);
      settle(0.5);
      hold(true);
      settle(1.0);
      hold(false);
      auto pts = lane();
      check(pts.size() == 4 && pts[0].v == was && std::fabs(pts[1].v - 0.8) < 1e-6 && std::fabs(pts[2].v - 0.8) < 1e-6 && pts[3].v == was && pts[2].b - pts[1].b > 1 && level() == was,
            "while the song plays it is written on the send lane: up, held, down (" + std::to_string(pts.size()) + " points)");
      const auto L = S->value().get("tracks").at(1).get("lanes");
      bool shown = false;
      for (size_t i = 0; i < L.size(); ++i) shown |= L.at(i).str() == "p:" + pid;
      check(shown, "the lane is shown on the track");
      settle(0.5);
      hold(true);
      settle(0.5);
      hold(false);
      check(lane().size() == 8 && lane()[1].v == pts[1].v && lane()[1].b == pts[1].b, "a second throw joins the first (" + std::to_string(lane().size()) + " points)");
      S->undo(); A->edited(true); settle(0.1);
      check(lane().size() == 4 && level() == was, "one Undo takes the second one back");
      S->undo(); A->edited(true); settle(0.1);
      check(lane().empty() && level() == was, "one more takes the first one");
      A->stop();
      SkPoint q = at(st(rt), st(rt)->throwRect());
      click(q.x(), q.y(), 1, 1);
      shot("mixer-throw-menu");
      check(pickItem("50 %") && A->throwLevel == 0.5, "right-click: the level");
      A->throwLevel = 0.8;
      S->undo(); A->edited(true);  // the first throw's own step
      settle(0.2);
      M->scrollStrips(1e5f);
      settle(0.2);
    }
    M->setPanelHeight(420);
    const std::string ret = S->tracks.back().id;
    S->removeSend(2, ret);
    bool still = false;
    for (auto& [k, v] : S->tracks[2].sends) still |= k == ret;
    check(!still, "Remove send");
    S->undo(); S->undo();
    A->edited(true);
    settle(0.2);
    check(S->tracks.size() == n0, "undo takes the return away");
    S->setOut(1, S->tracks[2].id);
    check(S->outLoops(2, S->tracks[1].id) && !S->outLoops(1, S->tracks[2].id), "an output that would make a loop is seen");
    S->undo();
    check(S->groupTrack(2) && S->tracks[2].kind == "group" && S->tracks[3].grp == S->tracks[2].id, "Put in a new group");
    S->undo();
    A->edited(true);
    settle(0.2);

    // fold a group from its channel, record arm, and the row follows a drag on empty space
    p = at(st(0), st(0)->foldRect());
    const bool was = S->tracks[0].fold;
    click(p.x(), p.y());
    settle(0.2);
    check(S->tracks[0].fold != was && st(1)->hidden() == !was, "the triangle on a group's channel folds it");
    shot("mixer-folded");
    p = at(st(0), st(0)->foldRect());
    click(p.x(), p.y());
    settle(0.2);
    check(S->tracks[0].fold == was && !st(1)->hidden(), "and opens it again");
    {  // A and B on the pill: the mix you leave keeps its settings; they are lit buttons that keep their size
      auto press = [&](int k) {
        const SkRect z = M->mixButton(k)->winRect();
        click(z.centerX(), z.centerY());
        settle(0.1);
      };
      check(M->mixButton(0) && M->mixButton(1) && !M->mixButton(0)->winRect().isEmpty(), "A and B are on the Mixer's pill");
      const SkRect a0 = M->mixButton(0)->winRect(), b0 = M->mixButton(1)->winRect();
      const double v0 = S->tracks[1].vol;
      press(1);
      S->setTrackNum(1, "vol", v0 / 2);
      M->commit(false);
      press(0);
      check(M->mixAB() == 0 && std::fabs(S->tracks[1].vol - v0) < 1e-6, "Mix A comes back as it was");
      press(1);
      check(M->mixAB() == 1 && std::fabs(S->tracks[1].vol - v0 / 2) < 1e-6, "and Mix B keeps its own");
      check(M->mixButton(0)->winRect() == a0 && M->mixButton(1)->winRect() == b0, "A and B are the same size lit and unlit");
      shot("mixer-ab");
      press(0);
    }
    {  // the fader designs: right-click a fader, 22 of them, the levels stay beside or behind the cap
      const SkRect f0 = st(1)->faderRect();
      const double g0 = S->tracks[1].vol;
      auto items = M->faderItems();
      check(items.size() == 37 && items[0].checked && items[0].label == "Column" && items[1].label == "Cap" && items[14].label == "Classic" && items[36].label == "Colour bars",
            "37 fader designs: Column and its flat versions first, then the older ones; Column in use");
      bool inside = true;
      for (int n = 1; n <= (int)items.size(); ++n) {
        M->faderItems()[n - 1].run();
        for (int k : {4, 5}) st(k)->meterView()->setLevel(0.93f, 0.6f);
        settle(0.05);
        const SkRect cap = st(1)->capRect(), lv = st(1)->meterView()->frame();
        const bool ok = M->opts.fader == ui::faderAt(n - 1) && cap.left() >= 0 && lv.right() <= st(1)->stripW() && lv.width() > 5;
        if (!ok) std::printf("  design %d %s: cap %.1f to %.1f, level %.1f to %.1f\n", n, items[(size_t)n - 1].label.c_str(), cap.left(), cap.right(), lv.left(), lv.right());
        inside = inside && ok;
        shot("fader-" + std::to_string(n));
      }
      check(inside, "every design fits the channel");
      M->faderItems()[0].run();
      settle(0.05);
      check(st(1)->faderRect() == f0 && S->tracks[1].vol == g0, "Column again: as before");
      SkPoint q = at(st(1), st(1)->faderRect());
      click(q.x(), q.y(), 1, 1);
      settle(0.2);
      check(app.ui().topLayer() != nullptr, "right-click a fader opens the designs");
      shot("fader-menu");
      app.ui().closeLayersAbove(nullptr);
      settle(0.1);
    }
    check(!st(1)->armRect().isEmpty() && st(0)->armRect().isEmpty(), "tracks have a record button, groups have none");
    p = at(st(1), st(1)->armRect());
    click(p.x(), p.y());
    check(A->armed(S->tracks[1].id), "it arms the track");
    click(p.x(), p.y());
    check(!A->armed(S->tracks[1].id), "and disarms it");
    p = at(st(4), st(4)->nameRect());
    drag(p.x(), p.y(), p.x() - 160, p.y());
    check(M->stripsArea()->scrollOff.x() < -140, "dragging a channel's empty part scrolls the row");
    M->stripsArea()->scrollOff = {0, 0};
    settle(0.1);
    if (!M->master()->toolRect(ui::MixerStrip::Mono).isEmpty()) {
      p = at(M->master(), M->master()->toolRect(ui::MixerStrip::Mono));
      click(p.x(), p.y());
      const bool m1 = M->checkOn(ui::MixerStrip::Mono);
      p = at(M->master(), M->master()->toolRect(ui::MixerStrip::Swap));
      click(p.x(), p.y());
      check(m1 && !M->checkOn(ui::MixerStrip::Mono) && M->checkOn(ui::MixerStrip::Swap), "Mono and L/R on the Master, one at a time");
      p = at(M->master(), M->master()->toolRect(ui::MixerStrip::Dim));
      click(p.x(), p.y());
      check(M->checkOn(ui::MixerStrip::Dim), "Dim");
      shot("mixer-master-checks");
      click(p.x(), p.y());
      M->toggleCheck(ui::MixerStrip::Swap);
    } else check(false, "Mono, Dim and L/R fit on the Master");
  }
  // the pictures move on after everything that hides and shows them again
  {
    const ui::MixerOpts keep = M->opts;
    if (!A->playing()) app.key({true, false, Key::Space, 0});
    settle(0.4);
    auto moves = [&](int pic) {
      ui::MixerStrip* s = M->strips()[1];
      auto drawn = [&] { return pic == ui::MixerOpts::kWave || pic == ui::MixerOpts::kSgram ? s->historyView()->frames : s->picView()->frames; };
      const int n = drawn();
      // (Punch stands rightly while the simulated song is at the top of its slow swell: held hit, settled body. It gets a
      // second and a half, longer than that; one that is stuck draws nothing in that time either.)
      const int looks = pic == ui::MixerOpts::kPunch ? 45 : 30;
      for (int i = 0; i < looks; ++i) {
        song::Meter q;
        q.l = q.r = 0.3f + 0.01f * (i % 20);
        q.rms = q.l * 0.7f;
        for (int f = 0; f < 256; ++f) { q.scope.push_back((int8_t)std::lround(std::sin(f * (0.05 + 0.01 * (i % 7))) * 127)); q.scope.push_back((int8_t)std::lround(std::sin(f * 0.11 + i) * 100)); }
        M->metersIn({{S->tracks[1].id, q}});
        settle(1 / 30.0);
      }
      return drawn() - n > (pic == ui::MixerOpts::kRide ? 2 : 8);  // (Ride adds a point five times a second)
    };
    for (int pic : ui::MixerOpts::kPicOrder) {
      if (pic == ui::MixerOpts::kEq) continue;  // it stands still
      M->opts.pic = pic;
      M->optsChanged();
      settle(0.1);
      const bool before = moves(pic);
      M->opts.meters = true;
      M->optsChanged();
      settle(0.2);
      M->opts.meters = false;
      M->optsChanged();
      settle(0.1);
      const bool meters = moves(pic);
      M->opts.picture = false;
      M->optsChanged();
      settle(0.2);
      M->opts.picture = true;
      M->optsChanged();
      settle(0.1);
      const bool shown = moves(pic);
      M->opts.pic = pic == ui::MixerOpts::kWave ? ui::MixerOpts::kSpec : ui::MixerOpts::kWave;
      M->optsChanged();
      settle(0.2);
      M->opts.pic = pic;
      M->optsChanged();
      settle(0.1);
      const bool other = moves(pic);
      M->open(false);
      settle(0.2);
      M->open(true);
      settle(0.2);
      const bool opened = moves(pic);
      check(before && meters && shown && other && opened, std::string("picture ") + ui::MixerPanel::picName(pic) + " moves on after Level meters, Picture off, another picture and closing (" +
            std::to_string(before) + std::to_string(meters) + std::to_string(shown) + std::to_string(other) + std::to_string(opened) + ")");
    }
    M->opts = keep;
    M->optsChanged();
    app.key({true, false, Key::Space, 0});
    settle(0.5);
  }
  // part 3 of the new Mixer: A and B, the compare bar, Ref, the history, notes, Clash marks, opened channels
  {
    mixerCompareChecks(rig);
    mixerSignChecks(rig);  // part 4: the live effect signs
    mixerImpactChecks(rig);  // the performance impact of the channels
    mixerOpenChecks(rig);  // an opened channel with more effects than fit
    mixerFocusChecks(rig);  // part 6: the views on the pill, the Focus view
    mixerStageChecks(rig);  // part 7: the Stage view
    mixerNarrowChecks(rig, false);  // few channels, narrow, other interface sizes; the handle above the cables
  }
  // the window is as wide as its channels: no empty space between the last one and the Master, whatever changes
  {
    auto lastRight = [&] {
      float x = 0;
      for (ui::MixerStrip* s : M->strips()) if (!s->hidden()) x = std::max(x, s->winRect().right());
      return x;
    };
    auto gap = [&] { return M->master()->winRect().left() - lastRight(); };
    auto snug = [&] { return gap() < 18 && M->winRect().right() - M->master()->winRect().right() < 16; };
    auto say = [&] { return " (" + std::to_string((int)M->strips().size()) + " channels, " + std::to_string(M->winRect().width()) + " wide, gap " + std::to_string(gap()) + ")"; };
    auto remove = [&](size_t left) {
      while (S->tracks.size() > left && S->deleteTrack((int)S->tracks.size() - 1)) {}
      A->edited(true);
      settle(0.2);
    };
    M->setPlace(10, 86, 0, 420);
    settle(0.2);
    M->scrollStrips(-99999);
    settle(0.1);
    check(snug(), "scrolled to the end, the last channel stands at the Master" + say());
    remove(9);
    check(snug() && M->stripsArea()->scrollOff.x() == 0 && M->winRect().width() < W - 100, "tracks removed: the Mixer gets narrower" + say());
    shot("mixer-fit-9");
    const float w9 = M->winRect().width();
    SkRect rg = M->rightGrip().makeOffset(M->winRect().left(), M->winRect().top());
    drag(rg.centerX(), rg.centerY(), rg.centerX() + 250, rg.centerY());
    settle(0.1);
    check(std::fabs(M->winRect().width() - w9) < 0.5f && snug(), "its edge cannot be dragged past the channels" + say());
    drag(rg.centerX(), rg.centerY(), rg.centerX() - 200, rg.centerY());
    settle(0.1);
    check(std::fabs(M->winRect().width() - (w9 - 200)) < 1.5f, "narrower still works, then the channels scroll" + say());
    rg = M->rightGrip().makeOffset(M->winRect().left(), M->winRect().top());
    drag(rg.centerX(), rg.centerY(), rg.centerX() + 400, rg.centerY());
    settle(0.1);
    check(M->savedWidth() == 0 && snug(), "and dragged open again it follows the channels" + say());
    M->setPlace(10, 86, 1980, 420);
    settle(0.2);
    check(std::fabs(M->winRect().width() - w9) < 0.5f && snug(), "a wider size kept from before: no empty space" + say());
    M->open(false);
    settle(0.1);
    M->open(true);
    settle(0.2);
    check(std::fabs(M->winRect().width() - w9) < 0.5f && snug(), "opened again: the same" + say());
    M->setPlace(10, 86, 0, 420);
    settle(0.2);
    int k = 0;
    while (k + 1 < (int)M->strips().size() && (M->strips()[k]->hidden() || S->tracks[k].depth > 0 || S->tracks[k].kind == "group")) ++k;
    ui::MixerStrip* s = M->strips()[k];
    SkPoint g{s->winRect().right() - 2, s->winRect().centerY()};
    if (S->tracks[k].depth > 0 || S->tracks[k].kind == "group")  // every channel is in a group: the edge of the last one
      g.fX = M->stripsArea()->winRect().left() + M->stripsArea()->scrollOff.x() + M->groupBox((int)M->groupRuns().size() - 1).right();
    drag(g.x(), g.y(), g.x() + 60, g.y());
    settle(0.1);
    check(std::fabs(M->winRect().width() - (w9 + 60)) < 1.5f && snug(), "a wider channel makes the Mixer wider" + say());
    for (int i = 0; i < (int)S->tracks.size(); ++i) S->setMixerWidth(i, 0);
    M->optsChanged();
    M->opts.stripW = 64;
    M->optsChanged();
    settle(0.1);
    check(M->winRect().width() < w9 - 50 && snug(), "Narrow channels: narrower" + say());
    M->opts.compact = true;
    M->optsChanged();
    settle(0.1);
    check(snug(), "Compact" + say());
    M->opts.compact = false;
    M->opts.pinMaster = false;
    M->optsChanged();
    settle(0.2);
    check(snug(), "the Master not kept in view" + say());
    M->opts.pinMaster = true;
    M->opts.stripW = ui::MixerOpts{}.stripW;
    M->optsChanged();
    settle(0.2);
    check(std::fabs(M->winRect().width() - w9) < 0.5f, "back to the width of nine channels" + say());
    for (int i = 0; i < (int)S->tracks.size(); ++i)
      if (S->tracks[i].kind == "group" && i + 1 < (int)S->tracks.size() && S->tracks[i + 1].depth > 0) {
        const bool was = S->tracks[i].fold;
        S->setFold(i, true);
        A->edited(false);
        settle(0.2);
        check(snug() && M->winRect().width() <= w9, "a folded group: narrower" + say());
        S->setFold(i, was);
        A->edited(false);
        settle(0.2);
        break;
      }
    remove(2);
    check(snug() && M->tabRect().left() >= -0.5f, "two channels: no empty space, and the tab fits" + say());
    shot("mixer-fit-2");
    remove(1);
    check(snug() && M->tabRect().left() >= -0.5f, "one channel" + say());
    shot("mixer-fit-1");
    while (S->undo()) if (S->tracks.size() >= 9) break;
    A->edited(true);
    settle(0.2);
    check(snug(), "tracks back: wider again" + say());
  }
  // Shift+M (the page's key) opens and closes the Mixer too
  app.key({true, false, Key::M, kShift});
  frame();
  check(M->hidden(), "Shift+M closes the Mixer");
  app.key({true, false, Key::M, kShift});
  settle(0.2);
  check(!M->hidden(), "Shift+M opens it again");
  {  // the x on the pill closes it too, and the Mixer button at the bottom goes out (hands-on test of 1.845: it stayed lit)
    // (no RTTI here: the button is the lowest view named "Mixer" outside the Mixer itself)
    ui::Button* mb = nullptr;
    std::function<void(ui::View*)> button = [&](ui::View* v) {
      for (auto& k : v->children()) {
        if (k.get() == M || k->hidden()) continue;
        if (k->describe() == "Mixer" && (!mb || k->winRect().top() > mb->winRect().top())) mb = static_cast<ui::Button*>(k.get());
        button(k.get());
      }
    };
    std::function<ui::View*(ui::View*)> shut = [&](ui::View* v) -> ui::View* {
      for (auto& k : v->children()) {
        if (k->hidden()) continue;
        if (k->describe() == "Close") return k.get();
        if (ui::View* r = shut(k.get())) return r;
      }
      return nullptr;
    };
    button(app.ui().root());
    ui::View* x = shut(M);
    check(mb && mb->on() && x, "the Mixer button at the bottom is lit while the Mixer is open, and the pill has its x");
    if (x) click(x->winRect().centerX(), x->winRect().centerY());
    settle(0.2);
    check(M->hidden() && mb && !mb->on(), "the x on the Mixer's pill closes it and the Mixer button goes out");
    app.key({true, false, Key::M, kShift});
    settle(0.2);
    check(!M->hidden() && mb && mb->on(), "and both come back");
  }

  // close
  app.key({true, false, Key::M, kPrimary | kAlt});
  settle(0.2);
  // task WLP: the Map's stereo picture and spectrum keep the frames coming while the song plays and the Map shows
  const bool mapPics = A->playing() && A->mapPanel() && !A->mapPanel()->hidden();
  check(M->hidden() && A->engine().scopesOn == mapPics, "Cmd/Ctrl+Alt+M closes the Mixer, the stereo pictures stop (unless the Map shows them)");
  if (mapPics) {
    A->toggleMap();
    settle(0.2);
    check(!A->engine().scopesOn, "with the Map hidden the stereo pictures stop");
    A->toggleMap();
  }

  char js[1024];
  std::snprintf(js, sizeof js,
                "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"tracks\":%d,\"fullRedrawMs\":%.2f,\"playFrameMsMedian\":%.3f,\"playFrameMs95\":%.3f,"
                "\"playDirtyShareMedian\":%.4f,\"faderDragFrameMs\":%.3f,\"widthDragFrameMs\":%.3f,\"resizeFrameMs\":%.3f,\"backend\":\"CPU raster\"}\n",
                gFails, W, H, (int)S->tracks.size(), msFull, msPlayMed, msPlay95, shareMed, msDrag, msWidth, msResize);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
