// Fortuan Native: the instruments' pictures move while their notes sound, in the whole app with 421Thalamus playing.
//   fortuan_native_inst_moves_test --out DIR [--part K/N] [--only TYPE]     (exit 0 = every check passed)
// For every instrument: a short song plays; the picture must move at most 30 times a second, its still parts must be painted
// once, and it must stand still (no frames at all) once the song has stopped and rung out. Prints what one moving frame costs
// (software drawing) next to the still picture. A picture of each lies in DIR: <type>-still.png, <type>-moving.png.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "cast_sample.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/grid_view.h"
#include "devices/heard.h"
#include "devices/inst_pics.h"
#include "devices/song_link.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "scene.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++gFails; }
}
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
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "inst-moves-out", only;
  int part = 0, parts = 1;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--only") only = argv[i + 1];
    else if (a == "--part") std::sscanf(argv[i + 1], "%d/%d", &part, &parts);
  }
  fs::create_directories(out + "/state");
  song::useThalamus(argv[0]);
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  const auto t0 = std::chrono::steady_clock::now();
  auto clock = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  // the app's own clock runs with the real one: the engine plays in real time
  auto settle = [&](double s, const std::function<bool()>& until = nullptr) {
    const double end = clock() + s;
    while (clock() < end) {
      const double now = clock();
      app->arrangement()->engine().poll();
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      if (until && until()) return true;
      const double left = 1 / 60. - (clock() - now);
      if (left > 0) std::this_thread::sleep_for(std::chrono::duration<double>(left));
    }
    return false;
  };
  auto shot = [&](ui::View* v, const std::string& name) {
    const SkRect r = v->winRect();
    auto img = surf->makeImageSnapshot(r.roundOut());
    if (!img) return;
    SkPixmap px;
    if (!img->peekPixels(&px)) return;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, px, {});
  };
  auto look = [&](ui::View* v) {  // the picture's pixels now
    const SkIRect r = v->winRect().roundOut();
    SkBitmap b;
    b.allocN32Pixels(r.width(), r.height());
    surf->readPixels(b, r.left(), r.top());
    return b;
  };
  auto inked = [](const SkBitmap& b) {  // the share of bright pixels
    long n = 0;
    for (int y = 0; y < b.height(); ++y) for (int x = 0; x < b.width(); ++x) { const SkColor c = b.getColor(x, y); n += std::max({SkColorGetR(c), SkColorGetG(c), SkColorGetB(c)}) > 90; }
    return (double)n / std::max(1, b.width() * b.height());
  };
  auto same = [](const SkBitmap& a, const SkBitmap& b) {
    long n = 0;
    for (int y = 0; y < a.height(); ++y) for (int x = 0; x < a.width(); ++x) {  // 2 of 255 is rounding: parts of a picture are drawn at any place of the scrolled row
      const SkColor p = a.getColor(x, y), q = b.getColor(x, y);
      n += std::abs((int)SkColorGetR(p) - (int)SkColorGetR(q)) > 2 || std::abs((int)SkColorGetG(p) - (int)SkColorGetG(q)) > 2 || std::abs((int)SkColorGetB(p) - (int)SkColorGetB(q)) > 2;
    }
    return a.width() == b.width() && a.height() == b.height() && n < 20;
  };
  settle(.2);
  int at = 0, moved = 0;
  double worst = 0;
  std::string worstOf;
  // Ballistic twice: with a table, then with a recorded sound of 64 cycles that it travels through
  giveTestCast();
  std::vector<std::pair<const dev::DeviceDef*, bool>> all;
  for (auto& d : dev::Catalog::get().instruments()) {
    all.push_back({&d, false});
    if (d.type == "venom") all.push_back({&d, true});
  }
  for (auto& [def, cast] : all) {
    const dev::DeviceDef& d = *def;
    const std::string name = cast ? d.type + "-cast" : d.type;
    const dev::InstPic* ip = dev::instPic(d.type);
    if (!ip && d.type != "grid") continue;
    if (at++ % parts != part || (!only.empty() && only != d.type)) continue;
    // two seconds of eighths; on a kit its pads one after the other
    std::string notes;
    const int low = ip && ip->pads ? 36 : d.type == "vxkit" ? 36 : 45;
    for (int i = 0; i < 8; ++i) notes += std::string(i ? "," : "") + "{\"s\":" + std::to_string(i * .5) + ",\"l\":0.4,\"p\":" + std::to_string(low + (i * 5) % 12) + ",\"v\":0.9}";
    Value t = parse("{\"id\":\"t1\",\"name\":\"T\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],"
                    "\"clips\":[{\"id\":\"c1\",\"name\":\"C\",\"start\":0,\"len\":4,\"off\":0,\"notes\":[" + notes + "]}]}");
    const std::string file = out + "/m-" + name + ".421";
    Value inst = dev::newInst(d);
    if (cast) for (auto& [k, x] : {std::pair<const char*, double>{"acn", 1}, {"aco", 2}}) inst = fm::objWith(inst, fm::key(k), Value::num(x));
    {
      song::Song s;
      s.openValue(fm::objWith(parse("{\"bpm\":120,\"master\":0}"), fm::key("tracks"), fm::makeArr({fm::objWith(t, fm::key("inst"), inst)})), "Moves");
      std::string err;
      check(s.save(file, err), name + ": the song is saved " + err);
    }
    const bool ok = app->openSong(file);
    while (ok && app->tabCount() > 1 && app->closeTab(app->tab() ? 0 : 1, AppCore::Close::Keep)) {}
    check(ok, name + ": opens");
    app->showArrangement(true);
    app->showDevices(true);
    app->arrangement()->selectTrack(0);
    settle(.6);
    dev::DevicePanel* p = app->devicesDock()->chain()->panel("inst");
    check(p != nullptr, name + ": its panel shows");
    if (!p) continue;
    dev::PictureView* pic = p->picture();
    dev::GridView* grid = p->grid();
    auto moves = [&] { return grid ? grid->movePaints : pic->movePaints; };
    auto stills = [&] { return grid ? grid->stillPaints() : pic->stillPaints(); };
    auto moving = [&] { return grid ? grid->moving() : pic->moving(); };
    check(!moving() && (cast || moves() == 0), name + ": still before the song plays");
    pic->invalidate();  // in one piece, as after the song: painted in strips, a slanting line's soft edge differs by a hair
    settle(.1);
    shot(pic, name + "-still");
    const auto rest = look(pic);
    check(inked(rest) > (d.type == "drums" ? .01 : .004), name + ": something is on the resting picture");
    if (d.type == "perc") check(SkColorGetG(rest.getColor(rest.width() / 2, (int)(rest.height() * .55f))) > 90, "perc: its bar is there at rest");
    auto* arr = app->arrangement();
    arr->play(0);
    const bool began = settle(3, moving);
    check(began, name + ": begins to move when its notes sound");
    check(settle(1, [&] { return !same(rest, look(pic)); }), name + ": what one sees changes");
    settle(.2);
    const int s0 = stills(), m0 = moves();
    const double a = clock();
    settle(.55);
    shot(pic, name + "-moving");
    settle(.12);
    shot(pic, name + "-moving2");
    settle(.43);
    const double fps = (moves() - m0) / (clock() - a);
    check(moves() - m0 >= 8 && fps < 32, name + ": moves up to 30 times a second (" + std::to_string(fps) + ")");
    check(stills() == s0, name + ": the parts that stand still are painted once (" + std::to_string(stills() - s0) + " more)");
    // what one frame of the picture alone costs, drawn by the processor at twice the points
    auto big = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)pic->bounds().width() * 2, (int)pic->bounds().height() * 2, SkColorSpace::MakeSRGB()));
    big->getCanvas()->scale(2, 2);
    static TextKit text(host.fm);
    const ui::Ctx x{pic->window()->theme(), text, clock()};
    auto cost = [&](int n) {
      const double b = clock();
      for (int i = 0; i < n; ++i) { if (grid) grid->paint(big->getCanvas(), x); else pic->paint(big->getCanvas(), x); }
      return (clock() - b) * 1000 / n;
    };
    cost(1);
    const double ms = moving() ? cost(20) : 0;
    if (ms > worst) { worst = ms; worstOf = name; }
    // stop: it rings out, then nothing is drawn any more
    if (arr->playing()) arr->togglePlay();
    const bool ends = settle(8, [&] { return !moving(); });
    check(ends, name + ": stands still after the song stopped");
    settle(.1);
    const int m1 = moves(), s1 = stills();
    settle(.3);
    check(moves() == m1 && stills() == s1, name + ": and draws nothing then");
    if (!moved) {  // the lightest look: nothing moves
      dev::Heard::motion = false;
      const int m2 = moves();
      arr->play(0);
      settle(.8);
      check(!moving() && moves() == m2, name + ": stays still in the lightest look");
      if (arr->playing()) arr->togglePlay();
      settle(.3);
      dev::Heard::motion = true;
    }
    if (began && d.type != "carou") check(same(rest, look(pic)), name + ": and looks as before the song");  // Carousel keeps the notes that were played last
    std::printf("%-10s moving %.2f ms  still %.2f ms  %.0f a second\n", name.c_str(), ms, cost(5), fps);
    std::fflush(stdout);
    ++moved;
  }
  std::printf("%d instruments, dearest frame %.2f ms (%s)\n%d checks, %d failed\n", moved, worst, worstOf.c_str(), gChecks, gFails);
  return gFails ? 1 : 0;
}
