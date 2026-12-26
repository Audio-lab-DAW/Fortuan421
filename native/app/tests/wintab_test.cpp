// Fortuan Native (task WCN): the title on every window. Opens each window in turn; it must have its name, the gear and the X:
// in its first row, the name at the left, the X at the right with nothing under it and the gear only while the pointer is over
// the window, or set into its upper line, where it fades while the pointer is away and comes back when it is near. Then each one is used: the gear and a
// right-click open the window's menu, a drag by the name moves it, so do the few points around its edge, the X closes it.
//   fortuan_native_wintab_test --out DIR [--song FILE] [--only COMMAND,COMMAND] [--design 1] [--scan 1] [--theme ID]
// --scan 1: runs every command first to find the ones that open a window (slow; names the windows without a pill).
// --design 1: pictures: twice as sharp, a small song, the pills always out, and the Mixer's pill with the speaker button
// another task is adding.
// --theme ID: the whole run in that theme (flat: the windows have the flat look's corners).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/win_tab.h"
#include "frame/frame.h"
#include "mixer/mixer.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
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

// windows without the tab, on purpose
bool without(const std::string& name) {
  static const std::set<std::string> k = {
      "about", "splash",
      "notifications", "spectrum overlay", "palette", "",  // lists and pickers that close by themselves
  };
  std::string s;
  for (char c : name) s += (char)std::tolower((unsigned char)c);
  if (s.rfind("fortuan 4:2:1", 0) == 0) return true;  // the About picture
  return k.count(s) > 0;
}

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf, big;
  int sharp = 1;  // pictures at this many pixels a point
  std::string out;
  double now = 0;
  int W = 1440, H = 900;
  Rig(const std::string& o) : out(o) {
    host.dir = o + "/state";
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 200, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  void settle(double s) {
    for (double t = 0; t < s; t += 1 / 30.0) {
      now += 1 / 30.0;
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
    }
  }
  void shot(const std::string& name, SkRect r) {
    const int k = sharp;
    if (k > 1 && !big) big = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * k, H * k, SkColorSpace::MakeSRGB()));
    SkSurface* to = k > 1 ? big.get() : surf.get();
    app->draw(to->getCanvas(), W * k, H * k, (float)k, now, true);
    r.outset(24, 24);
    SkIRect ir = SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).roundOut();
    if (!ir.intersect(SkIRect::MakeWH(W * k, H * k))) return;
    SkPixmap pm, part;
    to->peekPixels(&pm);
    if (!pm.extractSubset(&part, ir)) return;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, part, {});
    if (k > 1) app->draw(surf->getCanvas(), W, H, 1, now, true);  // the app goes on at its own size
  }
  // Only changed areas are painted again. Counts the pixels in r that differ from the same frame painted as a whole; `name`:
  // a picture of what was on the screen.
  int stale(SkRect r, const std::string& name) {
    const SkIRect ir = r.roundOut();
    SkBitmap was, is;
    was.allocN32Pixels(ir.width(), ir.height());
    is.allocN32Pixels(ir.width(), ir.height());
    if (!surf->readPixels(was.pixmap(), ir.left(), ir.top())) return -1;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, was.pixmap(), {});
    win().invalidateAll();
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    if (!surf->readPixels(is.pixmap(), ir.left(), ir.top())) return -1;
    int n = 0;
    for (int y = 0; y < ir.height(); ++y)
      for (int x = 0; x < ir.width(); ++x) {
        const SkColor a = was.getColor(x, y), b = is.getColor(x, y);
        n += std::abs((int)SkColorGetR(a) - (int)SkColorGetR(b)) + std::abs((int)SkColorGetG(a) - (int)SkColorGetG(b)) + std::abs((int)SkColorGetB(a) - (int)SkColorGetB(b)) > 12;
      }
    return n;
  }
  void ptr(PointerEvent::Kind k, SkPoint p, int button = 0) {
    PointerEvent e;
    e.kind = k; e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    app->pointer(e);
    settle(0.04);
  }
  void click(SkPoint p, int button = 0) { ptr(PointerEvent::Move, p); ptr(PointerEvent::Down, p, button); ptr(PointerEvent::Up, p, button); }
  void closeAll() {
    for (int i = 0; i < 6 && !win().layers().empty(); ++i) { for (View* l : win().layers()) if (win().hasLayer(l)) win().closeLayer(l); settle(0.1); }
  }
  bool has(View* v, const std::string& t) {
    if (v->hidden()) return false;
    if (v->describe() == t) return true;
    for (auto& k : v->children()) if (has(k.get(), t)) return true;
    return false;
  }
};

std::string nameOf(View* l) {
  if (!l->describe().empty()) return l->describe();
  if (!l->winId.empty()) return l->winId;
  for (auto& k : l->children()) { const std::string n = nameOf(k.get()); if (!n.empty()) return n; }
  return "";
}

// a text or a control that lies under the tab
std::string under(View* v, const ui::WinTab* tab, const SkRect& at) {
  if (v == tab || v->hidden()) return "";
  const SkRect r = v->winRect();
  SkRect i = r;
  if ((v->asLabel() || v->canFocus()) && !v->describe().empty() && i.intersect(at) && i.width() > 1.5f && i.height() > 1.5f) {
    bool holds = false;  // the window itself takes the keyboard in some
    for (const View* p = tab; p; p = p->parent()) holds = holds || p == v;
    if (!holds) return v->describe();
  }
  for (auto& k : v->children()) if (std::string s = under(k.get(), tab, at); !s.empty()) return s;
  return "";
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "wintab-out", song, only, theme;
  bool design = false, scan = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
    if (!std::strcmp(argv[i], "--song")) song = argv[i + 1];
    if (!std::strcmp(argv[i], "--only")) only = argv[i + 1];
    if (!std::strcmp(argv[i], "--design")) design = std::atoi(argv[i + 1]) != 0;
    if (!std::strcmp(argv[i], "--scan")) scan = std::atoi(argv[i + 1]) != 0;
    if (!std::strcmp(argv[i], "--theme")) theme = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  out = fs::absolute(out).string();
  fs::create_directories(out);
  const auto skip = [](const std::string& id) {
    return id == "app.quit" || id.rfind("song.close", 0) == 0 ||
           id.rfind("file.quick", 0) == 0 ||  // renders the song with the test engine: no window
           id == "ctl.learn" || id == "help.tutorial" || id == "help.menu" || id == "help.tour" || id.rfind("lm.", 0) == 0;  // modes that take every press: no windows
  };
  // First every command once, to find the ones that open a window. Many commands switch something on that stays (a
  // mode, a notice, a panel), so the windows are then checked in a fresh app that runs nothing else.
  const bool all = only.empty();
  if (all && !scan) {  // the windows known to have the pill (the list of --scan 1)
    only = "view.mixer,album.page,arr.build,arr.phrases,audio.splitStems,audio.voiceAi,browser.chords,capture.history,capture.window,clip.lineUp,clip.tempoFollow,"
           "chord.track,ctl.mappings,ctl.pushEditor,edit.undoHistory,file.bundle,file.export,file.exportStemsOnly,file.start,"
           "fx.rackPanel,hdr.window,help.assistant,help.lessons,help.shortcuts,help.whatsNew,inst.cortex.models,live.stage,midi.sync,"
           "mix.mfit,mix.routing,mix.snaps,mix.vca,mix.whereClipped,ni.clashes,ni.clipExplain,ni.drawArc,ni.freqMap,ni.gainStaging,"
           "ni.hpHints,ni.kickBass,ni.levelJourney,ni.mixCheck,ni.monoLoss,note.chance,note.expr,note.generate,note.quantizeWindow,"
           "osc.panel,plugins.list,project.new,project.songInfo,project.timeMachine,ref.panel,smp.panel,view.chordMemory,"
           "view.commandsTab,view.cpu,view.cpuPer,view.loudness,view.performance,view.push,view.workshop,view.spectrum,app.settings";
  }
  if (all && scan) {
    Rig s(out + "/scan");
    if (!song.empty()) s.app->openSong(song); else s.app->newSong(design ? "" : "beat");
    s.settle(0.4);
    std::vector<std::string> ids;
    for (auto& c : s.app->frame().cmds.all()) ids.push_back(c.id);
    std::set<std::string> seen;
    only = "view.mixer";
    for (const std::string& id : ids) {
      if (skip(id)) continue;
      s.closeAll();
      const std::set<std::string> before = [&] { std::set<std::string> b; for (View* l : s.win().layers()) b.insert(nameOf(l)); return b; }();
      if (std::getenv("WINTAB_TRACE")) std::printf("run %s\n", id.c_str());
      s.app->frame().cmds.run(id);
      s.settle(0.15);
      View* l = nullptr;
      for (View* v : s.win().layers()) if (v->movable && !before.count(nameOf(v))) l = v;
      if (!l || !seen.insert(nameOf(l)).second) continue;
      if (ui::winTabOf(l)) only += "," + id;
      else if (!without(nameOf(l)) && !l->question) check(false, "no window pill: " + nameOf(l) + "  (" + id + ")");
    }
    s.closeAll();
  }
  Rig r(out);
  if (design) r.sharp = 2;
  ui::WinTab::alwaysOut = design;
  ui::WinTab::firstHold = 0.3f;  // a new window's pill stays out this long: short here, the checks wait for it
  if (!song.empty()) check(r.app->openSong(song), "the song opens");
  else r.app->newSong(design ? "" : "beat");
  if (!theme.empty()) r.app->frame().prefs.set("look.theme", frame::Json(theme));
  r.settle(0.4);
  const auto mid = [](View* v) { const SkRect q = v->winRect(); return SkPoint{q.centerX(), q.centerY()}; };

  // the Mixer: not a layer, the same tab standing on it, with its own buttons
  if (only.empty() || ("," + only + ",").find(",view.mixer,") != std::string::npos) {
    r.app->frame().cmds.run("view.mixer");
    r.settle(0.5);
    ui::MixerPanel* M = r.app->arrangement()->mixer();
    ui::WinTab* t = M && !M->hidden() ? ui::winTabOf(M) : nullptr;
    check(t != nullptr, "the Mixer has the window tab");
    if (t) {
      r.settle(0.3);
      r.ptr(PointerEvent::Move, {1, 1});
      r.shot("win-MIXER", M->winRect());
      {
        r.ptr(PointerEvent::Move, {2, r.win().size().height() - 2});
        r.settle(1.0);
        r.ptr(PointerEvent::Move, {M->winRect().centerX(), M->winRect().top() + 30});
        r.settle(0.5);
        check(t->shown01() >= 1, "the Mixer's pill comes out when the pointer is near");
      }
      const SkRect T = t->winRect(), W = M->winRect();
      std::string bad;
      if (T.right() > W.right() + .5f || T.left() < W.left() - .5f || T.top() < W.top() - .5f) bad += " outside the Mixer;";
      for (const char* n : {"Show", "Window menu", "Close"}) if (!r.has(t, n)) bad += std::string(" no ") + n + ";";
      const size_t was = r.win().layers().size();
      r.click(mid(t->gear));
      if (r.win().layers().size() <= was) bad += " the gear opens nothing;";
      r.closeAll();
      const SkPoint p{T.left() + 14, T.centerY()};  // dragged by its name
      r.ptr(PointerEvent::Move, p);
      r.ptr(PointerEvent::Down, p);
      const float dx = W.left() > 60 ? -40.f : 40.f;
      r.ptr(PointerEvent::Move, {p.x() + dx / 2, p.y() + 12});
      r.ptr(PointerEvent::Move, {p.x() + dx, p.y() + 24});
      r.ptr(PointerEvent::Up, {p.x() + dx, p.y() + 24});
      if (std::fabs(M->winRect().left() - W.left() - dx) > 1.5f) bad += " a drag does not move it;";
      r.click(mid(t->shut));
      r.settle(0.2);
      if (!M->hidden()) bad += " the X does not close it;";
      check(bad.empty(), "Mixer: " + (bad.empty() ? std::string("tab, its buttons, gear, drag, X") : bad));
    }
  }

  std::vector<std::string> ids;
  for (auto& c : r.app->frame().cmds.all()) ids.push_back(c.id);
  std::set<std::string> seen, missing;
  int windows = 0;
  for (const std::string& id : ids) {
    if (!only.empty() && ("," + only + ",").find("," + id + ",") == std::string::npos) continue;
    if (skip(id)) continue;
    r.closeAll();
    const std::set<std::string> before = [&] { std::set<std::string> s; for (View* l : r.win().layers()) s.insert(nameOf(l)); return s; }();
    r.app->frame().cmds.run(id);
    r.settle(0.15);
    View* l = nullptr;
    for (View* v : r.win().layers()) if (v->movable && !before.count(nameOf(v))) l = v;
    if (!l) continue;
    const std::string n = nameOf(l);
    if (!seen.insert(n).second) continue;
    ui::WinTab* t = ui::winTabOf(l);
    if (!t) {
      if (!without(n) && !l->question) { missing.insert(n + "  (" + id + ")"); }
      continue;
    }
    ++windows;
    std::string file = t->name();
    for (char& c : file) if (!std::isalnum((unsigned char)c)) c = '-';
    r.ptr(PointerEvent::Move, {1, 1});
    r.shot("win-" + file, true ? SkRect::MakeLTRB(l->winRect().left() - 8, l->winRect().top() - 28, l->winRect().right() + 8, l->winRect().bottom() + 8) : l->winRect());
    const std::string who = t->name() + " (" + id + "): ";
    std::printf("..   %s\n", who.c_str());
    const bool out = !t->inside();
    const SkRect L = l->winRect();
    const SkSize scr = r.win().size();
    const auto comeNear = [&] { r.ptr(PointerEvent::Move, {l->winRect().centerX(), l->winRect().top() + 4}); r.settle(0.5); };
    const auto away = [&] {
      const SkRect q = l->winRect();
      r.ptr(PointerEvent::Move, {q.centerX() < scr.width() / 2 ? scr.width() - 2 : 2.f, scr.height() - 2});
      r.settle(1.0);
    };
    std::string bad;
    if (out) {  // behind the window while the pointer is away, out when it is near
      const auto again = [&] {
        if (!r.win().hasLayer(l))
          for (View* v : r.win().layers()) if (v->movable && nameOf(v) == n) l = v;
        return r.win().hasLayer(l) ? ui::winTabOf(l) : nullptr;
      };
      // both halves of it, the one above the window's line and the one inside, go and come
      const auto left = [&](const char* when) {
        const SkRect q = t->winRect();
        const int px = r.stale(SkRect::MakeLTRB(q.left(), l->winRect().top() - ui::WinTab::kH, q.right(), l->winRect().top() + ui::WinTab::kHang), std::string("fade-") + when + "-" + file);
        if (px) bad += " " + std::to_string(px) + " pixels of its place are wrong once it is " + when + ";";
      };
      if (again()) away();
      t = again();
      if (t && t->shown01() > 0) bad += " it does not hide;";
      else if (t) left("gone");
      if (t) comeNear();
      t = again();
      if (t && t->shown01() < 1) bad += " it does not come back;";
      else if (t) left("back");
    }
    if (!r.win().hasLayer(l)) { check(false, who + "went away by itself"); continue; }
    t = ui::winTabOf(l);  // a window that built itself anew has a new pill
    if (!t) { check(false, who + "its pill is gone after a while"); continue; }
    const SkRect T = t->winRect();
    if (out) {
      const bool in = std::fabs(T.centerY() - L.top()) < 1.5f, on = std::fabs(T.bottom() - L.top()) < 1.5f;  // a plug-in's stands on the line
      if (const std::string u = under(l, t, T); in && !u.empty()) bad += " \"" + u + "\" lies under it;";
      if (!(in || on) || T.right() > L.right() + .5f || T.top() < 0) bad += " not in the upper line;";
    } else {
      const float in = ui::WinTab::kInset;
      if (std::fabs(T.right() - L.right() + in) > 1 || T.top() < L.top() || T.bottom() > L.top() + 64) bad += " not at the right end;";
      if (t->lead && !t->lead->hidden()) {
        const SkRect N = t->lead->winRect();
        if (std::fabs(N.centerY() - T.centerY()) > 1.5f) bad += " the name and the X are not in line;";
        if (N.left() > L.left() + 24 || N.left() < L.left() + 4) bad += " the name is not at the left;";
        if (N.width() < 24 || N.right() > T.left()) bad += " no room for the name;";
        if (const std::string u = under(l, t, N); !u.empty()) bad += " \"" + u + "\" lies under the name;";
      }
      if (!t->gear->hidden() && !design) {
        away();
        if (t->gear01() > 0) bad += " the gear does not go;";
        r.ptr(PointerEvent::Move, {L.centerX(), L.centerY()});
        r.settle(0.4);
        if (t->gear01() < 1) bad += " the gear does not come;";
      }
      if (const std::string u = under(l, t, T); !u.empty()) bad += " \"" + u + "\" lies under it;";
    }
    if (T.left() < L.left() - .5f) bad += " wider than the window;";
    if (t->shut->winRect().right() > L.right() - 3 || t->shut->winRect().left() < L.left()) bad += " its X is cut off;";
    if (!t->gear->hidden() && t->gear->winRect().right() > t->shut->winRect().left() + .5f) bad += " the gear lies under the X;";
    // the gear, and a right-click on the name
    const auto tab = [&]() -> ui::WinTab* {  // a window that rebuilt itself has a new pill, or is a new layer of the same name
      if (!r.win().hasLayer(l))
        for (View* v : r.win().layers()) if (v->movable && nameOf(v) == n) l = v;
      return r.win().hasLayer(l) ? ui::winTabOf(l) : nullptr;
    };
    // one with only its X (Settings) is taken left of the X
    const auto grip = [&] {
      if (View* n = tab()->lead; n && !n->hidden()) return mid(n);
      const SkRect q = tab()->winRect();
      return SkPoint{q.left() + (tab()->gear->hidden() ? 3.5f : 14.f), q.top() + ui::WinTab::kH / 2};
    };
    for (int k = 0; k < 2 && tab(); ++k) {
      if (out) comeNear();
      if (!tab()) break;
      if (!k && tab()->gear->hidden()) continue;  // no gear: its menu opens on the right-click
      const std::vector<View*> was = r.win().layers();  // by name, not by number: a notice may go away meanwhile
      if (k) r.click(grip(), 1); else r.click(mid(tab()->gear));
      View* m = nullptr;
      for (View* v : r.win().layers()) if (std::find(was.begin(), was.end(), v) == was.end()) m = v;
      if (!m) bad += k ? " nothing opens on a right-click;" : " the gear opens nothing;";
      if (m && k == 0 && r.win().hasLayer(l)) r.shot("menu-" + file, [&] { SkRect q = m->winRect(); q.join(l->winRect()); return q; }());
      if (m && !m->movable) r.win().closeLayer(m);
      r.settle(0.05);
      if (!r.win().hasLayer(l)) { bad += " its menu closed it;"; break; }
    }
    if (tab()) {  // dragged by its name
      if (out) comeNear();
      const SkRect a = l->winRect();
      const float dx = a.left() > 60 ? -30.f : 30.f;
      const SkPoint p = grip();
      r.ptr(PointerEvent::Move, p);
      r.ptr(PointerEvent::Down, p);
      r.ptr(PointerEvent::Move, {p.x() + dx / 2, p.y() + 10});
      r.ptr(PointerEvent::Move, {p.x() + dx, p.y() + 20});
      r.ptr(PointerEvent::Up, {p.x() + dx, p.y() + 20});
      const SkRect b = r.win().hasLayer(l) ? l->winRect() : SkRect::MakeEmpty();
      if (std::fabs(b.left() - a.left() - dx) > 1.5f || std::fabs(b.top() - a.top() - 20) > 1.5f) bad += " a drag does not move it;";
    }
    bool popup = false;
    if (tab()) {  // taken by its edge: the few points around the window (a pop-up closes on a press outside instead)
      const SkRect a = l->winRect();
      const bool right = a.left() <= 44;  // the left edge where it can be: notices stand at the right
      const float dx = right ? 24.f : -24.f;
      if (!right || a.right() + 3 < scr.width() - 40) {
        const SkPoint p{right ? a.right() + 3 : a.left() - 3, a.centerY()};
        r.ptr(PointerEvent::Move, p);
        r.ptr(PointerEvent::Down, p);
        r.ptr(PointerEvent::Move, {p.x() + dx / 2, p.y() + 6});
        r.ptr(PointerEvent::Move, {p.x() + dx, p.y() + 12});
        r.ptr(PointerEvent::Up, {p.x() + dx, p.y() + 12});
        popup = !r.win().hasLayer(l);
        if (!popup && std::fabs(l->winRect().left() - a.left() - dx) > 1.5f) { bad += " its edge does not move it;"; std::printf("     edge: %g..%g of %g, pressed at %g, now %g\n", a.left(), a.right(), scr.width(), p.x(), l->winRect().left()); }
      }
    }
    if (tab()) {
      if (out) comeNear();
      const bool free = tab() && r.win().viewUnder(mid(tab()->shut), nullptr) == tab()->shut;  // no notice lies over it
      if (tab()) r.click(mid(tab()->shut));
      r.settle(0.1);
      if (r.win().hasLayer(l)) {
        if (free) bad += " the X does not close it;";
        else std::printf("--   %sa notice lies over its X\n", who.c_str());
      }
    }
    if (!bad.empty() && std::getenv("WINTAB_TRACE"))
      for (View* v : r.win().layers()) { const SkRect q = v->winRect(); std::printf("     layer %s%s %g,%g %gx%g movable %d\n", nameOf(v).c_str(), v == l ? " (it)" : "", q.left(), q.top(), q.width(), q.height(), (int)v->movable); }
    check(bad.empty(), who + (bad.empty() ? "tab, gear, menu, drag, X" : bad));
  }
  for (auto& m : missing) check(false, "no window tab: " + m);
  if (all) check(windows >= 25, std::to_string(windows) + " windows have the tab");
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
