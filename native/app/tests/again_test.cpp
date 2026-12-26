// Fortuan Native: press again to close (Ilja, 26 Dec 2026). The button, the key or the menu entry that opened a window closes it
// the second time: the assistant, Settings, Capture, the note editor, the Browser, and then every command that opens one.
//   fortuan_native_again_test --out DIR
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "arrange/bar_parts.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "devices/dock.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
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
  double now = 0;
  int W = 1440, H = 900;
  Rig(const std::string& o) {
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
};

std::string nameOf(View* l) {
  if (!l->describe().empty()) return l->describe();
  if (!l->winId.empty()) return l->winId;
  for (auto& k : l->children()) { const std::string n = nameOf(k.get()); if (!n.empty()) return n; }
  return "";
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "again-out";
  for (int i = 1; i + 1 < argc; i += 2) if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  out = fs::absolute(out).string();
  fs::create_directories(out);
  Rig r(out);
  r.app->newSong("beat");
  r.settle(0.4);
  r.closeAll();
  ui::Window& W = r.win();
  ui::ArrangeScreen* A = r.app->arrangement();
  frame::Registry& R = r.app->frame().cmds;
  auto count = [&](const std::string& n) { int k = 0; for (View* l : W.layers()) k += nameOf(l) == n; return k; };
  auto mid = [](const View* v) { return SkPoint{v->winRect().centerX(), v->winRect().centerY()}; };

  {  // the assistant (what Ilja asked for)
    ui::AskButton* b = A->askButton();
    const SkPoint p{b->winRect().left() + 12, b->winRect().centerY()};
    r.click(p);
    check(count("assistant") == 1 && b->onFn(), "the assistant button opens the assistant and is lit");
    r.click(p);
    check(count("assistant") == 0 && !b->onFn(), "a second press closes it, the light goes");
    r.click(p);
    R.run("help.assistant");
    check(count("assistant") == 1, "the command by itself (palette, the assistant's own skills) never closes it");
    A->toggleMixer();
    r.settle(0.4);
    View* w = nullptr;
    for (View* l : W.layers()) if (nameOf(l) == "assistant") w = l;
    check(w && W.behindOver(w), "the Mixer opens in front of it");
    r.click(p);
    check(w && W.hasLayer(w) && !W.behindOver(w), "behind the Mixer the button brings it to the front first");
    r.click(p);
    check(count("assistant") == 0, "then it closes it");
    A->toggleMixer();
    r.settle(0.4);
  }
  {  // Settings: a dialog that dims its button
    const auto bar = [&](const std::string& tip) {
      View* hit = nullptr;
      std::function<void(View*)> go = [&](View* v) { if (v->hidden()) return; if (!hit && v->tip.rfind(tip, 0) == 0) hit = v; for (auto& k : v->children()) go(k.get()); };
      go(W.root());
      return hit;
    };
    View* s = bar("Settings. Right-click");
    r.click(mid(s));
    check(W.dialogOpen(), "the Settings button opens Settings");
    const View* box = W.topLayer();
    const SkRect q = box->winRect();
    r.click({q.left() - 40, q.centerY()});
    check(W.dialogOpen(), "a press on another place beside it leaves it open");
    r.click(mid(s));
    check(!W.dialogOpen(), "the Settings button again closes it");
    View* cap = bar("Capture: ");
    r.click(mid(cap));
    const bool open = count("Capture") == 1;
    r.click(mid(cap));
    check(open && !count("Capture"), "Capture: opens and closes");
    if (View* tm = bar("Time Machine: ")) {
      const size_t was = W.layers().size();
      r.click(mid(tm));
      const size_t one = W.layers().size();
      r.click(mid(tm));
      check(one == was + 1 && W.layers().size() == was, "Time Machine: opens and closes");
    } else check(false, "there is a Time Machine button");
  }
  {  // a command without a window, pressed again and again: the window of an earlier command is not its own
    R.tap("capture.window");
    r.settle(0.2);
    for (int k = 0; k < 3; ++k) { R.tap("view.zoomIn"); r.settle(0.1); }
    check(count("Capture") == 1, "three times Zoom in leaves the Capture window open");
    R.tap("capture.window");
    r.settle(0.2);
    check(!count("Capture"), "Capture itself still closes it");
  }
  {  // a key that is held
    const frame::CommandDef* c = R.find("app.settings");
    KeyEvent e;
    e.down = true;
    e.key = c->key;
    e.mods = c->mods;
    r.app->key(e);
    e.repeat = true;
    for (int i = 0; i < 5; ++i) { r.app->key(e); r.settle(0.04); }
    check(count("settings") == 1, "a held key opens Settings once and does not flicker");
    e.repeat = false;
    r.app->key(e);
    r.settle(0.1);
    check(count("settings") == 0, "the key once more closes it");
    R.tap("view.settings");
    R.tap("app.settings");
    r.settle(0.1);
    check(count("settings") == 0, "a second name of the same command closes it, too");
  }
  {  // questions
    R.tap("transport.goToBar");
    R.tap("transport.goToBar");
    check(!W.dialogOpen(), "a small window that asks for a text closes, too");
    R.tap("edit.undo");
    R.tap("edit.undo");
    check(W.byOf(W.layers().empty() ? nullptr : W.layers().back()).empty(), "a notice belongs to no command: Undo stays Undo");
    r.closeAll();
  }
  {  // the note editor and the Browser
    std::string clip, other;
    for (int t = 0; t < (int)A->song()->tracks.size() && clip.empty(); ++t) {
      clip = A->song()->addMidiClip(t, 32, 4);
      if (!clip.empty()) other = A->song()->addMidiClip(t, 40, 4);
    }
    A->edited(true);
    A->select({clip}, false);
    R.tap("view.pianoRoll");
    r.settle(0.3);
    const bool open = A->pianoRoll()->isOpen();
    if (!other.empty()) {
      A->select({other}, false);
      R.tap("view.pianoRoll");
      check(A->pianoRoll()->isOpen() && A->pianoRoll()->clipId == other, "with another clip selected the note editor shows that one");
    }
    R.tap("view.pianoRoll");
    r.settle(0.3);
    check(!clip.empty() && !other.empty() && open && !A->pianoRoll()->isOpen(), "the note editor's command opens and closes it");
    dev::DevicesDock* D = r.app->devicesDock();
    R.tap("view.effectsBrowser");
    r.settle(0.3);
    const bool b1 = D->browserOpen();
    R.tap("view.instrumentBrowser");
    r.settle(0.3);
    const bool b2 = D->browserOpen();
    R.tap("view.instrumentBrowser");
    r.settle(0.3);
    check(b1 && b2 && !D->browserOpen(), "the Browser: its other tab first, then it closes");
  }
  // every command that opens a window: a second time nothing of it is left, and it never stands there twice
  std::vector<std::string> ids;
  for (auto& c : R.all()) ids.push_back(c.id);
  int windows = 0;
  for (const std::string& id : ids) {
    if (id == "app.quit" || id.rfind("song.close", 0) == 0 || id.rfind("file.quick", 0) == 0 || id == "ctl.learn" || id == "help.tutorial" || id.rfind("lm.", 0) == 0 || id.rfind("help.benchmark", 0) == 0) continue;  // (a benchmark opens its songs, and Save would write over them)
    r.closeAll();
    const std::vector<View*> before = W.layers();
    R.tap(id);
    r.settle(0.1);
    View* l = nullptr;
    for (View* v : W.layers()) if (v->movable && !W.isNotice(v) && std::find(before.begin(), before.end(), v) == before.end()) l = v;
    if (!l) continue;
    const std::string n = nameOf(l);
    const bool question = l->question && !(W.focused() && W.focused()->typing());  // yes or no
    const std::string about = R.about();
    ++windows;
    R.tap(id);
    r.settle(0.1);
    if (R.about() != about) continue;  // it selected something else: the window is about that now
    const int left = count(n);
    if (question ? left != 1 : left != 0) check(false, id + ": \"" + n + "\" stands there " + std::to_string(left) + " times after a second press");
  }
  check(windows >= 60, std::to_string(windows) + " commands open a window and close it again");
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
