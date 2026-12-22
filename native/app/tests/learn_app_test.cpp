// Fortuan Native: MIDI learn on the whole app (AppCore, the real song): links by clicking, takeover, range, endless knobs, feedback,
// kept in the song or for every project, the loop guard, and the Controllers window. Run by fortuan_native_ctl_test.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "ctl/controllers.h"
#include "ctl/ctl_panel.h"
#include "ctl/learn_view.h"
#include "devices/dock.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/knobs.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ctl;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s learn: %s\n", ok ? "ok  " : "FAIL", what.c_str());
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
ui::View* findView(ui::View* v, const std::function<bool(ui::View*)>& f) {
  if (f(v)) return v;
  for (auto& k : v->children())
    if (ui::View* r = findView(k.get(), f)) return r;
  return nullptr;
}
}  // namespace

int learnAppChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/learn", ec);
  fs::create_directories(out + "/learn");
  AppHost host;
  host.dir = out + "/learn";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1200, H = 800;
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
  auto shot = [&](const std::string& name) {
    SkFILEWStream f((out + "/" + name).c_str());
    SkPixmap pm;
    if (surf->makeImageSnapshot()->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  check(app->newSong("beat"), "a new song opens");
  frames(5);
  ui::Window& win = app->ui();
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  Hub& hub = app->controllers()->hub();
  Maps& maps = hub.maps();
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  hub.setMidi(std::move(vm));
  m.plug({"in:kb", "Knobs", "Acme", true, false}, {"out:kb", "Knobs", "Acme", false, false});
  auto cc = [&](int n, int v) { m.inject("in:kb", {0xB0, (uint8_t)n, (uint8_t)v}); };
  auto knob = [&](const std::string& pid) { return A->knobNow(pid); };
  auto wait = [&] {  // feedback goes by the real clock (at most 30 a second)
    for (int i = 0; i < 8; ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); frames(1); }
  };
  auto rest = [&] { frames(60); };  // a turn ends after a short rest
  auto spot = [&](const std::string& pid) {  // where a knob is on the screen
    SkPoint at{-1, -1};
    std::function<void(ui::View*)> go = [&](ui::View* v) {
      if (v->hidden() || at.x() >= 0) return;
      std::vector<ui::View::KnobSpot> s;
      v->knobSpots(s);
      for (auto& k : s)
        if (k.pid == pid && at.x() < 0) at = {v->winRect().left() + k.r.centerX(), v->winRect().top() + k.r.centerY()};
      for (auto& k : v->children()) go(k.get());
    };
    go(win.root());
    return at;
  };
  auto click = [&](SkPoint p, uint32_t mods = 0) {
    PointerEvent e;
    e.kind = PointerEvent::Down;
    e.x = p.x() * win.zoom();
    e.y = p.y() * win.zoom();
    e.mods = mods;
    win.pointer(e);
    e.kind = PointerEvent::Up;
    win.pointer(e);
    frames(2);
  };
  const std::string vol0 = "t:" + S->tracks[0].id + ":vol", vol1 = "t:" + S->tracks[1].id + ":vol", pan0 = "t:" + S->tracks[0].id + ":pan";

  // ---- learn by clicking
  app->frame().cmds.run("ctl.learn");
  frames(3);
  check(maps.learnOn(), "MIDI learn turns on from its command");
  const double before = knob(vol0);
  const SkPoint pv = spot(vol0);
  check(pv.x() > 0 && knobAt(win, pv) == vol0, "the volume box in a track header is known as that track's volume");
  click(pv);
  check(maps.picked() == vol0 && knob(vol0) == before, "a click chooses the control and does not move it");
  shot("learn-marks.png");
  cc(21, 64);
  frames(2);
  check(maps.all().size() == 1 && maps.of(vol0) && maps.of(vol0)->num == 21 && !maps.of(vol0)->project, "the next knob moved is linked, for every project");
  click(spot(pan0), kShift);
  cc(22, 64);
  frames(2);
  check(maps.of(pan0) && maps.of(pan0)->project && S->value().get("ctl").get("maps").size() == 1, "Shift-click: the link is kept in the song only");
  {
    KeyEvent e;
    e.key = Key::Escape;
    e.down = true;
    win.key(e);
    frames(2);
    check(!maps.learnOn() && !win.pressFilter, "Escape ends MIDI learn");
  }

  // ---- pick up: nothing jumps
  auto moveOver = [&](int n) { for (int v = 1; v < 127; v += 9) cc(n, v); };
  maps.edit(maps.of(vol0)->id, [](Mapping& x) { x.find = false; });
  const double v0 = knob(vol0);
  cc(21, 2);
  check(std::fabs(knob(vol0) - v0) < 1e-6, "pick up: the volume waits while the knob is far away");
  moveOver(21);
  cc(21, 127);
  frames(3);
  check(knob(vol0) > 0.99, "pick up: once the knob has passed it, the volume follows");
  const size_t steps = S->history().undoSteps().size();
  rest();
  check(S->history().undoSteps().size() <= steps + 1, "one turn is one undo step");

  // ---- range, turned round, jump, scale
  maps.edit(maps.of(vol0)->id, [](Mapping& x) { x.take = Take::Jump; x.lo = 0.6; x.hi = 0.2; });
  cc(21, 0);
  check(std::fabs(knob(vol0) - 0.6) < 0.01, "range: the knob all the way down gives the start of the range");
  cc(21, 127);
  check(std::fabs(knob(vol0) - 0.2) < 0.01, "range: turned round when the end is lower");
  rest();
  maps.edit(maps.of(vol0)->id, [](Mapping& x) { x.take = Take::Scale; x.lo = 0; x.hi = 1; });
  cc(21, 100);
  cc(21, 110);
  const double sc = knob(vol0);
  check(sc > 0.2 && sc < 0.6, "scale: the volume moves toward the knob without a jump");
  cc(21, 127);
  check(knob(vol0) > 0.99, "scale: both reach the end together");
  rest();

  // ---- an endless knob is recognised
  maps.learnOne(vol1);
  cc(30, 1);
  for (int v : {1, 2, 127, 1, 1}) cc(30, v);
  check(maps.of(vol1) && maps.of(vol1)->enc == Enc::Rel2c && !maps.learnOn(), "an endless knob is recognised by its first moves");
  const double e0 = knob(vol1);
  for (int i = 0; i < 10; ++i) cc(30, 127);
  const double e1 = knob(vol1);
  check(e1 < e0 - 0.05 && e1 > e0 - 0.1, "endless: ten steps down move it a little");
  maps.edit(maps.of(vol1)->id, [](Mapping& x) { x.sens = 4; });
  for (int i = 0; i < 5; ++i) cc(30, 1);
  check(knob(vol1) > e1 + 0.12, "endless: a higher speed moves it further");
  rest();

  // ---- feedback only to a control surface
  maps.edit(maps.of(vol0)->id, [](Mapping& x) { x.take = Take::Jump; });
  m.sent.clear();
  A->turnKnob(vol0, 0.5);
  wait();
  check(m.sent.empty(), "nothing is sent to a device that is not a control surface");
  hub.setSurface("Knobs", true);
  wait();
  m.sent.clear();
  A->turnKnob(vol0, 0.25);
  wait();
  check(!m.sent.empty() && m.sent.back().b[0] == 0xB0 && m.sent.back().b[1] == 21 && std::abs(m.sent.back().b[2] - 32) <= 1, "a control surface gets the new value back");
  rest();
  m.sent.clear();
  cc(21, 90);
  wait();
  bool own = false;
  for (auto& s : m.sent) own |= s.b[1] == 21;
  check(!own, "the knob that moved it is not sent its own move");
  rest();

  // ---- kept: the song's link wins, undo and another song
  maps.learnOne(vol1);
  maps.pick(vol1, 1);
  cc(21, 10);
  check(maps.all().size() == 4 && maps.all()[0].project, "the same knob can do something else in this project");
  rest();
  maps.edit(maps.all()[0].id, [](Mapping& x) { x.find = false; x.take = Take::Jump; });
  const double keep = knob(vol0);
  cc(21, 0);
  check(std::fabs(knob(vol0) - keep) < 1e-6 && knob(vol1) < 0.01, "in this project its own link wins over the general one");
  rest();
  app->newSong("beat");
  frames(5);
  S = A->song();
  int project = 0;
  for (auto& x : maps.all()) project += x.project;
  check(project == 0 && maps.all().size() == 2, "another song has no links of this one, the general ones stay");
  {
    EmptyModel none;
    app->frame().prefs.save();
    frame::Prefs again(host.dir);
    again.load();
    Maps back(none, &again);
    check(back.all().size() == 2 && back.all()[1].enc == Enc::Rel2c && back.all()[1].sens == 4, "the general links are there after a restart");
  }

  // ---- a device's knob, its menu and Alt-click
  for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].name == "Bass") A->selectTrack(i);  // an instrument with knobs
  app->showDevices(true);
  frames(10);
  std::string dial;
  std::vector<ui::View::KnobSpot> ds;
  app->devicesDock()->knobSpots(ds);
  for (auto& d : ds)
    if (d.pid[0] == 'i' && dial.empty()) dial = d.pid;
  if (dial.empty())
    for (auto& d : ds)
      if (d.pid[0] == 'f' && dial.empty()) dial = d.pid;
  check(!dial.empty(), "the instrument's knobs can be learned (" + dial + ")");
  maps.learnMode(true);
  frames(2);
  click(spot(dial));
  check(maps.picked() == dial, "a click on an instrument's knob chooses it");
  cc(40, 3);
  frames(10);
  shot("learn-device.png");
  check(maps.of(dial) != nullptr, "and the next knob is linked to it");
  click(spot(dial), kAlt);
  check(!maps.of(dial), "Alt-click removes the link");
  maps.learnMode(false);

  // ---- the Controllers window
  auto* panel = static_cast<CtlPanel*>(app->controllers()->openWindow());
  frames(3);
  panel->select(maps.all()[0].id);
  frames(3);
  cc(21, 77);
  frames(6);
  shot("controllers.png");
  check(panel->lastLine() == "Last: CC 21 (channel 1), value 77, from Knobs (linked)", "the window shows the last message");
  check(panel->shown() == 2 && panel->detailsOpen(), "the list and the chosen link's options show");
  auto* field = static_cast<ui::NumberField*>(findView(panel, [](ui::View* v) { return v->describe() == "number"; }));
  if (field) field->setValue(25, true);
  check(field && std::fabs(maps.all()[0].lo - 0.25) < 1e-6, "the range field changes the link");

  // ---- the guard: a device that sends back what it gets
  {
    // a cable from its output to its input: what comes back is dropped, and the device is stopped after a while
    int back = 0;
    // this new song has its own track ids: the link goes to its first track
    const std::string vol0 = "t:" + S->tracks[0].id + ":vol";
    maps.edit(maps.all()[0].id, [&](Mapping& x) { x.target = vol0; });
    for (int i = 0; i < 60 && hub.find("Knobs")->on; ++i) {
      m.sent.clear();
      A->turnKnob(vol0, i % 2 ? 0.3 : 0.7);
      std::this_thread::sleep_for(std::chrono::milliseconds(34));
      frames(2);
      const double want = knob(vol0);
      // the echo is back after a millisecond, but the app may be busy drawing and take it much later
      if (i % 8 == 7) std::this_thread::sleep_for(std::chrono::milliseconds(80));
      for (auto s : std::vector<VirtualMidi::Sent>(m.sent)) {
        MidiEventTime when(s.at + 1'000'000);
        m.inject("in:kb", s.b);
        ++back;
      }
      if (std::fabs(knob(vol0) - want) > 1e-6) { check(false, "an echo moved the volume"); break; }
    }
    check(back > 10, "what the app sends comes back and moves nothing (" + std::to_string(back) + " echoes)");
    if (!hub.find("Knobs")->on) check(hub.find("Knobs")->halt == "loop", "a device that keeps sending it back is stopped");
    hub.setOn("Knobs", true);
    // the same value a good while after it was sent is a hand on the knob, not an echo
    m.sent.clear();
    A->turnKnob(vol0, knob(vol0) > 0.5 ? 0.3 : 0.7);
    std::this_thread::sleep_for(std::chrono::milliseconds(34));
    frames(2);
    const double was = knob(vol0);
    check(!m.sent.empty(), "the knob's new place is sent to the device");
    for (auto s : std::vector<VirtualMidi::Sent>(m.sent)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(120));
      MidiEventTime when(s.at + 100'000'000);
      m.inject("in:kb", s.b);
    }
    check(std::fabs(knob(vol0) - was) > 1e-6, "a hand that sends the same value later is heard");
  }
  // the guard counts second by second: a new second may start in the middle, so there is enough for two of them
  for (int i = 0; i < 4000 && hub.find("Knobs")->on; ++i) cc(100, i & 127);
  check(!hub.find("Knobs")->on && hub.find("Knobs")->halt == "flood", "a device that floods Fortuan is stopped");
  frames(3);
  check(panel->haltLine().find("far too many messages") != std::string::npos, "and the window says why");
  hub.setOn("Knobs", true);
  check(hub.find("Knobs")->on && hub.find("Knobs")->halt.empty(), "it can be turned on again");

  // ---- stop all, also after a restart
  app->frame().cmds.run("ctl.stopAll");
  const double st = knob(vol0);
  cc(21, 3);
  check(hub.stopped() && !hub.find("Knobs")->on && knob(vol0) == st && app->frame().prefs.get("midi.stopAll").boolean(), "Stop all controllers: nothing gets in, remembered");
  app->frame().cmds.run("ctl.stopAll");
  check(!hub.stopped() && hub.find("Knobs")->on, "and they start again");
  frames(3);
  return gFails;
}
