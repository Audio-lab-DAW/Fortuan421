// Fortuan Native: the song overview. Real wheel, key and pointer events: zooming out past the far end opens it (a short
// nudge does not), it closes without flicker, Esc goes back to the same place, clips are selected in it, a double-click
// zooms far in, and while the song plays only the playhead and the loudness row change.
//   fortuan_native_overview_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/song_overview.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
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
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// a big song: 60 tracks in groups, 1200 clips, 180 automation lanes with 128 dots each
std::string bigSong() {
  std::string tracks, autos;
  const char* cols[] = {"#ff7a7a", "#7a8bff", "#3ecf8e", "#ffb454", "#b583ff", "#4cc9f0"};
  for (int t = 0; t < 60; ++t) {
    const std::string id = "t" + std::to_string(t);
    std::string clips;
    for (int c = 0; c < 20; ++c) {
      if ((t + c) % 5 == 0) continue;
      std::string notes;
      for (int n = 0; n < 32; ++n) notes += (n ? "," : "") + ("{\"s\":" + std::to_string(n) + ",\"l\":0.8,\"p\":" + std::to_string(48 + (n * 7 + t) % 24) + ",\"v\":0.8}");
      clips += (clips.empty() ? "" : ",") + ("{\"id\":\"c" + std::to_string(t) + "_" + std::to_string(c) + "\",\"name\":\"Part " + std::to_string(c + 1) + "\",\"start\":" + std::to_string(c * 32) + ",\"len\":32,\"off\":0,\"notes\":[" + notes + "]}");
    }
    tracks += (t ? "," : "") + ("{\"id\":\"" + id + "\",\"name\":\"Track " + std::to_string(t + 1) + "\",\"kind\":\"inst\",\"color\":\"" + cols[t % 6] +
              "\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"saw\"},\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[" + clips + "]}");
    for (const char* k : {"vol", "pan", "cut"}) {
      std::string pts;
      for (int p = 0; p < 128; ++p) {
        char b[64];
        std::snprintf(b, sizeof b, "%s{\"b\":%d,\"v\":%.3f}", p ? "," : "", p * 5, 0.5 + 0.45 * std::sin(p * 0.21 + t + k[0]));
        pts += b;
      }
      autos += (autos.empty() ? "" : ",") + ("\"t:" + id + ":" + k + "\":[" + pts + "]");
    }
  }
  return "{\"bpm\":140,\"master\":-3,\"tracks\":[" + tracks + "],\"pauto\":{" + autos + "}}";
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "overview-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab", err;
  float K = 1;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--song") song = argv[i + 1];
    if (std::string(argv[i]) == "--scale") K = (float)std::atof(argv[i + 1]);
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  TestHost host;
  host.dir = out + "/state";
  const int W = 1500, H = 950;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(int(W * K), int(H * K), SkColorSpace::MakeSRGB()));
  using clk = std::chrono::steady_clock;
  double now = 0;
  std::vector<double> ms, share;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return;
    const auto t0 = clk::now();
    app.draw(surf->getCanvas(), int(W * K), int(H * K), K, now);
    ms.push_back(std::chrono::duration<double, std::milli>(clk::now() - t0).count());
    share.push_back(app.ui().stats().dirtyShare);
    app.frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto mid = [](std::vector<double> v) { if (v.empty()) return 0.0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
  auto shot = [&](const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n + ".png").c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app.openSong(song), "the song opens");
  settle(0.6);
  ui::ArrangeScreen* A = app.arrangement();
  ui::SongOverview* O = A->songOverview();
  auto S = [&] { return A->song(); };
  auto at = [&](ui::View* v, SkPoint p) { const SkRect r = v->winRect(); return SkPoint{r.left() + p.x(), r.top() + p.y()}; };
  auto wheel = [&](SkPoint p, float dy, uint32_t mods = kPrimary) {
    ScrollEvent e;
    e.x = p.x(); e.y = p.y(); e.dy = dy; e.mods = mods;
    app.scroll(e);
  };
  auto click = [&](SkPoint p, int clicks = 1, uint32_t mods = 0, int button = 0) {
    app.pointer({PointerEvent::Move, p.x(), p.y()});
    app.pointer({PointerEvent::Down, p.x(), p.y(), button, clicks, mods});
    app.pointer({PointerEvent::Up, p.x(), p.y(), button, clicks, mods});
  };
  auto m0 = [&] { return at(A->timeline(), {500, 200}); };
  auto esc = [&] { app.key({true, false, Key::Escape, 0}); };

  // how much two frames differ, 0..255 a pixel
  std::vector<uint32_t> old;
  auto change = [&] {
    SkPixmap pm;
    surf->peekPixels(&pm);
    std::vector<uint32_t> px((size_t)(pm.width() * pm.height()));
    for (int y = 0; y < pm.height(); ++y) std::copy_n(pm.addr32(0, y), pm.width(), px.begin() + (size_t)y * (size_t)pm.width());
    double d = 0;
    if (old.size() == px.size())
      for (size_t q = 0; q < px.size(); ++q)
        for (int b = 0; b < 24; b += 8) d += std::abs(int(px[q] >> b & 255) - int(old[q] >> b & 255));
    d /= 3.0 * (double)px.size();
    old = std::move(px);
    return d;
  };

  // at the far end: a pause, then the push that has to come before the overview does
  auto push = [&] { wheel(m0(), -1); settle(0.5); for (int i = 0; i < 28 && O->shown() == 0; ++i) { wheel(m0(), -1.6f); frame(); } };
  // ---- zooming out: it ends where the overview begins, and only a real push opens it
  const SkPoint m = at(A->timeline(), {500, 200});
  A->follow = false;
  A->play(0);
  settle(0.6);
  share.clear();
  settle(1);
  const double plain = mid(share);
  A->stop();
  settle(0.6);
  for (int i = 0; i < 80 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, A->view().ppb > O->farEnd() * 1.5 ? -30 : -2); settle(0.1); if (O->isOpen()) break; }
  A->zoomTo(1.6, 0, 0, true);
  settle(0.3);
  change();
  std::vector<double> usual;  // an ordinary zoom step of the arrangement, to compare
  for (int i = 0; i < 12; ++i) { wheel(m, -1.5f); frame(); usual.push_back(change()); }
  for (int i = 0; i < 80 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, -2); settle(0.1); }
  settle(0.8);  // what went past it settles back
  check(!O->isOpen() && std::fabs(A->view().ppb - O->farEnd()) < 1e-3, "zooming out stops at the far end first (" + std::to_string(A->view().ppb) + " points a beat)");
  settle(0.8);
  shot("1-far-end");
  const ui::ArrangeScreen::ViewState was = A->viewState();
  change();
  wheel(m, -30);
  float most = 0;
  for (int i = 0; i < 20; ++i) { frame(); most = std::max(most, O->shown()); }
  check(most == 0, "a turn of the wheel there does nothing yet");
  settle(1.2);
  wheel(m, -50);
  for (int i = 0; i < 20; ++i) { frame(); most = std::max(most, O->shown()); }
  check(most > 0 && most < 0.3, "a harder one shows a little of it (" + std::to_string(most) + ")");
  settle(1.2);
  check(!O->isOpen() && A->view().ppb == was.ppb && A->view().x0 == was.x0 && A->view().y0 == was.y0, "left there it settles back to the tracks");
  {  // one long movement, however hard: it ends at the far end
    A->zoomTo(4, 0, 0, true);
    settle(0.5);
    for (int i = 0; i < 200; ++i) { wheel(m, -20); frame(); }
    check(!O->isOpen() && A->view().ppb <= O->farEnd() * 1.0001, "one long zoom out never goes into the overview");
    settle(0.5);
    A->overviewBack([&] { auto v = A->view(); v.ppb = was.ppb; v.x0 = was.x0; v.y0 = was.y0; return v; }());
    A->viewChanged();
    push();
    settle(0.6);
  }
  {  // left halfway: nothing moves, the clips and lanes stay pixel for pixel where and what they are
    push();
    for (int i = 0; i < 40 && O->shown() < 0.35f; ++i) { wheel(m, -1.5f); frame(); }
    settle(0.12);
    const double p0 = O->ppb();
    auto rows = [&] {
      SkPixmap pm;
      surf->peekPixels(&pm);
      std::vector<uint32_t> v;
      const SkRect tl = A->timeline()->winRect();
      const int x0 = int((tl.left() + 120) * K), y0 = int((tl.top() + 90) * K), y1 = int((O->winRect().top() + O->loudRect().top() - 100) * K);
      for (int y = y0; y < y1; ++y) for (int px = x0; px < int((W - 20) * K); ++px) v.push_back(*pm.addr32(px, y));
      return v;
    };
    const auto a0 = rows();
    shot("2-halfway");
    settle(1);
    const auto a1 = rows();
    shot("2-halfway-settled");
    double d = 0;
    size_t moved = 0;
    for (size_t q = 0; q < a0.size(); ++q) {
      int most1 = 0;
      for (int b = 0; b < 24; b += 8) { const int e = std::abs(int(a0[q] >> b & 255) - int(a1[q] >> b & 255)); d += e; most1 = std::max(most1, e); }
      moved += most1 > 24;
    }
    d /= 3.0 * (double)a0.size();
    check(O->isOpen() && O->shown() == 1 && O->ppb() == p0, "left halfway it goes over where it is, without zooming");
    check(d < 1 && double(moved) / (double)a0.size() < 0.01, "and the clips stay as they are (" + std::to_string(d) + " of 255 a pixel, " + std::to_string(100.0 * (double)moved / (double)a0.size()) + " % of them changed)");
    // out again: at once, or after a while with a little more
    const double left = A->view().ppb;
    settle(1);
    double p1 = 0;
    for (int i = 0; i < 200 && O->isOpen(); ++i) { wheel(m, 1.5f); frame(); if (O->shown() == 1) p1 = O->ppb(); }
    check(!O->isOpen() && p1 > left * 1.25 && A->view().ppb > p1, "after a while in it the way out takes a little more zoom (" + std::to_string(p1 / left) + ")");
    A->overviewBack([&] { auto v = A->view(); v.ppb = was.ppb; v.x0 = was.x0; v.y0 = was.y0; v.scale = was.scale; return v; }());
    A->viewChanged();
    settle(0.6);
    for (int i = 0; i < 40 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, -2); settle(0.1); }
    const double end = A->view().ppb;
    push();
    for (int i = 0; i < 60 && O->shown() < 1; ++i) { wheel(m, -3); frame(); }
    const bool in = O->isOpen() && O->shown() == 1;
    int steps = 0;
    for (; steps < 200 && O->isOpen(); ++steps) { wheel(m, 3); frame(); }
    check(in && steps < 45 && std::fabs(A->view().ppb / end - 1) < 0.3, "in it by accident: straight out again (" + std::to_string(steps) + " steps)");
    A->overviewBack([&] { auto v = A->view(); v.ppb = was.ppb; v.x0 = was.x0; v.y0 = was.y0; v.scale = was.scale; return v; }());
    A->viewChanged();
    settle(0.8);
    for (int i = 0; i < 40 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, -2); settle(0.1); }
    settle(0.5);
  }
  // slowly all the way: the picture follows the zoom, no step stands out
  auto way = [&](float dy, const char* name, bool in) {
    std::vector<double> steps;
    float k = O->shown(), back = 0, jump = 0;
    int n = 0;
    settle(0.2);
    change();
    for (int i = 0; i < 200 && (in ? !O->isOpen() || O->shown() < 1 : O->isOpen()); ++i) {
      wheel(m, dy);
      frame();
      const float now1 = O->shown();
      back = std::max(back, in ? k - now1 : now1 - k);
      jump = std::max(jump, std::fabs(now1 - k));
      k = now1;
      steps.push_back(change());
      if (i % 5 == 0 || (!in && O->isOpen() && O->shown() < 0.02f)) shot(std::string(name) + "-" + std::to_string(n++));
    }
    shot(std::string(name) + "-end");
    settle(0.7);
    const double top = steps.empty() ? 0 : *std::max_element(steps.begin(), steps.end());
    check((int)steps.size() > 10 && back <= 1e-4 && jump < 0.1, std::string(name) + ": gradual, never back (" + std::to_string(steps.size()) + " steps, largest " + std::to_string(jump) + ")");
    // a step stands out when it is bigger than an ordinary zoom's and than the steps around it. (Tracks and clips in full colour count
    // for more in every step, so one number for the whole way would call an even fade a jump)
    double out = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
      std::vector<double> by;
      for (size_t j = i > 4 ? i - 4 : 0; j < std::min(steps.size(), i + 5); ++j) if (j != i) by.push_back(steps[j]);
      if (!by.empty() && steps[i] > mid(usual) * 2.5) out = std::max(out, steps[i] / std::max(0.01, mid(by)));
    }
    check(out < 1.5 && top < mid(usual) * 4, std::string(name) + ": no step changes the picture more than an ordinary zoom or the steps around it do");
    std::printf("     picture change a step: usual %.2f, median %.2f, largest %.2f, first %.2f, last %.2f\n", mid(usual), mid(steps), top, steps.empty() ? 0 : steps.front(), steps.empty() ? 0 : steps.back());
  };
  way(-1.5f, "2-way-in", true);
  check(O->isOpen(), "zooming on opens the overview");
  shot("2-open");
  way(1.5f, "2-way-out", false);
  check(!O->isOpen() && O->hidden(), "zooming in goes the same way back");
  settle(0.5);
  for (int i = 0; i < 80 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, -3); settle(0.05); }
  settle(0.8);
  A->overviewBack([&] { auto v = A->view(); v.ppb = was.ppb; v.x0 = was.x0; v.y0 = was.y0; return v; }());
  A->viewChanged();
  settle(0.6);
  wheel(m, -1);
  settle(0.5);
  for (int i = 0; i < 12 && O->shown() < 1; ++i) { wheel(m, -30); settle(0.05); }
  settle(0.6);
  check(O->alpha == 1 && O->ppb() <= was.ppb + 1e-6 && O->ppb() > was.ppb * 0.3, "it takes over the scale: one zoom");
  shot("3-open");
  wheel(m, 5);
  settle(0.3);
  check(O->isOpen(), "a small turn back does not close it");
  for (int i = 0; i < 8; ++i) { wheel(m, -40); settle(0.1); }
  settle(0.4);
  bool all = true;
  int shown = 0;
  float low = 0;
  for (size_t t = 0; t < S()->tracks.size(); ++t) if (const SkRect r = O->rowRect((int)t); !r.isEmpty()) { ++shown; low = std::max(low, r.height()); }
  all = shown * low <= O->loudRect().top() - 34;
  check(all && O->isOpen(), "further out: all " + std::to_string(shown) + " tracks fit above the loudness row");
  shot("4-all-the-way-out");
  esc();
  settle(0.6);
  check(!O->isOpen() && O->hidden() && A->view().ppb == was.ppb && A->view().x0 == was.x0 && A->view().y0 == was.y0, "Esc: back to the same place");
  shot("5-back");

  // ---- from the middle of the song: what is under the pointer stays there all the way out, and all the way back
  for (const bool wide : {false, true}) {
    const std::string how = wide ? " (only wider)" : "";
    app.frame().prefs.set("arrange.zoomStyle", frame::Json(wide ? "wide" : "picture"));
    A->view().ppb = 6; A->view().x0 = S()->endBeat * 0.5; A->setTrackScale(1); A->view().y0 = A->rowTop(9);
    A->viewChanged();
    settle(0.5);
    const auto v0 = A->viewState();
    const SkRect tl = A->timeline()->winRect();
    const float px = m.x() - tl.left(), py = m.y() - tl.top();
    const double beat = v0.x0 + px / v0.ppb;
    int tr = 0;
    while (A->rowTop(tr) + A->rowHeight(tr) < v0.y0 + py) ++tr;
    const float in = (v0.y0 + py - A->rowTop(tr)) / A->rowHeight(tr);
    float offX = 0, offY = 0, moved = 0;
    auto look = [&] {
      if (O->isOpen()) {
        const SkRect r = O->rowRect(tr), o = O->winRect();
        offX = std::max(offX, std::fabs(o.left() + O->xOf(beat) - m.x()));
        offY = std::max(offY, std::fabs(o.top() + r.top() + in * r.height() - m.y()));
      } else {
        offX = std::max(offX, (float)std::fabs((beat - A->view().x0) * A->view().ppb - px));
        offY = std::max(offY, std::fabs(A->rowTop(tr) + in * A->rowHeight(tr) - A->view().y0 - py));
      }
      moved = std::max({moved, offX, offY});
    };
    bool rested = false;
    for (int i = 0; i < 400 && O->shown() < 1; ++i) {
      wheel(m, -2.5f); frame(); look();
      if (!rested && A->view().ppb <= O->farEnd(!wide) * 1.0001) { rested = true; settle(0.5); }
    }
    settle(0.7);
    look();
    check(O->isOpen() && offX < 1, "out from the middle: the bar under the pointer stays there, " + std::to_string(offX) + " points off at most" + how);
    check(offY < 1.5f, "and so does the track, " + std::to_string(offY) + " points" + how);
    shot(wide ? "5-middle-wide" : "5-middle");
    const double farX = O->xOf(0);
    for (int i = 0; i < 6; ++i) { wheel(m, -4); frame(); }
    settle(0.4);
    check(O->xOf(0) >= farX - 1, "further out it does not slide to the left either" + how);
    offX = offY = 0;
    for (int i = 0; i < 400 && (O->isOpen() || A->view().ppb < v0.ppb * 0.999); ++i) { wheel(m, O->isOpen() || A->view().ppb < v0.ppb * 0.9 ? 2.5f : 0.2f); frame(); look(); }
    settle(0.4);
    look();
    check(!O->isOpen() && offX < 1.5f && offY < 2, "and all the way back in (" + std::to_string(offX) + ", " + std::to_string(offY) + ")" + how);
    check(std::fabs(A->view().x0 - v0.x0) * v0.ppb < 12 && std::fabs(A->view().y0 - v0.y0) < 12, "to where it was" + how);
  }
  app.frame().prefs.reset("arrange.zoomStyle");
  {  // zoomed in again with the pointer somewhere else: the place that was left
    A->view().x0 = 0; A->view().y0 = 0; A->setTrackScale(1);
    A->viewChanged();
    for (int i = 0; i < 80 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, A->view().ppb > O->farEnd() * 1.5 ? -30 : -2); settle(0.1); }
    settle(0.8);
    const auto left = A->viewState();
    push();
    for (int i = 0; i < 60 && O->shown() < 1; ++i) { wheel(m, -2); frame(); }
    settle(0.5);
    const SkPoint m2 = at(A->timeline(), {620, 260});
    float k = 1;
    for (int i = 0; i < 60 && O->isOpen(); ++i) { wheel(m2, 2); k = O->shown(); frame(); if (O->shown() < 0.05f) break; }
    settle(0.8);
    check(!O->isOpen() && A->view().ppb == left.ppb && A->view().x0 == left.x0 && A->view().y0 == left.y0, "zooming in elsewhere goes back to exactly where it was left");
  }

  // ---- Shift+O: the whole song
  app.key({true, false, Key::O, kShift});
  for (int i = 0; i < 16; ++i) { frame(); if (i % 2 == 0) shot("6-key-" + std::to_string(i / 2)); }
  settle(0.6);
  check(O->isOpen() && O->xOf(0) >= 0 && O->xOf(S()->endBeat) <= O->bounds().width(), "Shift+O: the whole song from its start to its end");
  check(O->winRect().bottom() <= H && O->loudRect().height() > 30, "the loudness row lies at the bottom, in the clear");
  shot("6-shift-o");

  // ---- selecting clips
  std::vector<std::pair<int, int>> two;
  for (size_t t = 0; t < S()->tracks.size() && two.size() < 2; ++t)
    for (size_t c = 0; c < S()->tracks[t].clips.size() && two.size() < 2; ++c)
      if (const SkRect r = O->clipRect((int)t, (int)c); S()->tracks[t].clips[c].chain < 0 && r.width() > 4 && r.top() > 34 && (two.empty() || two[0].first != (int)t)) two.push_back({(int)t, (int)c});
  check(two.size() == 2, "two clips to click");
  auto mClip = [&](int i) { const SkRect r = O->clipRect(two[(size_t)i].first, two[(size_t)i].second); return at(O, {r.centerX(), r.centerY()}); };
  auto idOf = [&](int i) { return S()->tracks[(size_t)two[(size_t)i].first].clips[(size_t)two[(size_t)i].second].id; };
  const double cur = A->cursor();
  click(mClip(0));
  settle(0.2);
  check(A->sel == std::set<std::string>{idOf(0)} && A->selTrack == two[0].first && A->cursor() == cur, "a click selects the clip and its track");
  click(mClip(1), 1, kShift);
  settle(0.2);
  check(A->sel.size() == 2 && A->sel.count(idOf(1)), "Shift-click adds one");
  shot("7-selected");
  click(mClip(1), 1, kShift);
  settle(0.2);
  check(A->sel == std::set<std::string>{idOf(0)}, "and takes it out again");
  const uint64_t before = O->paints;
  settle(0.5);
  check(O->paints == before, "nothing is drawn while nothing changes");
  A->toggleTrack(two[0].first, "mute");
  settle(0.2);
  check(O->paints > before, "a change of the song shows at once");
  S()->undo();
  A->edited(true);
  settle(0.3);

  // ---- the ruler, dragging, the menu
  click(at(O, {O->xOf(32) + 1, 26}));
  settle(0.2);
  check(std::fabs(A->cursor() - 32) < 5, "a click on the ruler moves the playhead (" + std::to_string(A->cursor()) + ")");
  {
    const double b0 = O->beatAt(400);
    const SkPoint p = at(O, {400, 300});
    app.pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    app.pointer({PointerEvent::Move, p.x() - 60, p.y()});
    app.pointer({PointerEvent::Up, p.x() - 60, p.y(), 0, 1, 0});
    settle(0.1);
    check(std::fabs(O->beatAt(340) - b0) < 0.5, "dragging moves the picture with the mouse");
  }

  // ---- playing: the playhead moves on its own, only the loudness row is drawn
  A->play(0);
  settle(0.6);
  const double x0 = A->view().x0;
  ms.clear();
  share.clear();
  settle(1.5);
  check(A->playing() && O->isOpen() && A->view().x0 == x0, "the song plays, the overview stays put");
  check(mid(share) < plain + 0.005, "a playing frame redraws no more than in the arrangement (median " + std::to_string(mid(share)) + ", there " + std::to_string(plain) + ", " + std::to_string(mid(ms)) + " ms)");
  shot("8-playing");
  A->stop();
  settle(0.5);

  // ---- a double-click zooms far in
  const double whole = O->ppb();
  const SkPoint dbl = mClip(1);
  const double beat = O->beatAt(dbl.x() - O->winRect().left());
  click(dbl);
  click(dbl, 2);
  settle(0.6);
  const double there = A->view().x0 + (dbl.x() - A->timeline()->winRect().left()) / A->view().ppb;
  check(!O->isOpen() && A->view().ppb >= whole * 6 - 1e-6 && A->timelineWidth() / A->view().ppb <= 64.5, "a double-click: far in (" + std::to_string(A->view().ppb / whole) + " times)");
  const double seen = (beat - A->view().x0) * A->view().ppb;
  check(std::fabs(there - beat) < 2 || (seen > 0 && seen < A->timelineWidth() * 0.1), "at the spot that was clicked (" + std::to_string(there) + " / " + std::to_string(beat) + ")");
  shot("9-double-click");

  // ---- zooming in leaves it in one go, and it does not come back by itself
  app.key({true, false, Key::O, kShift});
  settle(0.6);
  int flips = 0;
  bool last = true;
  for (int i = 0; i < 20; ++i) { wheel(m, 24); settle(0.05); if (O->isOpen() != last) { last = O->isOpen(); ++flips; } }
  check(!O->isOpen() && flips == 1, "zooming in leaves the overview once, without flicker");
  settle(0.5);

  // ---- the setting, an editor in a clip, another page
  app.frame().prefs.set("arrange.overview", frame::Json(false));
  for (int i = 0; i < 40; ++i) { wheel(m, -60); settle(0.05); }
  check(!O->isOpen() && A->view().ppb < O->farEnd() + 1e-3, "switched off in Settings: zooming out never opens it (" + std::to_string(A->view().ppb) + ")");
  app.key({true, false, Key::O, kShift});
  settle(0.5);
  check(O->isOpen(), "Shift+O still does");
  {
    fn::WithLiveParts parts;  // the Clips view is put away for now (core/live_parts.h)
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    settle(0.2);
    check(!O->isOpen() && O->hidden(), "the Clips page closes it");
    A->setMode(ui::ArrangeScreen::Mode::Arrangement);
  }
  app.frame().prefs.reset("arrange.overview");
  settle(0.2);
  A->setHeadersRight(true);
  settle(0.2);
  app.key({true, false, Key::O, kShift});
  settle(0.6);
  shot("10-headers-right");
  check(O->isOpen() && O->xOf(S()->endBeat) < O->bounds().width() - 120, "with the track headers on the right the names are on the right too");
  esc();
  settle(0.5);
  A->setHeadersRight(false);

  // ---- a big song
  {
    song::Song big;
    fm::Value v;
    fm::json::read(bigSong(), v, err);
    big.openValue(v, "Big");
    const std::string f = out + "/big.421";
    check(big.save(f, err) && app.openSong(f), "a song with 60 tracks, 960 clips and 180 automations opens " + err);
  }
  settle(0.6);
  ms.clear();
  for (int i = 0; i < 20; ++i) { wheel(m, i < 10 ? 3 : -3); frame(); }
  std::printf("     zooming the arrangement: %.1f ms a frame\n", mid(ms));
  settle(0.4);
  app.key({true, false, Key::O, kShift});
  ms.clear();
  settle(0.35);
  std::printf("     the way in by key: %.1f ms a frame (%d frames, longest %.1f)\n", mid(ms), (int)ms.size(), ms.empty() ? 0 : *std::max_element(ms.begin(), ms.end()));
  check(O->isOpen(), "the overview of it opens");
  settle(0.3);
  shot("11-big");
  ms.clear();
  for (int i = 0; i < 30; ++i) { wheel(m, i < 15 ? 3 : -3); frame(); }
  std::printf("     zooming the whole picture: %.1f ms a frame\n", mid(ms));
  for (int i = 0; i < 40 && O->isOpen(); ++i) { wheel(m, 20); settle(0.05); }
  settle(0.6);
  for (int i = 0; i < 80 && A->view().ppb > O->farEnd() * 1.0001; ++i) { wheel(m, -10); settle(0.05); }
  settle(0.8);
  push();
  ms.clear();
  for (int i = 0; i < 60 && O->shown() < 1; ++i) { wheel(m, -1.5f); frame(); }
  std::printf("     the way in by zoom: %.1f ms a frame (%d frames, longest %.1f)\n", mid(ms), (int)ms.size(), ms.empty() ? 0 : *std::max_element(ms.begin(), ms.end()));
  settle(0.5);
  check(O->isOpen(), "the big song opens by zoom too");
  settle(0.4);
  A->play(0);
  settle(0.5);
  ms.clear();
  share.clear();
  settle(1);
  check(mid(share) < plain + 0.005, "playing it redraws a small share (median " + std::to_string(mid(share)) + ", " + std::to_string(mid(ms)) + " ms)");
  A->stop();

  // ---- Ilja's song of 25 Dec: nearly empty, one track with automation in open lanes
  {
    song::Song few;
    fm::Value v;
    const std::string js = R"({"bpm":120,"tracks":[{"id":"a","name":"One","kind":"audio","color":"#7ab8ff","vol":0.8,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[]},
      {"id":"b","name":"Two","kind":"audio","color":"#d94f8a","vol":0.8,"pan":0,"fx":[],"sends":{},"lanes":["p:t:b:vol","p:t:b:pan"],"clips":[]}],
      "pauto":{"t:b:pan":[{"b":0,"v":0.4},{"b":8,"v":0.9},{"b":12,"v":0.1},{"b":22.5,"v":0.5}]}})";
    fm::json::read(js, v, err);
    few.openValue(v, "Few");
    const std::string f = out + "/few.421";
    check(few.save(f, err) && app.openSong(f), "a nearly empty song opens " + err);
    settle(0.6);
    check(S()->tracks.size() == 2 && S()->tracks[1].lanes.size() == 2, "with two open lanes");
    A->view().ppb = 60; A->view().x0 = 0; A->view().y0 = 0; A->setTrackScale(1);
    A->viewChanged();
    settle(0.5);
    for (int i = 0; i < 200; ++i) { wheel(m, -6); frame(); }
    check(!O->isOpen() && A->view().ppb < 16 && std::fabs(A->trackScale() - A->minTrackScale()) < 1e-3, "it zooms out to thin tracks and a small song first (" + std::to_string(A->view().ppb) + ")");
    A->view().x0 = -4; A->view().ppb = O->farEnd(false); A->setTrackScale(1);  // only wider: tall tracks, so the places show
    A->viewChanged();
    settle(0.5);
    const float top = A->timeline()->winRect().top() + A->rowTop(1) - A->view().y0, tall = A->rowTop(2) - A->rowTop(1), clips = A->rowHeight(1);
    shot("12-few-before");
    app.frame().prefs.set("arrange.zoomStyle", frame::Json("wide"));
    settle(0.2);
    push();
    const float k = O->shown();
    const SkRect r = O->rowRect(1);
    check(O->isOpen() && k < 0.3 && std::fabs(r.top() + O->winRect().top() - top) < 1.5f && std::fabs(r.height() - tall) < 1.5f && clips < tall, "the overview lies over the track and its lanes (" + std::to_string(r.top() + O->winRect().top() - top) + ", " + std::to_string(r.height() - tall) + ")");
    for (int i = 0; i < 40 && O->shown() < 1; ++i) { wheel(m, -2); frame(); }
    settle(0.5);
    const SkRect q = O->rowRect(1);
    check(std::fabs((m.y() - O->winRect().top() - q.top()) / q.height() - (m.y() - top) / tall) < 0.02f && q.height() > tall * 0.5f, "all the way too: what was under the pointer still is");
    shot("13-few-overview");
    app.frame().prefs.reset("arrange.zoomStyle");
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
