// Fortuan Native (task NUI stage 9): headless checks of the device panels, pictures and the browser drawer.
//   fortuan_native_devices_test --out DIR [--ids docs/ids-devices.txt]
// Exit code 0 = every check passed. DIR gets one PNG per device panel (devices/fx-<type>.png, inst-<type>.png), two
// contact sheets, the browser in both modes and a chain.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "core/text.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "devices/browser.h"
#include "devices/catalog.h"
#include "devices/panel.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "yoga/Yoga.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::dev;
using fn::ui::View;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok || std::getenv("FN_VERBOSE")) std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

struct TestHost : Host {
  std::string clip;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return "/tmp"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  TextKit text{host.fm};
  ui::Window win{host, text};
  sk_sp<SkSurface> surf;
  int W, H;
  double now = 0;
  View* root;
  Rig(int w, int h) : W(w), H(h) {
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    auto r = std::make_unique<View>();
    r->padding(10).alignItems(0);
    root = r.get();
    win.setRoot(std::move(r));
  }
  void frame(bool full = false) {
    now += 1 / 60.0;
    win.draw(surf->getCanvas(), W, H, 1, now, full);
  }
  void settle() { for (int i = 0; i < 6; ++i) frame(); }
  void png(const std::string& path, SkIRect crop = SkIRect::MakeEmpty()) {
    frame(true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    if (!crop.isEmpty()) {
      crop.intersect(SkIRect::MakeWH(W, H));
      pm.extractSubset(&pm, crop);
    }
    fs::create_directories(fs::path(path).parent_path());
    SkFILEWStream f(path.c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  void click(SkPoint p, int clicks = 1) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.clicks = clicks;
    e.kind = PointerEvent::Move; win.pointer(e);
    e.kind = PointerEvent::Down; win.pointer(e);
    e.kind = PointerEvent::Up; win.pointer(e);
    frame();
  }
  void drag(SkPoint a, SkPoint b) {
    PointerEvent e;
    e.x = a.x(); e.y = a.y();
    e.kind = PointerEvent::Move; win.pointer(e);
    e.kind = PointerEvent::Down; win.pointer(e);
    for (int i = 1; i <= 8; ++i) {
      e.kind = PointerEvent::Move;
      e.x = a.x() + (b.x() - a.x()) * i / 8; e.y = a.y() + (b.y() - a.y()) * i / 8;
      win.pointer(e);
      frame();
    }
    e.kind = PointerEvent::Up; win.pointer(e);
    frame();
  }
};

SkPoint mid(View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }

// every view inside the panel's area (nothing spills out of the device)
bool inside(View* v, const SkRect& box, std::string& bad) {
  for (auto& k : v->children()) {
    if (k->hidden()) continue;
    SkRect r = k->winRect();
    if (r.width() > 0 && (r.right() > box.right() + 1.5f || r.bottom() > box.bottom() + 1.5f)) {
      bad = k->describe().empty() ? "a child" : k->describe();
      return false;
    }
    if (!inside(k.get(), box, bad)) return false;
  }
  return true;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "devices-out", ids = "";
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--ids") ids = argv[i + 1];
  }
  fs::create_directories(out);
  const Catalog& cat = Catalog::get();
  check(cat.effects().size() >= 60, "catalog has the page's effects (" + std::to_string(cat.effects().size()) + ")");
  check(cat.instruments().size() >= 40, "catalog has the page's instruments (" + std::to_string(cat.instruments().size()) + ")");
  // every device id the page released has its device
  if (ids.empty()) for (auto p : {"docs/ids-devices.txt", "../docs/ids-devices.txt", "../../docs/ids-devices.txt"}) if (fs::exists(p)) ids = p;
  if (!ids.empty()) {
    std::ifstream f(ids);
    std::set<std::string> types;
    for (std::string ln; std::getline(f, ln);)
      if (ln.rfind("device.", 0) == 0) types.insert(ln.substr(7, ln.find('.', 7) - 7));
    int missing = 0;
    for (auto& t : types)
      if (!cat.fx(t) && !cat.inst(t)) { ++missing; std::printf("     no device for id type %s\n", t.c_str()); }
    check(missing == 0, "every device id type in ids-devices.txt has a native device (" + std::to_string(types.size()) + ")");
  }
  // formats
  ParamDef q{"t", "Time", "s", 0.02, 2, 0.25};
  check(q.format(0.25) == "250 ms" && q.format(1.5) == "1.50 s", "seconds format (" + q.format(0.25) + ", " + q.format(1.5) + ")");
  ParamDef hz{"f", "Cutoff", "Hz", 40, 18000, 2500, true};
  check(std::fabs(hz.fromNorm(hz.toNorm(2500)) - 2500) < 0.5 && hz.format(2500) == "2.50 kHz", "log Hz round trip + format");
  ParamDef db{"g", "Gain", "dB", -24, 24, 0};
  check(db.format(-6) == "\xE2\x88\x92" "6.0 dB", "minus sign in dB (" + db.format(-6) + ")");

  // ---- every panel
  int maxW = 0, worstOverflow = 0;
  double worstMs = 0;
  std::string worstName;
  for (int inst = 0; inst < 2; ++inst) {
    for (auto& d : inst ? cat.instruments() : cat.effects()) {
      Rig r(1600, 240);
      DeviceHost host;
      int changes = 0;
      host.changed = [&](const DeviceState&, const std::string&) { ++changes; };
      auto t0 = std::chrono::steady_clock::now();
      auto* p = r.root->add<DevicePanel>(d, DeviceState::fresh(d, "d1"), &host);
      r.settle();
      double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      if (ms > worstMs) { worstMs = ms; worstName = d.type; }
      std::string tag = (inst ? "inst-" : "fx-") + d.type;
      SkRect box = p->winRect();
      maxW = std::max(maxW, (int)box.width());
      SkRect pic = p->picture()->winRect();
      check(std::fabs(pic.width() - (d.type == "eq" ? 300 : 196)) < 0.5f && std::fabs(pic.height() - 150) < 0.5f, tag + ": picture keeps its size");
      check(pic.left() < box.left() + 20, tag + ": picture on the left");
      bool ok = true;
      for (int t = 0; t < p->tabCount(); ++t) {
        p->selectTab(t);
        r.settle();
        std::string bad;
        if (!inside(p, p->winRect(), bad)) {
          ok = false;
          ++worstOverflow;
          std::printf("     %s tab %d: %s spills out of the panel\n", tag.c_str(), t, bad.c_str());
        }
        if (t == 0 || p->tabCount() > 1)
          r.png(out + "/devices/" + tag + (t ? "-tab" + std::to_string(t + 1) : "") + ".png",
                SkIRect::MakeXYWH(0, 0, std::min(1600, (int)box.right() + 10), 240));
      }
      p->selectTab(0);
      check(ok, tag + ": every tab fits inside the panel");
      check(box.width() < 1500, tag + ": panel width " + std::to_string((int)box.width()));
      if (!d.presets.empty()) {
        p->applyPreset((int)d.presets.size() - 1);
        check(p->state().preset == d.presets.back().id && changes > 0, tag + ": preset applies");
      }
    }
  }
  std::printf("     widest panel %d pt, slowest build %.1f ms (%s), overflowing tabs %d\n", maxW, worstMs, worstName.c_str(), worstOverflow);

  // ---- interaction on the Compressor
  {
    Rig r(1200, 260);
    DeviceHost host;
    std::string last;
    bool removed = false, mods = false;
    host.changed = [&](const DeviceState&, const std::string& k) { last = k; };
    host.remove = [&](const std::string&) { removed = true; };
    host.modulators = [&](const std::string&) { mods = true; };
    const DeviceDef* d = cat.fx("comp");
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "c1"), &host);
    r.settle();
    ui::Dial* thr = p->dial("threshold");
    check(thr != nullptr, "comp: threshold dial");
    double before = p->state().get(*d, "threshold");
    r.frame();
    r.drag(mid(thr), {mid(thr).x(), mid(thr).y() - 60});
    check(p->state().get(*d, "threshold") > before && last == "threshold", "comp: dragging the dial changes the value");
    check(r.win.stats().dirtyShare < 0.35, "comp: a dial drag redraws only part of the window (" +
          std::to_string((int)(r.win.stats().dirtyShare * 100)) + " %)");
    double r0 = p->state().get(*d, "ratio");
    double t0v = p->state().get(*d, "threshold");
    SkRect pr = p->picture()->winRect();
    r.drag({pr.centerX(), pr.centerY()}, {pr.centerX() - 50, pr.centerY() - 40});
    check(p->state().get(*d, "threshold") < t0v && p->state().get(*d, "ratio") > r0, "comp: touching the picture moves threshold and ratio");
    r.png(out + "/comp-touched.png", SkIRect::MakeWH(1200, 260));
    // header buttons: power, Map, fold, remove
    std::vector<IconButton*> icons;
    std::function<void(View*)> walk = [&](View* v) {
      for (auto& k : v->children()) {
        if (k->describe() == "On / off" || k->describe() == "Modulators" || k->describe() == "Fold" || k->describe() == "Remove")
          icons.push_back(static_cast<IconButton*>(k.get()));
        walk(k.get());
      }
    };
    walk(p);
    check(icons.size() == 4, "comp: header has power, Map, fold, remove");
    if (icons.size() == 4) {
      r.click(mid(icons[0]));
      check(!p->state().on && last == "on", "comp: power turns it off");
      r.click(mid(icons[1]));
      check(mods, "comp: Map button opens the modulators");
      r.click(mid(icons[2]));
      r.settle();
      check(p->folded() && p->winRect().height() < 30, "comp: fold");
      r.click(mid(icons[2]));
      r.click(mid(icons[3]));
      check(removed, "comp: remove");
    }
    p->setValue("ratio", 8);
    check(std::fabs(p->state().get(*d, "ratio") - 8) < 1e-9, "comp: setValue from outside");
  }

  // ---- Pro EQ band editor
  {
    Rig r(1200, 260);
    DeviceHost host;
    int bandsChanged = 0;
    host.changed = [&](const DeviceState&, const std::string& k) { if (k == "bands" || k == "preset") ++bandsChanged; };
    const DeviceDef* d = cat.fx("eq");
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "e1"), &host);
    r.settle();
    check(p->state().bands.size() == 7, "eq: the page's seven starting bands");
    int vocal = -1;
    for (int i = 0; i < (int)d->presets.size(); ++i) if (d->presets[i].id == "vocal") vocal = i;
    check(vocal >= 0, "eq: presets with bands (" + std::to_string(d->presets.size()) + ")");
    if (vocal >= 0) {
      p->applyPreset(vocal);
      r.settle();
      double at = 0;
      for (auto& b : p->state().bands) at += b.db(3200);
      check(p->state().bands.size() == 4 && std::fabs(at - 2.5) < 1.0, "eq: Vocal clarity bands, +" + std::to_string(at).substr(0, 4) + " dB at 3.2 kHz");
    }
    Band one{"peaking", 1000, 1, 6, true};
    check(std::fabs(one.db(1000) - 6) < 0.05 && std::fabs(one.db(100)) < 0.3, "eq: bell maths (6 dB at its frequency, flat far away)");
    Band hp{"highpass", 100, 0.707, 0, true};
    check(hp.db(25) < -30 && std::fabs(hp.db(2000)) < 0.2, "eq: low cut maths");
    SkRect pic = p->picture()->winRect();
    SkRect in = eqmap::inner(SkRect::MakeWH(pic.width(), pic.height()));
    const Band b1 = p->state().bands[1];
    SkPoint dot{pic.left() + eqmap::x(in, b1.f), pic.top() + eqmap::y(in, b1.g)};
    r.drag(dot, {dot.x() + 40, dot.y() - 20});
    check(p->state().bands[1].f > b1.f * 1.5 && p->state().bands[1].g > b1.g + 2 && p->band() == 1, "eq: dragging a band's dot moves it");
    size_t n = p->state().bands.size();
    r.click({pic.left() + pic.width() * 0.5f, pic.top() + pic.height() * 0.8f}, 2);
    r.settle();
    check(p->state().bands.size() == n + 1 && p->band() == (int)n, "eq: double-click adds a band");
    ScrollEvent se;
    se.x = pic.centerX(); se.y = pic.centerY(); se.dy = -50;
    double q0 = p->state().bands[n].q;
    r.win.scroll(se);
    check(p->state().bands[n].q > q0, "eq: wheel changes the selected band's width");
    r.png(out + "/eq.png", SkIRect::MakeWH(1200, 260));
    check(bandsChanged >= 3, "eq: changes reach the host");
  }

  // ---- tabs on a complex device (Monolith has page tabs)
  if (const DeviceDef* d = cat.inst("mlth")) {
    Rig r(1600, 260);
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "m1"), nullptr);
    r.settle();
    check(p->tabCount() >= 3, "Monolith: its page tabs (" + std::to_string(p->tabCount()) + ")");
  }

  // ---- contact sheets (every effect / every instrument as a card)
  for (int inst = 0; inst < 2; ++inst) {
    auto& list = inst ? cat.instruments() : cat.effects();
    int cols = 10, rows = ((int)list.size() + cols - 1) / cols;
    Rig r(cols * 140 + 20, rows * 120 + 20);
    r.root->row().wrap().gap(8);
    r.root->width((float)r.W);
    for (auto& d : list) r.root->add<DeviceCard>(d, 132, 112);
    r.settle();
    r.png(out + (inst ? "/sheet-instruments.png" : "/sheet-effects.png"));
  }

  // ---- browser drawer
  {
    Rig r(1280, 520);
    r.root->alignItems(3);
    auto* b = r.root->add<BrowserDrawer>();
    b->height(480);
    std::string added;
    b->onAdd = [&](const DeviceDef& d) { added = d.type; };
    r.settle();
    size_t all = b->visibleCards().size();
    check(all >= 60, "browser: every effect has a card (" + std::to_string(all) + ")");
    r.png(out + "/browser-effects.png");
    b->setQuery("delay");
    r.settle();
    auto v = b->visibleCards();
    bool alld = !v.empty();
    for (auto* c : v) {
      std::string s = c->def().name + c->def().group + c->def().desc;
      for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch);
      if (s.find("delay") == std::string::npos) alld = false;
    }
    check(alld && v.size() < all, "browser: search finds the delays (" + std::to_string(v.size()) + ")");
    r.click(mid(v[0]), 1);
    check(b->selection() == &v[0]->def(), "browser: click selects");
    r.click(mid(v[0]), 2);
    check(added == v[0]->def().type, "browser: double-click adds (live add) " + added);
    b->setQuery("");
    b->setGroup("Dynamics");
    r.settle();
    bool dyn = true;
    for (auto* c : b->visibleCards()) if (c->def().group != "Dynamics") dyn = false;
    check(dyn && !b->visibleCards().empty(), "browser: group filter");
    b->setMode(true);
    r.settle();
    check(b->visibleCards().size() >= 40, "browser: instruments mode");
    r.png(out + "/browser-instruments.png");
  }

  // ---- a chain
  {
    Rig r(1600, 260);
    r.root->alignItems(3);
    DeviceHost host;
    auto* ch = r.root->add<DeviceChain>(&host);
    ch->height(232);
    std::vector<DeviceState> list;
    for (auto [t, i] : {std::pair{"saw", true}, {"comp", false}, {"delay", false}, {"reverb", false}}) {
      const DeviceDef* d = cat.find(t, i);
      list.push_back(DeviceState::fresh(*d, std::string("x") + t));
    }
    ch->setDevices(list);
    r.settle();
    check(ch->panels().size() == 4 && ch->panel("xcomp"), "chain: instrument + three effects");
    check(!ch->showTrackTabs, "chain: track tabs above the devices are off by default");
    r.png(out + "/chain.png");
    ScrollEvent se;
    SkRect h = ch->panels()[1]->winRect();  // over a title strip (a dial under the pointer takes the wheel itself)
    se.x = h.centerX(); se.y = h.top() + 12; se.dx = -300;
    r.win.scroll(se);
    r.settle();
    check(ch->panels()[0]->winRect().left() < 0, "chain: scrolls sideways");
  }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
