// Fortuan Native: a Push 1 on the whole app (AppCore, the real song, the test clock), not on a made-up model: every knob,
// button and pad must reach the song on the screen. Run by fortuan_native_ctl_test.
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
#include "ctl/push_view.h"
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

  // ---- tracks: both ways
  press(Row2 + 1);
  check(A->selTrack == 1, "a lower button selects the track in the app");
  A->selectTrack(2);
  frames(3);
  check(p->glows(Row2 + 2) && has(p->lcd()[0], S->tracks[2].name.substr(0, 6)), "a track clicked in the app shows on the Push");
  press(Row2 + 1);
  press(Row1 + 1);
  check(A->armed(S->tracks[1].id) && p->button(Row1 + 1) == kRed, "an upper button arms the track in the app");
  press(Row1 + 1);
  check(A->armedTracks().empty(), "and disarms it");

  // ---- the instrument's knobs (the song's first instrument is the Drum kit, whose dials belong to the pad picked in the app)
  S->editTrack(1, "test", [](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst("saw"))); return true; });
  A->edited(true);
  frames(3);
  {  // "Instrument" has "rum" in it: Ilja's Push showed the drum pads for Soft keys
    const std::string was = S->tracks[1].name;
    auto named = [&](const char* n) { S->editTrack(1, "test", [&](fm::Value& t) { t = fm::objWith(t, fm::key("name"), fm::Value::str(n)); return true; }); return app->controllers()->hub().model().tracks()[1].drum; };
    check(!named("Instrument") && !named("Drums"), "a synth is played as notes, whatever its track is called");
    named(was.c_str());
    A->edited(true);
    frames(2);
  }
  const auto ds = app->controllers()->hub().model().devices(1);
  check(ds.size() >= 2 && ds[1].params.size() >= 2, "the track's devices are on the Push");
  if (ds.size() < 2 || ds[1].params.size() < 2) return gFails;
  const std::string k0 = ds[1].params[0], k1 = ds[1].params[1];
  check(has(p->lcd()[0], ds[1].name.substr(0, 8)), "the display names the instrument (" + p->lcd()[0].substr(17, 16) + ")");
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
  press(Mute); press(Row1);
  check(S->tracks[0].mute, "the upper row mutes in the app");
  press(Row1); press(Mute);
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
  check(A->playing() && p->glows(Play), "Play");
  A->togglePlay(); frames(3);
  check(!p->glows(Play) && p->button(Play) == kFull, "stopped in the app: the light follows");

  // ---- pads reach Capture
  press(Row2 + 1);
  const size_t heard = midiwin::hub().ring.notes().size();
  pad(0, true); pad(0, false);
  check(midiwin::hub().ring.notes().size() == heard + 1, "notes played on the pads can be captured");

  auto shot = [&](const std::string& file) {
    frames(4);
    SkPixmap px;
    SkFILEWStream f((out + "/" + file).c_str());
    if (surf->peekPixels(&px)) SkPngEncoder::Encode(&f, px, {});
  };

  // ---- Session is Live: the parts of the song under the display, the tracks against them on the pads
  {
    song::LivePlay& L = A->livePlay();
    const int T = 1, row = 56 - 8 * T, bar = 4;  // the second track: the second row from the top
    const std::string track = S->tracks[T].id;
    std::vector<std::string> old;
    for (auto& t : S->tracks) for (auto& c : t.clips) old.push_back(c.id);
    if (!old.empty()) S->deleteClips(old);
    const char* names[] = {"Verse", "Chorus", "Break"};
    for (int k = 0; k < 3; ++k) S->addSection(names[k], k * bar, bar);
    for (int k : {0, 1}) S->addMidiClip(T, k * bar, bar);
    int Z = 0;  // another track for clips with notes, in the Break alone
    while (Z == T || S->tracks[Z].kind == "audio" || S->tracks[Z].group || S->tracks[Z].bus) ++Z;
    const int rowZ = 56 - 8 * Z;
    S->addMidiClip(Z, 2 * bar, bar);
    A->edited(true);
    A->locate(0);
    frames(5);
    // the waves of the key and of Scales pass over the pads for up to 0.35 s of real time
    std::this_thread::sleep_for(std::chrono::milliseconds(450));
    frames(3);
    for (int i = 0; i < 600 && p->moving(); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }  // and a picture runs to its end
    auto until = [&](const std::function<bool()>& f) {
      for (int i = 0; i < 600 && !f(); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }
      return f();
    };
    auto st = [&](int i) { return (int)p->padLight(i).step; };
    check(!L.on() && !p->glows(p1::Session), "Live is off, Session rests");
    press(p1::Session);
    check(L.on() && p->mode() == Push1::Mode::Session && p->glows(p1::Session), "Session switches Live on and glows");
    check(has(p->lcd()[3], "Verse") && has(p->lcd()[3], "Chorus") && has(p->lcd()[3], "Break") && has(p->lcd()[3], "+"),
          "the names of the parts stand above their buttons (" + p->lcd()[3] + ")");
    check(p->button(Row1) == kGreen && p->button(Row1 + 1) == kAmberDim && p->button(Row1 + 3) == kAmberDim && p->button(Row1 + 4) == kOff, "the part you are in is green, + is the last button");
    check(st(row) == 7 && st(row + 1) == 3 && st(row + 2) == 0 && st(row + 3) == 0, "a pad is lit where the track has a clip, full where it plays (" + std::to_string(st(row)) + " " + std::to_string(st(row + 1)) + " " + std::to_string(st(row + 2)) + " " + std::to_string(st(rowZ)) + " " + std::to_string(st(rowZ + 2)) + ")");
    check(st(rowZ) == 1 && st(rowZ + 2) == 3, "a track with nothing in the playing part: its pad is grey");
    ui::View* pushWin = app->controllers()->openPush();
    shot("push-live.png");
    if (pushWin) app->ui().closeLayer(pushWin);

    press(Row1);
    check(until([&] { return A->playing(); }) && L.part() == S->sections[0].id, "a part's button starts it while the song stands");
    press(Row1 + 1);
    check(L.waiting() == S->sections[1].id && has(p->lcd()[3], ">Chorus") && has(p->lcd()[0], ">Chorus"), "another one waits, the display says so (" + p->lcd()[0] + ")");
    std::set<int> pads, buttons;
    until([&] { pads.insert(st(row + 1)); buttons.insert(p->button(Row1 + 1)); return L.part() == S->sections[1].id; });
    check(pads.count(10) && pads.count(0) && buttons.count(kYellow) && buttons.count(kOff), "its pads and its button blink meanwhile");
    frames(3);
    check(L.part() == S->sections[1].id && p->button(Row1 + 1) == kGreen && st(row + 1) == 7 && st(row) == 3, "then it plays");
    pad(row + 2, true); pad(row + 2, false); frames(2);
    check(L.waiting() == S->sections[2].id, "a pad chooses its part too, also a dark one");
    pad(row + 2, true); pad(row + 2, false); frames(2);
    check(L.waiting().empty(), "again: it doesn't take over");

    press(RateHi - T);
    check(L.held(track) && p->button(RateHi - T) == kGreen && p->button(RateHi) == kAmberDim, "the button at the end of a row holds its track");
    const uint32_t col = S->tracks[T].color & 0xffffff;
    check(st(row + 1) == 10 && p->padLight(row + 1).rgb != col, "a held track is pale in its part");
    L.setWhen("beat");
    press(Row1 + 2);
    until([&] { return L.part() == S->sections[2].id; });
    frames(3);
    check(st(row + 1) == 10 && st(row + 2) == 0 && st(rowZ + 2) == 7, "the others go on without it");
    press(RateHi - T);
    check(!L.held(track), "again: it goes with the others");
    A->livePlay().launch(S->sections[0].id, A->beatNow());
    frames(2);
    check(until([&] { return p->button(Row1) == kGreen; }), "a part chosen in the app shows on the Push");
    L.setWhen("bar");

    press(p1::Mute);
    press(Row1 + T);
    check(S->tracks[T].mute && has(p->lcd()[3], "mute"), "after Mute the upper row mutes tracks");
    press(Row1 + T);
    press(p1::Mute);

    press(Row1 + 3);
    check(S->sections.size() == 4 && has(p->lcd()[3], "8 empty bars"), "+ makes a new part beside the song (" + p->lcd()[3].substr(0, 40) + ")");
    cc(Shift, 127); press(Row1 + 4); cc(Shift, 0); frames(2);
    check(S->sections.size() == 5 && has(p->lcd()[3], "a copy"), "Shift and + copy the playing one");
    for (int k = 0; k < 6; ++k) press(Row1 + (int)S->sections.size() - (S->sections.size() > 7 ? (int)S->sections.size() - 7 : 0));
    check(S->sections.size() == 11, "a new part stays in sight, + beside it (" + std::to_string(S->sections.size()) + ")");
    press(Left); press(Left);
    frames(2);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    check(p->button(Row1) == kGreen, "Left and Right move along the parts");

    press(Note);
    check(L.on() && p->mode() != Push1::Mode::Session && p->glows(p1::Session), "Note: the pads play notes, Live goes on");
    press(p1::Session);
    check(L.on() && p->mode() == Push1::Mode::Session, "Session: the parts again");
    A->liveNext = {"Encore Song", "ready", true, false};  // (core/set_list.h says it; the set itself is tested by set_list_test)
    check(until([&] { return has(p->lcd()[2], "Next song: Encore Song") && has(p->lcd()[2], "ready, Shift+Session"); }), "the next song of the set list is on the display (" + p->lcd()[2] + ")");
    shot("push-live-set.png");
    A->liveNext = {};
    check(until([&] { return !has(p->lcd()[2], "Next song"); }), "without one the line is empty");
    press(p1::Session);
    check(!L.on() && p->mode() != Push1::Mode::Session && A->playing(), "and once more: Live is off, the song plays on");
    press(p1::Stop);
    frames(3);
    check(!A->playing(), "Stop");
    while (S->sections.size() > 3) S->removePart((int)S->sections.size() - 1);  // the rest of the test writes past the song's end
    A->edited(true);
  }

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
  press(Row2 + 1);
  press(p1::Device);
  if (p->page() != Push1::Page::Device) press(p1::Device);
  cmds::addEffect(*app, 1, "comp");
  frames(3);
  press(Right);
  check(has(p->lcd()[0], "Compress"), "the arrows step to the effect");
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

  // ---- Chord Match's presets on the pads: hold Note (the hub runs on the real clock: a hold is really held)
  auto wait = [&](int ms) {
    for (int i = 0; i < ms; i += 10) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); frames(1); }
  };
  midiwin::Hub& ch = midiwin::hub();
  const int own0 = (int)ch.cm.own.size();
  press(p1::Device);
  press(Note);
  check(p->mode() != Push1::Mode::Chord && !p->setsOpen(), "a tap on Note stays a tap");
  cc(Note, 127); wait(320);
  check(p->setsOpen() && has(p->lcd()[0], "My sets") && has(p->lcd()[0], "Soul/Jz"), "holding Note names the groups on the display");
  check(p->pad(56 + 2) != 0 && p->pad(48 + 3) != 0 && p->pad(48 + 4) == 0, "twelve groups light the top two pad rows");
  pad(56 + 2, true); pad(56 + 2, false); frames(2);
  check(p->pad(56 + 2) == colorOf(midiwin::padGroupColor(2) & 0xffffff) && p->pad(40) != 0 && p->pad(40 + 7) != 0, "a group pad opens it: its eight presets below");
  pad(40 + 3, true); pad(40 + 3, false); frames(2);
  check(ch.cm.selected() == own0 + 3 && p->pad(40 + 3) == kPadGreen && p->mode() == Push1::Mode::Chord, "a preset pad loads it, in green, and turns Chord Match on");
  std::printf("     %s\n     %s\n     %s\n     %s\n", p->lcd()[0].c_str(), p->lcd()[1].c_str(), p->lcd()[2].c_str(), p->lcd()[3].c_str());
  const size_t h0 = ch.ring.notes().size();
  pad(0, true); frames(1);
  check(ch.cm.cur() == 0 && p->pad(0) == kPadGreen, "the bottom row plays its chords");
  pad(0, false); frames(1);
  (void)h0;
  cc(Shift, 127); pad(40 + 5, true); pad(40 + 5, false); cc(Shift, 0); frames(1);
  check(ch.cm.pinned(own0 + 5) && ch.cm.selected() == own0 + 3, "Shift + a preset makes it a favourite");
  for (int i = 0; i < 2; ++i) cc(Enc0 + 1, 1);
  check(ch.cm.selected() == own0 + 4, "knob 2: the next preset");
  for (int i = 0; i < 2; ++i) cc(Enc0, 1);
  check(ch.cm.selected() == own0 + 8 && has(p->lcd()[0], std::string(1, kSelGlyph) + "Soul"), "knob 1: the next group");
  app->controllers()->openPush();
  shot("push-presets.png");
  cc(Note, 0); frames(2);
  check(!p->setsOpen() && p->mode() == Push1::Mode::Chord && ch.cm.selected() == own0 + 8, "let go: the pads play the preset");
  cc(Note, 127); wait(320); cc(Note, 0); frames(2);
  check(p->mode() == Push1::Mode::Chord, "a hold alone switches nothing");
  ch.prefs->set("cmb.padPage", frame::Json("grid"));
  ch.showPresetsOnPads(true); frames(2);
  check(p->setsOpen() && p->pad(0) != 0 && has(p->lcd()[3], "Knob 2 Preset"), "from the menu, everything at once: every pad a preset");
  press(OctDn);
  check(p->pad(63) != 0 && p->pad(7) != 0, "Octave scrolls the page");
  pad(56, true); pad(56, false); frames(1);
  press(Note);
  check(!p->setsOpen() && p->mode() == Push1::Mode::Chord, "Note closes it");
  ch.prefs->set("cmb.padPage", frame::Json("groups"));

  // ---- a pad's own colour, effect and brightness, kept in the preset
  ch.cm.load((int)ch.cm.own.size() + 1);
  frames(2);
  const std::string base = ch.cm.current().name;
  midiwin::PadStyle ps;
  ps.color = midiwin::padColours()[0].first;
  ch.cm.setPadStyle(63, ps);
  ch.repaintPush();
  check(ch.cm.current().name == "My " + base && p->padLight(63).rgb == 0xff4d4d, "a chord pad's own colour shows on the Push; a built-in preset becomes yours first");
  ch.cm.setPadStyle(0, ps);
  ch.repaintPush();
  check(p->padLight(0).rgb == 0xff4d4d && p->padLight(0).step >= 7, "a note pad with its own colour stands out (" + std::to_string(p->padLight(0).step) + ")");
  ps.bright = 2;
  ch.cm.setPadStyle(0, ps);
  ch.repaintPush();
  check(p->padLight(0).step <= 3, "Low brightness dims it");
  auto seen = [&](int fx, int i) {
    midiwin::PadStyle q;
    q.fx = fx;
    ch.cm.setPadStyle(i, q);
    ch.repaintPush();
    std::set<int> v;
    for (int k = 0; k < 60; ++k) { std::this_thread::sleep_for(std::chrono::milliseconds(18)); frames(2); v.insert(fx == 1 ? (int)p->padLight(i).rgb : p->padLight(i).step); }
    return v;
  };
  const auto rain = seen(1, 1), breath = seen(3, 2), flash = seen(6, 3);
  check(rain.size() >= 3, "Rainbow walks through the hues (" + std::to_string(rain.size()) + ")");
  check(breath.size() >= 3, "Breathe rises and falls in steps (" + std::to_string(breath.size()) + ")");
  check(flash.size() == 2 && flash.count(0), "Flash goes on and off");
  ch.saveCmb();
  {
    midiwin::Hub again;
    again.bind(*ch.prefs);
    check(again.cm.current().pads.size() == 5 && again.cm.padStyle(63).color == midiwin::padColours()[0].first && again.cm.padStyle(2).fx == 3, "the looks come back from the settings");
  }

  // ---- the right-click on a pad, in the Push window and in the Chord Match window
  ui::Window& win = app->controllers()->window();
  auto layerNamed = [&](const std::string& n) -> ui::View* {
    for (ui::View* l : win.layers()) if (l->describe() == n) return l;
    return nullptr;
  };
  ui::View* pw = layerNamed("Push 1");
  frames(3);
  const size_t before2 = win.layers().size();
  if (pw) {
    ctl::PushPicture* q = static_cast<PushView*>(pw)->picture();
    const SkRect r = q->winRect(), k = q->rectOf(*pushControl("pad92"));  // top left: a chord
    for (auto e : {PointerEvent::Down, PointerEvent::Up}) app->pointer({e, r.left() + k.centerX() * q->winScale(), r.top() + k.centerY() * q->winScale(), 1, 1, 0});
  }
  shot("push-pad-menu.png");
  check(pw && win.layers().size() == before2 + 1, "a right-click on a pad of the Push window opens its menu");
  while (win.layers().size() > before2) win.closeLayer(win.layers().back());
  if (pw) win.closeLayer(pw);
  midiwin::openChordMatch(win, ch);
  shot("chord-pads.png");
  while (win.layers().size()) win.closeLayer(win.layers().back());

  // ---- the blue box: the selected track's header, the device on the knobs, the bank's strips in the Mixer
  {
    auto marked = [&] {
      std::string r;
      for (auto* d : app->devicesDock()->chain()->panels()) r += d->mark() ? "#" : ".";
      return r;
    };
    auto strips = [&] {
      std::string r;
      for (auto* m : A->mixer()->strips()) r += m->mark() ? (m->mark() & ui::View::MarkLeft ? "-" : "#") : ".";
      return r;
    };
    if (p->mode() == Push1::Mode::Chord) p->setChordMatch(false);
    if (p->page() != Push1::Page::Device) press(p1::Device);
    press(Row2);
    frames(3);
    check(A->markedTrack() == S->tracks[0].id, "the blue box is on the header of the track the Push works on");
    press(Row2 + 1);
    frames(3);
    check(A->markedTrack() == S->tracks[1].id && marked().find('#') != std::string::npos, "and on the device its knobs turn (" + marked() + ")");
    const std::string one = marked();
    press(p1::Right);
    frames(3);
    check(marked().size() < 2 || marked() != one, "Right: the box goes to the next device (" + marked() + ")");
    for (auto* d : app->devicesDock()->chain()->panels())
      if (d->mark()) check(d->winRect().right() <= win.size().width() && d->winRect().left() >= 0, "which scrolls into view");
    press(p1::Left);
    frames(3);
    shot("push-box-device.png");
    press(Volume);
    frames(30);
    check(strips().substr(0, 2) == "#-" && marked().find('#') == std::string::npos, "Volume: one box round the bank's strips in the Mixer (" + strips() + ")");
    shot("push-box-mixer.png");
    press(Volume);
    frames(30);
  }

  // ---- the Presets window follows the list on the Push, and the other way round
  {
    press(p1::Browse);
    frames(3);
    auto* pl = static_cast<ctl::PushList*>(layerNamed("Push list"));
    check(pl && pl->mark(), "Browse: the Presets window opens, with the blue box");
    if (pl) {
      auto* col = pl->column(2);
      p->listPick(1, 1);  // the compressor: it has presets
      p->listPick(2, 0);
      frames(3);
      const int at = col->picked();
      press(p1::Down);
      frames(3);
      check(col->rows() > 1 && at == 0 && col->picked() == 1, "the row follows the Push");
      shot("push-presets-window.png");
      const SkRect w = col->winRect(), r = col->rowRect(0);
      app->pointer({PointerEvent::Down, w.left() + 30, w.top() + r.centerY(), 0, 1, 0});
      app->pointer({PointerEvent::Up, w.left() + 30, w.top() + r.centerY(), 0, 1, 0});
      frames(3);
      check(p->listAt()[2] == 0 && p->listKind() == 2, "a click on a row moves the Push");
    }
    press(p1::Browse);
    frames(3);
    check(!layerNamed("Push list"), "the same button again closes it");
    press(AddTrack);
    frames(3);
    shot("push-add-track.png");
    check(p->pad(56) == kWhite || p->pad(59) == kWhite, "Add Track: the lists are on the pads, the picked row white");
    pad(56 + 3 - 16, true);  // the second list, third row
    pad(56 + 3 - 16, false);
    frames(3);
    check(p->listAt()[1] == 2 && p->listLevel() == 1 && p->pad(56 + 3 - 16) == kWhite, "a pad picks its row");
    auto* add = static_cast<ctl::PushList*>(layerNamed("Push list"));
    check(add && add->column(1)->picked() == 2, "and so does the window");
    const size_t n = S->tracks.size();
    press(p1::Select);
    frames(6);
    check(S->tracks.size() == n + 1 && !layerNamed("Push list"), "Select adds the track and the window goes");
    check(A->markedTrack() == S->tracks[(size_t)A->selTrack].id, "the box goes to the new track");
  }

  // ---- Double, Fixed Length, Track, User; Shift + Automation, Clip and Master; the step lane's pages
  {
    auto shifted = [&](int n) { cc(Shift, 127); cc(n, 127); cc(n, 0); cc(Shift, 0); frames(2); };
    if (p->page() != Push1::Page::Device) press(p1::Device);
    S->setLoop(false, 0, 4);
    cmds::addInstrumentTrack(*app, "drums");
    frames(5);
    S = A->song();
    const int t = A->selTrack;
    const std::string id = S->tracks[(size_t)t].id;
    auto clips = [&]() -> const std::vector<song::Clip>& { return S->tracks[(size_t)S->trackIndex(id)].clips; };
    A->locate(0);
    const std::string c = S->addMidiClip(t, 0, 8);
    std::vector<song::Song::ENote> ns(2);
    ns[0].p = 36; ns[0].s = 0; ns[0].l = .5; ns[0].v = .8f;
    ns[1].p = 38; ns[1].s = 7; ns[1].l = 4; ns[1].v = .8f;  // it hangs over the clip's end
    S->setClipNotes(c, ns, false);
    S->setClipEdges(c, 0, 8, false);  // the clip grew for the long note: back to two bars
    A->edited(true);
    frames(3);
    size_t u = undoSteps();
    press(p1::Double);
    auto got = S->clipNotes(c);
    check(clips().size() == 1 && clips()[0].len == 16 && got.size() == 4 && undoSteps() == u + 1, "Double: the clip is twice as long with its notes again, one undo step (" + S->undoLabel() + ")");
    bool in = got.size() == 4;
    for (auto& n : got) in &= n.s + n.l <= 16 + 1e-9 && !(n.s < 8 && n.s + n.l > 8 + 1e-9);
    check(in && has(p->lcd()[3], "4 bars now"), "a note over the end is cut there; the display says the new length: " + p->lcd()[3]);
    if (p->mode() == Push1::Mode::Drum) {
      press(OctUp);
      check(p->stepPage() == 1 && has(p->lcd()[3], "Steps 33-64"), "Octave Up: steps 33 to 64");
      pad(56 + 2, true); pad(56 + 2, false); frames(2);
      bool at = false;
      for (auto& n : S->clipNotes(c)) at |= std::fabs(n.s - 8.5) < 1e-6;
      check(at, "a tap there puts a note into the third bar");
      app->controllers()->openPush();
      shot("push-steps.png");
      while (win.layers().size()) win.closeLayer(win.layers().back());
      press(OctDn);
      A->undo();
      frames(2);
    } else check(false, "a drum kit is in drum mode");
    S->addMidiClip(t, 20, 4);
    A->edited(true);
    frames(2);
    u = undoSteps();
    press(p1::Double);
    check(undoSteps() == u && has(p->lcd()[3], "No room"), "another clip follows: nothing is covered, the display says why");

    // the clip page
    A->undo();
    frames(2);
    shifted(p1::Clip);
    u = undoSteps();
    touch(1, true);
    for (int i = 0; i < 8; ++i) cc(Enc0 + 1, 1);
    frames(2);
    touch(1, false);
    frames(2);
    check(p->page() == Push1::Page::Clip && clips()[0].len == 20 && undoSteps() == u + 1, "Shift + Clip, knob 2: 4 beats longer in one undo step (" + std::to_string(clips()[0].len) + ")");
    for (int i = 0; i < 4; ++i) cc(Enc0, 1);
    press(p1::Right);
    check(clips()[0].start == 2, "knob 1 moves the clip (" + std::to_string(clips()[0].start) + ")");
    app->controllers()->openPush();
    shot("push-clip.png");
    while (win.layers().size()) win.closeLayer(win.layers().back());
    for (int i = 0; i < 8; ++i) cc(Enc0 + 2, 1);
    frames(2);
    shifted(p1::Clip);
    check(clips().size() == 3 && p->page() == Push1::Page::Device, "knob 3: three repeats (" + std::to_string(clips().size()) + ")");
    S = A->song();
    press(p1::Double);
    check(clips().size() == 6 && has(p->lcd()[3], "6 repeats"), "Double on repeats: as many again");

    // a loop of the launcher
    const std::string sc2 = S->addScene("Two");
    S->newSlotClip(id, sc2, 4);
    A->edited(true);
    A->launcher().launch(id, sc2, A->beatNow());
    frames(5);
    press(p1::Double);
    const song::SlotClip* sl = S->ses.slot(id, sc2);
    check(sl && sl->len == 8 && clips().size() == 6, "Double while a loop is launched: the loop, not the song's clip");
    A->stop();
    frames(5);

    // fixed length
    press(p1::FixedLen);
    check(app->frame().prefs.flag("rec.fixed") && has(p->lcd()[3], "after 4 bars"), "Fixed Length is the Record button's own setting");
    press(p1::FixedLen);
    check(!app->frame().prefs.flag("rec.fixed"), "and off");

    // track, master, automation
    press(p1::Track);
    const double v = S->tracks[(size_t)t].vol;
    touch(0, true); cc(Enc0, 127 - 6); frames(2); touch(0, false); frames(2);
    check(S->tracks[(size_t)S->trackIndex(id)].vol < v, "Track: knob 1 is its volume");
    press(p1::Track);
    A->selectMaster(true);
    cmds::addEffect(*app, A->selTrack, "comp");
    frames(3);
    A->selectMaster(false);
    A->selectTrack(t);
    frames(2);
    shifted(p1::Master);
    const auto mp = app->controllers()->hub().model().masterParams();
    check(A->masterSelected() && mp.size() > 2, "Shift + Master: the Master and its effects (" + std::to_string(mp.size()) + " knobs)");
    if (mp.size() > 1) {
      const double n0 = normOf(mp[1]);
      u = undoSteps();
      touch(1, true);
      for (int i = 0; i < 10; ++i) cc(Enc0 + 1, n0 > .5 ? 126 : 2);
      frames(2); touch(1, false); frames(2);
      check(std::fabs(normOf(mp[1]) - n0) > 1e-3 && undoSteps() == u + 1, "knob 2 turns its effect, one undo step");
    }
    check(p->lcd()[2].find('?') == std::string::npos && has(p->lcd()[0], "Master"), "minus signs are written as such: " + p->lcd()[2]);
    app->controllers()->openPush();
    shot("push-master.png");
    while (win.layers().size()) win.closeLayer(win.layers().back());
    shifted(p1::Master);
    check(!A->masterSelected(), "again: back to the track");
    const auto ar = A->autoRec;
    std::set<std::string> modes;
    for (int i = 0; i < 4; ++i) { shifted(p1::Automation); modes.insert(p->lcd()[3].substr(0, 18)); }
    check(modes.size() == 4 && A->autoRec == ar, "Shift + Automation steps through four modes and round again");

    // MIDI learn
    press(p1::User);
    check(app->controllers()->hub().maps().learnOn() && has(p->lcd()[0], "MIDI learn"), "User: MIDI learn");
    press(p1::User);
    check(!app->controllers()->hub().maps().learnOn() && app->controllers()->hub().maps().all().empty(), "User again: off, nothing learned");
    press(Row2 + 1);
  }

  // ---- the Push editor: the picture, a button chosen by a click, its action and light changed, tried on the Push
  {
    auto* ed = static_cast<ctl::PushEditor*>(app->controllers()->openPushEditor());
    frames(3);
    auto click = [&](const char* id) {
      const SkRect w = ed->picture()->winRect(), r = ed->picture()->rectOf(*ctl::pushControl(id));
      for (auto k : {PointerEvent::Down, PointerEvent::Up}) app->pointer({k, w.left() + r.centerX(), w.top() + r.centerY(), 0, 1, 0});
      frames(3);
    };
    std::string missing;
    for (auto& a : ctl::pushActions())
      if (a.cmd && !app->controllers()->frame().cmds.find(a.cmd)) missing += std::string(" ") + a.cmd;
    check(missing.empty(), "every action that is an app command exists" + missing);
    click("user");
    check(ed->selected() == "user", "a click on the picture chooses the button");
    ctl::PushEntry e;
    e.action = "cmd:view.themeNext";
    e.lights = true;
    e.off = {ctl::PushLight::Steady, 1, 4};
    e.on = {ctl::PushLight::Wave, 4, 4};
    app->controllers()->hub().pushMap().set("all|", "user", e);
    frames(3);
    shot("push-editor.png");
    auto menu = [&](size_t which, const char* file) {  // opens the editor's which-th drop-down
      std::vector<ui::Button*> drops;
      std::function<void(ui::View*)> walk = [&](ui::View* v) {
        if (v->describe().find("\xE2\x96\xBE") != std::string::npos) { drops.push_back(static_cast<ui::Button*>(v)); return; }  // not its label too
        for (auto& c : v->children()) walk(c.get());
      };
      walk(ed);
      const size_t n = win.layers().size();
      if (which < drops.size()) drops[which]->onClick();
      frames(3);
      shot(file);
      const bool ok = win.layers().size() == n + 1;
      while (win.layers().size() > n) win.closeLayer(win.layers().back());
      return ok;
    };
    check(menu(1, "push-editor-actions.png") && menu(2, "push-editor-lights.png"), "the action and light menus open");
    const std::string theme = win.theme().id;
    press(p1::User);
    check(win.theme().id != theme, "the button runs the app's command");
    ed->setLayer("all|shift");
    ed->select("play");
    frames(3);
    shot("push-editor-shift.png");
    ed->setLayer("all|");
    ed->picture()->play = true;
    click("metro");
    bool met = false;  // it glows for a third of every beat: wait for that (the lights run on the real clock)
    for (int i = 0; i < 200 && !met; ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(10)); met = p->glows(Metro) || p->button(Metro) != kFull; }
    check(ed->selected() == "play" && met, "Play it: a click presses the Push's button");
    ed->picture()->play = true;
    click("metro");
    app->controllers()->hub().pushMap().resetAll();
    win.closeLayer(ed);
  }
  // ---- pressing harder on a held pad: a Pressure modulator on the instrument's filter, once
  A->selectTrack(1);
  press(Note);
  frames(3);
  const auto modsOf = [&] { return S->value().get("tracks").at(1).get("mods"); };
  auto pressures = [&] { int n = 0; for (size_t i = 0; i < modsOf().size(); ++i) n += modsOf().at(i).get("type").str() == "prs"; return n; };
  auto lean = [&](int i, int v) { m.inject("in:p1", {0xA0, (uint8_t)(36 + i), (uint8_t)v}); frames(1); };
  if (pressures() == 0) {
    pad(3, true);
    lean(3, 12);
    check(pressures() == 0, "a resting finger adds nothing");
    lean(3, 90);
    lean(3, 110);
    check(pressures() == 1, "a firm press adds one Pressure modulator (" + std::to_string(pressures()) + ", " + std::string(S->value().get("tracks").at(1).get("inst").get("preset").str()) + ", " + std::to_string(p->heldNotes().size()) + " held, " + p->lcd()[3] + ")");
    std::string on;
    for (size_t i = 0; i < modsOf().size(); ++i) if (modsOf().at(i).get("type").str() == "prs") on = std::string(modsOf().at(i).get("routes").at(0).get("pid").str());
    check(on == song::pressureKnob(S->value().get("tracks"), 1) && !on.empty(), "on the knob that suits it: " + on);
    lean(3, 0);
    pad(3, false);
    S->undo();
    A->edited(true);
    frames(2);
    pad(3, true);
    lean(3, 100);
    check(pressures() == 0, "undone, it stays out");
    pad(3, false);
  }

  app->controllers()->hub().setMidi(nullptr);
  check(A->markedTrack().empty(), "the Push goes: no blue box");
  check(!ch.showPresetsOnPads, "the Push goes: its presets page goes with it");
  return gFails;
}
