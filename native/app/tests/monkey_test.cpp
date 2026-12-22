// Fortuan Native: random clicks, drags, wheel moves and keys over the whole app (task WLP, after the build 270 crash).
//   fortuan_native_monkey_test --out DIR [--song FILE] [--seed N] [--steps N]   (exit 0 = it ran to the end)
// Meant for a sanitizer build (-fsanitize=address), where a use of freed memory stops it. The song is copied to DIR first.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "core/app_core.h"
#include "core/text.h"
#include "core/ui/view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// a view that frees itself inside its own mouse-down and still claims the press (what crashed build 270 on mouse-up)
struct SelfFree : ui::View {
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) { parent()->removeChild(this); return true; }
    std::printf("FAIL a freed view got a pointer event\n");
    std::exit(1);
  }
};
}  // namespace

int main(int argc, char** argv) {
  std::string out = "monkey-out", song;
  unsigned seed = 1;
  int steps = 3000;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
    else if (a == "--seed") seed = (unsigned)std::atoi(argv[i + 1]);
    else if (a == "--steps") steps = std::atoi(argv[i + 1]);
  }
  fs::create_directories(out + "/state");
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  {
    TextKit text(host.fontMgr());
    ui::Window w(host, text);
    auto root = std::make_unique<ui::View>();
    root->add<SelfFree>()->width(100).height(100);
    w.setRoot(std::move(root));
    auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(200, 200));
    w.draw(s->getCanvas(), 200, 200, 1, 0.01);
    PointerEvent e;
    e.x = e.y = 20;
    e.kind = PointerEvent::Down;
    w.pointer(e);
    e.kind = PointerEvent::Up;
    w.pointer(e);
    std::printf("ok   a view freed by its own mouse-down gets no mouse-up\n");
  }
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
    }
  };
  frames(10);
  if (!song.empty()) {
    fs::copy_file(song, out + "/monkey.421", fs::copy_options::overwrite_existing);
    app->openSong(out + "/monkey.421");
    frames(30);
  }
  std::mt19937 rng(seed);
  auto rnd = [&](int n) { return (int)(rng() % (unsigned)n); };
  const Key keys[] = {Key::Escape, Key::Up, Key::Down, Key::Left, Key::Right, Key::Enter, Key::Tab};
  for (int i = 0; i < steps; ++i) {
    PointerEvent e;
    e.x = (float)rnd(W);
    e.y = (float)rnd(H);
    const int what = rnd(20);
    if (what < 2) {
      KeyEvent k;
      k.key = keys[rnd(7)];
      app->key(k);
    } else if (what < 4) {
      ScrollEvent s;
      s.x = e.x; s.y = e.y;
      s.dy = (float)(rnd(7) - 3);
      app->scroll(s);
    } else {
      e.kind = PointerEvent::Move;
      app->pointer(e);
      if (rnd(3) == 0) frames(1);
      e.kind = PointerEvent::Down;
      e.button = rnd(8) == 0 ? 1 : 0;
      e.clicks = rnd(8) == 0 ? 2 : 1;
      std::fprintf(stderr, "step %d: %.0f,%.0f button %d clicks %d\n", i, e.x, e.y, e.button, e.clicks);
      app->pointer(e);
      frames(rnd(4));
      if (rnd(4) == 0) {
        e.kind = PointerEvent::Move;
        e.x += (float)(rnd(120) - 60);
        e.y += (float)(rnd(80) - 40);
        app->pointer(e);
        frames(1);
      }
      e.kind = PointerEvent::Up;
      app->pointer(e);
    }
    frames(1 + rnd(3));
  }
  std::printf("ok   %d random steps (seed %u)\n", steps, seed);
  return 0;
}
