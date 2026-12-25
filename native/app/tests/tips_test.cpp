// Fortuan Native: every tip of the Tips window (tips/) is played to its end on the real arrangement, and its own proof is asked:
// the function did what the tip says. Also the window itself: opened from the Tutorial bar, keys, the list, closing.
//   fortuan_native_tips_test --out DIR [--only ID] [--film ID]      (exit 0 = every check passed)
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/song.h"
#include "tips/stage.h"
#include "tips/tips_window.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ui;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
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
}  // namespace

int main(int argc, char** argv) {
  std::string out = "tips-out", only, film;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--only" && i + 1 < argc) only = argv[++i];
    else if (a == "--film" && i + 1 < argc) film = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  AppCore app(host, 0, false);
  double now = 0;
  auto settle = [&](double s, double dt = 1 / 30.0) {
    for (double t = 0; t < s; t += dt) {
      now += dt;
      if (!app.needsFrame(now)) continue;
      app.draw(surf->getCanvas(), W, H, 1, now);
      app.frameDone({2.0, -1, 1000 / 60.0});
    }
  };
  auto shot = [&](const std::string& name) {
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPixmap pm;
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app.newSong(""), "a song is open");
  settle(0.3);
  ArrangeScreen* A = app.arrangement();
  const size_t steps = A->song()->history().undoSteps().size();

  // ---- the way in: the Tutorial bar's button
  std::set<std::string> ids;
  bool words = true;
  for (const tips::Tip& t : tips::all()) {
    words &= ids.insert(t.id).second && std::string(t.title).size() <= 44 && std::string(t.text).size() <= 130 && !t.caps.empty() && t.proof;
    if (t.command) words &= app.frame().cmds.find(t.command) != nullptr;
  }
  std::set<std::string> areas;
  bool grouped = true;
  for (size_t i = 0; i < tips::all().size(); ++i)
    if (const std::string at = tips::all()[i].area; !i || at != tips::all()[i - 1].area) grouped &= areas.insert(at).second;
  check(grouped, "the tips of an area stand together, so the list names every area once");
  check(words, "every tip has its own id, short words, keys and a proof, and its command exists");
  A->toggleTutorial();
  settle(0.2);
  View* bar = A->tutorial();
  std::function<Button*(View*, const std::string&)> button = [&](View* v, const std::string& n) -> Button* {
    for (auto& k : v->children()) {
      if (k->describe() == n && k->canFocus()) return static_cast<Button*>(k.get());
      if (Button* b = button(k.get(), n)) return b;
    }
    return nullptr;
  };
  Button* b = bar ? button(bar, "Tips") : nullptr;
  check(b != nullptr, "Tutorial mode has a Tips button");
  if (!b) return 1;
  shot("tutorial");
  b->onClick();
  settle(0.5);
  View* win = nullptr;
  for (View* l : app.ui().layers()) if (l->winId == "help.tips") win = l;
  check(win && !A->tutorial(), "it opens the Tips window and Tutorial mode ends");
  if (!win) return 1;
  tips::Stage* S = tips::stageOf(win);
  check(S->tip() == &tips::all().front(), "the first tip is shown");
  shot("window");

  // ---- every tip to its end
  for (const tips::Tip& t : tips::all()) {
    if (!only.empty() && only != t.id) continue;
    tips::pick(win, t.id);
    bool lit = false;
    uint32_t want = 0, seen = 0;
    for (auto& c : t.caps) want |= c.mod;
    int n = 0;
    for (int i = 0; i < 30 * 30 && S->rounds() == 0; ++i) {
      settle(1 / 30.0);
      seen |= S->held();
      lit |= S->pressing() || S->anyKey();
      if (film == t.id && i % 2 == 0) { char nm[80]; std::snprintf(nm, sizeof nm, "film-%s-%03d", t.id, n++); shot(nm); }
      if (S->ending()) shot(std::string("tip-") + t.id);
    }
    check(S->rounds() > 0 && S->proved(), std::string(t.id) + ": " + t.title);
    check(lit && (seen & want) == want, std::string(t.id) + ": its keys light up");
    // the second round starts from the same song
    for (int i = 0; i < 30 * 30 && S->rounds() == 1; ++i) settle(1 / 30.0);
    check(S->rounds() == 2 && S->proved(), std::string(t.id) + ": and once more, from the start");
  }

  // ---- the window: the arrow keys, Escape; the open song was never touched
  tips::pick(win, tips::all().front().id);
  auto key = [&](Key k) { KeyEvent e; e.key = k; app.key(e); settle(0.1); };
  key(Key::Down);
  check(S->tip() == &tips::all()[1], "Down: the next tip");
  key(Key::Up);
  check(S->tip() == &tips::all()[0], "Up: the one before");
  key(Key::Escape);
  settle(0.3);
  check(app.ui().layers().empty() || !View::alive(win), "Escape closes it");
  check(A->song()->history().undoSteps().size() == steps && A->mixer()->hidden(), "the open song was not touched");
  app.frame().cmds.run("help.tips");
  settle(0.4);
  bool again = false;
  for (View* l : app.ui().layers()) again |= l->winId == "help.tips";
  check(again, "the command opens it too");
  app.frame().prefs.set("look.theme", frame::Json(std::string("light")));
  settle(0.6);
  shot("window-light");
  std::printf(gFails ? "FAIL: %d failed\n" : "all checks passed\n", gFails);
  return gFails ? 1 : 0;
}
