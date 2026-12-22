// Fortuan Native: a Push 1 on the whole app (AppCore, the real song, the test clock), not on a made-up model: every knob,
// button and pad must reach the song on the screen. Run by fortuan_native_ctl_test.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/song_link.h"
#include "ctl/controllers.h"
#include "ctl/push1.h"
#include "devices/catalog.h"
#include "json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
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
  std::printf("%s app: %s\n", ok ? "ok  " : "FAIL", what.c_str());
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

int pushAppChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/state", ec);
  fs::create_directories(out + "/state");
  AppHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1200, H = 800;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H));
  double now = 0;
  auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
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
  auto cc = [&](int n, int v) { m.inject("in:p1", {0xB0, (uint8_t)n, (uint8_t)v}); };
  auto press = [&](int n) { cc(n, 127); cc(n, 0); frames(2); };
  auto touch = [&](int k, bool on) { m.inject("in:p1", {0x90, (uint8_t)k, (uint8_t)(on ? 127 : 0)}); };
  auto pad = [&](int i, bool on) { m.inject("in:p1", {(uint8_t)(on ? 0x90 : 0x80), (uint8_t)(36 + i), (uint8_t)(on ? 100 : 0)}); };
  auto undoSteps = [&] { return S->history().undoSteps().size(); };
  auto value = [&](const std::string& pid) { return song::findKnob(S->value().get("tracks"), pid).value; };

  // ---- tracks: both ways
  press(Row1 + 1);
  check(A->selTrack == 1, "an upper button selects the track in the app");
  A->selectTrack(2);
  frames(3);
  check(p->button(Row1 + 2) == kGreen && has(p->lcd()[3], S->tracks[2].name.substr(0, 6)), "a track clicked in the app shows on the Push");
  press(Row1 + 1);
  press(Row2 + 1);
  check(A->armTrack == S->tracks[1].id && p->button(Row2 + 1) == kPadRed, "a lower button arms the track in the app");
  press(Row2 + 1);
  check(A->armTrack.empty(), "and disarms it");

  // ---- the instrument's knobs (the song's first instrument is the Drum kit, whose dials belong to the pad picked in the app)
  S->editTrack(1, "test", [](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst("saw"))); return true; });
  A->edited(true);
  frames(3);
  const auto ds = app->controllers()->hub().model().devices(1);
  check(ds.size() >= 2 && ds[1].params.size() >= 2, "the track's devices are on the Push");
  if (ds.size() < 2 || ds[1].params.size() < 2) return gFails;
  const std::string k0 = ds[1].params[0], k1 = ds[1].params[1];
  check(has(p->lcd()[3], ds[1].name.substr(0, 8)), "the display names the instrument (" + p->lcd()[3].substr(17, 16) + ")");
  auto normOf = [&](const std::string& id) { return app->controllers()->hub().model().param(id).norm; };
  const double v0 = value(k0);
  const int dir = normOf(k0) > .5 ? 127 : 1;  // away from the end it stands at
  size_t u0 = undoSteps();
  touch(0, true);
  for (int i = 0; i < 30; ++i) { cc(Enc0, dir); if (i % 7 == 0) frames(1); }
  frames(2);
  const double v1 = value(k0);
  check(std::fabs(v1 - v0) > 1e-9, "turning a knob changes the song (" + std::to_string(v0) + " to " + std::to_string(v1) + ")");
  touch(0, false);
  frames(2);
  check(undoSteps() == u0 + 1, "one turn is one undo step (" + std::to_string(undoSteps() - u0) + ")");
  press(Undo);
  check(std::fabs(value(k0) - v0) < 1e-9, "Undo on the Push takes the turn back");
  cc(Shift, 127); press(Undo); cc(Shift, 0);
  check(std::fabs(value(k0) - v1) < 1e-9, "Shift + Undo brings it back");
  u0 = undoSteps();
  cc(Enc0 + 1, normOf(k1) > .5 ? 120 : 8);
  frames(60);
  check(undoSteps() == u0 + 1, "a knob without touch closes its step by itself");
  cc(Enc0 + 1, normOf(k1) > .5 ? 120 : 8);
  frames(60);
  check(undoSteps() == u0 + 2, "so the next turn is a step of its own");

  // ---- volume, pan, master, Mixer
  press(Volume);
  check(!A->mixer()->hidden(), "Volume opens the Mixer");
  const double vol = S->tracks[0].vol;
  touch(0, true); cc(Enc0, 127 - 9); frames(2); touch(0, false); frames(2);
  check(S->tracks[0].vol < vol, "a knob moves the track's volume");
  A->toggleMixer(); frames(2);
  press(Volume);
  press(p1::Pan);
  touch(2, true); cc(Enc0 + 2, 20); frames(2); touch(2, false); frames(2);
  check(S->tracks[2].pan > 0.1, "Pan: a knob moves the track's pan");
  const double mdb = S->masterDb;
  u0 = undoSteps();
  cc(Shift, 127); cc(Swing, 120); frames(1); cc(Swing, 120); cc(Shift, 0); frames(60);
  check(S->masterDb < mdb - 0.5 && undoSteps() == u0 + 1, "Shift + Swing knob: the master volume, one step");
  press(Mute); press(Row2);
  check(S->tracks[0].mute, "the lower row mutes in the app");
  press(Row2); press(Mute);
  press(p1::Device);

  // ---- key, metronome, transport
  A->pianoRoll()->setKey(9, 2);
  frames(3);
  check(app->controllers()->hub().model().scaleName() == "minor" && p->padPitch(0, 0) % 12 == 9, "the pads follow the piano roll's key");
  press(Scales); cc(Enc0, 1); cc(Enc0, 1); cc(Enc0, 1); frames(2); press(Scales);
  check(A->pianoRoll()->root == 10, "the key set on the Push is the piano roll's too");
  press(Metro);
  check(app->frame().prefs.flag("midi.metronome"), "Metronome");
  press(Metro);
  press(Play);
  check(A->playing() && p->button(Play) == kLit, "Play");
  A->togglePlay(); frames(3);
  check(p->button(Play) == kDim, "stopped in the app: the light follows");

  // ---- pads reach Capture
  press(Row1 + 1);
  const size_t heard = midiwin::hub().ring.notes().size();
  pad(0, true); pad(0, false);
  check(midiwin::hub().ring.notes().size() == heard + 1, "notes played on the pads can be captured");

  // ---- Session: launch, stop
  const std::string sc = S->addScene("One");
  S->newSlotClip(S->tracks[1].id, sc, 4);
  A->edited(true);
  frames(5);
  press(p1::Session);
  check(p->pad(56 + 1) != 0 && p->pad(56) == 0, "Session: the clip lights its pad");
  pad(56 + 1, true); pad(56 + 1, false); frames(5);
  const song::LaunchState* st = A->launcher().state(S->tracks[1].id);
  check(st && (st->playing == sc || st->queued == sc) && A->playing(), "its pad launches it");
  A->stop(); frames(5);
  press(p1::Session);

  // ---- the browser: a new instrument track, an effect, presets tried and kept
  const size_t nT = S->tracks.size();
  press(AddTrack);
  check(p->page() == Push1::Page::Browser && has(p->lcd()[0], "Instrument") && has(p->lcd()[1], "As a new track"), "Add Track lists the instruments");
  press(p1::Select);
  check(S->tracks.size() == nT + 1, "Select adds the instrument as a track");
  const int t = A->selTrack;
  check(S->trackValue(t).get("inst").isObj(), "and the new track is selected");
  press(AddFx);
  press(p1::Select);
  check(S->trackValue(t).get("fx").size() == 1, "Add Effect puts an effect on it");
  press(Row1 + 1);
  press(p1::Device);
  if (p->page() != Push1::Page::Device) press(p1::Device);
  cmds::addEffect(*app, 1, "comp");
  frames(3);
  press(Right);
  check(has(p->lcd()[3], "Compress"), "the arrows step to the effect");
  const std::string before = fm::json::toText(S->trackValue(1).get("fx"));
  u0 = undoSteps();
  press(Browse);
  std::printf("     %s\n     %s\n", p->lcd()[0].c_str(), p->lcd()[1].c_str());
  for (int i = 0; i < 3; ++i) { for (int k = 0; k < 4; ++k) cc(Enc0 + 4, 1); frames(3); }
  check(fm::json::toText(S->trackValue(1).get("fx")) != before, "Browse: the presets are heard while choosing");
  press(Browse);
  check(fm::json::toText(S->trackValue(1).get("fx")) == before && undoSteps() == u0, "left without Select: the sound as it was, no undo step");
  press(Browse);
  for (int k = 0; k < 8; ++k) cc(Enc0 + 4, 1);
  frames(3);
  press(p1::Select);
  check(fm::json::toText(S->trackValue(1).get("fx")) != before && undoSteps() == u0 + 1, "Select keeps the preset, one undo step");
  app->controllers()->hub().setMidi(nullptr);
  return gFails;
}
