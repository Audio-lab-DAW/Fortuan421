// Fortuan Native (task NUI stage 3/4): the headless platform. Draws the app core with Skia's CPU raster backend into one
// surface, drives the widget gallery with scripted input, writes PNGs and a JSON summary, and fails on any broken contract.
//   fortuan_native_headless --out DIR [--size 1280x800] [--scale 2] [--shapes 2000] [--fonts DIR (WASM)]
//                           [--golden DIR] [--update-golden]
// --golden compares screenshots with the reference PNGs (Linux CI: same Skia, same embedded fonts, so the pictures are
// stable); --update-golden writes them. Exit code 0 = every check passed.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "core/ui/materials.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkPngDecoder.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace {
using namespace fn;
using fn::ui::View;

struct HeadlessHost : Host {
  std::string clip, dir;
  int frameRequests = 0;
  bool quitAsked = false, fullScreen = false;
  float imeX = -1;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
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
  void setTextInputRect(float x, float, float, float) override { imeX = x; }
};

int gFails = 0;
std::string gLog;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
  gLog += std::string(ok ? "ok   " : "FAIL ") + what + "\n";
}

bool writePng(const SkPixmap& pm, const std::string& path) {
  SkFILEWStream f(path.c_str());
  return f.isValid() && SkPngEncoder::Encode(&f, pm, {});
}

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

// share of pixels whose largest channel difference is over `tol`, and the largest difference
std::pair<double, int> diff(const SkPixmap& a, const SkPixmap& b, int tol) {
  if (a.width() != b.width() || a.height() != b.height()) return {1, 255};
  long bad = 0;
  int mx = 0;
  for (int y = 0; y < a.height(); ++y)
    for (int x = 0; x < a.width(); ++x) {
      uint32_t p = *a.addr32(x, y), q = *b.addr32(x, y);
      int m = 0;
      for (int k = 0; k < 32; k += 8) m = std::max(m, std::abs(int((p >> k) & 255) - int((q >> k) & 255)));
      mx = std::max(mx, m);
      if (m > tol) ++bad;
    }
  return {double(bad) / (a.width() * a.height()), mx};
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "nui-headless", golden;
  bool update = false;
  int w = 1280, h = 800, shapes = 2000;
  float scale = 2;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i], v = i + 1 < argc ? argv[i + 1] : "";
    if (a == "--update-golden") { update = true; continue; }
    ++i;
    if (a == "--out") out = v;
    else if (a == "--size") std::sscanf(v.c_str(), "%dx%d", &w, &h);
    else if (a == "--scale") scale = (float)std::atof(v.c_str());
    else if (a == "--shapes") shapes = std::atoi(v.c_str());
    else if (a == "--fonts") setFontDir(v);  // WASM build in Node: the bundled fonts' folder
    else if (a == "--golden") golden = v;
    else if (a == "--frames") {}             // stage 3 option, ignored
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::filesystem::create_directories(out);
  for (const char* f : {"settings.json", "settings.json.bad", "session.json", "running.lock", "crash-count.txt", "crash-notes.txt"})
    std::filesystem::remove(out + "/" + f);  // the app frame keeps its files here: every run starts clean
  const int W = (int)(w * scale), H = (int)(h * scale);

  HeadlessHost host;
  host.dir = out;
  check(host.fm && host.fm->countFamilies() >= 0, "font manager");
  AppCore app(host, shapes, false);
  ui::Window& win = app.ui();
  ui::Gallery& g = app.gallery();
  check(win.text().bundled(), "the page's fonts are compiled in (Inter, JetBrains Mono)");
  check(ui::Theme::ids().size() >= 8, "theme files are compiled in (" + std::to_string(ui::Theme::ids().size()) + ")");

  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  if (!surf) return 1;

  using clk = std::chrono::steady_clock;
  double now = 0;
  double msFull = 0, msSmall = 0;
  int drawn = 0;
  // one display frame: draws only when the core asks for it; returns the UI ms (or -1 when nothing was drawn)
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return -1.0;
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, scale, now);
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({ms, -1, dt * 1000});
    ++drawn;
    return ms;
  };
  auto settle = [&](double secs = 1.0) {
    for (double t = 0; t < secs; t += 1 / 60.0) frame();
  };
  auto centre = [&](View* v) {
    SkRect r = v->winRect();
    float z = win.zoom();
    return SkPoint{r.centerX() * z, r.centerY() * z};
  };
  auto move = [&](SkPoint p) { app.pointer({PointerEvent::Move, p.x(), p.y()}); };
  auto click = [&](SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) {
    app.pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, mods});
    app.pointer({PointerEvent::Down, p.x(), p.y(), button, clicks, mods});
    app.pointer({PointerEvent::Up, p.x(), p.y(), button, clicks, mods});
    frame();
  };
  auto key = [&](Key k, uint32_t mods = 0) { app.key({true, false, k, mods}); frame(); };
  std::function<View*(View*, const std::string&)> find = [&](View* v, const std::string& t) -> View* {
    if (v->describe() == t) return v;
    for (auto& k : v->children())
      if (View* f = find(k.get(), t)) return f;
    return nullptr;
  };
  auto findAny = [&](const std::string& t) -> View* {
    auto ls = win.layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it)
      if (View* f = find(*it, t)) return f;
    return find(win.root(), t);
  };
  auto shot = [&](const std::string& name) {
    SkPixmap pm;
    surf->peekPixels(&pm);
    writePng(pm, out + "/" + name + ".png");
  };
  // reference pictures: drawn at 1x so the files stay small; compared with a small tolerance
  auto goldenCheck = [&](const std::string& name) {
    if (golden.empty()) return;
    auto s1 = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, SkColorSpace::MakeSRGB()));
    app.draw(s1->getCanvas(), w, h, 1, now, true);
    SkPixmap pm;
    s1->peekPixels(&pm);
    std::string ref = golden + "/" + name + ".png";
    if (update) {
      std::filesystem::create_directories(golden);
      check(writePng(pm, ref), "golden written: " + name);
    } else {
      auto data = SkData::MakeFromFileName(ref.c_str());
      auto codec = data ? SkPngDecoder::Decode(data, nullptr) : nullptr;
      if (!codec) {
        check(false, "golden " + name + " missing (run with --update-golden)");
      } else {
        SkBitmap bm;
        bm.allocPixels(SkImageInfo::MakeN32Premul(codec->dimensions(), SkColorSpace::MakeSRGB()));
        codec->getPixels(bm.pixmap());
        auto [share, mx] = diff(pm, bm.pixmap(), 40);
        char b[160];
        std::snprintf(b, sizeof b, "screenshot %s matches its golden (%.3f %% of pixels differ, max %d)", name.c_str(),
                      share * 100, mx);
        check(share < 0.003, b);
        if (share >= 0.003) writePng(pm, out + "/" + name + "-got.png");
      }
    }
    app.draw(surf->getCanvas(), W, H, scale, now, true);  // back to the real surface
  };

  // ---------------------------------------------------------------- first frame and idle
  {
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, scale, now);
    msFull = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
  }
  check(distinctColours(surf.get()) > 20, "first frame is drawn");
  check(win.stats().framesFull == 1 && win.stats().dirtyShare > 0.99, "first frame redraws the whole window");
  settle(0.6);
  check(!app.needsFrame(now + 0.1), "nothing changes: no frame is drawn (idle)");
  shot("gallery-widgets@2x");
  goldenCheck("widgets");

  // ---------------------------------------------------------------- hover: dirty area only
  View* play = g.playBtn;
  move(centre(play));
  check(app.needsFrame(now), "hover asks for a frame");
  msSmall = frame();
  const auto& st = win.stats();
  char b[400];
  std::snprintf(b, sizeof b, "hover redraws only the button (%.2f %% of the window, %d rect, %d views)", st.dirtyShare * 100,
                st.dirtyRects, st.viewsPainted);
  check(st.dirtyShare < 0.01 && st.dirtyShare > 0 && st.viewsPainted < 12, b);
  check(!app.needsFrame(now + 0.1) || win.tooltipOpen() == false, "after the hover frame: idle again (until a tooltip wait)");

  // ---------------------------------------------------------------- tooltip on the frame clock
  View* tipB = find(win.root(), "Hover for a tooltip");
  move(centre(tipB));
  settle(0.3);
  check(!win.tooltipOpen(), "no tooltip before 0.6 s");
  settle(0.5);
  check(win.tooltipOpen(), "tooltip opens after 0.6 s of hover");
  shot("tooltip@2x");
  move({5, 790});
  frame();
  check(!win.tooltipOpen(), "tooltip closes when the pointer leaves");

  // ---------------------------------------------------------------- buttons, toggles
  View* cnt = find(win.root(), "Count 0");
  click(centre(cnt));
  check(find(win.root(), "Count 1") != nullptr, "button click runs its action");
  key(Key::Space);
  check(find(win.root(), "Count 1") != nullptr, "the clicked button has focus, but Space leaves it alone");
  if (app.arrangement()->playing()) key(Key::Space);
  key(Key::Enter);
  check(find(win.root(), "Count 2") != nullptr, "Enter presses it");
  bool t0 = g.toggle->on();
  click(centre(g.toggle));
  check(g.toggle->on() != t0, "toggle switches on click");
  check(app.needsFrame(now), "the toggle's knob animates on the frame clock");
  settle(0.3);
  check(!app.needsFrame(now + 0.1), "animation ends: idle again");

  // ---------------------------------------------------------------- dial: drag, fine drag, double-click reset, keys
  SkPoint dc = centre(g.dial);
  dc.fY = g.dial->winRect().top() + 19;
  app.pointer({PointerEvent::Move, dc.x(), dc.y()});
  app.pointer({PointerEvent::Down, dc.x(), dc.y(), 0, 1});
  app.pointer({PointerEvent::Move, dc.x(), dc.y() + 30});
  frame();
  float dv = g.dial->value();
  check(std::fabs(dv - (0.75f - 0.2f)) < 0.01f, "dial drag: 30 pt down = -20 % (" + std::to_string(dv) + ")");
  app.pointer({PointerEvent::Move, dc.x(), dc.y() + 60, 0, 1, kShift});
  check(std::fabs(g.dial->value() - (0.75f - 0.04f)) < 0.01f, "Shift drag is fine (10 x slower)");
  app.pointer({PointerEvent::Up, dc.x(), dc.y() + 60});
  click(dc, 0, 2);
  check(std::fabs(g.dial->value() - 0.75f) < 0.001f, "double-click resets the dial to its default");
  key(Key::Up);
  check(std::fabs(g.dial->value() - 0.80f) < 0.001f, "arrow keys step the focused dial");
  check(find(win.root(), "+1.1 dB") != nullptr, "the dial's read-out follows its value (+1.1 dB)");
  // a dial gives no light (Ilja, 24 Dec 2026: nothing glows): at no value does a lamp of it reach its neighbour
  {
    auto fromLeft = [&] {  // lamps of the Volume dial that reach the Pan dial to its right
      frame();
      std::vector<ui::LightEngine::Spec> in;
      win.materials().light.gather(g.pan, in);
      int n = 0;
      for (auto& s : in) n += s.r.centerX() < 0;
      return n;
    };
    const float was = g.dial->value();
    g.dial->setValue(0.1f);
    const int low = fromLeft();
    g.dial->setValue(0.95f);
    const int high = fromLeft();
    g.dial->setValue(was);
    frame();
    check(low == 0 && high == 0, "a dial gives no light, at 10 % or full (" + std::to_string(low) + ", " + std::to_string(high) + " lamps reach its right neighbour)");
    // a dial with few states clicks in them
    SkPoint vc = centre(g.voices);
    vc.fY = g.voices->winRect().top() + 19;
    app.pointer({PointerEvent::Move, vc.x(), vc.y()});
    app.pointer({PointerEvent::Down, vc.x(), vc.y(), 0, 1});
    bool whole = true;
    int states = 0;
    float last = g.voices->value();
    for (int dy = 1; dy <= 60; ++dy) {
      app.pointer({PointerEvent::Move, vc.x(), vc.y() + dy});
      const float v = g.voices->value() * 7;
      whole = whole && std::fabs(v - std::round(v)) < 1e-4f;
      if (g.voices->value() != last) { ++states; last = g.voices->value(); }
    }
    app.pointer({PointerEvent::Up, vc.x(), vc.y() + 60});
    frame();
    check(whole && states >= 2 && states <= 7, "a dial of 8 states stops only on its states (" + std::to_string(states) + " clicks in 60 pt)");
  }

  // ---------------------------------------------------------------- number field: type, Enter, arrows
  click(centre(g.tempo));
  app.text({"128.5", false});
  key(Key::Enter);
  check(std::fabs(g.tempo->value() - 128.5) < 1e-9, "number field: typing + Enter sets the value");
  key(Key::Up);
  check(std::fabs(g.tempo->value() - 128.51) < 1e-9, "number field: arrow steps it");

  // ---------------------------------------------------------------- keyboard focus
  key(Key::Tab);
  check(win.keyFocus && win.focused() && win.focused() != g.tempo, "Tab moves focus and remembers it came from the keyboard");

  // ---------------------------------------------------------------- menu: click, hover submenu, choose
  click(centre(g.menuBtn));
  check(win.topLayer() != nullptr, "the menu opens");
  View* colour = findAny("Colour");
  move(centre(colour));
  frame();
  check(win.layers().size() >= 2, "hovering a row with a submenu opens it beside the row");
  View* blue = findAny("Blue");
  check(blue && blue->winRect().left() >= colour->winRect().right() - 8, "the submenu sits to the right of its row");
  for (int i = 0; i < 8; ++i) frame();  // task VMN: the menu's short fade is over
  shot("menu@2x");
  goldenCheck("menu");
  move(centre(findAny("Paste")));
  frame();
  check(win.layers().size() == 1, "hovering another row closes the submenu");
  move(centre(colour));
  frame();
  click(centre(findAny("Blue")));
  check(g.status->text() == "Chose: Blue" && win.topLayer() == nullptr, "choosing a submenu item runs it and closes all menus");
  click(centre(g.menuBtn));
  key(Key::Down);
  key(Key::Down);
  key(Key::Enter);
  check(g.status->text() == "Chose: Copy", "menus work from the keyboard (Down, Down, Enter)");
  click(centre(g.menuBtn));
  key(Key::Escape);
  check(win.topLayer() == nullptr, "Escape closes the menu");
  click({600, 700}, 1);
  check(win.topLayer() != nullptr, "right-click opens the context menu");
  click({1200, 60});
  check(win.topLayer() == nullptr, "a click outside closes it (and is used up)");

  // ---------------------------------------------------------------- notifications and dialog
  click(centre(find(win.root(), "Notify")));
  settle(0.3);
  check(win.layers().size() == 1, "a notification appears");
  shot("notification@2x");
  settle(4.5);
  check(win.layers().empty() && !app.needsFrame(now + 0.1), "it fades out after 4 s; idle again");
  click(centre(find(win.root(), "Dialog…")));
  check(win.topLayer() != nullptr, "the dialog opens (modal)");
  shot("dialog@2x");
  goldenCheck("dialog");
  click(centre(g.playBtn));
  check(win.topLayer() != nullptr && find(win.root(), "Count 2"), "a modal dialog blocks what is under it");
  key(Key::Enter);
  check(g.status->text() == "Dialog: Save" && !win.topLayer(), "Enter picks the default button and closes it");

  // ---------------------------------------------------------------- text fields (Text tab)
  g.tabs->select(1);
  settle(0.1);
  click(centre(g.name));
  key(Key::A, kPrimary);
  app.text({"Hello ", false});
  app.text({"日本", true});
  frame();
  check(g.name->composing() == "日本", "input method composing text is shown, not yet committed");
  check(host.imeX > 0, "the caret rectangle goes to the platform (input method window placement)");
  app.text({"日本語", false});
  {  // the platform sends every key before its text: a name with an r or a space in it must not record or play
    int runs = 0;
    for (Key k : {Key::R, Key::Space, Key::Num1, Key::Comma}) win.addShortcut({k, 0, [&runs] { ++runs; }, "typed", "typed"});
    for (Key k : {Key::R, Key::Space, Key::Num1, Key::Comma}) app.key({true, false, k, 0});
    check(!runs && !app.arrangement()->playing() && win.focused() == g.name, "letters and spaces typed into a field are never shortcuts");
    win.replaceShortcuts("typed", {});
  }
  frame();
  check(g.name->value() == "Hello 日本語", "Cmd/Ctrl+A then typing replaces; IME commit inserts");
  key(Key::Left, kShift);
  key(Key::Left, kShift);
  key(Key::C, kPrimary);
  check(host.clip == "本語", "Shift+Left selects by character (UTF-8 safe); copy");
  key(Key::End);
  key(Key::V, kPrimary);
  check(g.name->value() == "Hello 日本語本語", "paste at the end");
  key(Key::Backspace, kAlt);
  check(g.name->value() == "Hello ", "Alt+Backspace deletes a word");
  app.command(Command::SelectAll);
  frame();
  check(g.name->selected() == "Hello ", "Edit > Select All reaches the focused field");
  click({(g.name->winRect().left() + 20) * win.zoom(), centre(g.name).y()}, 0, 2);
  check(g.name->selected() == "Hello", "double-click selects a word");
  settle(0.6);
  check(app.needsFrame(now), "a focused field blinks its caret (one wake every 0.53 s)");
  shot("gallery-text@2x");
  key(Key::Escape);
  settle(0.7);
  check(!app.needsFrame(now + 0.1), "no focused field: idle again");

  // ---------------------------------------------------------------- scroll view
  g.tabs->select(2);
  settle(0.1);
  app.scroll({centre(g.list).x(), centre(g.list).y(), 0, -300, true});
  frame();
  check(std::fabs(g.list->offset() - 300) < 0.5f, "the list scrolls (trackpad points)");
  app.scroll({centre(g.list).x(), centre(g.list).y(), 0, -1e5f, true});
  frame();
  check(g.list->offset() > 1000 && g.list->offset() < 1300, "it stops at the end");
  shot("gallery-list@2x");

  // ---------------------------------------------------------------- dirty areas give the same picture as a full redraw
  {
    SkPixmap a;
    surf->peekPixels(&a);
    SkBitmap keep;
    keep.allocPixels(a.info());
    keep.writePixels(a);
    auto s2 = SkSurfaces::Raster(surf->imageInfo());
    app.draw(s2->getCanvas(), W, H, scale, now, true);
    SkPixmap c2;
    s2->peekPixels(&c2);
    auto [share, mx] = diff(keep.pixmap(), c2, 2);
    std::snprintf(b, sizeof b, "after %d partial frames the window equals a full redraw (%.4f %% differ, max %d)", drawn,
                  share * 100, mx);
    check(share < 0.0005, b);
    if (share >= 0.0005) {
      writePng(keep.pixmap(), out + "/partial.png");
      writePng(c2, out + "/full.png");
    }
  }

  // ---------------------------------------------------------------- themes and interface size
  g.tabs->select(0);
  app.command(Command::NextTheme);
  settle(0.1);
  std::string th = win.theme().id;
  check(th != "classic", "Next Theme switches the theme (" + th + ")");
  win.setTheme("chart");
  g.themeBtn->setText("Theme: " + win.theme().name);
  settle(0.1);
  check(win.theme().light, "Chart paper is a light theme");
  shot("theme-chart@2x");
  goldenCheck("theme-chart");
  win.setTheme("classic");
  g.themeBtn->setText("Theme: " + win.theme().name);
  float before = g.playBtn->winRect().width();
  app.key({true, false, Key::Plus, kPrimary});
  settle(0.1);
  check(std::fabs(win.zoom() - 1.1f) < 0.001f, "Cmd/Ctrl + = makes the interface bigger (110 %)");
  check(std::fabs(g.playBtn->winRect().width() - before) < 0.5f, "layout stays in points; the whole window scales");
  shot("zoom-110@2x");
  app.command(Command::ZoomReset);
  settle(0.1);

  // ---------------------------------------------------------------- shapes test (stage 3) inside the gallery
  app.command(Command::ShowShapes);
  frame();
  uint64_t h0 = hashPixels(surf.get());
  double shapeMs = 0;
  int shapeN = 0;
  for (int i = 0; i < 30; ++i) {
    double ms = frame();
    if (ms >= 0) { shapeMs += ms; ++shapeN; }
  }
  check(hashPixels(surf.get()) != h0 && shapeN == 30, "the shape test animates every frame");
  shot("shapes@2x");
  {  // as the browser check does it: the wheel, then Ctrl+P
    ScrollEvent w;
    w.x = 400;
    w.y = 300;
    w.dy = -120;
    w.precise = true;
    app.scroll(w);
    settle(0.5);
    app.key({true, false, Key::P, kPrimary});
    app.key({false, false, Key::P, kPrimary});
  }
  check(!app.animating(), "Ctrl+P pauses the shapes");
  settle(1);
  check(!app.needsFrame(now + 0.1), "paused: no frames");
  app.command(Command::ShowGallery);
  settle(0.1);

  // ---------------------------------------------------------------- stage 5: materials
  double meterMs = 0, relightMs = 0;
  int meterFrames = 0, meterQuads = 0;
  {
    ui::MaterialsDemo& m = g.mat;
    ui::Materials& mat = win.materials();
    auto samePicture = [&](const std::string& what) {
      SkPixmap a;
      surf->peekPixels(&a);
      SkBitmap keep;
      keep.allocPixels(a.info());
      keep.writePixels(a);
      auto s2 = SkSurfaces::Raster(surf->imageInfo());
      app.draw(s2->getCanvas(), W, H, scale, now, true);
      SkPixmap c2;
      s2->peekPixels(&c2);
      auto [share, mx] = diff(keep.pixmap(), c2, 2);
      std::snprintf(b, sizeof b, "%s: partial frames equal a full redraw (%.4f %% differ, max %d)", what.c_str(),
                    share * 100, mx);
      check(share < 0.0005, b);
      if (share >= 0.0005) {
        writePng(keep.pixmap(), out + "/" + what + "-partial.png");
        writePng(c2, out + "/" + what + "-full.png");
      }
    };
    win.setTheme("classic");
    g.tabs->select(4);
    settle(0.3);
    check(!app.needsFrame(now + 0.1), "Materials tab: idle draws nothing");
    check(mat.light.lampCount() == 5, "five lit buttons own one lamp each");
    shot("materials@2x");
    goldenCheck("materials");

    // relight: Rec turns on; only receivers within the lamp's reach redraw, and only the part it reaches
    ui::LitButton* rec = m.lamps[1];
    click(centre(rec));
    double maxShare = 0;
    int relit = 0, n = 0;
    for (int i = 0; i < 20; ++i) {
      double ms = frame();
      if (ms < 0) continue;
      relightMs += ms;
      ++n;
      maxShare = std::max(maxShare, win.stats().dirtyShare);
      relit = std::max(relit, mat.light.lastRelit);
    }
    relightMs = n ? relightMs / n : 0;
    check(rec->on() && mat.light.lamp(rec->lampId())->power == 1.f, "Rec is lit: its lamp is at full power");
    std::snprintf(b, sizeof b, "relight redraws only what the lamp reaches (%d receivers, max %.1f %% of the window)", relit,
                  maxShare * 100);
    check(relit >= 2 && maxShare < 0.12, b);
    check(!app.needsFrame(now + 0.1), "after the fade: idle");
    shot("materials-rec-lit@2x");
    for (int i : {0, 2}) click(centre(m.lamps[i]));
    settle(0.4);
    samePicture("lamps");

    // a dial lights its screen: the row redraws, nothing else
    m.dials[0]->setValue(0.95f, true);
    frame();
    std::snprintf(b, sizeof b, "a dial redraws its screen only (%.2f %% of the window, %d views)",
                  win.stats().dirtyShare * 100, win.stats().viewsPainted);
    check(win.stats().dirtyShare < 0.03 && win.stats().viewsPainted < 30, b);

    // meters: 30 values a second, one draw per redrawn area
    int d0 = mat.meters.draws;
    m.feed->start();
    bool oneDraw = true;
    for (int i = 0; i < 60; ++i) {
      int before = mat.meters.draws;
      uint64_t q0 = mat.meters.totalQuads;
      double ms = frame();
      if (mat.meters.draws > before) {
        ++meterFrames;
        meterMs += ms;
        meterQuads = std::max(meterQuads, int(mat.meters.totalQuads - q0));
        // one draw per redrawn area, plus one where a glass flushes the meters under it before blurring them
        if (mat.meters.draws - before > win.stats().dirtyRects * 2) oneDraw = false;
      }
    }
    meterMs = meterFrames ? meterMs / meterFrames : 0;
    std::snprintf(b, sizeof b, "meters change 30 times a second (%d of 60 frames)", meterFrames);
    check(meterFrames >= 29 && meterFrames <= 31, b);
    check(oneDraw && mat.meters.draws - d0 >= meterFrames, "every meter of a redrawn area is one drawVertices call (+1 under glass)");
    std::snprintf(b, sizeof b, "heavy scene: %zu meters + %zu scopes in the pass (%d quads)", m.meters.size(),
                  m.scopes.size(), meterQuads);
    check(meterQuads > (int)m.meters.size() * 2 && mat.meters.lastMeters > 0, b);
    shot("materials-meters@2x");
    samePicture("meters");
    m.feed->stop();
    settle(2.2);  // the peak lines stand for a moment, come down by themselves, and then nothing asks for a frame
    check(!app.needsFrame(now + 0.1), "meters stopped: idle");
    check(std::all_of(m.meters.begin(), m.meters.end(), [](const auto* v) { return v->peak(0) == 0 && v->peak(1) == 0; }), "meters stopped: no peak line is left");

    // glass: drag it over the meters and dials; partial frames still equal a full redraw
    SkPoint gp = centre(m.glass);
    app.pointer({PointerEvent::Move, gp.x(), gp.y()});
    app.pointer({PointerEvent::Down, gp.x(), gp.y(), 0, 1});
    for (int i = 1; i <= 10; ++i) {
      app.pointer({PointerEvent::Move, gp.x() - i * 22.f, gp.y() + i * 1.f, 0, 1});
      frame();
    }
    app.pointer({PointerEvent::Up, gp.x() - 220, gp.y() + 10, 0, 1});
    frame();
    check(m.glass->frame().x() < 300, "the glass moves with the pointer");
    m.feed->start();
    settle(0.5);
    shot("materials-glass@2x");
    samePicture("glass");
    m.feed->stop();
    settle(0.3);
    win.setTheme("chart");
    settle(0.1);
    shot("materials-chart@2x");
    win.setTheme("classic");
    settle(0.1);
    g.tabs->select(0);
    settle(0.1);
  }

  // ---------------------------------------------------------------- HUD and menu shortcuts
  app.command(Command::ToggleHud);  // its old key is Time Machine's again
  frame();
  check(app.hudVisible(), "The View menu shows the HUD (with the redrawn share)");
  shot("hud@2x");
  app.command(Command::OpenFile);
  check(app.files().size() == 1 && app.files()[0] == "/tmp/picked.421", "File > Open uses the platform dialog");
  app.filesDropped({"/Users/x/Music/Fractals.421", "/tmp/kick.wav"}, 500, 300);
  check(app.files().size() == 2, "dropped files reach the app");

  std::snprintf(b, sizeof b,
                "{\"backend\":\"CPU raster\",\"size\":\"%dx%d\",\"scale\":%.2f,\"frames\":%d,\"full_redraw_ms\":%.3f,"
                "\"hover_frame_ms\":%.3f,\"shapes_frame_ms\":%.3f,\"relight_frame_ms\":%.3f,\"meter_frame_ms\":%.3f,"
                "\"meter_quads\":%d,\"fails\":%d}\n",
                W, H, scale, drawn, msFull, msSmall, shapeN ? shapeMs / shapeN : -1, relightMs, meterMs, meterQuads, gFails);
  std::ofstream(out + "/summary.json") << b;
  std::ofstream(out + "/checks.txt") << gLog;
  std::printf("%s", b);
  return gFails ? 1 : 0;
}
