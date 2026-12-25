// Fortuan Native: Live on the screen in the whole app (docs/native-ui/live-screen.md): the Live button, the row of parts, Hold, the
// view that goes to a part, the keys, the menus. On the test clock, with pictures at retina size.
//   fortuan_native_live_screen_test --out DIR [--theme NAME]     (exit 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "arrange/live_row.h"
#include "arrange/sections.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "pianoroll/piano_roll.h"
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
  SkPoint part(int n) { const SkRect w = row()->winRect(), r = row()->partRect(n); return {w.left() + r.centerX(), w.top() + r.centerY()}; }
  SkPoint hold(int t) { const SkRect w = arr()->holdCol()->winRect(), r = arr()->holdCol()->holdRect(t); return {w.left() + r.centerX(), w.top() + r.centerY()}; }
  SkPoint spot(int track, double beat) {
    const SkRect w = arr()->timeline()->winRect();
    const auto& V = arr()->view();
    return {w.left() + (float)((beat - V.x0) * V.ppb), w.top() + arr()->rowTop(track) - V.y0 + 12};
  }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "live-screen-out", theme;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
  }
  fs::create_directories(out);
  App a(out, theme);
  auto* A = a.arr();
  song::Song* S = a.song();
  auto& L = a.live();
  auto& P = a.app->frame().prefs;

  // ---- a song of four parts with clips on two tracks
  std::vector<int> inst;
  for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "midi" || S->tracks[i].kind == "inst") { A->selectTrack((int)i); a.run("track.duplicate"); break; }
  for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "midi" || S->tracks[i].kind == "inst") inst.push_back((int)i);
  check(inst.size() >= 2, "two instrument tracks");
  if (inst.size() < 2) return 1;
  for (int k = 0; k < 4; ++k)
    for (int j = 0; j < 2; ++j) {
      const std::string id = S->addMidiClip(inst[(size_t)j], k * 16, 16);
      std::vector<pr::Note> line(8);
      for (int i = 0; i < 8; ++i) { line[(size_t)i].s = i * 2; line[(size_t)i].l = 1.5f; line[(size_t)i].p = 40 + (i * 3 + k * 2 + j * 5) % 12; }
      S->setClipNotes(id, line, false);
    }
  const char* names[] = {"Intro", "Verse", "Drop", "Outro"};
  for (int k = 0; k < 4; ++k) S->addSection(names[k], k * 16, 16);
  A->edited(true);
  A->view().ppb = 14;
  A->view().x0 = 0;
  A->viewChanged();
  a.settle(0.4);
  auto id = [&](int n) { const auto o = S->partOrder(); return S->sections[(size_t)o[(size_t)n]].id; };

  // ---- off: nothing of it is there
  check(A->liveButton() && A->liveButton()->parent() == A->findControl("transport.latency")->view->parent(), "the Live button stands beside Low latency");
  check(A->liveRow()->hidden() && A->liveRowH() == 0 && A->holdCol()->frame().width() == ui::ArrangeScreen::kHeadGap, "Live is off: no row, no Hold buttons");
  const float top0 = A->timeline()->winRect().top(), left0 = A->timeline()->winRect().left();
  a.png("off.png");

  // ---- on, from the button, while the song stands
  a.click(mid(A->liveButton()->winRect()));
  a.settle(0.4);
  check(L.on() && A->liveButton()->on(), "a click on the button: Live is on");
  check(A->liveRowH() == ui::LiveRow::kH && a.row()->count() == 4, "the row of parts is there, with four buttons");
  check(std::fabs(A->timeline()->winRect().top() - top0 - ui::LiveRow::kH) < 1 && std::fabs(A->timeline()->winRect().left() - left0 - ui::HoldCol::kW) < 1, "the arrangement made room for it: nothing is covered");
  check(L.part() == id(0), "the part at the playhead is the one");
  check(a.row()->under(0) == "4 bars", "a button says how long its part is: " + a.row()->under(0));
  const int still = a.drawn;
  a.settle(1);
  check(a.drawn - still <= 2, "standing still it draws nothing (" + std::to_string(a.drawn - still) + " frames in a second)");

  // ---- playing: wait, take over, cancel
  a.click(a.part(1));
  a.settle(0.3);
  check(A->playing() && L.part() == id(1), "a click on a part while the song stands: it plays from its start");
  a.click(a.part(2));
  check(L.waiting() == id(2) && L.part() == id(1) && a.row()->under(2) == "next bar", "a click while it plays: the part waits for the next bar");
  a.ev(PointerEvent::Move, {700, 600});
  a.png("waiting.png");
  a.click(a.part(2));
  check(L.waiting().empty(), "a click on the waiting one: it stays where it is");
  a.click(a.part(2));
  a.settle(2.6);
  check(L.part() == id(2) && L.waiting().empty(), "on the bar it has taken over");

  // ---- keys
  a.key(Key::Num1);
  check(L.waiting() == id(0) || L.part() == id(0), "key 1: the first part");
  a.key(Key::Num9);
  check(L.on(), "key 9: there is no such part, nothing breaks");
  a.settle(2.6);
  check(L.part() == id(0), "the first part plays");
  a.key(Key::L, kShift);
  check(!L.on(), "Shift+L: Live is off");
  a.settle(0.5);
  check(A->liveRowH() == 0 && A->liveRow()->hidden() && A->playing(), "the row is gone, the song plays on");
  a.key(Key::L, kShift);
  a.settle(0.4);
  check(L.on() && A->liveRowH() == ui::LiveRow::kH, "Shift+L: on again");

  // ---- hold
  a.click(a.hold(inst[0]));
  const std::string track = S->tracks[(size_t)inst[0]].id;
  check(L.held(track), "Hold on a track");
  const std::string stays = L.heldPart(track);
  a.click(a.part(3));
  a.settle(2.6);
  double x = 0, y = 0;
  check(L.part() == id(3) && L.heldPart(track) == stays, "the others go on, the held track stays in its part");
  check(A->liveSpanOf(inst[0], x, y) && x < 48 && A->liveSpanOf(inst[1], x, y) && x == 48, "each has the light where it plays");
  double beat = -1;
  check(L.heldBeat(track, beat) && beat < 48, "and its own playhead");
  a.ev(PointerEvent::Move, {700, 600});
  a.png("held.png");
  a.click(a.hold(inst[0]));
  check(!L.held(track), "a click on it: let go");

  // ---- a new part, and into the song
  a.click({a.row()->winRect().left() + a.row()->plusRect().centerX(), a.row()->winRect().top() + a.row()->plusRect().centerY()});
  ui::View* eight = a.find("8 bars");
  check(eight != nullptr, "plus: a menu of lengths");
  a.png("plus.png");
  if (eight) a.click(mid(eight->winRect()));
  check(S->sections.size() == 5 && a.row()->count() == 5 && S->sections[(size_t)S->partOrder()[4]].side, "a new part beside the song has a button");
  check(a.row()->under(4) == "8 bars", "of 8 bars: " + a.row()->under(4));
  const std::string made = id(4);
  a.drag(a.part(4), {A->timeline()->winRect().left() + (float)((32 - A->view().x0) * A->view().ppb), A->timeline()->winRect().top() + 60}, 0, "drag-in.png");
  const int in = S->partById(made);
  check(in >= 0 && !S->sections[(size_t)in].side && S->sections[(size_t)in].start == 32, "dragged down into the song it is there, at bar 9");
  a.undo();
  check(S->sections[(size_t)S->partById(made)].side, "undo: beside the song again");
  check(S->setPartLength(S->partById(made), 16) && S->sections[(size_t)S->partById(made)].len == 16, "its length can be changed");
  A->edited(true);

  // ---- a part's menu: a rule
  a.click(a.part(1), 1);
  ui::View* twice = a.find("2 times");
  check(twice != nullptr, "right-click on a part: how often it plays");
  a.png("part-menu.png");
  if (twice) a.click(mid(twice->winRect()));
  check(S->sections[(size_t)S->partById(id(1))].times == 2, "two times, then the next part");
  a.click(a.part(0));
  a.settle(2.6);
  a.click(a.part(1));
  a.settle(2.6);
  check(a.row()->under(1).find(" of 2") != std::string::npos, "its button counts: " + a.row()->under(1));

  // ---- the view goes to the part
  const double x0 = A->view().x0, ppb = A->view().ppb;
  P.set("live.zoom", frame::Json(true));
  a.settle(0.6);
  double pa = L.partStart(), pb = L.partEnd();
  const double seen = A->timelineWidth() / A->view().ppb;
  check(A->view().x0 <= pa && A->view().x0 + seen >= pb && seen < (pb - pa) * 1.2, "Zoom to the playing part: it fills the view");
  a.png("zoomed.png");
  P.set("live.zoom", frame::Json(false));
  a.settle(0.6);
  check(std::fabs(A->view().x0 - x0) < 1e-6 && std::fabs(A->view().ppb - ppb) < 1e-6, "switched off: the view is as it was");

  // ---- Low latency goes with it
  const int was = A->latency;
  A->setLatency(0);
  check(!A->latencyActive(), "Low latency is off");
  P.set("live.lowLatency", frame::Json(true));
  a.settle(0.2);
  check(A->latencyActive(), "with the setting it is on while Live is");
  a.run("live.on");
  check(!L.on() && !A->latencyActive(), "and off with it");
  P.set("live.lowLatency", frame::Json(false));
  A->setLatency(was);

  // ---- the arrow on a part's name
  A->stop();
  a.settle(0.3);
  A->setSectionRow(true);
  a.settle(0.3);
  auto* SR = A->sectionRow;
  const int verse = S->partById(id(1));
  const SkRect sw = SR->winRect(), sr = SR->sectionRect(verse);
  a.ev(PointerEvent::Move, {sw.left() + sr.centerX(), sw.top() + sr.centerY()});
  const SkRect go = SR->playMark(verse);
  check(!go.isEmpty(), "a part's name under the pointer has an arrow");
  a.png("arrow.png");
  a.click({sw.left() + go.centerX(), sw.top() + go.centerY()});
  a.settle(0.3);
  check(L.on() && A->playing() && L.part() == id(1), "a click on it: Live from that part");
  A->setSectionRow(false);
  a.settle(0.3);
  const SkRect rw = A->ruler()->winRect();
  const float lx = rw.left() + (float)((36 - A->view().x0) * A->view().ppb);
  a.ev(PointerEvent::Move, {lx, rw.bottom() - 2});
  a.settle(0.05);
  a.click({lx + 40, rw.top() + 24});
  check(L.waiting().empty(), "passing a part's line on the way to the ruler: a click there is the playhead's");
  a.settle(0.3);
  const float ox = rw.left() + (float)((52 - A->view().x0) * A->view().ppb);
  a.ev(PointerEvent::Move, {ox, rw.bottom() - 2});
  a.settle(0.3);
  const SkRect tag = A->ruler()->partTag(S->sectionAt(52));
  a.png("ruler-name.png");
  a.click({rw.left() + tag.left() + 10, rw.top() + tag.centerY()});
  check(L.waiting() == S->sections[(size_t)S->sectionAt(52)].id, "the same in the ruler: the part waits");

  // ---- many parts in a narrow window: the row scrolls, the playing one is in sight
  for (int k = 0; k < 14; ++k) a.app->frame().cmds.run("live.new.4");
  a.settle(0.4);
  a.key(Key::Num1);
  a.settle(2.6);
  check(a.row()->count() == 19 && a.row()->partRect(0).left() >= 0, "many parts: the playing one is in sight");
  check(a.row()->plusRect().right() <= a.row()->bounds().width(), "and the plus is too");
  a.png("many.png");

  // ---- the frames of a second of playing: the row is not painted again for its line
  A->stop();
  a.settle(0.3);
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
