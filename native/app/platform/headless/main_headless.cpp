// Fortuan Native (task NUI stage 3): the headless platform. Draws the app core with Skia's CPU raster backend into one
// surface, feeds it a fixed script of input events, writes PNGs and a JSON summary, and fails on any broken contract.
//   fortuan_native_headless --out DIR [--frames 180] [--size 1280x800] [--scale 2] [--shapes 2000] [--fonts DIR (WASM)]
// Used by CI on Linux (and runnable on Mac/Windows). Exit code 0 = every check passed.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace {

struct HeadlessHost : fn::Host {
  std::string clip, dir;
  int frameRequests = 0;
  bool quitAsked = false, fullScreen = false;
  sk_sp<SkFontMgr> fm = fn::makeSystemFontMgr();
  void requestFrame() override { ++frameRequests; }
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({"/tmp/picked.421"}); }
  void toggleFullScreen() override { fullScreen = !fullScreen; }
  void minimize() override {}
  void quit() override { quitAsked = true; }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

int gFails = 0;
std::string gLog;
void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) ++gFails;
  gLog += std::string(ok ? "ok   " : "FAIL ") + what + "\n";
}

bool writePng(SkSurface* s, const std::string& path) {
  SkPixmap pm;
  if (!s->peekPixels(&pm)) return false;
  SkFILEWStream f(path.c_str());
  return f.isValid() && SkPngEncoder::Encode(&f, pm, {});
}

// distinct colours in a coarse sample: a blank or broken frame has very few
int distinctColours(SkSurface* s) {
  SkPixmap pm;
  s->peekPixels(&pm);
  std::set<uint32_t> c;
  for (int y = 0; y < pm.height(); y += 7)
    for (int x = 0; x < pm.width(); x += 7) c.insert(*pm.addr32(x, y));
  return (int)c.size();
}

uint64_t hashPixels(SkSurface* s) {
  SkPixmap pm;
  s->peekPixels(&pm);
  uint64_t h = 1469598103934665603ull;
  for (int y = 0; y < pm.height(); ++y) {
    const uint32_t* row = pm.addr32(0, y);
    for (int x = 0; x < pm.width(); ++x) h = (h ^ row[x]) * 1099511628211ull;
  }
  return h;
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "nui-headless";
  int frames = 180, w = 1280, h = 800, shapes = 2000;
  float scale = 2;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i], v = argv[i + 1];
    if (a == "--out") out = v;
    else if (a == "--frames") frames = std::max(60, std::atoi(v.c_str()));
    else if (a == "--size") std::sscanf(v.c_str(), "%dx%d", &w, &h);
    else if (a == "--scale") scale = (float)std::atof(v.c_str());
    else if (a == "--shapes") shapes = std::atoi(v.c_str());
    else if (a == "--fonts") fn::setFontDir(v);  // WASM build in Node: the bundled fonts' folder
  }
  std::filesystem::create_directories(out);
  const int W = (int)(w * scale), H = (int)(h * scale);

  HeadlessHost host;
  host.dir = out;
  check(host.fm && host.fm->countFamilies() > 0, "system font manager has fonts");
  fn::AppCore app(host, shapes);
  check(app.shapeCount() == shapes, "scene has the requested shape count");

  // ONE surface for the whole window, reused every frame
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  check(surf != nullptr, "raster surface");
  if (!surf) return 1;

  using clk = std::chrono::steady_clock;
  uint64_t hash0 = 0, hash60 = 0;
  for (int i = 0; i < frames; ++i) {
    const double now = i / 60.0;
    // the input script (points; the core must react to each)
    if (i == 10) app.pointer({fn::PointerEvent::Move, 300, 300});
    if (i == 11) app.pointer({fn::PointerEvent::Down, 300, 300, 0, 1});
    if (i == 12) app.pointer({fn::PointerEvent::Up, 300, 300, 0, 1});
    if (i == 20) app.text({"Fortuan 4:2:1 ", false});
    if (i == 21) app.text({"日本", true});  // input method composing
    if (i == 22) app.text({"日本語 ✓", false});
    if (i == 30) app.scroll({600, 400, 0, -120, true});
    if (i == 31) app.pinch({600, 400, 1.5f, fn::Phase::Change});
    if (i == 32) app.scroll({600, 400, 0, -50, false, fn::Phase::None, false, fn::kCtrl});
    if (i == 40) app.filesDropped({"/Users/x/Music/Fractals.421", "/tmp/kick.wav"}, 500, 300);
    if (i == 45) { host.clip = "pasted!"; app.key({true, false, fn::Key::V, fn::kPrimary}); }
    if (i == 46) app.key({true, false, fn::Key::Backspace, 0});
    if (i == 47) app.key({true, false, fn::Key::C, fn::kPrimary});

    if (!app.needsFrame(now)) continue;
    auto t0 = clk::now();
    SkCanvas* c = surf->getCanvas();
    app.draw(c, W, H, scale, now);
    double cpu = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({cpu, -1, 1000.0 / 60});
    if (i == 0) {
      hash0 = hashPixels(surf.get());
      check(distinctColours(surf.get()) > 40, "first frame is drawn (many colours)");
      writePng(surf.get(), out + "/frame-first.png");
    }
    if (i == 60) hash60 = hashPixels(surf.get());
  }
  check(hash0 != hash60, "the scene animates (frame 0 != frame 60)");
  check(app.typed().rfind("Fortuan 4:2:1 日本語 ✓pasted", 0) == 0, "text input, IME commit and paste reach the core");
  check(host.clip == app.typed(), "copy puts the text on the clipboard");
  check(app.zoom() > 1.3f && app.zoom() < 3.f, "pinch and Ctrl + wheel zoom");
  check(app.panY() != 0, "scroll pans");
  check(app.files().size() == 2, "dropped files reach the core");
  writePng(surf.get(), out + "/frame-last.png");

  // the HUD shortcut toggles; File > Open goes through the host's dialog
  app.key({true, false, fn::Key::H, fn::kPrimary | fn::kShift});
  check(!app.hudVisible(), "Cmd/Ctrl+Shift+H hides the HUD");
  app.key({true, false, fn::Key::H, fn::kPrimary | fn::kShift});
  app.command(fn::Command::OpenFile);
  check(app.files().size() == 1 && app.files()[0] == "/tmp/picked.421", "File > Open uses the platform dialog");

  // idle contract: paused + nothing changed = no frames
  double now = frames / 60.0;
  app.command(fn::Command::ToggleAnimation);
  check(app.needsFrame(now), "a change asks for one frame");
  app.draw(surf->getCanvas(), W, H, scale, now);
  now += 1.0;  // ripples long gone
  check(!app.needsFrame(now), "paused and unchanged: no frame is drawn");
  const int before = host.frameRequests;
  app.pointer({fn::PointerEvent::Move, 10, 10});
  check(app.needsFrame(now) && host.frameRequests > before, "input wakes the frame clock");
  app.draw(surf->getCanvas(), W, H, scale, now);
  writePng(surf.get(), out + "/frame-paused.png");

  const auto& st = app.stats();
  char json[512];
  std::snprintf(json, sizeof json,
                "{\"backend\":\"CPU raster\",\"size\":\"%dx%d\",\"scale\":%.2f,\"shapes\":%d,\"frames\":%llu,"
                "\"ui_ms_avg\":%.3f,\"ui_ms_p95\":%.3f,\"fails\":%d}\n",
                W, H, scale, shapes, (unsigned long long)st.drawn(), st.avgCpu(st.count()), st.p95Cpu(st.count()),
                gFails);
  std::ofstream(out + "/summary.json") << json;
  std::ofstream(out + "/checks.txt") << gLog;
  std::printf("%s", json);
  return gFails ? 1 : 0;
}
