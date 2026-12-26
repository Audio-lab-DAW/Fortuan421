// Fortuan Native: what still moves after Stop moves as smoothly as while the song plays (Ilja, 26 Dec 2026: "when you
// pause, a lot of the visuals lag"). Plays a benchmark song through the real 421Thalamus on the wall clock (null sound
// device), stops it, and counts the pictures each moving part is given in every quarter second afterwards.
//   fortuan_native_fluid_test --out DIR [--size light|normal|heavy] [--hz 120] [--mixer 0|1]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "arrange/analyser.h"
#include "arrange/arrange.h"
#include "bench/b1.h"
#include "core/app_core.h"
#include "mixer/mixer.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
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
  std::string clip, dir;
  double hz = 120;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return hz; }
};
}  // namespace

int main(int argc, char** argv) {
  std::string out = "fluid-out", size = "light";
  double hz = 120;
  bool mixer = false;
  for (int i = 1; i + 1 < argc; ++i) {
    const std::string a = argv[i], v = argv[i + 1];
    if (a == "--out") out = v;
    if (a == "--size") size = v;
    if (a == "--hz") hz = std::clamp(std::atof(v.c_str()), 30.0, 480.0);
    if (a == "--mixer") mixer = v == "1";
  }
  fs::remove_all(out + "/settings");
  fs::create_directories(out + "/settings");
  const int W = 1280, H = 800;
  TestHost host;
  host.dir = out + "/settings";
  host.hz = hz;
  song::useThalamus();
  auto app = std::make_unique<AppCore>(host, 200, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  ui::ArrangeScreen* a = app->arrangement();
  ui::Window& w = app->ui();

  using clk = std::chrono::steady_clock;
  const auto t0 = clk::now();
  auto secs = [&] { return std::chrono::duration<double>(clk::now() - t0).count(); };
  double now = 0;
  struct Part { std::map<int, int> n; };
  std::map<std::string, Part> parts;
  std::map<int, int> shown;
  std::vector<std::string> asked;
  std::vector<double> late;
  double from = -1, worst = 0;
  w.onInvalid = [&](const ui::View* v, const SkRect&) {
    if (from < 0 || !v) return;
    std::string n;
    for (const ui::View* p = v; p && n.empty(); p = p->parent()) { n = p->describe(); if (!n.empty() && p != v) n = "in " + n; }
    if (n.empty()) { const SkRect r = v->winRect(); char q[64]; std::snprintf(q, sizeof q, "at %.0f,%.0f %.0fx%.0f", r.left(), r.top(), r.width(), r.height()); n = q; }
    n = n.substr(0, 34);
    if (std::find(asked.begin(), asked.end(), n) == asked.end()) asked.push_back(n);
  };
  auto run = [&](double seconds, const std::function<bool()>& until = {}) {
    for (const double end = secs() + seconds; secs() < end && !(until && until());) {
      const double next = std::floor(secs() * hz + 1) / hz;
      std::this_thread::sleep_until(t0 + std::chrono::duration_cast<clk::duration>(std::chrono::duration<double>(next)));
      now = next;
      asked.clear();
      if (!app->needsFrame(now)) continue;
      const double b = secs();
      const bool drew = app->prepare(W, H, 1, now);
      if (drew) {
        app->draw(surf->getCanvas(), W, H, 1, now);
        app->frameDone({(secs() - b) * 1000, 0.5, 1000 / hz});
      }
      if (from < 0) continue;
      worst = std::max(worst, (secs() - b) * 1000);
      if (secs() - b > 1 / hz) late.push_back(now - from);
      const int q = (int)std::floor((now - from) * 4);
      if (drew) ++shown[q];
      for (auto& n : asked) ++parts[n].n[q];
    }
  };
  run(0.5);
  for (ui::View* l : w.layers()) w.closeLayer(l);
  check(app->openSong(bench::B1Runner::songDir() + "/bench-B1-" + size + ".421"), "the song opens");
  app->showArrangement(true);
  run(60, [&] { return !a->engine().loading() && a->song(); });
  run(1.5);
  if (mixer == a->mixer()->hidden()) a->toggleMixer();
  a->analysers.show();
  run(1);
  a->play(0);
  run(3);
  check(a->playing(), "it plays");
  from = now;
  run(1);
  auto table = [&](const char* title, int cells) {
    std::printf("\n%s: pictures in each quarter second (display: %.0f)\n  %-36s", title, hz / 4, "frames shown");
    for (int i = 0; i < cells; ++i) std::printf("%4d", shown.count(i) ? shown[i] : 0);
    std::printf("\n");
    for (auto& [n, p] : parts) {
      std::printf("  %-36s", n.c_str());
      for (int i = 0; i < cells; ++i) std::printf("%4d", p.n.count(i) ? p.n[i] : 0);
      std::printf("\n");
    }
    std::printf("  longest frame %.1f ms, %zu longer than the display's\n", worst, late.size());
  };
  table("PLAYING", 4);
  // pictures a quarter second, on average, from cell p to cell q
  auto rate = [&](const std::string& n, int p, int q) {
    double sum = 0;
    if (auto it = parts.find(n); it != parts.end()) for (int i = p; i < q; ++i) sum += it->second.n.count(i) ? it->second.n[i] : 0;
    return sum / (q - p);
  };
  auto said = [](double v) { char b[24]; std::snprintf(b, sizeof b, "%.1f", v * 4); return std::string(b); };
  const double ana = rate("Analyser", 0, 4), lev = rate("in levels", 0, 4);
  check(ana * 4 >= 18, "the analyser while it plays: " + said(ana) + " pictures a second");
  if (!mixer) check(lev * 4 >= 25, "the levels while it plays: " + said(lev) + " a second (a 60 Hz display once made 20 of 30)");
  parts.clear(); shown.clear(); late.clear(); worst = 0;
  from = now;
  a->stop();
  run(5);
  table("AFTER STOP", 20);
  check(rate("Analyser", 0, 6) >= ana * 0.8, "the analyser goes on as smoothly for the second and a half after Stop: " + said(rate("Analyser", 0, 6)) + " pictures a second (it was 4)");
  int rest = 0;
  for (int i = 16; i < 20; ++i) rest += shown.count(i) ? shown[i] : 0;
  check(rest <= 4, "four seconds after Stop nothing moves any more: " + std::to_string(rest) + " frames in a second");
  w.onInvalid = nullptr;
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "PASS", gFails);
  return gFails ? 1 : 0;
}
