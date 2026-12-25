// Fortuan Native: the Push window on the whole app (ctl/push_view.h, ctl/push_learn.h, core/live_setup.h): what it shows, its pages, a
// lesson, the live setup, practice without a Push. Run by fortuan_native_ctl_test; the pictures are in its --out folder.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/song_link.h"
#include "ctl/controllers.h"
#include "ctl/push1.h"
#include "ctl/push_editor.h"
#include "ctl/push_learn.h"
#include "ctl/push_view.h"
#include "core/live_setup.h"
#include "core/set_list.h"
#include "arrange/live_stage.h"
#include "ctl/push_list.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "ctl/push_map.h"
#include "devices/catalog.h"
#include "json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "midiwin/midiwin.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "song/knobs.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ctl;
using namespace fn::ctl::p1;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s push window: %s\n", ok ? "ok  " : "FAIL", what.c_str());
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
bool has(const std::string& s, const std::string& k) { return s.find(k) != std::string::npos; }
}  // namespace

int pushWindowChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/state", ec);
  fs::create_directories(out + "/state");
  AppHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H));
  double now = 0;
  // a frame is 1/60 s, or longer when drawing took longer: the controllers live on the real clock, as the window does in the app
  auto drawn = std::chrono::steady_clock::now();
  auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      const auto real = std::chrono::steady_clock::now();
      now += std::max(1 / 60.0, std::chrono::duration<double>(real - drawn).count());
      drawn = real;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
    }
  };
  check(app->newSong("beat"), "a new song opens");
  frames(5);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  app->controllers()->hub().setMidi(std::move(vm));
  m.plug({"in:p1", "Ableton Push Live Port", "Ableton", true, false}, {"out:p1", "Ableton Push Live Port", "Ableton", false, false});
  Push1* p = app->controllers()->hub().push();
  check(p != nullptr, "the Push turns on");
  if (!p) return gFails;
  p->still = true;  // the pictures are checked in ctl_test
  auto cc = [&](int n, int v) { m.inject("in:p1", {0xB0, (uint8_t)n, (uint8_t)v}); };
  auto press = [&](int n) { cc(n, 127); cc(n, 0); frames(2); };
  auto touch = [&](int k, bool on) { m.inject("in:p1", {0x90, (uint8_t)k, (uint8_t)(on ? 127 : 0)}); };
  auto pad = [&](int i, bool on) { m.inject("in:p1", {(uint8_t)(on ? 0x90 : 0x80), (uint8_t)(36 + i), (uint8_t)(on ? 100 : 0)}); };
  auto undoSteps = [&] { return S->history().undoSteps().size(); };
  auto value = [&](const std::string& pid) { return song::findKnob(S->value().get("tracks"), pid).value; };


  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now);
    SkPixmap pm;
    SkFILEWStream f((out + "/" + name).c_str());
    check(surf->peekPixels(&pm) && SkPngEncoder::Encode(&f, pm, {}), name + " is drawn");
  };
  auto wait = [&](double s) { const auto t0 = std::chrono::steady_clock::now(); while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < s) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(4)); } };
  auto until = [&](const std::function<bool()>& f) { for (int i = 0; i < 800 && !f(); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(4)); } return f(); };
  auto at = [&](ui::View* v, SkPoint q, PointerEvent::Kind k, int button = 0) {
    const SkRect r = v->winRect();
    app->pointer({k, r.left() + q.x() * v->winScale(), r.top() + q.y() * v->winScale(), button, 1, 0});
  };
  auto click = [&](ui::View* v, SkPoint q) { at(v, q, PointerEvent::Move); at(v, q, PointerEvent::Down); at(v, q, PointerEvent::Up); frames(3); };
  auto mid = [](ui::View* v) { return SkPoint{v->bounds().centerX(), v->bounds().centerY()}; };
  auto closeAll = [&] { while (app->ui().layers().size()) app->ui().closeLayer(app->ui().layers().back()); };
  std::function<ui::View*(ui::View*, const std::string&)> named = [&](ui::View* v, const std::string& n) -> ui::View* {
    if (v->hidden()) return nullptr;
    if (v->describe() == n) return v;
    for (auto& c : v->children()) if (ui::View* r = named(c.get(), n)) return r;
    return nullptr;
  };
  press(Row2 + 1);
  if (p->mode() == Push1::Mode::Drum) p->goPage(pic::Note);
  frames(3);

  // ---- the window: the whole Push, live
  PushView* V = app->controllers()->openPush();
  frames(3);
  check(V && V == app->controllers()->openPush() && V->page() == PushView::Now, "one Push window, on its page Now");
  {
    const SkRect r = V->winRect();
    check(r.left() >= 0 && r.top() >= 0 && r.right() <= W && r.bottom() <= H, "all of it fits the app (" + std::to_string((int)r.width()) + " x " + std::to_string((int)r.height()) + ")");
  }
  ctl::PushPicture* P = V->picture();
  auto spot = [&](const char* id) { const SkRect r = V->picture()->rectOf(*pushControl(id)); return SkPoint{r.centerX(), r.centerY()}; };
  shot("window-now.png");
  at(P, spot("pad36"), PointerEvent::Move);
  at(P, spot("pad36"), PointerEvent::Down);
  frames(2);
  check(p->heldNotes().size() == 1, "a press on a pad of the picture plays it");
  at(P, spot("pad36"), PointerEvent::Up);
  frames(2);
  check(p->heldNotes().empty(), "and lets it go");
  click(P, spot("repeat"));
  check(p->tabOn(Push1::Tab::Arp) && named(V, "Teach me this") && named(V, "Change it"), "a click on Repeat presses it, and Now says what it does");
  shot("window-repeat.png");
  click(P, spot("repeat"));
  check(!p->tabOn(Push1::Tab::Arp), "again: off");
  press(p1::Metro);
  frames(3);
  shot("window-metro.png");
  press(p1::Metro);
  // the sixteen pages
  ui::View* where = named(V, "Push pages");
  check(where != nullptr, "the sixteen pages stand at the top");
  if (where) {
    int went = 0;
    std::string bad;
    for (int i = 0; i < pic::kPages; i++) {
      const float x = where->bounds().width() - 8 * 47 + (i % 8) * 47 + 20, y = (i / 8) * 48 + 20;
      const SkRect wr = where->winRect();  // while the Mixer opens, its cover lies over everything for a moment
      until([&] { return app->ui().viewAt({wr.left() + x * where->winScale(), wr.top() + y * where->winScale()}) == where; });
      click(where, {x, y});
      const bool ok = i == pic::Metro ? app->controllers()->hub().model().metronome() : i == pic::Device ? p->deviceDials() : p->pageNow() == (pic::Id)i;
      if (ok) went++; else bad += std::string(" ") + pic::info((pic::Id)i).name + " (" + p->pageName() + ")";
      if (i == pic::Device) shot("window-device.png");
      if (i == pic::Browse) shot("window-browse.png");
      if (i == pic::Vol) shot("window-mixer.png");
    }
    check(went == pic::kPages, "a click on a picture opens that page:" + bad);
    p->goPage(pic::Note);
    app->controllers()->hub().model().setMetronome(false);
    frames(3);
    check(!app->controllers()->hub().maps().learnOn(), "another page ends MIDI learn");
  }
  // a knob and the wheel
  p->goPage(pic::Device);
  frames(3);
  const std::string vals = p->lcd()[1] + p->lcd()[2];
  at(P, spot("enc0"), PointerEvent::Move);
  at(P, spot("enc0"), PointerEvent::Down);
  at(P, {spot("enc0").x(), spot("enc0").y() - 60}, PointerEvent::Move);
  frames(3);
  const std::string up = p->lcd()[1] + p->lcd()[2];
  at(P, {spot("enc0").x(), spot("enc0").y() + 60}, PointerEvent::Move);
  frames(3);
  const std::string dn = p->lcd()[1] + p->lcd()[2];
  at(P, spot("enc0"), PointerEvent::Up);
  frames(3);
  check(up != vals || dn != vals, "a pull on a dial of the picture turns it");
  p->goPage(pic::Note);
  frames(3);

  // ---- Learn
  V->showPage(PushView::Learn);
  frames(4);
  shot("window-learn.png");
  ui::View* b = named(V, "Start");
  check(b != nullptr, "Learn begins with Start");
  if (b) click(b, mid(b));
  frames(3);
  PushLearn& L = V->lessons();
  check(L.lesson() && std::string(L.lesson()->id) == "play" && L.step() == 0, "the first lesson runs");
  shot("window-lesson.png");
  for (int i : {0, 1, 2, 3, 4}) { pad(i, true); wait(.05); pad(i, false); frames(1); }
  check(L.right() || L.step() == 1, "five pads: right");
  shot("window-right.png");
  check(until([&] { return L.step() == 1 && !L.right(); }), "the next step comes by itself");
  check(P->marks == std::vector<std::string>{"octup"}, "what to press is marked in the picture");
  shot("window-step2.png");
  if (ui::View* s = named(V, "Show me")) { click(s, mid(s)); check(L.showing(), "Show me plays it"); until([&] { return !L.showing(); }); check(L.step() == 1, "and waits for you"); }
  else check(false, "Show me is there");
  press(OctUp);
  until([&] { return L.step() == 2; });
  press(OctDn);
  check(until([&] { return L.finished(); }), "the lesson ends");
  frames(3);
  shot("window-done.png");
  if (ui::View* s = named(V, "All lessons")) click(s, mid(s));
  frames(3);
  check(!L.lesson() && L.done("play") && P->marks.empty(), "back in the list with its tick");
  shot("window-learn2.png");
  if (ui::View* s = named(V, "Ask any button")) { click(s, mid(s)); check(L.lesson() && std::string(L.lesson()->id) == "ask", "a click on any lesson starts it"); }
  else check(false, "every lesson is in the list");
  L.stop();
  frames(3);
  V->touched("mute");
  V->showPage(PushView::Now);
  frames(3);
  if (ui::View* s = named(V, "Teach me this")) { click(s, mid(s)); check(L.lesson() && std::string(L.lesson()->id) == "mute" && V->page() == PushView::Learn, "Teach me this: the lesson of that button"); }
  L.stop();
  frames(2);

  // the Mixer opens over the windows, but not over a lesson
  V->learn("peek");
  frames(2);
  cc(p1::Volume, 127);
  wait(.8);
  check(!A->mixer()->hidden() && !app->ui().behindOver(V), "a lesson stays in sight when it opens the Mixer");
  shot("window-peek.png");
  cc(p1::Volume, 0);
  wait(.2);
  L.stop();
  p->goPage(pic::Note);
  frames(3);

  // ---- Live setup
  V->showPage(PushView::Live);
  frames(4);
  check(V->page() == PushView::Live, "the page Live setup is there");
  auto* E = static_cast<LiveSetup*>(named(V, "live setup page"));
  check(E != nullptr, "with its page");
  if (E) {
    shot("window-live0.png");
    size_t steps = S->history().undoSteps().size();
    E->build(LiveSetup::forms()[2]);
    frames(3);
    check(S->sections.size() == 8 && !S->sections[7].side && S->history().undoSteps().size() == steps + 1 && std::fabs(S->sections[7].start - 7 * 16) < 1e-6, "an empty song: its parts one after the other, one undo step");
    A->undo();
    frames(3);
    check(S->sections.empty(), "undo takes all of them");
    S->addMidiClip(1, 0, 8);
    A->edited(true);
    frames(3);
    const size_t had = S->sections.size();
    steps = S->history().undoSteps().size();
    E->build(LiveSetup::forms()[0]);
    frames(4);
    check(S->sections.size() == had + 7 && S->history().undoSteps().size() == steps + 1, "a whole song ahead: seven parts in one undo step (" + std::to_string(S->sections.size() - had) + ")");
    check(S->sections[(size_t)S->partOrder()[had]].name == "Intro" && S->sections[(size_t)S->partOrder()[had]].side, "beside the song, because it has clips");
    shot("window-live1.png");
    ui::View* parts = E->parts();
    click(parts, {60, (float)(had + 2) * 31 + 14});
    const int chorus = S->partOrder()[had + 2];
    check(E->part() == chorus && S->sections[(size_t)chorus].name == "Chorus", "a click chooses the part");
    // a dial for it: Map, then a knob
    click(E->mapButton(0), mid(E->mapButton(0)));
    check(A->mapping() == 0 && A->mappingPart() == S->sections[(size_t)chorus].id, "Map waits for a knob");
    const std::string pid = "t:" + S->tracks[1].id + ":vol";
    check(A->mapKnob(pid), "the track's fader goes on it");
    A->mapPartHand(-1, -1);
    frames(3);
    check(A->partHand(chorus, 0).to.size() == 1 && E->mapButton(0)->describe() == "1 knob", "the dial has it");
    A->turnPartHand(chorus, 0, .8);
    frames(4);
    check(std::fabs(E->dial(0)->value() - .8) < .02, "the dial shows where the part has it");
    shot("window-live2.png");
    if (ui::View* s = named(E, "Copy to all")) click(s, mid(s));
    bool all = true;
    for (int i = 0; i < (int)S->sections.size(); i++) all &= A->partHand(i, 0).to.size() == 1;
    check(all, "Copy to all: every part has the dial");
    // in Live the Push's first dial is this one
    A->livePlay().setOn(false, 0);  // it was on before the song had parts
    A->livePlay().setOn(true, S->sections[(size_t)S->partOrder()[0]].start);
    p->goPage(pic::Session);
    frames(4);
    const int now0 = A->handsPart();
    const double v0 = now0 >= 0 ? A->partHand(now0, 0).v : -1;
    m.inject("in:p1", {0x90, 0, 127});
    for (int i = 0; i < 10; ++i) cc(Enc0, v0 > .5 ? 127 : 1);
    frames(4);
    m.inject("in:p1", {0x90, 0, 0});
    frames(3);
    check(now0 >= 0 && std::fabs(A->partHand(now0, 0).v - v0) > 1e-3, "in Live the Push's first dial turns it (" + p->lcd()[0] + "|" + p->lcd()[1] + ")");
    shot("window-live3.png");
    A->livePlay().setOn(false, 0);
    p->goPage(pic::Note);
    frames(3);
    // songs
    app->setList().add({out + "/one.421", out + "/two.421", out + "/three.421"});
    frames(4);
    check(E->songs()->bounds().height() > 80, "the songs of the set stand in it");
    const std::string first = app->setList().songs()[0].path;
    at(E->songs(), {60, 14}, PointerEvent::Move);
    at(E->songs(), {60, 14}, PointerEvent::Down);
    at(E->songs(), {60, 40}, PointerEvent::Move);
    at(E->songs(), {60, 76}, PointerEvent::Move);
    at(E->songs(), {60, 76}, PointerEvent::Up);
    frames(3);
    check(app->setList().songs()[2].path == first, "a song is dragged to another place");
    shot("window-live4.png");
    A->undo();
  }
  closeAll();
  frames(3);

  // ---- without a Push: practise on the picture; the real one takes over
  app->controllers()->hub().setOn("Ableton Push Live Port", false);
  frames(3);
  V = app->controllers()->openPush();
  frames(3);
  check(!app->controllers()->hub().push(), "no Push is on");
  shot("window-nopush.png");
  if (ui::View* s = named(V, "Practise on the picture")) click(s, mid(s));
  Push1* q = app->controllers()->hub().push();
  check(q && app->controllers()->hub().practising(), "Practise on the picture: a Push without a Push");
  if (q) {
    m.sent.clear();
    V->learn("play");
    frames(3);
    for (const char* id : {"pad36", "pad37", "pad38", "pad39", "pad40"}) { click(V->picture(), spot(id)); }
    check(V->lessons().right() || V->lessons().step() == 1, "a lesson runs on the picture, too");
    check(m.sent.empty(), "nothing is sent anywhere");
    shot("window-practise.png");
  }
  app->controllers()->hub().setOn("Ableton Push Live Port", true);
  frames(4);
  check(app->controllers()->hub().push() && !app->controllers()->hub().practising(), "the real one is on: it takes over");
  shot("window-back.png");
  closeAll();
  frames(2);
  check(!app->controllers()->hub().practising(), "closed: no practice Push is left");
  for (const char* c : {"push.learn", "push.liveSetup"}) { app->frame().cmds.run(c); frames(3); }
  check(pushWindow(app->ui()) && pushWindow(app->ui())->page() == PushView::Live, "the commands open its pages");
  closeAll();
  frames(2);
  // a small screen, a light theme
  for (const char* t : {"", "light"}) {
    if (*t) app->frame().prefs.set("look.theme", frame::Json(t));
    const int w = *t ? 1440 : 1180, h = *t ? 900 : 700;
    auto small = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h));
    app->draw(small->getCanvas(), w, h, 1, now += .02);
    V = app->controllers()->openPush();
    for (auto pg : {PushView::Now, PushView::Learn, PushView::Live}) {
      V->showPage(pg);
      for (int i = 0; i < 4; i++) app->draw(small->getCanvas(), w, h, 1, now += .02);
      SkPixmap pm;
      SkFILEWStream f((out + "/window-" + (*t ? t : "small") + std::to_string((int)pg) + ".png").c_str());
      check(small->peekPixels(&pm) && SkPngEncoder::Encode(&f, pm, {}), "drawn in another size and theme");
    }
    const SkRect r = V->winRect();
    check(r.left() >= 0 && r.top() >= 0 && r.right() <= w && r.bottom() <= h, "the window fits " + std::to_string(w) + " x " + std::to_string(h) + " (" + std::to_string((int)r.width()) + " x " + std::to_string((int)r.height()) + ")");
    closeAll();
  }
  return gFails;
}
