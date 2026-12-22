// Fortuan Native: the master's loudness button and window in the whole app, headless.
//   fortuan_native_loud_test --out DIR [--song FILE] [--engine SECONDS]
// With the test clock (made-up meters): the button, its narrow forms, the window, pin, target, Reset, idle. With --engine
// (FN_ENGINE builds) the song plays in 421Thalamus and the integrated loudness must arrive and start again on Reset.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

#include "../../engine/mix/meters.h"
#include "arrange/loudness.h"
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
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  int W = 0, H = 0;
  double now = 0;
  bool real = false;
  void size(int w, int h) { W = w; H = h; surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, SkColorSpace::MakeSRGB())); }
  int frames(int n) {
    int drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (real) std::this_thread::sleep_for(std::chrono::milliseconds(16));
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      ++drawn;
    }
    return drawn;
  }
  void png(const std::string& p) {
    SkFILEWStream f(p.c_str());
    SkPixmap m;
    if (surf->peekPixels(&m)) SkPngEncoder::Encode(&f, m, {});
  }
  void press(SkPoint p, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    e.kind = PointerEvent::Move; app->pointer(e);
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(3);
  }
  void drag(SkPoint a, SkPoint b) {
    PointerEvent e;
    e.x = a.x(); e.y = a.y(); e.clicks = 1;
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Move;
    for (int i = 1; i <= 8; ++i) { e.x = a.x() + (b.x() - a.x()) * i / 8; e.y = a.y() + (b.y() - a.y()) * i / 8; app->pointer(e); frames(1); }
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(3);
  }
};
SkPoint mid(const ui::View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }
ui::View* find(ui::View* v, const std::string& what) {
  if (v->describe() == what) return v;
  for (auto& k : v->children()) if (ui::View* f = find(k.get(), what)) return f;
  return nullptr;
}
// the engine's own measurement against the published test signals (EBU Tech 3341 and 3342): stereo 1 kHz sines
struct Part { double db, secs; };
void measured(const std::vector<Part>& parts, double I, double range, const char* what) {
  al::Loudness l;
  l.setRate(48000);
  long n = 0;
  for (auto& p : parts) {
    const double a = std::pow(10, p.db / 20);
    for (long k = 0; k < (long)(p.secs * 48000); ++k, ++n) { const float s = (float)(a * std::sin(2 * 3.14159265358979 * 1000 * (double)n / 48000)); l.push(s, s); }
  }
  l.prog.read();
  char t[160];
  std::snprintf(t, sizeof t, "%s: %.2f LUFS, range %.1f LU", what, l.prog.I, l.prog.range);
  check((I > 0 || std::fabs(l.prog.I - I) <= 0.1) && (range < 0 || std::fabs(l.prog.range - range) <= 1), t);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "loud-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  double engine = 0;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
    else if (a == "--engine") engine = std::atof(argv[i + 1]);
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
#ifdef FN_ENGINE
  if (engine > 0) song::useThalamus(argv[0]);
#endif
  if (engine <= 0) {
    measured({{-23, 20}}, -23, -1, "Tech 3341 case 1");
    measured({{-33, 20}}, -33, -1, "Tech 3341 case 2");
    measured({{-36, 10}, {-23, 60}, {-36, 10}}, -23, -1, "Tech 3341 case 3");
    measured({{-72, 10}, {-36, 10}, {-23, 60}, {-36, 10}, {-72, 10}}, -23, -1, "Tech 3341 case 4");
    measured({{-26, 20}, {-20, 20.1}, {-26, 20}}, -23, -1, "Tech 3341 case 5");
    measured({{-20, 20}, {-30, 20}}, 1, 10, "Tech 3342 case 1");
    measured({{-20, 20}, {-15, 20}}, 1, 5, "Tech 3342 case 2");
    measured({{-40, 20}, {-20, 20}}, 1, 20, "Tech 3342 case 3");
  }
  {  // the plus-minus: none at first, wide for a sound that jumps, narrower the longer it is heard, settled for an even one
    auto heard = [](double secs, double jump) {
      ui::LoudModel m;
      ui::LoudWindow w(m, false, nullptr);
      song::Meter t;
      t.lufsI = -14;
      for (int i = 0; i < (int)(secs * 10); ++i) { t.lufsM = t.lufsS = (float)(-14 + (i / 4 % 2 ? jump : -jump)); m.step(i * 0.1, &t, true); }
      return m.plusMinus();
    };
    const float none = heard(1, 3), some = heard(20, 3), more = heard(200, 3), even = heard(20, 0);
    char t[120];
    std::snprintf(t, sizeof t, "Plus-minus: %.2f after 1 s, %.2f after 20, %.2f after 200, %.2f for an even sound", none, some, more, even);
    check(none < 0 && some > 0.3 && more > 0 && more < some / 2.5 && even >= 0 && even < 0.01, t);
  }
  song::setSimMeters(engine <= 0);
  Rig r;
  r.host.dir = out + "/state";
  r.size(1920, 1000);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  r.frames(10);
  check(r.app->openSong(song), "the song opens");
  r.frames(20);
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::LoudModel& L = A->loud;
  ui::LoudButton* B = A->loudButton();
  if (engine > 0) {
    r.real = true;
    for (int i = 0; i < 3000 && A->engine().loading(); ++i) r.frames(1);
    A->play(128);
    r.frames(int(engine * 60));
    std::printf("421Thalamus: S %.1f I %.1f range %.1f peak %.3f\n", L.S, L.I, L.lra, L.tpMax);
    check(L.S > -60 && L.S < 3, "short-term loudness arrives from 421Thalamus");
    check(std::fabs(L.I - L.S) < 12 && L.I > -60, "integrated loudness arrives from 421Thalamus");
    check(L.tpMax > 0.01f, "the highest true peak arrives");
    check(L.count() > int(engine * 7), "the history gets about ten points a second (" + std::to_string(L.count()) + ")");
    r.press(mid(B));
    check(L.window != nullptr, "a click on the button opens the window");
    r.frames(10);
    r.png(out + "/loud-engine.png");
    A->stop();
    r.frames(60);
    L.reset();
    r.frames(60);
    check(L.I < -69 && L.tpMax < 0.01f, "Reset starts the integrated measurement again in the engine");
    r.app.reset();
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  check(B && !B->compact && B->winRect().width() > 115, "the loudness button is in the bar, full size in a wide window");
  check(B->winRect().left() >= find(B->parent(), "Mixer")->winRect().right() - 1, "it sits right of the Mixer button");
  A->play(0);
  r.frames(60 * 8);
  check(L.count() > 60, "the history fills while the song plays (" + std::to_string(L.count()) + ")");
  r.png(out + "/loud-bar.png");
  r.press(mid(B));
  check(L.window != nullptr, "a click opens the window");
  r.frames(30);
  r.png(out + "/loud-window.png");
  check(L.window && L.window->message().rfind("On target.", 0) == 0, "Spotify's -14 and -14.6 measured: on target");
  L.setTarget("psy");
  r.frames(5);
  check(L.window->message().find("7.6 dB quieter") != std::string::npos, "a target of -7: " + L.window->message());
  L.setTarget("ebu");
  r.frames(5);
  check(L.window->message().find("8.4 dB louder") != std::string::npos, "a target of -23: " + L.window->message());
  L.setTarget("spot");
  // moved by its title
  SkRect w0 = L.window->winRect();
  r.drag({w0.left() + 60, w0.top() + 18}, {w0.left() - 240, w0.top() - 182});
  SkRect w1 = L.window->winRect();
  check(std::fabs(w1.left() - w0.left() + 300) < 2 && std::fabs(w1.top() - w0.top() + 200) < 2, "the window moves by its title");
  // pinned: small, see-through, stays open
  r.press(mid(find(L.window, "Pin: stays open while you work, as see-through glass")));
  check(L.window && L.window->pinned() && std::fabs(L.window->winRect().left() - w1.left()) < 1, "Pin keeps its place");
  r.frames(20);
  r.png(out + "/loud-pinned.png");
  r.press({1400, 300});
  check(L.window != nullptr, "pinned: a click elsewhere leaves it open");
  r.press(mid(find(L.window, "Unpin")));
  check(L.window && !L.window->pinned(), "Unpin brings the full window back");
  r.press({1500, 60});
  check(L.window == nullptr, "not pinned: a click elsewhere closes it");
  r.press(mid(B));
  r.press(mid(B));
  check(L.window == nullptr, "the button closes it again");
  // the narrow forms: nothing leaves the bar
  for (int w : {1600, 1440, 1360}) {
    r.size(w, 900);
    r.frames(10);
    const SkRect c = A->cpuMeter()->winRect(), b = B->winRect();
    check(c.right() <= w - 10 && b.width() >= 56, "a window of " + std::to_string(w) + ": the bar ends at " + std::to_string((int)c.right()));
    r.png(out + "/loud-bar-" + std::to_string(w) + ".png");
  }
  r.size(1920, 1000);
  r.frames(10);
  check(!B->compact && B->winRect().width() > 115, "wide again: full size again");
  // at rest nothing is drawn
  A->stop();
  r.frames(240);
  const int idle = r.frames(120);
  check(idle <= 10, "stopped: " + std::to_string(idle) + " frames drawn in two seconds");
  L.setTarget("club");
  r.app->frame().prefs.save();
  r.app.reset();
  Rig q;
  q.host.dir = out + "/state";
  q.size(1920, 1000);
  q.app = std::make_unique<AppCore>(q.host, 0, false);
  q.frames(5);
  check(std::string(q.app->arrangement()->loud.target().id) == "club", "the target is kept for the next start");
  q.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
