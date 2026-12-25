// Fortuan Native: the set list in the whole app (docs/native-ui/set-list.md): the window, the next song made ready beside the one that
// plays, the change on the bar, songs that need a short stop, the commands. On the test clock, with pictures at retina size.
//   fortuan_native_set_list_test --out DIR [--theme NAME]     (exit 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/live_row.h"
#include "core/app_core.h"
#include "core/set_list.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/live_play.h"
#include "song/song.h"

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
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int drawn = 0;
  const int W = 1500, H = 1000;
  App(const std::string& o, const std::string& theme) : out(o) {
    host.dir = o + "/state";
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 0, false);
    if (!theme.empty()) app->frame().prefs.set("look.theme", frame::Json(theme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->newSong(""), "a new song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++drawn;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  ui::ArrangeScreen* arr() { return app->arrangement(); }
  void ev(PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) {
    app->pointer({k, p.x(), p.y(), button, clicks, mods});
    settle(0.05);
  }
  void click(SkPoint p, int button = 0, int times = 1) {
    ev(PointerEvent::Move, p);
    for (int k = 1; k <= times; ++k) { ev(PointerEvent::Down, p, button, k); ev(PointerEvent::Up, p, button, k); }
    settle(0.2);
  }
  void drag(SkPoint a, SkPoint b, uint32_t mods = 0, const std::string& pic = "", const std::function<void()>& held = nullptr) {
    ev(PointerEvent::Move, a, 0, 1, mods);
    ev(PointerEvent::Down, a, 0, 1, mods);
    for (int i = 1; i <= 12; ++i) ev(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 12, a.y() + (b.y() - a.y()) * i / 12}, 0, 1, mods);
    ev(PointerEvent::Move, {b.x() + 1, b.y()}, 0, 1, mods);
    if (held) held();
    if (!pic.empty()) png(pic);
    ev(PointerEvent::Up, {b.x() + 1, b.y()}, 0, 1, mods);
    settle(0.3);
  }
  void key(Key k, uint32_t mods = 0) { app->key({true, false, k, mods}); app->key({false, false, k, mods}); settle(0.2); }
  ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  ui::View* find(const std::string& label) {
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = in(L[i], label)) return r;
    return nullptr;
  }
  void undo() { app->frame().cmds.run("edit.undo"); settle(0.2); }
  void redo() { app->frame().cmds.run("edit.redo"); settle(0.2); }
  void run(const std::string& id) { app->frame().cmds.run(id); settle(0.4); }
  song::LivePlay& live() { return arr()->livePlay(); }
  ui::LiveRow* row() { return arr()->liveRow(); }
  SetList& set() { return app->setList(); }
  // a song is read on its own thread: frames until it is there
  void ready() { for (int i = 0; i < 400 && (i < 2 || set().busy()); ++i) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } settle(0.2); }
  // playing, until `is` or so many seconds of the song have gone by
  bool until(const std::function<bool()>& is, double most) { for (double t = 0; t < most && !is(); t += 1 / 60.0) frame(); return is(); }
  bool said(const std::string& what) { return find(what) != nullptr; }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "set-list-out", theme;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/songs");
  App a(out, theme);
  auto* A = a.arr();
  auto& L = a.live();
  SetList& set = a.set();

  // ---- three songs with parts, as files
  struct Make { const char* name; double bpm; std::vector<const char*> parts; };
  const Make songs[] = {{"Night Drive", 124, {"Intro", "Verse", "Drop", "Outro"}},
                        {"Paper Moon", 96, {"Start", "Chorus"}},
                        {"Third Rail", 140, {"Build", "Peak", "Break", "Peak 2", "Way out", "End", "Encore"}}};
  std::vector<std::string> files;
  for (const Make& m : songs) {
    if (!files.empty()) check(a.app->newSong(""), "another new song");
    a.settle(0.3);
    song::Song* S = a.song();
    int t = -1;
    for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[(size_t)i].kind == "midi" || S->tracks[(size_t)i].kind == "inst") { t = i; break; }
    if (t < 0) { check(false, "an instrument track"); return 1; }
    for (int k = 0; k < (int)m.parts.size(); ++k) {
      const std::string id = S->addMidiClip(t, k * 16, 16);
      std::vector<pr::Note> line(8);
      for (int i = 0; i < 8; ++i) { line[(size_t)i].s = i * 2; line[(size_t)i].l = 1.5f; line[(size_t)i].p = 40 + (i * 3 + k * 2) % 12; }
      S->setClipNotes(id, line, false);
      S->addSection(m.parts[(size_t)k], k * 16, 16);
    }
    S->bpm = m.bpm;
    S->nameParts();
    A->edited(true);
    std::string err;
    files.push_back(out + "/songs/" + m.name + ".421");
    check(S->save(files.back(), err), std::string("saved: ") + m.name + " " + err);
  }
  auto idOf = [&](int i, int p) { return set.songs()[(size_t)i].parts[(size_t)p].id; };

  // ---- the window
  check(a.app->openSong(files[0]), "the first song is open");
  a.settle(0.3);
  a.run("set.list");
  check(a.find("set list") != nullptr, "the command opens the window");
  a.png("empty.png");
  a.run("set.addSong");
  check(set.songs().size() == 1 && set.now() == 0, "Add this song: it is in the set, and it is the one on screen");
  set.add({files[1], files[2]});
  a.ready();
  check(set.songs().size() == 3 && set.songs()[1].name == "Paper Moon" && set.songs()[1].parts.size() == 2 && set.songs()[2].parts.size() == 7, "two more: their names and parts are read");
  check(std::fabs(set.songs()[1].bpm - 96) < 0.01, "and their tempo");
  check(set.next() == 1 && a.row()->nextRect().isEmpty(), "Live is off: the row shows no next song");
  a.png("three.png");
  const int still = a.drawn;
  a.settle(1);
  check(a.drawn - still <= 2, "standing still it draws nothing (" + std::to_string(a.drawn - still) + " frames in a second)");
  check(fs::exists(out + "/state/set-list.json"), "the set is kept in the settings folder");

  // ---- Live: the next one is made ready beside the one that plays
  const int tabs = a.app->tabCount();
  a.run("live.on");
  L.launch(idOf(0, 0), 0);
  a.until([&] { return set.look(1) == SetList::Look::Loading; }, 3);
  a.ready();
  check(A->playing() && set.look(1) == SetList::Look::Ready, "while the first song plays, the next is ready: " + set.words(1));
  check(a.song()->path == files[0], "the screen stays with the one that plays");
  check(A->liveNext.name == "Paper Moon" && !a.row()->nextRect().isEmpty(), "the row of parts has a button for it");
  a.png("ready.png");
  const SkRect w = a.row()->winRect(), nr = a.row()->nextRect();
  a.click({w.left() + nr.centerX(), w.top() + nr.centerY()});
  check(L.songWaits() && set.look(1) == SetList::Look::Waits, "a click on it: it waits: " + set.words(1));
  a.png("waits.png");
  a.click({w.left() + nr.centerX(), w.top() + nr.centerY()});
  check(!L.songWaits() && set.look(1) != SetList::Look::Waits, "again: it does not");
  a.settle(2.4);
  check(a.song()->path == files[0] && A->playing(), "the first song goes on");
  a.ready();
  a.run("set.next");
  check(L.songWaits(), "Next song: it waits");
  bool stood = false;
  const bool over = a.until([&] { stood |= !A->playing(); return a.song()->path == files[1]; }, 5);
  check(over && !stood, "on the bar the screen has the second song, and the song never stood");
  check(L.on() && L.part() == idOf(1, 0) && set.now() == 1 && std::fabs(a.song()->bpm - 96) < 0.01, "Live goes on in its first part, at its tempo");
  a.settle(0.5);
  check(A->playing() && A->beatNow() >= 0 && A->beatNow() < 16, "the playhead is in that part: beat " + std::to_string(A->beatNow()));
  a.png("second.png");
  a.run("edit.undo");
  check(a.song()->path == files[1], "undo stays in this song");

  // ---- a part of a coming song, and back
  set.play(2, idOf(2, 1));
  a.until([&] { return a.song()->path == files[2]; }, 6);
  a.ready();
  a.until([&] { return a.song()->path == files[2]; }, 6);
  check(a.song()->path == files[2] && L.part() == idOf(2, 1) && A->playing(), "a click on a part of the third song: it starts with that one");
  a.settle(2.2);
  a.run("set.prev");
  a.ready();
  a.until([&] { return a.song()->path == files[1]; }, 6);
  check(a.song()->path == files[1] && A->playing(), "Song before: back in the second");
  check(a.app->tabCount() <= tabs + 1, "songs the set opened do not pile up in tabs (" + std::to_string(a.app->tabCount()) + ")");

  // ---- a part of the playing song, chosen while the song waits
  a.settle(2.2);
  a.ready();
  a.run("set.next");
  check(L.songWaits(), "the third song waits");
  L.launch(idOf(1, 1), A->beatNow());
  a.settle(0.1);
  check(!L.songWaits() && L.waiting() == idOf(1, 1), "a part of this song instead: the song does not change");
  a.settle(3);
  check(a.song()->path == files[1] && L.part() == idOf(1, 1), "that part has taken over");

  // ---- the song goes on by itself
  set.setOnward(1, true);
  a.settle(0.1);
  a.ready();
  a.png("onward.png");
  stood = false;
  check(a.until([&] { stood |= !A->playing(); return a.song()->path == files[2]; }, 24) && !stood, "Goes on by itself: at the end of its last part the next song follows");
  check(L.part() == idOf(2, 0), "from its first part");

  // ---- songs that can't stand side by side: a short stop
  A->stop();
  a.settle(0.2);
  song::setSimNext("shares");
  set.play(0);
  a.settle(2);
  a.until([&] { return set.look(1) == SetList::Look::Break; }, 3);
  a.ready();
  check(a.song()->path == files[0] && set.look(1) == SetList::Look::Break, "the same plug-ins in both: " + set.words(1));
  a.png("break.png");
  a.run("set.next");
  check(a.until([&] { return a.song()->path == files[1]; }, 6), "the next song comes all the same");
  a.settle(0.3);
  check(A->playing() && L.on() && L.part() == idOf(1, 0), "and plays, Live is on");
  song::setSimNext("");

  // ---- the list itself
  A->stop();
  a.settle(0.3);
  set.move(2, 0);
  check(set.songs()[0].name == "Third Rail" && set.now() == 2, "dragged to the front; the song on screen is still the one that is marked");
  set.startWith(0, idOf(0, 3));
  check(set.songs()[0].from == idOf(0, 3), "a song can start with another part");
  a.settle(0.2);
  a.png("moved.png");
  set.newSet("Encore night");
  check(set.names().size() == 2 && set.songs().empty(), "a second set, empty");
  set.pickSet(0);
  check(set.songs().size() == 3, "the first is as it was");
  a.ready();
  fs::rename(files[2], files[2] + ".away");
  set.play(0);
  a.settle(0.3);
  a.ready();
  check(set.look(0) == SetList::Look::Missing && a.song()->path == files[1], "a file that is gone: said, nothing else happens: " + set.words(0));
  a.png("missing.png");
  fs::rename(files[2] + ".away", files[2]);
  set.remove(0);
  check(set.songs().size() == 2 && fs::exists(files[2]), "taken out of the set: the song's file stays");
  a.run("set.list");
  check(a.find("set list") == nullptr, "the command shuts the window");

  // ---- the next start of the app
  {
    App b(out, theme);
    check(b.set().songs().size() == 2 && b.set().names().size() == 2 && b.set().songs()[0].name == "Night Drive", "after a new start the sets are there");
    b.ready();
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
