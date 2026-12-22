// Fortuan Native (task NBM): headless check of the benchmark B1 run on the test clock (no sound, CPU raster).
//   fortuan_native_bench_test --out DIR [--size light|normal|heavy|all] [--scale 0.1] [--engine 1]
// --engine 1: the real 421Thalamus and the wall clock at 60 frames a second, so the report's numbers are measured ones
// (task SPB; the null sound device on Linux, FN_LOOKAHEAD_MS=0 = without look-ahead).
// Opens the web-made B1 songs, runs every native step (shortened by --scale), writes the report and checks its parts.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#include "bench/b1.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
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
  std::string clip, dir;
  bool quitAsked = false;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override { quitAsked = true; }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
}  // namespace

int main(int argc, char** argv) {
  std::string out = "bench-out", size = "light";
  double scale = 0.1;
  bool real = false;
  for (int i = 1; i + 1 < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    if (a == "--size") size = argv[i + 1];
    if (a == "--engine") real = std::string(argv[i + 1]) == "1";
    if (a == "--scale") scale = std::atof(argv[i + 1]);
  }
  fs::create_directories(out + "/settings");
  TestHost host;
  host.dir = out + "/settings";
#ifdef FN_ENGINE
  if (real) song::useThalamus();
#endif
  auto app = std::make_unique<AppCore>(host, 200, false);
  const int W = 1280, H = 800;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  check(!bench::B1Runner::songDir().empty(), "B1 songs found: " + bench::B1Runner::songDir());
  bench::B1Runner& b = app->bench();
  b.stepScale = scale;
  b.outDirOverride = out;
  int mixerStarts = 0, mixerFrames = 0;
  b.port("mixer", {[&] { ++mixerStarts; }, [&](double) { ++mixerFrames; }, nullptr});  // how a later stage plugs in its step
  b.start(size, false, true);
  double now = 0;
  int frames = 0;
  using clk = std::chrono::steady_clock;
  const auto start = clk::now();
  auto secs = [&] { return std::chrono::duration<double>(clk::now() - start).count(); };
  double lastFrame = 0;
  while ((b.running() || frames < 5) && now < 900) {
    if (real) {  // the next 60th of a second on the wall clock (a late frame waits for the one after it, as a display does)
      const double next = std::floor(secs() * 60 + 1) / 60;
      std::this_thread::sleep_until(start + std::chrono::duration_cast<clk::duration>(std::chrono::duration<double>(next)));
      now = next;
    } else {
      now += 1 / 60.0;
    }
    if (!app->needsFrame(now)) continue;
    const double t0 = secs();
    if (app->prepare(W, H, 1, now)) {
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({real ? (secs() - t0) * 1000 : 1.5, 0.8, real ? (now - lastFrame) * 1000 : 1000 / 60.0});
    }
    lastFrame = now;
    ++frames;
  }
  check(!b.running(), "the run ends by itself");
  check(host.quitAsked, "--bench-quit quits after the run");
  const auto& R = b.results();
  size_t want = size == "all" ? 3 : 1;
  check(R.size() == want, "one result per size");
  for (auto& r : R) {
    check(r.error.empty(), r.size + ": no error " + r.error);
    check(r.tracks == (r.size == "light" ? 8 : r.size == "normal" ? 24 : 64), r.size + ": track count " + std::to_string(r.tracks));
    int ran = 0, skipped = 0;
    for (auto& s : r.steps) (s.skipped.empty() ? ran : skipped)++;
    check(ran == 5 && skipped == 7, r.size + ": 5 steps ran (play, mixer via its port, scroll, idle, mute/solo), 7 not ported yet: " + std::to_string(ran) + "/" + std::to_string(skipped));
    for (auto& s : r.steps)
      if (s.skipped.empty() && s.key != "idle") check(s.frames + s.same > 10 && s.fps > (real ? 5 : 20), r.size + " " + s.key + ": frames drawn " + std::to_string(s.frames));
    for (auto& s : r.steps)
      if (s.key == "idle") check(s.frames - s.copyOnly <= 6, r.size + ": idle redraws (almost) nothing: " + std::to_string(s.frames - s.copyOnly) +
                                 " frames with changes (" + std::to_string(s.copyOnly) + " copy-only: the run's own wake for the step end keeps the clock)");
  }
  // after the run: the song is open and stopped, nothing changes -> after a second no frame at all (no pending wakes)
  int late = 0;
  for (double end = now + 8; now < end;) {  // the "Benchmark done" notification shows 4 s
    now += 1 / 60.0;
    if (app->needsFrame(now)) { app->draw(surf->getCanvas(), W, H, 1, now); app->frameDone({1.5, 0.8, 1000 / 60.0}); if (now > end - 2) ++late; }
  }
  check(late == 0, "stopped and unchanged: zero frames once the done notification has gone (" + std::to_string(late) + ")");
  check(mixerStarts == (int)want && mixerFrames > 5, "a port's start and each run in its step");
  std::string rep = b.lastReport();
  std::printf("\n%s\n", rep.c_str());
  check(rep.find("FORTUAN NATIVE BENCHMARK B1") == 0, "report header");
  check(rep.find("== STEPS") != std::string::npos && rep.find("== NATIVE vs WEB") != std::string::npos, "report: steps and side by side");
  check(rep.find("not in the native app yet") != std::string::npos, "report lists the skipped steps");
  check(fs::exists(b.lastReportPath()), "report file written: " + b.lastReportPath());
  check(host.clip == rep, "the last report is on the clipboard");
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "PASS", gFails);
  return gFails ? 1 : 0;
}
