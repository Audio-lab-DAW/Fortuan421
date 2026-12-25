// Fortuan Native (task NUI stage 6): headless checks of the arrangement with the test clock (no sound).
//   fortuan_native_arrange_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs + summary.json in DIR)
// Opens Fractals (tools/test-songs/Fractals_remake.audiolab), draws it, plays, follows, zooms, scrolls, mutes, and
// measures the UI milliseconds per frame and the share of the window each playing frame redraws.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "core/ui/win_tab.h"
#include "core/app_core.h"
#include "json.h"
#include "arrange/shapes_window.h"
#include "arrange/auto_editor.h"
#include "arrange/measure.h"
#include "arrange/frame_bars.h"
#include "arrange/map_wave.h"
#include "arrange/warp_bar.h"
#include "frame/controls.h"
#include "song/shape.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "devices/dock.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"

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
  bool awake = false;
  void keepAwake(bool on) override { awake = on; }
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

static float gScale = 1;

int main(int argc, char** argv) {
  std::string out = "arrange-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
    else if (a == "--scale") gScale = std::atof(argv[i + 1]);  // 2 = retina pictures (some pixel checks assume 1)
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  TestHost host;
  host.dir = out + "/state";
  int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(int(W * gScale), int(H * gScale), SkColorSpace::MakeSRGB()));
  double now = 0;
  using clk = std::chrono::steady_clock;
  std::vector<double> playMs, playShare;
  bool recording = false;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now);
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({ms, -1, dt * 1000});
    if (recording) { playMs.push_back(ms); playShare.push_back(app.ui().stats().dirtyShare); }
    return true;
  };
  auto resize = [&](int w, int h) {
    W = w; H = h;
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(int(W * gScale), int(H * gScale), SkColorSpace::MakeSRGB()));
    app.resized();
  };
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto fullMs = [&](int n) {
    double best = 1e9;
    for (int i = 0; i < n; ++i) {
      auto t0 = clk::now();
      app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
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
  {  // feature audit "Information in the picture": loop band, solo lamp, clip marks
    auto px = [&](float x, float y) { SkPixmap pm; surf->peekPixels(&pm); return pm.getColor((int)x, (int)y); };
    auto lum = [](SkColor c) { return (int)(SkColorGetR(c) + SkColorGetG(c) + SkColorGetB(c)); };
    const bool on0 = S->loopOn;
    const double a0 = S->loopA, b0 = S->loopB;
    S->setLoop(false, 8, 24);
    A->timeline()->invalidate();
    settle(0.2);
    const SkRect tr = A->timeline()->winRect();
    auto ground = [&] {
      std::vector<SkColor> v;
      for (double b : {4.3, 15.3, 27.3}) v.push_back(px(tr.left() + A->timeline()->xOf(b), tr.top() + 110));
      return v;
    };
    const auto bare = ground();
    S->setLoop(true, 8, 24);
    A->timeline()->invalidate();
    A->ruler()->invalidate();
    settle(0.2);
    const float y = tr.top() + 110;  // inside the first tracks, before their first clip
    check(ground() == bare, "no shade over the tracks: in the loop and beside it they look as without one");
    {  // Ilja's pick, 25 Dec 2026: a soft yellow band that fills, grey while it is off
      const SkRect rw = A->ruler()->winRect();
      const float lx = rw.left() + A->timeline()->xOf(15.3), ly = rw.top() + 4;
      SkColor k = px(lx, ly);
      auto warm = [](SkColor q) { return (int)SkColorGetR(q) - (int)SkColorGetB(q); };
      check(warm(k) > 20 && SkColorGetR(k) < 130, "the loop on the ruler is a soft yellow band (" + std::to_string(warm(k)) + ")");
      {  // the hairlines at its ends, behind the clips
        int seen = 0;
        for (double e : {8.0, 24.0}) {
          int best = 0;
          for (int dx = -2; dx <= 2; ++dx) best = std::max(best, warm(px(tr.left() + A->timeline()->xOf(e) + dx, y)));
          seen += best > 60;
        }
        check(seen == 2, "a hairline in the loop's colour at each end");
      }
      {  // what has been played of it fills up, the numbers on it stay light
        A->locate(21);
        settle(0.4);
        const SkColor done = px(rw.left() + A->timeline()->xOf(14.3), ly), todo = px(rw.left() + A->timeline()->xOf(22.6), ly);
        check(warm(done) > warm(todo) + 40, "the band is filled up to the playhead (" + std::to_string(warm(done)) + " / " + std::to_string(warm(todo)) + ")");
        int light = 0;
        for (float sx = 2; sx < 18; ++sx) for (float sy = 2; sy < 13; ++sy) light = std::max(light, (int)SkColorGetB(px(rw.left() + A->timeline()->xOf(16) + sx, rw.top() + sy)));
        check(light > 150, "a bar number on the filled part stays light (" + std::to_string(light) + ")");
        shot("loop-filled");
      }
      {  // the pointer on an end: it turns white, and its line lights up through all tracks; on the marker of the playhead nothing of it
        const float ex = std::round(rw.left() + A->timeline()->xOf(24)) + 0.5f, ty = tr.top() + 300;
        auto line = [&] { int best = 0; for (int dx = -1; dx <= 0; ++dx) best = std::max(best, warm(px(ex + dx, ty))); return best; };
        A->locate(40);
        app.pointer({PointerEvent::Move, ex + 60, rw.top() + 24});
        settle(0.4);
        auto quiet = [&] { int n = 0; for (int i = 0; i < 60; ++i) n += frame(); return n; };  // other things may still move on the screen
        const int was = line(), before = quiet();
        check(px(ex - 1, rw.top() + 8) != SK_ColorWHITE && warm(px(ex - 1, rw.top() + 8)) > 80, "the end's line is yellow at rest");
        app.pointer({PointerEvent::Move, ex - 2, rw.top() + 6});
        settle(0.4);
        const SkColor lit = px(ex - 1, rw.top() + 8);
        check(SkColorGetB(lit) > 230 && A->ruler()->loopGlow().h[2] == 1, "under the pointer it is white");
        check(SkColorGetB(px(ex + 1, rw.top() + 1)) > 180, "a second flag has folded out beside it");
        check(line() > 100 && line() >= was, "its line lights up through the tracks (" + std::to_string(was) + " -> " + std::to_string(line()) + ")");
        check(A->ruler()->cursorAt({ex - 2 - rw.left(), 6}, 0) == Cursor::SizeH, "the pointer shows that it can be pulled");
        shot("loop-end-hover");
        app.pointer({PointerEvent::Move, ex + 60, rw.top() + 24});
        settle(0.5);
        check(!A->ruler()->loopGlow().ends() && line() == was, "beside it all of that goes (" + std::to_string(line()) + ")");
        const int after = quiet();
        check(after <= before, "and it draws no more frames (" + std::to_string(before) + " / " + std::to_string(after) + ")");
        A->locate(0);
        settle(0.5);
      }
      for (const char* id : {"blue", "grey"}) {
        app.frame().prefs.set("arrange.loopColor", frame::Json(id));
        settle(0.2);
        const SkColor q = px(lx, ly);
        check(id[0] == 'b' ? warm(q) < -20 : std::abs(warm(q)) < 8, std::string("Settings > Arrange > Loop colour: ") + id);
        shot(std::string("loop-") + id);
      }
      app.frame().prefs.reset("arrange.loopColor");
      settle(0.2);
      k = px(rw.left() + A->timeline()->xOf(27.3), ly);
      check(std::abs((int)SkColorGetR(k) - (int)SkColorGetB(k)) < 20, "beside the loop the ruler is grey");
      // the diagonal lines: brighter and darker in turn along the strip, on both sides of the loop, only while it is on
      auto stripes = [&](double from, double to) {
        int lo = 255, hi = 0;
        for (float sx = A->timeline()->xOf(from); sx < A->timeline()->xOf(to); sx += 1) {
          const int g = SkColorGetG(px(rw.left() + sx, rw.top() + 1));
          lo = std::min(lo, g);
          hi = std::max(hi, g);
        }
        return hi - lo;
      };
      check(stripes(4.5, 7.5) >= 2 && stripes(24.5, 27.5) >= 2, "very faint diagonal lines on both sides of the loop");
      {  // they go on to both ends of the ruler: over the track headers on the left, and before bar 1
        const auto v0 = A->view();
        auto strip = [&](float from, float to) {  // the widest stretch without a change of brightness
          float flat = 0, most = 0;
          int last = -1;
          for (float sx = from; sx < to; sx += 1) {
            const int g = SkColorGetG(px(rw.left() + sx, rw.top() + 2));
            flat = last >= 0 && g == last ? flat + 1 : 0;
            most = std::max(most, flat);
            last = g;
          }
          return most;
        };
        for (const double at : {40.0, -6.0}) {
          auto v = v0;
          v.x0 = at;
          v.ppb = 40;
          A->showView(v);
          settle(0.2);
          float l = A->ruler()->area().left(), r = A->ruler()->area().right();
          shot(at < 0 ? "loop-lines-before-song" : "loop-lines-left");
          check(l < 0, "the ruler goes on over the track headers");
          if (at > 0) {  // the light stripes are as wide as the dark ones: half of 17.5 pairs (14.1 points each) is light
            std::vector<int> g;
            for (int i = 0; i < 248; ++i) g.push_back(SkColorGetG(px(rw.left() + 400 + i, rw.top() + 2)));
            auto q = g;
            std::sort(q.begin(), q.end());
            const int both = q[12] + q[235];
            int twice = 0;  // a point on an edge counts half
            for (int x : g) twice += x * 2 > both ? 2 : x * 2 == both;
            const int light = twice / 2;
            check(light > 99 && light < 149, "light and dark diagonal lines are equally wide (" + std::to_string(light) + " of 248 light)");
          }
          check(strip(l + 6, at < 0 ? A->timeline()->xOf(7.8) : r - 6) < 24, std::string("diagonal lines to the ends of the ruler, ") + (at < 0 ? "before bar 1" : "inside the song"));
        }
        A->showView(v0);
        settle(0.2);
      }
      S->setLoop(false, 8, 24);
      A->ruler()->invalidate();
      settle(0.1);
      check(stripes(4.5, 7.5) < 2 && stripes(24.5, 27.5) < 2, "no diagonal lines while looping is off");
      k = px(lx, ly);
      check(std::abs((int)SkColorGetR(k) - (int)SkColorGetB(k)) < 24, "the loop is grey while looping is off");
      S->setLoop(true, 8, 24);
      A->ruler()->invalidate();
      settle(0.1);
    }
    shot("loop-band");
    S->setLoop(on0, a0, b0);
    A->toggleTrack(2, "solo");
    A->toggleTrack(4, "solo");
    check(S->anySolo(), "two tracks soloed");
    shot("two-solos");
    A->clearSolos();
    check(!S->anySolo(), "Clear every solo ends them all");
    S->undo();
    check(S->tracks[2].solo && S->tracks[4].solo, "as one undo step");
    S->redo();
    A->edited(true);
    settle(0.3);
    {  // benchmark B1 (23 Dec 2026): Mute / Solo and scrolling were the costly frames of a 64 track song
      auto grab = [&] { SkPixmap pm; surf->peekPixels(&pm); return std::vector<uint8_t>((const uint8_t*)pm.addr(), (const uint8_t*)pm.addr() + pm.computeByteSize()); };
      std::string where;  // the box of the pixels that differ by more than one step
      int many = 0;       // how many colour values differ by more than one step
      auto worst = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
        int w = 0, x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
        many = 0;
        const int pw = int(W * gScale);
        for (size_t i = 0; i < a.size(); ++i) {
          const int d = std::abs((int)a[i] - (int)b[i]);
          w = std::max(w, d);
          if (d > 1) { ++many; const int x = int(i / 4) % pw, y = int(i / 4) / pw; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
        }
        where = x1 < 0 ? "" : " at " + std::to_string(x0) + "," + std::to_string(y0) + " to " + std::to_string(x1) + "," + std::to_string(y1);
        return w;
      };
      settle(0.4);
      {
        const std::vector<uint8_t> part = grab();
        app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
        const int d = worst(part, grab());
        check(d <= 16 && many <= 96, "before: the picture is the same as when all of it is drawn again (" + std::to_string(many) + " values differ, by " + std::to_string(d) + " at most" + where + ")");
      }
      int plain = 0;  // a track with clips that is in no group
      while (S->tracks[plain].bus || S->tracks[plain].clips.empty() || !S->tracks[plain].grp.empty()) ++plain;
      const int group = 3, inside = 5;
      check(S->tracks[group].group && S->tracks[inside].grp == S->tracks[group].id, "track 4 is a group, track 6 is in it");
      struct Click { int t; const char* key; int heard; };  // heard: a track that turns silent or comes back with it
      for (const Click& q : {Click{group, "mute", inside}, Click{group, "solo", plain}, Click{group, "solo", plain}, Click{group, "mute", inside},
                             Click{plain, "mute", plain}, Click{plain, "mute", plain}, Click{inside, "solo", plain}, Click{inside, "solo", plain}}) {
        const char* key = q.key;
        const auto loads = A->stats.loads, sent = A->stats.levelsSent;
        const double vol0 = S->liveVols()[q.heard];
        A->toggleTrack(q.t, key);
        frame();
        const double share = app.ui().stats().dirtyShare;
        settle(0.8);  // the light around a lamp that came or went follows by itself; so does the glass of a panel the row lies under
        const std::vector<uint8_t> part = grab();
        app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
        const int d = worst(part, grab());
        const std::string k = std::string(key) + " of track " + std::to_string(q.t + 1);
        if (d > 16 || many > 96) {  // both pictures, to look at
          static int nth = 0;
          const SkImageInfo ii = SkImageInfo::MakeN32Premul(int(W * gScale), int(H * gScale), SkColorSpace::MakeSRGB());
          SkFILEWStream fa((out + "/row-part-" + std::to_string(nth) + ".png").c_str()), fb((out + "/row-full-" + std::to_string(nth++) + ".png").c_str());
          SkPngEncoder::Encode(&fa, SkPixmap(ii, part.data(), ii.minRowBytes()), {});
          SkPixmap pm; surf->peekPixels(&pm);
          SkPngEncoder::Encode(&fb, pm, {});
        }
        check(A->stats.loads == loads && A->stats.levelsSent == sent + 1 && A->engine().lastParams.find("\"k\":\"vol\"") != std::string::npos,
              k + ": the engine gets the tracks' levels live, not the song again (" + A->engine().lastParams.substr(0, 60) + ")");
        check((S->liveVols()[q.heard] == 0) != (vol0 == 0), k + ": a track turns silent or comes back");
        check(share < 0.35, k + ": only the track's row is redrawn, not the arrangement (" + std::to_string(share) + " of the window)");
        // an area that ends inside a shape (here a small arrow of a button that floats over the rows) draws a few of its
        // edge pixels a shade differently, as every partly redrawn frame does; a row left stale would be thousands of pixels
        check(d <= 16 && many <= 96, k + ": the picture is the same as when all of it is drawn again (" + std::to_string(many) + " values differ, by " + std::to_string(d) + " at most" + where + ")");
      }
      {  // the flags set in the tracks as they are = the tracks read again from the song; undo and redo as well
        auto flags = [&] { std::string f; for (const song::Track& t : S->tracks) f += t.mute ? (t.solo ? 'B' : 'M') : (t.solo ? 'S' : '.'); return f; };
        auto fromSong = [&] { std::string f; const fm::Value T = S->value().get("tracks"); for (size_t i = 0; i < T.size(); ++i) { const fm::Value vm = T.at(i).get("mute"), vs = T.at(i).get("solo"); const bool m = vm.isBool() && vm.boolean(), so = vs.isBool() && vs.boolean(); f += m ? (so ? 'B' : 'M') : (so ? 'S' : '.'); } return f; };
        const std::string f0 = flags();
        const size_t clips0 = S->tracks[plain].clips.size();
        A->toggleTrack(plain, "mute");
        A->toggleTrack(inside, "solo");
        const std::string f1 = flags();
        check(f1 != f0 && f1 == fromSong() && S->tracks[plain].clips.size() == clips0, "Mute and Solo are set in the tracks as the song has them (" + f1.substr(0, 30) + ")");
        S->undo();
        S->undo();
        check(flags() == f0 && flags() == fromSong(), "undo takes them back");
        S->redo();
        check(flags() == fromSong() && flags() != f0, "redo sets them again");
        S->undo();
        A->edited(true);
        settle(0.3);
        check(flags() == f0 && flags() == fromSong(), "and back as it was");
      }
      const fm::Value sc = S->sceneLive(48000, out + "/state/audio").get("nodes");
      const std::vector<double> lv = S->liveVols();
      bool same = sc.size() == lv.size();
      for (size_t i = 0; same && i < lv.size(); ++i) same = std::fabs(sc.at(i).get("vol").num() - lv[i]) < 1e-12;
      check(same, "the live levels are the scene's levels");
      // scrolling and zooming lay out nothing; the track levels sit where a layout would put them
      const ui::ArrView v0 = A->view();
      const auto lay = app.ui().stats().layouts;
      for (int i = 0; i < 24; ++i) { A->timeline()->wheelPan(i % 3 ? 9.3f : -4.1f, i < 16 ? -7.3f : 5.9f, true); frame(); }
      check(app.ui().stats().layouts == lay, "scrolling lays out nothing (" + std::to_string(app.ui().stats().layouts - lay) + " layouts in 24 frames)");
      std::vector<SkRect> at0;
      for (auto* m : A->headers()->meterViews()) at0.push_back(m->frame());
      A->headers()->relayout();
      frame();
      bool put = app.ui().stats().layouts == lay + 1;
      for (size_t i = 0; i < at0.size(); ++i) put = put && A->headers()->meterViews()[i]->frame() == at0[i];
      check(put && !at0.empty(), "the track levels sit where a layout puts them");
      A->view() = v0;
      A->viewChanged();
      settle(0.2);
    }
    int ti = 0;
    while (S->tracks[ti].clips.empty()) ++ti;
    const double at = S->tracks[ti].clips[0].start + 2;
    const auto pics = A->timeline()->picturesBuilt;
    A->setOvers({{S->tracks[ti].id, {at}}});
    settle(0.1);
    const SkRect cr = A->timeline()->clipRect(ti, 0);
    const SkColor tick = px(tr.left() + A->timeline()->xOf(at), tr.top() + cr.top() + 2);
    check(SkColorGetR(tick) > 220 && SkColorGetG(tick) < 110, "a red tick where the track clipped");
    check(A->timeline()->picturesBuilt == pics && app.ui().stats().dirtyShare < 0.05, "only the tick is redrawn");
    shot("clip-marks");
    A->setOvers({});
    settle(0.1);
  }
  std::string scene = S->sceneJson(48000, "");
  check(scene.find("\"nodes\":[") != std::string::npos && scene.find("\"plant\"") != std::string::npos, "the scene has nodes and the instruments");
  shot("arrange-fractals");
  check(A->timeline()->clipsDrawn > 20, "clips are drawn (" + std::to_string(A->timeline()->clipsDrawn) + ")");
  const int pics = A->timeline()->picturesBuilt;
  check(pics > 20, "each clip's notes are recorded once (" + std::to_string(pics) + " pictures)");
  double msFull = fullMs(5);

  // stage 9: the devices dock under the arrangement shows a track's devices; a dial goes into the song after the hand rests
  {
    dev::DevicesDock* D = app.devicesDock();
    check(D && !D->hidden() && D->chain()->panels().size() > 0, "devices: the dock shows the devices of a track (" +
          std::to_string(D ? D->chain()->panels().size() : 0) + " on " + (D ? D->trackId() : std::string("?")) + ")");
    if (D && !D->chain()->panels().empty()) {
      dev::DevicePanel* P = D->chain()->panels()[0];
      std::string k;
      for (auto& q : P->def().params) if (P->dial(q.k)) { k = q.k; break; }
      uint64_t loads0 = A->stats.loads, sent0 = A->engine().paramsSent;
      uint64_t v0 = S->version;
      if (!k.empty()) {
        ui::Dial* d = P->dial(k);
        d->setValue(d->value() > 0.5f ? 0.2f : 0.8f, true);
      }
      settle(0.6);
      check(!k.empty() && S->version != v0 && S->canUndo(), "devices: a dial change becomes one song step (" + k + ")");
      check(A->engine().paramsSent > sent0 && A->stats.loads == loads0, "devices: the engine gets the value live, without a new scene");
      shot("arrange-devices");
      app.key({true, false, Key::D, kShift});
      settle(0.2);
      check(D->folded() && !D->shows() && !D->foldButton()->hidden(), "devices: Shift+D folds the panel, its button stays");
      app.key({true, false, Key::D, kShift});
      settle(0.2);
      check(D->shows(), "devices: Shift+D shows it again");
      // the Devices button: a click folds the panel and brings it back, only a right-click opens its menu
      auto press = [&](ui::View* v, SkPoint at, int button) {
        const SkRect r = v->winRect();
        const float x = r.left() + at.x(), y = r.top() + at.y();
        app.pointer({PointerEvent::Move, x, y});
        app.pointer({PointerEvent::Down, x, y, button});
        app.pointer({PointerEvent::Up, x, y, button});
        settle(0.3);
      };
      auto& W = app.ui();
      const size_t L0 = W.layers().size();
      ui::Button* B = D->foldButton();
      const float open = A->timeline()->frame().height();
      press(B, {20, 10}, 0);
      check(D->folded() && !D->hidden() && W.layers().size() == L0, "devices: a click on the Devices button folds the panel, no menu");
      check(D->strip()->winRect().isEmpty() || D->frame().height() < 40, "devices: folded, only the button's row is left");
      check(A->timeline()->frame().height() > open + 100, "devices: folded, the arrangement takes the room");
      check(B->winRect().bottom() <= W.size().height() && B->winRect().height() > 10, "devices: folded, the button can still be reached");
      shot("arrange-devices-folded");
      press(B, {20, 10}, 0);
      check(D->shows() && W.layers().size() == L0 && std::fabs(A->timeline()->frame().height() - open) < 1, "devices: another click brings the panel back");
      press(B, {20, 10}, 1);
      check(D->shows() && W.layers().size() == L0 + 1, "devices: a right-click on the button opens its menu");
      app.key({true, false, Key::Escape, 0});
      settle(0.3);
      const SkRect nm = D->strip()->rect(dev::TrackStrip::Name);
      press(D->strip(), {nm.centerX(), nm.centerY()}, 0);
      check(W.layers().size() == L0, "devices: a click on the track's name opens no menu");
      press(D->strip(), {nm.centerX(), nm.centerY()}, 1);
      check(W.layers().size() == L0 + 1, "devices: a right-click on it lists the tracks");
      app.key({true, false, Key::Escape, 0});
      settle(0.3);
      D->setFolded(true);
      D->setBrowserWide(true);  // the drawer over the devices (the panel beside the song: browser_test)
      D->openBrowser(false);
      settle(0.3);
      check(D->shows() && D->browserOpen(), "devices: opening the browser unfolds the panel");
      press(B, {20, 10}, 0);
      check(D->folded() && !D->browserOpen(), "devices: folding closes the browser too");
      A->onEditTrack(A->selTrack);
      settle(0.3);
      check(D->shows() && !D->browserOpen(), "devices: a track's e button unfolds the panel");
    }
  }

  // idle: nothing changes, nothing is drawn
  settle(0.5);
  int drawn = 0;
  for (int i = 0; i < 30; ++i) drawn += frame();
  check(drawn == 0, "idle: no frames drawn (" + std::to_string(drawn) + ")");
  {  // task SPB: a wake that is still far off keeps the clock on, but no frame is presented for it
    A->wakeAt(now + 0.5);
    int shown = 0, asked = 0;
    for (int i = 0; i < 20; ++i) {
      now += 1 / 60.0;
      if (!app.needsFrame(now)) continue;
      ++asked;
      if (app.prepare(int(W * gScale), int(H * gScale), gScale, now)) { ++shown; app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now); }
    }
    check(asked == 20 && shown == 0, "waiting for a wake presents nothing (" + std::to_string(shown) + " of " + std::to_string(asked) + ")");
    settle(1);
  }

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
  // task SPB: a frame where only the playhead moved paints no view at all, and the picture still equals a full redraw
  auto pixels = [&] {
    SkPixmap pm;
    surf->peekPixels(&pm);
    std::vector<uint32_t> v((size_t)W * H);
    for (int y = 0; y < H; ++y) std::memcpy(&v[(size_t)y * W], pm.addr32(0, y), W * 4);
    return v;
  };
  // up to 3 of 255 is rounding: a light drawn fresh and the same light from its kept picture (task LGT)
  auto apart = [](uint32_t p, uint32_t q) {
    for (int k = 0; k < 32; k += 8) if (std::abs(int((p >> k) & 255) - int((q >> k) & 255)) > 3) return true;
    return false;
  };
  auto diff = [&](const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {  // where the ruler and the tracks differ ("" = the same)
    SkRect area = A->timeline()->winRect();
    area.join(A->ruler()->winRect());
    int x0 = W, y0 = H, x1 = -1, y1 = -1, n = 0, most = 0;
    for (int i = 0; i < W * H; ++i)
      if (apart(a[(size_t)i], b[(size_t)i]) && area.contains(float(i % W), float(i / W))) { ++n; for (int k = 0; k < 32; k += 8) most = std::max(most, std::abs(int((a[(size_t)i] >> k) & 255) - int((b[(size_t)i] >> k) & 255))); x0 = std::min(x0, i % W); x1 = std::max(x1, i % W); y0 = std::min(y0, i / W); y1 = std::max(y1, i / W); }
    return n ? std::to_string(n) + " pixels in " + std::to_string(x0) + "," + std::to_string(y0) + " to " + std::to_string(x1) + "," + std::to_string(y1) + ", at most " + std::to_string(most) + " of 255" : std::string();
  };
  {
    A->toggleMap();  // the Map's wave scrolls on every frame (task MWV): without it only the playhead moves
    settle(0.2);
    const uint64_t blit0 = app.ui().stats().framesBlitOnly;
    for (int i = 0; i < 60; ++i) frame();
    check(app.ui().stats().framesBlitOnly > blit0 + 5, "frames where only the playhead moved repaint nothing (" +
          std::to_string(app.ui().stats().framesBlitOnly - blit0) + " of 60)");
    A->toggleMap();
    settle(0.2);
    auto part = pixels();
    app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
    std::string d = diff(part, pixels());
    check(d.empty(), "after playing, the ruler and the tracks equal a full redraw " + d);
    const SkRect t = A->timeline()->winRect();
    const int lx = (int)std::lround(t.left() + A->timeline()->xOf(A->beatNow())), ly = (int)t.centerY();
    const uint32_t ink = part[(size_t)ly * W + lx];
    check(((ink >> 8) & 255) > 180, "the playhead is drawn where the song is");
    ui::View* box = app.ui().openLayer(std::make_unique<ui::Box>(ui::Box::Panel), {100, 100}, true);
    box->width(80).height(40);
    frame();
    const uint32_t dim = pixels()[(size_t)ly * W + (size_t)std::lround(t.left() + A->timeline()->xOf(A->beatNow()))];
    check(((dim >> 8) & 255) < ((ink >> 8) & 255) * 0.7, "a dialog dims the playhead with the rest of the screen");
    app.ui().closeLayer(box);
    A->toggleMixer();
    settle(0.6);
    const SkRect mr = A->mixer()->winRect();
    part = pixels();
    app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
    d = diff(part, pixels());
    check(d.empty(), "with the Mixer open too " + d);
    const int px = (int)std::lround(t.left() + A->timeline()->xOf(A->beatNow()));
    int bright = 0;
    for (int y = (int)mr.top() + 2; y < (int)mr.bottom() - 2; ++y) if ((part[(size_t)y * W + px] >> 8 & 255) > 180) ++bright;
    check(mr.contains((float)px, mr.centerY()) && bright < mr.height() * 0.5, "the Mixer covers the playhead (" + std::to_string(bright) + " bright pixels)");
    A->toggleMixer();
    settle(0.2);
  }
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
  z.x = tr.centerX(); z.y = tr.centerY(); z.dy = 60; z.mods = kPrimary;
  app.scroll(z);
  frame();
  const double ppbFirst = A->view().ppb;
  settle(0.4);
  check(ppbFirst > ppb0 && ppbFirst < A->view().ppb && A->view().ppb > ppb0 * 1.5, "Ctrl + wheel zooms in, easing out");
  {
    ScrollEvent n;  // one notch of a plain wheel: the same way as before, spread over a few frames
    n.x = tr.centerX(); n.y = tr.centerY(); n.dy = -53;
    const float y0 = A->view().y0;
    app.scroll(n);
    frame();
    const float y1 = A->view().y0;
    settle(0.5);
    check(y1 > y0 && y1 < y0 + 40 && std::fabs(A->view().y0 - y0 - 53) < 0.1, "a wheel notch glides (" + std::to_string(y1 - y0) + ", then " + std::to_string(A->view().y0 - y0) + ")");
    const uint64_t drawn = A->stats.ticks;
    settle(0.2);
    check(!A->timeline()->holding() && A->stats.ticks - drawn <= 13, "nothing runs on after the wheel");
    n.dy = 53;
    app.scroll(n);
    settle(0.5);
  }
  int picsBefore = A->timeline()->picturesBuilt;
  auto t0 = clk::now();
  for (int i = 0; i < 30; ++i) {
    ScrollEvent s;
    s.x = tr.centerX(); s.y = tr.centerY(); s.dy = (i % 2 ? 3.f : -3.f); s.mods = kPrimary; s.precise = true;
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

  // zooming like a picture (Ilja, 22 Dec 2026): time, tracks and automation lanes together around the pointer
  {
    auto& P = app.frame().prefs;
    settle(0.4);  // the pinch from before runs out
    const ui::ArrView keep = A->view();
    A->view().ppb = 12; A->view().x0 = 100; A->view().y0 = 150; A->view().laneH = 40;
    A->setTrackScale(1);
    A->viewChanged();
    settle(0.2);
    ScrollEvent w;
    w.x = tr.left() + 300; w.y = tr.top() + 210; w.mods = kPrimary;
    auto turn = [&](float dy, int n = 1) { for (int i = 0; i < n; ++i) { w.dy = dy; app.scroll(w); settle(0.4); } };
    auto beat = [&] { return A->view().x0 + 300 / A->view().ppb; };
    auto place = [&] { const auto r = A->rowAt(A->view().y0 + 210); return r.track + r.in; };
    const double b0 = beat();
    const float r0 = place();
    const int pics = A->timeline()->picturesBuilt;
    turn(48);
    const double k = A->view().ppb / 12;
    check(k > 1.4 && std::fabs(A->trackScale() / k - 1) < 0.001 && std::fabs(A->view().laneH / 40 / k - 1) < 0.001, "picture zoom: clips, tracks and lanes grow by the same (" + std::to_string(k) + ", " + std::to_string(A->trackScale()) + ")");
    check(std::fabs(beat() - b0) < 0.01 && std::fabs(place() - r0) < 0.02, "the spot under the pointer stays (" + std::to_string(place() - r0) + " of a track)");
    int seen = 0;
    for (auto& t : S->tracks) seen += (int)t.clips.size();
    check(A->timeline()->picturesBuilt - pics <= seen * 4, "the note pictures stretch while it glides (" + std::to_string(A->timeline()->picturesBuilt - pics) + " built)");
    shot("zoom-picture-in");
    turn(-48);
    check(std::fabs(A->view().ppb - 12) < 0.01 && std::fabs(A->trackScale() - 1) < 0.001 && std::fabs(A->view().laneH - 40) < 0.05, "and back out to where it was");
    turn(-60, 4);  // past the lowest tracks: the time goes on
    check(std::fabs(A->trackScale() - A->minTrackScale()) < 1e-4 && A->view().ppb < 12 * A->minTrackScale() * 0.6, "zooming far out: the tracks stop at their lowest, the time goes on (" + std::to_string(A->view().ppb) + ")");
    check(!A->hidden() && app.ui().layers().size() <= 1, "and nothing else opens");
    shot("zoom-picture-out");
    turn(60, 4);
    check(std::fabs(A->view().ppb - 12) < 0.02 && std::fabs(A->trackScale() - 1) < 0.002, "back in: the same proportions again (" + std::to_string(A->view().ppb) + ", " + std::to_string(A->trackScale()) + ")");
    app.pinch({w.x, w.y, 1.3f});
    settle(0.4);
    check(A->view().ppb > 14 && std::fabs(A->trackScale() - A->view().ppb / 12) < 0.01, "a pinch zooms the same way");
    // the keys: only wider, only taller, and with Shift or Alt in a pinch
    auto held = [&](uint32_t mods, float dy, float dx = 0) { w.mods = mods; w.dy = dy; w.dx = dx; app.scroll(w); settle(0.4); w.mods = kPrimary; w.dx = 0; };
    struct Look { double p; float s, l; };
    auto look = [&] { return Look{A->view().ppb, A->trackScale(), A->view().laneH}; };
    auto near3 = [](double a, double b) { return std::fabs(a / b - 1) < 0.002; };
    auto onlyWider = [&](Look a, Look b) { return b.p > a.p * 1.2 && b.s == a.s && b.l == a.l; };
    auto onlyTaller = [&](Look a, Look b) { return b.p == a.p && b.s > a.s * 1.2 && near3(b.s / a.s, b.l / a.l); };
    Look a = look();
    // the Mac's single key: Control alone (Cmd stays the zoom key)
    P.set("arrange.zoomOtherKey", frame::Json("control"));
    held(kCtrl, 48);
    check(onlyWider(a, look()), "Control alone: only wider");
    held(kCtrl, -48);
    check(near3(look().p, a.p) && look().s == a.s, "and thinner again");
    held(kCmd, 30);
    check(look().p > a.p * 1.2 && near3(look().p / a.p, look().s / a.s), "Cmd still zooms like a picture");
    held(kCmd, -30);
    a = look();
    for (uint32_t k : {(uint32_t)kCtrl, (uint32_t)kShift}) {
      app.pinch({w.x, w.y, 1.3f, Phase::None, k}); settle(0.4);
      check(onlyWider(a, look()), "Control or Shift + pinch: only wider");
      app.pinch({w.x, w.y, 1 / 1.3f, Phase::None, k}); settle(0.4);
    }
    app.pinch({w.x, w.y, 1.3f}); settle(0.4);
    check(look().p > a.p * 1.2 && near3(look().p / a.p, look().s / a.s), "a plain pinch still zooms like a picture");
    app.pinch({w.x, w.y, 1 / 1.3f}); settle(0.4);
    P.set("arrange.zoomOtherKey", frame::Json("ctrl+shift"));  // two keys, as on Windows
    a = look();
    const double b2 = beat();
    held(kCtrl | kShift, 48);
    check(onlyWider(a, look()) && std::fabs(beat() - b2) < 0.01, "Ctrl + Shift + wheel: only wider, around the pointer");
    shot("zoom-key-wider");
    held(kCtrl | kShift, 0, -48);
    check(near3(look().p, a.p) && look().s == a.s, "and thinner again, also when the Mac turns the wheel sideways");
    held(kCmd | kShift, 48); held(kCmd | kShift, -48);
    check(near3(look().p, a.p) && look().s == a.s, "Cmd + Shift does the same");
    a = look();
    const float r2 = place();
    held(kAlt, 48);
    check(onlyTaller(a, look()) && std::fabs(place() - r2) < 0.02, "Alt + wheel: only taller, the lanes too, around the pointer");
    shot("zoom-key-taller");
    held(kAlt, -48);
    check(near3(look().s, a.s) && near3(look().l, a.l), "and lower again");
    for (int i = 0; i < 8; ++i) held(kAlt, -60);
    check(std::fabs(A->trackScale() - A->minTrackScale()) < 1e-4 && A->view().ppb == a.p, "Alt stops at the lowest tracks");
    held(kAlt, 48);
    check(A->trackScale() > A->minTrackScale() * 1.3, "and turning back works at once");
    A->setTrackScale(a.s); A->view().laneH = a.l; A->rowsChanged();
    a = look();
    app.pinch({w.x, w.y, 1.3f, Phase::None, kShift}); settle(0.4);
    check(onlyWider(a, look()), "Shift + pinch: only wider");
    a = look();
    app.pinch({w.x, w.y, 1.3f, Phase::None, kAlt}); settle(0.4);
    check(onlyTaller(a, look()), "Alt + pinch: only taller");
    a = look();
    held(kCtrl | kAlt, 30);
    check(onlyTaller(a, look()), "Ctrl + Alt too (a pinch on a Windows touchpad)");
    {  // over the ruler and the Map the same keys
      const float wx = w.x, wy = w.y;
      const SkRect ru = A->ruler()->winRect(), mp = A->overview()->winRect();
      for (auto [q, name] : {std::pair{SkPoint{ru.left() + 300, ru.centerY()}, "ruler"}, {SkPoint{mp.centerX(), mp.centerY()}, "Map"}}) {
        w.x = q.x(); w.y = q.y();
        a = look(); held(kCtrl | kShift, 30);
        check(onlyWider(a, look()), std::string("only wider over the ") + name);
        a = look(); held(kAlt, 30);
        check(onlyTaller(a, look()), std::string("only taller over the ") + name);
      }
      w.x = wx; w.y = wy;
    }
    // the other choice: wider only
    P.set("arrange.zoomStyle", frame::Json("wide"));
    a = look();
    held(kCtrl | kShift, -48);
    check(look().p < a.p * 0.8 && near3(look().p / a.p, look().s / a.s) && near3(look().p / a.p, look().l / a.l), "Zoom style, Wider only: the same keys zoom like a picture");
    const float s1 = A->trackScale(), l1 = A->view().laneH, y1 = A->view().y0;
    const double p1 = A->view().ppb;
    turn(48);
    check(A->view().ppb > p1 * 1.4 && A->trackScale() == s1 && A->view().laneH == l1 && A->view().y0 == y1, "Zoom style, Wider only: the tracks keep their height");
    shot("zoom-wide");
    P.reset("arrange.zoomStyle");
    P.reset("arrange.zoomOtherKey");
    check(A->wheel.picture, "like a picture is the usual one");
    A->view() = keep;
    A->rowsChanged();
    settle(0.2);
  }

  // the Map: the wheel zooms time and tracks around the pointer, the box moves, its sides zoom, a double-click shows it all
  {
    ui::ArrOverview* O = A->overview();
    A->view().ppb = 12; A->view().x0 = 200; A->view().y0 = 300;
    A->setTrackScale(1);
    A->viewChanged();
    settle(0.2);
    const SkRect ow = O->winRect();
    auto at = [&](PointerEvent::Kind k, SkPoint p, int clicks = 1) { app.pointer({k, ow.left() + p.x(), ow.top() + p.y(), 0, clicks, 0}); frame(); };
    auto pull = [&](SkPoint a, SkPoint b) {
      at(PointerEvent::Move, a); at(PointerEvent::Down, a);
      for (int i = 1; i <= 6; ++i) at(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 6, a.y() + (b.y() - a.y()) * i / 6});
      at(PointerEvent::Up, b);
    };
    auto isNear = [](double a, double b, double t) { return std::fabs(a - b) < t; };
    SkRect b = O->viewBox();
    shot("map-box");
    ScrollEvent wz;
    wz.x = ow.left() + b.centerX(); wz.y = ow.top() + b.centerY(); wz.dy = 48;
    const double p0 = A->view().ppb, mid = A->view().x0 + A->timelineWidth() / p0 / 2;
    app.scroll(wz);
    settle(0.5);
    check(A->view().ppb > p0 * 1.3 && A->trackScale() > 1.3f, "the wheel over the Map zooms in, time and tracks (" + std::to_string(A->view().ppb / p0) + ", " + std::to_string(A->trackScale()) + ")");
    check(isNear(A->view().x0 + A->timelineWidth() / A->view().ppb / 2, mid, 3), "around the pointer");
    wz.dy = -48;
    app.scroll(wz);
    settle(0.5);
    check(isNear(A->view().ppb, p0, 0.05) && isNear(A->trackScale(), 1, 0.01), "and out again to where it was");
    app.scroll(wz);
    settle(0.5);
    int drawn = 0;
    for (int i = 0; i < 18; ++i) drawn += frame();
    check(drawn <= 3, "nothing draws once the zoom has run out");
    A->view().ppb = 12; A->setTrackScale(1); A->view().x0 = 200; A->view().y0 = 300; A->viewChanged();
    settle(0.1);
    {  // the song's end is no wall: the view goes on to the right at every zoom, and the Map brings it back
      for (double ppb : {2.0, 12.0}) {
        A->view().ppb = ppb; A->view().x0 = 0; A->viewChanged();
        ScrollEvent r;
        const SkRect tl = A->timeline()->winRect();
        r.x = tl.centerX(); r.y = tl.centerY(); r.precise = true;
        r.dx = float(-(S->endBeat + 500) * ppb);
        app.scroll(r);
        frame();
        check(isNear(A->view().x0, S->endBeat + 500, 0.1), "scrolling right goes on past the song's end (" + std::to_string(ppb) + " points a beat)");
      }
      shot("past-the-end");
      b = O->viewBox();
      pull({b.centerX(), b.centerY()}, {b.centerX() - 60, b.centerY()});
      check(A->view().x0 < S->endBeat && A->view().x0 > 0 && A->view().ppb == 12, "the Map's box comes back from its edge at once");
      A->view().x0 = 200; A->view().y0 = 300; A->viewChanged();
      settle(0.1);
    }
    b = O->viewBox();
    double x0 = A->view().x0;
    float y0 = A->view().y0;
    pull({b.centerX(), b.centerY()}, {b.centerX() + 60, b.centerY() + 6});
    check(A->view().x0 > x0 + 10 && A->view().y0 > y0 + 50 && A->view().ppb == 12, "dragging the box moves the view in time and tracks");
    b = O->viewBox();
    const double left = A->view().x0;
    pull({b.right(), b.centerY()}, {b.right() + 80, b.centerY()});
    check(isNear(A->view().x0, left, 0.01) && A->view().ppb < 11, "its right side zooms out, the left stays");
    b = O->viewBox();
    const double right = A->view().x0 + A->timelineWidth() / A->view().ppb;
    pull({b.left(), b.centerY()}, {b.left() + 30, b.centerY()});
    check(isNear(A->view().x0 + A->timelineWidth() / A->view().ppb, right, 0.05), "its left side zooms in, the right stays");
    b = O->viewBox();
    const float topY = A->view().y0;
    pull({b.centerX(), b.bottom()}, {b.centerX(), b.bottom() - b.height() / 3});
    check(A->trackScale() > 1.2f && isNear(A->yAt(A->rowAt(A->view().y0)), A->view().y0, 1) && A->view().y0 >= topY - 1, "its bottom edge makes the tracks taller (" + std::to_string(A->trackScale()) + ")");
    A->setTrackScale(1);
    A->view().x0 = 200; A->view().ppb = 12; A->view().y0 = 300; A->viewChanged();
    settle(0.1);
    const double cur = A->cursor();
    at(PointerEvent::Move, {100, 30}); at(PointerEvent::Down, {100, 30}); at(PointerEvent::Up, {100, 30});
    at(PointerEvent::Down, {100, 30}, 2); at(PointerEvent::Up, {100, 30}, 2);
    settle(0.2);
    shot("map-whole-song");
    double last = 0;
    for (const song::Track& t : S->tracks) for (const song::Clip& c : t.clips) last = std::max(last, c.start + c.len);
    const double seen = A->view().x0 + A->timelineWidth() / A->view().ppb;
    check(A->view().x0 < 2 && seen >= last - 1 && seen < last + 8 && A->trackScale() < 1,
          "a double-click shows the whole song (from " + std::to_string(A->view().x0) + " to " + std::to_string(seen) + ", the last clip ends at " + std::to_string(last) + ")");
    at(PointerEvent::Down, {100, 30}); at(PointerEvent::Up, {100, 30});
    at(PointerEvent::Down, {100, 30}, 2); at(PointerEvent::Up, {100, 30}, 2);
    settle(0.2);
    check(isNear(A->view().x0, 200, 0.5) && isNear(A->view().ppb, 12, 0.01) && isNear(A->view().y0, 300, 1), "and a second one goes back");
    check(A->cursor() == cur, "the Map's mouse leaves the play position alone");
    {
      const SkRect m = A->overview()->winRect();
      ui::View* const was = app.ui().topLayer();
      app.pointer({PointerEvent::Down, m.left() + 100, m.centerY(), 1, 1, 0});
      app.pointer({PointerEvent::Up, m.left() + 100, m.centerY(), 1, 1, 0});
      frame();
      check(app.ui().topLayer() != was, "a right-click on the Map opens its menu");
      app.key({true, false, Key::Escape, 0});
      settle(0.3);
    }
  }

  // zoom to the whole song, then mute the bass from its header
  A->view().ppb = 2; A->view().x0 = 0; A->view().y0 = 0;
  A->viewChanged();
  settle(0.2);
  int loads0 = (int)A->stats.loads;
  const auto levels0 = A->stats.levelsSent;
  SkRect mb = A->headers()->buttonRect(2, 0);
  SkRect hw = A->headers()->winRect();
  float mx = hw.left() + mb.centerX(), my = hw.top() + mb.centerY();
  app.pointer({PointerEvent::Move, mx, my});
  app.pointer({PointerEvent::Down, mx, my, 0, 1, 0});
  app.pointer({PointerEvent::Up, mx, my, 0, 1, 0});
  settle(0.3);
  check(S->tracks[2].mute, "clicking M mutes the Bass");
  check((int)A->stats.loads == loads0 && A->stats.levelsSent == levels0 + 1, "the engine gets the track's level, not the song again");
  check(S->sceneJson(48000, "").find("\"id\":\"93nsuock\",\"kind\":\"midi\",\"vol\":0") != std::string::npos, "the muted track goes to the engine at volume 0");
  {  // task WLP2: the web header's buttons and boxes
    auto clickAt = [&](SkRect r) {
      float cx = hw.left() + r.centerX(), cy = hw.top() + r.centerY();
      app.pointer({PointerEvent::Move, cx, cy});
      app.pointer({PointerEvent::Down, cx, cy, 0, 1, 0});
      app.pointer({PointerEvent::Up, cx, cy, 0, 1, 0});
      settle(0.1);
    };
    int edited = -1;
    A->onEditTrack = [&](int t) { edited = t; };
    clickAt(A->headers()->buttonRect(2, 3));
    check(edited == 2 && A->selTrack == 2, "the header's e button selects the track and asks for its devices");
    clickAt(A->headers()->buttonRect(2, 2));
    check(A->armed(S->tracks[2].id) && A->armedTracks().size() == 1, "the header's record button arms the track");
    {  // task SPB: the engine always knows which tracks must answer at once
      auto live = [&](std::vector<int> want) {
        std::vector<std::string> w;
        for (int i : want) w.push_back(S->tracks[i].id);
        std::sort(w.begin(), w.end());
        return A->engine().liveIds == w;
      };
      check(live({2}), "the armed and selected track is live");
      A->selectTrack(4);
      check(live({2, 4}), "selecting another track: both are live");
      clickAt(A->headers()->buttonRect(2, 2));
      check(A->armedTracks().empty() && live({2}), "disarmed: only the selected track is live");
      A->selectTrack(4);
      check(live({4}), "the selection moves on: the old track is not live any more");
      A->selectTrack(2);
      clickAt(A->headers()->buttonRect(2, 2));
    }
    clickAt(A->headers()->buttonRect(2, 5));
    check(S->tracks[2].autoArm && A->writesAuto(2) && !A->writesAuto(0), "the pencil button writes automation on this track only");
    clickAt(A->headers()->buttonRect(2, 5));
    check(!S->tracks[2].autoArm && !A->writesAuto(2), "the pencil button again stops writing");
    {
      const size_t layers = app.ui().layers().size();
      const auto lanes0 = S->tracks[2].lanes.size();
      const bool open0 = lanes0 > 0;
      clickAt(A->headers()->buttonRect(2, 6));
      check(S->tracks[2].lanes.empty() == open0, "the automation button opens or closes the track's lanes");
      check(app.ui().layers().size() == layers, "the automation button opens no menu");
      clickAt(A->headers()->buttonRect(2, 6));
      check(S->tracks[2].lanes.empty() != open0, "the automation button again puts them back");
      if (open0) check(S->tracks[2].lanes.size() == lanes0, "the same lanes come back");
      if (!S->tracks[2].lanes.empty()) clickAt(A->headers()->buttonRect(2, 6));
    }
    {  // the devices strip's A / B: two versions of a track's devices
      int ft = -1;
      for (size_t i = 0; i < S->tracks.size() && ft < 0; ++i) if (S->tracks[i].fx.size() > 0) ft = (int)i;
      if (ft >= 0) {
        const bool on0 = S->tracks[ft].fx[0].on;
        S->fxAB(ft, 'b');
        S->setFxOn(ft, 0, !on0);
        S->fxAB(ft, 'a');
        const bool a = S->tracks[ft].fx[0].on;
        S->fxAB(ft, 'b');
        check(a == on0 && S->tracks[ft].fx[0].on == !on0, "A / B keep two versions of the track's devices");
        S->fxAB(ft, 'c');
        S->fxAB(ft, 'a');
        check(S->tracks[ft].fx[0].on == !on0, "the copy arrow puts these devices into the other version");
        S->setFxOn(ft, 0, on0);
      }
    }
    double v0 = S->tracks[2].vol;
    SkRect vr = A->headers()->volRect(2);
    float vx = hw.left() + vr.centerX(), vy = hw.top() + vr.centerY();
    const size_t layers0 = app.ui().layers().size();
    app.pointer({PointerEvent::Move, vx, vy});
    app.pointer({PointerEvent::Down, vx, vy, 0, 1, 0});
    app.pointer({PointerEvent::Move, vx - 20, vy, 0, 1, 0});
    settle(0.1);
    check(app.ui().layers().size() == layers0, "nothing pops up over the volume box while it is dragged");
    shot("header-volume-drag");
    app.pointer({PointerEvent::Up, vx - 20, vy, 0, 1, 0});
    SkRect pr = A->headers()->panRect(2);
    const double p0 = S->tracks[2].pan;
    const float px = hw.left() + pr.centerX(), py = hw.top() + pr.centerY();
    app.pointer({PointerEvent::Move, px, py});
    app.pointer({PointerEvent::Down, px, py, 0, 1, 0});
    app.pointer({PointerEvent::Move, px - 24, py, 0, 1, 0});
    settle(0.1);
    shot("header-pan-drag");
    app.pointer({PointerEvent::Move, px, py, 0, 1, 0});
    app.pointer({PointerEvent::Up, px, py, 0, 1, 0});
    check(std::fabs(S->tracks[2].pan - p0) < 0.02, "the pan box dragged there and back");
    settle(0.2);
    check(S->tracks[2].vol < v0 - 0.05, "dragging the volume box left turns the track down");
    check(A->contentHeight() > A->masterTop() + 40 && A->headers()->masterRect(3).height() > 10, "the Master row sits under the tracks");
    {  // Lanes for every track at once, then as it was
      A->view().y0 = std::max(0.f, A->masterTop() - 200);
      settle(0.1);
      std::vector<size_t> n0;
      for (const auto& t : S->tracks) n0.push_back(t.lanes.size());
      clickAt(A->headers()->masterRect(9));
      bool all = true;
      for (const auto& t : S->tracks) all &= !t.lanes.empty();
      check(all && A->allLanesOn(), "the Lanes button opens the automation lanes of every track");
      A->view().y0 = std::max(0.f, A->masterTop() - 200);
      settle(0.1);
      clickAt(A->headers()->masterRect(9));
      bool same = true;
      for (size_t i = 0; i < n0.size(); ++i) same &= S->tracks[i].lanes.size() == n0[i];
      check(same && !A->allLanesOn(), "the Lanes button again puts every track back as it was");
      A->view().y0 = std::max(0.f, A->masterTop() - 200);
      settle(0.1);
      clickAt(A->headers()->masterRect(8));
      check(A->autoRec != ui::ArrangeScreen::AutoRec::Off, "the Write button records automation on every track");
      clickAt(A->headers()->masterRect(8));
      check(A->autoRec == ui::ArrangeScreen::AutoRec::Off, "the Write button again stops it");
    }
    std::string ran;
    auto cmd0 = A->onCommand;
    A->onCommand = [&](const std::string& id) { ran = id; };
    A->view().y0 = std::max(0.f, A->masterTop() - 200);
    A->viewChanged();
    settle(0.1);
    clickAt(A->headers()->masterRect(6));
    check(ran == "track.newAudio", "+ Audio under the tracks runs the new audio track command");
    {
      const SkRect a6 = A->headers()->masterRect(6), a7 = A->headers()->masterRect(7), a8 = A->headers()->masterRect(8), a9 = A->headers()->masterRect(9);
      check(a6.top() == a9.top() && a6.right() <= a7.left() && a7.right() <= a8.left() && a8.right() <= a9.left() && a9.right() <= A->headers()->masterRect(0).right(),
            "Audio, Instrument, Write and Lanes stand on one line without touching");
      const auto over = [&](float px, float py) { app.pointer({PointerEvent::Move, hw.left() + px, hw.top() + py}); };
      over(a6.centerX(), a6.top() - 80);  // on a track
      settle(0.4);
      check(!A->headers()->addOpen(), "away from the pointer it is one + Add track");
      shot("add-track");
      over(a6.centerX(), a6.centerY());
      settle(0.07);
      shot("add-track-opens");
      settle(0.3);
      shot("add-track-audio");
      check(A->headers()->addOpen(), "with the pointer on it, + Add track is + Audio and + Instrument");
      over(a7.centerX(), a7.centerY());
      settle(0.3);
      shot("add-track-instrument");
    }
    clickAt(A->headers()->masterRect(7));
    check(ran == "track.newInstrument", "+ Instrument under the tracks runs the new instrument track command");
    // it asks for the instrument first: cancelling adds nothing, choosing adds the track with that instrument
    {
      dev::DevicesDock* D = app.devicesDock();
      A->onCommand = cmd0;
      const size_t n0 = S->tracks.size();
      const uint64_t v0 = S->version;
      D->setBrowserWide(true);
      app.showDevices(false);
      A->onCommand("track.newInstrument");
      settle(0.2);
      check(D->choosing() && D->browserOpen() && !D->hidden() && S->tracks.size() == n0, "+ Instrument: the browser asks, no track yet");
      shot("arrange-choose-instrument");
      app.key({true, false, Key::Escape, 0});
      settle(0.2);
      check(!D->choosing() && !D->browserOpen() && D->hidden() && S->tracks.size() == n0 && S->version == v0,
            "+ Instrument: Escape adds nothing and hides the devices again");
      app.showDevices(true);
      // the overview shows every device without scrolling and leaves the ruler free; Cards = bigger pictures, taller
      D->openBrowser(false);
      settle(0.2);
      auto all = D->browser()->visibleCards();
      bool seen = all.size() >= 60;
      for (auto* k : all) seen &= k->winRect().bottom() <= D->browser()->winRect().bottom() - 20;
      const float h0 = D->browser()->bounds().height(), w0 = all.empty() ? 0 : all[0]->bounds().height();
      check(seen && D->winRect().top() >= 56, "browser: all " + std::to_string(all.size()) + " effects in view at " + std::to_string(W) + "x" + std::to_string(H));
      shot("browser-effects");
      {  // a longer list: about a hundred effects still fit, with rows as high as today's, once the Map steps aside
        std::vector<int> sizes;
        for (auto& g : dev::Catalog::get().groups(false)) if (!g.items.empty() && !g.items[0]->plug()) sizes.push_back((int)g.items.size());
        int n = 0;
        for (int k : sizes) n += k;
        for (size_t i = 0; n < 100 && !sizes.empty(); ++n, ++i) ++sizes[i % sizes.size()];
        const float mapH = A->mapPanel()->bounds().height(), room = H - 26 - 62 - 216 - 47 - mapH;
        const auto p = dev::planOverview(sizes, (float)W, room, mapH);
        std::vector<float> col((size_t)p.cols, dev::OverviewPlan::kChrome);
        for (auto& g : p.parts) for (auto& [k, cnt] : g) col[(size_t)k] += cnt * p.row + dev::OverviewPlan::kHeadH + dev::OverviewPlan::kGap;
        const float need = *std::max_element(col.begin(), col.end());
        check(n >= 100 && need <= p.height + 0.5f && p.height <= room + (p.more ? mapH : 0) + 0.5f && p.row >= 26,
              "browser: " + std::to_string(n) + " effects would fit: " + std::to_string(p.cols) + " columns, rows " + std::to_string((int)p.row) + (p.more ? ", without the Map" : ""));
        const bool aside = D->mapIsAside();
        D->browser()->onMapRoom(true);
        settle(0.2);
        check(!A->mapShown() && app.frame().prefs.flag("layout.map"), "browser: the Map steps aside, the user's setting stays");
        D->closeBrowser();
        settle(0.2);
        check(A->mapShown() && !D->mapIsAside(), "browser: closing it brings the Map back");
        D->openBrowser(false);
        settle(0.2);
        check(D->mapIsAside() == aside, "browser: opened again the Map stands as before");
      }
      D->browser()->setCards(true);
      settle(0.2);
      all = D->browser()->visibleCards();
      check(!all.empty() && all[0]->bounds().height() > w0 * 2 && D->browser()->bounds().height() > h0 && D->chain()->parent()->hidden(),
            "browser: Cards shows big pictures over the whole height");
      D->browser()->setCards(false);
      settle(0.2);
      check(D->browser()->bounds().height() == h0 && !D->chain()->parent()->hidden(), "browser: Cards off brings the overview and the devices back");
      D->closeBrowser();
      A->onCommand("track.newInstrument");
      settle(0.2);
      D->browser()->setQuery("orbit");
      settle(0.2);
      auto cards = D->browser()->visibleCards();
      if (!cards.empty()) cards[0]->onClick(cards[0], 2);
      settle(0.3);
      const int at = A->selTrack;
      check(S->tracks.size() == n0 + 1 && !D->browserOpen() && S->tracks[at].name == "Orbit" && !D->chain()->panels().empty() &&
                D->chain()->panels()[0]->def().name == "Orbit", "+ Instrument: the chosen instrument gets its track, its devices show");
      A->undo();
      settle(0.2);
      check(S->tracks.size() == n0, "+ Instrument: one undo takes the track away");
    }
    A->onCommand = nullptr;
    A->view().y0 = 0;
    A->setCollapsed(true);
    settle(0.1);
    check(A->rowHeight(2) < 30, "collapse makes every row thin");
    {  // the header parts one can switch off (commands hdr.*): hidden = away from the pointer, and tracks without the button row are shorter
      A->setCollapsed(false);
      const float h0 = A->rowHeight(2);
      const SkRect v0 = A->headers()->volRect(2);
      A->setHdr(ui::ArrangeScreen::HdrButtons, false);
      A->setHdr(ui::ArrangeScreen::HdrPicture, false);
      A->setHdr(ui::ArrangeScreen::HdrPan, false);
      settle(0.1);
      check(A->rowHeight(2) < h0 - 10 && A->headers()->buttonRect(2, 4).right() < 0 && A->headers()->volRect(2).width() > v0.width() + 40,
            "Controls hides the picture, pan and button row; the volume takes the room");
      shot("arrange-controls");
      for (int i = 0; i < ui::ArrangeScreen::HdrCount; ++i) A->setHdr(i, true);
      check(A->rowHeight(2) == h0, "and shows them again");
      A->setCollapsed(true);
      settle(0.1);
    }
    shot("arrange-collapsed");
    A->setCollapsed(false);
    A->viewChanged();
    settle(0.1);
    A->onEditTrack = nullptr;
  }
  // the ruler locates
  SkRect rr = A->ruler()->winRect();
  {  // a real double-click: the first click has put the playhead right there
    for (int n = 1; n <= 2; ++n) {
      app.pointer({PointerEvent::Down, rr.left() + 300, rr.bottom() - 5, 0, n, 0});
      app.pointer({PointerEvent::Up, rr.left() + 300, rr.bottom() - 5, 0, n, 0});
    }
    check(A->playing(), "a double-click on the ruler plays from there");
    A->stop();
    settle(0.1);
  }
  {  // the bell's list opens under the bell
    app.frame().cmds.run("view.notifications");
    settle(0.1);
    ui::View* v = app.ui().topLayer();
    check(v && v->winRect().right() > app.ui().size().width() - 20 && v->winRect().top() < 60, "the notifications open under their button");
    if (v) app.ui().closeLayer(v);
    settle(0.1);
  }
  app.pointer({PointerEvent::Move, rr.left() + 200, rr.centerY()});
  app.pointer({PointerEvent::Down, rr.left() + 200, rr.centerY(), 0, 1, 0});
  app.pointer({PointerEvent::Up, rr.left() + 200, rr.centerY(), 0, 1, 0});
  frame();
  check(std::fabs(A->cursor() - 100) < 1.5, "a click on the ruler sets the play position (" + std::to_string(A->cursor()) + ")");
  {  // the playhead's marker can be grabbed and dragged (it sits in the time row, over the loop strip)
    const double la = S->loopA, lb = S->loopB, b0 = A->cursor();
    const float px = rr.left() + float((b0 - A->view().x0) * A->view().ppb), py = rr.top() + 19;  // the time row (kRowA..kRowB)
    app.pointer({PointerEvent::Move, px + 2, py});
    app.pointer({PointerEvent::Down, px + 2, py, 0, 1, 0});
    app.pointer({PointerEvent::Move, px + 102, py, 0, 1, kShift});
    app.pointer({PointerEvent::Up, px + 102, py, 0, 1, kShift});
    frame();
    const double want = b0 + 100 / A->view().ppb;
    check(std::fabs(A->cursor() - want) < 1.01, "the playhead is dragged in the ruler (" + std::to_string(A->cursor()) + ", want " + std::to_string(want) + ")");
    check(S->loopA == la && S->loopB == lb, "dragging the playhead leaves the loop alone");
    A->locate(b0);
  }
  {  // follow: "Keep centred" holds the playhead in the middle; scrolling pauses it for 3 s; the menu opens on a right-click
    const auto mode0 = A->followMode;
    A->setFollow(true, "center");
    const double ppb0 = A->view().ppb;
    A->view().ppb = 8;
    A->viewChanged();
    A->play(200);
    settle(0.5);
    const float w = A->timelineWidth(), x = float((A->beatNow() - A->view().x0) * A->view().ppb);
    check(std::fabs(x - w / 2) < 30, "Keep centred keeps the playhead in the middle (" + std::to_string(x) + " of " + std::to_string(w) + ")");
    A->scrollBy(-40, 0);
    const double x0 = A->view().x0;
    settle(1.0);
    check(std::fabs(A->view().x0 - x0) < 1e-9, "after you scroll, the view waits before it follows again");
    settle(2.5);
    check(std::fabs(A->view().x0 - x0) > 1, "3 s later it follows again");
    A->setFollow(true, "lead");
    settle(0.3);
    const float xl = float((A->beatNow() - A->view().x0) * A->view().ppb);
    check(std::fabs(xl - w / 4) < 30, "Look ahead keeps the playhead a quarter in");
    A->stop();
    frame();
    const size_t layers = A->window()->layers().size();
    const float px = rr.left() + float((A->beatNow() - A->view().x0) * A->view().ppb);
    app.pointer({PointerEvent::Move, px, rr.top() + 19});
    app.pointer({PointerEvent::Down, px, rr.top() + 19, 1, 1, 0});
    app.pointer({PointerEvent::Up, px, rr.top() + 19, 1, 1, 0});
    frame();
    check(A->window()->layers().size() == layers + 1, "a right-click on the playhead opens the follow menu");
    app.key({true, false, Key::Escape, 0});
    frame();
    A->setFollow(true, mode0);
    A->view().ppb = ppb0;
    A->viewChanged();
  }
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


  // ================================================================ stage 7: arrangement editing (real pointer events)
  auto press = [&](float x, float y, int button = 0, uint32_t mods = 0, int clicks = 1) {
    app.pointer({PointerEvent::Move, x, y, 0, 1, mods});
    app.pointer({PointerEvent::Down, x, y, button, clicks, mods});
  };
  auto release = [&](float x, float y, int button = 0, uint32_t mods = 0) { app.pointer({PointerEvent::Up, x, y, button, 1, mods}); frame(); };
  auto drag = [&](float x0, float y0, float x1, float y1, int button = 0, uint32_t mods = 0) {
    press(x0, y0, button, mods);
    for (int i = 1; i <= 8; ++i) { app.pointer({PointerEvent::Move, x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, button, 1, mods}); frame(); }
    release(x1, y1, button, mods);
  };

  // ---- the bars' right-click menus (bar_menus.cpp): every entry runs a command the app has
  {
    std::vector<ui::View*> rows;
    std::function<void(ui::View*)> walk = [&](ui::View* v) { rows.push_back(v); for (auto& k : v->children()) walk(k.get()); };
    auto menuOf = [&](const std::string& control) {
      while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }
      const ui::BarControl* k = A->findControl(control);
      SkRect r = k->view->winRect();
      press(r.centerX(), r.centerY(), 1);
      release(r.centerX(), r.centerY(), 1);
      settle(0.1);
      rows.clear();
      if (!app.ui().layers().empty()) walk(app.ui().layers().back());
    };
    auto row = [&](const std::string& label) -> ui::View* { for (auto* v : rows) if (v->describe() == label) return v; return nullptr; };
    auto choose = [&](const std::string& label) {
      ui::View* v = row(label);
      if (!v) return false;
      SkRect r = v->winRect();
      press(r.centerX(), r.centerY());
      release(r.centerX(), r.centerY());
      settle(0.2);
      return true;
    };
    menuOf("transport.logo");
    std::string gone;
    for (const char* e : {"Save", "Save as…", "Open project…", "Quick export: mixdown", "Quick export: stems", "Export settings…", "MIDI learn", "Controllers…",
                          "Kick and bass lab…", "Level journey…", "Mono loss…", "High-pass hints…", "Gain staging…", "Undo", "Stop all sound (panic)", "Restart",
                          "Song overview", "Interface and DAC…", "Workshop…", "Settings…", "Customise the Fortuan menu button…"})
      if (!row(e)) gone += std::string(e) + "; ";
    check(gone.empty(), "the logo's right-click menu has the old entries" + (gone.empty() ? "" : " (missing: " + gone + ")"));
    shot("menu-logo");
    const SkRect mr = app.ui().layers().back()->winRect();
    check(mr.top() >= 0 && mr.bottom() <= H, "the logo's menu fits the window");
    const int hushed = A->engine().hushes;
    check(choose("Stop all sound (panic)") && A->engine().hushes == hushed + 1, "Stop all sound ends every sound at once");
    menuOf("transport.logo");
    check(choose("Interface and DAC…") && !app.ui().layers().empty(), "Interface and DAC opens Settings");
    menuOf("transport.record");
    check(row("Record computer audio") && choose("Song plays while recording computer audio") && app.frame().prefs.flag("rec.computer.song"),
          "Record's menu: the song can play along with a computer recording");
    app.frame().prefs.reset("rec.computer.song");
    menuOf("transport.play");
    check(row("Every beat") && row("Kick drum only") && row("No flash"), "Play's menu picks what the button flashes on");
    choose("Every beat");
    check(!host.awake, "at rest the computer may go to sleep");
    A->togglePlay();
    float most = 0, least = 1;
    for (int i = 0; i < 90; ++i) { frame(); most = std::max(most, A->playFlash()); least = std::min(least, A->playFlash()); }
    const bool kept = host.awake;
    A->stop();
    frame();
    check(kept && !host.awake, "while the song plays the display and the computer stay awake, until it stops");
    check(most > 0.4f && least < 0.1f, "the Play button flashes on the beat");
    menuOf("transport.play");
    choose("No flash");
    A->locate(0);
    {  // what the other buttons of the bars open, as in the old app
      auto click = [&](ui::View* v, int button = 0, float fx = 0.5f) {
        const SkRect r = v->winRect();
        const float x = r.left() + r.width() * fx, y = r.centerY();
        app.pointer({PointerEvent::Move, x, y});
        app.pointer({PointerEvent::Down, x, y, button, 1, 0});
        app.pointer({PointerEvent::Up, x, y, button, 1, 0});
        settle(0.3);
      };
      std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& what) -> ui::View* {
        if (v->hidden()) return nullptr;
        if (v->describe() == what) return v;
        for (auto& k : v->children()) if (ui::View* f = find(k.get(), what)) return f;
        return nullptr;
      };
      auto top = [&] { return app.ui().topLayer(); };
      ui::View* bell = find(app.ui().root(), "Recent notifications. Right-click: which ones show as cards");
      check(bell != nullptr, "the bell is there");
      if (bell) {
        click(bell, 1);
        rows.clear();
        if (top()) walk(top());
        check(row("Off") && row("Important only") && row("All"), "the bell's right-click picks which notifications show");
        shot("menu-bell");
        choose("Important only");
        check(app.frame().prefs.text("general.notifications") == "important", "the pick is kept");
        app.frame().prefs.reset("general.notifications");
      }
      ui::View* bar = find(app.ui().root(), "BAR box");
      check(bar != nullptr, "the BAR box is there");
      if (bar) {
        click(bar);
        check(top() && top()->describe() == "Go to bar", "a click on the BAR box asks for a bar");
        shot("go-to-bar");
        app.text({"17"});
        app.key({true, false, Key::Enter});
        settle(0.2);
        check(std::fabs(A->cursor() - 64) < 1e-6 && (!top() || top()->describe() != "Go to bar"), "typing 17 and Enter goes to bar 17");
        click(bar);
        app.key({true, false, Key::Escape});
        settle(0.2);
        check(!top() || top()->describe() != "Go to bar", "Escape closes it");
      }
      check(A->goToBar("9.3") && std::fabs(A->cursor() - 34) < 1e-6, "9.3 = bar 9, beat 3");
      check(A->goToBar("5") && std::fabs(A->cursor() - 16) < 1e-6 && !A->goToBar("x") && !A->goToBar("0"), "a bar alone works, nonsense changes nothing");
      A->locate(0);
      const auto* perf = A->findControl("transport.performance");
      click(perf->view, 1);
      check(top() != nullptr, "the CPU meter's right-click opens Settings");
      app.key({true, false, Key::Escape});
      settle(0.2);
      ui::View* mx = A->findControl("transport.mixer")->view;
      const bool mixer0 = A->mixer()->hidden();
      click(mx, 1);
      check(A->masterPop() && A->mixer()->hidden() == mixer0, "the Mixer button's right-click opens the master volume, not the Mixer");
      A->togglePlay();
      settle(0.5);
      shot("master-pop");
      A->stop();
      const double db0 = S->masterDb;
      const size_t undo0 = S->store().undoSteps().size();
      if (ui::View* f = top() ? find(top(), "Master volume") : nullptr) {
        const SkRect r = f->winRect();
        press(r.centerX(), r.centerY());
        app.pointer({PointerEvent::Move, r.centerX(), r.centerY() + 30});
        release(r.centerX(), r.centerY() + 30);
        settle(0.2);
        check(S->masterDb < db0 - 1 && S->store().undoSteps().size() == undo0 + 1, "dragging its fader down turns the master down, one undo step");
      } else check(false, "the master volume window has a fader");
      A->undoRedo(false);
      check(std::fabs(S->masterDb - db0) < 1e-6, "undo puts the master back");
      click(mx, 1);
      check(!A->masterPop(), "a second right-click closes it");
      const SkRect mr2 = mx->winRect();
      const size_t undo1 = S->store().undoSteps().size();
      for (int i = 0; i < 5; ++i) { ScrollEvent w; w.x = mr2.centerX(); w.y = mr2.centerY(); w.dy = -20; app.scroll(w); frame(); }
      settle(0.6);
      check(S->masterDb < db0 - 0.5 && S->store().undoSteps().size() == undo1 + 1, "the wheel on the Mixer button turns the master, one undo step");
      A->undoRedo(false);
      // Tutorial mode
      click(A->helpButton());
      check(A->tutorial() != nullptr, "the ? button starts Tutorial mode");
      const bool loop0 = S->loopOn;
      const SkRect lr = A->findControl("transport.loop")->view->winRect();
      app.pointer({PointerEvent::Move, lr.centerX(), lr.centerY()});
      settle(1.2);
      shot("tutorial-loop");
      click(A->findControl("transport.loop")->view);
      check(S->loopOn == loop0 && A->tutorial(), "in Tutorial mode a click changes nothing");
      int seen = 0;  // a track whose header is on the screen
      while (seen + 1 < (int)S->tracks.size() && A->headers()->buttonRect(seen, 0).top() < 40) ++seen;
      const SkRect m0 = A->headers()->buttonRect(seen, 0), hw0 = A->headers()->winRect();
      app.pointer({PointerEvent::Move, hw0.left() + m0.centerX(), hw0.top() + m0.centerY()});
      settle(0.3);
      shot("tutorial-mute");
      std::function<bool(ui::View*, const std::string&)> says = [&](ui::View* v, const std::string& t) {
        if (v->hidden()) return false;
        if (v->describe() == t) return true;
        for (auto& k : v->children()) if (says(k.get(), t)) return true;
        return false;
      };
      check(A->tutorial() && says(A->tutorial(), "Mute"), "it explains a track's Mute button");
      app.key({true, false, Key::Space});
      check(!A->playing(), "in Tutorial mode the keys change nothing");
      click(A->helpButton());
      check(!A->tutorial(), "the ? button ends it");
      click(A->helpButton());
      app.key({true, false, Key::Escape});
      settle(0.2);
      check(!A->tutorial(), "Escape ends it");
    }
    menuOf("transport.tempo");
    check(row("Customise the tempo box…") && choose("Hide the tempo box"), "the tempo box has its menu");
    settle(0.2);
    check(A->tempoField()->hidden(), "Hide takes the tempo box off the bar");
    menuOf("transport.loop");
    const float gw = A->findControl("transport.home")->group->bounds().width();
    choose("Hide the Loop button");
    settle(0.2);
    check(A->findControl("transport.home")->group->bounds().width() < gw - 20, "a hidden button leaves no hole in its group");
    shot("bar-hidden");
    menuOf("transport.logo");
    choose("Show again");
    rows.clear();
    walk(app.ui().layers().back());
    check(choose("The tempo box") && !A->tempoField()->hidden(), "Show again in the logo's menu brings a hidden control back");
    app.frame().prefs.reset("ui.hide.transport.loop");
    settle(0.2);
    check(!A->tempoField()->hidden() && A->findControl("transport.home")->group->bounds().width() == gw, "putting them back restores the bar");
    A->renameControl("transport.mixer", "  Desk  ");
    settle(0.1);
    check(A->findControl("transport.mixer")->button->label()->text() == "Desk", "a control can have another name");
    A->renameControl("transport.mixer", "");
    settle(0.1);
    check(A->findControl("transport.mixer")->button->label()->text() == "Mixer", "an empty name puts its own back");
    A->hideControl("transport.record", true);
    check(!A->findControl("transport.record")->view->hidden(), "Record is always shown");
    while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }

    // the old app's last Settings rows (task RST-B)
    {
      auto& P = app.frame().prefs;
      P.set("audio.headroom", frame::Json(std::string("-12")));
      const std::string sj = S->sceneJson(48000, "");
      const size_t mp = sj.find("\"master\":");
      check(std::fabs(song::masterGainAt(0) - 0.2512) < 1e-3 && mp != std::string::npos && std::fabs(std::atof(sj.c_str() + mp + 9) - song::masterGainAt(S->masterDb)) < 1e-6, "internal headroom reaches the engine's scene");
      P.set("audio.bitPerfect", frame::Json(true));
      check(song::masterGainAt(0) == 1, "bit-perfect: no headroom");
      P.reset("audio.bitPerfect");
      P.reset("audio.headroom");
      check(std::fabs(song::masterGainAt(0) - 0.5012) < 1e-3, "headroom as it comes");
      ui::View* hp = A->findControl("top.help")->view;
      P.set("general.tourButton", frame::Json(false));
      settle(0.1);
      const bool off = hp->hidden();
      A->hideControl("top.help", false);
      settle(0.1);
      check(off && !hp->hidden() && P.flag("general.tourButton"), "the Tutorial button's switch, and it follows the button's own menu");
      A->locate(0);
      // a quiet wave grows under the mouse and goes back
      for (size_t ti = 0, done = 0; ti < S->tracks.size() && !done; ++ti)
        for (size_t ci = 0; ci < S->tracks[ti].clips.size(); ++ci) {
          const song::Clip k = S->tracks[ti].clips[ci];
          auto pk = S->peaks.find(k.buf);
          if (k.midi || S->tracks[ti].hidden || k.len < 4 || pk == S->peaks.end()) continue;
          done = 1;
          const auto keep = pk->second;
          for (auto& m : pk->second.mm) m = decltype(+m)(m / 8);
          auto* T = A->timeline();
          A->scrollBy(k.start - 2 - A->viewState().x0, 0);
          settle(0.1);
          SkRect r = T->clipWinRect((int)ti, (int)ci);
          A->scrollBy(0, r.top() - T->winRect().top() - 60);
          settle(0.3);
          r = T->clipWinRect((int)ti, (int)ci);
          const float px = std::max(r.left(), T->winRect().left()) + 40, py = r.centerY() + 6;
          app.pointer({PointerEvent::Move, px, py, 0, 0, 0});
          settle(0.3);
          const float z = T->waveScaleOf(k.id);
          shot("wave-hover");
          app.pointer({PointerEvent::Move, 5, 5, 0, 0, 0});
          settle(7);  // the notice about the hidden button goes too
          check(z > 2 && T->waveScaleOf(k.id) == 1, "a quiet wave grows under the mouse (" + std::to_string(z) + ") and goes back");
          int quiet = 0;
          for (int q = 0; q < 60; ++q) quiet += frame();
          check(quiet < 5, "then nothing moves");
          pk->second = keep;
          {  // Reverse turns the drawn wave round (hands-on test of 1.844)
            const double z0 = A->view().ppb;
            A->view().ppb = 400 / k.len;
            A->viewChanged();
            A->scrollBy(k.start - 1 - A->viewState().x0, 0);
            settle(0.4);
            auto wave = [&] {
              auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(400, 60));
              T->drawWaveIn(s->getCanvas(), app.ui().theme(), (int)ti, (int)ci, SkRect::MakeWH(400, 60), 1);
              SkPixmap px;
              s->peekPixels(&px);
              std::vector<float> h(400);
              for (int x = 0; x < 400; ++x) for (int y = 0; y < 60; ++y) h[(size_t)x] += px.getAlphaf(x, y);
              return h;
            };
            auto apart = [](const std::vector<float>& a, const std::vector<float>& b, bool turned) {
              float d = 0;
              for (size_t i = 0; i < a.size(); ++i) d += std::fabs(a[i] - b[turned ? a.size() - 1 - i : i]);
              return d / a.size();
            };
            auto turn = [&] {
              S->editClip(k.id, "Reverse", [](fm::Value& v) {
                v = fm::objWith(v, fm::key("cd"), fm::objWith(v.get("cd").isObj() ? v.get("cd") : fm::emptyObj(), fm::key("rev"), fm::Value::boolean(true)));
                return true;
              });
              A->edited(false);
            };
            const auto w0 = wave();
            turn();
            const auto w1 = wave();
            check(S->tracks[ti].clips[ci].rev && apart(w0, w1, true) < 1 && apart(w0, w0, true) > 2 * apart(w0, w1, true) + 0.2f,
                  "a reversed clip shows its wave turned round (" + std::to_string(apart(w0, w1, true)) + ", as it was " + std::to_string(apart(w0, w0, true)) + ")");
            A->undo();
            check(apart(w0, wave(), false) < 0.01f, "and undo turns it back");
            A->view().ppb = z0;
            A->viewChanged();
            settle(0.3);
          }
          break;
        }
    }
    // the extra parts of the transport bar
    {
      auto& P = app.frame().prefs;
      const size_t n0 = A->barControls().size();
      for (auto& k : ui::extraKinds()) A->addExtra(k.id);
      A->addExtra("gap");
      resize(2600, 900);
      settle(0.3);
      check(A->extras().size() == ui::extraKinds().size() + 1 && A->findControl("transport.extra.gap.2"), "every extra part goes on the transport bar, a gap twice");
      auto part = [&](const std::string& k) { for (auto* e : A->extras()) if (k == e->kind().id) return e; return (ui::BarExtra*)nullptr; };
      S->loopA = 0; S->loopB = 8;
      A->locate(S->endBeat / 2);
      settle(0.2);
      check(part("prog")->text() == "50 %" && part("sel")->text() == "Loop 2 bars" && part("tod")->text().size() == 5, "song progress, loop length and the time of day (" + part("prog")->text() + ", " + part("sel")->text() + ", " + part("tod")->text() + ")");
      check(!S->sections.empty() && part("sect")->text() != "–", "the section at the playhead (" + part("sect")->text() + ")");
      const double at0 = A->beatNow();
      const SkRect nr = part("nav")->winRect();
      app.pointer({PointerEvent::Down, nr.left() + 38, nr.centerY(), 0, 1, 0});
      app.pointer({PointerEvent::Up, nr.left() + 38, nr.centerY(), 0, 0, 0});
      settle(0.2);
      const double at1 = A->beatNow();
      bool starts = false;
      for (auto& q : S->sections) starts |= std::fabs(q.start - at1) < 1e-6;
      check(at1 > at0 && starts, "the arrow jumps to the next section");
      A->midiSeen(60);
      check(part("midi")->text() == "C3", "the MIDI light names the note");
      A->extraState.worked = 3725;
      A->stepExtras(app.ui().now());
      check(part("work")->text() == "1:02h", "the work timer (" + part("work")->text() + ")");
      const double w0 = A->extraState.worked, o0 = A->extraState.open;
      A->stepExtras(now + 600);
      check(A->extraState.worked - w0 <= 60.5 && A->extraState.open - o0 > 590, "ten minutes away: at most one counts as work, all as open");
      A->stepExtras(now);
      shot("bar-extras");
      A->locate(0);
      A->removeExtra("transport.extra.gap.1");
      settle(0.1);
      check(!A->findControl("transport.extra.gap.1") && A->findControl("transport.extra.gap.2"), "one part taken away");
      P.reset("ui.extras");
      settle(0.1);
      check(A->extras().empty() && A->barControls().size() == n0, "without the setting the bar is as it came");
      resize(1440, 900);
      settle(0.3);
    }
    // moving, and the Workshop's Controls page
    {
      auto x = [&](const char* id) { return A->findControl(id)->view->winRect().left(); };
      auto pic = [&] { settle(0.3); app.ui().invalidateAll(); frame(); std::vector<uint32_t> v((size_t)W * H); SkPixmap pm; surf->peekPixels(&pm); for (int y = 0; y < H; ++y) std::memcpy(&v[(size_t)y * W], pm.addr32(0, y), W * 4); return v; };
      app.pointer({PointerEvent::Move, 700, 6});
      settle(8);  // an earlier message has gone
      const auto asBuilt = pic();
      const float clock0 = x("transport.clock"), home0 = x("transport.home"), loop0 = x("transport.loop"), right0 = x("transport.locatorRight");
      A->moveControl("transport.home", 1);
      settle(0.2);
      check(x("transport.loop") < x("transport.home") && std::fabs(x("transport.home") - loop0) < 2, "a button changes places with the next one of its group");
      A->moveControl("transport.home", -1);
      settle(0.2);
      check(x("transport.home") == home0 && app.frame().prefs.isDefault("ui.order.home") && app.frame().prefs.isDefault("ui.order.transport.home"), "moved back: nothing is kept");
      A->moveControl("+transport.home", -1);
      settle(0.2);
      check(x("transport.home") < x("transport.locatorRight") && x("transport.locatorRight") > right0, "a whole group moves in its bar");
            for (int i = 0; i < 40; ++i) A->moveControl("transport.clock", 1);  // over the free space, to the right end and no further
      settle(0.3);
      check(x("transport.clock") > clock0 + 200 && A->findControl("transport.clock")->view->winRect().right() < app.ui().size().width(), "a control goes to the other end of the bar");
      A->moveControl("top.undo", 1);
      A->hideControl("top.help", true);
      A->renameControl("top.samples", "My own sounds");
      settle(0.3);
      check(x("top.undo") > x("top.redo") && A->findControl("top.help")->view->hidden(), "the top bar's buttons move and hide too");
      check(A->findControl("top.samples")->view->bounds().width() > 80, "a longer name gets the room it needs");
      shot("controls-moved");
      app.frame().cmds.run("view.controls");
      settle(0.4);
      shot("controls-page");
      frame::ControlsApi& api = frame::controlsApi();
      auto rowOf = [&](const std::string& id) { for (auto& r : api.rows()) if (r.id == id) return r; return frame::ControlRow{}; };
      check(rowOf("top.help").hidden && rowOf("top.samples").shown == "My own sounds" && rowOf("transport.clock").moved && rowOf("transport.clock").last && rowOf("+transport.home").group &&
            !rowOf("transport.tempo").changed() && rowOf("transport.record").keep, "the Controls page knows what is hidden, renamed and moved");
      while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }
      std::string picked = "-";
      A->pickControl([&](const std::string& id) { picked = id; });
      settle(0.1);
      const SkRect pr = A->findControl("transport.metronome")->view->winRect();
      const bool click0 = app.frame().cmds.find("transport.metronome")->checked();
      app.pointer({PointerEvent::Move, pr.centerX(), pr.centerY()});
      settle(0.1);
      shot("controls-pick");
      app.pointer({PointerEvent::Down, pr.centerX(), pr.centerY(), 0, 1, 0});
      app.pointer({PointerEvent::Up, pr.centerX(), pr.centerY(), 0, 0, 0});
      settle(0.1);
      check(picked == "transport.metronome" && app.frame().cmds.find("transport.metronome")->checked() == click0 && app.ui().layers().empty(), "Pick one on the screen: the click picks and does nothing else");
      api.reset("top.undo");
      settle(0.2);
      check(x("top.undo") < x("top.redo") && rowOf("transport.clock").moved, "one button back as it came, the others stay");
      app.frame().cmds.run("view.controlsReset");
      settle(0.3);
      while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }
      app.pointer({PointerEvent::Move, 700, 6});
      settle(6);
      bool none = true;
      for (auto& r : api.rows()) none &= !r.changed();
      const auto again = pic();
      size_t off = 0;
      int l = W, r = 0, u = H, d = 0;
      for (size_t i = 0; i < again.size() && i < asBuilt.size(); ++i)
        if (again[i] != asBuilt[i]) { ++off; const int px = (int)(i % W), py = (int)(i / W); l = std::min(l, px); r = std::max(r, px); u = std::min(u, py); d = std::max(d, py); }
      check(none && x("transport.home") == home0 && x("transport.clock") == clock0, "Bring all back: every button in its old place");
      check(off < again.size() / 500, "  and the picture is the same again (" + std::to_string(off) + " pixels differ, " + std::to_string(l) + "," + std::to_string(u) + " to " + std::to_string(r) + "," + std::to_string(d) + ")");
    }
  }
  auto clipOf = [&](const std::string& id) -> const song::Clip* { int a, b; return S->findClip(id, a, b) ? &S->tracks[a].clips[b] : nullptr; };
  auto clipWin = [&](int t, int c) { SkRect r = A->timeline()->clipRect(t, c); SkRect w = A->timeline()->winRect(); return r.makeOffset(w.left(), w.top()); };
  A->view().ppb = 8; A->view().x0 = 0; A->view().y0 = 0;
  A->viewChanged();
  A->snap = "1/4";
  settle(0.2);
  const int pad = S->trackIndex("ubtuq6r6");  // Pad: a MIDI clip at beat 0, 32 beats long
  check(pad >= 0 && !S->tracks[pad].clips.empty() && S->tracks[pad].clips[0].start == 0, "the Pad has its first clip at the start");
  std::string pid = S->tracks[pad].clips[0].id;
  const size_t padN = S->tracks[pad].clips.size();
  A->view().y0 = A->rowTop(pad) - 120;
  A->viewChanged();
  frame();
  SkRect cr = clipWin(pad, 0);
  // click selects
  press(cr.centerX(), cr.centerY());
  release(cr.centerX(), cr.centerY());
  check(A->sel.size() == 1 && A->sel.count(pid), "a click selects the clip");
  // ---- the tools of the two mouse buttons and the drag modes (tools.cpp), on empty beats after the song
  {
    using T = ui::ArrangeScreen::Tool;
    const size_t steps0 = S->history().undoSteps().size();
    double z = 0;  // the first free bar after the Pad's last clip
    for (auto& c : S->tracks[pad].clips) z = std::max(z, std::ceil((c.start + c.len) / 4) * 4);
    A->view().x0 = z;
    A->viewChanged();
    settle(0.1);
    const SkRect tw = A->timeline()->winRect();
    const float y = clipWin(pad, 0).centerY();
    auto X = [&](double beat) { return tw.left() + float((beat - A->view().x0) * A->view().ppb); };
    auto tap = [&](double beat, int button = 0) { press(X(beat), y, button); release(X(beat), y, button); settle(0.05); };
    struct Span { double a, e; std::string id; };
    auto after = [&] {  // the Pad's clips after the song, in order
      std::vector<Span> v;
      for (auto& c : S->tracks[pad].clips) if (c.start >= z) v.push_back({c.start - z, c.start + c.len - z, c.id});
      std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.a < b.a; });
      return v;
    };
    auto is = [&](std::vector<std::pair<double, double>> want) {
      auto v = after();
      bool ok = v.size() == want.size();
      for (size_t i = 0; ok && i < v.size(); ++i) ok = std::fabs(v[i].a - want[i].first) < 1e-6 && std::fabs(v[i].e - want[i].second) < 1e-6;
      if (!ok) for (auto& q : v) std::printf("     clip %.3f to %.3f\n", q.a, q.e);
      return ok;
    };
    A->setTool(T::Pencil);
    tap(z + 5);
    tap(z + 10);
    tap(z + 22);
    const bool drawn = is({{4, 8}, {8, 12}, {20, 24}});
    check(drawn, "Pencil: a click on an empty spot makes a one-bar clip (from beat " + std::to_string(z) + ", view at " + std::to_string(A->view().x0) + ")");
    if (!drawn) return 1;
    A->setTool(T::Mute);
    tap(z + 5);
    check(clipOf(after()[0].id)->mute, "Mute: a click mutes the clip");
    tap(z + 5);
    check(!clipOf(after()[0].id)->mute, "Mute: a second click brings it back");
    A->setTool(T::Glue);
    tap(z + 5);
    check(is({{4, 12}, {20, 24}}), "Glue: a click joins the clip with the next one");
    drag(X(z + 6), y, X(z + 22), y);
    settle(0.05);
    check(is({{4, 24}}), "Glue: sliding over clips joins them");
    shot("tools");
    A->setTool(T::Eraser);
    tap(z + 6);
    check(after().empty(), "Eraser: a click deletes the clip");
    A->setTool(T::Pointer);
    A->setToolRight(T::Eraser);
    std::string one = S->addMidiClip(pad, z + 8, 4);
    A->edited(false);
    tap(z + 9, 1);
    check(after().empty() && app.ui().layers().empty(), "the right button's Eraser deletes and opens no menu");
    check(app.frame().prefs.text("arrange.toolRight") == "eraser", "the right button's tool is remembered");
    A->setToolRight(T::Menu);
    tap(z + 9, 1);
    check(!app.ui().layers().empty(), "with Menu, the right button opens the menu again");
    while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }

    // drag modes: a 4-beat clip dropped into the middle of a 16-beat one
    auto two = [&](double len) {
      for (auto& q : after()) S->deleteClips({q.id});
      S->addMidiClip(pad, z + 8, len);
      std::string d = S->addMidiClip(pad, z + 40, 4);
      A->edited(false);
      A->select({}, false);
      settle(0.05);
      return d;
    };
    two(16);
    A->setDragMode(0);
    drag(X(z + 42), y, X(z + 14) + 1, y);
    check(is({{8, 24}, {12, 16}}), "Overlap: the dropped clip lies on top");
    two(16);
    A->setDragMode(1);
    const size_t before = S->history().undoSteps().size();
    drag(X(z + 42), y, X(z + 14) + 1, y);
    check(is({{8, 12}, {12, 16}, {16, 24}}), "No overlap: the clip under it is cut away there");
    check(S->history().undoSteps().size() == before + 1, "the drag and its cut are one undo step");
    S->undo();
    check(is({{8, 24}, {40, 44}}), "one undo puts both clips back");
    two(8);
    A->setDragMode(3);
    drag(X(z + 42), y, X(z + 22) + 1, y);
    check(is({{8, 16}, {16, 20}}), "Shuffle: the dropped clip closes the gap to the clip before it");
    // X-fade: two audio clips that overlap by 2 beats fade into each other
    int at = -1;
    size_t ac = 0;
    for (size_t i = 0; i < S->tracks.size() && at < 0; ++i)
      for (size_t j = 0; j < S->tracks[i].clips.size() && at < 0; ++j)
        if (const auto& c = S->tracks[i].clips[j]; !c.midi && !c.buf.empty() && c.len >= 6) { at = (int)i; ac = j; }
    if (at < 0) {  // the small stand-in song has none: a tone
      std::vector<float> tone(48000 * 6);
      for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.3f * (float)std::sin(i * 0.05);
      std::string err;
      const std::string buf = S->addAudio(tone, tone, 48000, err), id = buf.empty() ? "" : S->addAudioClip(-1, buf, z + 60, "Tone", nullptr);
      int i, j;
      if (!id.empty() && S->findClip(id, i, j)) { at = i; ac = (size_t)j; }
    }
    check(at >= 0 && S->tracks[(size_t)at].clips[ac].len >= 6, "an audio clip of six beats or more");
    if (at >= 0) {
      const song::Clip src = S->tracks[at].clips[ac];
      std::vector<std::string> made;
      S->moveClips({{src.id, z + 8, at}}, true, false, &made);
      S->moveClips({{src.id, z + 8 + src.len - 2, at}}, true, false, &made);
      S->dropClips({made[1]}, 2);
      S->endGesture();
      const song::Clip *a = clipOf(made[0]), *b = clipOf(made[1]);
      check(a && b && std::fabs(a->fo - 2) < 1e-6 && std::fabs(b->fi - 2) < 1e-6, "X-fade: overlapping audio clips crossfade over the overlap");
      S->dropClips({made[1]}, 1);
      S->endGesture();
      a = clipOf(made[0]);
      check(a && std::fabs(a->len - (src.len - 2)) < 1e-6, "No overlap cuts audio clips too");
    }
    A->setDragMode(0);
    app.frame().cmds.run("tools.menu");
    settle(0.1);
    check(!app.ui().layers().empty() && app.ui().layers().back()->winRect().bottom() <= H, "the two tool lists fit the window");
    shot("menu-tools");
    while (!app.ui().layers().empty()) { app.ui().closeLayer(app.ui().layers().back()); settle(0.05); }
    while (S->history().undoSteps().size() > steps0 && S->undo()) {}
    A->edited(true);
    A->view().x0 = 0;
    A->viewChanged();
    A->select({pid}, false);
    settle(0.3);
    check(S->tracks[pad].clips.size() == padN && clipOf(pid) && clipOf(pid)->start == 0, "undo takes all of it back");
  }
  // move 4 beats to the right (one undo step), undo, redo
  drag(cr.centerX(), cr.centerY(), cr.centerX() + 4 * 8 + 1, cr.centerY());
  check(std::fabs(clipOf(pid)->start - 4) < 1e-9, "dragging the clip moves it 4 beats (" + std::to_string(clipOf(pid)->start) + ")");
  check(A->engine().loading() || A->stats.loads >= 2, "the engine gets the edited song");
  app.key({true, false, Key::Z, kPrimary});
  check(std::fabs(clipOf(pid)->start) < 1e-9, "Cmd/Ctrl+Z puts it back in one step");
  app.key({true, false, Key::Z, kPrimary | kShift});
  check(std::fabs(clipOf(pid)->start - 4) < 1e-9, "Shift+Cmd/Ctrl+Z moves it again");
  app.key({true, false, Key::Z, kPrimary});
  // resize: lower half of the right edge
  cr = clipWin(pad, S->tracks[pad].clips.size() - 1);
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  drag(cr.right() - 2, cr.bottom() - 4, cr.right() - 2 - 8 * 8, cr.bottom() - 4);
  check(std::fabs(clipOf(pid)->len - 24) < 0.01, "the lower half of the right edge resizes (len " + std::to_string(clipOf(pid)->len) + ")");
  // repeat: upper half of the right edge, pulled to 3 lengths
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  drag(cr.right() - 2, cr.top() + 4, cr.right() - 2 + 48 * 8, cr.top() + 4);
  std::string rg = clipOf(pid)->rg;
  int chain = 0;
  for (const song::Clip& c : S->tracks[pad].clips) if (!rg.empty() && c.rg == rg) ++chain;
  check(!rg.empty() && chain == 3, "the edge beside the name repeats the clip: one chain of 3 (" + std::to_string(chain) + ")");
  shot("edit-repeats");
  {  // the lit corners: at both ends of the clip under the pointer, inside it, so clips that touch each keep their own
    using Z = ui::ArrHit;
    ui::ArrTimeline* T = A->timeline();
    const SkRect tw = T->winRect();
    auto rect = [&](const std::string& id) { int a, b; S->findClip(id, a, b); return clipWin(a, b); };
    auto at = [&](float x, float y) { return T->hitAt({x - tw.left(), y - tw.top()}); };
    const std::vector<std::string> ch = S->chainOf(pid);
    const SkRect f = rect(ch.front()), l = rect(ch.back());
    A->select({}, false);
    Z h = at(l.right() - 10, l.top() + 3);
    check(h.zone == Z::Repeat && h.clipId == ch.back() && at(f.left() + 10, f.top() + 3).zone == Z::RepeatL, "the clip's top corners repeat it");
    check(at(l.right() + 8, l.top() + 6).zone != Z::Repeat, "nothing of the clip sticks out of it");
    check(at(l.right() - 24, l.top() + 6).zone == Z::Body, "beside the corner the name strip moves the clip");
    check(at(l.right() - 2, l.bottom() - 6).zone == Z::ResizeR && at(f.left() + 2, f.bottom() - 6).zone == Z::ResizeL, "the edges below the corners resize, also on a repeated clip");
    check(at(f.right() - 2, f.top() + 6).zone == Z::Body && at(f.right() - 2, f.bottom() - 6).zone == Z::Body, "a seam between two repeats is no edge");
    // they are there in the first frame after the pointer comes, whole, and gone in the first one after it leaves
    auto pixels = [&](bool all) {
      if (all) app.ui().invalidateAll();
      now += 1 / 60.0;
      app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now);
      std::vector<SkColor> v;
      SkPixmap pm;
      surf->peekPixels(&pm);
      for (int y = int(l.top() * gScale); y < int((l.top() + 20) * gScale); ++y)
        for (const SkRect& r : {f, l}) for (int x = std::max(0, int((r.left() - 30) * gScale)); x < std::min(pm.width(), int((r.right() + 30) * gScale)); ++x) v.push_back(pm.getColor(x, y));
      return v;
    };
    app.pointer({PointerEvent::Move, l.centerX(), l.bottom() + 40});
    settle(0.2);
    const auto off = pixels(true);
    // a repeated clip looks like one: its strip runs on over a seam, and the clip is notched there
    {
      settle(0.1);
      SkPixmap pm;
      surf->peekPixels(&pm);
      auto px = [&](float x, float y) { return pm.getColor(int(x * gScale), int(y * gScale)); };
      const float seam = f.right() + 0.5f;
      check(px(seam - 9, f.top() + 9) == px(seam + 9, f.top() + 9), "the name strip runs on over a seam");
      check(px(seam, f.top() + 1.5f) != px(seam - 9, f.top() + 2.5f), "with a notch where the clip starts again");
    }
    app.pointer({PointerEvent::Move, l.centerX(), l.centerY()});
    const auto first = pixels(false), whole = pixels(true);
    check(first != off && first == whole, "both corners are whole in the first frame");
    app.pointer({PointerEvent::Move, l.centerX(), l.bottom() + 40});
    check(pixels(false) == off, "and gone in the first frame after the pointer left");
    app.pointer({PointerEvent::Move, l.right() - 5, l.top() + 4});
    settle(0.1);
    shot("edit-repeats-corner");
    app.pointer({PointerEvent::Down, l.right() - 5, l.top() + 4, 0, 1, 0});
    app.pointer({PointerEvent::Move, l.right() + 60, l.top() + 10, 0, 1, 0});
    app.pointer({PointerEvent::Move, l.right() - 5 + 24 * 8, l.top() + 10, 0, 1, 0});
    settle(0.1);
    shot("edit-repeats-pull");
    app.pointer({PointerEvent::Up, l.right() - 5 + 24 * 8, l.top() + 10, 0, 1, 0});
    check(S->chainOf(pid).size() == 4, "pulled by its corner: one repeat more");
    app.key({true, false, Key::Z, kPrimary});
    A->select({}, false);
    // two clips that touch: each its own corner, whichever is selected
    int ti = -1, ca = -1, cb = -1;
    for (size_t t = 0; t < S->tracks.size() && ti < 0; ++t)
      for (size_t i = 0; i < S->tracks[t].clips.size() && ti < 0; ++i)
        for (size_t j = 0; j < S->tracks[t].clips.size(); ++j) {
          const song::Clip &p = S->tracks[t].clips[i], &q = S->tracks[t].clips[j];
          if (!S->tracks[t].hidden && !S->tracks[t].bus && p.chain < 0 && q.chain < 0 && p.midi && p.len >= 16 && q.len >= 16 && std::fabs(p.start + p.len - q.start) < 1e-6) { ti = (int)t; ca = (int)i; cb = (int)j; break; }
        }
    check(ti >= 0, "two clips that touch");
    if (ti >= 0) {
      const std::string p = S->tracks[ti].clips[ca].id, q = S->tracks[ti].clips[cb].id;
      const ui::ArrView v0 = A->view();
      A->view().x0 = S->tracks[ti].clips[cb].start - 40;
      A->view().y0 = A->rowTop(ti) - 120;
      A->viewChanged();
      settle(0.1);
      const SkRect r = clipWin(ti, ca);
      check(at(r.right() - 3, r.top() + 6).clipId != at(r.right() + 5, r.top() + 6).clipId, "between two clips that touch the pointer reaches both corners");
      for (const std::string& id : {p, q}) {
        A->select({id}, false);
        check(at(r.right() - 5, r.top() + 6).clipId == p && at(r.right() + 6, r.top() + 6).clipId == q, "and the selected clip takes nothing from its neighbour");
      }
      A->select({}, false);
      A->view() = v0;
      A->viewChanged();
      settle(0.1);
    }
  }
  {  // a repeated clip is one clip: its ends pull repeats, the seams inside are no edges
    auto chainIds = [&] { return S->chainOf(pid); };
    auto win = [&](const std::string& id) { int a, b; S->findClip(id, a, b); return clipWin(a, b); };
    auto undo = [&] { app.key({true, false, Key::Z, kPrimary}); };
    SkRect e = win(chainIds().back());
    drag(e.right() - 2, e.bottom() - 4, e.right() - 2 - 12 * 8, e.bottom() - 4);
    std::vector<std::string> ch = chainIds();
    check(ch.size() == 3 && std::fabs(clipOf(ch[0])->len - 20) < .01 && std::fabs(clipOf(ch[2])->len - 20) < .01 && std::fabs(clipOf(ch[2])->start - 40) < .01, "the edge below the corner resizes every repeat, three stay three (" + std::to_string(clipOf(ch[0])->len) + ")");
    undo();
    ch = chainIds();
    check(ch.size() == 3 && clipOf(ch[0])->len == 24, "one undo step for the resize");
    e = win(pid);
    drag(e.right() - 2, e.bottom() - 4, e.right() - 2 + 16 * 8, e.bottom() - 4);
    ch = chainIds();
    check(ch.size() == 3 && clipOf(ch[0])->start == 16 && clipOf(ch[2])->start == 64 && clipOf(ch[0])->len == 24, "a drag at a seam moves the whole repeated clip");
    A->select({}, false);
    e = win(ch[0]);
    const double off0 = clipOf(ch[0])->off;
    drag(e.left() + 2, e.bottom() - 4, e.left() + 2 + 12 * 8, e.bottom() - 4);
    ch = chainIds();
    check(ch.size() == 3 && std::fabs(clipOf(ch[0])->start - 28) < .01 && std::fabs(clipOf(ch[0])->len - 20) < .01 && std::fabs(clipOf(ch[0])->off - off0 - 4) < .01, "the left edge resizes every repeat too, the end stays (" + std::to_string(clipOf(ch[0])->start) + ")");
    undo();
    ch = chainIds();
    e = win(ch[0]);
    drag(e.left() + 2, e.top() + 8, e.left() + 2 - 8 * 8, e.top() + 8);
    ch = chainIds();
    const song::Clip* f = clipOf(ch[0]);
    check(ch.size() == 4 && f->start == 8 && std::fabs(f->len - 8) < .01 && std::fabs(f->off - clipOf(ch[1])->off - 16) < .01, "the left end pulls out repeats to the left, the new one cut in step (" + std::to_string(ch.size()) + " repeats)");
    check(A->sel.size() == 4, "and the whole chain is selected");
    e = win(ch[0]);
    drag(e.left() + 2, e.top() + 8, e.left() + 2 + 20 * 8, e.top() + 8);
    ch = chainIds();
    check(ch.size() == 3 && clipOf(ch[0])->start == 28 && std::fabs(clipOf(ch[0])->len - 12) < .01 && clipOf(ch[1])->start == 40, "pushed back in, it cuts the first repeat");
    undo(); undo(); undo();
    ch = chainIds();
    check(ch.size() == 3 && clipOf(ch[0])->start == 0, "one undo step for each pull");
    // an edit in one repeat shows in all, and never pushes a repeat past its seam
    S->setClipNotes(ch[1], {{1, 40, .8, 60}}, false, "Edit notes");
    ch = chainIds();
    check(ch.size() == 3 && clipOf(ch[0])->notes.size() == 1 && clipOf(ch[2])->notes.size() == 1 && clipOf(ch[1])->len == 24, "notes edited in one repeat change in all of them");
    undo();
    // one repeat on its own: its neighbours stay clips, nothing is taken along
    auto run = [&](const std::string& id, const std::string& label) {
      const SkRect q = win(id);
      app.pointer({PointerEvent::Move, q.centerX(), q.top() + 8});
      app.pointer({PointerEvent::Down, q.centerX(), q.top() + 8, 1, 1, 0});
      app.pointer({PointerEvent::Up, q.centerX(), q.top() + 8, 1, 1, 0});
      settle(0.1);
      if (app.ui().layers().empty()) return false;
      for (auto& row : app.ui().layers().back()->children())
        if (row->describe() == label) {
          const SkRect m = row->winRect();
          app.pointer({PointerEvent::Move, m.centerX(), m.centerY()});
          app.pointer({PointerEvent::Down, m.centerX(), m.centerY(), 0, 1, 0});
          app.pointer({PointerEvent::Up, m.centerX(), m.centerY(), 0, 1, 0});
          settle(0.1);
          return true;
        }
      return false;
    };
    A->select({ch[1]}, false);
    check(run(ch[1], "Make this repeat a single clip"), "the menu can make one repeat a single clip");
    check(A->sel.size() == 1 && S->chainOf(ch[1]).size() == 1 && clipOf(ch[1])->link.empty() && S->chainOf(ch[0]).size() == 1, "it is on its own then, and no longer linked");
    S->setClipNotes(ch[1], {{1, 1, .8, 60}}, false, "Edit notes");
    check(clipOf(ch[0])->notes.size() != 1, "its notes are its own");
    undo(); undo();
    A->select({ch[1]}, false);
    check(chainIds().size() == 3 && run(ch[1], "Make all repeats separate clips") && chainIds().size() == 1 && !clipOf(ch[0])->link.empty(), "or all of them separate clips, still linked");
    undo();
    check(chainIds().size() == 3, "undo joins them again");
  }
  // a click on a repeat selects the whole chain; Delete deletes it; undo brings it back
  A->select({pid}, false);
  check((int)A->sel.size() == 3, "selecting a repeat selects its chain");
  app.key({true, false, Key::Delete, 0});
  check(S->tracks[pad].clips.size() == padN - 1, "Delete removes the chain (" + std::to_string(S->tracks[pad].clips.size()) + ")");
  app.key({true, false, Key::Z, kPrimary});
  app.key({true, false, Key::Z, kPrimary});
  app.key({true, false, Key::Z, kPrimary});
  check(S->tracks[pad].clips.size() == padN && std::fabs(clipOf(pid)->len - 32) < 1e-9, "three undos: back to the original clip");
  // split at the playhead, then glue
  A->select({pid}, false);
  A->locate(16);
  app.key({true, false, Key::S, kShift});
  check(S->tracks[pad].clips.size() == padN + 1 && std::fabs(clipOf(pid)->len - 16) < 1e-9, "Cmd/Ctrl+E splits at the playhead");
  std::vector<std::string> two;
  for (const song::Clip& c : S->tracks[pad].clips) if (c.start < 32) two.push_back(c.id);
  A->select(two, false);
  app.key({true, false, Key::J, kPrimary});
  check(S->tracks[pad].clips.size() == padN && clipOf(pid) && std::fabs(clipOf(pid)->len - 32) < 1e-9, "Cmd/Ctrl+J glues the two halves");
  // the scissors tool
  A->setTool(ui::ArrangeScreen::Tool::Scissors);
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  press(cr.left() + 8 * 8, cr.centerY());
  release(cr.left() + 8 * 8, cr.centerY());
  check(S->tracks[pad].clips.size() == padN + 1 && std::fabs(clipOf(pid)->len - 8) < 1e-9, "the scissors cut where clicked");
  A->setTool(ui::ArrangeScreen::Tool::Pointer);
  app.key({true, false, Key::Z, kPrimary});
  // Shift-drag copies
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  A->select({}, false);
  A->locate(400);  // the playhead away from the clip (its line can be grabbed in the tracks)
  drag(cr.centerX(), cr.centerY(), cr.centerX() + 64 * 8, cr.centerY(), 0, kShift);
  check(S->tracks[pad].clips.size() == padN + 1 && std::fabs(clipOf(pid)->start - 64) < 1e-9, "Shift-drag leaves a copy and moves the clip");
  app.key({true, false, Key::Z, kPrimary});
  check(S->tracks[pad].clips.size() == padN && std::fabs(clipOf(pid)->start) < 1e-9, "one undo takes the copy away too");
  // Alt: a click cuts there, a drag moves without the grid
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  press(cr.left() + 8 * 8, cr.centerY(), 0, kAlt);
  release(cr.left() + 8 * 8, cr.centerY(), 0, kAlt);
  check(S->tracks[pad].clips.size() == padN + 1 && std::fabs(clipOf(pid)->len - 8) < 1e-9, "Alt-click cuts the clip there");
  app.key({true, false, Key::Z, kPrimary});
  drag(cr.centerX(), cr.centerY(), cr.centerX() + 21, cr.centerY(), 0, kAlt);
  check(S->tracks[pad].clips.size() == padN && std::fabs(clipOf(pid)->start - 21 / 8.0) < 0.01, "Alt-drag moves it off the grid, no copy (" + std::to_string(clipOf(pid)->start) + ")");
  app.key({true, false, Key::Z, kPrimary});
  // the scissors' line cuts every clip it is pulled across; Esc leaves everything whole
  {
    auto clips = [&] { size_t n = 0; for (const song::Track& t : S->tracks) n += t.clips.size(); return n; };
    A->setTool(ui::ArrangeScreen::Tool::Scissors);
    SkRect w = A->timeline()->winRect();
    A->view().y0 = 0;
    A->viewChanged();
    frame();
    const float x = w.left() + 72 * 8, y1 = w.top() + A->rowTop(1) + 20, y2 = w.top() + A->rowTop(2) + 20;
    size_t n = clips();
    int crossed = 0;
    for (int t : {1, 2}) for (const song::Clip& c : S->tracks[t].clips) crossed += c.start < 72 && c.start + c.len > 72;
    press(x, y1);
    app.pointer({PointerEvent::Move, x, y2, 0, 1, 0});
    frame();
    shot("scissors-line");
    app.key({true, false, Key::Escape, 0});
    release(x, y2);
    check(clips() == n && A->tool == ui::ArrangeScreen::Tool::Scissors, "Esc while pulling the scissors' line cuts nothing");
    drag(x, y1, x, y2);
    check(crossed == 2 && clips() == n + 2, "the scissors cut every clip the line crosses, on letting go (" + std::to_string(clips() - n) + ")");
    app.key({true, false, Key::Z, kPrimary});
    A->setTool(ui::ArrangeScreen::Tool::Pointer);
    check(clips() == n, "one undo puts them back together");
    A->view().y0 = A->rowTop(pad) - 120;
    A->viewChanged();
    frame();
  }
  // move to another track (down one row)
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  drag(cr.centerX(), cr.centerY(), cr.centerX(), cr.centerY() - A->rowHeight(pad));
  { int a, b; S->findClip(pid, a, b); check(a == pad - 1, "dragging up moves the clip to the track above"); }
  app.key({true, false, Key::Z, kPrimary});
  // right-drag box selects every clip it touches
  SkRect tw = A->timeline()->winRect();
  A->view().y0 = 0;
  A->viewChanged();
  frame();
  drag(tw.left() + 60 * 8, tw.top() + A->rowTop(1) + 10, tw.left() + 140 * 8, tw.top() + A->rowTop(3) + 10, 1);
  check(A->sel.size() >= 4, "a right-drag box selects the clips it touches (" + std::to_string(A->sel.size()) + ")");
  // empty space: a click clears the selection and nothing else, a drag moves the view, letting go in motion glides on
  {
    static double* handNow;
    handNow = &now;
    ui::ArrTimeline::handClock = [] { return *handNow; };
    A->view().ppb = 8; A->view().x0 = 40; A->view().y0 = 200;
    A->viewChanged();
    frame();
    auto empty = [&]() -> SkPoint {
      SkRect w = A->timeline()->winRect();
      for (float y = 40; y < w.height() - 40; y += 12)
        for (float x = 200; x < w.width() - 200; x += 16)
          if (A->timeline()->hitAt({x, y}).clip < 0 && A->timeline()->hitAt({x + 24, y}).clip < 0 && A->timeline()->hitAt({x, y}).track > 0 && !S->tracks[A->timeline()->hitAt({x, y}).track].bus) return {w.left() + x, w.top() + y};
      return {0, 0};
    };
    SkPoint q = empty();
    check(q.x() > 0, "there is empty space to test on");
    const double cur = A->cursor();
    const int st = A->selTrack;
    press(q.x(), q.y());
    release(q.x(), q.y());
    check(A->sel.empty() && A->cursor() == cur && A->selTrack == st, "a click on empty space only clears the selection");
    double x0 = A->view().x0;
    float y0 = A->view().y0;
    press(q.x(), q.y());
    for (int i = 1; i <= 8; ++i) { app.pointer({PointerEvent::Move, q.x() - 10 * i, q.y() - 5 * i, 0, 1, 0}); frame(); }
    check(std::fabs(A->view().x0 - x0 - 10) < 0.01 && std::fabs(A->view().y0 - y0 - 40) < 0.01, "dragging empty space moves the view with the hand");
    const double x1 = A->view().x0;
    release(q.x() - 80, q.y() - 40);
    settle(0.3);
    const double x2 = A->view().x0;
    check(x2 > x1 + 5 && A->view().y0 > y0 + 60, "let go in motion it glides on (" + std::to_string(x2 - x1) + " beats)");
    app.pointer({PointerEvent::Move, q.x(), q.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, q.x(), q.y(), 2, 1, 0});
    app.pointer({PointerEvent::Up, q.x(), q.y(), 2, 1, 0});
    const double x3 = A->view().x0;
    settle(0.3);
    check(A->view().x0 == x3, "any press stops the glide");
    q = empty();
    press(q.x(), q.y());
    for (int i = 1; i <= 8; ++i) { app.pointer({PointerEvent::Move, q.x() + 10 * i, q.y(), 0, 1, 0}); frame(); }
    now += 0.2;
    const double x4 = A->view().x0;
    release(q.x() + 80, q.y());
    settle(0.3);
    check(A->view().x0 == x4, "held still before letting go: no glide");
    // a double-click on empty space of an instrument track: a new clip there, open in the note editor
    q = empty();
    const int nt0 = A->timeline()->hitAt({q.x() - A->timeline()->winRect().left(), q.y() - A->timeline()->winRect().top()}).track;
    const size_t nc = S->tracks[nt0].clips.size();
    press(q.x(), q.y()); release(q.x(), q.y());
    press(q.x(), q.y(), 0, 0, 2); release(q.x(), q.y());
    check(S->tracks[nt0].clips.size() == nc + 1 && A->pianoRoll()->isOpen(), "a double-click on empty space makes a clip and opens it");
    A->pianoRoll()->close();
    app.key({true, false, Key::Z, kPrimary});
    check(S->tracks[nt0].clips.size() == nc, "one undo takes it away");
    settle(0.3);
    // the lower edge of a header: every track taller, the dragged row's middle stays
    A->view().y0 = 200;
    A->viewChanged();
    frame();
    SkRect hw = A->headers()->winRect();
    const int row = 5;
    const float s0 = A->trackScale(), mid = A->rowTop(row) + A->rowHeight(row) / 2 - A->view().y0, edge = hw.top() + A->rowTop(row) + A->rowHeight(row) - A->view().y0 - 2;
    app.pointer({PointerEvent::Move, hw.left() + 60, edge, 0, 1, 0});
    frame();
    shot("track-edge");
    drag(hw.left() + 60, edge, hw.left() + 60, edge + 20);
    check(std::fabs(A->trackScale() - s0 * (74 + 40) / 74) < 0.02 && std::fabs(A->rowTop(row) + A->rowHeight(row) / 2 - A->view().y0 - mid) < 1.5, "dragging a header's lower edge makes all tracks taller around it (" + std::to_string(A->trackScale()) + ")");
    shot("track-taller");
    A->setTrackScale(0.6f);
    frame();
    shot("track-lower");
    A->setTrackScale(1);
    // a track dragged by its header: the list changes under the hand, one undo step
    {
      A->view().y0 = 0;
      A->viewChanged();
      frame();
      auto ids = [&] { std::string l; for (const song::Track& t : S->tracks) l += t.id + "/" + t.grp + " "; return l; };
      const std::string before = ids(), kick = S->tracks[1].id, bass = S->tracks[2].id, grp = S->tracks[0].id;
      check(S->tracks[1].grp == grp && S->tracks[2].grp == grp && S->tracks[3].group, "two tracks in a group, then another group");
      const float hx = hw.left() + 90, y1 = hw.top() + A->rowTop(1) + 12;
      press(hx, y1);
      for (int i = 1; i <= 5; ++i) { app.pointer({PointerEvent::Move, hx, y1 + 12.f * i, 0, 1, 0}); frame(); }
      check(S->tracks[2].id == kick && S->tracks[1].id == bass && A->heldRow == 2, "the order changes while the track is held");
      check(std::fabs(A->rowTop(2) + A->shiftOf(2) - (A->rowTop(1) + 60)) < 1 && A->shiftOf(1) > 0 && A->shiftOf(1) < A->rowHeight(1), "it stays under the hand and the other row slides past");
      shot("track-drag");
      release(hx, y1 + 60);
      settle(0.4);
      check(S->tracks[2].id == kick && S->tracks[2].grp == grp && A->heldRow < 0 && A->shiftOf(2) == 0 && A->selTrack == 2, "let go it settles in its new place");
      app.key({true, false, Key::Z, kPrimary});
      check(ids() == before, "one undo puts it back");
      press(hx, y1);
      for (int i = 1; i <= 5; ++i) { app.pointer({PointerEvent::Move, hx, y1 + 12.f * i, 0, 1, 0}); frame(); }
      app.key({true, false, Key::Escape, 0});
      release(hx, y1 + 60);
      settle(0.3);
      check(ids() == before && A->heldRow < 0, "Esc puts it back");
      const float y2 = hw.top() + A->rowTop(2) + 12;
      drag(hx, y2, hx - 60, y2 + 4);
      settle(0.3);
      check(S->tracks[2].id == bass && S->tracks[2].grp.empty(), "at the group's lower end, moving left takes it out");
      drag(hx, y2, hx + 60, y2 + 4);
      settle(0.3);
      check(S->tracks[2].id == bass && S->tracks[2].grp == grp, "and moving right puts it in again");
      // a whole group, past the next one
      const int n1 = 3;
      const float y0 = hw.top() + A->rowTop(0) + 12, to = A->rowTop(n1 + 3) - A->rowTop(0) + 20;
      press(hx, y0);
      for (int i = 1; i <= 12; ++i) { app.pointer({PointerEvent::Move, hx, y0 + to * i / 12, 0, 1, 0}); frame(); }
      shot("group-drag");
      check(A->heldRows == 3, "a group is dragged with its tracks");
      app.key({true, false, Key::Escape, 0});
      release(hx, y0 + to);
      settle(0.3);
      check(ids() == before, "and goes back whole on Esc");
      app.key({true, false, Key::Z, kPrimary});
      app.key({true, false, Key::Z, kPrimary});
      settle(0.2);
      check(ids() == before, "the song is as it was");
    }
    // double-clicks on a header: its devices; with the right button: its channel in the Mixer
    int opened = -1;
    auto was = A->onEditTrack;
    A->onEditTrack = [&](int t) { opened = t; };
    A->view().y0 = 0;
    A->viewChanged();
    frame();
    const float ny = hw.top() + A->rowTop(2) + 12;
    press(hw.left() + 90, ny); release(hw.left() + 90, ny);
    press(hw.left() + 90, ny, 0, 0, 2); release(hw.left() + 90, ny);
    check(opened == 2, "a double-click on a header opens its devices");
    {
      auto run = A->runCmd;
      std::string cmd;
      A->runCmd = [&](const std::string& id) { cmd = id; };
      opened = -1;
      press(hw.left() + 90, ny, 0, kAlt); release(hw.left() + 90, ny);
      press(hw.left() + 90, ny, 0, kAlt, 2); release(hw.left() + 90, ny);
      check(cmd == "track.rename" && opened == -1 && A->selTrack == 2, "Alt and a double-click on it renames the track");
      A->runCmd = run;
    }
    A->onEditTrack = was;
    press(hw.left() + 90, ny, 1); release(hw.left() + 90, ny, 1);
    press(hw.left() + 90, ny, 1, 0, 2); release(hw.left() + 90, ny, 1);
    settle(0.2);
    check(!A->mixer()->hidden() && A->mixer()->focused(2), "a double right-click opens the Mixer at its channel");
    shot("header-to-mixer");
    settle(1.8);
    check(!A->mixer()->focused(2), "its light goes out again");
    A->toggleMixer();
    settle(0.2);
    A->view().x0 = 0; A->view().y0 = 0;
    A->viewChanged();
  }
  // a clip let go below the last track: a new track with the same instrument, in one undo step
  {
    A->view().ppb = 8; A->view().x0 = 0; A->view().y0 = 1e6f;
    A->viewChanged();
    frame();
    int src = -1, ci = -1;
    for (int t = (int)S->tracks.size() - 1; t >= 0 && src < 0; --t)
      for (int k = 0; k < (int)S->tracks[t].clips.size(); ++k) {
        const SkRect r = clipWin(t, k), w = A->timeline()->winRect();
        if (S->tracks[t].kind == "inst" && S->tracks[t].clips[k].midi && r.centerX() > w.left() + 20 && r.centerX() < w.right() - 40 && r.centerY() > w.top() + 10 && r.centerY() < w.bottom() - 10) { src = t; ci = k; break; }
      }
    check(src >= 0, "a MIDI clip in view to drag");
    if (src >= 0) {
      const size_t nt = S->tracks.size(), nc = S->tracks[src].clips.size();
      const std::string id = S->tracks[src].clips[ci].id, sid = S->tracks[src].id;
      const SkRect r = clipWin(src, ci);
      const float yb = A->timeline()->winRect().top() + A->masterTop() - A->view().y0 + 20;
      auto pull = [&] {
        press(r.centerX(), r.centerY());
        for (int i = 1; i <= 6; ++i) { app.pointer({PointerEvent::Move, r.centerX(), r.centerY() + (yb - r.centerY()) * i / 6, 0, 1, 0}); frame(); }
      };
      pull();
      shot("ghost-track");
      check(S->tracks.size() == nt && S->tracks[src].clips.size() == nc, "nothing is made while the clip is held");
      release(r.centerX(), yb);
      check(S->tracks.size() == nt + 1 && S->tracks.back().kind == "inst" && S->tracks.back().clips.size() == 1 && S->tracks.back().clips[0].id == id &&
                S->tracks[src].clips.size() == nc - 1 && A->selTrack == (int)nt,
            "a clip let go below the last track gets a new track of its own");
      check(S->trackValue((int)nt).get("inst").isObj(), "the new track plays the same instrument");
      app.key({true, false, Key::Z, kPrimary});
      check(S->tracks.size() == nt && S->tracks[src].clips.size() == nc && S->tracks[src].id == sid, "one undo takes the track away and puts the clip back");
    }
    A->view().x0 = 0; A->view().y0 = 0;
    A->viewChanged();
  }
  // copy / paste at the play position
  size_t kick = S->tracks[1].clips.size();
  A->select({S->tracks[1].clips[0].id}, false);
  A->selTrack = 1;
  A->locate(2000);
  app.key({true, false, Key::C, kPrimary});
  app.key({true, false, Key::V, kPrimary});
  check(S->tracks[1].clips.size() == kick + 1 && std::fabs(S->tracks[1].clips.back().start - 2000) < 1e-9, "copy and paste put a copy at the play position");
  app.key({true, false, Key::Z, kPrimary});
  A->locate(0);
  // arrow keys nudge the selection (a grid step that follows the zoom)
  A->select({pid}, false);
  app.key({true, false, Key::Right, 0});
  check(clipOf(pid)->start > 0.2, "Right nudges the selected clip later (" + std::to_string(clipOf(pid)->start) + ")");
  app.key({true, false, Key::Z, kPrimary});
  {  // the waves' low / mid / high tint
    std::vector<float> x(48000 * 3);
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.6f * (float)std::sin(6.283185307 * (i < 48000 ? 60.0 : i < 96000 ? 900.0 : 8000.0) * (double)i / 48000);
    const auto tn = song::toneOf(x, {}, 48000, 300);
    check(tn.size() == 300 && tn[50] < 60 && tn[150] > 90 && tn[150] < 170 && tn[250] > 215,
          "60 Hz, 900 Hz and 8 kHz are low, mid and high (" + std::to_string(tn[50]) + " " + std::to_string(tn[150]) + " " + std::to_string(tn[250]) + ")");
  }
  // fades on an audio clip: drag the fade-in dot (on an audio track the test adds: the .audiolab has no recordings)
  {
    fm::Tx t = S->store().begin("Add audio track");
    fm::Value tr, cl;
    std::string err;
    fm::json::read(R"({"id":"tstaud01","kind":"audio","name":"Vocals","color":"#e07a5f","clips":[{"id":"aud1","name":"Vocal","start":0,"len":16,"off":0,"dur":20,"buf":"b1"}]})", tr, err);
    t.insert({fm::Seg::key(fm::key("tracks"))}, (uint32_t)S->tracks.size(), tr);
    t.commit();
    A->edited();
  }
  int voc = S->trackIndex("tstaud01");
  check(voc >= 0 && !S->tracks[voc].clips[0].midi, "the test's audio track is there");
  A->view().y0 = std::max(0.f, A->rowTop(voc) - 100);
  A->viewChanged();
  frame();
  std::string vid = S->tracks[voc].clips[0].id;
  cr = clipWin(voc, 0);
  app.pointer({PointerEvent::Move, cr.centerX(), cr.top() + 8});
  frame();
  shot("edit-audio-corners");
  drag(cr.left() + 20, cr.top() + 22, cr.left() + 20 + 4 * 8, cr.top() + 22);
  check(clipOf(vid)->fi > 3, "dragging the fade-in dot makes a fade (" + std::to_string(clipOf(vid)->fi) + " beats)");
  // the fade's curve and the clip's gain, each one undo step; a double-click puts them back
  A->setTrackScale(1.6f);
  A->view().y0 = std::max(0.f, A->rowTop(voc) - 100);
  A->viewChanged();
  frame();
  cr = clipWin(voc, 0);
  {
    const float fx = cr.left() + float(clipOf(vid)->fi * 8 / 2), fy = cr.bottom() - (cr.height() - 16) / 2;
    drag(fx, fy, fx, fy - 20);
    check(clipOf(vid)->fic > 0.3, "dragging the middle of a fade bends it (" + std::to_string(clipOf(vid)->fic) + ")");
    const float gy = ui::ArrTimeline::gainY(cr, 0);
    drag(cr.centerX(), gy, cr.centerX(), gy + 25);
    check(clipOf(vid)->gain < -3, "dragging the gain handle turns the clip down (" + std::to_string(clipOf(vid)->gain) + " dB)");
    app.pointer({PointerEvent::Move, cr.centerX(), cr.centerY(), 0, 1, 0});
    frame();
    shot("clip-handles");
    const float gy2 = ui::ArrTimeline::gainY(cr, clipOf(vid)->gain);
    press(cr.centerX(), gy2, 0, 0, 2); release(cr.centerX(), gy2);
    check(clipOf(vid)->gain == 0, "a double-click on it puts the gain back to 0 dB");
  }
  A->setTrackScale(1);
  A->view().y0 = std::max(0.f, A->rowTop(voc) - 100);
  A->viewChanged();
  frame();
  // warp on, then drag its end marker
  check(S->setWarp(vid, true, nullptr, false) && clipOf(vid)->warpOn && clipOf(vid)->warp.size() == 2, "Warp turns on with two markers");
  A->edited();
  frame();
  shot("edit-audio-fade-warp");
  A->view().y0 = 0;
  A->viewChanged();
  // groups: fold from the header arrow, the members take no room
  SkRect hw2 = A->headers()->winRect();
  SkRect fr = A->headers()->foldRect(0);
  float h0 = A->contentHeight();
  press(hw2.left() + fr.centerX(), hw2.top() + fr.centerY());
  release(hw2.left() + fr.centerX(), hw2.top() + fr.centerY());
  check(S->tracks[0].fold && S->tracks[1].hidden && A->contentHeight() < h0, "the group's arrow folds it");
  frame(); frame(); frame();
  const float slid = A->shiftOf(3);
  shot("group-folding");
  settle(0.3);
  check(slid > 1 && slid < h0 - A->contentHeight() && A->shiftOf(3) == 0, "the rows below slide up over it (" + std::to_string(slid) + ")");
  press(hw2.left() + fr.centerX(), hw2.top() + fr.centerY());
  release(hw2.left() + fr.centerX(), hw2.top() + fr.centerY());
  check(!S->tracks[0].fold && !S->tracks[1].hidden, "and unfolds it");
  settle(0.3);
  // drag a track into a group: the Impact (no group) between the FX group's Riser and Reverse crash
  A->view().y0 = A->rowTop(20);
  A->viewChanged();
  frame();
  int imp = S->trackIndex("bh1h8qgo");
  float iy = hw2.top() + A->rowTop(imp) - A->view().y0 + 10, ty = hw2.top() + A->rowTop(24) - A->view().y0 + 4;
  drag(hw2.left() + 60, iy, hw2.left() + 60, ty);
  imp = S->trackIndex("bh1h8qgo");
  check(imp == 24 && S->tracks[imp].grp == "9711k58u", "dragging a track between a group's tracks puts it in the group (" + std::to_string(imp) + ")");
  app.key({true, false, Key::Z, kPrimary});
  check(S->trackIndex("bh1h8qgo") == 25 && S->tracks[25].grp.empty(), "undo puts it back");
  // archive a track and bring it back
  size_t nt = S->tracks.size();
  check(S->archiveTrack(S->trackIndex("bh1h8qgo")) && S->tracks.size() == nt - 1 && S->arch.size() == 1, "Archive takes the track out into S.arch");
  A->edited();
  check(S->restoreArchive(S->arch[0].id) && S->tracks.size() == nt && S->trackIndex("bh1h8qgo") == 25 && S->arch.empty(), "Bring back puts it where it was");
  A->edited();
  // automation: a volume lane on the Pad, drawn with the pencil
  A->view().y0 = A->rowTop(pad) - 120;
  A->viewChanged();
  frame();
  std::string lane = "p:t:" + S->tracks[pad].id + ":vol";
  check(S->showLane(pad, lane, true), "the Pad gets a Volume lane");
  A->edited(false);
  float lt = tw.top() + A->laneTop(pad, 0) - A->view().y0;
  drag(tw.left() + 8, lt + 6, tw.left() + 32 * 8, lt + A->view().laneH - 6);
  auto pa = S->pauto.find("t:" + S->tracks[pad].id + ":vol");
  check(pa != S->pauto.end() && pa->second.size() >= 2 && pa->second.front().v > pa->second.back().v, "the pencil draws a falling line");
  check(S->autoListJson().find("\"k\":\"vol\"") != std::string::npos, "the lane goes to the engine's automation list");
  A->locate(16);
  frame();
  A->play(16);
  for (int i = 0; i < 5; ++i) frame();
  A->stop();
  frame();
  check(A->liveValues.count(S->tracks[pad].id + "|" + lane) > 0, "the live value line reads the lane at the playhead");
  {  // the header's volume: the lane's points are the fader's travel, and a lane that is switched off says nothing
    const std::string pid = lane.substr(2);
    song::Knob k = song::findKnob(S->value().get("tracks"), pid);
    auto shown = [&] { return A->hdrState(pad, ui::HpVol).vol; };
    auto due = [&](double b) { return k.real(song::ptsAt(S->pauto.at(pid), b, 0)); };
    check(std::fabs(shown() - due(A->playBeat())) < 1e-6, "the track header shows the automated volume in dB");
    const double at = A->playBeat();
    A->locate(2);
    check(std::fabs(shown() - due(2)) < 1e-6 && std::fabs(due(2) - due(at)) > 1e-3, "it follows the playhead while the song stands");
    {  // a change made in the Mixer or a track header shows in the strip beside the devices at once
      dev::TrackStrip* st = app.devicesDock()->strip();
      const int ti = A->selTrack;
      const double was = S->tracks[ti].pan;
      const bool mute = S->tracks[ti].mute;
      S->setTrackNum(ti, "pan", was > 0 ? -0.5 : 0.5);
      A->mixer()->commit(false);
      check(std::fabs(st->pan() - (was > 0 ? -0.5 : 0.5)) < 0.01, "the strip beside the devices follows the Mixer (" + std::to_string(st->pan()) + ")");
      A->toggleTrack(ti, "mute");
      check(st->muted() == !mute, "and Mute in a track header");
      A->toggleTrack(ti, "mute");
      S->setTrackNum(ti, "pan", was);
      A->mixer()->commit(false);
      check(st->muted() == mute && std::fabs(st->pan() - was) < 0.01, "and back");
    }
    {  // the strip beside the devices shows the same number, and its wheel goes on from there
      const int was = A->selTrack;
      A->selectTrack(pad);
      frame();
      dev::TrackStrip* st = app.devicesDock()->strip();
      check(std::fabs(st->vol() - due(2)) < 0.01, "the track strip beside the devices shows it too");
      A->locate(at);
      check(std::fabs(st->vol() - due(at)) < 0.01, "and follows the playhead");
      const double own = S->tracks[pad].vol;
      st->onNum("vol", 0.5, true);
      check(S->laneOff(pid) && std::fabs(S->tracks[pad].vol - 0.5) < 1e-9 && std::fabs(st->vol() - 0.5) < 1e-6, "turned there, its lane goes off and the volume stays where it was put");
      for (int i = 0; i < 4 && S->laneOff(pid); ++i) A->undo();
      check(!S->laneOff(pid) && std::fabs(S->tracks[pad].vol - own) < 1e-9, "undo brings back both");
      A->selectTrack(was);
      frame();
    }
    A->locate(at);
    S->setLaneOff(pad, lane, true);
    check(S->laneOff(pid) && shown() == S->tracks[pad].vol && !A->knobLook(pid).on, "a lane switched off leaves the track's own volume");
    S->undo();
    check(!S->laneOff(pid), "and undo switches it on again");
    pa = S->pauto.find(pid);
    frame();
  }
  // a dot: double-click deletes it
  size_t nd = pa->second.size();
  float dx = tw.left() + float(pa->second.back().b * 8), dy = lt + 4 + float(1 - pa->second.back().v) * (A->view().laneH - 8);
  press(dx, dy, 0, 0, 2);
  release(dx, dy);
  pa = S->pauto.find("t:" + S->tracks[pad].id + ":vol");
  check(pa->second.size() == nd - 1, "double-clicking a dot deletes it");
  // a clip envelope lane: the pencil draws inside the clip
  check(S->showLane(pad, "vol", true), "the Pad gets the clip Volume envelope lane");
  A->edited(false);
  float et = tw.top() + A->laneTop(pad, 1) - A->view().y0;
  drag(tw.left() + 2 * 8, et + 6, tw.left() + 20 * 8, et + A->view().laneH - 8);
  check(clipOf(pid)->env.count("vol") && clipOf(pid)->env.at("vol").size() >= 2, "the clip got a Volume envelope");
  shot("edit-lanes");
  // lane ✕ with archive, then back
  check(S->removeLane(pad, lane, true) && S->arch.size() == 1 && S->arch[0].kind == "auto" && !S->pauto.count("t:" + S->tracks[pad].id + ":vol"), "the lane's ✕ can archive the automation");
  A->edited(false);
  check(S->restoreArchive(S->arch[0].id) && S->pauto.count("t:" + S->tracks[pad].id + ":vol"), "the archived automation comes back to its lane");
  A->edited(false);
  // loop drawing in the ruler's loop strip
  SkRect rw = A->ruler()->winRect();
  A->locate(100);  // the playhead away from where the loop is drawn (its marker can be grabbed)
  S->setLoop(false, 0, 0);  // no loop yet: a sideways drag anywhere on the ruler draws one
  drag(rw.left() + 16 * 8, rw.top() + 21, rw.left() + 48 * 8 + 2, rw.top() + 21);
  check(S->loopOn && std::fabs(S->loopA - 16) < 1e-9 && std::fabs(S->loopB - 48) < 0.3, "dragging on the ruler draws the loop (" + std::to_string(S->loopA) + ".." + std::to_string(S->loopB) + ")");
  {  // the web app's ruler gestures (task LPD / LGL)
    drag(rw.left() + 48 * 8 - 2, rw.top() + 20, rw.left() + 64 * 8, rw.top() + 20);
    check(std::fabs(S->loopB - 64) < 0.3 && std::fabs(S->loopA - 16) < 1e-9, "the loop's end edge can be dragged (" + std::to_string(S->loopB) + ")");
    drag(rw.left() + 32 * 8, rw.top() + 6, rw.left() + 40 * 8, rw.top() + 6);
    check(std::fabs(S->loopA - 24) < 0.3 && std::fabs(S->loopB - 72) < 0.3, "dragging the loop band moves the whole loop (" + std::to_string(S->loopA) + ".." + std::to_string(S->loopB) + ")");
    press(rw.left() + 40 * 8, rw.top() + 6);
    release(rw.left() + 40 * 8, rw.top() + 6);
    check(!S->loopOn && S->loopB > S->loopA, "a click on the loop band turns looping off");
    press(rw.left() + 40 * 8, rw.top() + 6);
    release(rw.left() + 40 * 8, rw.top() + 6);
    check(S->loopOn, "and on again");
    const double ppb0 = A->view().ppb;
    drag(rw.left() + 300, rw.top() + 20, rw.left() + 300, rw.top() + 60);
    check(A->view().ppb > ppb0 * 1.3, "dragging down on the ruler zooms in (" + std::to_string(A->view().ppb) + ")");
    A->view().ppb = ppb0;
    A->viewChanged();
    frame();
    shot("ruler-loop");
    app.pointer({PointerEvent::Move, rw.left() + 40 * 8, rw.top() + 6});
    app.pointer({PointerEvent::Down, rw.left() + 40 * 8, rw.top() + 6, 1, 1, 0});
    app.pointer({PointerEvent::Up, rw.left() + 40 * 8, rw.top() + 6, 1, 1, 0});
    check(!S->loopOn && S->loopB > S->loopA, "a right-click on the band turns the loop off");
    app.pointer({PointerEvent::Down, rw.left() + 40 * 8, rw.top() + 6, 1, 1, 0});
    app.pointer({PointerEvent::Up, rw.left() + 40 * 8, rw.top() + 6, 1, 1, 0});
    check(!(S->loopB > S->loopA), "a second right-click removes it");
    S->setLoop(true, 16, 48);
    A->engine().setLoop(true, 16, 48);
    frame();
  }
  // ================================================================ stage 7b: shapes, editor, Touch/Latch, warp modes, clip bar
  {
    A->view().x0 = 0;
    A->view().y0 = A->rowTop(pad) - 120;
    A->viewChanged();
    frame();
    const std::string pv = "t:" + S->tracks[pad].id + ":vol";
    std::vector<song::Pt> two(2);
    two[0].b = 0; two[0].v = 1; two[1].b = 32; two[1].v = 0;
    S->setPoints(pad, lane, "", two, false, "test");
    A->autoChanged();
    frame();
    int li = 0;
    for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == lane) li = (int)i;
    float ltop = tw.top() + A->laneTop(pad, li) - A->view().y0, lh = A->view().laneH;
    float mx = tw.left() + float((16 - A->view().x0) * A->view().ppb), my = ltop + 4 + 0.5f * (lh - 8);
    drag(mx, my, mx, my + 30, 0, kPrimary);
    const auto& bp = S->pauto.at(pv);
    check(bp.size() == 2 && bp[0].c < -0.2 && std::fabs(song::ptsAt(bp, 16, 0) - 0.5) > 0.05, "Cmd-dragging a line bends it (c " + std::to_string(bp.empty() ? 0 : bp[0].c) + ")");
    std::vector<song::Pt> sh = S->pauto.at(pv);
    sh[0].s = "st";
    sh[0].c = 0;
    S->setPoints(pad, lane, "", sh, false, "Shape");
    A->autoChanged();
    std::string al = S->autoListJson();
    size_t dotsSent = 0;
    { size_t k = al.find("\"k\":\"vol\",\"pts\":["), e = al.find(']', k); for (size_t i = k; i < e; ++i) dotsSent += al[i] == ','; }
    check(S->pauto.at(pv)[0].s == "st" && dotsSent / 3 > 6, "a Stairs line goes to 421Thalamus baked into plain dots (" + std::to_string(dotsSent / 3 + 1) + ")");
    {
      std::string e2;
      std::string to = out + "/shape.421";
      S->save(to, e2);
      song::Song back;
      back.open(to, e2);
      auto it = back.pauto.find(pv);
      check(it != back.pauto.end() && !it->second.empty() && it->second[0].s == "st", "the shape is kept in the file (the page's s field)");
      S->path = "";
    }
    // right-click on the line opens its shape menu (a menu layer)
    frame();
    press(mx, ltop + 4 + float(1 - song::ptsAt(S->pauto.at(pv), 16, 0)) * (lh - 8), 1);
    release(mx, my, 1);
    shot("edit-shape-menu");
    app.key({true, false, Key::Escape, 0});
    frame();
    // the Automation editor: Sine x4, Apply = one undo step; Flip then Cancel leaves the lane as it was
    A->openAutoEditor(pad, li, "");
    frame();
    check(A->autoEd != nullptr, "the Automation editor opens");
    if (A->autoEd) {
      A->autoEd->r0 = 0; A->autoEd->r1 = 32;
      A->autoEd->gen = "sine";
      A->autoEd->cycles = 4;
      A->autoEd->apply();
      frame();
      shot("edit-auto-editor");
      {  // a slider without a read-out: a small number goes along while it is dragged
        ui::Slider* sl = nullptr;
        std::function<void(ui::View*)> find = [&](ui::View* v) {
          if (!sl && v->describe() == "Slider") sl = static_cast<ui::Slider*>(v);
          for (auto& k : v->children()) find(k.get());
        };
        find(A->autoEd);
        check(sl && sl->number, "the editor's sliders show their number while dragged");
        if (sl) {
          const SkRect w = sl->winRect();
          app.pointer({PointerEvent::Move, w.left() + 10, w.centerY()});
          app.pointer({PointerEvent::Down, w.left() + 10, w.centerY(), 0, 1, 0});
          app.pointer({PointerEvent::Move, w.left() + 40, w.centerY(), 0, 1, 0});
          frame();
          shot("slider-number");
          app.pointer({PointerEvent::Move, w.left() + 2, w.centerY(), 0, 1, 0});
          app.pointer({PointerEvent::Up, w.left() + 2, w.centerY(), 0, 1, 0});
        }
      }
      const auto& q = S->pauto.at(pv);
      check(q.size() >= 9 && q[0].s == "sc", "Sine x4 writes the lane live (" + std::to_string(q.size()) + " dots)");
      A->autoEd->finish(true);
      frame();
    }
    check(A->autoEd == nullptr && S->pauto.at(pv).size() >= 9, "Apply keeps it and closes");
    std::vector<song::Pt> kept = S->pauto.at(pv);
    A->openAutoEditor(pad, li, "");
    if (A->autoEd) { A->autoEd->flip = true; A->autoEd->apply(); A->autoEd->finish(false); }
    frame();
    bool same = S->pauto.at(pv).size() == kept.size();
    for (size_t i = 0; same && i < kept.size(); ++i) same = std::fabs(S->pauto.at(pv)[i].v - kept[i].v) < 1e-9;
    check(same, "Cancel puts the lane back");
    A->undo();
    check(S->pauto.at(pv).size() == 2, "one undo takes the editor's work away");
    {  // the whole editor: range, phase, dot shift, ramp, the bend box, Reset, the clip that is clicked
      using R = ui::AutoEditor::Range;
      const std::vector<song::Pt> before = S->pauto.at(pv);
      auto lane = [&](std::vector<song::Pt> p) { S->setPoints(pad, "p:" + pv, "", std::move(p), false, "test"); A->autoChanged(); frame(); };
      auto pt = [](double b, double v) { song::Pt p; p.b = b; p.v = v; return p; };
      auto at = [&](double b) { return song::ptsAt(S->pauto.at(pv), b, 0); };
      auto close = [](double a, double b, double t = 0.015) { return std::fabs(a - b) < t; };
      auto num = [](double v) { char t[24]; std::snprintf(t, sizeof t, "%.3f", v); return std::string(t); };
      auto steps = [&] { return S->history().undoSteps().size(); };
      auto open = [&] { A->openAutoEditor(pad, li, ""); frame(); return A->autoEd; };
      A->select({}, false);
      lane({pt(0, 0.4), pt(16, 0.4), pt(32, 0.6), pt(64, 0.6)});
      S->setLoop(true, 16, 32);
      A->edited(false);
      A->locate(8);
      const size_t s0 = steps();
      ui::AutoEditor* E = open();
      check(E && E->range() == R::Lane && close(E->r0, 0) && close(E->r1, 64), "nothing selected: it starts with the whole lane");
      const bool bars = E->setRange(R::Bars);
      check(bars && close(E->r0, 8) && close(E->r1, 24), "From playhead: four bars from the playhead (" + num(E->r0) + " to " + num(E->r1) + ")");
      E->setBars(2);
      check(close(E->r1, 16), "two bars");
      A->locate(12);
      check(close(E->r0, 12) && close(E->r1, 20), "it goes along with the playhead");
      check(steps() == s0, "choosing a range writes nothing");
      E->setRange(R::Loop);
      E->offset = 0.3;
      E->apply();
      check(close(at(24), 0.8) && close(at(8), 0.4) && close(at(15.9), 0.4) && close(at(33), 0.6) && close(at(60), 0.6), "Offset moves the loop only (" + num(at(24)) + ", " + num(at(15.9)) + ", " + num(at(33)) + ")");
      E->setRange(R::Lane);
      E->apply();
      check(close(at(8), 0.7) && close(at(48), 0.9), "the same controls on the whole lane");
      E->setRange(R::Loop);
      E->apply();
      check(close(at(8), 0.4) && close(at(24), 0.8) && close(at(48), 0.6), "back to the loop: outside it the lane is as it was");
      check(A->undo() && close(at(8), 0.7) && close(E->offset, 0.3) && E->range() == R::Lane, "undo steps back inside the editor, controls too");
      E->reset();
      frame();
      check(E->idle() && close(at(24), 0.5) && S->pauto.at(pv).size() == 4, "Reset: the lane as it was, controls at rest");
      E->setRange(R::Lane);
      E->ramp = 0.3;
      E->apply();
      check(close(at(0), 0.1) && close(at(64), 0.9), "Ramp tilts it (" + num(at(0)) + ", " + num(at(64)) + ")");
      E->reset();
      E->bend = 0.5;
      E->apply();
      check(close(at(32), 0.8, 0.02) && close(at(0), 0.4) && close(at(64), 0.6), "Bend: half way up in the middle, the ends stay (" + num(at(32)) + ")");
      shot("auto-editor-bend");
      E->narrow = 0.8;
      E->apply();
      check(close(at(32), 0.8, 0.03) && close(at(12), 0.4) && close(at(52), 0.6), "Focus makes it narrow (" + num(at(32)) + ", " + num(at(12)) + ")");
      E->bendAt = -1;
      E->apply();
      check(at(6.4) > 0.6 && close(at(32), 0.6), "left in the box: the bend sits on the left (" + num(at(6.4)) + ")");
      E->finish(false);
      frame();
      check(S->pauto.at(pv).size() == 4 && close(at(6.4), 0.4) && steps() == s0, "Cancel leaves no undo step");
      {  // the edge of a range on a bent line: it keeps its course in a few dots, also after many rounds
        const size_t back = steps();
        song::Pt bent = pt(0, 0.2), down = pt(20, 0.8);
        bent.c = 0.45;
        down.c = -0.6;
        const std::vector<song::Pt> P = {bent, down, pt(40, 0.3)};
        lane(P);
        double off = 0;
        const double cut[3][2] = {{9, 27}, {5, 33}, {13, 22}};
        for (auto& c : cut) {
          E = open();
          E->setRange(R::Loop);
          E->r0 = c[0]; E->r1 = c[1];
          E->offset = 0.1;
          E->apply();
          for (double b = 0; b <= 40; b += 0.25) if (b < c[0] - 0.01 || b > c[1] + 0.01) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0)));
          for (double b = c[0] + 0.25; b < c[1]; b += 0.25) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0) - 0.1));
          E->finish(true);
          const size_t n = S->pauto.at(pv).size();
          check(n <= 13 && off < 0.005, "a range that cuts bent lines leaves no rows of dots: " + std::to_string(n) + " dots, off by " + num(off));
          lane(P);
        }
        for (auto& c : cut) { E = open(); E->setRange(R::Loop); E->r0 = c[0]; E->r1 = c[1]; E->offset = 0.05; E->apply(); E->finish(true); }
        check(S->pauto.at(pv).size() <= 30, "nor do three ranges one after another (" + std::to_string(S->pauto.at(pv).size()) + " dots)");
        // rows that an older version left: Simplify in the lane's menu
        std::vector<song::Pt> row;
        for (int k = 0; k < 16; ++k) { const double b = k * 20 / 16.0; row.push_back(pt(b, song::ptsAt(P, b, 0))); }
        row.push_back(down);
        row.push_back(pt(40, 0.3));
        lane(row);
        for (auto& m : A->laneMenuItems(pad, li)) if (m.label == "Simplify" && m.run) { m.run(); break; }
        frame();
        off = 0;
        for (double b = 0; b <= 40; b += 0.25) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0)));
        check(S->pauto.at(pv).size() <= 5 && off < 0.02, "Simplify clears such a row: 18 to " + std::to_string(S->pauto.at(pv).size()) + " dots, off by " + num(off));
        while (steps() > back) A->undo();
      }
      // phase and dot shift on a triangle
      lane({pt(0, 0), pt(8, 1), pt(16, 0)});
      E = open();
      E->phase = 180;  // half a bar = 2 beats later
      E->apply();
      check(close(at(10), 1) && close(at(2), 0) && close(at(0), 0.25), "Phase slides the dots along and wraps round (" + num(at(10)) + ", " + num(at(0)) + ")");
      E->reset();
      E->shift = 0.7;
      E->apply();
      check(S->pauto.at(pv).size() == 3 && close(S->pauto.at(pv)[1].b, 16 * std::sqrt(0.5), 0.01) && close(S->pauto.at(pv)[0].b, 0) && close(S->pauto.at(pv)[2].b, 16), "Shift dots: to the right, the ends stay (" + num(S->pauto.at(pv)[1].b) + ")");
      E->shift = -0.7;
      E->apply();
      check(close(S->pauto.at(pv)[1].b, 4, 0.01), "and to the left (" + num(S->pauto.at(pv)[1].b) + ")");
      E->finish(true);
      frame();
      check(close(S->pauto.at(pv)[1].b, 4, 0.01) && S->undoLabel() == "Automation editor", "Apply keeps it");
      A->undo();
      check(close(S->pauto.at(pv)[1].b, 8, 0.01), "all of it is one undo step");
      {  // every shape stays in the range and between Low and High; Length, Cycles per bar and Hz, Speed ramp; saved shapes
        const std::vector<song::Pt> was = S->pauto.at(pv);
        E = open();
        E->r0 = 0; E->r1 = 16;
        for (const ui::AutoShape& sh : ui::autoShapes()) {
          bool ok = true;
          for (double n : {1.0, 2.5, 7.0}) for (double sp : {0.0, 0.8, -0.8}) for (double cv : {0.0, 0.9, -0.9}) {
            ui::AutoControls c;
            c.gen = sh.id; c.lo = 0.2; c.hi = 0.7; c.speed = sp; c.curve = cv;
            const std::vector<song::Pt> p = ui::autoGenerate(c, 4, 20, n);
            ok = ok && p.size() >= 2 && close(p.front().b, 4) && close(p.back().b, 20);
            for (size_t i = 0; i < p.size(); ++i) ok = ok && p[i].v > 0.199 && p[i].v < 0.701 && (!i || p[i].b >= p[i - 1].b - 1e-9);
            for (int i = 0; i <= 200; ++i) { const double v = song::ptsAt(p, 4 + 16 * i / 200.0, -1); ok = ok && v > 0.19 && v < 0.71; }
          }
          check(ok, std::string("shape ") + sh.name + ": in the range, between Low and High, in order");
        }
        E->cycles = 4;
        E->pickShape("pump");
        check(close(at(0), 0.05) && close(at(1.8), 0.95) && close(at(4.01), 0.05, 0.03), "Pump: down on each beat of the cycle, then up (" + num(at(0)) + ", " + num(at(1.8)) + ")");
        E->pickShape("square");
        E->setUnit(ui::AutoControls::PerBar);
        check(close(E->cycles, 1) && close(at(1), 1) && close(at(3), 0) && close(at(5), 1), "Per bar: the same shape, said another way (" + num(E->cycles) + ")");
        E->cycles = 2;
        E->apply();
        check(close(at(0.5), 1) && close(at(1.5), 0) && close(at(2.5), 1), "2 per bar");
        E->setUnit(ui::AutoControls::Hz);
        check(close(E->cycles, 8 / S->tempo.span(0, 16), 0.02), "Hz follows the tempo (" + num(E->cycles) + ")");
        E->setUnit(ui::AutoControls::InRange);
        check(close(E->cycles, 8), "and back to 8 in the range");
        E->speed = 0.8;
        E->pickShape("sine");
        {
          auto tops = [&](double a, double b) { int n = 0; for (const song::Pt& p : S->pauto.at(pv)) n += p.b >= a && p.b < b && p.v > 0.99; return n; };
          const int l = tops(0, 8), r = tops(8, 16);
          E->speed = -0.8;
          E->apply();
          check(l > r + 2 && tops(8, 16) > tops(0, 8) + 2, "Speed ramp: right = fast first, left = fast at the end (" + std::to_string(l) + ", " + std::to_string(r) + ")");
        }
        E->speed = 0;
        E->pickShape("random");
        const double r1 = at(0.1), r2 = at(2.1);
        ++E->seed;
        E->apply();
        check(!close(r1, at(0.1), 1e-6) || !close(r2, at(2.1), 1e-6), "New random: another pattern");
        // save the range, take it away, load it into another range
        std::string kept;
        const auto p0 = A->pref;
        const auto p1 = A->setPref;
        A->pref = [&](const std::string&) { return kept; };
        A->setPref = [&](const std::string&, const std::string& v) { kept = v; };
        E->pickShape("sawup");
        const double mid = at(1);
        E->openShapes(true);
        frame();
        auto* sw = static_cast<ui::ShapesWindow*>(E->shapesWindow());
        check(sw && sw->shown() == 0, "Save opens the Shapes window");
        if (sw) { sw->field->setValue("My saw"); sw->save(); }
        const auto rd = ui::readShapes(kept);
        check(rd.size() == 1 && rd[0].name == "My saw" && ui::writeShapes(rd) == kept, "the shape is kept and reads back");
        E->reset();
        E->r0 = 0; E->r1 = 32;
        E->openShapes(false);
        frame();
        sw = static_cast<ui::ShapesWindow*>(E->shapesWindow());
        check(sw && sw->shown() == 1 + ui::autoShapes().size() - 1, "Load shows the saved, the standard and the extra ones");
        shot("auto-editor-shapes");
        if (rd.size() == 1) E->pickShape("mine", rd[0].pts);
        check(close(at(2), mid) && close(at(1), mid / 2), "a saved shape fills the new range (" + num(at(2)) + " = " + num(mid) + ")");
        if (sw) { sw->field->setValue("pluck"); sw->field->onChange("pluck"); check(sw->shown() == 1, "search finds one"); }
        for (int i = 0; i < 13 && sw; ++i) sw->save();
        check(ui::readShapes(kept).size() == 12, "twelve are kept");
        if (sw) sw->remove(0);
        check(ui::readShapes(kept).size() == 11, "and one can be removed");
        A->pref = p0;
        A->setPref = p1;
        E->finish(false);
        frame();
        bool back = S->pauto.at(pv).size() == was.size();
        for (size_t i = 0; back && i < was.size(); ++i) back = close(S->pauto.at(pv)[i].v, was[i].v, 1e-9);
        check(back && !A->autoEd, "Cancel closes both windows, the lane is as it was");
      }
      // the bend box and a slider by hand, the window floating over a usable arrangement
      E = open();
      std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& n) -> ui::View* {
        if (v->describe() == n) return v;
        for (auto& k : v->children()) if (ui::View* r = find(k.get(), n)) return r;
        return nullptr;
      };
      const size_t s1 = steps();
      if (ui::View* box = find(E, "Bend box")) {
        const SkRect w = box->winRect();
        press(w.centerX(), w.centerY());
        for (int i = 1; i <= 10; ++i) { app.pointer({PointerEvent::Move, w.centerX() + 3 * i, w.centerY() - 3 * i, 0, 1, 0}); frame(); }
        release(w.centerX() + 30, w.centerY() - 30);
        check(E->bend > 0.4 && E->bendAt > 0.2 && steps() == s1 + 1, "the bend box: up and right, one undo step (" + num(E->bend) + ", " + num(E->bendAt) + ")");
        shot("auto-editor-box");
        app.pointer({PointerEvent::Down, w.centerX() + 30, w.centerY() - 30, 0, 2, 0});
        release(w.centerX() + 30, w.centerY() - 30);
        check(E->idle(), "a double-click puts it back");
      } else check(false, "the bend box is there");
      app.key({true, false, Key::Z, kPrimary});
      frame();
      check(A->autoEd == E && E->bend > 0.4, "Cmd+Z works while the window is open");
      E->finish(false);
      frame();
      // clip envelopes: the window follows the clip that is clicked, and can go back
      std::vector<std::string> ids;
      for (const song::Clip& c : S->tracks[pad].clips) if (c.link.empty() && c.chain < 0) ids.push_back(c.id);
      S->showLane(pad, "vol", true);
      A->edited(false);
      frame();
      int vl = -1;
      for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == "vol") vl = (int)i;
      check(ids.size() >= 2 && vl >= 0, "the Pad has two clips of their own (" + std::to_string(ids.size()) + ")");
      if (ids.size() >= 2 && vl >= 0) {
        for (int i : {0, 1}) S->setPoints(pad, "vol", ids[(size_t)i], {pt(0, 0.5), pt(4, 0.5)}, false, "test");
        A->envelopesChanged();
        auto ev = [&](int i, double b) { const auto* p = S->lanePoints(pad, "vol", ids[(size_t)i]); return p ? song::ptsAt(*p, b, -1) : -1; };
        auto clip = [&](int i) { int t, c; S->findClip(ids[(size_t)i], t, c); return S->tracks[t].clips[c]; };
        const size_t s2 = steps();
        A->select({ids[0]}, false);
        A->openAutoEditor(pad, vl, ids[0]);
        frame();
        E = A->autoEd;
        check(E && E->range() == R::Clip && close(E->r0, clip(0).start) && close(E->r1, clip(0).start + clip(0).len), "a clip's envelope: the range is the clip");
        E->offset = 0.2;
        E->apply();
        check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.5), "it changes this clip only");
        A->select({ids[1]}, false);
        frame();
        check(A->autoEd == E && E->clipId() == ids[1] && close(E->r0, clip(1).start) && E->idle() && close(ev(0, 2), 0.5), "another clip is clicked: the window follows, the first one is as it was");
        check(E->canGoBack(), "its changes are kept aside");
        shot("auto-editor-follow");
        E->goBack();
        frame();
        check(E->clipId() == ids[0] && close(E->offset, 0.2) && close(ev(0, 2), 0.7), "Back to the clip brings them back");
        check(E->setRange(R::Lane), "Whole lane");
        E->apply();
        frame();
        check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.7), "Whole lane: every clip (" + num(ev(1, 2)) + ")");
        E->setRange(R::Clip);
        E->apply();
        check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.5), "back to the clip: the other one is as it was");
        E->finish(true);
        frame();
        check(steps() == s2 + 1, "one undo step (" + std::to_string(steps() - s2) + ")");
        A->undo();
        check(close(ev(0, 2), 0.5), "and it goes back");
        // the song changes under the open window
        A->openAutoEditor(pad, vl, ids[0]);
        frame();
        S->deleteClips({ids[0]});
        A->edited(true);
        frame();
        check(A->autoEd == nullptr, "the clip is deleted: the window closes");
        A->undo();
      }
      // playing: the range follows the playhead without rewriting an untouched lane
      A->openAutoEditor(pad, li, "");
      frame();
      E = A->autoEd;
      if (E) {
        E->setRange(R::Bars);
        const size_t s3 = steps();
        const double was = E->r0;
        E->playheadTo(was + 4, true);
        A->locate(was + 8);
        frame();
        check(close(E->r0, was + 8) && steps() == s3, "the range follows, the song is not touched");
        E->finish(false);
      }
      A->select({}, false);
      S->setLoop(false, 0, 0);
      S->showLane(pad, "vol", false);
      lane(before);
      A->edited(true);
      frame();
    }
    // Touch: hold the Pad's pan while playing; the lane is written, then glides back
    S->setLoop(false, 0, 0);
    A->edited(false);
    A->setAutoRec(fn::ui::ArrangeScreen::AutoRec::Touch);
    check(A->recButton()->on(), "the Auto button shows Touch");
    A->locate(40);
    A->play(40);
    frame();
    A->touchParam(pad, "pan", 0.9, 0);
    for (int i = 0; i < 30; ++i) frame();
    A->touchParam(pad, "pan", 0.2, 1);
    for (int i = 0; i < 30; ++i) frame();
    A->touchParam(pad, "pan", 0.2, 2);
    for (int i = 0; i < 10; ++i) frame();
    A->stop();
    frame();
    const std::string pp = "t:" + S->tracks[pad].id + ":pan";
    auto tp = S->pauto.find(pp);
    bool lanePan = false;
    for (const song::Lane& l : S->tracks[pad].lanes) lanePan = lanePan || l.key == "p:" + pp;
    check(tp != S->pauto.end() && tp->second.size() >= 3 && lanePan, "Touch writes the held pan into a new lane (" + std::to_string(tp == S->pauto.end() ? 0 : tp->second.size()) + " dots)");
    if (tp != S->pauto.end() && !tp->second.empty()) {
      double v41 = song::ptsAt(tp->second, 40.6, 0), vEnd = song::ptsAt(tp->second, tp->second.back().b, 0);
      check(std::fabs(v41 - 0.9) < 0.02 && std::fabs(vEnd - 0.2) < 0.02, "the lane holds 0.9, then 0.2 (" + std::to_string(v41) + ", " + std::to_string(vEnd) + ")");
    }
    check(S->autoListJson().find("\"k\":\"pan\"") != std::string::npos && !A->recording(), "the recorded pan goes to the engine; recording ended on release");
    // Latch with the header's pan arc (real pointer): writing goes on after release until Stop
    A->setAutoRec(fn::ui::ArrangeScreen::AutoRec::Latch);
    A->locate(56);
    A->play(56);
    frame();
    SkRect hwp = A->headers()->winRect(), pr = A->headers()->panRect(pad);
    press(hwp.left() + pr.centerX(), hwp.top() + pr.centerY());
    for (int i = 1; i <= 10; ++i) { app.pointer({PointerEvent::Move, hwp.left() + pr.centerX(), hwp.top() + pr.centerY() - i * 3.f, 0, 1, 0}); frame(); }
    release(hwp.left() + pr.centerX(), hwp.top() + pr.centerY() - 30);
    check(A->recording(), "Latch keeps writing after the knob is let go");
    for (int i = 0; i < 40; ++i) frame();
    double endB = A->beatNow();
    A->stop();
    frame();
    tp = S->pauto.find(pp);
    check(!A->recording() && tp != S->pauto.end() && tp->second.back().b > endB - 0.5 && song::ptsAt(tp->second, endB - 0.3, 0) > 0.7,
          "Stop ends Latch; the lane holds the knob's last value to there (" + std::to_string(tp == S->pauto.end() ? 0 : tp->second.back().b) + ")");
    A->setAutoRec(fn::ui::ArrangeScreen::AutoRec::Off);
    // Read mode: moving an automated knob turns its automation off
    SkRect pr2 = A->headers()->panRect(pad);
    drag(hwp.left() + pr2.centerX(), hwp.top() + pr2.centerY(), hwp.left() + pr2.centerX(), hwp.top() + pr2.centerY() + 20);
    check(S->value().get("pautoOff").get(pp).isBool() && S->tracks[pad].pan < -0.05, "in Read, dragging an automated pan turns its lane off and sets the pan");
    // warp modes + the audio clip edit bar
    A->view().y0 = std::max(0.f, A->rowTop(voc) - 100);
    A->viewChanged();
    A->select({vid}, false);
    frame();
    check(!A->clipBar()->hidden() && A->clipBar()->clipId() == vid, "selecting one audio clip shows the clip edit bar");
    A->clipBar()->fGain->setValue(-6, true);
    check(std::fabs(clipOf(vid)->gain + 6) < 1e-9, "the bar's Gain sets the clip gain");
    A->clipBar()->fFo->setValue(2, true);
    check(std::fabs(clipOf(vid)->fo - 2) < 1e-9, "the bar's Fade out sets the fade");
    check(S->setWarpMode(vid, "pitch") && clipOf(vid)->warpMode == "pitch" && clipOf(vid)->warpOn, "a warp mode can be picked (Re-Pitch)");
    A->edited();
    frame();
    check(A->clipBar()->fMode->describe() == "Re-Pitch", "the bar shows the mode");
    shot("edit-clip-bar");
    {
      auto onWarp = [&](int button) {
        SkRect r = A->clipBar()->fWarp->winRect();
        press(r.centerX(), r.centerY(), button);
        release(r.centerX(), r.centerY(), button);
      };
      auto inView = [&] { return A->tool == fn::ui::ArrangeScreen::Tool::Warp && A->warpClip == vid && A->clipBar()->hidden() && !A->warpBar()->hidden(); };
      onWarp(1);
      check(!clipOf(vid)->warpOn && !A->clipBar()->hidden(), "a right-click on the bar's Warp turns warp off");
      onWarp(0);
      check(clipOf(vid)->warpOn && inView(), "the bar's Warp turns warp on and opens the warp view on the clip");
      shot("edit-clip-bar-warp");
      A->setTool(fn::ui::ArrangeScreen::Tool::Pointer);
      frame();
      onWarp(0);
      check(clipOf(vid)->warpOn && inView(), "with warp on, the bar's Warp opens the view and leaves warp on");
      A->setTool(fn::ui::ArrangeScreen::Tool::Pointer);
      frame();
      check(!A->clipBar()->hidden() && clipOf(vid)->warpMode == "pitch", "back to the pointer: the bar is there again, the mode is kept");
    }
    A->select({pid}, false);
    frame();
    check(A->clipBar()->hidden(), "a MIDI clip hides the bar");
    // the job line for a clip with real audio: a fake recording entry
    song::Clip wc = *clipOf(vid);
    std::string key;
    std::string wj = S->warpJob(wc, "/tmp", "/tmp/x.raw", key);
    if (S->audio.count(wc.buf)) check(wj.find("\"kind\":\"warp\",\"mode\":\"pitch\"") != std::string::npos && wj.find("\"pts\":\"0,") != std::string::npos, "the clip's warp job asks 421Thalamus for a Re-Pitch render");
    else check(wj.empty(), "a clip without decoded audio plays unwarped (no job)");
    for (int i = 0; i < 30 && A->warpPending() > 0; ++i) settle(0.1);
    check(A->warpPending() == 0, "no render is left waiting (the test clock renders nothing: the clip plays unwarped)");
  }
  // save as .421, read it back: the edits are in the file
  A->view().y0 = A->rowTop(pad) - 120;
  {
    std::string err, to = out + "/edited.421";
    S->path = to;
    check(S->save(to, err), "the song saves as .421 " + err);
    song::Song back;
    check(back.open(to, err), "the saved file opens " + err);
    int a, b;
    check(back.findClip(vid, a, b) && back.tracks[a].clips[b].fi > 3 && back.tracks[a].clips[b].warpOn, "the fade and warp are in the file");
    check(back.pauto.count("t:" + S->tracks[pad].id + ":vol") && back.findClip(pid, a, b) && back.tracks[a].clips[b].env.count("vol"), "the automation and the envelope are in the file");
    check(!S->dirty(), "after the save the song is not dirty");
  }
  // undo is exact all the way down
  int steps = 0;
  while (S->canUndo() && steps < 500) { A->undo(); ++steps; }
  check(S->tracks.size() == nt - 1 && !S->pauto.count("t:" + S->tracks[pad].id + ":vol") && !clipOf(vid) && !S->tracks[2].mute,
        "undoing every step (" + std::to_string(steps) + ") gives the song as opened");
  A->view().y0 = A->rowTop(pad) - 120;
  A->viewChanged();
  frame();
  // edit frame cost: one move step of a drag (the drag's live update), measured
  { int a, b; S->findClip(pid, a, b); cr = clipWin(a, b); }
  press(cr.centerX(), cr.centerY());
  std::vector<double> dms;
  for (int i = 1; i <= 30; ++i) {
    app.pointer({PointerEvent::Move, cr.centerX() + i * 4.f, cr.centerY(), 0, 1, 0});
    auto t1 = clk::now();
    frame();
    dms.push_back(std::chrono::duration<double, std::milli>(clk::now() - t1).count());
  }
  release(cr.centerX() + 120, cr.centerY());
  std::sort(dms.begin(), dms.end());
  double msDrag = dms[dms.size() / 2];
  std::printf("drag frame median %.2f ms\n", msDrag);

  // the gallery is still there
  app.command(Command::ShowGallery);
  settle(0.2);
  check(A->hidden() && !app.gallery().tabs->hidden(), "View > Widget Gallery shows the gallery again");
  app.command(Command::ShowArrangement);
  settle(0.2);
  check(!A->hidden(), "View > Arrangement comes back");

  // the start screen's templates make new songs (they did nothing before 21 Dec, so the app stayed on the gallery)
  for (auto& t : frame::builtinTemplates()) {
    check(app.newSong(t.key, t.bpm), "New project from template '" + t.key + "'");
    song::Song* N = A->song();
    check(N && N != S && !N->tracks.empty() && N->path.empty() && std::fabs(N->bpm - t.bpm) < 1e-9,
          "  a new unsaved song with tracks at " + std::to_string((int)t.bpm) + " BPM (" + std::to_string(N ? N->tracks.size() : 0) + " tracks)");
    S = N;
    settle(0.1);
  }
  check(app.newSong("") && A->song()->tracks.size() == 2 && !A->hidden(), "the plain start song: 2 tracks, arrangement shown");
  {  // task MWV: the Map's scrolling wave and spectrum work as in the old web app
    auto* map = A->mapPanel();
    auto* w = map->wave();
    auto* sp = map->spectrum();
    if (map->hidden()) A->toggleMap();
    song::setSimMeters(true);
    if (A->playing()) app.key({true, false, Key::Space, 0});
    A->locate(0);
    settle(0.5);
    app.key({true, false, Key::Space, 0});
    settle(3);
    const double at = A->beatNow();
    check(w->hasSound(at - 1) && w->hasSound(0.5) && !w->hasSound(at + 2), "Map wave: what played is kept by its place in the song");
    check(std::fabs(w->xOf(at) - w->bounds().width() * 0.93f) < 6, "Map wave: it follows, the playhead sits near the end (" + std::to_string(w->xOf(at)) + ")");
    check(sp->spectra > 20 && !sp->peaks().empty() && std::fabs(sp->peaks()[0].hz - 220) < 3 && sp->peaks()[0].name.rfind("A2", 0) == 0,
          "Map spectrum: it runs and names the strongest note (" + (sp->peaks().empty() ? std::string("none") : sp->peaks()[0].name) + ")");
    const int c0 = w->columnsDrawn, f0 = w->frames;
    settle(1);
    check(w->columnsDrawn - c0 < 4 * (w->frames - f0) + 200, "Map wave: a frame draws only its new columns (" + std::to_string(w->columnsDrawn - c0) + " in " + std::to_string(w->frames - f0) + " frames)");
    shot("map-wave");
    app.key({true, false, Key::Space, 0});
    settle(6);
    int n = 0;
    for (int i = 0; i < 60; ++i) n += frame();
    check(n == 0, "Map wave and spectrum: stopped, nothing is drawn (" + std::to_string(n) + ")");
    const uint64_t t0 = A->stats.ticks;
    A->engine().note(A->song()->tracks[0].id, true, 60, 0.8f);
    settle(0.5);
    const uint64_t t1 = A->stats.ticks;
    settle(2);
    for (n = 0; t1 - t0 > 20 && n < 30 && !frame(); ++n) {}
    check(t1 - t0 > 20 && n == 30, "a key played in a standing song wakes the levels and the Map, then it rests again");
    // zoom with the wheel, drag, the playhead by hand, double-click
    const SkRect r = w->winRect();
    auto mouse = [&](PointerEvent::Kind k, float x, int button = 0, int clicks = 1) { app.pointer({k, r.left() + x, r.centerY(), button, clicks, 0}); frame(); };
    const double z0 = w->zoom;
    ScrollEvent se;
    se.x = r.centerX();
    se.y = r.centerY();
    se.dy = 60;
    const double under = w->beatAt(r.width() / 2);
    app.scroll(se);
    settle(0.5);
    check(w->zoom > z0 && std::fabs(w->beatAt(r.width() / 2) - under) < 0.1, "Map wave: the wheel zooms, the moment under the pointer stays");
    w->zoom = 1;
    w->changed();
    const double b0 = w->beatAt(100);
    mouse(PointerEvent::Down, 100);
    mouse(PointerEvent::Move, 160);
    mouse(PointerEvent::Up, 160);
    settle(0.3);
    check(std::fabs(w->beatAt(160) - b0) < 0.05, "Map wave: dragging moves it");
    A->locate(4);
    settle(1);
    check(std::fabs(w->xOf(4) - w->bounds().width() * 0.93f) < 3, "Map wave: moving the playhead brings it back");
    float hx = w->xOf(A->beatNow());
    mouse(PointerEvent::Down, hx);
    mouse(PointerEvent::Move, hx - 90);
    mouse(PointerEvent::Up, hx - 90);
    check(A->beatNow() < 3.5, "Map wave: the playhead can be dragged (" + std::to_string(A->beatNow()) + ")");
    settle(1);
    const double to = w->beatAt(w->bounds().width() * 0.8f);
    mouse(PointerEvent::Down, w->bounds().width() * 0.8f, 0, 2);
    mouse(PointerEvent::Up, w->bounds().width() * 0.8f, 0, 2);
    check(A->playing() && std::fabs(A->beatNow() - to) < 0.3, "Map wave: a double-click plays from there");
    app.key({true, false, Key::Space, 0});
    // the right-click menus open
    settle(0.2);
    auto tall = [&] { int n = 0; for (ui::View* l : app.ui().layers()) n += l->frame().height() > 150; return n; };
    const int before = tall();
    mouse(PointerEvent::Down, 50, 1);
    mouse(PointerEvent::Up, 50, 1);
    check(tall() == before + 1, "Map wave: right-click opens its menu");
    settle(0.3);
    shot("map-wave-menu");
    app.ui().closeLayersAbove(nullptr);
    {  // the rows of switches are faint until the pointer is near them
      settle(0.5);
      auto to = [&](PointerEvent::Kind k, SkPoint p) { const float z = app.ui().zoom(); app.pointer({k, p.x() * z, p.y() * z, 0, 1, 0}); };
      auto& rows = map->chipRows();
      auto lvl = [](bool on) { return on ? 1.f : ui::MapChips::kRest; };
      auto seen = [&](bool a, bool b, bool c) { return rows.size() == 3 && rows[0]->strength() == lvl(a) && rows[1]->strength() == lvl(b) && rows[2]->strength() == lvl(c); };
      const SkRect mr = map->winRect();
      const SkPoint away{r.centerX(), r.bottom() - 8}, tracks{r.centerX(), mr.top() - 200};
      to(PointerEvent::Move, tracks);
      settle(0.5);
      check(seen(0, 0, 0), "Map switches: faint while the pointer is elsewhere");
      shot("map-switches-away");
      settle(6);  // the spectrum has fallen to its bottom edge
      int n = 0;
      for (int i = 0; i < 30; ++i) n += frame();
      check(n == 0, "Map switches: faint, nothing is drawn (" + std::to_string(n) + ")");
      to(PointerEvent::Move, away);
      settle(0.5);
      check(seen(0, 0, 0), "Map switches: the lower part of the Map does not bring them up");
      const SkRect heat = rows[2]->children()[0]->winRect();
      to(PointerEvent::Move, {heat.centerX() + 20, heat.bottom() + 15});
      settle(0.5);
      check(seen(0, 0, 1), "Map switches: near the wave's row, that row comes up");
      shot("map-switches-near");
      const bool h0 = w->heat;
      to(PointerEvent::Move, heat.center());
      to(PointerEvent::Down, heat.center());
      to(PointerEvent::Up, heat.center());
      settle(0.3);
      check(w->heat != h0, "Map switches: a click works as before");
      to(PointerEvent::Move, away);
      settle(0.5);
      check(seen(0, 0, 0) && w->heat != h0, "Map switches: they go again and keep what is set");
      w->heat = h0;
      const SkRect g = rows[0]->winRect(), sg = rows[1]->winRect();
      to(PointerEvent::Move, {g.left() + 4, g.centerY()});
      settle(0.5);
      check(seen(1, 0, 0), "Map switches: the stereo picture's own row");
      to(PointerEvent::Move, sg.center());
      settle(0.5);
      check(seen(0, 1, 0), "Map switches: the spectrum's own row");
      const SkRect dd = rows[2]->children().back()->winRect();  // the waveform style
      to(PointerEvent::Move, dd.center());
      to(PointerEvent::Down, dd.center());
      to(PointerEvent::Up, dd.center());
      settle(0.4);
      to(PointerEvent::Move, tracks);
      settle(0.5);
      check(seen(0, 0, 1), "Map switches: an open drop-down keeps its row");
      app.ui().closeLayersAbove(nullptr);
      to(PointerEvent::Move, {tracks.x() + 1, tracks.y()});
      settle(0.5);
      check(seen(0, 0, 0), "Map switches: with the drop-down closed they go");
      to(PointerEvent::Move, away);
      to(PointerEvent::Down, away);  // drags the wave; the song stays as it is
      to(PointerEvent::Move, heat.center());
      settle(0.5);
      check(seen(0, 0, 0), "Map switches: dragging something past them does not bring them up");
      to(PointerEvent::Up, heat.center());
      to(PointerEvent::Leave, heat.center());
      settle(0.5);
      check(seen(0, 0, 0), "Map switches: the pointer leaves the window, they go");
      A->locate(4);  // the wave comes back after the drag
      settle(1);
    }
    // every place and style draws; the choices are kept
    for (int pl = 0; pl < 4; ++pl) {
      w->place = (ui::MapWave::Place)pl;
      w->style = (ui::MapWave::Style)(pl % 3);
      w->changed();
      w->playheadMoved();
      settle(0.6);
      const float want = pl == 1 ? 0.5f : pl == 2 ? 0.12f : 0.93f;
      check(std::fabs(w->xOf(A->beatNow()) - w->bounds().width() * want) < 3, std::string("Map wave: playhead ") + ui::MapWave::placeName(pl));
      shot(std::string("map-wave-") + ui::MapWave::styleName(pl % 3) + "-" + ui::MapWave::placeName(pl));
    }
    w->zoom = 2.5;
    w->heat = false;
    const std::string kept = map->state();
    map->applyState("1 111 1110 11111 0 0 1.0000");
    check(w->heat && w->place == ui::MapWave::End && w->zoom == 1 && map->state() != kept, "Map: the starting choices are the old app's");
    map->applyState("nonsense");
    check(w->heat, "Map: a broken saved text changes nothing");
    map->applyState(kept);
    check(map->state() == kept && !w->heat && w->place == ui::MapWave::Off && std::fabs(w->zoom - 2.5) < 1e-6, "Map: switches, place, style and zoom come back");
    map->applyState("1 111 1110 11111 2 2 1.0000");  // the longest names on the two drop-downs
    settle(0.3);
    shot("map-wave-choices");
    // Follow off: the wave stays where it is while the song plays
    map->applyState("1 111 1110 11111 0 0 1.0000");
    settle(0.5);
    w->setFollow(false);
    const double still = w->beatAt(10);
    app.key({true, false, Key::Space, 0});
    settle(1);
    check(std::fabs(w->beatAt(10) - still) < 1e-6, "Map wave: with Follow off it stands still");
    app.key({true, false, Key::Space, 0});
    w->setFollow(true);
    settle(0.5);
    song::setSimMeters(false);
  }
  {  // Settings > Look: background, clips, grid, density; Arrange > Zoom around. Each one changes the picture, its default puts it back
    auto& P = app.frame().prefs;
    check(app.openSong(songPath), "Fractals opens again");
    A->selTrack = -1;
    settle(0.8);
    ui::ArrTimeline* T = A->timeline();
    auto pic = [&] {
      settle(0.1);
      app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
      const SkRect r = T->winRect();
      SkPixmap pm;
      surf->peekPixels(&pm);
      std::vector<SkColor> px;
      for (int y = (int)((r.top() + ui::ArrangeScreen::kBand) * gScale) + 2; y < (int)(r.bottom() * gScale) - 2; y += 3)
        for (int x = (int)(r.left() * gScale) + 2; x < (int)(r.right() * gScale) - 40; ++x) px.push_back(pm.getColor(x, y));
      return px;
    };
    auto light = [](const std::vector<SkColor>& p) { double s = 0; for (SkColor c : p) s += SkColorGetR(c) + SkColorGetG(c) + SkColorGetB(c); return s / p.size() / 3; };
    auto blue = [](const std::vector<SkColor>& p) { double s = 0; for (SkColor c : p) s += SkColorGetB(c) - (double)SkColorGetR(c); return s / p.size(); };
    auto differ = [](const std::vector<SkColor>& a, const std::vector<SkColor>& b) { size_t n = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) n += a[i] != b[i]; return 100.0 * n / std::max<size_t>(1, a.size()); };
    const auto as = pic();
    auto with = [&](const char* id, frame::Json v, const char* name) {
      P.set(id, v);
      auto p = pic();
      if (*name) shot(name);
      P.reset(id);
      const double back = differ(pic(), as);
      check(back == 0, std::string("  ") + id + ": the default puts the picture back exactly (" + std::to_string(back) + " %)");
      return p;
    };
    auto say = [](double v) { return std::to_string(v).substr(0, 5); };
    shot("look-default");
    const auto code = [](const char* c) { return frame::Json(std::string(c)); };
    const auto bright = with("look.theme", code("FT-46.50.0.100.262"), "look-bright"), dark = with("look.theme", code("FT-4.50.0.100.262"), "");
    check(light(bright) > light(as) + 8 && light(dark) < light(as) - 4, "Theme brightness: " + say(light(dark)) + " / " + say(light(as)) + " / " + say(light(bright)));
    const auto warm = with("look.theme", code("FT-22.50.100.100.262"), "look-warm"), cool = with("look.theme", code("FT-22.50.-100.100.262"), "");
    check(blue(warm) < blue(as) - 3 && blue(cool) > blue(as) + 3, "Theme warmth: amber or blue greys (" + say(blue(warm)) + " / " + say(blue(as)) + " / " + say(blue(cool)) + ")");
    const auto strong = with("look.clipAlpha", frame::Json(100), "look-clips-strong"), thin = with("look.clipAlpha", frame::Json(15), "look-clips-thin");
    check(light(strong) > light(as) + 2 && light(thin) < light(as) - 2, "Clip transparency: " + say(light(thin)) + " / " + say(light(as)) + " / " + say(light(strong)));
    const auto none = with("look.gridBright", frame::Json(0), "look-no-grid"), hard = with("look.gridBright", frame::Json(100), "look-grid-100");
    check(light(none) < light(as) && light(hard) > light(as), "Grid lines brightness: " + say(light(none)) + " / " + say(light(as)) + " / " + say(light(hard)));
    const auto four = with("look.grid4", frame::Json(false), "");
    check(differ(four, as) > 0 && light(four) < light(as), "Stronger lines every 4 bars");
    A->zoomAt(48 / A->view().ppb, 0);
    settle(0.5);
    const auto close = pic();
    P.set("look.gridTicks", frame::Json(false));
    check(differ(pic(), close) > 0.5, "Thin lines between beats, zoomed in (" + say(differ(pic(), close)) + " % of the picture)");
    P.reset("look.gridTicks");
    shot("look-zoomed-in");

    // the ` key: crosses with bar and track numbers, only while it is held
    app.ui().focus(T);
    KeyEvent grave;
    grave.key = Key::Grave; grave.down = true;
    app.key(grave);
    const auto held = pic();
    shot("look-grid-key");
    grave.down = false;
    app.key(grave);
    { const double on = differ(held, close); const double off = differ(pic(), close); check(on > 0.1 && off == 0, "Hold ` for bar and track numbers, let go and they are gone " + std::to_string(on) + " " + std::to_string(off)); }
    P.set("look.gridCross", frame::Json(false));
    A->timeline()->invalidate();
    settle(0.1);
    const auto plain = pic();  // the scale in the corner is gone too
    grave.down = true;
    app.key(grave);
    check(differ(pic(), plain) == 0, "Grid coordinates off: the key does nothing");
    grave.down = false;
    app.key(grave);
    P.reset("look.gridCross");
    // the scale bar on a selected audio clip
    int wt = -1, wc = -1;
    for (size_t t = 0; t < A->song()->tracks.size() && wt < 0; ++t)
      for (size_t k = 0; k < A->song()->tracks[t].clips.size(); ++k)
        if (!A->song()->tracks[t].clips[k].midi && !A->song()->tracks[t].hidden) { wt = (int)t; wc = (int)k; break; }
    song::Clip* lent = nullptr;  // a song without audio clips lends a note clip
    for (size_t t = 0; t < A->song()->tracks.size() && wt < 0; ++t)
      for (size_t k = 0; k < A->song()->tracks[t].clips.size(); ++k)
        if (!A->song()->tracks[t].hidden && A->song()->tracks[t].clips[k].len >= 8) {
          wt = (int)t; wc = (int)k;
          lent = &A->song()->tracks[t].clips[k];
          lent->midi = false;
          break;
        }
    check(wt >= 0, "an audio clip to measure");
    if (wt >= 0) {
      const song::Clip& w = A->song()->tracks[wt].clips[wc];
      A->select({w.id}, false);
      A->scrollBy(w.start - A->view().x0 - 2, A->rowTop(wt) - A->view().y0 - 60);
      const auto off = pic();
      P.set("look.waveScale", frame::Json(true));
      check(differ(pic(), off) > 0, "Scale bars on waveforms: on the selected audio clip");
      shot("look-wave-scale");
      P.reset("look.waveScale");
      check(differ(pic(), off) == 0, "Scale bars on waveforms: off again");
    }
    if (lent) lent->midi = true;
    // the measuring line while a clip's edge is dragged
    {
      int mt = -1, mc = -1;
      for (size_t t = 0; t < A->song()->tracks.size() && mt < 0; ++t)
        for (size_t k = 0; k < A->song()->tracks[t].clips.size(); ++k)
          if (!A->song()->tracks[t].hidden && A->song()->tracks[t].clips[k].rg.empty() && A->song()->tracks[t].clips[k].len <= 16) { mt = (int)t; mc = (int)k; break; }
      const song::Clip w = A->song()->tracks[mt].clips[mc];
      A->select({}, false);
      A->scrollBy(w.start - A->view().x0 - 1, A->rowTop(mt) - A->view().y0 - 90);
      A->zoomAt(24 / A->view().ppb, 24);
      settle(0.4);
      const SkRect r = T->winRect();
      const float ex = r.left() + float((w.start + w.len - A->view().x0) * A->view().ppb) - 2, ey = r.top() + A->rowTop(mt) - A->view().y0 + A->rowHeight(mt) * 0.75f;
      app.pointer({PointerEvent::Move, ex, ey});
      app.pointer({PointerEvent::Down, ex, ey, 0, 1, 0});
      app.pointer({PointerEvent::Move, ex + 60, ey, 0, 0, 0});
      const auto with1 = pic();
      shot("look-caliper");
      P.set("look.caliper", frame::Json(false));
      const auto without = pic();
      P.reset("look.caliper");
      check(differ(with1, without) > 0.02, "Measuring line while a clip's edge is dragged (" + ui::measureText(*A->song(), w.start, w.start + w.len) + ")");
      app.pointer({PointerEvent::Up, ex + 60, ey, 0, 0, 0});
      A->undo();
      check(ui::measureText(*A->song(), 0, 8).rfind("2 bars", 0) == 0 && ui::measureText(*A->song(), 4, 8).find("1 bar ") == 0, "  its text: " + ui::measureText(*A->song(), 4, 8));
      settle(0.3);
    }

    const float h0 = A->rowHeight(1);
    P.set("look.density", frame::Json("roomy"));
    settle(0.1);
    const float h1 = A->rowHeight(1);
    shot("look-roomy");
    P.set("look.density", frame::Json("today"));
    const float h2 = A->rowHeight(1);
    P.reset("look.density");
    check(h1 > h2 && h2 > h0 && A->rowHeight(1) == h0, "Density: " + say(h0) + " / " + say(h2) + " / " + say(h1) + " points a track");
    A->setTrackScale(1.5f);
    const float own = A->rowHeight(1);
    P.set("look.density", frame::Json("roomy"));
    check(std::fabs(A->rowHeight(1) - own) < 1.5f, "Density: tracks somebody made taller keep their height");
    P.reset("look.density");
    A->setTrackScale(1);

    // zoom around the playhead: its place on the screen stays, wherever the mouse is
    const SkRect r = T->winRect();
    A->locate(A->view().x0 + 200 / A->view().ppb);
    settle(0.2);
    auto playX = [&] { return (A->beatNow() - A->view().x0) * A->view().ppb; };
    ScrollEvent zoom;
    zoom.x = r.right() - 60; zoom.y = r.centerY(); zoom.dy = 20; zoom.mods = kPrimary;
    const double x0 = playX();
    P.set("arrange.zoomAround", frame::Json("playhead"));
    app.scroll(zoom);
    settle(0.5);
    const double x1 = playX();
    P.reset("arrange.zoomAround");
    app.scroll(zoom);
    settle(0.5);
    const double x2 = playX();
    check(std::fabs(x1 - x0) < 1.5 && std::fabs(x2 - x1) > 10, "Zoom around: the playhead stays at " + say(x0) + " (" + say(x1) + "), with Mouse it moves (" + say(x2) + ")");
    settle(0.2);
    settle(0.2);
  }
  {  // task ONE: a long recording's waveform comes from the level that fits the zoom
    song::Song* N = A->song();
    const int sr = 48000, secs = 240;
    std::vector<float> L((size_t)sr * secs), R(L.size());
    for (size_t i = 0; i < L.size(); ++i) {  // a hit every half second, a quiet tone under it
      const double t = i / (double)sr, h = std::fmod(t, 0.5);
      L[i] = float(0.8 * std::exp(-h * 18) * std::sin(2 * 3.14159265 * 90 * h) + 0.05 * std::sin(2 * 3.14159265 * 700 * t));
      R[i] = 0.8f * L[i];
    }
    std::string e;
    N->writeAudio(out + "/audio", e);  // the song's audio folder
    const std::string buf = N->addAudio(L, R, sr, e);
    const std::string clip = buf.empty() ? "" : N->addAudioClip(-1, buf, 0, "Four minutes");
    A->edited(true);
    settle(0.2);
    check(!clip.empty() && N->peaks[buf].levels && N->peaks[buf].n() == 2000, "a new recording has its waveform levels and overview " + e);
    int wt = -1, wc = -1;
    N->findClip(clip, wt, wc);
    auto wave = [&](const char* name, double ppb, double x0) {
      A->view().ppb = ppb;
      A->view().x0 = x0;
      if (wt >= 0) A->view().y0 += A->timeline()->clipRect(wt, wc).top() - 60;  // its track on screen
      A->timeline()->invalidate();
      settle(0.1);
      const double ms = fullMs(5);
      std::printf("note waveform %s at %.1f points per beat: full redraw %.2f ms\n", name, ppb, ms);
      shot(name);
    };
    wave("wave-song", 2.5, 0);
    wave("wave-bars", 40, 60);
    wave("wave-beat", 400, 100);
    const int built = A->timeline()->picturesBuilt;
    for (int i = 0; i < 40; ++i) { A->scrollBy(0.02, 0); frame(); }
    check(A->timeline()->picturesBuilt - built <= 1, "scrolling reuses the waveform picture (" + std::to_string(A->timeline()->picturesBuilt - built) + " built in 40 steps)");
    auto lv = N->peaks[buf].levels;
    N->peaks[buf].levels = nullptr;  // audio that could not be read: the overview still draws
    wave("wave-overview-song", 2.5, 0);
    wave("wave-overview-bars", 40, 60);
    wave("wave-overview-beat", 400, 100);
    N->peaks[buf].levels = lv;
    // a tempo change under the recording: twice as fast from beat 132, so its hits (every half second) lie two beats apart
    const song::TempoMap flat = N->tempo;
    song::TempoPt fast;
    fast.b = 132;
    fast.bpm = N->bpm * 2;
    N->tempo.set(N->bpm, false, {fast});
    wave("wave-tempo", 40, 124);
    const SkRect wr = A->timeline()->clipRect(wt, wc), tl = A->timeline()->winRect();
    auto high = [&](double beat) {  // is the wave tall just after this beat?
      SkBitmap bm;
      bm.allocPixels(SkImageInfo::MakeN32Premul(1, 1));
      surf->readPixels(bm, (int)(tl.left() + A->timeline()->xOf(beat) + 3), (int)(tl.top() + wr.top() + 16 + (wr.height() - 19) * 0.42f));
      return SkColorGetG(bm.getColor(0, 0)) > 150;
    };
    const double at = 132 * 60 / N->bpm;  // seconds where the song turns twice as fast
    auto beatOf = [&](double t) { return t < at ? t * N->bpm / 60 : 132 + (t - at) * 2 * N->bpm / 60; };
    int hits = 0, right = 0;
    for (double t = 0; beatOf(t) < 150; t += 0.5) {
      if (beatOf(t) < 125) continue;
      ++hits;
      right += high(beatOf(t)) && !high(beatOf(t + 0.25));
    }
    check(hits > 10 && right == hits, "a tempo change stretches the waveform under it (" + std::to_string(right) + " of " + std::to_string(hits) + " hits in place)");
    N->tempo = flat;

    // Ilja, 24 Dec: how hard a hit lands shows in the faint part of the wave
    auto rowPx = [&](const ui::WaveLook& l) {
      ui::waveLook = l;
      A->timeline()->invalidate();
      settle(0.1);
      const SkRect q = A->timeline()->clipRect(wt, wc);
      std::vector<SkColor> v;
      SkPixmap pm;
      surf->peekPixels(&pm);
      for (int y = (int)((tl.top() + q.top()) * gScale); y < (int)((tl.top() + q.bottom()) * gScale); ++y)
        for (int x = (int)(tl.left() * gScale); x < (int)(tl.right() * gScale); ++x) v.push_back(pm.getColor(x, y));
      return v;
    };
    const ui::WaveLook soft = ui::waveLook, none{0, 0.45f};
    wave("wave-impact", 40, 60);
    const auto hitOn = rowPx(soft), hitOff = rowPx(none);
    int up = 0, down = 0;
    for (size_t i = 0; i < hitOn.size(); ++i) { const int d = (int)SkColorGetG(hitOn[i]) - (int)SkColorGetG(hitOff[i]); up += d > 8; down += d < -2; }
    check(up > 200 && down == 0, "a hit makes the faint part of the wave brighter, nothing gets darker (" + std::to_string(up) + " pixels)");
    std::vector<float> tone((size_t)sr * 60);
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = float((0.3 + 0.1 * std::sin(i / (double)sr)) * std::sin(2 * 3.14159265 * 220 * i / sr));
    const std::string steady = N->addAudio(tone, tone, sr, e);
    const auto was = N->peaks[buf];
    N->peaks[buf] = N->peaks[steady];
    A->view().ppb = 41;  // another picture
    A->viewChanged();
    rowPx(soft);
    const auto toneOn = rowPx(soft), toneOff = rowPx(none);
    size_t other = 0;
    for (size_t i = 0; i < std::min(toneOn.size(), toneOff.size()); ++i) other += toneOn[i] != toneOff[i];
    check(toneOn.size() == toneOff.size() && other == 0, "a steady tone's wave is drawn exactly as without the impact (" + std::to_string(other) + " pixels differ)");
    N->peaks[buf] = was;
    ui::waveLook = soft;
    A->view().ppb = 40;
    A->viewChanged();

    // hit marks: on a warped clip only
    auto marks = [&] {
      settle(0.1);
      const int m0 = A->timeline()->warpMarks;
      fullMs(1);
      return A->timeline()->warpMarks - m0;
    };
    app.pointer({PointerEvent::Move, 5, 5});
    check(marks() == 0, "a clip that is not warped shows no hit marks");
    std::vector<song::WarpPt> wp{{0, 0}};
    const double spb = 60 / N->bpm;
    for (int i = 0; i < 6; ++i) { song::WarpPt q{(64 + 2 * i) * spb, 64.0 + 2 * i}; q.hit = i != 3; wp.push_back(q); }
    wp.push_back({(double)secs, secs / spb});
    N->setWarp(clip, true, &wp, false);
    A->edited(true);
    settle(0.2);
    N->findClip(clip, wt, wc);
    check(marks() == 6, "a warped clip shows a mark at each of its markers, none at its two ends (" + std::to_string(marks()) + ")");
    auto part = pixels();
    app.draw(surf->getCanvas(), int(W * gScale), int(H * gScale), gScale, now, true);
    const std::string md = diff(part, pixels());
    check(md.empty(), "with hit marks a redrawn part equals a full redraw " + md);
    shot("wave-hit-marks");
    A->warpClip = clip;
    A->select({clip}, false);
    A->setTool(ui::ArrangeScreen::Tool::Warp);
    settle(0.3);
    check(A->warpBar() && A->warpBar()->has(clip) && marks() == 0, "the warp view draws its own markers, no hit marks under them");
    A->setTool(ui::ArrangeScreen::Tool::Pointer);
    N->setWarp(clip, false, nullptr, false);
    A->edited(true);
    check(marks() == 0, "with warp off the marks are gone");
  }
  {  // beside its tab the Mixer starts lower: the playhead goes on down to the window itself, also at its round corners
    auto* M = A->mixer();
    const bool out = ui::WinTab::alwaysOut;
    ui::WinTab::alwaysOut = true;  // its pills are out: the line stops at them
    const ui::ph::Look lookWas = A->phLook;
    A->phLook.playLook = A->phLook.streak = false;  // the song stands: the line as bright as while it plays, so that it can be told from the Mixer
    A->playheadLookChanged();
    if (M->hidden()) A->toggleMixer();
    settle(0.6);
    M->moveTo(A->timeline()->winRect().left() + 330, 100);  // right of the buttons that float there
    app.pointer({PointerEvent::Move, 5, 5});  // any move brings the pills out
    settle(0.5);
    const SkRect m = M->winRect();
    const float t0 = A->timeline()->winRect().left(), body = m.top() + ui::WinTab::lift() + (ui::windowCorner() > 8 ? 3 : 1) /* its round corner starts lower */, tab = m.left() + M->tabRect().left();
    auto lineAt = [&](float want, float edge, bool corner, const char* what) {
      A->locate(A->view().x0 + (want - t0) / A->view().ppb);
      settle(0.1);
      const int x = (int)std::lround(t0 + A->timeline()->xOf(A->beatNow()));
      const auto p = pixels();
      int gap = 0, in = 0;
      for (int y = (int)edge - 28; y < (int)edge - 1; ++y) if ((p[(size_t)y * W + x] >> 8 & 255) <= 180) ++gap;
      for (int y = (int)edge + (corner ? 7 : 2); y < (int)edge + 18; ++y) {  // white like the line: a group's box in the Mixer may be as bright, but has a colour
        const uint32_t v = p[(size_t)y * W + x];
        if (std::min({v & 255, v >> 8 & 255, v >> 16 & 255}) > 180) ++in;
      }
      check(std::fabs(x - want) < 2 && gap == 0 && in == 0, std::string("the playhead goes down to the Mixer ") + what + " (" + std::to_string(gap) + " pixels missing, " + std::to_string(in) + " inside)");
    };
    lineAt((m.left() + tab) / 2, body, false, "beside its tab");
    shot("mixer-playhead");
    lineAt(m.left() + 2, body, true, "at its round corner");
    lineAt(tab + 6, m.top(), true, "at its pill");  // left of its name
    ui::WinTab::alwaysOut = out;
    A->phLook = lookWas;
    A->playheadLookChanged();
    A->toggleMixer();
    settle(0.2);
  }
  {  // the real app's first frame opens the DAW (an empty song), never the widget gallery
    TestHost h2;
    h2.dir = out + "/state2";
    fs::create_directories(h2.dir);
    AppCore app2(h2, 0, true);
    app2.draw(surf->getCanvas(), W, H, 1, 0.1);
    check(!app2.arrangement()->hidden() && app2.arrangement()->song(), "the app starts on the arrangement with an empty song");
  }

  char js[1024];
  std::snprintf(js, sizeof js,
                "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"fullRedrawMs\":%.2f,\"wholeSongRedrawMs\":%.2f,\"playFrameMsMedian\":%.3f,"
                "\"playFrameMs95\":%.3f,\"playDirtyShareMedian\":%.4f,\"zoomFrameMs\":%.2f,\"clipPictures\":%d,\"dragFrameMs\":%.2f,\"backend\":\"CPU raster\"}\n",
                gFails, W, H, msFull, msWhole, msPlayMed, msPlay95, shareMed, msZoom, pics, msDrag);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
