// Fortuan Native (task CTX): text never breaks, spills or gets cut off.
//   fortuan_native_layout_test --out DIR [--song FILE] [--part controls|app|devices] [--only NAME] [--png 1]   (exit 0 = every check passed)
// The shared controls (button, dial, menu, tab) at every interface size from 50 % to 200 % on 1x, 1.25x, 1.5x and 2x screens:
// each text on one line, whole, in the middle of its control. Then two pictures at retina size.
// Then the whole app with a song open: every command's window or view, every menu with its submenus, every Settings tab, every
// button that opens something, and every device with all its tabs, at three window sizes and eight interface sizes. A text
// probe (text_probe.h) sees each text drawn, also those painted by hand, and fails on text that is cut, breaks or overlaps.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <chrono>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "arrange/auto_editor.h"
#include "arrange/shapes_window.h"
#include "arrange/arrange.h"
#include "arrange/auto_editor.h"
#include "core/app_core.h"
#include "core/text.h"
#include "core/ui/materials.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "devices/catalog.h"
#include "devices/panel.h"
#include "platform/fontmgr.h"
#include "text_probe.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ui;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  std::string dir = "/tmp";
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
void walk(const View* v, const std::function<void(const View*)>& f) {
  if (v->hidden()) return;
  f(v);
  for (auto& k : v->children()) walk(k.get(), f);
}

// ---- the shared controls
void controls(const std::string& out) {
  TestHost host;
  TextKit text(host.fm);
  Window win(host, text);
  auto r = std::make_unique<View>();
  View* root = r.get();
  root->padding(10).gap(8).alignItems(0);
  View* row = root->add<View>();
  row->row().gap(6);
  for (const char* t : {"Devices  \xE2\x96\xBE", "Mixer", "+ Add track", "1/16 T"}) row->add<Button>(t)->height(22);
  auto* dials = root->add<DialRow>();
  dials->row().padding(4, 4).gap(2);
  for (const char* t : {"Level", "Vel to tone", "Variation", "Attack"}) {
    Dial* d = dials->addDial(t, 0xffff8a6a, 28);
    d->setValue(t[0] == 'V' ? 0 : 0.37f);
    if (t[0] == 'A') d->format = [](float) { return std::string("\xE2\x88\x92" "12.5 dB"); }, d->refresh();
  }
  win.setRoot(std::move(r));
  std::vector<ui::MenuItem> items;
  for (const char* t : {"Cut", "Make step sequencer clip", "Warp", "Convert to the project's own tempo and key"}) items.push_back(ui::MenuItem{t});
  items[1].shortcut = "Ctrl+Shift+E";
  items[2].kids = {ui::MenuItem{"A submenu row that is longer than its menu"}, ui::MenuItem{"Off"}};
  View* menu = openMenu(win, items, {330, 10});

  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1400, 700, SkColorSpace::MakeSRGB()));
  double now = 0;
  int texts = 0, bad = 0;
  for (float scale : {1.f, 1.25f, 1.5f, 2.f})
    for (int pct = 50; pct <= 200; pct += 5) {
      win.setZoom(pct / 100.f);
      win.draw(surf->getCanvas(), 1400, 700, scale, now += 0.02);
      const float px = 1.05f / (scale * win.zoom());  // one screen pixel, the grid boxes sit on
      const float edge = 2 * px;  // a dial's two lines are each rounded up to a whole pixel
      auto look = [&](const View* v) {
        const Label* l = v->asLabel();
        if (!l || l->text().empty()) return;
        ++texts;
        const SkRect a = l->winRect(), p = l->parent()->winRect();
        const bool inside = a.left() >= p.left() - edge && a.right() <= p.right() + edge && a.top() >= p.top() - edge && a.bottom() <= p.bottom() + edge;
        SkRect group = a;  // a button with a list arrow: its words and the arrow stand in the middle together
        for (auto& k : l->parent()->children()) if (!k->hidden() && k->winRect().width() > 0) group.join(k->winRect());
        const bool mid = !l->parent()->canFocus() || std::fabs(group.centerX() - p.centerX()) <= px;
        if (l->lineCount() == 1 && !l->cut() && inside && mid) return;
        if (++bad <= 20) std::printf("     %d %% on %gx: \"%s\" %s\n", pct, scale, l->text().c_str(), l->lineCount() != 1 ? "breaks" : l->cut() ? "is cut" : !inside ? "leaves its control" : "is off centre");
      };
      walk(root, look);
      walk(menu, look);
      // a new colour throws a label's layout away after it was measured (hover, a lamp, another theme): the text stays whole
      auto fresh = [](const View* v) { if (const Label* l = v->asLabel()) const_cast<Label*>(l)->refresh(); };
      walk(root, fresh);
      walk(menu, fresh);
      win.draw(surf->getCanvas(), 1400, 700, scale, now += 0.02);
      walk(root, look);
      walk(menu, look);
    }
  check(bad == 0, "buttons, dials and menus: every text on one line, whole and centred (" + std::to_string(texts) + " looks, " + std::to_string(bad) + " bad)");

  // pictures at retina size, at interface sizes where the text used to break
  for (int pct : {75, 120}) {
    win.setZoom(pct / 100.f);
    win.draw(surf->getCanvas(), 1400, 700, 2, now += 0.02, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    (void)pm.extractSubset(&pm, SkIRect::MakeWH(1400, 260));
    SkFILEWStream f((out + "/controls-" + std::to_string(pct) + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
}

// ---- the app
struct Sweep {
  TextProbe probe;
  std::string surface;
  struct Hit { Finding f; std::string surface, first; int n = 0; };
  std::map<std::string, Hit> hits;
  int looks = 0, texts = 0, states = 0;
  std::set<size_t> seen;
  struct Size { int w, h; float zoom; };
  static const std::vector<Size>& sizes() {
    static const std::vector<Size> s = [] {
      std::vector<Size> v;
      for (auto [w, h] : {std::pair{1440, 900}, {1024, 680}, {1920, 1080}})
        for (float z : {1.f, 0.5f, 0.75f, 0.9f, 1.1f, 1.25f, 1.5f, 2.f}) v.push_back({w, h, z});
      return v;
    }();
    return s;
  }
  // `draw` lays the window out at a size and paints it into the probe
  void look(Window& w, const std::string& name, const Size& z) {
    ++looks;
    texts += (int)probe.runs.size();
    auto F = probe.findings(w);
    std::vector<const View*> roots;
    if (w.root()) roots.push_back(w.root());
    for (View* l : w.layers()) roots.push_back(l);
    for (const View* r : roots)
      walk(r, [&](const View* v) {
        const Label* l = v->asLabel();
        if (!l || l->lineCount() < 2 || l->text().find('\n') != std::string::npos) return;
        if (l->text().size() <= 24) F.push_back({"breaks", l->text(), TextProbe::pathOf(l->parent()), l->winRect()});
      });
    for (auto& f : F) {
      std::string key = f.kind + "|" + f.text + "|" + f.where;
      for (char& c : key) if (c >= '0' && c <= '9') c = '#';  // a clock is one finding, not one per second
      Hit& h = hits[key];
      if (!h.n++) {
        char b[96];
        std::snprintf(b, sizeof b, "%dx%d at %d %%, x %.0f y %.0f w %.0f h %.0f", z.w, z.h, (int)std::lround(z.zoom * 100), f.at.x(), f.at.y(), f.at.width(), f.at.height());
        h.f = f; h.surface = name; h.first = b;
      }
    }
  }
  size_t hash() const {
    std::string s;
    for (auto& r : probe.runs) { bool digit = false; for (char c : r.s) digit |= c >= '0' && c <= '9'; if (!digit) s += r.s + "|"; }
    return std::hash<std::string>()(s);
  }
};

struct AppRig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(16, 16));
  double now = 0;
  Sweep& S;
  std::string song, only, pngs;
  AppRig(Sweep& s, const std::string& dir, const std::string& songPath) : S(s), song(songPath) {
    fs::create_directories(dir);
    host.dir = dir;
    fresh();
  }
  void fresh() {
    app.reset();
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 0, false);
    at({1440, 900, 1});
    if (!app->openSong(song)) check(false, "the song opens");
    settle();
  }
  Window& w() { return app->ui(); }
  void at(const Sweep::Size& z) {
    if (std::fabs(w().zoom() - z.zoom) > 1e-4f) w().setZoom(z.zoom);
    S.probe.begin(w(), 2 * z.zoom);
    app->draw(surf->getCanvas(), z.w * 2, z.h * 2, 2, now += 0.02);
    S.probe.end(w());
  }
  void settle() { for (int i = 0; i < 4; ++i) at({1440, 900, 1}); }
  bool sweep(const std::string& name) {  // false: this state was looked at before
    settle();
    if (!only.empty() && name.find(only) == std::string::npos) return false;
    if (!S.seen.insert(S.hash()).second) return false;
    ++S.states;
    for (auto& z : Sweep::sizes()) {
      at(z);
      at(z);
      S.look(w(), name, z);
      if (!pngs.empty()) {
        auto big = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(z.w * 2, z.h * 2));
        app->draw(big->getCanvas(), z.w * 2, z.h * 2, 2, now += 0.02);
        SkPixmap pm;
        big->peekPixels(&pm);
        std::string f = pngs + "/" + name + "-" + std::to_string(z.w) + "-" + std::to_string((int)std::lround(z.zoom * 100)) + ".png";
        for (size_t i = pngs.size() + 1; i < f.size(); ++i) if (f[i] == ' ' || f[i] == '>' || f[i] == '/') f[i] = '_';
        SkFILEWStream o(f.c_str());
        SkPngEncoder::Encode(&o, pm, {});
      }
    }
    settle();
    return true;
  }
  void press(SkPoint p, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    e.kind = PointerEvent::Move; app->pointer(e);
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Up; app->pointer(e);
  }
  void closeAll() {
    for (int i = 0; i < 8 && !w().layers().empty(); ++i) { for (View* l : w().layers()) w().closeLayer(l); w().freeClosedLayers(); settle(); }
  }
  // the open menu's submenus: hover each row
  void submenus(const std::string& name) {
    if (w().layers().empty()) return;
    View* m = w().layers().back();
    std::vector<SkPoint> rows;
    for (auto& k : m->children()) { SkRect r = k->winRect(); rows.push_back({r.centerX(), r.centerY()}); }
    const size_t n = w().layers().size();
    for (size_t i = 0; i < rows.size(); ++i) {
      PointerEvent e;
      e.kind = PointerEvent::Move;
      e.x = rows[i].x(); e.y = rows[i].y();
      app->pointer(e);
      settle();
      if (w().layers().size() > n) sweep(name + " > row " + std::to_string(i + 1));
    }
  }
};
}  // namespace

int main(int argc, char** argv) {
  std::string out = "layout-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab", part, only;
  bool png = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
    else if (a == "--part") part = argv[i + 1];
    else if (a == "--only") only = argv[i + 1];
    else if (a == "--png") png = std::string(argv[i + 1]) != "0";
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);  // (Windows ends the program for a line buffer of size 0)
  fs::create_directories(out);
  out = fs::absolute(out).string();
  auto T0 = std::chrono::steady_clock::now();
  auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count(); };
  if (part.empty() || part == "controls") controls(out);
  Sweep S;
  {
    TestHost h;
    TextKit t(h.fm);
    check(TextProbe::selfCheck(t.ui()) && TextProbe::selfCheck(t.mono()), "the text probe reads a text drawn by hand");
    if (gFails) return 1;
  }
  if (part.empty() || part == "app") {
    AppRig A(S, out + "/state", song);
    A.only = only;
    if (png) A.pngs = out;
    A.sweep("arrangement");
    {  // the Automation editor, opened from a lane, with everything it can show
      ui::ArrangeScreen* R = A.app->arrangement();
      song::Song* G = R->song();
      int t = -1;
      for (size_t i = 0; i < G->tracks.size() && t < 0; ++i) if (G->tracks[i].clips.size() >= 2) t = (int)i;
      if (t >= 0) {
        G->showLane(t, "vol", true);
        R->edited(false);
        int l = 0;
        for (size_t i = 0; i < G->tracks[(size_t)t].lanes.size(); ++i) if (G->tracks[(size_t)t].lanes[i].key == "vol") l = (int)i;
        const std::string a = G->tracks[(size_t)t].clips[0].id, b = G->tracks[(size_t)t].clips[1].id;
        R->openAutoEditor(t, l, a);
        if (R->autoEd) { R->autoEd->gen = "sine"; R->autoEd->bends = {{ui::AutoBend::Hill, 0.3, 0.5, 0.2}, {ui::AutoBend::Swing, 0.8, -0.4, 0.2}}; R->autoEd->apply(); R->autoEd->clipPicked(b); R->autoEd->gen = "tri"; R->autoEd->apply(); }
        A.sweep("automation editor");
        if (ui::AutoEditor* E = R->autoEd) {
          E->unit = ui::AutoControls::PerBar;
          E->pickShape("random");
          E->setRange(ui::AutoEditor::Range::Clip);
          E->apply();
          A.sweep("automation editor, random");
          E->openShapes();
          if (auto* sh = static_cast<ui::ShapesWindow*>(E->shapesWindow())) { sh->field->setValue("A shape with a very long name indeed"); sh->save(); }
          A.sweep("automation editor, shapes");
          E->openShapes();
          E->speed = 0.7;
          E->pickShape("pump");
          A.sweep("automation editor, pump");
        }
        A.fresh();
        A.settle();
      }
    }
    std::vector<std::string> ids;
    for (auto& c : A.app->frame().cmds.all()) ids.push_back(c.id);
    const std::set<std::string> skip = {"app.quit", "file.quit"};
    A.settle();
    auto state = [&] { return S.hash() ^ (S.probe.runs.size() * 1000003) ^ std::hash<std::string>()(A.w().theme().id); };
    const size_t base = state();
    int renewed = 0;
    for (auto& id : ids) {
      if (skip.count(id) || id.find("bench") != std::string::npos) continue;
      const double t = secs();
      if (std::getenv("FN_VERBOSE")) std::fprintf(stderr, "%s\n", id.c_str());
      A.app->frame().cmds.run(id);
      if (A.sweep(id)) A.submenus(id);
      A.closeAll();
      if (state() != base) { A.fresh(); ++renewed; }  // it changed the song or the view: the next command starts clean
      if (secs() - t > 4) std::printf("     (%s took %.1f s)\n", id.c_str(), secs() - t);
    }
  }
  if (part.empty() || part == "devices") {
    const dev::Catalog& cat = dev::Catalog::get();
    TestHost h;
    TextKit text(h.fm);
    auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(16, 16));
    double now = 0;
    for (int inst = 0; inst < 2; ++inst)
      for (auto& d : inst ? cat.instruments() : cat.effects()) {
        if (!only.empty() && d.type != only) continue;
        Window w(h, text);
        auto r = std::make_unique<View>();
        r->padding(10).alignItems(0);
        dev::DeviceHost dh;
        auto* p = r->add<dev::DevicePanel>(d, dev::DeviceState::fresh(d, "d1"), &dh);
        w.setRoot(std::move(r));
        ++S.states;
        for (int t = 0; t < p->tabCount(); ++t) {
          p->selectTab(t);
          for (float z : {1.f, 0.5f, 0.75f, 0.9f, 1.1f, 1.25f, 1.5f, 2.f}) {
            w.setZoom(z);
            const Sweep::Size sz{(int)(1800 * z), (int)(240 * z), z};
            for (int i = 0; i < 2; ++i) {
              S.probe.begin(w, 2 * z);
              w.draw(surf->getCanvas(), sz.w * 2, sz.h * 2, 2, now += 0.02);
              S.probe.end(w);
            }
            S.look(w, "device " + d.name + " tab " + std::to_string(t + 1), sz);
          }
        }
      }
  }
  std::map<std::string, std::vector<const Sweep::Hit*>> by;
  for (auto& [k, h] : S.hits) by[h.f.kind].push_back(&h);
  for (const char* kind : {"breaks", "cut", "overlap", "short"}) {
    auto& L = by[kind];
    for (auto* h : L) std::printf("     %s [%s] \"%s\"  in %s  (%d looks, first %s)\n", kind, h->surface.c_str(), h->f.text.c_str(), h->f.where.c_str(), h->n, h->first.c_str());
    check(L.empty(), std::string("no text ") + (std::string(kind) == "breaks" ? "breaks over lines" : std::string(kind) == "cut" ? "is cut off" : std::string(kind) == "overlap" ? "lies over another" : "is shortened with …") + " (" + std::to_string(L.size()) + ")");
  }
  std::printf("%d views, menus and devices, %d looks, %d texts, %.0f s\n", S.states, S.looks, S.texts, secs());
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
