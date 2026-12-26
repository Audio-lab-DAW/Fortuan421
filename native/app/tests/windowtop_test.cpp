// Fortuan Native: the window without a title bar (core/window_top.cpp) and where it opens (platform/window_place.cpp).
// What is asked of the tabs' row at every point: empty places move the window, tabs and buttons do not; the room for the
// system's buttons follows full screen, the interface size, Focus and an empty window. Pictures with the Mac's buttons
// painted in where the platform puts the real ones.
//   fortuan_native_windowtop_test --out DIR [--song FILE] [--size 1632x918]
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "platform/window_place.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  if (!ok) ++gFails;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
}

struct TestHost : Host {
  std::string clip, dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  WindowTop top;
  float topH = 0;
  int menus = 0;
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  WindowTop windowTop() override { return top; }
  void windowTopHeight(float h) override { topH = h; }
  void popMenuBar(float, float) override { ++menus; }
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
  std::string out;
  double now = 0;
  int W, H;
  Rig(const std::string& o, const WindowTop& top, int w, int h) : out(o), W(w), H(h) {
    host.top = top;
    host.dir = o + "/state";
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 200, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
  }
  void settle(double s = 0.3) {
    for (double t = 0; t < s; t += 1 / 30.0) {
      now += 1 / 30.0;
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    }
  }
  void shot(const std::string& name, int h = 0) {
    settle();
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now, true);
    if (host.top.left > 0 && !host.top.menu) {  // the Mac's own three
      SkCanvas* c = surf->getCanvas();
      c->save();
      c->scale(2, 2);
      const SkColor k[3] = {0xffff5f57, 0xfffebc2e, 0xff28c840};
      for (int i = 0; i < 3; ++i) {
        SkPaint p;
        p.setAntiAlias(true);
        p.setColor(k[i]);
        c->drawCircle(17 + 20.f * (float)i, host.topH / 2, 6, p);
      }
      c->restore();
    }
    SkPixmap pm, part;
    surf->peekPixels(&pm);
    pm.extractSubset(&part, SkIRect::MakeWH(W * 2, (h ? h : H) * 2));
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, part, {});
  }
  ui::View* named(ui::View* v, const std::string& start) {
    if (v->hidden()) return nullptr;
    if (v->describe().rfind(start, 0) == 0) return v;
    for (auto& k : v->children()) if (ui::View* f = named(k.get(), start)) return f;
    return nullptr;
  }
  SkRect tab() { return place("tab "); }
  SkRect first() { return place("Browser"); }  // the row begins with the Browser button, the song tabs follow it
  SkRect place(const char* name) {  // platform points
    ui::View* t = named(app->arrangement(), name);
    if (!t) return SkRect::MakeEmpty();
    const SkRect r = t->winRect();
    const float z = app->ui().zoom();
    return SkRect::MakeLTRB(r.left() * z, r.top() * z, r.right() * z, r.bottom() * z);
  }
  WindowPart at(float x) { return app->windowPart(x, host.topH / 2); }
  int free() { int n = 0; for (int x = 0; x < W; x += 2) n += at((float)x) == WindowPart::Drag; return n * 2; }
};

void partPlaces() {
  const Box all{0, 0, 1920, 1080}, desk{0, 40, 1920, 1000}, right{1920, -200, 2560, 1440};
  const std::vector<Display> one = {{"A", all, desk}}, two = {{"A", all, desk}, {"B", right, right}};
  WindowPlace p = placeFrom("", one, 640, 400);
  check(p.first && p.box.w == 1632 && p.box.h == 850 && p.box.x == 144 && p.box.y == 115 && !p.full, "the first start: 85 % of the free area, in its middle");
  p.box = {2100, 0, 1200, 700};
  p.first = false;
  std::string t = placeText(p, two);
  WindowPlace q = placeFrom(t, two, 640, 400);
  check(!q.first && q.display == 1 && q.box.x == 2100 && q.box.y == 0 && q.box.w == 1200 && q.box.h == 700, "later: the size and place it was left at, on its display");
  std::vector<Display> moved = two;
  moved[1].all.x = moved[1].free.x = -2560;
  q = placeFrom(t, moved, 640, 400);
  check(q.box.x == -2560 + 180, "the display stands on the other side now: the window goes with it");
  q = placeFrom(t, one, 640, 400);
  check(q.first && q.box.w == 1632, "the display is gone: 85 % of the main one again");
  p.full = true;
  q = placeFrom(placeText(p, two), two, 640, 400);
  check(q.full && !q.max && q.box.w == 1200, "left in full screen: full screen again, with the size from before under it");
  std::vector<Display> small = {{"B", {0, 0, 1024, 640}, {0, 25, 1024, 615}}};
  q = placeFrom(t, small, 640, 400);
  check(q.box.w == 1024 && q.box.h == 615 && q.box.x == 0 && q.box.y == 25, "the display got smaller: the window fits it");
  for (const char* bad : {"{", "[]", "{\"display\":\"A\"}", "{\"display\":\"A\",\"w\":-5,\"h\":9}"}) q = placeFrom(bad, one, 640, 400), check(q.first, std::string("a broken file counts as none: ") + bad);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "windowtop-out", song;
  int W = 1440, H = 860;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i], v = argv[i + 1];
    if (a == "--out") out = v;
    else if (a == "--song") song = v;
    else if (a == "--size") std::sscanf(v.c_str(), "%dx%d", &W, &H);
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out);
  partPlaces();

  WindowTop mac;
  mac.left = 72;
  {
    Rig r(out, mac, W, H);
    if (song.empty()) r.app->newSong("");
    else r.app->openSong(song);
    r.settle(1);
    const SkRect t = r.tab();
    check(r.host.topH == 27, "Mac: the row keeps its height");
    const SkRect b0 = r.first();
    check(b0.left() >= 72 && b0.left() < 90, "Mac: the Browser button begins right after the window's buttons (" + std::to_string(b0.left()) + ")");
    check(t.left() >= b0.right() && t.left() < b0.right() + 16, "and the first tab right after it (" + std::to_string(t.left()) + ")");
    check(r.at(t.centerX()) == WindowPart::None, "a tab does not move the window");
    check(r.at(30) == WindowPart::Drag && r.free() > 200, "the empty places do (" + std::to_string(r.free()) + " points)");
    check(r.app->windowPart(t.centerX(), 60) == WindowPart::None, "below the row nothing does");
    for (const char* b : {"Browser", "Time Machine", "Tutorial mode", "Recent notifications", "New project"}) {
      std::function<ui::View*(ui::View*)> by = [&](ui::View* v) -> ui::View* {
        if (v->hidden()) return nullptr;
        if (v->describe().rfind(b, 0) == 0 || v->tip.rfind(b, 0) == 0) return v;
        for (auto& k : v->children()) if (ui::View* f = by(k.get())) return f;
        return nullptr;
      };
      ui::View* v = by(r.app->arrangement());
      check(v && r.at(v->winRect().centerX()) == WindowPart::None, std::string("the button does not move the window: ") + b);
    }
    r.shot("mac-window");
    r.host.top = {};
    r.app->windowTopChanged();
    r.settle();
    check(r.first().left() < 12 && r.at(400) == WindowPart::None && r.free() == 0, "full screen: the row begins at the edge, nothing moves the window");
    r.shot("mac-full-screen", 120);
    r.host.top = mac;
    r.app->windowTopChanged();
    r.app->frame().prefs.set("comfort.focus", frame::Json(true));
    r.settle();
    check(r.named(r.app->arrangement(), "tab ") == nullptr && r.at(30) == WindowPart::Drag && r.free() > W - 20, "Focus: the row stays for the buttons, without its controls");
    r.shot("mac-focus", 120);
    r.host.top = {};
    r.app->windowTopChanged();
    r.settle();
    check(r.app->arrangement()->children()[0]->hidden(), "Focus in full screen: no row at all");
    r.app->frame().prefs.set("comfort.focus", frame::Json(false));
    r.host.top = mac;
    r.app->windowTopChanged();
    for (float z : {0.5f, 1.5f, 2.f}) {
      r.app->ui().setZoom(z);
      r.settle();
      check(r.host.topH >= 22 && std::fabs(r.host.topH - std::max(22.f, 27 * z)) < 0.1f && r.first().left() >= 72 && r.first().left() < 72 + 10 * z + 2 && r.tab().left() >= r.first().right(),
            "interface size " + std::to_string((int)(z * 100)) + " %: the buttons fit, the row begins after them");
      r.shot("mac-size-" + std::to_string((int)(z * 100)), 120);
    }
    r.app->ui().setZoom(1);
    r.settle();
    r.app->frame().cmds.run("view.settings");
    r.settle(0.6);
    check(r.app->ui().dialogOpen() || !r.app->ui().layers().empty(), "Settings is open");
    check(r.at(30) == WindowPart::Drag, "beside an open window the app's window can still be moved");
    r.shot("mac-settings");
    for (ui::View* l : r.app->ui().layers()) if (r.app->ui().hasLayer(l)) r.app->ui().closeLayer(l);
    while (r.app->tabCount() > 0 && !r.app->noSong()) if (!r.app->closeTab(0, AppCore::Close::Keep)) break;
    r.settle();
    check(r.app->noSong() && r.at((float)W / 2) == WindowPart::Drag && r.app->windowPart((float)W / 2, 200) == WindowPart::None, "no song open: the top of the grey window moves it, the rest does not");
    r.shot("mac-no-song", 120);
  }
  {  // a narrow window: the bar is drawn smaller, still beside the buttons
    Rig r(out, mac, 640, 400);
    r.app->newSong("");
    r.settle(1);
    check(r.first().left() >= 72, "Mac, 640 points wide: the row stays clear of the buttons (" + std::to_string(r.first().left()) + ")");
    r.shot("mac-narrow");
  }
  WindowTop win;
  win.left = 34;
  win.menu = win.buttons = true;
  {
    Rig r(out, win, W, H);
    if (song.empty()) r.app->newSong("");
    else r.app->openSong(song);
    r.settle(1);
    const float w = (float)W;
    check(r.at(w - 20) == WindowPart::Close && r.at(w - 70) == WindowPart::Maximize && r.at(w - 115) == WindowPart::Minimize, "Windows: minimize, maximize and close at the right");
    check(r.app->windowPart(w - 1, 0) == WindowPart::Close, "Windows: the very corner is Close");
    check(r.at(17) == WindowPart::None && r.tab().left() >= 34, "Windows: the menu button before the first tab");
    for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { PointerEvent e; e.kind = k; e.x = 17; e.y = 13; r.app->pointer(e); r.settle(0.05); }
    check(r.host.menus == 1, "Windows: a click on it opens the menu bar");
    r.shot("win-window");
    r.app->windowButton(WindowPart::Close, false);
    r.shot("win-close-hover", 120);
    r.host.top.maximized = true;
    r.app->windowTopChanged();
    r.app->windowButton(WindowPart::Maximize, false);
    r.shot("win-maximized", 120);
    r.host.top.buttons = false;
    r.app->windowTopChanged();
    r.settle();
    check(r.at(w - 20) != WindowPart::Close, "Windows, full screen: no window buttons");
    r.shot("win-full-screen", 120);
  }
  {  // a platform with an ordinary title bar (tests, browser): nothing changes
    Rig r(out, {}, W, H);
    r.app->newSong("");
    r.settle();
    check(r.first().left() < 12 && r.free() == 0, "with an ordinary title bar the row is as it was");
  }
  std::printf("%s\n", gFails ? "FAILED" : "all passed");
  return gFails ? 1 : 0;
}
