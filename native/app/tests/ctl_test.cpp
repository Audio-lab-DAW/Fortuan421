// Fortuan Native (task NUI stage 12): headless checks of the controllers: the hub on a virtual MIDI system, generic MIDI and
// MIDI learn, and the Push 1 profile byte for byte (hello, screen lines, pads, buttons, modes, hold menus, arpeggiator,
// browser, pressure, stepped pulses, brightness, goodbye), plus a picture of the app's Push window.
//   fortuan_native_ctl_test --out DIR      (exit code 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <tuple>

#include "core/text.h"
#include "core/ui/view.h"
#include "ctl/hub.h"
#include "frame/store.h"
#include "ctl/push1.h"
#include "ctl/push_help.h"
#include "ctl/push_learn.h"
#include "ctl/push_map.h"
#include "midiwin/midiwin.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ctl;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

// ---- a made-up song: 10 tracks (one drum kit), devices with 12 params, 4 scenes of clips
struct Fake : Model {
  std::vector<CTrack> ts;
  int sel = 0;
  std::map<std::string, double> vals;
  struct N { int t; bool on; int p; float v; };
  std::vector<N> notes;
  std::vector<std::pair<int, float>> press;
  struct M { std::string kind; int t, ch, p; float v; };
  std::vector<M> fingers;   // what MPE played
  std::vector<int> voices;  // the tracks with voices for the fingers
  float bent = 0;
  bool play_ = false, metro = false, mixer = false;
  double beat_ = 0, bpm_ = 120;
  int root = 0;
  std::string sc = "major";
  std::vector<std::pair<int, int>> launched;
  std::vector<std::vector<int>> added;
  int addedKind = -1;
  float lv[10] = {-60, -30, -12, -3, -120, -120, -120, -120, -120, -120};

  Fake() {
    for (int i = 0; i < 10; i++) {
      CTrack t;
      t.id = "t" + std::to_string(i);
      t.name = i == 1 ? "Drums" : "Synth " + std::to_string(i);
      t.rgb = i == 0 ? 0x3d8bff : i == 1 ? 0xff5a3c : 0x40d070;
      t.inst = true;
      t.drum = i == 1;
      ts.push_back(t);
    }
  }
  std::vector<CTrack> tracks() override { return ts; }
  int selectedTrack() override { return sel; }
  void selectTrack(int i) override { sel = i; }
  void setArm(int i, bool on) override { ts[i].arm = on; }
  void setMute(int i, bool on) override { ts[i].mute = on; }
  void setSolo(int i, bool on) override { ts[i].solo = on; }
  CParam param(const std::string& id) override {
    CParam p;
    p.id = id;
    const auto c = id.find(':');
    p.name = id.rfind("hd:", 0) == 0 ? "Volume" : id.rfind("hp:", 0) == 0 ? "Pan" : id.substr(id.rfind(':') + 1);
    (void)c;
    p.norm = vals.count(id) ? vals[id] : (id.rfind("hp:", 0) == 0 ? .5 : .25);
    p.bipolar = id.rfind("hp:", 0) == 0;
    char b[32];
    std::snprintf(b, sizeof b, "%.0f %%", p.norm * 100);
    p.text = b;
    return p;
  }
  void setParam(const std::string& id, double n) override { vals[id] = n; }
  double paramDefault(const std::string& id) override { return id.rfind("hd:", 0) == 0 ? .75 : .5; }
  std::vector<CDevice> devices(int t) override {
    CDevice tr{"Track", true, {"hd:" + ts[t].id, "hp:" + ts[t].id}};
    CDevice d{"Pulsar", false, {}};
    static const char* names[] = {"Cutoff", "Reso", "Drive", "Attack", "Decay", "Sustain", "Release", "Mix", "Width", "Tone", "Glide", "Spread"};
    for (auto* n : names) d.params.push_back("fx:" + ts[t].id + ":0:" + n);
    return {tr, d};
  }
  void note(int t, bool on, int p, float v) override { notes.push_back({t, on, p, v}); }
  void pressure(int t, int p, float v) override { press.push_back({p, v}); }
  void bend(int t, float v) override { bent = v; }
  void mpe(int t, const char* k, int ch, int p, float v) override { fingers.push_back({k, t, ch, p, v}); }
  void mpeTracks(const std::vector<int>& ts) override { voices = ts; }
  int keyRoot() override { return root; }
  std::string scaleName() override { return sc; }
  std::vector<int> scale() override { return {0, 2, 4, 5, 7, 9, 11}; }
  std::vector<std::string> scaleNames() override { return {"major", "minor", "dorian"}; }
  void setKey(int r, const std::string& s) override { root = r; sc = s; }
  bool playing() override { return play_; }
  void play() override { play_ = true; }
  void stop() override { play_ = false; }
  double beat() override { return beat_; }
  void setBeat(double b) override { beat_ = b; }
  double bpm() override { return bpm_; }
  void setBpm(double b) override { bpm_ = b; }
  bool metronome() override { return metro; }
  void setMetronome(bool on) override { metro = on; }
  float levelDb(int t) override { return lv[t]; }
  float masterDb() override { return -6; }
  bool mixerOpen() override { return mixer; }
  void openMixer(bool o) override { mixer = o; }
  std::vector<CDrumPad> drumPads(int t) override {
    std::vector<CDrumPad> r(16);
    r[0] = {"Kick", 0xff3030, false, false};
    r[1] = {"Snare", 0xff9a30, false, false};
    r[2] = {"Hat", 0x40e060, false, false};
    return r;
  }
  std::set<std::tuple<int, int, int>> stepOn;  // track, pitch, step
  std::vector<bool> steps(int t, int pitch, int count, double, int* ps, int first) override {
    if (ps) *ps = -1;
    std::vector<bool> r(count);
    for (int k = 0; k < count; k++) r[k] = stepOn.count({t, pitch, first + k}) > 0;
    return r;
  }
  void setStep(int t, int pitch, int step, double, bool on, float) override {
    if (on) stepOn.insert({t, pitch, step}); else stepOn.erase({t, pitch, step});
  }
  std::map<std::tuple<int, int, int>, CStep> shapes;
  CStep step(int t, int pitch, int k, double) override {
    CStep s = shapes[{t, pitch, k}];
    s.on = stepOn.count({t, pitch, k}) > 0;
    return s;
  }
  void shapeStep(int t, int pitch, int k, double, const CStep& s) override { shapes[{t, pitch, k}] = s; }
  std::vector<CSection> parts_{{"Intro", 0x3d8bff, 0, 16}, {"Drop", 0xff5a3c, 16, 32}};
  std::vector<CSection> sections() override { return parts_; }
  double songBeats() override { return 48; }
  std::vector<CNote> clipNotes(int, double* len, double* at) override { if (len) *len = 8; if (at) *at = 0; return {{60, 0, 1, .8f}, {64, 2, 1, .8f}}; }
  int undoSteps(std::string* last) override { if (last) *last = "Moved a clip"; return 5 - undos + redos; }
  int redoSteps() override { return undos - redos; }
  double click = .5;
  double metroLevel() override { return click; }
  void setMetroLevel(double v) override { click = v; }
  double loopA = 0, loopB = 16;
  bool loopRange(double* a, double* b) override { *a = loopA; *b = loopB; return true; }
  void setLoopRange(double a, double b) override { loopA = a; loopB = b; }
  std::vector<int> gone;
  bool deleteTrack(int t) override { gone.push_back(t); return true; }
  double clipBeats = 0;
  double stepBeats(int) override { return clipBeats; }
  int bars = 4, autoMode = 0, doubled = 0, turned = 0, done = 0;
  bool fixed = false, master = false;
  std::vector<std::tuple<int, int, double>> turns;  // part, steps, beats a step
  CClip clip(int) override { CClip c; c.id = "c"; c.name = "Beat"; c.start = 4; c.len = 8; c.repeats = 2; c.startText = "2.1"; c.lenText = "2 bars"; return c; }
  std::string doubleClip(int) override { doubled++; return "Beat: 4 bars now"; }
  void turnClip(int, ClipPart p, int s, double q) override { turned++; turns.push_back({(int)p, s, q}); }
  void clipDone() override { done++; }
  std::vector<std::string> masterParams() override { std::vector<std::string> r{"ms"}; for (int i = 0; i < 9; i++) r.push_back("m:" + std::to_string(i)); return r; }
  void showMaster(bool on) override { master = on; }
  std::string nextAutoMode() override { static const char* n[] = {"Read", "Write", "Touch", "Latch"}; return n[autoMode = (autoMode + 1) % 4]; }
  bool autoRecording() override { return autoMode > 0; }
  int fixedBars(bool* on) override { if (on) *on = fixed; return bars; }
  void setFixedBars(int n, bool on) override { bars = n; fixed = on; }
  midiwin::Hub cmHub;
  struct CN { int half; std::string track; int p; bool on; };
  std::vector<CN> cmNotes;
  midiwin::Hub* chordMatch() override {
    if (!cmHub.noteOut) {
      cmHub.cm.topTrack = "t0";
      cmHub.cm.bottomTrack = "t0";
      cmHub.noteOut = [this](int half, const std::string& tr, int p, float, bool on) { cmNotes.push_back({half, tr, p, on}); };
    }
    return &cmHub;
  }
  std::vector<std::string> ran;
  int undos = 0, redos = 0;
  int dups = 0, dels = 0;
  void duplicate() override { dups++; }
  void deleteSel() override { dels++; }
  void undo() override { undos++; }
  void redo() override { redos++; }
  void runCommand(const std::string& id) override { ran.push_back(id); }
  bool commandOn(const std::string& id) override { return id == "view.test" && ran.size() % 2; }
  std::vector<std::pair<std::string, std::string>> returns() override { return {{"r1", "Hall"}, {"r2", "Echo"}}; }
  int scenes() override { return 4; }
  Slot slot(int t, int s) override { return t == 0 && s == 0 ? Slot::Playing : t < 3 && s < 2 ? Slot::Stopped : Slot::Empty; }
  void launch(int t, int s) override { launched.push_back({t, s}); }
  CList browse(int kind, int level, const std::vector<int>& path) override {
    CList l;
    if (level == 0) l.items = {"Synths", "Drums", "Keys"};
    else if (level == 1) l.items = {"Pulsar", "Quasar", "Orbit", "Monolith"};
    else l.items = {"Default", "Warm pad", "Bright lead"};
    if (level == 2 && path.size() > 1 && path[1] == 3) for (int i = 4; i <= 12; i++) l.items.push_back("Preset " + std::to_string(i));
    return l;
  }
  void browseAdd(int kind, const std::vector<int>& path) override { addedKind = kind; added.push_back(path); }
};

std::vector<uint8_t> lineMsg(VirtualMidi& m, int line) {  // the last display line sent for `line`
  for (auto it = m.sent.rbegin(); it != m.sent.rend(); ++it)
    if (it->b.size() > 5 && it->b[0] == 0xF0 && (it->b[4] == 0x18 + line || it->b[4] == 0x1C + line)) return it->b;
  return {};
}
int count(VirtualMidi& m, uint8_t status) {
  int n = 0;
  for (auto& s : m.sent) n += !s.b.empty() && s.b[0] == status;
  return n;
}
// the display: line 0 says where you are and what is on, the page itself stands under it (0 its names, 1 values, 2 bars, 3 = that first line)
std::string lcd(Push1* p, int l) { return p ? p->lcd()[(size_t)((l + 1) % 4)] : ""; }
std::string raw(Push1* p, int l) { return p ? p->lcd()[(size_t)l] : ""; }
int padMsgs(VirtualMidi& m) {  // pads sent with their exact colour
  int n = 0;
  for (auto& s : m.sent) n += s.b.size() == 16 && s.b[0] == 0xF0 && s.b[4] == 4;
  return n;
}
int at(Push1* p, int i) { return p->padLight(i).step; }             // 0..12
uint32_t hueAt(Push1* p, int i) { return p->padLight(i).rgb; }
std::string grid(Push1* p) {  // the pads as they stand, from the top: a letter for the step
  std::string s;
  for (int y = 7; y >= 0; y--) { s += "\n       "; for (int x = 0; x < 8; x++) s += ".123456789ABC"[std::clamp(at(p, y * 8 + x), 0, 12)]; }
  return s;
}
bool has(const std::string& s, const std::string& k) { return s.find(k) != std::string::npos; }

struct TestHost : Host {
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return "/tmp"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// MPE Input: every finger bends and presses its own note (channels 2 to 16), and the switch for pressure
void mpeChecks(const std::string& out) {
  std::error_code ec;
  fs::remove_all(out + "/mpe", ec);
  fs::create_directories(out + "/mpe");
  frame::Prefs P(out + "/mpe");
  P.define("midi.mpe", frame::Json(false));
  P.define("midi.pressure", frame::Json(true));
  Fake model;
  double now = 10;
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  Hub hub(std::move(vm), model, &P, [&] { return now; });
  std::vector<std::string> said;
  hub.say = [&](const std::string& t) { said.push_back(t); };
  int in = 0, sentOut = 0;
  hub.onMidi = [&](bool o) { ++(o ? sentOut : in); };
  m.plug({"in:roli", "Seaboard Block", "ROLI", true, false}, {});
  auto msg = [&](std::vector<uint8_t> b) { now += 0.01; m.inject("in:roli", b); };
  auto bendTo = [&](int ch, float semis, float range) {
    const int v = std::clamp((int)std::lround(8192 + semis / range * 8192), 0, 16383);
    msg({(uint8_t)(0xE0 | ch), (uint8_t)(v & 127), (uint8_t)(v >> 7)});
  };
  auto rpn = [&](int ch, int lo, int v) { msg({(uint8_t)(0xB0 | ch), 101, 0}); msg({(uint8_t)(0xB0 | ch), 100, (uint8_t)lo}); msg({(uint8_t)(0xB0 | ch), 6, (uint8_t)v}); };

  // off, as it comes: a note on any channel is a plain note
  msg({0x91, 60, 100});
  check(model.notes.size() == 1 && model.fingers.empty() && model.voices.empty(), "MPE off: a note on channel 2 is a plain note");
  check(in == 1 && sentOut == 0, "the In light hears about it");
  msg({0x81, 60, 0});
  rpn(0, 6, 15);
  rpn(0, 6, 15);
  check(said.size() == 1 && has(said[0], "MPE Input"), "MPE off and an MPE controller says hello: one line tells of the switch");

  P.set("midi.mpe", frame::Json(true));
  hub.appChanged();
  check(model.voices == std::vector<int>{0}, "MPE on: the selected track gets voices for the fingers");
  model.notes.clear();
  bendTo(1, 0, 48);
  msg({0x91, 60, 100});
  msg({0x92, 64, 90});
  check(model.notes.empty() && model.fingers.size() == 2 && model.fingers[0].kind == "on" && model.fingers[0].ch == 1 && model.fingers[0].p == 60 && model.fingers[1].ch == 2 && model.fingers[1].p == 64,
        "two fingers play on their own channels");
  bendTo(1, 3, 48);
  check(model.fingers.back().kind == "bend" && model.fingers.back().ch == 1 && std::fabs(model.fingers.back().v - 3) < 0.02 && model.bent == 0, "one finger slides 3 semitones up: its note only");
  rpn(2, 0, 24);
  bendTo(2, -2, 24);
  check(model.fingers.back().ch == 2 && std::fabs(model.fingers.back().v + 2) < 0.02, "the controller's own bend range counts (24 semitones)");
  msg({0xD1, 127});
  check(model.fingers.back().kind == "press" && model.fingers.back().ch == 1 && std::fabs(model.fingers.back().v - 1) < 1e-4, "a firm finger is as loud as the note");
  msg({0xD1, 0});
  check(model.fingers.back().kind == "press" && model.fingers.back().v > 0.4f, "a light finger stays audible");
  bendTo(0, 1, 2);
  {
    const size_t n = model.fingers.size();
    check(n > 2 && model.fingers[n - 1].kind == "bend" && model.fingers[n - 2].kind == "bend" && std::fabs(model.fingers[n - 2].v - 4) < 0.03 && std::fabs(model.fingers[n - 1].v + 1) < 0.03,
          "the master channel bends the whole hand on top");
  }
  bendTo(0, 0, 2);
  msg({0xB1, 74, 127});
  check(model.fingers.back().kind == "slide" && model.fingers.back().ch == 1 && model.fingers.back().p == 60 && model.fingers.back().v == 1, "a finger slid to the top of its pad: its note only");
  msg({0xB1, 74, 64});
  check(model.fingers.back().kind == "slide" && model.fingers.back().v == .5f, "the middle of the pad is exactly the middle");
  {
    const size_t n = model.fingers.size();
    msg({0xB1, 74, 64});
    check(model.fingers.size() == n, "the same place again says nothing");
    msg({0xB4, 74, 0});
    check(model.fingers.size() == n, "a finger that holds no note yet says nothing");
    msg({0x94, 72, 80});
    check(model.fingers[n].kind == "on" && model.fingers.back().kind == "slide" && model.fingers.back().ch == 4 && model.fingers.back().v == 0, "where it landed on the pad goes with its note");
    msg({0x84, 72, 0});
  }
  P.set("midi.pressure", frame::Json(false));
  size_t before = model.fingers.size();
  msg({0xD2, 80});
  check(model.fingers.size() == before, "Pad and key pressure off: a press changes nothing");
  P.set("midi.pressure", frame::Json(true));
  msg({0x81, 60, 0});
  check(model.fingers.back().kind == "off" && model.fingers.back().ch == 1 && model.fingers.back().p == 60, "a finger lifts: its note ends");
  model.sel = 2;
  hub.appChanged();
  msg({0x82, 64, 0});
  check(model.fingers.back().kind == "off" && model.fingers.back().t == 0, "another track selected while a key is held: the note ends where it began");
  check(model.voices == std::vector<int>{2}, "the new track gets the voices");
  msg({0x93, 67, 90});
  P.set("midi.mpe", frame::Json(false));
  hub.appChanged();
  check(model.fingers.back().kind == "off" && model.fingers.back().p == 67 && model.voices.empty(), "MPE switched off while a key is held: the note ends, the voices go");
  // a plain keyboard with pressure off
  P.set("midi.pressure", frame::Json(false));
  model.press.clear();
  msg({0x90, 60, 100});
  msg({0xD0, 90});
  check(model.press.empty(), "a plain keyboard: no pressure while it is off");
  P.set("midi.pressure", frame::Json(true));
  msg({0xD0, 91});
  check(model.press.size() == 1, "and again when it is on");
}
}  // namespace

// A Push that is switched on while the app is open: its ports come one by one, and it is still starting up itself
static void switchOnChecks() {
  Fake model;
  double now = 10;
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  Hub hub(std::move(vm), model, nullptr, [&] { return now; });
  auto advance = [&](double dt) {
    const double end = now + dt;
    for (int guard = 0; guard < 10000; guard++) {
      const double due = hub.nextDue();
      if (due < 0 || due > end) break;
      now = std::max(now, due);
      hub.tick();
    }
    now = end;
  };
  const MidiPort in{"in:p1", "Ableton Push Live Port", "Ableton", true, false}, outp{"out:p1", "Ableton Push Live Port", "Ableton", false, false};
  auto hellos = [&] { int n = 0; for (auto& s : m.sent) n += s.b.size() == 9 && s.b[4] == 0x62; return n; };

  MidiPort noName = in;
  noName.name = "";
  m.setPorts({noName});
  check(!hub.push(), "switched on: a port without a name yet is no Push");
  m.setPorts({in});
  check(hub.push() && padMsgs(m) == 0, "its input has its name: the Push profile, nothing can light up yet");
  m.setPorts({in, outp});
  check(hub.push() && hellos() == 1 && padMsgs(m) == 64, "its output comes a moment later: hello and every pad");
  m.sent.clear();
  m.setPorts({in, outp});
  check(m.sent.empty(), "the same ports again: nothing is started twice");
  advance(1.1);
  check(hellos() == 1 && padMsgs(m) >= 64 && lineMsg(m, 0).size() > 60, "a second later everything is said again (it was still starting up)");
  advance(10);
  check(hellos() == 3, "three times in all, then never again");
  m.setPorts({});
  check(!hub.push(), "switched off: gone");
  m.sent.clear();
  m.setPorts({in, outp});
  check(hub.push() && hellos() == 1 && padMsgs(m) == 64, "switched on again: lit again");
}

int pushAppChecks(const std::string& out);  // push_app_test.cpp
int pushWindowChecks(const std::string& out);   // push_window_test.cpp
int learnAppChecks(const std::string& out);  // tests/learn_app_test.cpp
int surfacesAppChecks(const std::string& out);  // tests/surfaces_app_test.cpp
int miniPushAppChecks(const std::string& out);
int midiAppChecks(const std::string& out);  // tests/midi_app_test.cpp

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
  std::string out = "ctl-out";
  for (int i = 1; i + 1 < argc; i++)
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);

  Fake model;
  double now = 100;
  auto vm = std::make_unique<VirtualMidi>();
  VirtualMidi& m = *vm;
  m.plug({"in:iac", "IAC Driver Bus 1", "Apple Inc.", true, false}, {"out:iac", "IAC Driver Bus 1", "Apple Inc.", false, false});
  m.plug({"in:user", "Ableton Push User Port", "Ableton", true, false}, {"out:user", "Ableton Push User Port", "Ableton", false, false});
  Hub hub(std::move(vm), model, nullptr, [&] { return now; });
  double asked = -1;
  hub.wakeAt = [&](double t) { asked = t; };
  auto advance = [&](double dt) {  // the frame clock: run every wake that comes due
    const double end = now + dt;
    for (int guard = 0; guard < 10000; guard++) {
      const double due = hub.nextDue();
      if (due < 0 || due > end) break;
      now = std::max(now, due);
      hub.tick();
    }
    now = end;
  };

  check(hub.devices().size() == 2, "two devices found (input + output paired by name)");
  check(!hub.find("IAC Driver Bus 1")->on, "a virtual port (IAC) is never turned on by itself");
  check(hub.find("Ableton Push User Port")->on && !hub.push(), "the Push's User Port is generic MIDI, not the Push profile");
  check(isPush1("Ableton Push Live Port") && isPush1("Ableton Push") && !isPush1("Ableton Push 2") && !isPush1("MIDIIN2 (Ableton Push)"),
        "Push 1 names: Live Port yes; Push 2, User Port, MIDIIN2 no");

  // ---- plug a Push 1: hello, screen, pads, buttons
  m.plug({"in:p1", "Ableton Push Live Port", "Ableton", true, false}, {"out:p1", "Ableton Push Live Port", "Ableton", false, false});
  Push1* p = hub.push();
  check(p != nullptr, "the Push 1 turns on by itself when plugged in");
  if (!p) return 1;
  bool live = false;
  for (auto& s : m.sent) live |= s.b.size() == 9 && s.b[4] == 0x62 && s.b[6] == 1;
  check(live, "hello: Live mode SysEx (F0 47 7F 15 62 00 01 00 F7)");
  check(m.sent.size() > 60 && padMsgs(m) == 64, "all 64 pad colours sent once (" + std::to_string(padMsgs(m)) + ")");
  check(lineMsg(m, 0).size() == 77 && lineMsg(m, 0)[5] == 0 && lineMsg(m, 0)[6] == 69, "a display line = 8 head bytes + 68 chars + F7");
  check(has(lcd(p, 0), "Cutoff") && has(lcd(p, 3), "Pulsar") && has(lcd(p, 3), "1/2"),
        "device page: where you are, then the names (" + lcd(p, 3).substr(0, 40) + ")");
  check(lcd(p, 0).substr(9, 4) == "Reso" && lcd(p, 0).substr(17, 5) == "Drive", "cells at columns 0, 9, 17 (8 chars each)");
  check(lcd(p, 2).find('\x05') != std::string::npos && lcd(p, 2).find('\x06') != std::string::npos, "bars use the Push glyphs 5 / 6");
  check(p->pageNow() == pic::Note && has(raw(p, 0), "Synth 0"), "the first line: where you are (" + raw(p, 0) + ")");
  advance(1.6);  // the sign it starts with has gone
  size_t before = m.sent.size();
  hub.appChanged();
  check(m.sent.size() == before, "nothing changed: nothing is sent again");

  // ---- Note mode pads
  check(p->padPitch(0, 0) == 36 && p->padPitch(1, 0) == 38 && p->padPitch(0, 1) == 41, "in key, fourths: C1 bottom left, D next, F above");
  check(hueAt(p, 0) == 0x3d8bff && at(p, 0) == 7 && hueAt(p, 1) == 0xffffff && at(p, 1) == 3, "root pads in the track colour at step 7, key notes white at step 3");
  m.sent.clear();
  {  // task NGP8: clock and time code go to onSync, never to the controllers
    std::vector<std::vector<uint8_t>> got;
    m.onSync = [&](const std::string&, const uint8_t* b, size_t n) { got.emplace_back(b, b + n); };
    const size_t notes0 = model.notes.size();
    m.inject("in:p1", {0xF8});
    m.inject("in:p1", {0xF2, 0x10, 0x00});
    m.inject("in:p1", {0xF1, 0x23});
    m.inject("in:p1", {0xF0, 0x7F, 0x7F, 0x01, 0x01, 0x20, 0x00, 0x00, 0x00, 0xF7});
    check(got.size() == 4 && got[1].size() == 3 && model.notes.size() == notes0,
          "MIDI clock, song position and time code reach onSync only");
    check(isSyncMessage(got[3].data(), got[3].size()) && !isSyncMessage((const uint8_t*)"\x90\x24\x64", 3),
          "isSyncMessage knows the time code full frame and leaves notes alone");
    m.onSync = nullptr;
  }
  m.inject("in:p1", {0x90, 36, 100});
  check(!model.notes.empty() && model.notes.back().on && model.notes.back().p == 36 && model.notes.back().t == 0,
        "pad press plays C1 on the selected instrument track");
  check(hueAt(p, 0) == pic::hue::Green && at(p, 0) == 12, "a hit pad flashes green at full light");
  advance(.15);
  check(at(p, 0) == 7, "and stays lit while it is held" + grid(p));
  m.inject("in:p1", {0xA0, 36, 90});
  check(!model.press.empty() && model.press.back().first == 36 && std::fabs(model.press.back().second - 90 / 127.f) < 1e-3,
        "pad pressure goes to the note's pressure");
  m.inject("in:p1", {0x80, 36, 0});
  check(!model.notes.back().on && model.notes.back().p == 36, "release: note off");
  m.inject("in:p1", {0xB0, p1::OctUp, 127});
  m.inject("in:p1", {0xB0, p1::OctUp, 0});
  check(p->padPitch(0, 0) == 48, "Octave up: the bottom-left pad is C2");
  m.inject("in:p1", {0xB0, p1::OctDn, 127});

  // ---- knobs: device params, touch read-out, one undo step per turn
  m.inject("in:p1", {0x90, 0, 127});  // touch knob 1
  check(has(lcd(p, 0), "CUTOFF"), "touching a knob writes its name in capitals");
  m.inject("in:p1", {0xB0, 71, 10});
  check(model.vals.count("fx:t0:0:Cutoff") && model.vals["fx:t0:0:Cutoff"] > .25, "knob 1 turns Cutoff up");
  m.inject("in:p1", {0xB0, 71, 120});  // -8
  m.inject("in:p1", {0x80, 0, 0});
  check(!has(lcd(p, 0), "CUTOFF"), "let go: normal name again");
  m.inject("in:p1", {0xB0, p1::PgR, 127});
  check(has(lcd(p, 0), "Width") && has(lcd(p, 3), "2/2"), "> pages to the next bank of 8");
  m.inject("in:p1", {0xB0, p1::PgL, 127});
  m.inject("in:p1", {0xB0, p1::Tempo, 2});
  check(model.beat_ == 2, "tempo knob = song position, a beat per click");
  m.inject("in:p1", {0xB0, p1::Shift, 127});
  m.inject("in:p1", {0xB0, p1::Tempo, 3});
  m.inject("in:p1", {0xB0, p1::Shift, 0});
  check(model.bpm_ == 123, "Shift + tempo knob = tempo");

  // ---- Scales: tap vs hold
  m.inject("in:p1", {0xB0, p1::Scales, 127});
  check(p->page() == Push1::Page::Scales, "Scales press shows the Scales page at once");
  now += 0.05;
  m.inject("in:p1", {0xB0, p1::Scales, 0});
  check(p->page() == Push1::Page::Scales && has(lcd(p, 0), "Root"), "a tap keeps it");
  m.inject("in:p1", {0xB0, 71, 1}); m.inject("in:p1", {0xB0, 71, 1}); m.inject("in:p1", {0xB0, 71, 1});
  check(model.root == 1 && has(lcd(p, 1), "C#"), "knob 1 on Scales changes the root (3 clicks a step)");
  m.inject("in:p1", {0xB0, p1::Scales, 127});
  now += 0.05;
  m.inject("in:p1", {0xB0, p1::Scales, 0});
  check(p->page() == Push1::Page::Device, "second tap: Scales page off");
  model.root = 0;
  m.inject("in:p1", {0xB0, p1::Repeat, 127});
  advance(0.3);
  check(p->page() == Push1::Page::Hold && !p->arp().on && has(lcd(p, 0), "Style"),
        "holding Repeat shows its settings and does not switch it on");
  m.inject("in:p1", {0xB0, p1::Repeat, 0});
  check(p->page() == Push1::Page::Device && !p->arp().on, "let go: back, still off");

  // ---- Repeat = arpeggiator, stepped on the clock (no MIDI clock)
  m.inject("in:p1", {0xB0, p1::Repeat, 127});
  m.inject("in:p1", {0xB0, p1::Repeat, 0});
  check(p->arp().on && p->page() == Push1::Page::Repeat, "Repeat tap: arpeggiator on, its page shows");
  check(p->button(p1::RateHi - 4) == p1::kGreen, "rate column lights the rate (1/16)");
  model.notes.clear();
  m.inject("in:p1", {0x90, 36, 100});
  m.inject("in:p1", {0x90, 38, 100});  // C and E held (in key: pad 2 = E)
  advance(1.0);  // 120 bpm, 1/16 = 0.125 s: 8 steps
  int ons = 0;
  for (auto& n : model.notes) ons += n.on;
  check(ons >= 7 && ons <= 9, "held notes arpeggiate: " + std::to_string(ons) + " notes in a second at 1/16, 120 bpm");
  m.inject("in:p1", {0x80, 36, 0});
  m.inject("in:p1", {0x80, 38, 0});
  advance(0.3);
  bool allOff = true;
  {
    std::map<int, int> on;
    for (auto& n : model.notes) on[n.p] += n.on ? 1 : -1;
    for (auto& [k, v] : on) allOff &= v == 0;
  }
  check(allOff, "pads let go: the arp stops, every note it started ends");
  m.inject("in:p1", {0xB0, p1::Repeat, 127});
  m.inject("in:p1", {0xB0, p1::Repeat, 0});
  check(!p->arp().on, "Repeat tap on its page: off");

  // ---- Volume = Mixer mode: pad meters, master meter
  m.inject("in:p1", {0xB0, p1::Volume, 127});
  advance(1);  // the page's picture has passed
  check(p->mode() == Push1::Mode::Mixer && model.mixer, "Volume: Mixer opens, pads show the Mixer");
  check(hueAt(p, 0) == 0x3d8bff && at(p, 0) >= 7, "column bottom = the track colour");
  check(at(p, 8 + 3) == 7 && at(p, 7 * 8 + 3) == 0 && at(p, 5 * 8 + 3) == 7, "track at -3 dB: greens and orange lit, red off" + grid(p));
  check(at(p, 3 * 8 + 4) == 0 && at(p, 2 * 8 + 4) == 10 && hueAt(p, 2 * 8 + 4) == 0xffffff && at(p, 8 + 4) == 1, "silent track: only where its fader stands");
  m.inject("in:p1", {0x90, 36 + 5 * 8 + 4, 100});
  m.inject("in:p1", {0x80, 36 + 5 * 8 + 4, 0});
  {
    std::set<double> way;
    for (int i = 0; i < 30; i++) { advance(.02); way.insert(model.vals["hd:t4"]); }
    check(way.size() > 4 && std::fabs(model.vals["hd:t4"] - .75 * 5 / 7) < .01, "a press on a height: the level glides there (" + std::to_string(way.size()) + " steps to " + std::to_string(*way.rbegin()) + ")");
  }
  model.vals.erase("hd:t4");
  check(p->button(p1::RateLo) == p1::kGreen && p->button(p1::RateHi) == 0, "master meter on the rate column (-6 dB)");
  check(has(lcd(p, 3), "Mixer") && has(lcd(p, 1), "25 %"), "screen: names, volumes, bars, 'Mixer'");
  m.inject("in:p1", {0xB0, p1::Volume, 127});
  check(p->mode() == Push1::Mode::Note && !model.mixer, "Volume again: Mixer closes, back to the device");

  {  // ---- what moves on the pads: waves, the new number over them, the arpeggiator's lights; and chords in Scales, Strum
    using C = std::vector<int>;
    auto tap = [&](int c) { m.inject("in:p1", {0xB0, (uint8_t)c, 127}); m.inject("in:p1", {0xB0, (uint8_t)c, 0}); };
    auto turn = [&](int knob, int by, int clicks) { for (int i = 0; i < clicks; i++) m.inject("in:p1", {0xB0, (uint8_t)knob, (uint8_t)(by & 127)}); };
    auto pads = [&] { std::array<PadLight, 64> a; for (int i = 0; i < 64; i++) a[(size_t)i] = p->padLight(i); return a; };
    auto lit = [&](uint32_t rgb, int from = 9) { C r; for (int i = 0; i < 64; i++) if (hueAt(p, i) == rgb && at(p, i) >= from) r.push_back(i); return r; };
    auto sounding = [&] {
      std::map<int, int> on;
      for (auto& n : model.notes) on[n.p] += n.on ? 1 : -1;
      C r;
      for (auto& [k, v] : on) if (v) r.push_back(k);
      return r;
    };
    advance(1.2);
    const auto rest = pads();
    const uint32_t blue = 0x3d8bff, num = pic::hue::Cyan;
    check(lit(num).empty() && lit(blue, 7).size() < 20, "pads at rest");
    // octave: the old number rolls out, the new one in, a ladder at the right says how high that is; then the pads as they were
    tap(p1::OctUp);
    std::set<std::string> frames;
    size_t sent = m.sent.size();
    for (int i = 0; i < 24; i++) { advance(1 / 60.0); frames.insert(grid(p)); }
    check(lit(num).size() == 15 && lit(0xffffff, 12).size() == 1, "Octave Up: a large 2 and the ladder" + grid(p));
    check(frames.size() >= 5 && frames.size() <= 12, "it rolls in whole rows (" + std::to_string(frames.size()) + " pictures)");
    advance(.4);
    check(pads() == rest && m.sent.size() > sent, "after 0.62 s every pad has its own light again");
    const int msgs = padMsgs(m);
    advance(1);
    check(padMsgs(m) == msgs, "and no pad is sent again");
    tap(p1::OctDn);
    advance(1);
    // dim pads: pictures and numbers keep their full light
    {
      auto o = p->opts(), o0 = o;
      o.bright = 0;
      p->setOpts(o);
      check(at(p, 0) == 5 && at(p, 1) == 1, "pads on Low: what is lit for long goes down two steps");
      tap(p1::OctUp);
      advance(.4);
      check(lit(num, 10).size() == 15, "the number is as bright as before");
      tap(p1::OctDn);
      p->setOpts(o0);
      advance(1);
    }
    check(pads() == rest, "back at rest");
    // every function that goes on or off runs its picture; the button it comes from decides where it starts
    auto cueRuns = [&](int cc, pic::Id want, bool wantOn, const char* what) {
      tap(cc);
      bool on = false;
      const pic::Id got = p->picture(&on);
      check(got == want && on == wantOn, std::string(what) + " runs its own picture (" + (got == pic::None ? "none" : pic::info(got).name) + ")");
      std::set<std::string> fr;
      for (int i = 0; i < 18; i++) { advance(1 / 60.0); fr.insert(grid(p)); }
      check(fr.size() >= 5, std::string(what) + " moves (" + std::to_string(fr.size()) + " pictures)");
      advance(.6);
      check(pads() == rest, std::string(what) + ": the pads come back");
    };
    cueRuns(p1::Accent, pic::Accent, true, "Accent on");
    cueRuns(p1::Accent, pic::Accent, false, "Accent off");
    cueRuns(p1::Metro, pic::Metro, true, "Metronome on");
    cueRuns(p1::Metro, pic::Metro, false, "Metronome off");
    cueRuns(p1::Mute, pic::Mute, true, "Mute on");
    cueRuns(p1::Mute, pic::Mute, false, "Mute off");
    cueRuns(p1::Solo, pic::Solo, true, "Solo on");
    cueRuns(p1::Solo, pic::Solo, false, "Solo off");
    cueRuns(p1::FixedLen, pic::Fixed, true, "Fixed Length on");
    cueRuns(p1::FixedLen, pic::Fixed, false, "Fixed Length off");
    cueRuns(p1::Undo, pic::Undo, true, "Undo");
    cueRuns(p1::Double, pic::Double, true, "Double");
    model.undos = 0;
    model.doubled = 0;
    advance(3);
    cueRuns(p1::Scales, pic::Scales, true, "Scales on");
    tap(p1::Note);
    advance(.1);
    check(p->page() == Push1::Page::Device && p->scalesOn() && p->glows(p1::Scales), "Note leaves the Scales page, Scales stays on and its button glows");
    advance(1);
    cueRuns(p1::Scales, pic::Scales, true, "back to Scales");
    cueRuns(p1::Scales, pic::Scales, false, "Scales off");
    check(!p->scalesOn() && !p->glows(p1::Scales), "Scales on its own page turns it off");
    m.inject("in:p1", {0xB0, p1::Repeat, 127});
    int n = 0;
    for (int i = 0; i < 30; i++) { advance(1 / 60.0); n += p->picture() == pic::Repeat; }
    m.inject("in:p1", {0xB0, p1::Repeat, 0});
    advance(1);
    check(n == 0 && pads() == rest && !p->arp().on, "holding Repeat switches nothing, so its picture does not run");
    // Scales: root, scale and rows flash
    tap(p1::Scales);
    advance(.8);
    turn(71, 1, 3);
    check(lit(num).size() + lit(0xffffff, 10).size() > 14 && !lit(0xffffff, 10).empty(), "a new root flashes its name (C#)" + grid(p));
    advance(.8);
    turn(71, -1, 3);
    advance(.8);
    turn(74, 1, 3);
    check(lit(num).size() == 14, "thirds: a 3" + grid(p));
    turn(74, -1, 3);
    advance(.8);
    // chords
    check(has(raw(p, 3), "Chords: Off") && raw(p, 0)[67] == '^' && raw(p, 3).substr(66) == "-+", "Scales names the 9th knob: Chords: Off");
    turn(79, 1, 3);
    check(p->opts().chord == 1 && has(raw(p, 3), "Chords: Triad") && has(raw(p, 3), "inversion: Root"), "9th knob right: triads");
    check(lit(num) == C({18, 20, 26, 28}) && lit(pic::hue::Orange) == C({16, 24}),
          "the chord flashes as a little piano: E and G, C in the second colour");
    advance(.8);
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    check(sounding() == C({36, 40, 43}), "a pad plays the chord of its note: C E G");
    check(hueAt(p, 0) == pic::hue::Green && at(p, 2) == 3 && hueAt(p, 2) != 0xffffff, "the chord's notes light low green beside the pad" + grid(p));
    m.inject("in:p1", {0x90, 38, 100});
    check(sounding() == C({36, 40, 43, 47}), "a second pad: E G B, shared notes sound once");
    m.inject("in:p1", {0x80, 36, 0});
    check(sounding() == C({40, 43, 47}), "letting the first go keeps the notes the second holds");
    m.inject("in:p1", {0x80, 38, 0});
    advance(.2);
    check(sounding().empty() && pads() == rest, "all let go: silence, pads as they were");
    m.inject("in:p1", {0xB0, p1::Shift, 127});
    m.inject("in:p1", {0x90, 8, 127});
    turn(79, 1, 3);
    check(p->opts().inversion == 1 && p->opts().chord == 1 && has(raw(p, 3), "INVERSION: 1st") && has(raw(p, 3), "Chords: Triad"), "Shift + 9th knob: the inversion");
    check(lit(num).size() == 10, "its number flashes: 1" + grid(p));
    m.inject("in:p1", {0x80, 8, 0});
    m.inject("in:p1", {0xB0, p1::Shift, 0});
    m.inject("in:p1", {0x90, 8, 127});
    check(has(raw(p, 3), "CHORDS: Triad") && has(raw(p, 3), "inversion: 1st"), "without Shift the knob names CHORDS");
    m.inject("in:p1", {0x80, 8, 0});
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    check(sounding() == C({28, 31, 36}), "1st inversion: the pad's note stays, E and G come under it");
    m.inject("in:p1", {0x80, 36, 0});
    m.inject("in:p1", {0xB0, p1::Shift, 127});
    turn(79, 1, 9);
    m.inject("in:p1", {0xB0, p1::Shift, 0});
    check(p->opts().inversion == Push1::kAutoInv && has(raw(p, 3), "inversion: Auto"), "all the way right: Auto");
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    const C c1 = sounding();
    m.inject("in:p1", {0x80, 36, 0});
    m.inject("in:p1", {0x90, 41, 100});  // the pad of A
    const C c2 = sounding();
    m.inject("in:p1", {0x80, 41, 0});
    check(c1 == C({28, 31, 36}) && c2 == C({36, 40, 45}), "voice leading: A minor comes in the inversion closest to the C chord before");
    check(p->padChord(37, 1, 0) == C({37, 41, 44}) && p->padChord(38, 2, 0) == C({38, 41, 45, 48}), "a note outside the scale: a plain major shape; 7th on D: D F A C");
    m.inject("in:p1", {0xB0, p1::Shift, 127});
    turn(79, -1, 15);
    m.inject("in:p1", {0xB0, p1::Shift, 0});
    tap(p1::Scales);
    advance(.8);

    // Repeat with a chord: one pad arpeggiates it, one pad at a time flashes
    tap(p1::Repeat);
    advance(.8);
    check(has(lcd(p, 0), "Strum") && has(lcd(p, 1), "Off") && has(raw(p, 3), "Mode: Arp"), "Repeat page: Strum off, Mode: Arp under the 9th knob");
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    std::set<int> flashed, on;
    bool one = true;
    for (int i = 0; i < 60; i++) {
      advance(1 / 60.0);
      const C f = lit(pic::hue::Green, 7);
      one &= f.size() <= 1;
      flashed.insert(f.begin(), f.end());
      for (int k : lit(pic::hue::Green, 1)) if (at(p, k) < 7) on.insert(k);
    }
    check(one && flashed == std::set<int>({0, 2, 4}) && on == flashed, "the arpeggio walks over the held pad and its chord pads, bright on each note, dim between (" + std::to_string(one) + " " + std::to_string(flashed.size()) + " " + std::to_string(on.size()) + ")");
    m.inject("in:p1", {0x80, 36, 0});
    advance(.3);
    check(sounding().empty() && pads() == rest, "let go: the arpeggio ends, pads as they were");
    // Hold keeps it going; Hold off ends it
    turn(76, 1, 3);
    m.inject("in:p1", {0x90, 36, 100});
    m.inject("in:p1", {0x80, 36, 0});
    advance(1);
    check(p->arp().active() && !lit(pic::hue::Green, 1).empty(), "Hold: goes on without the hand, its pads stay lit");
    turn(76, 1, 3);
    advance(.8);
    check(!p->arp().active() && sounding().empty() && pads() == rest, "Hold off: it ends");
    // Strum: every step the whole chord, one note after the other
    turn(78, 1, 2);
    check(p->arp().set.mode == Arp::NotesStrum && p->arp().set.strum == 5 && has(lcd(p, 1), "5 ms") && has(raw(p, 3), "Mode: Arp+Strum"), "Strum knob: 5 ms, arpeggiator and strum");
    turn(78, 1, 2 * 7);
    check(p->arp().set.strum == 40, "7 steps on: 40 ms");
    advance(.8);
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    advance(.02);
    C order;
    advance(.1);
    for (auto& x : model.notes) if (x.on) order.push_back(x.p);
    check(order == C({36, 40, 43}), "a step strums the chord upwards");
    m.inject("in:p1", {0x80, 36, 0});
    advance(.8);
    check(sounding().empty(), "let go: every strummed note ends");
    turn(79, 1, 3);
    check(p->arp().set.mode == Arp::Strum && has(raw(p, 3), "Mode: Strum"), "9th knob: Strum alone");
    advance(.8);
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    check(sounding() == C({36}), "Strum: the first note at once");
    advance(.05);
    check(sounding() == C({36, 40}), "then the next");
    advance(1);
    check(sounding() == C({36, 40, 43}) && model.notes.size() == 3, "the chord once, held as long as the pad");
    m.inject("in:p1", {0x80, 36, 0});
    m.inject("in:p1", {0x90, 36, 100});
    m.inject("in:p1", {0x80, 36, 0});
    advance(.8);
    check(sounding().empty() && model.notes.size() == 8, "let go early: the rest of the strum is dropped");
    turn(79, -1, 6);
    check(p->arp().set.mode == Arp::Notes && has(lcd(p, 1), "Off"), "back to the arpeggiator alone");
    tap(p1::Repeat);
    tap(p1::Scales);
    turn(79, -1, 3);
    check(p->opts().chord == 0 && lit(num).size() == 5, "Chords off: a dash" + grid(p));
    tap(p1::Scales);
    advance(.8);
    // two armed tracks: both notes end
    model.ts[2].arm = model.ts[3].arm = true;
    model.notes.clear();
    m.inject("in:p1", {0x90, 36, 100});
    m.inject("in:p1", {0x80, 36, 0});
    check(model.notes.size() == 4 && !model.notes[2].on && !model.notes[3].on && model.notes[2].t != model.notes[3].t, "two armed tracks: a pad starts and ends the note on both");
    model.ts[2].arm = model.ts[3].arm = false;
    hub.appChanged();
    check(pads() == rest, "pads at rest after all of it");
  }

  {  // ---- the browser's lists: the column waves the way it scrolls, and knocks at its end
    auto tap = [&](int c) { m.inject("in:p1", {0xB0, (uint8_t)c, 127}); m.inject("in:p1", {0xB0, (uint8_t)c, 0}); };
    auto pad = [&](int x, int y) { m.inject("in:p1", {0x90, (uint8_t)(36 + y * 8 + x), 100}); m.inject("in:p1", {0x80, (uint8_t)(36 + y * 8 + x), 0}); };
    tap(p1::AddTrack);
    pad(3, 4);  // the fourth and last instrument
    int whites = 0, darks = 0, other = 0;
    for (int i = 0; i < 40; i++) {
      advance(1 / 100.0);
      whites += p->pad(4 * 8 + 3) == p1::kWhite;
      darks += p->pad(4 * 8 + 3) == 0;
      other += p->pad(4 * 8 + 6) == 0;
    }
    check(whites > 5 && darks >= 8 && other == 0 && p->pad(4 * 8 + 3) == p1::kWhite, "the last row: the wave stops there and knocks (" + std::to_string(darks) + " dark steps)");
    pad(6, 0);  // the bottom pad of twelve presets: one row on
    check(p->listAt()[2] == 7, "the bottom pad picks its row");
    std::set<int> rows;
    for (int i = 0; i < 24; i++) {
      advance(1 / 100.0);
      for (int y = 2; y < 8; y++) if (p->pad(y * 8 + 6) == p1::kWhite) rows.insert(y);
    }
    check(rows.size() == 6, "and a wave runs down the column");
    advance(.5);
    check(p->pad(8 + 6) == p1::kWhite && p->pad(6) != p1::kWhite, "the list moved up by one");
    tap(p1::AddTrack);
    advance(.5);
  }

  // ---- upper row: arm / mute / solo
  m.inject("in:p1", {0xB0, p1::Row1 + 2, 127});
  check(p->picture() == pic::Rec, "arming a track runs its picture");
  advance(1);  // the ripple around the button has passed
  check(model.ts[2].arm && p->button(p1::Row1 + 2) == p1::kRed, "upper row arms the track (red)");
  m.inject("in:p1", {0xB0, p1::Mute, 127});
  m.inject("in:p1", {0xB0, p1::Row1 + 3, 127});
  check(model.ts[3].mute, "Mute + upper row mutes");
  m.inject("in:p1", {0xB0, p1::Mute, 127});
  m.inject("in:p1", {0xB0, p1::Row1 + 2, 127});

  // ---- drum kit: the kit's pad colours, pads play 36..
  m.inject("in:p1", {0xB0, p1::Row2 + 1, 127});
  check(model.sel == 1 && p->mode() == Push1::Mode::Drum, "lower row selects the drum kit: Drum mode");
  advance(1);
  check(hueAt(p, 1) == 0xff9a30 && at(p, 1) == 3 && at(p, 0) == 7 && at(p, 3) == 0, "kit pads in their type colours (the selected one brighter, empty dark)" + grid(p));
  model.notes.clear();
  m.inject("in:p1", {0x90, 37, 90});
  check(!model.notes.empty() && model.notes.back().p == 37 && model.notes.back().t == 1, "drum pad 2 plays note 37 on the kit");
  check(hueAt(p, 1) == 0xffffff && at(p, 1) == 12, "a hit drum pad flashes white");
  m.inject("in:p1", {0x80, 37, 0});
  // ---- drum step lane: the top 4 rows are 32 steps of the selected pad (snare, the last one hit)
  m.inject("in:p1", {0x90, 36 + 56, 100});  // top-left pad = step 1
  m.inject("in:p1", {0x80, 36 + 56, 0});
  m.inject("in:p1", {0x90, 36 + 63, 100});  // top-right = step 8
  m.inject("in:p1", {0x80, 36 + 63, 0});
  check(model.stepOn.count({1, 37, 0}) && model.stepOn.count({1, 37, 7}) && model.stepOn.size() == 2, "step lane: tapping steps 1 and 8 adds snare notes");
  check(hueAt(p, 56) != 0xffffff && at(p, 56) == 7 && at(p, 57) == 1 && at(p, 60) == 2, "step lane: on steps in the pad colour, beats marked, others dim");
  m.inject("in:p1", {0x90, 36 + 56, 100});
  m.inject("in:p1", {0x80, 36 + 56, 0});
  check(!model.stepOn.count({1, 37, 0}) && at(p, 56) == 2, "step lane: a second tap removes the step");
  m.inject("in:p1", {0x90, 36, 100});
  m.inject("in:p1", {0x80, 36, 0});
  check(at(p, 56) == 2 && at(p, 63) == 1, "step lane follows the selected pad (kick has no steps)");
  {
    auto tap = [&](int c) { m.inject("in:p1", {0xB0, (uint8_t)c, 127}); m.inject("in:p1", {0xB0, (uint8_t)c, 0}); };
    auto shifted = [&](int c) { m.inject("in:p1", {0xB0, p1::Shift, 127}); tap(c); m.inject("in:p1", {0xB0, p1::Shift, 0}); };
    // ---- step pages: a clip of 4 bars has two
    check(p->button(p1::OctUp) == 0 && p->button(p1::OctDn) == 0, "one page of steps: Octave stays dark in drum mode");
    model.clipBeats = 16;
    hub.appChanged();
    check(p->button(p1::OctUp) != 0 && p->button(p1::OctDn) == 0 && has(lcd(p, 3), "s1-32"), "a longer clip: Octave Up lights, the display names the steps");
    tap(p1::OctUp);
    check(p->stepPage() == 1 && p->button(p1::OctUp) == 0 && p->button(p1::OctDn) != 0 && has(raw(p, 3), "Steps 33-64, page 2 of 2"), "Octave Up: the next 32 steps");
    m.inject("in:p1", {0x90, 36 + 56, 100});
    m.inject("in:p1", {0x80, 36 + 56, 0});
    check(model.stepOn.count({1, 36, 32}) == 1 && at(p, 56) == 7, "the first pad is step 33 there");
    advance(3);
    check(has(lcd(p, 3), "s33-64") && !has(raw(p, 3), "page 2"), "the line goes after a moment");
    tap(p1::OctDn);
    check(p->stepPage() == 0 && at(p, 56) == 2, "Octave Down: back to the first page");
    tap(p1::OctUp);
    model.clipBeats = 8;
    hub.appChanged();
    check(p->stepPage() == 0, "a shorter clip takes the page back into the clip");
    model.stepOn.clear();
    advance(3);

    // ---- the buttons that did nothing
    std::string dark;
    for (int c : {p1::Double, p1::FixedLen, p1::Track, p1::User}) if (!p->button(c)) dark += std::to_string(c) + " ";
    check(dark.empty(), "Double, Fixed Length, Track and User are lit " + dark);
    tap(p1::Double);
    check(model.doubled == 1 && has(raw(p, 3), "4 bars now"), "Double doubles the clip and says so");
    tap(p1::FixedLen);
    check(model.fixed && has(raw(p, 3), "after 4 bars"), "Fixed Length: on, with its length");
    m.inject("in:p1", {0xB0, p1::FixedLen, 127});
    advance(0.3);
    check(p->page() == Push1::Page::Hold && model.fixed && has(lcd(p, 1), "4 bars"), "held: its length on knob 1, still on");
    for (int i = 0; i < 3; i++) m.inject("in:p1", {0xB0, 71, 1});
    m.inject("in:p1", {0xB0, p1::FixedLen, 0});
    check(model.bars == 8 && model.fixed && p->page() == Push1::Page::Device, "8 bars; let go: back");
    tap(p1::FixedLen);
    check(!model.fixed, "a tap turns it off");
    tap(p1::Track);
    check(has(lcd(p, 0), "Volume") && has(lcd(p, 0), "Pan"), "Track: the track's own controls on the knobs");
    tap(p1::Row2 + 2);
    check(model.sel == 2 && has(lcd(p, 0), "Volume"), "and they stay from track to track");
    tap(p1::Track);
    check(has(lcd(p, 0), "Cutoff"), "Track again: back to the device");
    tap(p1::Track);
    tap(p1::Device);
    check(has(lcd(p, 0), "Cutoff") && p->page() == Push1::Page::Device, "Device goes back too");
    tap(p1::User);
    check(!model.ran.empty() && model.ran.back() == "ctl.learn", "User: MIDI learn");
    hub.maps().learnMode(true);
    hub.appChanged();
    check(has(raw(p, 0), "MIDI learn") && has(raw(p, 1), "Click a knob"), "the display says how MIDI learn works");
    hub.maps().learnOne("hd:t0");
    hub.maps().learnMode(true);
    const size_t ran = model.ran.size(), maps = hub.maps().all().size();
    tap(p1::User);
    check(model.ran.size() == ran + 1 && hub.maps().all().size() == maps, "User ends it and is never learned itself");
    hub.maps().learnMode(false);

    // ---- Shift: Automation, Clip and Master keep their plain jobs
    model.ran.clear();
    tap(p1::Automation); tap(p1::Clip); tap(p1::Master);
    check(model.autoMode == 0 && !model.master && p->page() != Push1::Page::Clip &&
              model.ran == std::vector<std::string>{"view.automation", "view.pianoRoll", "view.mixer"}, "Automation, Clip and Master alone do what they did");
    shifted(p1::Automation);
    check(model.autoMode == 1 && has(raw(p, 3), "Automation: Write"), "Shift + Automation: the next mode, by name");
    shifted(p1::Automation);
    check(model.autoMode == 2, "and the next");
    advance(3);
    shifted(p1::Clip);
    check(p->page() == Push1::Page::Clip && has(lcd(p, 1), "2.1") && has(lcd(p, 1), "2 bars"), "Shift + Clip: start, length and repeats");
    m.inject("in:p1", {0x90, 1, 127});
    m.inject("in:p1", {0xB0, 72, 2});
    check(model.turns.size() == 1 && model.turns[0] == std::make_tuple(1, 1, 1.0) && model.done == 0, "knob 2: the length, a beat a step");
    m.inject("in:p1", {0x80, 1, 0});
    check(model.done == 1, "let go: one undo step");
    shifted(p1::Clip);
    check(p->page() == Push1::Page::Device && model.done == 1, "again: back");
    shifted(p1::Master);
    check(p->page() == Push1::Page::Master && model.master && has(lcd(p, 3), "Bank 1/2"), "Shift + Master: the Master's knobs, selected in the app");
    m.inject("in:p1", {0xB0, 71, 4});
    check(model.vals.count("ms") == 1, "knob 1: the master volume");
    tap(p1::PgR);
    check(has(lcd(p, 3), "Bank 2/2"), "Out pages through its effects");
    tap(p1::Row2);
    check(p->page() == Push1::Page::Device && !model.master && model.sel == 0, "a track button leaves the Master");
    model.autoMode = 0;
    model.ran.clear();
    model.vals.clear();
    advance(3);
  }
  m.inject("in:p1", {0xB0, p1::Row2, 127});

  // ---- Chord Match on the pads: Shift + Note
  m.inject("in:p1", {0xB0, p1::Shift, 127});
  m.inject("in:p1", {0xB0, p1::Note, 127});
  m.inject("in:p1", {0xB0, p1::Note, 0});
  m.inject("in:p1", {0xB0, p1::Shift, 0});
  check(p->mode() == Push1::Mode::Chord && p->lcd()[0].find("Chord Match") != std::string::npos, "Shift + Note: Chord Match on the pads, named on the screen");
  {
    advance(1);  // its picture has passed
    auto look = model.cmHub.cm.look();
    check(look[56].chord && at(p, 56) == 3 && hueAt(p, 56) == (look[56].color & 0xffffff), "Chord Match: chord pads rest at step 3" + grid(p));
    int noteI = -1;
    for (int i = 0; i < 64 && noteI < 0; i++) if (!look[(size_t)i].chord && look[(size_t)i].color && look[(size_t)i].level == 0) noteI = i;
    check(noteI >= 0 && at(p, noteI) == 7, "Chord Match: the melody's main notes stand at step 7");
    model.cmNotes.clear();
    m.inject("in:p1", {0x90, 36 + 56, 100});
    check(model.cmNotes.size() >= 3 && model.cmNotes[0].on && model.cmNotes[0].half == 0, "Chord Match: a chord pad plays its chord (3+ notes)");
    check(at(p, 56) == 12, "Chord Match: a hit chord pad flashes");
    m.inject("in:p1", {0x80, 36 + 56, 0});
    bool allOff = true;
    for (auto& n : model.cmNotes) if (n.on) { bool off = false; for (auto& o : model.cmNotes) off |= !o.on && o.p == n.p; allOff &= off; }
    advance(.7);
    check(allOff && at(p, 56) == 10, "Chord Match: release stops it; the last chord stays bright" + grid(p));
    {
      auto o = p->opts(), o0 = o;
      const int before = at(p, 56), nb = at(p, 0);
      o.bright = 0;
      p->setOpts(o);
      check(at(p, 56) == before && at(p, 0) == nb, "Chord Match pads keep their light at Pads brightness Low");
      p->setOpts(o0);
    }
    model.cmHub.cm.load(5);
    model.cmHub.repaintPush();
    check(hueAt(p, 56) == (model.cmHub.cm.look()[56].color & 0xffffff),
          "Chord Match: a set picked in the window reaches the Push");
  }
  m.inject("in:p1", {0xB0, p1::Shift, 127});
  m.inject("in:p1", {0xB0, p1::Note, 127});
  m.inject("in:p1", {0xB0, p1::Note, 0});
  m.inject("in:p1", {0xB0, p1::Shift, 0});
  check(p->mode() != Push1::Mode::Chord && model.cmHub.push == nullptr, "Shift + Note again: back to the notes");

  // ---- Session: clips, pulses stepped here
  m.inject("in:p1", {0xB0, p1::Session, 127});
  m.inject("in:p1", {0xB0, p1::Session, 0});
  check(p->mode() == Push1::Mode::Session && p->picture() == pic::Session, "Session mode, with its picture");
  advance(1);
  std::set<int> shades;
  for (int i = 0; i < 6; i++) { advance(0.15); shades.insert(at(p, 7 * 8)); }
  check(shades.size() >= 2, "a playing clip pulses (stepped by the app, " + std::to_string(shades.size()) + " shades)");
  check(at(p, 7 * 8 + 1) == 7 && at(p, 5 * 8) == 0, "stopped clip = track colour, empty slot dark");
  m.inject("in:p1", {0x90, 36 + 6 * 8 + 2, 100});
  check(!model.launched.empty() && model.launched.back() == std::make_pair(2, 1), "a pad launches its clip");
  m.inject("in:p1", {0xB0, p1::Note, 127});
  m.inject("in:p1", {0xB0, p1::Note, 0});

  // ---- browser on the display: Add Track lists, knobs move, Select adds + flash
  m.inject("in:p1", {0xB0, p1::AddTrack, 127});
  check(p->page() == Push1::Page::Browser && has(raw(p, 0), "Select: add") && has(raw(p, 1), "Synths"),
        "Add Track: the browser on the display");
  for (int i = 0; i < 4; i++) m.inject("in:p1", {0xB0, 73, 1});  // knob 3: device list, 4 clicks a step
  check(has(raw(p, 1), "Quasar"), "knob 3 moves the instrument list");
  m.inject("in:p1", {0xB0, p1::Select, 127});
  check(model.addedKind == 3 && !model.added.empty() && model.added.back()[1] == 1, "Select adds the picked instrument as a new track");
  check(at(p, 40) == 12 && hueAt(p, 40) == 0xffffff, "all pads flash white");
  advance(1.0);
  {
    int white = 0;
    for (int i = 0; i < 64; i++) white += hueAt(p, i) == 0xffffff && at(p, i) > 3;
    check(white == 0 && hueAt(p, 0) == 0x3d8bff && p->page() == Push1::Page::Device, "flash fades, browser closed");
  }

  // ---- metronome glow stepped on the beat
  m.inject("in:p1", {0xB0, p1::Metro, 127});
  std::set<int> mv;
  for (int i = 0; i < 10; i++) { advance(0.1); mv.insert(p->button(p1::Metro)); }
  check(model.metro && mv.size() >= 2, "metronome on: its light glows each beat (stepped)");
  m.inject("in:p1", {0xB0, p1::Metro, 127});

  // ---- Play: double press goes back
  model.beat_ = 8;
  m.inject("in:p1", {0xB0, p1::Play, 127});
  check(model.play_, "Play plays");
  model.beat_ = 12;
  now += 0.2;
  m.inject("in:p1", {0xB0, p1::Play, 127});
  check(!model.play_ && model.beat_ == 8, "double Play: stop and back to where it started");
  now += 1;

  // ---- lights: usable = full and steady, on = a quick wave, nothing to do = dark; the lower row in the track colours
  hub.appChanged();
  advance(2);
  check(p->button(p1::Undo) == p1::kFull && !p->glows(p1::Undo) && p->button(p1::Double) == p1::kFull, "a button you can use is at full brightness");
  check(p->glows(p1::Device) && !p->glows(p1::Volume), "what is on glows");
  check(p->button(p1::Row2 + 1) == p1::colorOf(0xff5a3c) && p->glows(p1::Row2) && !p->glows(p1::Row2 + 1), "lower row: track colours, the selected one glows");
  {
    const size_t sent0 = m.sent.size();
    std::set<int> lv;
    for (int i = 0; i < 60; i++) { advance(0.02); lv.insert(p->button(p1::Device)); }
    const size_t sent = m.sent.size() - sent0;
    check(lv == std::set<int>{0, 127} && sent < 10, "the page you are on: a short dark moment, else full light (" + std::to_string(sent) + " messages in 1.2 s)");
  }
  // ---- Tap Tempo, sends, layers and the Push editor's settings
  model.bpm_ = 90;
  for (int i = 0; i < 4; i++) { m.inject("in:p1", {0xB0, p1::Tap, 127}); m.inject("in:p1", {0xB0, p1::Tap, 0}); advance(0.4); }
  check(std::fabs(model.bpm_ - 150) < 2, "Tap Tempo taps the tempo (" + std::to_string(model.bpm_) + ")");
  auto hit = [&](int cc) { m.inject("in:p1", {0xB0, (uint8_t)cc, 127}); m.inject("in:p1", {0xB0, (uint8_t)cc, 0}); };
  model.bpm_ = 100;
  m.inject("in:p1", {0xB0, p1::Shift, 127});
  hit(p1::Tap);
  m.inject("in:p1", {0xB0, p1::Shift, 0});
  check(model.bpm_ == 101, "Shift + Tap Tempo: one BPM up");
  hit(p1::Volume); hit(p1::Pan);
  std::printf("     %s\n     %s\n", raw(p, 0).c_str(), raw(p, 1).c_str());
  check(has(lcd(p, 3), "Pan") && p->mode() == Push1::Mode::Mixer, "Pan & Send in the Mixer: the pans");
  hit(p1::Pan);
  check(has(lcd(p, 3), "Send Hall"), "again: the sends to the first return");
  m.inject("in:p1", {0xB0, 71, 10});
  check(model.vals.count("t:t0:sd-r1") && model.vals["t:t0:sd-r1"] > .25, "knob 1 turns that send");
  hit(p1::Pan); hit(p1::Pan);
  check(has(lcd(p, 3), "Pan") && !has(lcd(p, 3), "Send"), "after the last return: the pans again");
  hit(p1::Volume);
  check(p->mode() == Push1::Mode::Mixer && has(lcd(p, 3), "Mixer"), "Volume: back to the volumes, the Mixer stays");
  hit(p1::Volume);
  check(p->mode() == Push1::Mode::Note && !model.mixer, "Volume again closes it");
  {
    PushMap& map = hub.pushMap();
    PushEntry e;
    e.action = "cmd:view.test";
    e.lights = true;
    e.off = {PushLight::Steady, 1, 4};
    e.on = {PushLight::Blink, 4, 3};
    map.set("all|", "user", e);
    check(p->button(p1::User) == 1, "a setting of your own: the User button lights dim");
    hit(p1::User);
    check(model.ran == std::vector<std::string>{"view.test"}, "and runs an app command");
    advance(1);
    check(p->glows(p1::User), "the command is on: it blinks");
    PushEntry s;
    s.action = "undo";
    map.set("all|shift", "play", s);
    const bool was = model.play_;
    m.inject("in:p1", {0xB0, p1::Shift, 127});
    m.inject("in:p1", {0xB0, p1::Play, 127});
    m.inject("in:p1", {0xB0, p1::Shift, 0});  // Shift let go first: the release still goes to what the press started
    m.inject("in:p1", {0xB0, p1::Play, 0});
    check(model.undos == 1 && model.redos == 0 && model.play_ == was, "with Shift held Play is now Undo, not Redo and not Play");
    s.action = "none";
    map.set("k:vol|", "undo", s);
    hit(p1::Undo);
    hit(p1::Volume);
    check(p->button(p1::Undo) == 0, "in one knob mode only: dark there");
    hit(p1::Undo);
    hit(p1::Volume);
    check(model.undos == 2 && p->button(p1::Undo) == p1::kFull, "and works as before elsewhere");
    const std::string file = map.text();
    check(map.count() == 3, "three settings");
    map.resetAll();
    check(map.count() == 0 && p->button(p1::User) == p1::kFull, "reset: built in again");
    check(map.load(file) && map.count() == 3 && map.own("all|", "user")->on == e.on, "saved to a file and loaded again");
    map.setOn(false);
    check(p->button(p1::User) == p1::kFull, "switched off: built in, the settings are kept");
    map.setOn(true);
    check(!map.load("{\"v\":1}") && !map.load("nonsense") && map.count() == 3, "another file changes nothing");
    // a file of the old app's Push 1 editor: its whole table, with one button the user changed
    check(map.load(R"({"v":1,"grid":{},"map":{"all|":{"play":{"a":"play","on":{"v":4,"wv":1,"ws":4},"off":{"v":4}},
        "undo":{"a":"play","on":{"v":4,"wv":1,"ws":4},"off":{"v":4}}}}})") && map.count() == 1 && map.own("all|", "undo")->action == "play",
          "a file of the old Push 1 editor: only what differs is a setting");
    map.resetAll();
  }
  check(pushControl("play") && pushButton(p1::Play) == pushControl("play"), "controls by id and by CC");
  {
    PushGlow g;
    g.levels = {0, 1, 127};
    g.period = .6;
    bool good = true;
    double t = 100;
    for (int i = 0; i < 24; i++) {
      const double n = g.next(t);
      good &= n > t && g.at(n + 1e-4) != g.at(n - 1e-4);
      t = n + 1e-4;
    }
    check(good, "a glow wakes only when its light changes");
  }

  // ---- Pads brightness: ordinary colours dim, played pads keep their shade
  {
    advance(1);
    auto o = p->opts();
    o.bright = 0;
    p->setOpts(o);
    check(at(p, 1) == 1 && at(p, 0) == 5, "brightness low: what is lit for long is two steps lower");
    m.inject("in:p1", {0x90, 37, 100});
    check(at(p, 1) == 12, "a hit pad flashes as bright as ever");
    m.inject("in:p1", {0x80, 37, 0});
    o.bright = 2;
    p->setOpts(o);
  }

  // ---- generic keyboard + MIDI learn
  m.plug({"in:kb", "Keystation 49 MIDI In", "M-Audio", true, false}, {});
  check(hub.find("Keystation 49") && hub.find("Keystation 49")->on, "a keyboard turns on by itself (generic)");
  model.notes.clear();
  m.inject("in:kb", {0x90, 60, 64});
  check(!model.notes.empty() && model.notes.back().p == 60, "keyboard keys play the selected track");
  model.vals["fx:t0:0:Drive"] = 0.4;
  hub.maps().learnOne("fx:t0:0:Drive");
  m.inject("in:kb", {0xB0, 21, 5});
  check(hub.maps().all().size() == 1 && !hub.maps().learnOn(), "MIDI learn: the next control moved is bound");
  for (int v : {40, 60, 90, 127}) m.inject("in:kb", {0xB0, 21, (uint8_t)v});
  check(std::fabs(model.vals["fx:t0:0:Drive"] - 1.0) < 1e-6, "the learned knob moves Drive");

  // ---- what is chosen: a lit bar on the display, letters stay readable
  {
    using namespace p1;
    const std::string g(1, kSelGlyph), f(1, kFullGlyph);
    check(selBar(cells8({g + "Bass", "Lead"}), false).substr(0, 13) == f + "Bass" + f + f + f + " Lead", "chosen cell: full cells around the name, the next cell as it was");
    check(selBar(cells8({"Bass", g + "Drums A"}), false).substr(9, 8) == f + "Drums" + f + f, "a name that fills its cell gives its last letter");
    check(selBar(cells4({g + "Deep Sub", "x"}), true).substr(0, 18) == f + "Deep" + f + "Sub" + std::string(7, kFullGlyph) + " x", "wide boxes: the bar goes over the whole box");
  }
  // ---- the tabs of the Push window and its knobs
  {
    p->showTab(Push1::Tab::Arp);
    check(p->page() == Push1::Page::Repeat && p->tab() == 0 && !p->tabOn(Push1::Tab::Arp), "Arpeggiator tab: its page on the Push, not switched on by looking");
    p->switchTab(Push1::Tab::Arp);
    check(p->arp().on, "its switch starts the arpeggiator");
    p->switchTab(Push1::Tab::Arp);
    p->showTab(Push1::Tab::Scales);
    check(p->page() == Push1::Page::Scales && p->tab() == 1, "Scales tab");
    p->showTab(Push1::Tab::Chords);
    check(p->tab() == 2 && !p->tabOn(Push1::Tab::Chords), "Chords tab");
    p->switchTab(Push1::Tab::Chords);
    check(p->opts().chord > 0 && has(raw(p, 3), "Chords: "), "its switch puts a chord on every pad");
    p->switchTab(Push1::Tab::Chords);
    p->showTab(Push1::Tab::Chords);
    check(p->tab() == -1 && p->page() == Push1::Page::Device, "the same tab again: back to the device");
    p->showTab(Push1::Tab::Match);
    check(p->mode() == Push1::Mode::Chord && p->tab() == 3, "Chord Match tab");
    p->switchTab(Push1::Tab::Match);
    check(p->mode() != Push1::Mode::Chord, "its switch takes it off the pads");
    const std::string was = lcd(p, 1);
    p->mirrorTouch(0, true);
    p->mirrorTurn(0, -20);
    p->mirrorTurn(0, 5);
    p->mirrorTouch(0, false);
    check(lcd(p, 1) != was, "a pull on the display turns the knob over it");
  }
  // ---- an add list: only what works it stays lit; the Mixer closed in the app: the Push leaves it too
  {
    auto tap = [&](int c) { m.inject("in:p1", {0xB0, (uint8_t)c, 127}); m.inject("in:p1", {0xB0, (uint8_t)c, 0}); };
    tap(p1::AddFx);
    advance(.8);  // the buttons of a page come on one after the other
    check(p->listKind() == 1 && p->button(p1::Select) && p->button(p1::Up) && !p->button(p1::Volume) && !p->button(p1::Note), "add list: arrows and Select lit, the rest dark (" + std::to_string(p->listKind()) + " " + std::to_string(p->button(p1::Select)) + " " + std::to_string(p->button(p1::Up)) + " " + std::to_string(p->button(p1::Volume)) + " " + std::to_string(p->button(p1::Note)) + ")");
    tap(p1::AddFx);
    advance(.8);
    check(p->listKind() == -1 && p->button(p1::Volume), "closed: the buttons are back");
    tap(p1::Volume);
    check(p->mode() == Push1::Mode::Mixer && model.mixer, "Volume: the Mixer");
    model.mixer = false;
    hub.appChanged();
    check(p->mode() != Push1::Mode::Mixer && p->page() == Push1::Page::Device, "closed in the app: the Push goes back to the device");
  }

  // ---- the tutorial: every lesson done on the Push itself, step by step, as its words ask
  {
    PushLearn L(hub);
    double due = -1;
    L.wakeAt = [&](double t) { due = t; };
    auto run = [&](double dt) {  // the frame clock for both
      for (const double end = now + dt; now < end - 1e-9;) { advance(std::min(.02, end - now)); if (due >= 0 && now >= due) { due = -1; L.tick(now); } }
    };
    auto b = [&](const std::string& id, bool down) { m.inject("in:p1", {0xB0, (uint8_t)pushControl(id)->num, (uint8_t)(down ? 127 : 0)}); };
    auto dial = [&](const std::string& id, int n) { for (int i = 0; i < std::abs(n); i++) { m.inject("in:p1", {0xB0, (uint8_t)pushControl(id)->num, (uint8_t)(n > 0 ? 1 : 127)}); run(.03); } };
    auto padOn = [&](int i, bool on) { m.inject("in:p1", {(uint8_t)(on ? 0x90 : 0x80), (uint8_t)(36 + i), (uint8_t)(on ? 100 : 0)}); };
    auto some = [&](const LearnStep& s) { std::vector<int> r; for (int k = 0; k < 64 && (int)r.size() < std::max(1, s.n); k++) if (const int i = k * 5 % 64; s.pads >> i & 1) r.push_back(i); return r; };
    auto perform = [&](const LearnStep& s) {
      switch (s.act) {
        case LearnStep::Press:
          b(s.ids[0], true);
          if (s.ids.size() == 2) { run(.1); b(s.ids[1], true); run(.05); b(s.ids[1], false); }
          run(.05); b(s.ids[0], false);
          break;
        case LearnStep::Hold: b(s.ids[0], true); run(1); b(s.ids[0], false); break;
        case LearnStep::HoldTurn: b(s.ids[0], true); run(.1); dial(s.ids[1], 3); b(s.ids[0], false); break;
        case LearnStep::HoldPad:
          for (auto& i : s.ids) { b(i, true); run(.4); }
          padOn(some(s)[0], true); run(.05); padOn(some(s)[0], false); run(.05);
          for (int k = (int)s.ids.size(); k-- > 0;) b(s.ids[(size_t)k], false);
          break;
        case LearnStep::HoldAny: b(s.ids[0], true); run(.4); b("quantize", true); run(.05); b("quantize", false); run(.3); b(s.ids[0], false); break;
        case LearnStep::Turn: dial(s.ids[0], s.n); break;
        case LearnStep::Pads: for (int i : some(s)) { padOn(i, true); run(.1); padOn(i, false); run(.1); } break;
        case LearnStep::PadHold: padOn(0, true); run(1); padOn(0, false); break;
        case LearnStep::PadTurn: padOn(some(s)[0], true); run(.3); dial(s.ids[0], 3); padOn(some(s)[0], false); break;
        case LearnStep::PadPads: padOn(s.first, true); run(.1); for (int i : some(s)) { padOn(i, true); run(.1); padOn(i, false); run(.05); } padOn(s.first, false); break;
        case LearnStep::Strip: m.inject("in:p1", {0x90, 12, 127}); for (int k = 0; k <= 10; k++) { const int v = std::min(16383, k * 1638); m.inject("in:p1", {0xE0, (uint8_t)(v & 127), (uint8_t)(v >> 7)}); run(.03); } m.inject("in:p1", {0x90, 12, 0}); break;
        case LearnStep::Light: for (int k = 0; k < 40 && p->lightCheck().on() && !p->lightCheck().done(); k++) { const auto l = p->lightCheck().lights(); const int i = l[1] > l[0] ? LightCheck::kRight : LightCheck::kLeft; padOn(i, true); run(.05); padOn(i, false); run(.4); } break;
      }
    };
    std::set<std::string> ids;
    std::string longWords, noPic, stuck, dark;
    int steps = 0;
    for (const Lesson& l : lessons()) {
      ids.insert(l.id);
      check(L.start(l.id), std::string("lesson ") + l.title + " starts");
      for (int k = 0; k < (int)l.steps.size(); k++) {
        steps++;
        const LearnStep& s = l.steps[(size_t)k];
        run(.3);
        if (std::string(s.say).size() + 5 > 68) longWords += std::string(" ") + s.say;
        if (!l.recall && s.act != LearnStep::Light && !has(p->lcd()[3], std::string(s.say).substr(0, 20)) && !has(p->lcd()[0] + p->lcd()[1] + p->lcd()[2], std::string(s.say).substr(0, 20))) dark += std::string(" [") + l.id + " " + std::to_string(k) + ": " + p->lcd()[3] + "]";
        if (l.recall && !L.marks().empty()) dark += std::string(" [recall is lit: ") + l.id + "]";
        perform(s);
        if (!L.right() && L.step() == k) run(.5);
        const bool went = L.right() || L.step() > k;
        if (!went) { stuck += std::string(" [") + l.id + " " + std::to_string(k) + " " + s.say + "]"; L.skip(); }
        run(1.6);
      }
      if (!L.finished()) stuck += std::string(" [") + l.id + " does not end]";
      check(L.done(l.id), std::string("  and is done: ") + l.title);
      L.stop();
      run(.5);
    }
    check(ids.size() == lessons().size() && steps > 60, std::to_string(lessons().size()) + " lessons, " + std::to_string(steps) + " steps");
    check(stuck.empty(), "every step can be done as it says:" + stuck);
    check(longWords.empty(), "every line fits the display:" + longWords);
    check(dark.empty(), "the display says what to do:" + dark);
    check(L.next() == nullptr && L.doneCount() == (int)lessons().size(), "all done");
    // shown, then done by hand; a recall step lights after a while; leaving takes everything away
    stuck.clear();
    for (const Lesson& l : lessons()) {
      L.start(l.id);
      for (int k = 0; k < (int)l.steps.size(); k++) {
        if (l.steps[(size_t)k].act != LearnStep::Light) {
          L.show();
          if (!L.showing()) stuck += std::string(" [") + l.id + " " + std::to_string(k) + " shows nothing]";
          run(5);
          if (L.showing() || L.right() || L.step() != k) stuck += std::string(" [") + l.id + " " + std::to_string(k) + " after the show]";
        }
        L.skip();
        run(.05);
      }
      L.stop();
      run(.3);
    }
    check(stuck.empty(), "Show me plays every step and then it is your turn:" + stuck);
    check(p->heldNotes().empty(), "no note hangs after it");
    L.start("mem2");
    run(1);
    check(L.marks().empty(), "from memory: no light at first");
    run(8);
    check(L.marks().size() == 1 && L.marks()[0] == "repeat", "it comes when you need it");
    L.stop();
    check(!has(p->lcd()[3], "arpeggiator on"), "left: the display is the Push's own again");
    L.forget();
    check(L.next() == &lessons()[0], "begun again");
    // every control has a lesson or says what it does
    std::string none;
    for (const PushControl& c : pushControls()) if (c.kind == PushControl::Button && !pushHelpFor(c.id)) none += " " + c.id;
    check(none.empty(), "every button can explain itself:" + none);
  }

  // ---- what lies under a held button, one after the other
  {
    auto b = [&](int c, bool down) { m.inject("in:p1", {0xB0, (uint8_t)c, (uint8_t)(down ? 127 : 0)}); };
    auto dial = [&](int c, int n) { for (int i = 0; i < std::abs(n); i++) { m.inject("in:p1", {0xB0, (uint8_t)c, (uint8_t)(n > 0 ? 1 : 127)}); advance(.03); } };
    auto padOn = [&](int i, int v) { m.inject("in:p1", {(uint8_t)(v ? 0x90 : 0x80), (uint8_t)(36 + i), (uint8_t)v}); };
    auto hit = [&](int i) { padOn(i, 100); advance(.05); padOn(i, 0); advance(.05); };
    auto home = [&] { p->goPage(pic::Note); model.sel = 0; hub.appChanged(); advance(.8); };
    home();
    std::string bad;
    for (int i = 0; i < pic::kPages; i++) {
      home();
      model.metro = false;
      b(p1::Select, true); advance(.5);
      hit((7 - i / 4 * 2) * 8 + i % 4 * 2);
      b(p1::Select, false); advance(.4);
      const bool ok = i == pic::Metro ? model.metro : i == pic::Device ? p->deviceDials() : i == pic::User ? model.ran.size() && model.ran.back() == "ctl.learn" : p->pageNow() == (pic::Id)i;
      if (!ok) bad += std::string(" ") + pic::info((pic::Id)i).name + " (" + p->pageName() + ")";
    }
    check(bad.empty(), "Select held, a picture pressed: that page opens, all sixteen:" + bad);
    home();
    b(p1::Volume, true); advance(1);
    const bool there = p->pageNow() == pic::Vol;
    b(p1::Volume, false); advance(.5);
    check(there && p->pageNow() == pic::Note, "Volume held: a look at the levels, then back (" + p->pageName() + ")");
    b(p1::Volume, true); advance(.05); b(p1::Volume, false); advance(.5);
    check(p->pageNow() == pic::Vol, "Volume tapped: it stays");
    model.vals["hd:t0"] = .2;
    hit(5 * 8);
    advance(1);
    const double lv = model.vals["hd:t0"];
    check(lv > .5 && lv < .95, "a height pressed: the level glides there (" + std::to_string(lv) + ")");
    home();
    model.beat_ = 8;
    dial(p1::Tempo, 4);
    check(std::fabs(model.beat_ - 12) < 1e-6, "left dial: a beat a click (" + std::to_string(model.beat_) + ")");
    advance(2);
    model.undos = model.redos = 0;
    const int u0 = model.undos, r0 = model.redos;
    b(p1::Undo, true); advance(.5); dial(p1::Tempo, -6); const int u1 = model.undos; dial(p1::Tempo, 6); b(p1::Undo, false); advance(.5);
    const int u2 = model.undos;
    b(p1::Undo, true); advance(1); b(p1::Undo, false); advance(.5);
    check(model.undos == u2, "Undo held and let go: only a look at the history");
    check(u1 > u0 && model.redos > r0, "Undo held, left dial: back and forward in time (" + std::to_string(u1 - u0) + ", " + std::to_string(model.redos - r0) + ")");
    model.dups = 0;
    b(p1::Dup, true); advance(.4); dial(p1::Tempo, 6); b(p1::Dup, false); advance(.5);
    check(model.dups == 4, "Duplicate held, left dial: several copies (" + std::to_string(model.dups) + ")");
    const double c0 = model.click = .5;
    b(p1::Metro, true); advance(.4); dial(p1::Tempo, 6); b(p1::Metro, false); advance(.5);
    check(model.click > c0 && model.metro, "Metronome held, left dial: louder, and it stays on (" + std::to_string(model.click) + ")");
    model.metro = false;
    model.loopA = 0; model.loopB = 16; model.beat_ = 0;
    b(p1::Shift, true); b(p1::Play, true); advance(.6);
    padOn(7 * 8 + 1, 100); advance(.05); hit(7 * 8 + 3); padOn(7 * 8 + 1, 0); advance(.05);
    b(p1::Play, false); b(p1::Shift, false); advance(.5);
    check(model.loopA == 4 && model.loopB == 16, "Shift and Play held, first and last bar pressed: the loop (" + std::to_string(model.loopA) + " to " + std::to_string(model.loopB) + ")");
    // Shift: only second jobs stay lit
    home();
    b(p1::Shift, true); advance(.5);
    check(p->button(p1::Note) && !p->button(p1::Mute) && !p->button(p1::Browse), "Shift held: only buttons with a second job stay lit");
    b(p1::Shift, false); advance(.5);
    check(p->button(p1::Mute) && p->button(p1::Browse), "let go: all of them again");
    // Delete
    model.gone.clear();
    b(p1::Delete, true); advance(.6);
    const int red = p->button(p1::Row2);
    b(p1::Row2 + 3, true); b(p1::Row2 + 3, false); advance(.1);
    b(p1::Delete, false); advance(.5);
    check(model.gone == std::vector<int>{3} && red, "Delete held: a track's button deletes that track");
    const int d0 = model.dels;
    b(p1::Delete, true); advance(.8); b(p1::Delete, false); advance(.4);
    check(model.gone.size() == 1 && model.dels == d0, "only looked at: nothing is deleted");
    // User: everything explains itself
    const bool q0 = model.play_;
    b(p1::User, true); advance(.5); b(p1::Play, true); advance(.1); b(p1::Play, false); advance(.1);
    const std::string say = raw(p, 0) + raw(p, 1) + raw(p, 2) + raw(p, 3);
    b(p1::User, false); advance(.5);
    check(model.play_ == q0 && has(say, "Play or stop"), "User held: Play only says what it does");

    // drums: sixteen strengths, a step held
    p->goPage(pic::Drum); advance(1);
    check(p->pageNow() == pic::Drum && model.sel == 1, "Drums: the first drum track is chosen");
    hit(0);
    model.notes.clear();
    std::vector<float> v;
    for (int y = 0; y < 4; y++) for (int x = 4; x < 8; x++) { model.notes.clear(); hit(y * 8 + x); if (!model.notes.empty()) v.push_back(model.notes[0].v); }
    bool rise = v.size() == 16;
    for (size_t i = 1; i < v.size(); i++) rise &= v[i] > v[i - 1];
    check(rise && v.back() > .97f, "sixteen strengths, each louder than the last");
    model.stepOn.clear();
    model.shapes.clear();
    padOn(7 * 8 + 2, 100); advance(.5); dial(p1::Enc0, 6); dial(p1::Enc0 + 1, 6); padOn(7 * 8 + 2, 0); advance(.2);
    check(model.shapes.size() == 1 && model.stepOn.size() == 1, "a step held: the dials shape it, and it stays (" + std::to_string(model.shapes.size()) + ", " + std::to_string(model.stepOn.size()) + ")");
    hit(7 * 8 + 2);
    check(model.stepOn.empty(), "pressed again: gone");

    // Chord Match in three zones
    home();
    auto& cm = model.chordMatch()->cm;
    cm.zones = true;  // the app's setting
    p->goPage(pic::Chord); advance(1);
    check(p->mode() == Push1::Mode::Chord && cm.zones, "Chord Match opens in three zones" + grid(p));
    model.cmNotes.clear();
    padOn(6 * 8, 100); advance(.1);
    const size_t plain = std::count_if(model.cmNotes.begin(), model.cmNotes.end(), [](auto& n) { return n.on; });
    int bright = 0, low = 0;
    for (int i = 0; i < 40; i++) { bright += at(p, i) >= 7; low += at(p, i) > 0 && at(p, i) < 7; }
    check(plain >= 3 && bright >= 10 && low >= 5, "a chord held: the columns that fit are bright, the others low (" + std::to_string(bright) + ", " + std::to_string(low) + ")" + grid(p));
    model.cmNotes.clear();
    hit(5 * 8 + 1);  // 7
    check(!model.cmNotes.empty(), "the 7 changes the chord that sounds");
    hit(5 * 8 + 1);
    model.cmNotes.clear();
    m.inject("in:p1", {0x90, 12, 127});
    for (int k = 0; k <= 10; k++) { const int x = std::min(16383, k * 1638); m.inject("in:p1", {0xE0, (uint8_t)(x & 127), (uint8_t)(x >> 7)}); advance(.03); }
    m.inject("in:p1", {0x90, 12, 0});
    check(std::count_if(model.cmNotes.begin(), model.cmNotes.end(), [](auto& n) { return n.on; }) >= 4, "the strip strums it");
    padOn(6 * 8, 0); advance(.5);
    // Hold: a tap latches, held with taps = a progression
    hit(47);
    model.cmNotes.clear();
    hit(6 * 8 + 3); advance(.5);
    int sound = 0;
    for (auto& n : model.cmNotes) sound += n.on ? 1 : -1;
    check(sound >= 3, "Hold on: the chord goes on after the hand has left (" + std::to_string(sound) + ")");
    hit(47); advance(.5);
    sound = 0;
    for (auto& n : model.cmNotes) sound += n.on ? 1 : -1;
    check(sound == 0, "Hold off: silence");
    padOn(47, 100); advance(.1);
    for (int i : {6 * 8, 6 * 8 + 3, 6 * 8 + 4, 6 * 8 + 5}) hit(i);
    padOn(47, 0); advance(.2);
    check(cm.progOn(), "Hold held, four chords tapped: they play by themselves");
    std::set<int> heard;
    model.cmNotes.clear();
    for (int k = 0; k < 90; k++) { advance(.1); if (cm.harm()) heard.insert(cm.cur()); }
    check(heard.size() >= 3, "one after the other, a bar each (" + std::to_string(heard.size()) + ")");
    hit(47); advance(.5);
    check(!cm.progOn(), "Hold again: they stop");
    home();
    check(p->heldNotes().empty(), "nothing hangs");
  }

  // ---- unplug: goodbye
  m.sent.clear();
  hub.setOn("Ableton Push Live Port", false);
  check(lineMsg(m, 0).size() == 8 && lineMsg(m, 0)[4] == 0x1C, "switched off: the display is cleared");
  int dark = 0;
  for (auto& s : m.sent) dark += s.b.size() == 3 && s.b[0] == 0x90 && s.b[2] == 0;
  check(dark == 64 && !hub.push(), "every pad dark, profile gone");
  check(asked >= 0, "the hub asked the frame clock for wakes (no timers of its own)");

  switchOnChecks();
  mpeChecks(out);
  gFails += pushAppChecks(out + "/app");
  gFails += pushWindowChecks(out + "/app");
  gFails += learnAppChecks(out + "/app");
  gFails += surfacesAppChecks(out + "/app");
  gFails += miniPushAppChecks(out + "/app");
  gFails += midiAppChecks(out + "/app");
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "all passed", gFails);
  return gFails ? 1 : 0;
}
