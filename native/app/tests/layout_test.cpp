// Fortuan Native (task CTX): text never breaks, spills or gets cut off.
//   fortuan_native_layout_test --out DIR            (exit 0 = every check passed)
// The shared controls (button, dial, menu, tab) at every interface size from 50 % to 200 % on 1x, 1.25x, 1.5x and 2x screens:
// each text on one line, whole, in the middle of its control. Then two pictures at retina size.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

#include "core/text.h"
#include "core/ui/materials.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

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
  std::string settingsDir() override { return "/tmp"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
void walk(const View* v, const std::function<void(const View*)>& f) {
  if (v->hidden()) return;
  f(v);
  for (auto& k : v->children()) walk(k.get(), f);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "layout-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);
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
        const bool mid = !l->parent()->canFocus() || std::fabs(a.centerX() - p.centerX()) <= px;
        if (l->lineCount() == 1 && !l->cut() && inside && mid) return;
        if (++bad <= 20) std::printf("     %d %% on %gx: \"%s\" %s\n", pct, scale, l->text().c_str(), l->lineCount() != 1 ? "breaks" : l->cut() ? "is cut" : !inside ? "leaves its control" : "is off centre");
      };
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
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
