// Fortuan Native: three switches the menus had and nothing followed until 25 Dec 2026, on the whole app with a virtual MIDI
// system: MIDI In / Out Display (the lights in the transport bar), MPE Input (voices for the fingers, their bend and pressure
// in a recorded note). Run by fortuan_native_ctl_test.
#include <cmath>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "devices/catalog.h"
#include "core/app_core.h"
#include "ctl/controllers.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "files/note_rec.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ctl;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s midi app: %s\n", ok ? "ok  " : "FAIL", what.c_str());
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

int midiAppChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/midi", ec);
  fs::create_directories(out + "/midi");
  AppHost host;
  host.dir = out + "/midi";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1500, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2));
  double now = 0;
  int drawn = 0;
  auto frames = [&](int n) {
    drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      ++drawn;
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 16.7});
    }
  };
  check(app->newSong("beat"), "a new song opens");
  frames(60);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  Hub& hub = app->controllers()->hub();
  auto& P = app->frame().prefs;
  auto& R = app->frame().cmds;
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  hub.setMidi(std::move(vm));
  frames(30);
  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now, true);
    SkRect r = A->transportRow()->winRect();
    r = SkRect::MakeLTRB(r.right() - 420, r.top(), r.right(), r.bottom());
    const SkIRect px = SkIRect::MakeLTRB((int)(r.left() * 2), (int)(r.top() * 2), (int)(r.right() * 2), (int)(r.bottom() * 2));
    auto im = surf->makeImageSnapshot(px);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPixmap pm;
    if (im && im->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };

  // ---- MIDI In / Out Display
  ui::MidiLights* L = A->midiLights();
  check(L && L->hidden(), "no MIDI device: no lights in the bar");
  m.plug({"in:kb", "Keystation 49 MIDI In", "M-Audio", true, false}, {});
  frames(30);
  check(!L->hidden() && L->winRect().width() > 30 && !L->lit(false) && !L->lit(true), "a keyboard is plugged in: the two lights are there, dark");
  shot("midi-lights-dark");
  m.inject("in:kb", {0x90, 60, 100});
  check(L->lit(false) && !L->lit(true), "a note comes in: the In light");
  frames(1);
  shot("midi-lights-in");
  m.inject("in:kb", {0x80, 60, 0});
  frames(40);
  check(!L->lit(false), "and it goes out again");
  frames(60);
  frames(60);
  check(drawn == 0, "nothing comes in: not one picture is drawn for the lights (" + std::to_string(drawn) + ")");
  A->midiLight(true);
  check(L->lit(true), "something goes out: the Out light");
  frames(40);
  R.run("view.midiio");
  frames(10);
  check(L->hidden() && P.text("ui.hide.transport.midi") == "1", "View > MIDI In / Out Display off: gone from the bar");
  A->hideControl("transport.midi", false);
  frames(10);
  check(!L->hidden() && P.flag("view.midiio"), "brought back with the bar's own Show again: the menu's switch is on too");
  A->hideControl("transport.midi", true);
  frames(10);
  check(L->hidden() && !P.flag("view.midiio"), "and hidden there: off in the menu");
  R.run("view.midiio");
  frames(10);
  check(!L->hidden(), "on again");
  m.unplug("Keystation 49");
  frames(30);
  check(L->hidden(), "the keyboard is unplugged: the lights go");

  // ---- MPE Input in the song
  int inst = -1;
  for (int i = 0; i < (int)S->tracks.size() && inst < 0; ++i) if (hub.model().tracks()[i].inst && !hub.model().tracks()[i].drum) inst = i;
  if (inst < 0) inst = 0;
  S->editTrack(inst, "test", [](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst("saw"))); return true; });
  A->edited(true);
  A->selectTrack(inst);
  frames(5);
  const std::string id = S->tracks[inst].id;
  auto voices = [&] {
    const fm::Value N = S->sceneLive(48000, "").get("nodes");
    int n = 0, others = 0;
    for (size_t i = 0; i < N.size(); ++i) (N.at(i).get("id").str() == id ? n : others) += (int)N.at(i).get("npmpe").num();
    return others ? -1 : n;
  };
  m.plug({"in:roli", "Seaboard Block", "ROLI", true, false}, {});
  frames(10);
  check(voices() == 0, "MPE off: the scene is as before");
  R.run("midi.mpe");
  frames(10);
  check(voices() == 8, "MPE Input on: the selected instrument track has a voice for each finger, no other track");
  std::vector<std::string> heard;
  A->onPlayedExpr = [&](const std::string& t, int p, char kind, float v, double) { heard.push_back(t + (kind == 'b' ? " bend " : kind == 's' ? " slide " : " press ") + std::to_string(p) + " " + std::to_string((int)std::lround(v * 100))); };
  m.inject("in:roli", {0x91, 60, 100});
  m.inject("in:roli", {0xE1, 0, 80});
  m.inject("in:roli", {0xD1, 127});
  check(heard.size() == 2 && heard[0] == id + " bend 60 1200" && heard[1] == id + " press 60 100", "a finger that slides an octave up and presses is what a recording gets");
  m.inject("in:roli", {0x81, 60, 0});
  A->onPlayedExpr = nullptr;
  R.run("midi.mpe");
  frames(10);
  check(voices() == 0, "MPE Input off: the voices are gone");

  // ---- a finger's bend and pressure in the recorded note
  {
    files::NoteRec N;
    N.begin(100, false, 0, 0);
    N.noteOn(id, 64, 0.8, 100, 0);
    for (int i = 0; i <= 100; ++i) N.expr(id, 64, 'b', i / 100.0 * 2, 101 + i / 100.0, 0);  // from the second beat: two semitones up in a straight line
    for (int i = 0; i <= 100; ++i) N.expr(id, 64, 'p', 0.5, 100 + i / 50.0, 0);
    N.noteOn(id, 67, 0.8, 100, 0);
    N.noteOff(id, 67, 104, 0);
    N.noteOff(id, 64, 104, 0);
    N.write(*S, true, 104, 0);
    N.finish(*S, "Record");
    fm::Value x;
    int notes = 0, plain = 0;
    const fm::Value v = S->value().get("tracks").at(inst).get("clips");
    for (size_t i = 0; i < v.size(); ++i) {
      const fm::Value ns = v.at(i).get("notes");
      if (v.at(i).get("start").num() + v.at(i).get("len").num() <= 100) continue;
      for (size_t k = 0; k < ns.size(); ++k) {
        const int p = (int)ns.at(k).get("p").num();
        if (p != 64 && p != 67) continue;
        ++notes;
        if (p == 64) x = ns.at(k).get("nex");
        else if (!ns.at(k).get("nex").isObj()) ++plain;
      }
    }
    const fm::Value ps = x.get("ps"), pp = x.get("pp");
    check(notes == 2 && plain == 1, "two notes are recorded, the one nobody bent is plain (" + std::to_string(notes) + ")");
    check(ps.size() >= 3 && ps.size() <= 6, "a straight slide keeps few points (" + std::to_string(ps.size()) + ")");
    check(ps.size() && ps.at(0).at(1).num() == 0 && std::fabs(ps.at(ps.size() - 1).at(0).num() - 1) < 1e-6 && std::fabs(ps.at(ps.size() - 1).at(1).num() - 2) < 0.02, "it starts unbent and ends two semitones up");
    check(pp.size() == 2 && std::fabs(pp.at(0).at(1).num() - 0.5) < 1e-3, "an even press is two points (" + std::to_string(pp.size()) + ")");
  }
  return gFails;
}
