// Fortuan Native (task NGP5): the Workshop's Commands tab: own keys (the clash loser gives its key up and gets it back),
// My toolbar in the top bar, macros (registered, run as one undo step, renamed, deleted), the commands file.
//   fortuan_native_workshop_test --out DIR      (exit 0 = every check passed)
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pf421.h"
#include "platform/fontmgr.h"
#include "song/song.h"
#include "workshop/workshop.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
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
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
std::unique_ptr<song::Song> testSong() {
  fm::Value v;
  std::string err;
  fm::json::read(R"({"bpm":120,"tracks":[{"id":"ta","name":"Keys","kind":"inst","vol":0.8,"clips":[{"id":"c1","name":"A","start":0,"len":4,"notes":[{"p":60,"s":0,"l":1,"v":1}]}]},
    {"id":"tb","name":"Bass","kind":"inst","vol":0.8,"clips":[]}]})", v, err, fm::pf::fileJson());
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "Workshop test");
  return s;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "workshop-out";
  for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    if (!surf->peekPixels(&pm)) return;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto& R = app->frame().cmds;
  auto press = [&](Key k, uint32_t m) { KeyEvent e; e.key = k; e.mods = m; return app->key(e); };

  // keys: parse and print
  Key k;
  uint32_t m;
  check(workshop::parseKey("shift+t", k, m) && k == Key::T && m == kShift && workshop::keyText(k, m) == "Shift+T", "parse Shift+T");
  check(workshop::parseKey("Cmd + Alt + 7", k, m) && k == Key::Num7 && m == (kPrimary | kAlt) && workshop::keyText(k, m) == "Mod+Alt+7", "parse Cmd + Alt + 7 as Mod+Alt+7");
  check(!workshop::parseKey("Shift+Escape", k, m) && !workshop::parseKey("Shift", k, m) && !workshop::parseKey("Q+W", k, m), "not keys: Escape, a modifier alone, two keys");

  check(R.find("view.commandsTab") != nullptr, "view.commandsTab is registered");
  ui::ArrangeScreen* A = app->arrangement();
  A->openSong(testSong());
  app->showArrangement(true);
  settle(0.4);
  song::Song* S = A->song();

  // an own key in place of the first one: it runs from the keyboard
  check(R.find("clip.duplicate") && R.find("clip.duplicate")->key == Key::D && R.find("clip.duplicate")->mods == kPrimary, "clip.duplicate starts with Mod+D");
  std::string why, lost;
  check(workshop::setKey("clip.duplicate", "Mod+Alt+D", &why, &lost), "own key Mod+Alt+D for Duplicate");
  check(R.find("clip.duplicate")->key == Key::D && R.find("clip.duplicate")->mods == (kPrimary | kAlt), "the registry has the key");
  A->select({"c1"}, false);
  const size_t clips0 = S->tracks[0].clips.size();
  press(Key::D, kPrimary | kAlt);
  settle(0.2);
  check(S->tracks[0].clips.size() == clips0 + 1, "Mod+Alt+D duplicates the selected clip");
  // a clash: the other command loses its key and gets it back when the own key goes
  const frame::CommandDef* taken = nullptr;
  for (auto& c : R.all()) if (c.key != Key::Unknown && c.id != "clip.duplicate" && c.where.empty()) { taken = &c; break; }
  const std::string takenId = taken->id, takenKey = workshop::keyText(taken->key, taken->mods);
  const Key tk = taken->key;
  const uint32_t tm = taken->mods;
  const bool clash = workshop::setKey("clip.duplicate", takenKey, &why, &lost);
  check(clash && !lost.empty(), "a key in use: \"" + lost + "\" loses it (" + takenKey + ")");
  check(R.find(takenId)->key == Key::Unknown && R.conflicts().empty(), "no two commands share the key");
  check(workshop::setKey("clip.duplicate", "", &why) && R.find(takenId)->key == tk && R.find(takenId)->mods == tm && R.find("clip.duplicate")->key == Key::D && R.find("clip.duplicate")->mods == kPrimary,
        "taking the own key away gives " + takenId + " its key back");
  const bool brokenKey = workshop::setKey("clip.duplicate", "Shift+", &why);
  check(!brokenKey && !why.empty(), "a broken key is refused (" + why + ")");
  check(!workshop::setKey("no.such.command", "Shift+K", &why), "an unknown command is refused");

  // My toolbar
  check(A->userBar && A->userBar->hidden(), "My toolbar is hidden while empty");
  workshop::setToolbar("transport.metronome", true);
  workshop::setToolbar("view.follow", true);
  settle(0.2);
  check(!A->userBar->hidden() && A->userBar->children().size() == 2, "My toolbar shows two buttons");
  const bool f0 = A->follow;
  static_cast<ui::Button*>(A->userBar->children()[1].get())->onClick();
  check(A->follow != f0, "a toolbar button runs its command (Follow)");
  workshop::setToolbar("transport.metronome", false);
  settle(0.1);
  check(A->userBar->children().size() == 1, "taken off the toolbar");

  // macros: a chain of edits = one undo step
  const std::string mk = workshop::newMacro("Double and mute");
  check(mk == "double-and-mute" && R.find("macro." + mk), "a new macro is a command (macro." + mk + ")");
  check(workshop::newMacro("Double and mute") == "double-and-mute-2", "the same name gets its own id");
  workshop::deleteMacro("double-and-mute-2");
  check(!R.find("macro.double-and-mute-2"), "a deleted macro leaves the command list");
  workshop::setSteps(mk, {"clip.duplicate", "clip.mute", "macro." + mk});
  check(workshop::macros()[0].steps.size() == 2, "a macro cannot call itself (step kept out)");
  A->select({"c1"}, false);
  const size_t undo0 = S->history().undoSteps().size(), n0 = S->tracks[0].clips.size();
  check(R.run("macro." + mk), "the macro runs");
  settle(0.2);
  check(S->tracks[0].clips.size() == n0 + 1, "it duplicated the clip");
  bool muted = false;
  for (auto& c : S->tracks[0].clips) muted = muted || c.mute;
  check(muted, "and muted a clip");
  check(S->history().undoSteps().size() == undo0 + 1 && S->undoLabel() == "Double and mute", "as one undo step named after the macro (" + S->undoLabel() + ")");
  A->undoRedo(false);
  settle(0.1);
  check(S->tracks[0].clips.size() == n0, "one undo takes the whole macro back");
  workshop::setSteps(mk, {"clip.duplicate", "no.such.command", "clip.mute"});
  A->select({"c1"}, false);
  check(!workshop::runMacro(mk), "a macro stops at a step that does not run");
  workshop::renameMacro(mk, "Copy it");
  check(R.find("macro." + mk)->title == "Copy it", "rename shows in the command list");
  workshop::setKey("macro." + mk, "Mod+Alt+M", &why);
  check(R.find("macro." + mk)->key == Key::M, "a macro can have a key");

  // the commands file
  const std::string file = workshop::fileText();
  check(file.find("\"audiolab\"") != std::string::npos && file.find("macro." + mk) != std::string::npos && file.find("view.follow") != std::string::npos, "the commands file has keys, toolbar and macros");
  const bool broken = workshop::applyFile("{ nope", &why);
  check(!broken, "a broken file changes nothing (" + why + ")");
  check(!workshop::applyFile("{\"audiolab\":\"song\"}", &why), "a file of another kind is refused");
  why.clear();
  const bool good = workshop::applyFile(R"({"audiolab":"commands","version":1,"keys":{"view.follow":"Shift+F9x","transport.home":"Mod+Alt+H"},"toolbar":["transport.home"],"macros":{"go":{"name":"Go","steps":["transport.home","transport.play"]}}})", &why);
  check(good,
        "a good file applies (" + why + ")");
  check(R.find("macro.go") && !R.find("macro." + mk) && R.find("transport.home")->key == Key::H && workshop::toolbar().size() == 1,
        "the file replaced keys, toolbar and macros");
  check(R.conflicts().empty(), "no shortcut conflicts after all this");

  // the window
  R.run("view.commandsTab");
  settle(0.4);
  shot("workshop");
  check(app->ui().topLayer() != nullptr, "the Workshop window opens");
  // settings survive: a fresh app reads them
  app->frame().prefs.save();
  app.reset();
  app = std::make_unique<AppCore>(host, 0, false);
  check(app->frame().cmds.find("macro.go") && app->frame().cmds.find("transport.home")->key == Key::H, "a new start has the macro and the own key");

  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, secs);
  return gFails ? 1 : 0;
}
