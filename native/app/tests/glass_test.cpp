// Fortuan Native: glass windows (Ilja, 25 Dec 2026). Settings > Look > Theme > Glass windows: the three big ticks, a group's
// tick, single ones; then each window opened solid and as glass: the song must show through it, nothing may be painted
// again while nothing changes, and a frame of the whole window is timed both ways.
//   fortuan_native_glass_test --out DIR [--song FILE] [--only COMMAND,COMMAND] [--theme ID]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/glass_windows.h"
#include "core/ui/win_tab.h"
#include "devices/browser.h"
#include "devices/dock.h"
#include "include/core/SkRRect.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "mixer/mixer.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using ui::View;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  if (!ok) ++gFails;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
}

struct TestHost : Host {
  std::string clip, dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  std::string appPath() override { return ""; }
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
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int W = 1440, H = 900;
  explicit Rig(const std::string& o) : out(o) {
    host.dir = o + "/state";
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 200, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  frame::Prefs& prefs() { return app->frame().prefs; }
  void settle(double s) {
    for (double t = 0; t < s; t += 1 / 30.0) {
      now += 1 / 30.0;
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
    }
  }
  double full() {
    const auto t0 = std::chrono::steady_clock::now();
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  }
  void shot(const std::string& name) {
    full();
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  std::vector<SkColor> pixels(SkRect r) {  // every third point of a rectangle
    SkPixmap pm;
    surf->peekPixels(&pm);
    std::vector<SkColor> v;
    if (!r.intersect(SkRect::MakeWH(W, H))) return v;
    for (int y = (int)r.top(); y < (int)r.bottom(); y += 3) for (int x = (int)r.left(); x < (int)r.right(); x += 3) v.push_back(pm.getColor(x, y));
    return v;
  }
  void click(View* v) {
    if (!v) { check(false, "a view to click is there"); return; }
    const SkRect b = v->winRect();
    for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) {
      PointerEvent e;
      e.kind = k; e.x = b.left() + std::min(8.f, b.width() / 2); e.y = b.centerY(); e.clicks = 1;
      app->pointer(e);
      settle(0.04);
    }
  }
  void away() { PointerEvent e; e.kind = PointerEvent::Move; e.x = 1; e.y = 1; app->pointer(e); settle(0.3); }
  static View* find(View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  View* findAny(const std::string& t) {
    auto ls = win().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (View* f = find(*it, t)) return f;
    return nullptr;
  }
  void closeAll() {
    for (int i = 0; i < 6 && !win().layers().empty(); ++i) { for (View* l : win().layers()) if (win().hasLayer(l)) win().closeLayer(l); settle(0.1); }
  }
  int on() {
    int n = 0;
    for (auto& g : ui::glassGroups()) for (auto& w : g.windows) n += prefs().flag(std::string("glass.") + w.id);
    return n;
  }
  void all(bool to) { for (auto& g : ui::glassGroups()) for (auto& w : g.windows) prefs().set(std::string("glass.") + w.id, frame::Json(to)); settle(0.1); }
};

void testSettings(Rig& r) {
  int all = 0, some = 0;
  std::set<std::string> ids;
  for (auto& g : ui::glassGroups()) for (auto& w : g.windows) { ++all; some += w.some; ids.insert(w.id); check(frame::findSetting(std::string("glass.") + w.id) != nullptr, std::string("a setting for ") + w.name); }
  check((int)ids.size() == all && all > 80, std::to_string(all) + " windows, each with its own name");
  check(r.on() == 0, "all of them are off as standard");
  frame::openSettings(r.win(), r.prefs(), {}, "look");
  r.settle(0.4);
  View* s = r.findAny("Glass windows");
  check(s != nullptr, "the Theme page has Glass windows");
  if (!s) return;
  const auto show = [&](const std::string& t) {
    for (int i = 0; i < 60; ++i) {  // the wheel over the page until the line is in the middle of it
      View* v = r.findAny(t);
      if (!v) break;
      const float y = v->winRect().centerY(), over = y - r.H * 0.5f;
      if (std::fabs(over) < 60) break;
      ScrollEvent e;
      e.x = v->winRect().left() + 4; e.y = r.H * 0.5f; e.dy = -over; e.precise = true;
      r.app->scroll(e);
      r.settle(0.07);
      if (View* n = r.findAny(t); n && std::fabs(n->winRect().centerY() - y) < 0.5f) break;  // the end of the page
    }
    r.settle(0.3);
    return r.findAny(t);
  };
  check(!r.findAny("Everything glass"), "it is folded until it is wanted");
  show("Glass windows");
  const auto buttonIn = [&](View* line) -> View* {
    for (auto& k : line->children()) if (k->describe() == "Show" || k->describe() == "Hide") return k.get();
    return nullptr;
  };
  r.click(buttonIn(r.findAny("Glass windows")->children()[0].get()));
  r.settle(0.3);
  check(r.findAny("Everything glass") && r.findAny("A reasonable amount") && r.findAny("All off"), "unfolded: the three big ticks");
  r.away();
  show("The app itself");
  r.shot("settings-groups");
  r.click(show("Everything glass"));
  check(r.on() == all, "Everything glass turns on all " + std::to_string(all) + " (" + std::to_string(r.on()) + ")");
  r.click(show("A reasonable amount"));
  check(r.on() == some, "A reasonable amount leaves " + std::to_string(some) + " on (" + std::to_string(r.on()) + ")");
  r.click(show("All off"));
  check(r.on() == 0, "All off");
  r.click(show("Editors"));
  check(r.on() == (int)ui::glassGroups()[1].windows.size() && r.prefs().flag("glass.grid"), "a group's tick turns on its windows");
  r.click(show("Editors"));
  check(r.on() == 0, "and off again");
  r.click(buttonIn(show("Editors")->parent()));
  r.settle(0.3);
  r.click(show("Grid"));
  check(r.on() == 1 && r.prefs().flag("glass.grid"), "a group unfolds to its single windows");
  r.away();
  show("Editors");
  r.shot("settings-unfolded");
  r.all(false);
  r.closeAll();
}

// The main window as glass (Ilja, 26 Dec 2026): the tracks, the devices with the channel strip, the transport bar, and the
// Browser, which then stands over the song instead of moving it aside.
void testMain(Rig& r) {
  auto* A = r.app->arrangement();
  auto* D = r.app->devicesDock();
  auto& W = r.win();
  r.closeAll();
  r.all(false);
  A->selectTrack(1);
  r.app->showDevices(true);
  r.settle(0.6);
  View* bar = A->transportRow()->children()[0].get();
  const auto part = [&](const char* id) {
    View* v = nullptr;
    std::function<void(View*)> look = [&](View* k) { if (k->glassId() == id && !k->hidden()) v = k; for (auto& c : k->children()) look(c.get()); };
    look(W.root());
    return v;
  };
  View *heads = part("tracks"), *devs = part("devices");
  check(heads && devs == D && part("bar") == bar, "the tracks, the devices and the transport bar are parts of the main window that can be glass");
  if (!heads || !devs) return;
  const auto put = [&](bool on) { for (const char* id : {"tracks", "devices", "bar"}) r.prefs().set(std::string("glass.") + id, frame::Json(on)); r.settle(0.4); };
  A->scrollBy(100, 0);  // clips behind the tracks
  r.away();
  const auto paneOf = [](View* v) { std::vector<SkRRect> p; v->glassPanes(p); return p.empty() ? SkRect::MakeEmpty() : p[0].rect(); };
  const SkRect hp = paneOf(heads), dp = paneOf(devs), bp = paneOf(bar);
  check(!hp.isEmpty() && !dp.isEmpty() && !bp.isEmpty(), "each has its panes");
  const auto h0 = r.pixels(hp), d0 = r.pixels(dp), b0 = r.pixels(bp);
  r.shot("main-solid");
  // one step of a scroll: ms a frame, new pictures, views painted
  struct Run { double ms; int pics; int views; };
  const auto glide = [&](float dx, float dy, int n) {
    r.settle(0.3);
    Run q{0, -W.partPictures(), 0};
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) { A->scrollBy(dx, dy); r.now += 1 / 60.0; if (r.app->needsFrame(r.now)) r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now); q.views += W.stats().viewsPainted; }
    q.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n;
    q.pics += W.partPictures();
    A->scrollBy(-dx * n, -dy * n);
    r.settle(0.2);
    return q;
  };
  const Run s1 = glide(0.05, 0, 60), s2 = glide(0, 2, 60);
  put(true);
  const auto share = [&](const std::vector<SkColor>& a, const SkRect& at) { const auto b = r.pixels(at); size_t n = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) n += a[i] != b[i]; return a.empty() ? 0 : (int)(100 * n / a.size()); };
  r.shot("main-glass");
  const int hs = share(h0, hp), ds = share(d0, dp), bs = share(b0, bp);
  check(hs > 30 && ds > 15 && bs > 8, "glass on " + std::to_string(hs) + " % of the tracks, " + std::to_string(ds) + " % of the channel strip, " + std::to_string(bs) + " % of the bar");
  r.settle(0.5);
  const int p0 = W.partPictures();
  r.settle(1);
  check(W.partPictures() == p0, "no new picture while nothing changes");
  const Run g1 = glide(0.05, 0, 60), g2 = glide(0, 2, 60);
  std::printf("     sideways %.1f ms a frame solid, %.1f glass; %d and %d views; up and down %.1f and %.1f ms, %d and %d views\n", s1.ms, g1.ms, s1.views / 60, g1.views / 60, s2.ms, g2.ms, s2.views / 60, g2.views / 60);
  check(g1.pics >= 58 && g2.pics >= 58, "the glass follows a scroll in every frame (" + std::to_string(g1.pics) + ", " + std::to_string(g2.pics) + " of 60)");
  check(g1.views <= s1.views + 60 * 40, "a sideways scroll paints no control of the devices and the bar");
  {  // put together from kept pictures it looks as painted in one go
    A->scrollBy(0.3, 0);
    r.now += 1 / 60.0;
    r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now);
    const SkRect all = SkRect::MakeWH(r.W, r.H);
    const auto a = r.pixels(all);
    r.full();
    const auto b = r.pixels(all);
    size_t off = 0;
    for (size_t i = 0; i < a.size(); ++i) off += std::abs((int)SkColorGetR(a[i]) - (int)SkColorGetR(b[i])) + std::abs((int)SkColorGetG(a[i]) - (int)SkColorGetG(b[i])) + std::abs((int)SkColorGetB(a[i]) - (int)SkColorGetB(b[i])) > 12;
    check(off < a.size() / 500, "a frame of a scroll looks as one painted whole (" + std::to_string(off) + " of " + std::to_string(a.size()) + " places differ)");
  }
  A->scrollBy(0, 90);
  r.settle(0.3);
  r.shot("main-glass-scrolled");
  A->scrollBy(0, -90);
  // the Browser
  r.prefs().set("glass.browser", frame::Json(false));
  D->setBrowserAt(dev::BrowserAt::Left);
  const SkRect t0 = A->timeline()->winRect(), d1 = D->winRect();
  D->toggleBrowser();
  r.settle(0.6);
  check(A->timeline()->winRect().left() > t0.left() + 200, "a solid Browser moves the song aside");
  r.shot("browser-solid");
  r.prefs().set("glass.browser", frame::Json(true));  // while it is open
  r.settle(0.6);
  const SkRect at = D->browser()->winRect();
  check(A->timeline()->winRect() == t0 && D->winRect() == d1, "as glass it goes over the song: the tracks and the devices stay where they are");
  check(D->browserShows() && at.left() < 2 && at.width() > 250 && at.bottom() > D->winRect().bottom() - 8 && at.bottom() <= bp.top() + 1, "it stands at the left, down to the transport bar");
  const auto over = [&](const View* v) { for (; v; v = v->parent()) if (v == D->browser()) return true; return false; };
  check(over(W.viewAt({at.left() + 40, at.top() + 200})) && over(W.viewAt({at.left() + 40, D->winRect().bottom() - 60})), "and takes the clicks there, also over the devices");
  r.shot("browser-glass");
  D->closeBrowser();
  r.settle(0.4);
  check(!over(W.viewAt({40, at.top() + 200})), "closed, the tracks under it take the clicks again");
  D->toggleBrowser();
  int moved = 0;
  const int w0 = W.glassPictures();
  float was = -1e9f;
  for (int i = 0; i < 30; ++i) {
    r.now += 1 / 60.0;
    if (r.app->needsFrame(r.now)) r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now);
    const float x = D->browser()->winRect().left();
    moved += x != was && x < 0;
    was = x;
  }
  check(moved >= 4 && was == at.left(), "it slides in (" + std::to_string(moved) + " steps)");
  std::printf("     %d pictures for it\n", W.glassPictures() - w0);
  // the other side, changed while it is open: it comes in from there
  D->setBrowserAt(dev::BrowserAt::Right);
  moved = 0;
  was = -1e9f;
  for (int i = 0; i < 30; ++i) {
    r.now += 1 / 60.0;
    if (r.app->needsFrame(r.now)) r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now);
    const float x = D->browser()->winRect().right();
    moved += x != was && x > r.W + 1;
    was = x;
  }
  const SkRect rt = D->browser()->winRect();
  check(moved >= 4 && std::fabs(rt.right() - r.W) < 2 && std::fabs(rt.width() - at.width()) < 2 && rt.top() == at.top() && rt.bottom() == at.bottom(), "docked right it slides in at the right edge (" + std::to_string(moved) + " steps), as large as left");
  check(A->timeline()->winRect() == t0 && D->winRect() == d1, "there too the song and the devices stay where they are");
  check(over(W.viewAt({rt.right() - 40, rt.top() + 200})) && !over(W.viewAt({40, at.top() + 200})), "and only its own side takes the clicks");
  r.shot("browser-glass-right");
  r.prefs().set("glass.browser", frame::Json(false));
  r.settle(0.4);
  check(A->timeline()->winRect().right() < t0.right() - 200 && A->timeline()->winRect().left() == t0.left(), "glass off: right of the song, which makes room there");
  D->setBrowserAt(dev::BrowserAt::Window);
  r.settle(0.3);
  const SkRect ww = D->browser()->winRect();
  r.prefs().set("glass.browser", frame::Json(true));
  r.settle(0.4);
  check(D->browserWindow() && D->browser()->winRect() == ww && A->timeline()->winRect() == t0, "its own window is glass where it is");
  r.shot("browser-glass-window");
  D->setBrowserAt(dev::BrowserAt::Left);
  r.settle(0.4);
  r.prefs().set("glass.browser", frame::Json(false));
  r.settle(0.4);
  check(A->timeline()->winRect().left() > t0.left() + 200 && D->browserShows(), "glass off again: beside the song");
  D->closeBrowser();
  put(false);
  check(W.partPictures() == 0, "off: nothing is kept for them");
  check(share(d0, dp) < 1, "and the channel strip looks as before");
  A->scrollBy(-100, 0);
}
// who had every window as glass before the main window joined the list has that too, and only once
void testOld(const std::string& out) {
  Rig r(out + "/old");
  r.app->newSong("beat");
  const char* const parts[] = {"glass.tracks", "glass.devices", "glass.bar"};
  r.all(true);
  for (const char* id : parts) r.prefs().set(id, frame::Json(false));
  r.prefs().set("look.glassParts", frame::Json(false));
  r.prefs().save();
  const auto again = [&] { r.app.reset(); r.app = std::make_unique<AppCore>(r.host, 200, false); r.app->newSong("beat"); r.settle(0.3); };
  again();
  check(r.prefs().flag(parts[0]) && r.prefs().flag(parts[1]) && r.prefs().flag(parts[2]), "everything glass from before takes in the main window");
  r.prefs().set(parts[1], frame::Json(false));
  r.prefs().save();
  again();
  check(!r.prefs().flag(parts[1]) && r.prefs().flag(parts[0]), "switched off by hand it stays off");
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "nui-out/glass", song, only, theme;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
    if (!std::strcmp(argv[i], "--song")) song = argv[i + 1];
    if (!std::strcmp(argv[i], "--only")) only = argv[i + 1];
    if (!std::strcmp(argv[i], "--theme")) theme = argv[i + 1];
  }
  out = fs::absolute(out).string();
  fs::create_directories(out);
  Rig r(out);
  if (!song.empty()) check(r.app->openSong(song), "the song opens");
  else r.app->newSong("beat");
  if (!theme.empty()) r.prefs().set("look.theme", frame::Json(theme));
  r.settle(0.5);
  if (only.empty() || only == "settings") testSettings(r);
  if (only.empty() || only == "main") testMain(r);
  if (only == "old") testOld(out);

  if (only == "settings" || only == "main" || only == "old") { std::printf("%d failed\n", gFails); return gFails ? 1 : 0; }
  const bool whole = only.empty();
  if (whole)
    only = "view.mixer,album.page,arr.build,arr.phrases,audio.splitStems,audio.voiceAi,browser.chords,capture.history,capture.window,clip.lineUp,clip.tempoFollow,"
           "chord.track,ctl.mappings,ctl.pushEditor,edit.undoHistory,file.bundle,file.export,file.exportStemsOnly,file.start,"
           "fx.rackPanel,hdr.window,help.assistant,help.lessons,help.shortcuts,help.whatsNew,inst.cortex.models,live.stage,midi.sync,"
           "mix.mfit,mix.routing,mix.snaps,mix.vca,mix.whereClipped,ni.clashes,ni.clipExplain,ni.drawArc,ni.freqMap,ni.gainStaging,"
           "ni.hpHints,ni.kickBass,ni.levelJourney,ni.mixCheck,ni.monoLoss,note.chance,note.expr,note.generate,note.quantizeWindow,"
           "osc.panel,plugins.list,project.new,project.songInfo,project.timeMachine,ref.panel,smp.panel,view.chordMemory,"
           "view.commandsTab,view.cpu,view.cpuPer,view.loudness,view.performance,view.push,view.workshop,view.spectrum,app.settings";
  const auto mixerOpen = [&] { ui::MixerPanel* m = r.app->arrangement()->mixer(); return m && !m->hidden(); };
  double solidMs = 0, glassMs = 0;
  int n = 0;
  for (size_t i = 0; i < only.size();) {
    const size_t e = std::min(only.find(',', i), only.size());
    const std::string id = only.substr(i, e - i);
    i = e + 1;
    r.all(false);
    r.closeAll();
    if (id != "view.mixer" && mixerOpen()) r.app->arrangement()->toggleMixer();
    std::set<View*> before;
    for (View* l : r.win().layers()) before.insert(l);
    r.app->frame().cmds.run(id);
    r.settle(0.6);
    View *w = nullptr, *pane = nullptr;
    std::function<void(View*)> look = [&](View* v) {
      if (v->hidden() || w) return;
      if (!v->glassId().empty()) { w = v; return; }
      for (auto& k : v->children()) look(k.get());
    };
    auto ls = r.win().layers();
    for (auto it = ls.rbegin(); it != ls.rend() && !w; ++it) look(*it);
    if (!w && mixerOpen() && id == "view.mixer") look(r.app->arrangement()->mixer());
    for (View* l : ls) if (!before.count(l) && l->movable && ui::winTabOf(l)) pane = l;
    if (!w && !pane) { std::printf("     %s opens no window here\n", id.c_str()); continue; }
    if (!w) { check(false, id + ": the window " + ui::winTabOf(pane)->name() + " has a glass switch"); continue; }
    const std::string gid = w->glassId();
    r.away();
    double a = 1e9, b = 1e9;
    for (int k = 0; k < 3; ++k) a = std::min(a, r.full());
    const SkRect at = w->winRect();
    const auto was = r.pixels(at);
    r.shot(gid + "-solid");
    r.prefs().set("glass." + gid, frame::Json(true));
    r.settle(0.3);
    for (int k = 0; k < 3; ++k) b = std::min(b, r.full());
    const auto is = r.pixels(at);
    r.shot(gid + "-glass");
    size_t other = 0;
    for (size_t k = 0; k < std::min(was.size(), is.size()); ++k) other += was[k] != is[k];
    const int share = was.empty() ? 0 : (int)(100 * other / was.size());
    r.settle(0.3);
    const int p = r.win().glassPictures();
    std::set<std::string> who;
    r.win().onInvalid = [&](const View* v, const SkRect& at) { const View* top = v; while (top && top->parent()) top = top->parent(); if (top == r.win().root()) who.insert(std::to_string((int)at.left()) + ", " + std::to_string((int)at.top()) + ", " + std::to_string((int)at.width()) + " x " + std::to_string((int)at.height())); };
    r.settle(1.0);
    r.win().onInvalid = nullptr;
    const int more = r.win().glassPictures() - p;
    check(share >= 8, id + " (" + gid + "): glass on " + std::to_string(share) + " % of it");
    // a window that measures the song in the background changes the arrangement behind it: that is taken up
    if (more) for (auto& s : who) std::printf("     changed: %s\n", s.c_str());
    check(more == 0 || !who.empty(), id + ": no new picture while nothing changes (" + std::to_string(more) + ")");
    std::printf("     whole frame %.1f ms solid, %.1f ms glass\n", a, b);
    solidMs += a; glassMs += b; ++n;
  }
  r.closeAll();
  r.all(false);
  r.settle(0.2);
  check(r.win().glassPictures() == 0, "all off: nothing is kept for the glass");
  if (n) std::printf("mean of %d windows: %.1f ms solid, %.1f ms glass\n", n, solidMs / n, glassMs / n);
  if (whole) testOld(out);  // last: it starts apps of its own, and what is shared by the process is theirs from then on
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
