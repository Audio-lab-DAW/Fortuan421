// Fortuan Native: the Browser's Stash tab in the whole app: clips dragged out of the song into it and back onto a track, heard,
// renamed, put back where they were, saved with the song. Pictures at retina size.
//   fortuan_native_stash_test --out DIR [--theme NAME]     (exit 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "arrange/stash_page.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using Tab = dev::BrowserDrawer::Tab;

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
    app->devicesDock()->setBrowserWide(true);  // the wide drawer, where the views are; beside the song: browser_test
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
  dev::BrowserDrawer* B() { return app->devicesDock()->browser(); }
  ui::StashPage* page() { return app->stashPage(); }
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
  // the middle of a clip of the song, in its body
  SkPoint clip(const std::string& id) {
    int t = 0, c = 0;
    if (!song()->findClip(id, t, c)) return {0, 0};
    const SkRect r = arr()->timeline()->clipRect(t, c), w = arr()->timeline()->winRect();
    return {w.left() + r.left() + std::min(30.f, r.width() / 2), w.top() + r.top() + 8};
  }
  SkPoint spot(int track, double beat) {
    const SkRect w = arr()->timeline()->winRect();
    const auto& V = arr()->view();
    return {w.left() + (float)((beat - V.x0) * V.ppb), w.top() + arr()->rowTop(track) - V.y0 + 12};
  }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "stash-out", theme;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
  }
  fs::create_directories(out);
  App a(out, theme);
  auto* A = a.arr();
  song::Song* S = a.song();
  auto* B = a.B();
  auto steps = [&] { return S->history().undoSteps().size(); };

  // ---- a song to work with: an instrument track with two clips, an audio track
  int inst = -1;
  for (size_t i = 0; i < S->tracks.size() && inst < 0; ++i) if (S->tracks[i].kind == "midi" || S->tracks[i].kind == "inst") inst = (int)i;
  std::vector<float> L(44100 * 2), R;
  for (size_t i = 0; i < L.size(); ++i) L[i] = 0.3f * (float)std::sin(i * 0.05) * (1 - (float)(i % 11025) / 11025);
  std::string err;
  const std::string buf = S->addAudio(L, R, 44100, err);
  int aud = -1;
  const std::string sound = S->addAudioTrack((int)S->tracks.size() - 1, "Drums", buf, 0, "Loop", "Add audio", &aud);
  const std::string notes = S->addMidiClip(inst, 16, 8);
  std::string second = S->addMidiClip(inst, 32, 4);
  auto name = [&](const std::string& id, const char* n) { S->editClip(id, "Rename clip", [&](fm::Value& c) { c = fm::objWith(c, fm::key("name"), fm::Value::str(n)); return true; }); };
  name(notes, "Bass line");
  name(second, "Fill");
  std::vector<pr::Note> line(8);
  for (int i = 0; i < 8; ++i) { line[(size_t)i].s = i; line[(size_t)i].l = 0.8f; line[(size_t)i].p = 40 + i * 2 % 7; }
  S->setClipNotes(notes, line, false);
  A->edited(true);
  A->view().ppb = 14;
  A->viewChanged();
  a.settle(0.4);
  check(inst >= 0 && aud >= 0 && !sound.empty() && !notes.empty() && !second.empty(), "the song has clips of notes and of sound");

  // ---- the tab
  check(B->hasFiles() && a.page() && B->stashTab() && !B->stashTab()->hidden(), "the Browser has a Stash tab");
  check(!A->findControl("view.dock"), "there is no loop dock button");
  a.app->frame().cmds.run("view.stash");
  a.settle(0.6);
  check(a.app->devicesDock()->browserOpen() && B->tab() == Tab::Stash && a.page()->ids().empty(), "view.stash opens it; it is empty");
  a.png("empty.png");

  // ---- into the Stash
  size_t n = steps();
  a.drag(a.clip(notes), mid(a.page()->winRect()), 0, "drag-in.png", [&] {
    int t, c;
    check(S->findClip(notes, t, c) && S->tracks[(size_t)t].clips[(size_t)c].start == 16, "over the Stash the clip waits at home");
  });
  int t, c;
  check(!S->findClip(notes, t, c) && S->shelf.size() == 1 && a.page()->ids().size() == 1, "a clip dragged in leaves the song and is in the Stash");
  check(steps() == n + 1, "one undo step (" + std::to_string(steps() - n) + ")");
  std::string id = S->shelf.empty() ? "" : S->shelf[0].id;
  std::printf("     %s\n", a.page()->line(id).c_str());
  check(a.page()->line(id).find("2 bars") == 0 && a.page()->line(id).find("bar 5") != std::string::npos, "its line: length, track and bar");
  a.undo();
  check(S->findClip(notes, t, c) && S->shelf.empty() && a.page()->ids().empty(), "undo: back in the song, the Stash is empty");
  a.redo();
  check(!S->findClip(notes, t, c) && S->shelf.size() == 1 && a.page()->ids().size() == 1, "redo: in the Stash again");
  a.drag(a.clip(second), mid(a.page()->winRect()), kShift);
  auto fill = [&] { std::vector<std::string> v; for (auto& k : S->tracks[(size_t)inst].clips) if (k.name == "Fill" && k.start == 32) v.push_back(k.id); return v; };
  check(fill().size() == 1 && S->tracks[(size_t)inst].clips.size() == 1 && S->shelf.size() == 2, "Shift: a copy goes, the clip stays");
  if (!fill().empty()) second = fill()[0];
  B->showTab(Tab::Files);
  a.settle(0.3);
  a.drag(a.clip(sound), mid(B->stashTab()->winRect()));
  check(B->tab() == Tab::Stash && S->shelf.size() == 3 && !S->findClip(sound, t, c), "dropped on the tab: the Browser shows the Stash and has the clip");
  a.png("three.png");
  {  // the Browser's views
    dev::BrowserDrawer* B = a.app->devicesDock()->browser();
    const std::string id = a.page()->ids()[0];
    const float w = a.page()->tileRect(id).width();
    B->setView(dev::BrowseView::List);
    a.settle();
    check(a.page()->tileRect(id).width() < w && a.page()->tileRect(id).height() < 26, "as a List: a line for each clip");
    a.png("list.png");
    B->setView(dev::BrowseView::Pictures);
    dev::BrowseLook l = B->look();
    l.size = 200;
    B->change(l);
    a.settle();
    check(a.page()->tileRect(id).width() > w * 1.4f, "as Pictures: as large as the slider says");
    a.png("large.png");
    B->setView(dev::BrowseView::Overview);
    a.settle();
    check(std::fabs(a.page()->tileRect(id).width() - w) < 1, "and as they were");
  }

  // ---- heard
  auto idOf = [&](const std::string& name) { for (auto& p : S->shelf) if (p.clip.name == name) return p.id; return std::string(); };
  id = idOf("Bass line");
  a.click(mid(a.page()->tileRect(id)));
  check(a.page()->listening() == id && a.page()->selected() == id, "a click plays it");
  a.settle(0.5);
  a.png("listening.png");
  a.click(mid(a.page()->tileRect(id)));
  check(a.page()->listening().empty(), "another click stops it");
  const int played = A->engine().previewsPlayed;
  a.click(mid(a.page()->tileRect(idOf("Loop"))));
  check(A->engine().previewsPlayed == played + 1, "a sound goes through the preview voice");
  a.settle(2.5);
  check(a.page()->listening().empty(), "it ends by itself");
  a.settle(0.5);
  const int d0 = a.drawn;
  a.settle(1);
  check(a.drawn - d0 <= 2, "nothing is drawn while nothing sounds (" + std::to_string(a.drawn - d0) + ")");

  // ---- out of the Stash
  n = steps();
  a.drag(mid(a.page()->tileRect(id)), a.spot(inst, 40), 0, "drag-out.png");
  bool there = false;
  for (auto& k : S->tracks[(size_t)inst].clips) there |= k.name == "Bass line" && std::fabs(k.start - 40) < 4.01 && k.notes.size() == 8;
  check(there && S->shelf.size() == 2 && steps() == n + 1, "dragged onto a track: in the song with its notes, out of the Stash, one undo step");
  a.undo();
  check(S->shelf.size() == 3, "undo puts it back");
  const size_t before = S->tracks[(size_t)inst].clips.size();
  a.drag(mid(a.page()->tileRect(id)), a.spot(inst, 48), kShift);
  check(S->shelf.size() == 3 && S->tracks[(size_t)inst].clips.size() == before + 1, "Shift: a copy stays in the Stash");
  a.undo();
  a.drag(mid(a.page()->tileRect(id)), a.spot(aud, 8));
  check(S->shelf.size() == 3 && S->tracks[(size_t)aud].clips.empty(), "a clip of notes does not land on an audio track");

  // ---- its menu
  a.click(mid(a.page()->tileRect(id)), 1);
  a.png("menu.png");
  ui::View* back = a.find("Put back where it was");
  check(back && a.find("Rename\xE2\x80\xA6") && a.find("Delete") && a.find("Listen") && a.find("Put at the playhead"), "right-click: Listen, Put at the playhead, Put back, Rename, Delete");
  if (back) a.click(mid(back->winRect()));
  there = false;
  for (auto& k : S->tracks[(size_t)inst].clips) there |= k.name == "Bass line" && k.start == 16;
  check(there && S->shelf.size() == 2, "Put back where it was: at bar 5 of its own track");
  check(S->renameStashed(idOf("Loop"), "Break"), "a stashed clip can be renamed");
  A->edited(false);
  a.settle(0.2);
  a.page()->setQuery("brea");
  a.settle(0.2);
  check(a.page()->ids() == std::vector<std::string>{idOf("Break")}, "the search finds it by its new name");
  a.page()->setQuery("");
  a.settle(0.2);

  // ---- keys, commands
  a.page()->focus();
  a.page()->select(idOf("Fill"));
  a.key(Key::Delete);
  check(S->shelf.size() == 1 && S->findClip(second, t, c), "Delete takes it out of the Stash, not a clip of the song");
  a.undo();
  a.app->devicesDock()->closeBrowser();
  a.settle(0.4);
  A->select({second}, false);
  a.app->frame().cmds.run("clip.stash");
  a.settle(0.3);
  check(S->shelf.size() == 3 && !S->findClip(second, t, c), "the command Stash works with the Browser shut");
  a.undo();
  const ui::BarControl* key = A->findControl("top.samples");
  check(key && key->view, "the Browser button is there");
  if (key && key->view) {
    a.drag(a.clip(second), mid(key->view->winRect()), 0, "", [&] {
      a.settle(0.5);
      const SkPoint p = mid(key->view->winRect());
      for (int i = 0; i < 3; ++i) a.ev(PointerEvent::Move, {p.x() - i, p.y()});
      check(a.app->devicesDock()->browserOpen() && B->tab() == Tab::Stash, "held over the Browser button: it opens on the Stash");
    });
    check(S->shelf.size() == 3 && !S->findClip(second, t, c), "let go on the button: the clip is in the Stash");
  }
  if (S->findClip(second, t, c) || true) a.undo();
  if (S->findClip(second, t, c)) {
    S->lockClips({second}, true);
    check(a.app->stashClips({second}, false) == 0 && S->findClip(second, t, c), "a locked clip stays in the song");
    S->lockClips({second}, false);
  }

  // ---- above the first track nothing is parked
  const size_t shelf = S->shelf.size();
  a.drag(a.clip(second), {a.clip(second).x(), A->timeline()->winRect().top() + 1});
  check(S->shelf.size() == shelf, "a clip dragged above the first track is not parked");

  // ---- saved with the song
  const std::string file = out + "/stash.421";
  check(S->save(file, err), "the song is saved " + err);
  check(a.app->openSong(file), "and opened again");
  a.settle(0.4);
  S = a.song();
  check(S->shelf.size() == shelf && S->stashHome(idOf("Break")), "the Stash is in it, with the places its clips came from");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
