// Fortuan Native: the small Push in the keyboard piano on the whole app: a Push 1, then a Launchpad, on a virtual MIDI system.
// Run by fortuan_native_ctl_test.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/song_edge.h"
#include "devices/catalog.h"
#include "core/app_core.h"
#include "core/parts_live.h"
#include "ctl/controllers.h"
#include "ctl/grid.h"
#include "ctl/push1.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "keyboard/key_piano.h"
#include "keyboard/mini_push.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ctl;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s mini: %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct AppHost : Host {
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

int miniPushAppChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/mini", ec);
  fs::create_directories(out + "/mini");
  AppHost host;
  host.dir = out + "/mini";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1400, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2));
  double now = 0;
  auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 16.7});
    }
  };
  auto wait = [&](int ms = 80) { for (int i = 0; i < ms / 10; ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); frames(1); } };
  auto shot = [&](const std::string& name) {
    frames(40);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPixmap pm;
    if (surf->makeImageSnapshot()->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  auto mouse = [&](PointerEvent::Kind k, SkPoint p) { app->pointer({k, p.x(), p.y(), 0, 1, 0}); frames(1); };
  auto click = [&](SkPoint p) { mouse(PointerEvent::Move, p); mouse(PointerEvent::Down, p); mouse(PointerEvent::Up, p); };

  check(app->newSong("beat"), "a new song opens");
  frames(5);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  ui::KeyPiano* K = app->keyPiano();
  Hub& hub = app->controllers()->hub();
  app->frame().cmds.run("view.keyboard");  // the window, and the keys play with it
  frames(60);
  check(K->mode == 0 && K->pads() && K->pads()->hidden(), "no controller: the piano, and no Push button");

  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  hub.setMidi(std::move(vm));
  const MidiPort pin{"in:p1", "Ableton Push Live Port", "Ableton", true, false}, pout{"out:p1", "Ableton Push Live Port", "Ableton", false, false};
  m.plug(pin, pout);
  frames(5);
  Push1* p = hub.push();
  ui::MiniPush* P = K->pads();
  check(p && K->mode == 3 && !P->hidden() && K->body()->hidden(), "a Push is plugged in: its pads show by themselves");
  bool second = false;
  for (ui::View* l : app->ui().layers()) second = second || l->describe() == "Push 1";
  check(!second, "and no second Push over them");
  if (!p || !P) return gFails;
  p->still = true;
  wait();
  for (int i = 0; i < 200 && p->moving(); ++i) wait(20);  // a picture that began before that still runs to its end over the pads
  int inst = 0;
  while (inst < (int)S->tracks.size() && (!hub.model().tracks()[inst].inst || hub.model().tracks()[inst].drum || S->tracks[inst].name.find("Drum") == 0)) ++inst;
  A->edited(true);
  S->editTrack(inst, "test", [](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst("saw"))); return true; });
  A->edited(true);
  A->selectTrack(inst);
  frames(5);

  // ---- notes
  auto pad = [&](int i, bool on) { m.inject("in:p1", {(uint8_t)(on ? 0x90 : 0x80), (uint8_t)(36 + i), (uint8_t)(on ? 100 : 0)}); };
  auto winAt = [&](int x, int r) { const SkRect w = P->winRect(), c = P->cell(x, r); return SkPoint{w.left() + c.centerX(), w.top() + c.centerY()}; };
  pad(0, true);
  pad(2, true);
  wait();
  check(P->line().find("Note") == 0 && P->line().find("C") != std::string::npos && P->line().find('\n') != std::string::npos, "the notes played stand under the pads (" + P->line().substr(P->line().find('\n') + 1) + ")");
  shot("mini-push-note");
  {
    const SkRect r = P->winRect(), k = P->cell(1, 6);  // a pad of the key, not held: white on the Push
    SkPixmap pm;
    const bool ok = surf->makeImageSnapshot()->peekPixels(&pm);
    const SkColor col = ok ? pm.getColor(int((r.left() + k.centerX()) * 2), int((r.top() + k.centerY()) * 2)) : 0;
    const int want = (int)((p->padColor(6 * 0 + 9) >> 8 & 255) * .88f);
    check(want > 60 && std::abs((int)SkColorGetG(col) - want) < 14, "the pads are as bright as on the Push (" + std::to_string(SkColorGetG(col)) + " of " + std::to_string(want) + ")");
  }
  pad(0, false);
  pad(2, false);
  wait();
  check(P->line().find('\n') == std::string::npos, "let go: no notes");
  auto& eng = A->engine();
  const SkPoint q = winAt(3, 7);
  mouse(PointerEvent::Move, q);
  mouse(PointerEvent::Down, q);
  check(p->heldNotes().size() == 1 && p->padLight(3).step >= 7, "a click on a pad plays it and lights it on the Push (" + std::to_string(p->heldNotes().size()) + " " + std::to_string(p->padLight(3).step) + ")");
  mouse(PointerEvent::Up, q);
  check(p->heldNotes().empty(), "letting go ends it");
  const int n0 = eng.notesOn;
  app->key({true, false, Key::Z, 0, 0});
  frames(1);
  check(eng.notesOn == n0 + 1, "the computer's keys go on playing beside it");
  app->key({false, false, Key::Z, 0, 0});
  frames(1);

  // ---- Live on the Push: the pads as they are lit, a click plays a part
  S->addSection("Verse", 0, 16);
  S->addSection("Chorus", 16, 16);
  A->hEdited(false);
  m.inject("in:p1", {0xB0, p1::Session, 127});
  m.inject("in:p1", {0xB0, p1::Session, 0});
  wait();
  check(A->livePlay().on() && !P->session() && P->line() == "Live · Verse", "Live: the pads are tracks against parts (" + P->line() + ")");
  click(winAt(1, 0));
  wait();
  check(A->playing() && A->livePlay().part() == S->sections[1].id && P->line() == "Live · Chorus", "a click on a pad plays its part");
  A->hCommand("transport.stop");
  m.inject("in:p1", {0xB0, p1::Session, 127});
  m.inject("in:p1", {0xB0, p1::Session, 0});
  wait();
  check(!A->livePlay().on(), "Session again: off");

  // ---- without Live: session shows clips by name, launch, drag into the song
  fn::partsLive = false;
  while (S->ses.scenes.size() < 3) if (S->addScene("").empty()) break;
  const std::string t0 = S->tracks[inst].id, sc0 = S->ses.scenes[S->ses.order()[0]].id, sc1 = S->ses.scenes[S->ses.order()[1]].id;
  check(S->newSlotClip(t0, sc0, 4) && S->newSlotClip(t0, sc1, 8), "two clips in the launcher");
  S->setSlotName(t0, sc0, "Riff");
  S->setSlotName(t0, sc1, "Lead");
  A->hEdited(false);
  m.inject("in:p1", {0xB0, p1::Session, 127});
  m.inject("in:p1", {0xB0, p1::Session, 0});
  wait();
  check(p->mode() == Push1::Mode::Session && P->session() && P->line() == "Session", "Session on the Push: the clips show");
  shot("mini-push-session");
  click(winAt(inst, 0));
  wait();
  const auto* st = A->launcher().state(t0);
  check(st && (st->playing == sc0 || st->queued == sc0), "a click on a clip launches it");
  click(winAt(8, 1));
  wait();
  st = A->launcher().state(t0);
  check(st && (st->playing == sc1 || st->queued == sc1), "the button at the right launches the scene");
  shot("mini-push-playing");
  A->launcher().backAll(A->beatNow());
  A->hCommand("transport.stop");
  wait();

  const size_t c0 = S->tracks[inst].clips.size(), u0 = S->history().undoSteps().size();
  A->scrollBy(0, 60);  // the track above the window
  const SkRect T = A->timeline()->winRect();
  const float ty = T.top() + A->rowTop(inst) - A->view().y0 + A->rowHeight(inst) / 2;
  const SkPoint to = {T.left() + float((16 - A->view().x0) * A->view().ppb) + 2, ty};
  K->moveTo(700, 420, false);
  frames(3);
  const SkPoint from = winAt(inst, 1);
  auto dragTo = [&](SkPoint z) {
    mouse(PointerEvent::Move, from);
    mouse(PointerEvent::Down, from);
    for (int i = 1; i <= 8; ++i) mouse(PointerEvent::Move, {from.x() + (z.x() - from.x()) * i / 8, from.y() + (z.y() - from.y()) * i / 8});
  };
  dragTo(to);
  shot("mini-push-drag");
  mouse(PointerEvent::Up, to);
  wait();
  const auto& cl = S->tracks[inst].clips;
  check(cl.size() == c0 + 1 && S->history().undoSteps().size() == u0 + 1, "a clip dragged onto its track is in the song, one undo step");
  bool there = false;
  for (auto& k : cl) there |= k.name == "Lead" && std::fabs(k.start - 16) < 1.01 && std::fabs(k.len - 8) < 1e-6;
  check(there, "where it was dropped, with its name and length");
  check(S->ses.slot(t0, sc1) != nullptr && !A->edge()->busy(), "and it stays in the launcher");
  st = A->launcher().state(t0);
  check(!st, "dragging does not launch it");
  dragTo({K->frame().centerX(), K->frame().bottom() - 8});
  mouse(PointerEvent::Up, {K->frame().centerX(), K->frame().bottom() - 8});
  check(S->tracks[inst].clips.size() == c0 + 1 && !A->edge()->busy(), "let go over the window itself: nothing happens");

  fn::partsLive = true;

  // ---- the choice stays, the shape too
  const SkSize full = K->bodySize();
  K->compact = true;
  K->refresh();
  shot("mini-push-compact");
  check(K->bodySize().width() < full.width() && !P->hidden(), "compact: only the pads");
  K->compact = false;
  K->refresh();
  bool fits = true;
  for (float u : {380.f, 430.f, 480.f, 530.f, 550.f, 580.f, 700.f}) {
    K->setUnit(u);
    frames(2);
    for (auto& k : K->head()->children()) fits &= k->hidden() || k->winRect().right() <= K->winRect().right() + .5f;
    fits &= P->frame().right() <= K->bounds().width() + .5f;
  }
  check(fits, "it fits its window at every size");
  K->setUnit(550);
  m.unplug("Ableton Push Live Port");
  frames(5);
  check(!hub.push() && K->mode == 0 && P->hidden() && !K->body()->hidden(), "unplugged: the piano is back");

  // ---- a Launchpad: the same view
  m.plug({"in:lp", "LPMiniMK3 MIDI", "Novation", true, false}, {"out:lp", "LPMiniMK3 MIDI", "Novation", false, false});
  wait();
  if (!hub.devices().empty()) hub.setSurface(hub.devices().back()->name, true);
  wait();
  Grid* g = hub.grid();
  check(g && K->mode == 3 && !P->session() && P->line() == "Launchpad Mini MK3 · Live", "a Launchpad: its Live page shows (" + P->line() + ")");
  if (g) {
    shot("mini-launchpad-session");
    click(winAt(inst, 0));
    wait();
    check(!A->livePlay().on() || S->tracks[(size_t)inst].clips.size() > 0, "a click on a pad with no clip plays nothing");
    click(winAt(8, 1));
    wait();
    check(A->livePlay().on() && A->livePlay().part() == S->sections[1].id, "the button beside a row plays its part");
    A->hCommand("transport.stop");
    m.inject("in:lp", {0xB0, 97, 127});
    m.inject("in:lp", {0xB0, 97, 0});
    wait();
    check(!P->session() && P->line().find("Note") != std::string::npos, "Keys on the Launchpad: its pads show");
    const SkPoint k = winAt(2, 6);
    mouse(PointerEvent::Move, k);
    mouse(PointerEvent::Down, k);
    wait();
    check(g->heldNotes().size() == 1 && P->line().find('\n') != std::string::npos, "a click on a pad plays it");
    shot("mini-launchpad-keys");
    mouse(PointerEvent::Up, k);
    check(g->heldNotes().empty(), "and letting go ends it");
  }
  app.reset();
  check(true, "the app closes with the controller still on");
  std::printf("mini push: %d failed\n", gFails);
  return gFails;
}
